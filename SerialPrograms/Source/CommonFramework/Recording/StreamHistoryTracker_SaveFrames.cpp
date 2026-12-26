/*  Stream History Tracker
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  Implement by saving the last X seconds of frames. This is currently not
 *  viable because the QVideoFrames are uncompressed.
 *
 */

// #include <QCoreApplication>
// #include <QFileInfo>
// #include <QUrl>
// #include <QAudioBufferInput>
// #include <QVideoFrameInput>
// #include <QMediaFormat>
// #include <QMediaRecorder>
// #include <QMediaCaptureSession>
// #include <QScopeGuard>
#include <algorithm>
#include <cmath>
#include <iterator>
#include <system_error>
#include <opencv2/opencv.hpp>
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Filesystem/Filesystem.h"
#include "Common/Cpp/Logging/AbstractLogger.h"
#include "Common/Cpp/Concurrency/SpinLock.h"
#include "CommonFramework/ImageTypes/ImageRGB32_Qt.h"
#include "CommonFramework/VideoPipeline/Backends/VideoFrameQt.h"
#include "CommonFramework/GlobalSettingsPanel.h"
#include "CommonFramework/Recording/StreamHistoryOption.h"
#include "CommonFramework/Tools/GlobalThreadPools.h"
#include "StreamHistoryTracker_SaveFrames.h"
#include "AIPlaysAll/AIPlaysAll_FastJpeg.h"
#include "AIPlaysAll/AIPlaysAll_Usage.h"

//#include <iostream>
//using std::cout;
//using std::endl;


