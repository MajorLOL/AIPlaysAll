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
#include "CommonFramework/Logging/Logger.h"
#include "AIPlaysAll_ImageShrink.h"
#include "AIPlaysAll_FFmpeg.h"
#include "AIPlaysAll_Usage.h"
#include "AIPlaysAll_PhoneH264.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


namespace{

constexpr uint32_t CODEC_H264 = 0x68323634;     //  "h264"
constexpr uint64_t FLAG_SESSION = uint64_t(1) << 63;
constexpr uint64_t FLAG_CONFIG = uint64_t(1) << 62;
constexpr uint64_t FLAG_KEY = uint64_t(1) << 61;
constexpr qsizetype MAX_PACKET = 16 * 1024 * 1024;
constexpr uint32_t MAX_SIDE = 16384;            //  of a video: more is not one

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


//  A picture in the memory of the graphics chip as the processor's decoder
//  gives it: in the computer's memory, with the two colors in planes of their
//  own, so that the pixels made of it are the same too. Null: the chip does not
//  give it back (its driver was started again, say).
AVFramePtr read_back(const AVFrame* picture){
    const FFmpegLibrary& ff = ffmpeg_library();
    AVFramePtr got(ff.av_frame_alloc());
    AVFramePtr out(ff.av_frame_alloc());
    if (!got || !out || ff.av_hwframe_transfer_data(got.get(), picture, 0) < 0 || got->format != AV_PIX_FMT_NV12){
        return nullptr;
    }
    out->format = picture->color_range == AVCOL_RANGE_JPEG ? AV_PIX_FMT_YUVJ420P : AV_PIX_FMT_YUV420P;
    out->width = picture->width;
    out->height = picture->height;
    out->color_range = picture->color_range;
    out->colorspace = picture->colorspace;
    if (ff.av_frame_get_buffer(out.get(), 0) < 0){
        return nullptr;
    }
    for (int y = 0; y < out->height; y++){
        std::memcpy(out->data[0] + (ptrdiff_t)y * out->linesize[0], got->data[0] + (ptrdiff_t)y * got->linesize[0], (size_t)out->width);
    }
    const int width = (out->width + 1) / 2;
    const int height = (out->height + 1) / 2;
    for (int y = 0; y < height; y++){
        const uint8_t* from = got->data[1] + (ptrdiff_t)y * got->linesize[1];
        uint8_t* u = out->data[1] + (ptrdiff_t)y * out->linesize[1];
        uint8_t* v = out->data[2] + (ptrdiff_t)y * out->linesize[2];
        for (int x = 0; x < width; x++){
            u[x] = from[2 * x];
            v[x] = from[2 * x + 1];
        }
    }
    return out;
}

//  To the last bit.
bool same_picture(const AVFrame* a, const AVFrame* b){
    if ((a->format != AV_PIX_FMT_YUV420P && a->format != AV_PIX_FMT_YUVJ420P) || a->format != b->format ||
        a->width != b->width || a->height != b->height || a->color_range != b->color_range || a->colorspace != b->colorspace
    ){
        return false;
    }
    for (int plane = 0; plane < 3; plane++){
        const int width = plane == 0 ? a->width : (a->width + 1) / 2;
        const int height = plane == 0 ? a->height : (a->height + 1) / 2;
        for (int y = 0; y < height; y++){
            if (std::memcmp(
                a->data[plane] + (ptrdiff_t)y * a->linesize[plane],
                b->data[plane] + (ptrdiff_t)y * b->linesize[plane], (size_t)width
            ) != 0){
                return false;
            }
        }
    }
    return true;
}

}


void FreeAVFrame::operator()(AVFrame* frame) const{
    ffmpeg_library().av_frame_free(&frame);
}

PhoneFrame::PhoneFrame(AVFramePtr frame, std::shared_ptr<std::atomic<bool>> lost)
    : m_frame(std::move(frame))
    , m_lost(std::move(lost))
    , m_width(m_frame->width)
    , m_height(m_frame->height)
{}
PhoneFrame::~PhoneFrame() = default;

