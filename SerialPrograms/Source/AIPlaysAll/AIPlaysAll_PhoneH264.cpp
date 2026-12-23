/*  AIPlaysAll Phone H.264: the live picture of the phone as video
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstring>
#include "AIPlaysAll_ImageShrink.h"
#include "AIPlaysAll_FFmpeg.h"
#include "AIPlaysAll_Usage.h"
#include "AIPlaysAll_PhoneH264.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


namespace{

constexpr uint32_t CODEC_H264 = 0x68323634;     //  "h264"
constexpr uint64_t FLAG_CONFIG = uint64_t(1) << 63;
constexpr uint64_t FLAG_KEY = uint64_t(1) << 62;
constexpr qsizetype MAX_PACKET = 16 * 1024 * 1024;

uint32_t read32(const char* p){
    const unsigned char* u = reinterpret_cast<const unsigned char*>(p);
    return (uint32_t(u[0]) << 24) | (uint32_t(u[1]) << 16) | (uint32_t(u[2]) << 8) | uint32_t(u[3]);
}
uint64_t read64(const char* p){
    return (uint64_t(read32(p)) << 32) | uint64_t(read32(p + 4));
}


//  FFmpeg's scalers: one is made for a size in and a size out, and for one
//  thread at a time. A few are kept for the next picture.
class Scalers{
public:
    struct Sizes{
        int w = 0;
        int h = 0;
        int format = 0;
        int out_w = 0;
        int out_h = 0;
        bool operator==(const Sizes&) const = default;
    };

    //  Null: FFmpeg cannot scale that.
    SwsContext* take(const Sizes& sizes){
        {
            std::lock_guard<std::mutex> lock(m_lock);
            for (size_t c = 0; c < m_kept.size(); c++){
                if (m_kept[c].sizes == sizes){
                    SwsContext* context = m_kept[c].context;
                    m_kept.erase(m_kept.begin() + (ptrdiff_t)c);
                    return context;
                }
            }
        }
        return ffmpeg_library().sws_getCachedContext(
            nullptr, sizes.w, sizes.h, (AVPixelFormat)sizes.format,
            sizes.out_w, sizes.out_h, AV_PIX_FMT_BGRA, SWS_BICUBIC, nullptr, nullptr, nullptr
        );
    }
    void give_back(const Sizes& sizes, SwsContext* context){
        SwsContext* oldest = nullptr;
        {
            std::lock_guard<std::mutex> lock(m_lock);
            if (m_kept.size() >= MOST){
                oldest = m_kept.front().context;
                m_kept.erase(m_kept.begin());
            }
            m_kept.push_back({sizes, context});
        }
        if (oldest != nullptr){
            ffmpeg_library().sws_freeContext(oldest);
        }
    }

private:
    static constexpr size_t MOST = 4;
    struct Kept{
        Sizes sizes;
        SwsContext* context;
    };
    std::mutex m_lock;
    std::vector<Kept> m_kept;       //  the one used last is at the end
};
Scalers& scalers(){
    static Scalers* scalers = new Scalers();        //  (as the libraries themselves: until the program ends)
    return *scalers;
}

std::atomic<uint64_t> g_made{0};

}


PhoneFrame::PhoneFrame(AVFrame* frame)
    : m_frame(frame)
    , m_width(frame->width)
    , m_height(frame->height)
{}
PhoneFrame::~PhoneFrame(){
    ffmpeg_library().av_frame_free(&m_frame);
}

uint64_t PhoneFrame::made(){
    return g_made;
}

QSize PhoneFrame::size_at(int width) const{
    const int out_w = width > 0 ? std::min(width, 4096) : m_width;
    const int out_h = std::max(2, (int)((int64_t)m_height * out_w / m_width));
    return QSize(out_w, out_h & ~1);
}

QImage PhoneFrame::picture(int width) const{
    const QSize size = size_at(width);
    std::lock_guard<std::mutex> lock(m_lock);
    QImage out = kept(size);
    if (!out.isNull()){
        return out;
    }

    UsageScope usage(UsagePart::PHONE_PICTURES);
    if (10 * size.width() > 9 * m_width){
        return make(size);
    }
    //  A good deal smaller (the page shows 540 of 704 pixels): the whole picture
    //  first, and that one smaller. FFmpeg has fast code for the whole one, and
    //  none for both at once: 2.5 ms (23 December 2026, its Windows version)
    //  against 0.2 and 0.7.
    const QSize whole_size = size_at(0);
    QImage whole = kept(whole_size);
    if (whole.isNull()){
        whole = make(whole_size);
    }
    if (whole.isNull()){
        return QImage();
    }
    out = shrink_to(whole, size);
    m_made.push_back(out);
    g_made++;
    return out;
}

QImage PhoneFrame::kept(const QSize& size) const{
    for (const QImage& made : m_made){
        if (made.size() == size){
            return made;
        }
    }
    return QImage();
}

QImage PhoneFrame::make(const QSize& size) const{
    const FFmpegLibrary& ff = ffmpeg_library();
    const Scalers::Sizes sizes{m_width, m_height, m_frame->format, size.width(), size.height()};
    SwsContext* scale = scalers().take(sizes);
    if (scale == nullptr){
        return QImage();
    }
    //  The range and the colours as the phone's encoder says them (mostly
    //  BT.601 limited range), to the full range of the screen.
    const bool full = m_frame->color_range == AVCOL_RANGE_JPEG;
    const int space = m_frame->colorspace == AVCOL_SPC_BT709 ? SWS_CS_ITU709 : SWS_CS_DEFAULT;
    ff.sws_setColorspaceDetails(
        scale, ff.sws_getCoefficients(space), full ? 1 : 0,
        ff.sws_getCoefficients(space), 1, 0, 1 << 16, 1 << 16
    );
    //  RGB32 (0xffRRGGBB) is B, G, R, A in memory on the computers this runs on.
    QImage out(size, QImage::Format_RGB32);
    if (!out.isNull()){
        uint8_t* targets[4] = {out.bits(), nullptr, nullptr, nullptr};
        const int target_strides[4] = {(int)out.bytesPerLine(), 0, 0, 0};
        ff.sws_scale(scale, m_frame->data, m_frame->linesize, 0, m_height, targets, target_strides);
        m_made.push_back(out);
        g_made++;
    }
    scalers().give_back(sizes, scale);
    return out;
}


ScrcpyH264Decoder::ScrcpyH264Decoder() = default;

ScrcpyH264Decoder::~ScrcpyH264Decoder(){
    close();
}

void ScrcpyH264Decoder::close(){
    const FFmpegLibrary& ff = ffmpeg_library();
    if (!ff.ok){
        return;
    }
    if (m_frame != nullptr){
        ff.av_frame_free(&m_frame);
    }
    if (m_packet != nullptr){
        ff.av_packet_free(&m_packet);
    }
    if (m_codec != nullptr){
        ff.avcodec_free_context(&m_codec);
    }
}

bool ScrcpyH264Decoder::open(QString& error){
    if (m_codec != nullptr){
        return true;
    }
    const FFmpegLibrary& ff = ffmpeg_library();
    if (!ff.ok){
        error = ff.error;
        return false;
    }
    const AVCodec* codec = ff.avcodec_find_decoder(AV_CODEC_ID_H264);
    if (codec == nullptr){
        error = "the FFmpeg of Qt has no H.264 decoder";
        return false;
    }
    m_codec = ff.avcodec_alloc_context3(codec);
    m_packet = ff.av_packet_alloc();
    m_frame = ff.av_frame_alloc();
    if (m_codec == nullptr || m_packet == nullptr || m_frame == nullptr){
        close();
        error = "out of memory for the H.264 decoder";
        return false;
    }
    //  No delay: each packet is a whole picture, and it comes out the moment it
    //  is unpacked. One thread: more threads unpack several pictures at once
    //  and so hold each one back (frame threading).
    m_codec->flags |= AV_CODEC_FLAG_LOW_DELAY;
    m_codec->thread_count = 1;
    const int result = ff.avcodec_open2(m_codec, codec, nullptr);
    if (result < 0){
        close();
        error = "the H.264 decoder did not open: " + ffmpeg_error_text(result);
        return false;
    }
    return true;
}

bool ScrcpyH264Decoder::feed(const char* data, qsizetype size, const PictureFn& picture, QString& error){
    m_buffer.append(data, size);
    qsizetype at = 0;
    if (!m_header){
        if (m_buffer.size() < 12){
            return true;
        }
        const uint32_t codec = read32(m_buffer.constData());
        if (codec != CODEC_H264){
            error = QString("the video is not H.264 (codec 0x%1)").arg(codec, 8, 16, QChar('0'));
            return false;
        }
        m_video_width = (int)read32(m_buffer.constData() + 4);
        m_video_height = (int)read32(m_buffer.constData() + 8);
        m_header = true;
        at = 12;
    }
    while (m_buffer.size() - at >= 12){
        const uint64_t flags = read64(m_buffer.constData() + at);
        const qsizetype length = (qsizetype)read32(m_buffer.constData() + at + 8);
        if (length <= 0 || length > MAX_PACKET){
            error = QString("a packet of the video has a length of %1 bytes").arg(length);
            return false;
        }
        if (m_buffer.size() - at - 12 < length){
            break;
        }
        const QByteArray packet = m_buffer.mid(at + 12, length);
        at += 12 + length;
        m_packets++;
        if (flags & FLAG_CONFIG){
            //  (scrcpy's client puts the SPS and PPS before the next packet: some decoders want them together)
            m_config = packet;
            continue;
        }
        QByteArray whole = packet;
        if (!m_config.isEmpty()){
            whole = m_config + packet;
            m_config.clear();
        }
        if (!decode(whole, (flags & FLAG_KEY) != 0, picture, error)){
            return false;
        }
    }
    m_buffer.remove(0, at);
    return true;
}

bool ScrcpyH264Decoder::decode(const QByteArray& bytes, bool key, const PictureFn& picture, QString& error){
    const FFmpegLibrary& ff = ffmpeg_library();
    const auto started = std::chrono::steady_clock::now();
    int result = ff.av_new_packet(m_packet, (int)bytes.size());
    if (result < 0){
        error = "no memory for a packet of the video: " + ffmpeg_error_text(result);
        return false;
    }
    std::memcpy(m_packet->data, bytes.constData(), (size_t)bytes.size());
    if (key){
        m_packet->flags |= AV_PKT_FLAG_KEY;
    }
    result = ff.avcodec_send_packet(m_codec, m_packet);
    ff.av_packet_unref(m_packet);
    if (result < 0 && result != AVERROR(EAGAIN)){
        //  A damaged picture (or one before the first key frame): the next ones still come.
        return true;
    }
    for (;;){
        result = ff.avcodec_receive_frame(m_codec, m_frame);
        if (result == AVERROR(EAGAIN) || result == AVERROR_EOF){
            return true;
        }
        if (result < 0){
            return true;
        }
        if (m_frame->width <= 0 || m_frame->height <= 0){
            ff.av_frame_unref(m_frame);
            continue;
        }
        //  The picture goes with its own AVFrame; the decoder gets a new one.
        const std::shared_ptr<const PhoneFrame> frame = std::make_shared<PhoneFrame>(m_frame);
        m_frame = ff.av_frame_alloc();
        m_pictures++;
        const double msec = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - started).count();
        picture(frame, msec);
        if (m_frame == nullptr){
            error = "out of memory for the H.264 decoder";
            return false;
        }
    }
}


}
}