namespace PokemonAutomation{



void simulate_cpu_load(int milliseconds){
    auto start = std::chrono::steady_clock::now();
    while (std::chrono::steady_clock::now() - start < std::chrono::milliseconds(milliseconds)){
        // Waste cycles with dummy math to prevent compiler optimization
        double d = 1.0;
        d = std::sqrt(d * 1.1);
    }
}

QImage decompress_video_frame(const std::vector<uchar> &compressed_buffer){
    if (compressed_buffer.empty()) return {};

    // 1. Decompress JPEG buffer into a QImage
    // fromData handles the JPEG header and decompression automatically
    QImage img = QImage::fromData(compressed_buffer.data(), 
                                  static_cast<int>(compressed_buffer.size()), 
                                  "JPG");

    if (img.isNull()) return {};

    return img.convertToFormat(QImage::Format_BGR888);
}

std::vector<uchar> compress_video_frame(VideoFrameConverter& converter, const QVideoFrame& frame){
    // simulate_cpu_load(100);  // for testing, to see what happens when the CPU is overwhelmed, and needs to drop frames.

    // 1. Convert to a picture. The converter maps the frame to CPU memory
    // itself, and gives back its own conversion once that matched Qt's.
    const ImageRGB32 converted = converter.convert(frame);
    //  A frame that could not be converted: nothing to compress (and its
    //  width of 0 would divide by zero below).
    if (!converted || converted.width() == 0 || converted.height() == 0){
        return {};
    }
    const int width = (int)converted.width();
    const int height = (int)converted.height();

    int target_width;
    const StreamHistoryOption& settings = GlobalSettings::instance().STREAM_HISTORY;
    switch (settings.RESOLUTION){
    case StreamHistoryOption::Resolution::MATCH_INPUT:
        target_width = width;
        break;
    case StreamHistoryOption::Resolution::FORCE_720p:
        target_width = 1280;
        break;
    case StreamHistoryOption::Resolution::FORCE_1080p:
        target_width = 1920;
        break;
    default:
        throw InternalProgramError(nullptr, PA_CURRENT_FUNCTION, "Resolution: Unknown enum.");                
    }
    const int target_height = std::max(1, height * target_width / width);

    // 2. The picture's own memory as an OpenCV matrix (no copy): ARGB32 is
    // B, G, R, A in memory. Scaled by OpenCV: the smooth scaling of QImage
    // and the conversions to RGB888 took more time than the rest together,
    // and at 1080p and 120 fps the worker could not keep up (build 0.2.0.137:
    // "worker thread lagging" several times a second, with the CPU also busy
    // with OCR).
    cv::Mat bgra(height, width, CV_8UC4, const_cast<uint32_t*>(converted.data()), converted.bytes_per_row());
    if (target_width != width){
        cv::Mat scaled;
        //  AIPlaysAll: INTER_AREA only for a large step down (4K to 720p).
        //  From 1080p to 720p (1.5 times) it looks the same as INTER_LINEAR
        //  and took several times as long (11 December 2026: the history was
        //  6.5% of a 6-core PC at 5 frames a second).
        cv::resize(
            bgra, scaled, cv::Size(target_width, target_height), 0, 0,
            target_width * 2 <= width ? cv::INTER_AREA : cv::INTER_LINEAR
        );
        bgra = scaled;
    }

    // 3. Compress. AIPlaysAll: with our own code (AVX2): the OpenCV for
    // Windows is made without the fast part of its JPEG library, and took
    // 13 ms for a picture of 720p.
    std::vector<uchar> compressed_buffer;
    if (AIPlaysAll::fast_jpeg(
        bgra.ptr<uint32_t>(), bgra.step, bgra.cols, bgra.rows,
        (int)settings.JPEG_QUALITY, compressed_buffer
    )){
        return compressed_buffer;
    }

    // Or with imencode, which expects BGR.
    cv::Mat bgr;
    cv::cvtColor(bgra, bgr, cv::COLOR_BGRA2BGR);
    std::vector<int> params = {cv::IMWRITE_JPEG_QUALITY, settings.JPEG_QUALITY}; // 0-100
    cv::imencode(".jpg", bgr, compressed_buffer, params);

    return compressed_buffer; // Store this in the circular buffer
}

size_t get_target_fps(){
    const StreamHistoryOption& settings = GlobalSettings::instance().STREAM_HISTORY;
    size_t target_fps;
    switch (settings.VIDEO_FPS){
    case StreamHistoryOption::VideoFPS::FPS_30:
        target_fps = 30;
        break;
    case StreamHistoryOption::VideoFPS::FPS_15:
        target_fps = 15;
        break;
    case StreamHistoryOption::VideoFPS::FPS_10:
        target_fps = 10;
        break;
    case StreamHistoryOption::VideoFPS::FPS_05:
        target_fps = 5;
        break;
    case StreamHistoryOption::VideoFPS::FPS_02:
        target_fps = 2;
        break;
    case StreamHistoryOption::VideoFPS::FPS_01:
        target_fps = 1;
        break;
    default:
        throw InternalProgramError(nullptr, PA_CURRENT_FUNCTION, "VideoFPS: Unknown enum.");                
    }

    return target_fps;
}


StreamHistoryTracker::~StreamHistoryTracker(){
    {
        //  AIPlaysAll: under the lock. Without it this can come between the
        //  worker's look at "m_stopping" and its wait. The worker then misses the
        //  notice and waits for ever, and so does this destructor.
        std::lock_guard<Mutex> lg(m_queue_lock);
        m_stopping = true;
    }
    m_cv.notify_all();
    m_worker.wait_and_ignore_exceptions();
}

StreamHistoryTracker::StreamHistoryTracker(
    Logger& logger,
    std::chrono::seconds window,
    size_t audio_samples_per_frame,
    size_t audio_frames_per_second,
    bool has_video
)
    : m_logger(logger)
    , m_converter(logger)
    , m_window(window)
    // , m_audio_samples_per_frame(audio_samples_per_frame)
    // , m_audio_frames_per_second(audio_frames_per_second)
    // , m_audio_samples_per_second(audio_samples_per_frame * audio_frames_per_second)
    // , m_microseconds_per_sample(1. / (m_audio_samples_per_second * 1000000.))
    // , m_has_video(has_video)
    , m_target_fps(get_target_fps())
    , m_rate(m_target_fps)
{
    m_worker = GlobalThreadPools::unlimited_normal().dispatch_now_blocking(
        [this]{ worker_loop(); }
    );
}

void StreamHistoryTracker::set_window(std::chrono::seconds window){
    WriteSpinLock lg(m_lock, PA_CURRENT_FUNCTION);
    m_window = window;
    clear_old();
}
void StreamHistoryTracker::set_clip_rate(bool on){
    WriteSpinLock lg(m_lock, PA_CURRENT_FUNCTION);
    m_rate.set_clip(on);
}
void StreamHistoryTracker::on_samples(const float* samples, size_t frames){
    //  AIPlaysAll: off because there is nothing to write it with. The video is
    //  written by OpenCV (cv::VideoWriter), which has no sound track, so the
    //  samples would only take memory. A video with sound needs another writer.
    #if 0
    if (frames == 0){
        return;
    }
    WallClock now = current_time();
    WriteSpinLock lg(m_lock, PA_CURRENT_FUNCTION);
//    cout << "on_samples() = " << m_audio.size() << endl;
    m_audio.emplace_back(std::make_shared<AudioBlock>(
        now, samples, frames * m_audio_samples_per_frame
    ));
    clear_old();
    #endif
}




void StreamHistoryTracker::on_frame(std::shared_ptr<const VideoFrame> frame){
    AIPlaysAll::HistoryRate::Take take;
    {
        WriteSpinLock lg(m_lock, PA_CURRENT_FUNCTION);
    //    cout << "on_frame() = " << m_frames.size() << endl;

        // don't save every frame. only save frames as per m_target_fps
        // AIPlaysAll: and some more for a clip (AIPlaysAll_ClipRate.h).
        take = m_rate.take(frame->timestamp);
        if (take == AIPlaysAll::HistoryRate::Take::NO){
            return; // skip frame
        }
    } // Release SpinLock before hitting the queue mutex


    // auto compressed_frame = compress_video_frame(frame->frame);
    // m_compressed_frames.emplace_back(CompressedVideoFrame{frame->timestamp, std::move(compressed_frame)});
    // // m_frames.emplace_back(std::move(frame));
    // clear_old();

    {
        std::lock_guard<Mutex> lock(m_queue_lock);

        // Drop oldest if we are falling behind
        // AIPlaysAll: a frame that is only for a clip before one of the
        // user's rate, which the video of an error report has too.
        if (m_pending_frames.size() >= MAX_PENDING_FRAMES){
            auto drop = std::find_if(
                m_pending_frames.begin(), m_pending_frames.end(),
                [](const PendingFrame& pending){ return pending.clip_only; }
            );
            m_pending_frames.erase(drop != m_pending_frames.end() ? drop : m_pending_frames.begin());
            //  Not a line for each frame: at most one line in 10 seconds,
            //  with how many were dropped (build 0.2.0.137 logged dozens a
            //  second).
            m_frames_dropped++;
            const WallClock now = current_time();
            if (m_last_drop_log == WallClock::min() || now - m_last_drop_log >= std::chrono::seconds(10)){
                m_logger.log(
                    "StreamHistory worker thread lagging: " + std::to_string(m_frames_dropped) +
                    (m_frames_dropped == 1 ? " frame" : " frames") + " dropped" +
                    (m_last_drop_log == WallClock::min() ? "." : " in the last 10 seconds or more."),
                    COLOR_RED
                );
                m_last_drop_log = now;
                m_frames_dropped = 0;
            }
        }
        m_pending_frames.emplace_back(PendingFrame{
            std::move(frame),
            take == AIPlaysAll::HistoryRate::Take::CLIP_ONLY
        });

    }
    m_cv.notify_one();

}



void StreamHistoryTracker::clear_old(){
    //  Must call under lock.
    #if 0
    WallClock latest_frame = m_compressed_frames.back().timestamp;
    WallClock threshold = latest_frame - m_window;

//    WriteSpinLock lg(m_lock, PA_CURRENT_FUNCTION);
//    cout << "enter" << endl;
    while (!m_audio.empty()){
//        cout << "audio.size() = " << m_audio.size() << endl;
        AudioBlock& block = *m_audio.front();

        WallClock end_block = block.timestamp;
        end_block += std::chrono::microseconds(
            static_cast<std::chrono::microseconds::rep>((double)block.samples.size() * m_microseconds_per_sample)
        );

        if (end_block < threshold){  // todo: confirm if the audio deque clears properly
            m_audio.pop_front();
        }else{
            break;
        }
    }
    #endif
//    cout << "exit" << endl;

    AIPlaysAll::drop_old_frames(m_compressed_frames, m_window);
}


bool StreamHistoryTracker::save(const std::string& filename) const{
    m_logger.log("Saving stream history...", COLOR_BLUE);

    std::deque<CompressedVideoFrame> frames;
    {
        //  Fast copy the current state of the stream.
        //  AIPlaysAll: not the frames that are only for a clip. The video of an
        //  error report stays as large as it was made for (the test log zip,
        //  AIPlaysAll_TestLog.cpp).
        WriteSpinLock lg(m_lock, PA_CURRENT_FUNCTION);
        std::copy_if(
            m_compressed_frames.begin(), m_compressed_frames.end(), std::back_inserter(frames),
            [](const CompressedVideoFrame& frame){ return !frame.clip_only; }
        );
    }
    return write_video(filename, frames, m_target_fps, 0);
}

bool StreamHistoryTracker::save_clip(const std::string& filename, uint64_t max_bytes) const{
    m_logger.log("Saving the last seconds of the stream history...", COLOR_BLUE);

    std::deque<CompressedVideoFrame> frames;
    {
        WriteSpinLock lg(m_lock, PA_CURRENT_FUNCTION);
        std::copy_if(
            m_compressed_frames.begin(), m_compressed_frames.end(), std::back_inserter(frames),
            [&](const CompressedVideoFrame& frame){
                return frame.timestamp >= m_compressed_frames.back().timestamp - AIPlaysAll::CLIP_LENGTH;
            }
        );
    }
    const size_t fps = AIPlaysAll::clip_fps(m_target_fps);
    if (!write_video(filename, frames, fps, max_bytes)){
        return false;
    }
    //  An encoder may write more than it was asked for, when much moves in the
    //  picture. Then once more, smaller by as much as it went over.
    std::error_code error;
    const uint64_t size = (uint64_t)Filesystem::file_size(Filesystem::Path(filename), error);
    if (error || max_bytes == 0 || size <= max_bytes){
        return true;
    }
    m_logger.log("The video is " + std::to_string(size / 1024) + " KB: again in a smaller size.");
    const double smaller = (double)max_bytes * (double)max_bytes / (double)size;
    return write_video(filename, frames, fps, std::max<uint64_t>((uint64_t)smaller, 1));
}

bool StreamHistoryTracker::write_video(
    const std::string& filename, const std::deque<CompressedVideoFrame>& frames,
    size_t fps, uint64_t max_bytes
) const{
    m_logger.log("Total frames to save: " + std::to_string(frames.size()));

    if (frames.empty()) return false;

    // Use first frame to get size
    QImage first_img = decompress_video_frame(*frames.front().compressed_frame);
    const int width = first_img.width();
    const int height = first_img.height();

    m_logger.log("Frame size: " + std::to_string(width) + " x " + std::to_string(height));

    if (first_img.isNull()){
        m_logger.log("Unable to save stream history: the first frame cannot be read.", COLOR_RED);
        return false;
    }

    const WallClock start_time = frames.front().timestamp;
    //  calculates the frame index that this timestamp SHOULD be at
    auto frame_index_at = [&](WallClock timestamp){
        const double elapsed = (double)std::chrono::duration_cast<std::chrono::microseconds>(timestamp - start_time).count();
        return (size_t)std::llround(elapsed * (double)fps / 1000000);
    };

    //  AIPlaysAll: a clip is made smaller, so that it can be sent.
    const std::pair<int, int> size = AIPlaysAll::video_size_within(
        width, height, frame_index_at(frames.back().timestamp) + 1, max_bytes
    );
    const cv::Size video_size(size.first, size.second);
    const bool scaled = size.first != width || size.second != height;
    if (scaled){
        m_logger.log("Video size: " + std::to_string(size.first) + " x " + std::to_string(size.second));
    }

    // 1. Initialize VideoWriter (e.g., MP4 with 30 FPS)
    cv::VideoWriter writer(filename, cv::VideoWriter::fourcc('m', 'p', '4', 'v'), 
                           (double)fps, video_size, true);

    //  Not an exception: this runs while an error report is made, and an
    //  exception from here would stop the program that only wanted to report
    //  an error it can recover from.
    if (!writer.isOpened()){
        m_logger.log("Unable to save stream history: could not open the video file for writing: " + filename, COLOR_RED);
        return false;
    }

    //  A frame is written only if it can be read and has the size of the
    //  video: the writer is given the frame's memory with that size.
    auto write_frame = [&](const std::vector<unsigned char>& buffer){
        QImage img = decompress_video_frame(buffer);
        if (img.isNull() || img.width() != width || img.height() != height){
            return false;
        }
        cv::Mat mat(height, width, CV_8UC3, (void*)img.bits(), img.bytesPerLine());
        if (scaled){
            cv::Mat smaller;
            cv::resize(mat, smaller, video_size, 0, 0, cv::INTER_AREA);
            writer.write(smaller);
        }else{
            writer.write(mat);
        }
        return true;
    };

    std::shared_ptr<const std::vector<unsigned char>> last_good_buffer = frames[0].compressed_frame;

    size_t frame_index = 0;
    size_t frames_inserted = 0;

    // 2. Loop through frames
    for (const CompressedVideoFrame& frame : frames){
        if (frame_index % 100 == 0){
            m_logger.log("Saving frame " + std::to_string(frame_index) + " / " + std::to_string(frames.size()));
        }

        // Insert duplicate frames if there is a gap due to dropping frames.
        // Because VideoWriter can only handle a fixed frame rate.

        size_t target_frame_index = frame_index_at(frame.timestamp);
        // fill the gap with duplicate frames until we reach the target index
        while (frames_inserted < target_frame_index){
            // Decompress last known good frame and write again
            write_frame(*last_good_buffer);
            frames_inserted++;
        }

        // 3. decompress frame and write to video
        if (write_frame(*frame.compressed_frame)){
            last_good_buffer = frame.compressed_frame;
        }else{
            //  Keep the video's timing: the last good frame once more.
            write_frame(*last_good_buffer);
        }
        frames_inserted++;
        frame_index++;
    }
    // Writer automatically releases when going out of scope

    m_logger.log("Done saving stream history...", COLOR_BLUE);
    return true;
}


void StreamHistoryTracker::worker_loop(){
    while (!m_stopping){
        std::shared_ptr<const VideoFrame> frame;
        bool clip_only;

        // 1. Wait for a frame to process
        {
            std::unique_lock<Mutex> lock(m_queue_lock);
            m_cv.wait(lock, [this] { return !m_pending_frames.empty() || m_stopping; });
            
            if (m_stopping && m_pending_frames.empty()) return;

            frame = std::move(m_pending_frames.front().frame);
            clip_only = m_pending_frames.front().clip_only;
            m_pending_frames.pop_front();
        }

        // 2. Perform the expensive compression (Outside the lock)
        const QVideoFrame* qt_frame = to_QVideoFrame(*frame);
        if (qt_frame == nullptr){
            continue;
        }
        std::vector<uchar> compressed_data;
        {
            //  AIPlaysAll: where the processor goes (AIPlaysAll_Usage.h).
            AIPlaysAll::UsageScope usage(AIPlaysAll::UsagePart::HISTORY);
            compressed_data = compress_video_frame(m_converter, *qt_frame);
        }
        //  A frame that could not be mapped or converted is left out.
        if (compressed_data.empty()){
            continue;
        }

        // 3. Move the result into the main storage
        auto buffer = std::make_shared<const std::vector<uchar>>(std::move(compressed_data));
        {
            WriteSpinLock lg(m_lock, PA_CURRENT_FUNCTION);
            m_compressed_frames.emplace_back(CompressedVideoFrame{
                frame->timestamp, 
                std::move(buffer),
                clip_only
            });
            clear_old(); // Cleanup happens here
        }
    }
}



}

// #include "StreamHistoryTracker_SaveFrames.moc" 