bool PhoneFrame::in_memory() const{
    if (m_frame->hw_frames_ctx == nullptr){
        return true;
    }
    AVFramePtr read = read_back(m_frame.get());
    if (!read){
        if (m_lost){
            m_lost->store(true);
        }
        return false;
    }
    m_frame = std::move(read);          //  (its place in the graphics chip is free for the next ones)
    return true;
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
    if (!in_memory()){
        return QImage();
    }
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


namespace{

//  The graphics chip's own part for unpacking video, as FFmpeg reaches it.
//  (Linux has VAAPI and a Mac VideoToolbox for this: not tried yet.)
#if defined(_WIN32)
constexpr AVHWDeviceType GRAPHICS_DEVICE = AV_HWDEVICE_TYPE_D3D11VA;
constexpr AVPixelFormat GRAPHICS_FORMAT = AV_PIX_FMT_D3D11;
#else
constexpr AVHWDeviceType GRAPHICS_DEVICE = AV_HWDEVICE_TYPE_NONE;
constexpr AVPixelFormat GRAPHICS_FORMAT = AV_PIX_FMT_NONE;
#endif
//  Its pictures stay in a fixed number of places in its memory: those that the
//  video looks back at, what FFmpeg needs, and so many for the pictures that
//  were given and not looked at yet.
constexpr int GRAPHICS_EXTRA = 8;
constexpr int GRAPHICS_FFMPEG = 3;
constexpr int H264_MOST_REFERENCES = 16;

class FFmpegH264 : public H264Unpacker{
public:
    virtual ~FFmpegH264() override{
        const FFmpegLibrary& ff = ffmpeg_library();
        if (m_packet != nullptr){
            ff.av_packet_free(&m_packet);
        }
        if (m_codec != nullptr){
            ff.avcodec_free_context(&m_codec);
        }
    }

    //  "graphics": the graphics chip (null: the processor).
    bool open(AVBufferRef* graphics, QString& error){
        const FFmpegLibrary& ff = ffmpeg_library();
        const AVCodec* codec = ff.avcodec_find_decoder(AV_CODEC_ID_H264);
        if (codec == nullptr){
            error = "the FFmpeg of Qt has no H.264 decoder";
            return false;
        }
        m_codec = ff.avcodec_alloc_context3(codec);
        m_packet = ff.av_packet_alloc();
        m_frame.reset(ff.av_frame_alloc());
        if (m_codec == nullptr || m_packet == nullptr || !m_frame){
            error = "out of memory for the H.264 decoder";
            return false;
        }
        //  No delay: each packet is a whole picture, and it comes out the moment it
        //  is unpacked. One thread: more threads unpack several pictures at once
        //  and so hold each one back (frame threading).
        m_codec->flags |= AV_CODEC_FLAG_LOW_DELAY;
        m_codec->thread_count = 1;
        if (graphics != nullptr){
            m_codec->hw_device_ctx = ff.av_buffer_ref(graphics);
            m_codec->get_format = graphics_format;
            m_codec->extra_hw_frames = GRAPHICS_EXTRA;
            //  A chip says that it does "Main" and "High"; the plain "Baseline" of
            //  some phones is a part of those. Whether its pictures are right is
            //  seen from the pictures.
            m_codec->hwaccel_flags |= AV_HWACCEL_FLAG_ALLOW_PROFILE_MISMATCH;
        }
        const int result = ff.avcodec_open2(m_codec, codec, nullptr);
        if (result < 0){
            error = "the H.264 decoder did not open: " + ffmpeg_error_text(result);
            return false;
        }
        return true;
    }

    virtual int unpack(const QByteArray& bytes, bool key, std::vector<AVFramePtr>& pictures) override{
        const FFmpegLibrary& ff = ffmpeg_library();
        int result = ff.av_new_packet(m_packet, (int)bytes.size());
        if (result < 0){
            return result;
        }
        std::memcpy(m_packet->data, bytes.constData(), (size_t)bytes.size());
        if (key){
            m_packet->flags |= AV_PKT_FLAG_KEY;
        }
        result = ff.avcodec_send_packet(m_codec, m_packet);
        ff.av_packet_unref(m_packet);
        if (result < 0 && result != AVERROR(EAGAIN)){
            return result;
        }
        for (;;){
            result = ff.avcodec_receive_frame(m_codec, m_frame.get());
            if (result == AVERROR(EAGAIN) || result == AVERROR_EOF){
                return 0;
            }
            if (result < 0){
                return result;
            }
            if (m_frame->width <= 0 || m_frame->height <= 0){
                ff.av_frame_unref(m_frame.get());
                continue;
            }
            //  The picture goes with its own AVFrame; the decoder gets a new one.
            AVFramePtr next(ff.av_frame_alloc());
            if (!next){
                return AVERROR(ENOMEM);
            }
            pictures.push_back(std::move(m_frame));
            m_frame = std::move(next);
        }
    }

private:
    //  FFmpeg asks which of these the pictures are to be. Not the graphics chip's
    //  (it cannot do this video): an error, and the processor goes on.
    static AVPixelFormat graphics_format(AVCodecContext* codec, const AVPixelFormat* formats){
        for (; *formats != AV_PIX_FMT_NONE; formats++){
            if (*formats == GRAPHICS_FORMAT){
                make_places(codec);
                return *formats;
            }
        }
        return AV_PIX_FMT_NONE;
    }
    //  FFmpeg by itself takes places for the 16 pictures that H.264 may look back
    //  at. A phone's video looks back at one or a few, and says how many: 12 MB
    //  instead of 26 for a picture of 704 x 880.
    static void make_places(AVCodecContext* codec){
        const FFmpegLibrary& ff = ffmpeg_library();
        AVBufferRef* places = nullptr;
        if (ff.avcodec_get_hw_frames_parameters(codec, codec->hw_device_ctx, GRAPHICS_FORMAT, &places) < 0){
            return;
        }
        AVHWFramesContext* context = reinterpret_cast<AVHWFramesContext*>(places->data);
        context->initial_pool_size += GRAPHICS_FFMPEG - H264_MOST_REFERENCES + std::clamp(codec->refs, 1, H264_MOST_REFERENCES);
        if (ff.av_hwframe_ctx_init(places) < 0){
            ff.av_buffer_unref(&places);        //  (FFmpeg makes its own)
            return;
        }
        ff.av_buffer_unref(&codec->hw_frames_ctx);
        codec->hw_frames_ctx = places;
    }

    AVCodecContext* m_codec = nullptr;
    AVPacket* m_packet = nullptr;
    AVFramePtr m_frame;
};

//  The graphics chip for every decoder of the program: opened the first time (it
//  takes some memory), and never again once something went wrong.
struct GraphicsChip{
    std::mutex lock;
    bool tried = false;
    AVBufferRef* device = nullptr;
    QString off;                    //  why it is not used (empty: it is)
    bool told = false;              //  that it is used

    //  (The lock is held.)
    void turn_off(const QString& why){
        if (!off.isEmpty()){
            return;
        }
        off = why;
        if (device != nullptr){
            ffmpeg_library().av_buffer_unref(&device);
        }
        global_logger_tagged().log("Phone: the processor unpacks the video, not the graphics chip: " + why.toStdString() + ".");
    }
};
GraphicsChip& graphics_chip(){
    static GraphicsChip* chip = new GraphicsChip();     //  (as the libraries themselves: until the program ends)
    return *chip;
}

class GraphicsH264 : public FFmpegH264{
public:
    virtual void trusted() override{
        GraphicsChip& chip = graphics_chip();
        std::lock_guard<std::mutex> lock(chip.lock);
        if (!chip.told){
            chip.told = true;
            global_logger_tagged().log(
                "Phone: the graphics chip unpacks the video from here on: its first " +
                std::to_string(ScrcpyH264Decoder::SAME_PICTURES) + " pictures were the same as the processor's."
            );
        }
    }
    virtual void give_up(const QString& why) override{
        GraphicsChip& chip = graphics_chip();
        std::lock_guard<std::mutex> lock(chip.lock);
        chip.turn_off(why);
    }
};

}


std::unique_ptr<H264Unpacker> processor_h264(QString& error){
    const FFmpegLibrary& ff = ffmpeg_library();
    if (!ff.ok){
        error = ff.error;
        return nullptr;
    }
    std::unique_ptr<FFmpegH264> out(new FFmpegH264());
    if (!out->open(nullptr, error)){
        return nullptr;
    }
    return out;
}

std::unique_ptr<H264Unpacker> graphics_h264(QString& error){
    const FFmpegLibrary& ff = ffmpeg_library();
    if (!ff.ok){
        error = ff.error;
        return nullptr;
    }
    if constexpr (GRAPHICS_DEVICE == AV_HWDEVICE_TYPE_NONE){
        error = "only on Windows";
        return nullptr;
    }else{
        GraphicsChip& chip = graphics_chip();
        std::lock_guard<std::mutex> lock(chip.lock);
        if (!chip.tried){
            chip.tried = true;
            const int result = ff.av_hwdevice_ctx_create(&chip.device, GRAPHICS_DEVICE, nullptr, nullptr, 0);
            if (result < 0){
                chip.device = nullptr;
                chip.turn_off("this computer has no D3D11VA (" + ffmpeg_error_text(result) + ")");
            }
        }
        std::unique_ptr<GraphicsH264> out;
        if (chip.off.isEmpty()){
            out.reset(new GraphicsH264());
            QString why;
            if (!out->open(chip.device, why)){
                out.reset();
                chip.turn_off(why);
            }
        }
        error = chip.off;
        return out;
    }
}


ScrcpyH264Decoder::ScrcpyH264Decoder(GraphicsFn graphics)
    : m_graphics_from(std::move(graphics))
    , m_lost(std::make_shared<std::atomic<bool>>(false))
{}

ScrcpyH264Decoder::~ScrcpyH264Decoder() = default;

bool ScrcpyH264Decoder::open(QString& error){
    if (!m_processor && !m_graphics){
        m_processor = processor_h264(error);
    }
    return m_processor != nullptr || m_graphics != nullptr;
}

bool ScrcpyH264Decoder::feed(const char* data, qsizetype size, const PictureFn& picture, QString& error){
    m_buffer.append(data, size);
    qsizetype at = 0;
    if (!m_header){
        if (m_buffer.size() < 4){
            return true;
        }
        const uint32_t codec = read32(m_buffer.constData());
        if (codec != CODEC_H264){
            error = QString("the video is not H.264 (codec 0x%1)").arg(codec, 8, 16, QChar('0'));
            return false;
        }
        m_header = true;
        at = 4;
    }
    while (m_buffer.size() - at >= 12){
        const uint64_t flags = read64(m_buffer.constData() + at);
        if (flags & FLAG_SESSION){
            const uint32_t width = read32(m_buffer.constData() + at + 4);
            const uint32_t height = read32(m_buffer.constData() + at + 8);
            if (width == 0 || height == 0 || width > MAX_SIDE || height > MAX_SIDE){
                error = QString("the video says that it is %1 x %2").arg(width).arg(height);
                return false;
            }
            m_video_width = (int)width;
            m_video_height = (int)height;
            at += 12;
            continue;
        }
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
            if (packet != m_last_config){
                //  Another video (the phone was turned, or folded open): the
                //  graphics chip's pictures are compared again. Both start with
                //  it: a decoder that still has the last picture of the video
                //  before gives one more than the other.
                m_last_config = packet;
                if (!m_graphics_off){
                    m_processor.reset();
                    m_graphics.reset();
                    m_same = 0;
                }
            }
            continue;
        }
        QByteArray whole = packet;
        bool key = (flags & FLAG_KEY) != 0;
        if (!m_config.isEmpty()){
            //  (What comes after them is always a picture of its own.)
            key = true;
            whole = m_config + packet;
            m_config.clear();
        }
        if (!decode(whole, key, picture, error)){
            return false;
        }
    }
    m_buffer.remove(0, at);
    return true;
}

