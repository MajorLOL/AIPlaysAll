/*  AIPlaysAll Remote Play H.264: the picture for player 2, made small and fast
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cerrno>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <thread>
#include <QColor>
#include "AIPlaysAll_FFmpeg.h"
#include "AIPlaysAll_RemotePlayH264.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace RemotePlay{


std::vector<std::string> live_h264_encoders(){
#if defined(_WIN32)
    //  Media Foundation: first the video chip (QuickSync, NVIDIA, AMD), then
    //  Windows' own encoder on the processor ("h264_mf-sw", the same encoder
    //  without hw_encoding).
    return {"h264_mf", "h264_mf-sw"};
#elif defined(__APPLE__)
    return {"h264_videotoolbox"};
#else
    return {"h264_nvenc", "libx264", "libopenh264"};
#endif
}


namespace{

struct FrameDeleter{
    void operator()(AVFrame* frame) const{
        ffmpeg_library().av_frame_free(&frame);
    }
};
struct PacketDeleter{
    void operator()(AVPacket* packet) const{
        ffmpeg_library().av_packet_free(&packet);
    }
};
struct CodecDeleter{
    void operator()(AVCodecContext* context) const{
        ffmpeg_library().avcodec_free_context(&context);
    }
};

//  avcC (the header of an MP4) to Annex B, for an encoder that gives its SPS
//  and PPS only as extradata in that form.
QByteArray avcc_to_annexb(const uint8_t* data, size_t size){
    QByteArray out;
    if (size < 7 || data[0] != 1){
        return out;
    }
    const char start[4] = {0, 0, 0, 1};
    size_t c = 5;
    for (int set = 0; set < 2; set++){
        if (c >= size){
            break;
        }
        int count = data[c] & (set == 0 ? 0x1f : 0xff);
        c++;
        while (count-- > 0 && c + 2 <= size){
            const size_t length = ((size_t)data[c] << 8) | data[c + 1];
            c += 2;
            if (c + length > size){
                return QByteArray();
            }
            out.append(start, 4);
            out.append(reinterpret_cast<const char*>(data + c), (qsizetype)length);
            c += length;
        }
    }
    return out;
}

}


std::vector<int> annexb_unit_types(const uint8_t* data, size_t size){
    std::vector<int> types;
    size_t c = 0;
    while (c + 3 < size){
        if (data[c] == 0 && data[c + 1] == 0 && data[c + 2] == 1){
            types.push_back(data[c + 3] & 0x1f);
            c += 3;
            continue;
        }
        c++;
    }
    return types;
}

std::string avc_codec_string(const uint8_t* data, size_t size){
    size_t c = 0;
    while (c + 6 < size){
        if (data[c] == 0 && data[c + 1] == 0 && data[c + 2] == 1 && (data[c + 3] & 0x1f) == 7){
            char text[16];
            snprintf(text, sizeof(text), "avc1.%02X%02X%02X", data[c + 4], data[c + 5], data[c + 6]);
            return text;
        }
        c++;
    }
    return std::string();
}

std::vector<QByteArray> h264_messages(const QByteArray& picture, bool key, uint32_t number, int encode_ms){
    std::vector<QByteArray> messages;
    const size_t size = (size_t)picture.size();
    const size_t parts = std::max<size_t>(1, (size + H264_PART - 1) / H264_PART);
    if (parts > 255){
        return messages;
    }
    const uint16_t ms = (uint16_t)std::clamp(encode_ms, 0, 65535);
    for (size_t part = 0; part < parts; part++){
        const size_t begin = part * H264_PART;
        const size_t length = std::min(H264_PART, size - std::min(size, begin));
        QByteArray message;
        message.resize((qsizetype)(H264_HEADER + length));
        uint8_t* out = reinterpret_cast<uint8_t*>(message.data());
        out[0] = 'H';
        out[1] = key ? 1 : 0;
        out[2] = (uint8_t)(ms & 0xff);
        out[3] = (uint8_t)(ms >> 8);
        out[4] = (uint8_t)(number & 0xff);
        out[5] = (uint8_t)((number >> 8) & 0xff);
        out[6] = (uint8_t)((number >> 16) & 0xff);
        out[7] = (uint8_t)((number >> 24) & 0xff);
        out[8] = (uint8_t)part;
        out[9] = (uint8_t)parts;
        if (length > 0){
            memcpy(out + H264_HEADER, picture.constData() + begin, length);
        }
        messages.push_back(std::move(message));
    }
    return messages;
}


struct LiveH264::Data{
    std::string name;
    std::unique_ptr<AVCodecContext, CodecDeleter> codec;
    std::unique_ptr<AVFrame, FrameDeleter> frame;
    std::unique_ptr<AVPacket, PacketDeleter> packet;
    SwsContext* sws = nullptr;
    QByteArray parameter_sets;  //  SPS and PPS (Annex B), from extradata
    int64_t pts = 0;

    ~Data(){
        if (sws != nullptr){
            ffmpeg_library().sws_freeContext(sws);
        }
    }
};

LiveH264::LiveH264() = default;
LiveH264::~LiveH264() = default;

bool LiveH264::is_open() const{
    return m && m->codec;
}
const std::string& LiveH264::name() const{
    static const std::string none;
    return m ? m->name : none;
}
int LiveH264::width() const{
    return is_open() ? m->codec->width : 0;
}
int LiveH264::height() const{
    return is_open() ? m->codec->height : 0;
}

bool LiveH264::open(int width, int height, int fps, int kbps, QString& error, const std::string& only){
    m.reset();
    const FFmpegLibrary& ff = ffmpeg_library();
    if (!ff.ok){
        error = "FFmpeg is not there: " + ff.error;
        return false;
    }
    width &= ~1;
    height &= ~1;
    if (width < 16 || height < 16 || fps < 1 || kbps < 100){
        error = "a picture of that size cannot be made.";
        return false;
    }
    QString errors;
    std::vector<std::string> names = only.empty() ? live_h264_encoders() : std::vector<std::string>{only};
    //  Each encoder first with the settings for the least delay, then with
    //  only the settings the stream without OBS uses: Windows' encoder can
    //  refuse one of the first ("Invalid argument") where it takes the second.
    std::vector<std::pair<std::string, bool>> attempts;
    for (const std::string& wanted : names){
        attempts.emplace_back(wanted, true);
        attempts.emplace_back(wanted, false);
    }
    for (const auto& attempt : attempts){
        const std::string& wanted = attempt.first;
        const bool tuned = attempt.second;
        const bool software_mf = wanted == "h264_mf-sw";
        const std::string name = software_mf ? "h264_mf" : wanted;
        const AVCodec* codec = ff.avcodec_find_encoder_by_name(name.c_str());
        if (codec == nullptr){
            continue;
        }
        std::unique_ptr<Data> data(new Data());
        data->name = tuned ? wanted : wanted + ", stream settings";
        data->codec.reset(ff.avcodec_alloc_context3(codec));
        AVCodecContext* context = data->codec.get();
        if (context == nullptr){
            error = "out of memory.";
            return false;
        }
        const bool planar = name == "libx264" || name == "libopenh264";
        context->width = width;
        context->height = height;
        context->time_base = AVRational{1, fps};
        context->framerate = AVRational{fps, 1};
        context->pix_fmt = planar ? AV_PIX_FMT_YUV420P : AV_PIX_FMT_NV12;
        context->bit_rate = (int64_t)kbps * 1000;
        context->rc_max_rate = context->bit_rate;
        //  A small buffer: a key frame is not much larger than the others,
        //  so no picture waits long on the line.
        context->rc_buffer_size = (int)(tuned ? context->bit_rate / 4 : context->bit_rate * 2);
        //  A key frame every 4 seconds, and whenever the browser asks.
        context->gop_size = fps * 4;
        context->max_b_frames = 0;
        if (tuned){
            context->flags |= AV_CODEC_FLAG_LOW_DELAY;
        }
        context->color_range = AVCOL_RANGE_MPEG;
        context->colorspace = AVCOL_SPC_BT709;
        context->color_primaries = AVCOL_PRI_BT709;
        context->color_trc = AVCOL_TRC_BT709;

        AVDictionary* options = nullptr;
        if (name == "h264_mf"){
            ff.av_dict_set(&options, "hw_encoding", software_mf ? "0" : "1", 0);
            ff.av_dict_set(&options, "rate_control", "cbr", 0);
            if (tuned){
                ff.av_dict_set(&options, "scenario", "display_remoting", 0);
            }
        }else if (name == "h264_videotoolbox"){
            ff.av_dict_set(&options, "realtime", "1", 0);
            ff.av_dict_set(&options, "allow_sw", "1", 0);
            ff.av_dict_set(&options, "prio_speed", "1", 0);
        }else if (name == "h264_nvenc"){
            ff.av_dict_set(&options, "preset", "p1", 0);
            ff.av_dict_set(&options, "tune", "ull", 0);
            ff.av_dict_set(&options, "rc", "cbr", 0);
            ff.av_dict_set(&options, "zerolatency", "1", 0);
            ff.av_dict_set(&options, "delay", "0", 0);
            ff.av_dict_set(&options, "forced-idr", "1", 0);
        }else if (name == "libx264"){
            ff.av_dict_set(&options, "preset", "ultrafast", 0);
            ff.av_dict_set(&options, "tune", "zerolatency", 0);
            ff.av_dict_set(&options, "forced-idr", "1", 0);
        }
        const int result = ff.avcodec_open2(context, codec, &options);
        ff.av_dict_free(&options);
        if (result < 0){
            errors += (errors.isEmpty() ? "" : " ") + QString::fromStdString(wanted) + (tuned ? " (least delay)" : "") + ": " + ffmpeg_error_text(result);
            continue;
        }
        if (context->extradata != nullptr && context->extradata_size > 0){
            const uint8_t* extra = context->extradata;
            const size_t extra_size = (size_t)context->extradata_size;
            data->parameter_sets = extra[0] == 1
                ? avcc_to_annexb(extra, extra_size)
                : QByteArray(reinterpret_cast<const char*>(extra), (qsizetype)extra_size);
        }
        data->frame.reset(ff.av_frame_alloc());
        data->packet.reset(ff.av_packet_alloc());
        if (!data->frame || !data->packet){
            error = "out of memory.";
            return false;
        }
        AVFrame* frame = data->frame.get();
        frame->format = context->pix_fmt;
        frame->width = width;
        frame->height = height;
        frame->color_range = AVCOL_RANGE_MPEG;
        frame->colorspace = AVCOL_SPC_BT709;
        if (ff.av_frame_get_buffer(frame, 0) < 0){
            error = "out of memory.";
            return false;
        }
        m = std::move(data);
        return true;
    }
    error = errors.isEmpty()
        ? QString("this FFmpeg has no H.264 encoder for a live picture.")
        : errors;
    return false;
}

bool LiveH264::encode(const QImage& image, bool key, QByteArray& out, bool& is_key, QString& error){
    out.clear();
    is_key = false;
    if (!is_open()){
        error = "the encoder is not open.";
        return false;
    }
    const FFmpegLibrary& ff = ffmpeg_library();
    AVCodecContext* context = m->codec.get();
    AVFrame* frame = m->frame.get();

    QImage source = image;
    if (source.format() != QImage::Format_RGB32 && source.format() != QImage::Format_ARGB32){
        source = source.convertToFormat(QImage::Format_RGB32);
    }
    if (source.isNull() || source.width() < 2 || source.height() < 2){
        error = "no picture.";
        return false;
    }
    //  Scaled and made YUV in one step.
    m->sws = ff.sws_getCachedContext(
        m->sws,
        source.width(), source.height(), AV_PIX_FMT_BGRA,
        context->width, context->height, (AVPixelFormat)frame->format,
        SWS_BILINEAR, nullptr, nullptr, nullptr
    );
    if (m->sws == nullptr){
        error = "the picture could not be converted.";
        return false;
    }
    const int* bt709 = ff.sws_getCoefficients(SWS_CS_ITU709);
    ff.sws_setColorspaceDetails(m->sws, bt709, 1, bt709, 0, 0, 1 << 16, 1 << 16);
    if (ff.av_frame_make_writable(frame) < 0){
        error = "out of memory.";
        return false;
    }
    const uint8_t* planes[1] = {source.constBits()};
    const int strides[1] = {(int)source.bytesPerLine()};
    ff.sws_scale(m->sws, planes, strides, 0, source.height(), frame->data, frame->linesize);

    frame->pts = m->pts++;
    if (key){
        frame->pict_type = AV_PICTURE_TYPE_I;
        frame->flags |= AV_FRAME_FLAG_KEY;
    }else{
        frame->pict_type = AV_PICTURE_TYPE_NONE;
        frame->flags &= ~AV_FRAME_FLAG_KEY;
    }
    int result = ff.avcodec_send_frame(context, frame);
    if (result < 0 && result != AVERROR(EAGAIN)){
        error = "H.264 (" + QString::fromStdString(m->name) + "): " + ffmpeg_error_text(result);
        return false;
    }
    AVPacket* packet = m->packet.get();
    while (true){
        result = ff.avcodec_receive_packet(context, packet);
        if (result == AVERROR(EAGAIN) || result == AVERROR_EOF){
            break;
        }
        if (result < 0){
            error = "H.264 (" + QString::fromStdString(m->name) + "): " + ffmpeg_error_text(result);
            return false;
        }
        if (packet->flags & AV_PKT_FLAG_KEY){
            is_key = true;
        }
        out.append(reinterpret_cast<const char*>(packet->data), packet->size);
        ff.av_packet_unref(packet);
    }
    if (is_key && !m->parameter_sets.isEmpty()){
        //  A key frame without its SPS (the encoder gave it only once, as
        //  extradata): the browser needs it in front of each key frame.
        const std::vector<int> types = annexb_unit_types(
            reinterpret_cast<const uint8_t*>(out.constData()), (size_t)out.size()
        );
        if (std::find(types.begin(), types.end(), 7) == types.end()){
            out.prepend(m->parameter_sets);
        }
    }
    return true;
}


int run_live_h264_self_check(QString& log){
    int failed = 0;
    auto check = [&](bool ok, const QString& what){
        log += QString(ok ? "  PASSED " : "  FAILED ") + what + "\n";
        if (!ok){
            failed++;
        }
    };

    //  The parts of a picture.
    {
        QByteArray picture(120 * 1024 + 7, 'x');
        picture[0] = 1;
        const std::vector<QByteArray> messages = h264_messages(picture, true, 0x01020304, 70000);
        bool ok = messages.size() == 3;
        QByteArray joined;
        for (size_t c = 0; ok && c < messages.size(); c++){
            const uint8_t* m = reinterpret_cast<const uint8_t*>(messages[c].constData());
            ok = m[0] == 'H' && m[1] == 1 && m[2] == 0xff && m[3] == 0xff
                && m[4] == 4 && m[7] == 1 && m[8] == c && m[9] == 3;
            joined += messages[c].mid((qsizetype)H264_HEADER);
        }
        check(ok && joined == picture, "a picture of 120 kB goes in 3 parts with their header and comes back whole");
        check(h264_messages(QByteArray(), false, 1, 1).size() == 1, "an empty picture is one part");
    }

    //  The codec string and the units.
    {
        const uint8_t stream[] = {0, 0, 0, 1, 0x67, 0x42, 0xC0, 0x1F, 0xAA, 0, 0, 1, 0x68, 0xCE, 0, 0, 1, 0x65, 0x88};
        check(avc_codec_string(stream, sizeof(stream)) == "avc1.42C01F", "the codec string comes from the SPS (avc1.42C01F)");
        const std::vector<int> types = annexb_unit_types(stream, sizeof(stream));
        check(types == std::vector<int>({7, 8, 5}), "the units of a key frame are SPS, PPS and a slice");
        const uint8_t avcc[] = {1, 0x42, 0xC0, 0x1F, 0xFF, 0xE1, 0, 2, 0x67, 0x42, 1, 0, 1, 0x68};
        const QByteArray annexb = avcc_to_annexb(avcc, sizeof(avcc));
        const std::vector<int> avcc_types = annexb_unit_types(
            reinterpret_cast<const uint8_t*>(annexb.constData()), (size_t)annexb.size()
        );
        check(avcc_types == std::vector<int>({7, 8}), "a header in MP4 form (avcC) becomes SPS and PPS with start codes");
    }

    //  A real encoder of this computer, when it has one. In a thread of its
    //  own, as the program uses it (the pictures of player 2 are made in a
    //  thread). Made in the thread of the window (where COM is Qt's), Windows'
    //  encoder crashed the test program as it ended (0xC0000005).
    std::thread worker([&]{
        LiveH264 encoder;
        QString error;
        if (!encoder.open(320, 180, 60, 1000, error)){
#ifdef _WIN32
            //  Windows always has its own encoder (on the processor at least):
            //  without it player 2 gets JPEG, which is slow and stalls the sound.
            check(false, "Windows' H.264 encoder opens for player 2 (" + error + ")");
#else
            log += "  SKIPPED a real encoder: none opened here (" + error + "). Player 2 then gets JPEG.\n";
#endif
            return;
        }
        log += "  encoder: " + QString::fromStdString(encoder.name()) + "\n";
        QImage image(640, 360, QImage::Format_RGB32);
        QByteArray first;
        bool first_key = false;
        int pictures = 0;
        int64_t slowest_ms = 0;
        for (int c = 0; c < 30; c++){
            image.fill(QColor(c * 8, 255 - c * 8, 120));
            QByteArray out;
            bool key = false;
            const auto start = std::chrono::steady_clock::now();
            const bool ok = encoder.encode(image, c == 0 || c == 20, out, key, error);
            const int64_t ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start).count();
            slowest_ms = std::max(slowest_ms, ms);
            if (!ok){
                check(false, "a picture was made: " + error);
                return;
            }
            if (out.isEmpty()){
                continue;
            }
            if (pictures == 0){
                first = out;
                first_key = key;
            }
            pictures++;
        }
        check(pictures >= 25, QString("one picture out for each in (%1 of 30)").arg(pictures));
        check(first_key, "the first picture out is a key frame");
        const std::vector<int> types = annexb_unit_types(
            reinterpret_cast<const uint8_t*>(first.constData()), (size_t)first.size()
        );
        check(std::find(types.begin(), types.end(), 7) != types.end(), "the key frame has its SPS in front");
        const std::string codec = avc_codec_string(
            reinterpret_cast<const uint8_t*>(first.constData()), (size_t)first.size()
        );
        check(codec.size() == 11, "the browser gets a codec string (" + QString::fromStdString(codec) + ")");
        log += QString("  slowest picture: %1 ms\n").arg(slowest_ms);
    });
    worker.join();
    return failed;
}


}
}
}