//  The video can be unpacked from here on: whoever has to take part starts.
bool ScrcpyH264Decoder::start_at_key_frame(QString& error){
    if (!m_processor && m_same < SAME_PICTURES){
        m_processor = processor_h264(error);
        if (!m_processor){
            return false;
        }
    }
    if (!m_graphics && !m_graphics_off){
        QString why;
        m_graphics = m_graphics_from(why);
        m_graphics_off = m_graphics == nullptr;
    }
    return true;
}

void ScrcpyH264Decoder::stop_graphics(const QString& why){
    if (m_graphics){
        m_graphics->give_up(why);
        m_graphics.reset();
    }
    m_graphics_off = true;
    m_same = 0;
}

bool ScrcpyH264Decoder::graphics_lost(){
    if (!m_lost->load()){
        return false;
    }
    stop_graphics("a picture could not be read back from it");
    return true;
}

//  Both unpacked the same packet. H.264 says to the last bit which picture that
//  gives: there is no "nearly the same".
void ScrcpyH264Decoder::compare(
    const std::vector<AVFramePtr>& right, int right_result,
    const std::vector<AVFramePtr>& its, int its_result
){
    if (its_result < 0 && right_result >= 0){
        stop_graphics("it cannot unpack this video (" + ffmpeg_error_text(its_result) + ")");
        return;
    }
    if (its.size() != right.size()){
        stop_graphics(QString("it gave %1 pictures where the processor gave %2").arg(its.size()).arg(right.size()));
        return;
    }
    for (size_t c = 0; c < right.size(); c++){
        AVFramePtr read;
        if (its[c]->hw_frames_ctx != nullptr){
            //  (It has to be this thread that reads back the first picture of a
            //  video: FFmpeg 7.1 makes its copy in memory then, and keeps the
            //  chip locked for all other threads when that fails.)
            read = read_back(its[c].get());
            if (!read){
                stop_graphics("its pictures cannot be read back");
                return;
            }
        }
        if (!same_picture(right[c].get(), read ? read.get() : its[c].get())){
            stop_graphics("it gave another picture than the processor");
            return;
        }
        m_same++;
    }
    if (m_same >= SAME_PICTURES){
        m_processor.reset();
        m_graphics->trusted();
    }
}

bool ScrcpyH264Decoder::decode(const QByteArray& bytes, bool key, const PictureFn& picture, QString& error){
    const auto started = std::chrono::steady_clock::now();
    if (key && !start_at_key_frame(error)){
        return false;
    }
    std::vector<AVFramePtr> pictures;
    bool from_graphics = false;
    int result = 0;
    if (m_processor){
        result = m_processor->unpack(bytes, key, pictures);
        if (result == AVERROR(ENOMEM)){
            error = "out of memory for the H.264 decoder";
            return false;
        }
        //  (Another error is a damaged picture, or one before the first key
        //  frame: the next ones still come.)
    }
    if (m_graphics){
        std::vector<AVFramePtr> its;
        const int its_result = m_graphics->unpack(bytes, key, its);
        if (m_processor){
            compare(pictures, result, its, its_result);
        }else if (its_result < 0){
            //  (Also "invalid data": FFmpeg says that when there is no place left
            //  for a picture, and a video over USB does not get damaged.)
            m_lost->store(true);
            error = "the graphics chip stopped unpacking the video (" + ffmpeg_error_text(its_result) + ")";
            stop_graphics("it stopped (" + ffmpeg_error_text(its_result) + ")");
            return false;
        }else{
            pictures = std::move(its);
            from_graphics = true;
        }
    }
    const double msec = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - started).count();
    for (AVFramePtr& frame : pictures){
        m_pictures++;
        m_graphics_pictures += from_graphics ? 1 : 0;
        picture(std::make_shared<PhoneFrame>(std::move(frame), from_graphics ? m_lost : nullptr), msec);
    }
    return true;
}


}
}
