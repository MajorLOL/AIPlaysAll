/*  AIPlaysAll Direct Stream: to Twitch without OBS
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstring>
#include <deque>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>
#include <QAudioDevice>
#include <QAudioFormat>
#include <QAudioSource>
#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QIODevice>
#include <QLibrary>
#include <QLibraryInfo>
#include <QMediaDevices>
#include <QTimer>
#include <QVideoFrame>
#include <QVideoFrameFormat>
#include "Common/Cpp/Color.h"
#include "Common/Cpp/Json/JsonValue.h"
#include "CommonFramework/Environment/Environment.h"
#include "CommonFramework/GlobalAutoPaths.h"
#include "CommonFramework/GlobalSettingsPanel.h"
#include "CommonFramework/Logging/Logger.h"
#include "AIPlaysAll/Assistant/Assistant_Settings.h"
#include "AIPlaysAll_Avatar.h"
#include "AIPlaysAll_CaptureCards.h"
#include "AIPlaysAll_Commentary.h"
#include "AIPlaysAll_Language.h"
#include "AIPlaysAll_Mobile.h"
#include "AIPlaysAll_PoolThread.h"
#include "AIPlaysAll_TwitchStream.h"
#include "AIPlaysAll_DirectStreamScene.h"
#include "AIPlaysAll_StreamFrames.h"
#include "AIPlaysAll_StreamPixels.h"
#include "AIPlaysAll_DirectStream.h"
#include "AIPlaysAll_Usage.h"

//  FFmpeg 9.0 (the headers of 3rdParty/FFmpeg-9.0; the libraries are the
//  ones of Qt Multimedia, loaded when they are needed).
#include "AIPlaysAll_FFmpeg.h"
#include "AIPlaysAll_OpenH264.h"
#include "AIPlaysAll_X264Process.h"

//#include <iostream>
//using std::cout;
//using std::endl;

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace DirectStream{



//  ---------------------------------------------------------------------
//  The settings
//  ---------------------------------------------------------------------

namespace{

const char* const SETTINGS_FILE = "AIPlaysAll-DirectStream.json";
const char* const KEY_FILE = "AIPlaysAll-DirectStream-Key.json";

//  The sound of the stream.
const int AUDIO_RATE = 48000;
const int AUDIO_CHANNELS = 2;

//  A picture of the card no older than this counts as "there is a picture".
const int64_t PICTURE_RECENT_MS = 3000;
//  Between two tries after the connection was lost.
const int RETRY_MS = 5000;
//  How long the network may keep FFmpeg waiting.
const char* const NETWORK_TIMEOUT_US = "10000000";

int64_t now_ms(){
    return QDateTime::currentMSecsSinceEpoch();
}
//  The clock of the pictures (AIPlaysAll_StreamFrames.h).
int64_t steady_us(std::chrono::steady_clock::time_point time){
    return std::chrono::duration_cast<std::chrono::microseconds>(time.time_since_epoch()).count();
}

QString settings_file(){
    return QString::fromStdString(SETTINGS_PATH()) + SETTINGS_FILE;
}
Assistant::SecretStore make_key_store(){
    return Assistant::SecretStore(QString::fromStdString(SETTINGS_PATH()) + KEY_FILE);
}

void log_line(const std::string& text, bool problem = false){
    direct_debug().add(text, problem);
    global_logger_tagged().log("Stream without OBS: " + text, problem ? COLOR_RED : COLOR_BLUE);
}

}


QualitySpec quality_spec(Quality quality){
    switch (quality){
    case Quality::HD720_30:
        return {1280, 720, 30, 3000, 160};
    case Quality::HD720_60:
        return {1280, 720, 60, 4500, 160};
    case Quality::HD1080_30:
        return {1920, 1080, 30, 4500, 160};
    case Quality::HD1080_60:
        return {1920, 1080, 60, 6000, 160};
    }
    return {1280, 720, 30, 3000, 160};
}


DirectStreamOption::DirectStreamOption()
    : GroupOption(
        "Stream (experimental)",
        LockMode::UNLOCK_WHILE_RUNNING,
        GroupOption::EnableMode::ALWAYS_ENABLED, false
    )
    , SERVER(
        false,
        "<b>Server:</b><br>Twitch's ingest. The standard one picks the nearest server by itself.",
        LockMode::UNLOCK_WHILE_RUNNING,
        TWITCH_SERVER,
        TWITCH_SERVER
    )
    , QUALITY(
        "<b>Quality of the stream:</b><br>Higher needs a faster internet upload.",
        {
            {Quality::HD720_30,     "720p30",   "720p, 30 fps, 3000 kbps (light)"},
            {Quality::HD720_60,     "720p60",   "720p, 60 fps, 4500 kbps"},
            {Quality::HD1080_30,    "1080p30",  "1080p, 30 fps, 4500 kbps"},
            {Quality::HD1080_60,    "1080p60",  "1080p, 60 fps, 6000 kbps (heavy)"},
        },
        LockMode::UNLOCK_WHILE_RUNNING,
        Quality::HD720_30
    )
    , ENCODER(
        "<b>Encoder:</b><br>Automatic: the graphics chip (Intel QuickSync, NVIDIA, AMD), else the processor.",
        {
            {EncoderChoice::AUTOMATIC,  "auto",     "Automatic (graphics chip first)"},
            {EncoderChoice::PROCESSOR,  "cpu",      "The processor only"},
        },
        LockMode::UNLOCK_WHILE_RUNNING,
        EncoderChoice::AUTOMATIC
    )
    , PICTURE(
        "<b>The game on the stream:</b><br>Automatic: the capture card while it gives pictures, else the phone "
        "(the Android phone of the setup, on this computer's USB).",
        {
            {PictureChoice::AUTOMATIC,      "auto",     "Automatic (capture card, else the phone)"},
            {PictureChoice::CAPTURE_CARD,   "card",     "The capture card"},
            {PictureChoice::PHONE,          "phone",    "The phone"},
        },
        LockMode::UNLOCK_WHILE_RUNNING,
        PictureChoice::AUTOMATIC
    )
    , SOUND(
        "<b>Sound of the capture card:</b><br>Off: the stream is silent.",
        LockMode::UNLOCK_WHILE_RUNNING,
        true
    )
    , OVERLAY(
        "<b>Overlay of the chat's game:</b><br>The vote, the detour and its timer on the picture, while a "
        "program reads the chat.",
        LockMode::UNLOCK_WHILE_RUNNING,
        true
    )
    , CHAT(
        "<b>Chat column:</b><br>The chat of the channel (tab Settings) as a column on the right, the game "
        "next to it. Read without an account; what a moderator deletes leaves the column too.",
        LockMode::UNLOCK_WHILE_RUNNING,
        true
    )
    , ASK_BEFORE_STOP(
        "<b>Ask before the stream stops:</b><br>A click on the live button in the side bar asks first.",
        LockMode::UNLOCK_WHILE_RUNNING,
        true
    )
    , STOP_AFTER_ERROR(
        "<b>Stop the stream when a program stops by an error:</b><br>The stream shows the error for 30 seconds "
        "(the card \"PAUSED\"), then stops. Not when the program starts again by itself after the error "
        "(\"Start again by itself after an error\" of the Auto Story): only when it does not, or when that "
        "restart stops too. Never after Stop or a finished program, and not when another program starts within "
        "those 30 seconds.",
        LockMode::UNLOCK_WHILE_RUNNING,
        false
    )
    , SECOND(
        "<b>Also stream to:</b><br>The same stream, at the same time as Twitch. It takes no extra work of the "
        "processor, but twice the upload.",
        {
            {SecondChoice::NONE,        "none",     "Nowhere else"},
            {SecondChoice::YOUTUBE,     "youtube",  "YouTube"},
            {SecondChoice::OTHER,       "other",    "Another server (Kick, Facebook or your own)"},
        },
        LockMode::UNLOCK_WHILE_RUNNING,
        SecondChoice::NONE
    )
    , SECOND_SERVER(
        false,
        "<b>Address of the other server:</b><br>That site shows it next to the stream key. It starts with rtmps:// "
        "or rtmp://.",
        LockMode::UNLOCK_WHILE_RUNNING,
        "",
        "rtmps://..."
    )
{
    PA_ADD_OPTION(SERVER);
    PA_ADD_OPTION(QUALITY);
    PA_ADD_OPTION(ENCODER);
    PA_ADD_OPTION(PICTURE);
    PA_ADD_OPTION(SOUND);
    PA_ADD_OPTION(OVERLAY);
    PA_ADD_OPTION(CHAT);
    PA_ADD_OPTION(ASK_BEFORE_STOP);
    PA_ADD_OPTION(STOP_AFTER_ERROR);
    PA_ADD_OPTION(SECOND);
    PA_ADD_OPTION(SECOND_SERVER);

    DirectStreamOption::on_config_value_changed(this);
    SECOND.add_listener(*this);
}
DirectStreamOption::~DirectStreamOption(){
    SECOND.remove_listener(*this);
}
void DirectStreamOption::on_config_value_changed(void*){
    SECOND_SERVER.set_visibility(
        SECOND == SecondChoice::OTHER ? ConfigOptionState::ENABLED : ConfigOptionState::HIDDEN
    );
}

DirectStreamOption& direct_settings(){
    static DirectStreamOption* settings = []{
        DirectStreamOption* option = new DirectStreamOption();
        try{
            if (QFileInfo::exists(settings_file())){
                option->load_json(load_json_file(settings_file().toStdString()));
            }
        }catch (...){
            global_logger_tagged().log("Stream without OBS: its settings could not be read; the standard ones are used.", COLOR_ORANGE);
        }
        return option;
    }();
    return *settings;
}
void save_direct_settings(){
    try{
        QDir().mkpath(QString::fromStdString(SETTINGS_PATH()));
        direct_settings().to_json().dump(settings_file().toStdString());
    }catch (...){
        global_logger_tagged().log("Stream without OBS: its settings could not be written.", COLOR_RED);
    }
}


QString stream_key(){
    return make_key_store().get(Assistant::Secret::TWITCH_STREAM_KEY);
}
bool set_stream_key(const QString& key, QString& error){
    Assistant::SecretStore store = make_key_store();
    return store.set(Assistant::Secret::TWITCH_STREAM_KEY, key.trimmed(), error);
}

QString second_stream_key(){
    return make_key_store().get(Assistant::Secret::SECOND_STREAM_KEY);
}
bool set_second_stream_key(const QString& key, QString& error){
    Assistant::SecretStore store = make_key_store();
    return store.set(Assistant::Secret::SECOND_STREAM_KEY, key.trimmed(), error);
}
QString second_server(SecondChoice choice, const QString& other){
    switch (choice){
    case SecondChoice::NONE:
        return QString();
    case SecondChoice::YOUTUBE:
        return YOUTUBE_SERVER;
    case SecondChoice::OTHER:
        return other.trimmed();
    }
    return QString();
}
QString second_name(SecondChoice choice){
    switch (choice){
    case SecondChoice::NONE:
        return QString();
    case SecondChoice::YOUTUBE:
        return "YouTube";
    case SecondChoice::OTHER:
        return tr_ui("The other server");
    }
    return QString();
}

QString ingest_url(const QString& server, const QString& key){
    QString base = server.trimmed();
    const QString secret = key.trimmed();
    if (base.isEmpty() || secret.isEmpty()){
        return QString();
    }
    while (base.endsWith('/')){
        base.chop(1);
    }
    return base + "/" + secret;
}
QString shown_url(const QString& server){
    QString base = server.trimmed();
    while (base.endsWith('/')){
        base.chop(1);
    }
    return base + "/<stream key>";
}

Twitch::DebugLog& direct_debug(){
    static Twitch::DebugLog log;
    return log;
}

QString state_text(State state){
    switch (state){
    case State::OFF:            return tr_ui("Not live");
    case State::STARTING:       return tr_ui("Starting...");
    case State::LIVE:           return tr_ui("Live");
    case State::RECONNECTING:   return tr_ui("Reconnecting...");
    case State::STOPPING:       return tr_ui("Stopping...");
    }
    return QString();
}
bool is_on_air(State state){
    return state == State::LIVE || state == State::RECONNECTING;
}



//  ---------------------------------------------------------------------
//  FFmpeg, loaded when it is needed
//  ---------------------------------------------------------------------

namespace{

//  (AIPlaysAll_FFmpeg: the libraries are shared with the phone's picture)
using FFmpeg = FFmpegLibrary;
const FFmpeg& ffmpeg(){
    return ffmpeg_library();
}
QString ff_error(int code){
    return ffmpeg_error_text(code);
}

}



//  ---------------------------------------------------------------------
//  Annex B
//  ---------------------------------------------------------------------

QByteArray annexb_parameter_sets(const uint8_t* data, size_t size){
    //  The units: each starts after 00 00 01 (or 00 00 00 01).
    struct Unit{
        size_t start;
        size_t end;
    };
    std::vector<Unit> units;
    size_t c = 0;
    while (c + 3 <= size){
        if (data[c] == 0 && data[c + 1] == 0 && data[c + 2] == 1){
            if (!units.empty()){
                size_t end = c;
                while (end > units.back().start && data[end - 1] == 0){
                    end--;
                }
                units.back().end = end;
            }
            units.push_back({c + 3, size});
            c += 3;
            continue;
        }
        c++;
    }
    QByteArray out;
    const char start_code[4] = {0, 0, 0, 1};
    for (const Unit& unit : units){
        if (unit.end <= unit.start){
            continue;
        }
        const int type = data[unit.start] & 0x1f;
        if (type == 7 || type == 8){       //  SPS, PPS
            out.append(start_code, 4);
            out.append(reinterpret_cast<const char*>(data + unit.start), static_cast<qsizetype>(unit.end - unit.start));
        }
    }
    return out;
}



//  ---------------------------------------------------------------------
//  The sound of the card
//  ---------------------------------------------------------------------

namespace{

//  What the QAudioSource writes: kept as float, interleaved, until the
//  thread of the stream takes it. Any thread.
class SoundBuffer : public QIODevice{
public:
    void set_format(const QAudioFormat& format){
        std::lock_guard<std::mutex> lg(m_lock);
        m_format = format;
        m_samples.clear();
    }
    int rate() const{
        std::lock_guard<std::mutex> lg(m_lock);
        return m_format.sampleRate();
    }
    int channels() const{
        std::lock_guard<std::mutex> lg(m_lock);
        return m_format.channelCount();
    }
    //  All that came since the last time (interleaved).
    std::vector<float> take(){
        std::lock_guard<std::mutex> lg(m_lock);
        std::vector<float> out;
        out.swap(m_samples);
        return out;
    }
    void clear(){
        std::lock_guard<std::mutex> lg(m_lock);
        m_samples.clear();
    }
    int64_t last_ms() const{
        return m_last_ms.load();
    }

protected:
    virtual qint64 readData(char*, qint64) override{
        return -1;
    }
    virtual qint64 writeData(const char* data, qint64 bytes) override{
        std::lock_guard<std::mutex> lg(m_lock);
        m_last_ms.store(now_ms());
        switch (m_format.sampleFormat()){
        case QAudioFormat::UInt8:
            for (qint64 c = 0; c < bytes; c++){
                m_samples.push_back(((float)(unsigned char)data[c] - 128.0f) / 128.0f);
            }
            break;
        case QAudioFormat::Int16:
            for (qint64 c = 0; c + 1 < bytes; c += 2){
                int16_t sample;
                std::memcpy(&sample, data + c, 2);
                m_samples.push_back((float)sample / 32768.0f);
            }
            break;
        case QAudioFormat::Int32:
            for (qint64 c = 0; c + 3 < bytes; c += 4){
                int32_t sample;
                std::memcpy(&sample, data + c, 4);
                m_samples.push_back((float)((double)sample / 2147483648.0));
            }
            break;
        case QAudioFormat::Float:
            for (qint64 c = 0; c + 3 < bytes; c += 4){
                float sample;
                std::memcpy(&sample, data + c, 4);
                m_samples.push_back(sample);
            }
            break;
        default:
            break;
        }
        //  At most a few seconds, when nobody takes it.
        const size_t most = (size_t)std::max(1, m_format.sampleRate()) * (size_t)std::max(1, m_format.channelCount()) * 3;
        if (m_samples.size() > most){
            m_samples.erase(m_samples.begin(), m_samples.begin() + (std::ptrdiff_t)(m_samples.size() - most));
        }
        return bytes;
    }

private:
    mutable std::mutex m_lock;
    QAudioFormat m_format;
    std::vector<float> m_samples;
    std::atomic<int64_t> m_last_ms{0};
};

}



//  ---------------------------------------------------------------------
//  The picture of the card
//  ---------------------------------------------------------------------

namespace{

std::mutex g_frame_lock;
StreamFrames<QVideoFrame> g_frames;
std::atomic<int64_t> g_frame_ms{0};
//  A stream runs: offer() keeps the frames.
std::atomic<bool> g_wanted{false};

//  The pixel format of FFmpeg for a frame of Qt. NONE: not taken.
//  "swap": the planes U and V are the other way round (YV12).
AVPixelFormat av_format_of(QVideoFrameFormat::PixelFormat format, bool& swap){
    swap = false;
    switch (format){
    case QVideoFrameFormat::Format_NV12:        return AV_PIX_FMT_NV12;
    case QVideoFrameFormat::Format_NV21:        return AV_PIX_FMT_NV21;
    case QVideoFrameFormat::Format_YUV420P:     return AV_PIX_FMT_YUV420P;
    case QVideoFrameFormat::Format_YV12:        swap = true; return AV_PIX_FMT_YUV420P;
    case QVideoFrameFormat::Format_YUV422P:     return AV_PIX_FMT_YUV422P;
    case QVideoFrameFormat::Format_YUYV:        return AV_PIX_FMT_YUYV422;
    case QVideoFrameFormat::Format_UYVY:        return AV_PIX_FMT_UYVY422;
    case QVideoFrameFormat::Format_P010:        return AV_PIX_FMT_P010LE;
    case QVideoFrameFormat::Format_ARGB8888:
    case QVideoFrameFormat::Format_ARGB8888_Premultiplied:
                                                return AV_PIX_FMT_ARGB;
    case QVideoFrameFormat::Format_XRGB8888:    return AV_PIX_FMT_0RGB;
    case QVideoFrameFormat::Format_BGRA8888:
    case QVideoFrameFormat::Format_BGRA8888_Premultiplied:
                                                return AV_PIX_FMT_BGRA;
    case QVideoFrameFormat::Format_BGRX8888:    return AV_PIX_FMT_BGR0;
    case QVideoFrameFormat::Format_ABGR8888:    return AV_PIX_FMT_ABGR;
    case QVideoFrameFormat::Format_XBGR8888:    return AV_PIX_FMT_0BGR;
    case QVideoFrameFormat::Format_RGBA8888:    return AV_PIX_FMT_RGBA;
    case QVideoFrameFormat::Format_RGBX8888:    return AV_PIX_FMT_RGB0;
    default:                                    return AV_PIX_FMT_NONE;
    }
}
bool is_rgb(AVPixelFormat format){
    switch (format){
    case AV_PIX_FMT_ARGB:
    case AV_PIX_FMT_0RGB:
    case AV_PIX_FMT_BGRA:
    case AV_PIX_FMT_BGR0:
    case AV_PIX_FMT_ABGR:
    case AV_PIX_FMT_0BGR:
    case AV_PIX_FMT_RGBA:
    case AV_PIX_FMT_RGB0:
        return true;
    default:
        return false;
    }
}

//  The largest even size of "width" x "height" that fits in "out_width" x
//  "out_height", in the middle (x and y even too).
void fit(int width, int height, int out_width, int out_height, int& x, int& y, int& w, int& h){
    if (width <= 0 || height <= 0){
        x = y = 0;
        w = out_width;
        h = out_height;
        return;
    }
    if ((int64_t)width * out_height >= (int64_t)height * out_width){
        w = out_width;
        h = (int)((int64_t)out_width * height / width);
    }else{
        h = out_height;
        w = (int)((int64_t)out_height * width / height);
    }
    w = std::max(2, w & ~1);
    h = std::max(2, h & ~1);
    x = ((out_width - w) / 2) & ~1;
    y = ((out_height - h) / 2) & ~1;
}

void fill_black(AVFrame* frame){
    for (int row = 0; row < frame->height; row++){
        std::memset(frame->data[0] + (ptrdiff_t)row * frame->linesize[0], 16, (size_t)frame->width);
    }
    for (int row = 0; row < frame->height / 2; row++){
        std::memset(frame->data[1] + (ptrdiff_t)row * frame->linesize[1], 128, (size_t)frame->width);
    }
}

//  Makes the frames of the card (or the pictures of the phone) NV12, in the
//  part "area" of the picture of the stream.
class Scaler{
public:
    ~Scaler(){
        if (m_context != nullptr){
            ffmpeg().sws_freeContext(m_context);
        }
    }
    //  False: this frame could not be used ("problem" says why, once).
    bool scale(const QVideoFrame& source, AVFrame* out, const QRect& area, QString& problem){
        QVideoFrame frame = source;
        bool swap = false;
        const AVPixelFormat format = av_format_of(frame.pixelFormat(), swap);
        if (format == AV_PIX_FMT_NONE){
            problem = QString("the card gives its pictures as %1, which this cannot take yet.")
                .arg(QVideoFrameFormat::pixelFormatToString(frame.pixelFormat()));
            return false;
        }
        if (!frame.map(QVideoFrame::ReadOnly)){
            problem = "a picture of the card could not be read.";
            return false;
        }
#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
        const bool full_range = frame.surfaceFormat().colorRange() == QVideoFrameFormat::ColorRange_Full;
#else
        const bool full_range = false;
#endif
        const uint8_t* planes[4] = {};
        int strides[4] = {};
        const int count = std::min(frame.planeCount(), 3);
        for (int c = 0; c < count; c++){
            planes[c] = frame.bits(c);
            strides[c] = frame.bytesPerLine(c);
        }
        if (swap){
            std::swap(planes[1], planes[2]);
            std::swap(strides[1], strides[2]);
        }
        const bool ok = scale_planes(format, planes, strides, frame.width(), frame.height(), full_range, out, area, problem);
        frame.unmap();
        return ok;
    }
    //  A picture of the phone (any format of QImage).
    bool scale(const QImage& source, AVFrame* out, const QRect& area, QString& problem){
        const QImage image = source.format() == QImage::Format_RGB32 || source.format() == QImage::Format_ARGB32
            ? source
            : source.convertToFormat(QImage::Format_RGB32);
        if (image.isNull()){
            problem = "a picture of the phone could not be read.";
            return false;
        }
        //  0xffRRGGBB in memory: B, G, R, A.
        const uint8_t* planes[4] = {image.constBits(), nullptr, nullptr, nullptr};
        int strides[4] = {(int)image.bytesPerLine(), 0, 0, 0};
        return scale_planes(AV_PIX_FMT_BGR0, planes, strides, image.width(), image.height(), true, out, area, problem);
    }

private:
    bool scale_planes(
        AVPixelFormat format, const uint8_t* const planes[4], const int strides[4],
        int width, int height, bool full_range,
        AVFrame* out, const QRect& area, QString& problem
    ){
        const FFmpeg& ff = ffmpeg();
        const int area_x = std::max(0, area.x()) & ~1;
        const int area_y = std::max(0, area.y()) & ~1;
        const int area_w = std::min(area.width(), out->width - area_x);
        const int area_h = std::min(area.height(), out->height - area_y);
        if (area_w < 2 || area_h < 2){
            return true;
        }
        //  The black edges around the game are cut off (looked for once a
        //  second; ContentCrop keeps the cut steady).
        const int64_t now = now_ms();
        if (m_crop_checked == 0 || now - m_crop_checked >= 1000 || now < m_crop_checked){
            m_crop_checked = now;
            const QRect found = content_area(width, height, [&](int px, int py){
                return dark_pixel(format, planes, strides, full_range, px, py);
            });
            m_cut = m_crop.update(width, height, found);
        }
        QRect cut = m_cut.intersected(QRect(0, 0, width, height));
        if (cut.width() < 16 || cut.height() < 16){
            cut = QRect(0, 0, width, height);
        }
        //  The left edge a multiple of 16 (the scaler is fastest then).
        const int cut_x = cut.x() & ~15;
        const int cut_y = cut.y() & ~1;
        const int cut_w = std::max(2, (cut.x() + cut.width() - cut_x) & ~1);
        const int cut_h = std::max(2, (cut.y() + cut.height() - cut_y) & ~1);
        const uint8_t* cut_planes[4] = {planes[0], planes[1], planes[2], planes[3]};
        cut_into(format, cut_planes, strides, cut_x, cut_y);
        width = cut_w;
        height = cut_h;
        int x, y, w, h;
        fit(width, height, area_w, area_h, x, y, w, h);
        x += area_x;
        y += area_y;
        if (w != area_w || h != area_h){
            fill_nv12(
                QRect(area_x, area_y, area_w, area_h), Qt::black,
                out->data[0], out->linesize[0], out->data[1], out->linesize[1], out->width, out->height
            );
        }
        uint8_t* targets[4] = {
            out->data[0] + (ptrdiff_t)y * out->linesize[0] + x,
            out->data[1] + (ptrdiff_t)(y / 2) * out->linesize[1] + x,
            nullptr, nullptr
        };
        const int target_strides[4] = {out->linesize[0], out->linesize[1], 0, 0};
        //  What a capture card gives (NV12, larger than the stream): our own
        //  code, in a third of the time.
        if (format == AV_PIX_FMT_NV12 && !full_range &&
            m_shrinker.shrink(cut_planes, strides, width, height, targets, target_strides, w, h)
        ){
            return true;
        }
        //  Fast bilinear only for RGB that gets smaller (the phone's picture).
        //  The FFmpeg that Qt brings for Windows does not have the fast part of
        //  it: for a card's YUV it takes twice the time of bilinear there (2.7
        //  and 1.3 ms, 23 December 2026), and it is rough when a picture grows.
        const bool fast = is_rgb(format) && w <= width && h <= height;
        m_context = ff.sws_getCachedContext(
            m_context, width, height, format, w, h, AV_PIX_FMT_NV12,
            fast ? SWS_FAST_BILINEAR : SWS_BILINEAR, nullptr, nullptr, nullptr
        );
        if (m_context == nullptr){
            problem = "the pictures could not be scaled.";
            return false;
        }
        const bool rgb = is_rgb(format);
        //  (The sizes too: for another one the scaler is a new one, that does
        //  not know the colors yet.)
        const std::array<int, 6> details = {(int)format, rgb || full_range ? 1 : 0, width, height, w, h};
        if (details != m_details){
            m_details = details;
            //  To BT.709, limited range (what a stream says it is).
            ff.sws_setColorspaceDetails(
                m_context,
                ff.sws_getCoefficients(rgb ? SWS_CS_DEFAULT : SWS_CS_ITU709), rgb || full_range ? 1 : 0,
                ff.sws_getCoefficients(SWS_CS_ITU709), 0,
                0, 1 << 16, 1 << 16
            );
        }
        ff.sws_scale(m_context, cut_planes, strides, 0, height, targets, target_strides);
        return true;
    }

    //  True: the pixel at x, y is black (or nearly).
    static bool dark_pixel(
        AVPixelFormat format, const uint8_t* const planes[4], const int strides[4],
        bool full_range, int x, int y
    ){
        const uint8_t* row = planes[0] + (ptrdiff_t)y * strides[0];
        const int most = full_range ? 20 : 34;
        switch (format){
        case AV_PIX_FMT_NV12:
        case AV_PIX_FMT_NV21:
        case AV_PIX_FMT_YUV420P:
        case AV_PIX_FMT_YUV422P:
            return row[x] <= most;
        case AV_PIX_FMT_P010LE:
            return row[2 * x + 1] <= most;
        case AV_PIX_FMT_YUYV422:
            return row[2 * x] <= most;
        case AV_PIX_FMT_UYVY422:
            return row[2 * x + 1] <= most;
        case AV_PIX_FMT_ARGB:
        case AV_PIX_FMT_0RGB:
        case AV_PIX_FMT_ABGR:
        case AV_PIX_FMT_0BGR:{
            const uint8_t* pixel = row + 4 * x;
            return std::max({pixel[1], pixel[2], pixel[3]}) <= 20;
        }
        case AV_PIX_FMT_BGRA:
        case AV_PIX_FMT_BGR0:
        case AV_PIX_FMT_RGBA:
        case AV_PIX_FMT_RGB0:{
            const uint8_t* pixel = row + 4 * x;
            return std::max({pixel[0], pixel[1], pixel[2]}) <= 20;
        }
        default:
            return false;
        }
    }
    //  Moves the planes to the part that starts at x, y (both even).
    static void cut_into(AVPixelFormat format, const uint8_t* planes[4], const int strides[4], int x, int y){
        switch (format){
        case AV_PIX_FMT_NV12:
        case AV_PIX_FMT_NV21:
            planes[0] += (ptrdiff_t)y * strides[0] + x;
            planes[1] += (ptrdiff_t)(y / 2) * strides[1] + x;
            return;
        case AV_PIX_FMT_YUV420P:
            planes[0] += (ptrdiff_t)y * strides[0] + x;
            planes[1] += (ptrdiff_t)(y / 2) * strides[1] + x / 2;
            planes[2] += (ptrdiff_t)(y / 2) * strides[2] + x / 2;
            return;
        case AV_PIX_FMT_YUV422P:
            planes[0] += (ptrdiff_t)y * strides[0] + x;
            planes[1] += (ptrdiff_t)y * strides[1] + x / 2;
            planes[2] += (ptrdiff_t)y * strides[2] + x / 2;
            return;
        case AV_PIX_FMT_P010LE:
            planes[0] += (ptrdiff_t)y * strides[0] + 2 * x;
            planes[1] += (ptrdiff_t)(y / 2) * strides[1] + 2 * x;
            return;
        case AV_PIX_FMT_YUYV422:
        case AV_PIX_FMT_UYVY422:
            planes[0] += (ptrdiff_t)y * strides[0] + 2 * x;
            return;
        default:
            planes[0] += (ptrdiff_t)y * strides[0] + 4 * x;
            return;
        }
    }

private:
    SwsContext* m_context = nullptr;
    std::array<int, 6> m_details = {};
    Nv12Shrinker m_shrinker;
    ContentCrop m_crop;
    QRect m_cut;
    int64_t m_crop_checked = 0;
};

}



//  ---------------------------------------------------------------------
//  Encoders and the output
//  ---------------------------------------------------------------------

namespace{

struct CodecDeleter{
    void operator()(AVCodecContext* context) const{
        ffmpeg().avcodec_free_context(&context);
    }
};
using CodecPtr = std::unique_ptr<AVCodecContext, CodecDeleter>;

struct FrameDeleter{
    void operator()(AVFrame* frame) const{
        ffmpeg().av_frame_free(&frame);
    }
};
using FramePtr = std::unique_ptr<AVFrame, FrameDeleter>;

struct PacketDeleter{
    void operator()(AVPacket* packet) const{
        ffmpeg().av_packet_free(&packet);
    }
};
using PacketPtr = std::unique_ptr<AVPacket, PacketDeleter>;


CodecPtr open_audio(const QualitySpec& spec, QString& error){
    const FFmpeg& ff = ffmpeg();
    const AVCodec* codec = ff.avcodec_find_encoder(AV_CODEC_ID_AAC);
    if (codec == nullptr){
        error = "FFmpeg has no AAC encoder.";
        return nullptr;
    }
    CodecPtr context(ff.avcodec_alloc_context3(codec));
    if (!context){
        error = "out of memory.";
        return nullptr;
    }
    context->sample_fmt = AV_SAMPLE_FMT_FLTP;
    context->sample_rate = AUDIO_RATE;
    ff.av_channel_layout_default(&context->ch_layout, AUDIO_CHANNELS);
    context->bit_rate = (int64_t)spec.audio_kbps * 1000;
    context->time_base = AVRational{1, AUDIO_RATE};
    context->flags |= AV_CODEC_FLAG_GLOBAL_HEADER;
    const int result = ff.avcodec_open2(context.get(), codec, nullptr);
    if (result < 0){
        error = "the AAC encoder did not open: " + ff_error(result);
        return nullptr;
    }
    return context;
}


//  What goes out: the H.264 and AAC of the encoders, and the time base of
//  their packets. Taken from the encoders once, so that the thread of the
//  second destination needs nothing of them while they work.
struct ParametersDeleter{
    void operator()(AVCodecParameters* parameters) const{
        ffmpeg().avcodec_parameters_free(&parameters);
    }
};
using ParametersPtr = std::unique_ptr<AVCodecParameters, ParametersDeleter>;
struct StreamFormat{
    ParametersPtr video;
    ParametersPtr audio;
    AVRational video_time_base{0, 1};
    AVRational audio_time_base{0, 1};

    bool take(const AVCodecContext* video_codec, const AVCodecContext* audio_codec, QString& error){
        const FFmpeg& ff = ffmpeg();
        video.reset(ff.avcodec_parameters_alloc());
        audio.reset(ff.avcodec_parameters_alloc());
        if (!video || !audio ||
            ff.avcodec_parameters_from_context(video.get(), video_codec) < 0 ||
            ff.avcodec_parameters_from_context(audio.get(), audio_codec) < 0
        ){
            error = "out of memory.";
            return false;
        }
        video_time_base = video_codec->time_base;
        audio_time_base = audio_codec->time_base;
        return true;
    }
};


//  The FLV that goes to the server (or to a file, for the test). Until the
//  H.264 header is known (from the encoder, else from the first key frame),
//  the packets wait.
class Output{
public:
    Output(const std::atomic<bool>& stop)
        : m_stop(stop)
    {}
    ~Output(){
        close(false);
    }

    static int interrupt(void* opaque){
        return static_cast<const std::atomic<bool>*>(opaque)->load() ? 1 : 0;
    }

    //  Each packet also goes to "also", before it is written (in the time
    //  base of its encoder; it may not be changed).
    void also_to(std::function<void(const AVPacket* packet, bool is_video)> also){
        m_also = std::move(also);
    }

    bool open(const QString& url, bool network, const StreamFormat& format, QString& error){
        const FFmpeg& ff = ffmpeg();
        m_video_time_base = format.video_time_base;
        m_audio_time_base = format.audio_time_base;
        const QByteArray url_bytes = url.toUtf8();
        int result = ff.avformat_alloc_output_context2(&m_context, nullptr, "flv", url_bytes.constData());
        if (result < 0 || m_context == nullptr){
            error = "FLV: " + ff_error(result);
            return false;
        }
        m_context->interrupt_callback.callback = &Output::interrupt;
        m_context->interrupt_callback.opaque = const_cast<std::atomic<bool>*>(&m_stop);

        m_video = ff.avformat_new_stream(m_context, nullptr);
        m_audio = ff.avformat_new_stream(m_context, nullptr);
        if (m_video == nullptr || m_audio == nullptr ||
            ff.avcodec_parameters_copy(m_video->codecpar, format.video.get()) < 0 ||
            ff.avcodec_parameters_copy(m_audio->codecpar, format.audio.get()) < 0
        ){
            error = "out of memory.";
            return false;
        }
        m_video->time_base = format.video_time_base;
        m_audio->time_base = format.audio_time_base;

        AVDictionary* options = nullptr;
        if (network){
            ff.av_dict_set(&options, "rw_timeout", NETWORK_TIMEOUT_US, 0);
        }
        result = ff.avio_open2(&m_context->pb, url_bytes.constData(), AVIO_FLAG_WRITE, &m_context->interrupt_callback, &options);
        ff.av_dict_free(&options);
        if (result < 0){
            error = ff_error(result);
            return false;
        }
        m_network = network;
        if (m_video->codecpar->extradata_size > 0){
            return write_header(error);
        }
        return true;
    }

    //  Takes the packet of "codec" (its time base) and sends it (or keeps it
    //  until the header is written).
    bool write(AVPacket* packet, bool is_video, QString& error){
        const FFmpeg& ff = ffmpeg();
        if (packet->dts == AV_NOPTS_VALUE){
            packet->dts = packet->pts;
        }
        //  Which stream it is, in "stream_index"; its times stay in the time
        //  base of its encoder until it is written (the header of FLV sets
        //  the time base of the streams).
        packet->stream_index = is_video ? m_video->index : m_audio->index;
        m_bytes += (uint64_t)packet->size;
        if (m_also){
            m_also(packet, is_video);
        }

        if (!m_header){
            if (is_video && m_video->codecpar->extradata_size == 0 && (packet->flags & AV_PKT_FLAG_KEY)){
                const QByteArray sets = annexb_parameter_sets(packet->data, (size_t)packet->size);
                if (!sets.isEmpty()){
                    uint8_t* extradata = static_cast<uint8_t*>(ff.av_mallocz((size_t)sets.size() + AV_INPUT_BUFFER_PADDING_SIZE));
                    if (extradata == nullptr){
                        error = "out of memory.";
                        return false;
                    }
                    std::memcpy(extradata, sets.constData(), (size_t)sets.size());
                    m_video->codecpar->extradata = extradata;
                    m_video->codecpar->extradata_size = (int)sets.size();
                }
            }
            if (m_video->codecpar->extradata_size == 0){
                AVPacket* copy = ff.av_packet_clone(packet);
                if (copy == nullptr){
                    error = "out of memory.";
                    return false;
                }
                m_waiting.emplace_back(copy);
                if (m_waiting.size() > 1000){
                    error = "the H.264 encoder gives no header (SPS and PPS).";
                    return false;
                }
                return true;
            }
            if (!write_header(error)){
                return false;
            }
        }
        return send(packet, error);
    }

    bool header_written() const{
        return m_header;
    }
    uint64_t bytes() const{
        return m_bytes;
    }

    void close(bool trailer){
        const FFmpeg& ff = ffmpeg();
        m_waiting.clear();
        if (m_context == nullptr){
            return;
        }
        if (trailer && m_header){
            ff.av_write_trailer(m_context);
        }
        if (m_context->pb != nullptr){
            ff.avio_closep(&m_context->pb);
        }
        ff.avformat_free_context(m_context);
        m_context = nullptr;
    }

private:
    bool write_header(QString& error){
        const FFmpeg& ff = ffmpeg();
        AVDictionary* options = nullptr;
        if (m_network){
            //  Live: no length and size at the end.
            ff.av_dict_set(&options, "flvflags", "no_duration_filesize", 0);
        }
        const int result = ff.avformat_write_header(m_context, &options);
        ff.av_dict_free(&options);
        if (result < 0){
            error = "the header: " + ff_error(result);
            return false;
        }
        m_header = true;
        std::vector<PacketPtr> waiting;
        waiting.swap(m_waiting);
        for (PacketPtr& packet : waiting){
            if (!send(packet.get(), error)){
                return false;
            }
        }
        return true;
    }

    //  To the time base of its stream, and out.
    bool send(AVPacket* packet, QString& error){
        const FFmpeg& ff = ffmpeg();
        const bool is_video = packet->stream_index == m_video->index;
        AVStream* stream = is_video ? m_video : m_audio;
        ff.av_packet_rescale_ts(packet, is_video ? m_video_time_base : m_audio_time_base, stream->time_base);
        UsageScope usage(UsagePart::STREAM_SEND);
        const int result = ff.av_interleaved_write_frame(m_context, packet);
        if (result < 0){
            error = ff_error(result);
            return false;
        }
        return true;
    }

private:
    const std::atomic<bool>& m_stop;
    AVFormatContext* m_context = nullptr;
    AVStream* m_video = nullptr;
    AVStream* m_audio = nullptr;
    AVRational m_video_time_base{0, 1};
    AVRational m_audio_time_base{0, 1};
    std::function<void(const AVPacket* packet, bool is_video)> m_also;
    bool m_network = false;
    bool m_header = false;
    uint64_t m_bytes = 0;
    std::vector<PacketPtr> m_waiting;
};


//  The second destination of the stream (YouTube, Kick, ...). It gets the
//  packets of the encoders as they are, so it takes no work of the processor.
//  It has a thread and a connection of its own: offer() only puts a packet in
//  a queue, so a server that is slow or gone never holds up the stream to
//  Twitch. Each connection begins with a key frame, at time 0.
class SecondOutput{
public:
    //  Called in the thread of this output: whether the stream goes out now,
    //  and if not, why (English; empty: it only just starts, or it is over).
    using Changed = std::function<void(bool live, const QString& error)>;

    SecondOutput(QString url, QString shown, bool network, StreamFormat format, Changed changed)
        : m_url(std::move(url))
        , m_shown(std::move(shown))
        , m_network(network)
        , m_format(std::move(format))
        , m_changed(std::move(changed))
        , m_thread([this]{ run(); })
    {}
    ~SecondOutput(){
        {
            std::lock_guard<std::mutex> lg(m_lock);
            m_stop.store(true);
        }
        m_wake.notify_all();
        if (m_thread.joinable()){
            m_thread.join();
        }
    }

    //  A packet of an encoder: a reference to it is kept. Returns at once.
    void offer(const AVPacket* packet, bool is_video){
        const bool key = is_video && (packet->flags & AV_PKT_FLAG_KEY) != 0;
        PacketPtr copy(ffmpeg().av_packet_clone(packet));
        std::lock_guard<std::mutex> lg(m_lock);
        //  Not connected yet: only what came since the last key frame waits.
        //  Too slow a server: what waits is left out, up to the next one.
        const bool full = m_queued_bytes > MOST_QUEUED_BYTES;
        if (full || (key && !m_connected)){
            m_left_out = m_left_out || full;
            m_queue.clear();
            m_queued_bytes = 0;
            m_need_key = true;
        }
        if (m_need_key && !key){
            return;
        }
        if (!copy){
            m_need_key = true;
            return;
        }
        m_need_key = false;
        m_queued_bytes += (size_t)copy->size;
        m_queue.emplace_back(std::move(copy), is_video);
        m_wake.notify_all();
    }

    //  No more packets come: waits until what waits is written, and closes
    //  (for the test; a stream that is stopped just ends).
    void finish(){
        {
            std::lock_guard<std::mutex> lg(m_lock);
            m_ended = true;
        }
        m_wake.notify_all();
        if (m_thread.joinable()){
            m_thread.join();
        }
    }

private:
    void run(){
        usage_name_thread("Stream, second server");
        while (!m_stop.load()){
            QString error;
            Output output(m_stop);
            if (!output.open(m_url, m_network, m_format, error)){
                error = QString("%1 does not answer: %2").arg(m_shown, error);
            }else if (send_all(output, error)){
                output.close(true);
                m_changed(false, QString());
                return;
            }else{
                error = QString("the connection was lost (%1)").arg(error);
            }
            output.close(false);

            std::unique_lock<std::mutex> lg(m_lock);
            m_connected = false;
            m_queue.clear();
            m_queued_bytes = 0;
            m_need_key = true;
            if (m_stop.load()){
                break;
            }
            lg.unlock();
            log_line("the second destination: " + error.toStdString() +
                (m_network ? "; trying again in " + std::to_string(RETRY_MS / 1000) + " seconds." : std::string()), true);
            m_changed(false, error);
            if (!m_network){
                return;
            }
            lg.lock();
            m_wake.wait_for(lg, std::chrono::milliseconds(RETRY_MS), [this]{ return m_stop.load(); });
        }
        m_changed(false, QString());
    }

    //  Sends what is offered. True: finish() was called and all is sent.
    //  False: stopped, or "error" says why the connection is lost.
    bool send_all(Output& output, QString& error){
        {
            std::lock_guard<std::mutex> lg(m_lock);
            m_connected = true;
        }
        bool started = false;
        bool live = false;
        int64_t video_start = 0;
        int64_t audio_start = 0;
        while (true){
            PacketPtr packet;
            bool is_video = false;
            bool left_out = false;
            {
                std::unique_lock<std::mutex> lg(m_lock);
                m_wake.wait(lg, [this]{ return m_stop.load() || m_ended || !m_queue.empty(); });
                if (m_stop.load()){
                    return false;
                }
                if (m_queue.empty()){
                    return true;
                }
                packet = std::move(m_queue.front().first);
                is_video = m_queue.front().second;
                m_queue.pop_front();
                m_queued_bytes -= (size_t)packet->size;
                left_out = m_left_out;
                m_left_out = false;
            }
            if (left_out){
                log_line("the second destination is too slow: a few seconds of the stream are left out there.", true);
            }
            if (!started){
                //  (The first one is a key frame.)
                started = true;
                video_start = packet->dts;
                const AVRational video = m_format.video_time_base;
                const AVRational audio = m_format.audio_time_base;
                audio_start = video_start * video.num * audio.den / ((int64_t)video.den * audio.num);
            }
            const int64_t start = is_video ? video_start : audio_start;
            packet->pts -= start;
            packet->dts -= start;
            if (packet->dts < 0){
                continue;   //  the sound of before the first picture
            }
            if (!output.write(packet.get(), is_video, error)){
                return false;
            }
            if (!live && output.header_written()){
                live = true;
                log_line("also live on " + m_shown.toStdString() + ".");
                m_changed(true, QString());
            }
        }
    }

private:
    //  About 15 seconds of the best quality.
    static constexpr size_t MOST_QUEUED_BYTES = 12 * 1024 * 1024;

    const QString m_url;        //  with the key: never in the log
    const QString m_shown;
    const bool m_network;
    const StreamFormat m_format;
    const Changed m_changed;

    std::atomic<bool> m_stop{false};
    std::mutex m_lock;
    std::condition_variable m_wake;
    std::deque<std::pair<PacketPtr, bool>> m_queue;     //  with "is_video"
    size_t m_queued_bytes = 0;
    bool m_connected = false;
    bool m_need_key = true;
    bool m_left_out = false;
    bool m_ended = false;
    PoolThread m_thread;       //  the last member: it uses the others
};


//  Sends a frame (null: the end) and writes what comes out.
bool encode(AVCodecContext* codec, AVFrame* frame, Output& output, bool is_video, QString& error){
    const FFmpeg& ff = ffmpeg();
    //  The time of the encoder itself (the writing has a part of its own:
    //  Output::send).
    const auto timed = [](auto&& call){
        UsageScope usage(UsagePart::STREAM_ENCODE);
        return call();
    };
    int result = timed([&]{ return ff.avcodec_send_frame(codec, frame); });
    //  A full encoder first gives its packets.
    PacketPtr packet(ff.av_packet_alloc());
    if (!packet){
        error = "out of memory.";
        return false;
    }
    bool sent = result >= 0;
    if (result < 0 && result != AVERROR(EAGAIN) && result != AVERROR_EOF){
        error = (is_video ? "H.264: " : "AAC: ") + ff_error(result);
        return false;
    }
    for (int round = 0; round < 2; round++){
        while (true){
            result = timed([&]{ return ff.avcodec_receive_packet(codec, packet.get()); });
            if (result == AVERROR(EAGAIN) || result == AVERROR_EOF){
                break;
            }
            if (result < 0){
                error = (is_video ? "H.264: " : "AAC: ") + ff_error(result);
                return false;
            }
            if (!output.write(packet.get(), is_video, error)){
                return false;
            }
        }
        if (sent){
            break;
        }
        //  The encoder was full: now that its packets are out, the frame again.
        result = timed([&]{ return ff.avcodec_send_frame(codec, frame); });
        if (result < 0 && result != AVERROR(EAGAIN) && result != AVERROR_EOF){
            error = (is_video ? "H.264: " : "AAC: ") + ff_error(result);
            return false;
        }
        sent = true;
    }
    return true;
}


//  The H.264 encoders to try, in order, on this system. All take NV12.
//  Windows: Media Foundation (on the graphics chip, "hardware", or Windows'
//  own encoder on the processor). macOS: VideoToolbox (Apple's encoder; with
//  "hardware" off it may fall back to the processor). Linux: on the graphics
//  chip NVIDIA's encoder, then Intel's or AMD's through VAAPI; on the
//  processor x264 if the FFmpeg that came with Qt has it (it has not: GPL),
//  then x264 in the system's own ffmpeg as a program of its own
//  ("x264-process", AIPlaysAll_X264Process), then Cisco's OpenH264 if it is
//  installed ("openh264": not FFmpeg's, the library itself,
//  AIPlaysAll_OpenH264). Linux and macOS: built, not tried on a real stream
//  yet.
//  The self-check can ask for one encoder on the processor only.
std::atomic<const char*> only_encoder{nullptr};
std::vector<const char*> video_encoders(bool hardware){
    if (const char* only = only_encoder.load()){
        if (hardware){
            return {};
        }
        return {only};
    }
#if defined(_WIN32)
    (void)hardware;
    return {"h264_mf"};
#elif defined(__APPLE__)
    (void)hardware;
    return {"h264_videotoolbox"};
#else
    if (hardware){
        return {"h264_nvenc", "h264_vaapi"};
    }
    return {"libx264", "x264-process", "openh264"};
#endif
}

//  How the encoder is called in the log and the panel.
QString encoder_label(const std::string& name){
    if (name == "h264_nvenc")           return "NVIDIA";
    if (name == "h264_vaapi")           return "VAAPI, Intel or AMD";
    if (name == "h264_mf")              return "Media Foundation";
    if (name == "h264_videotoolbox")    return "VideoToolbox";
    if (name == "libx264")              return "x264";
    if (name == "x264-process")         return "x264 of ffmpeg";
    if (name == "openh264")             return "OpenH264";
    return QString::fromStdString(name);
}


//  The H.264 encoder of a stream: an encoder of FFmpeg (on the graphics
//  chip through VAAPI the pictures are first copied to it), or OpenH264.
class VideoEncoder{
public:
    //  What the output needs to know of the stream: for FFmpeg's encoders
    //  their context; for OpenH264 a context that only says what the stream
    //  is (it is never opened).
    AVCodecContext* context() const{
        return m_codec.get();
    }
    const std::string& name() const{
        return m_name;
    }

    //  One picture (NV12, its "pts" in pictures), or null at the end.
    bool send(AVFrame* frame, Output& output, QString& error);

    static std::unique_ptr<VideoEncoder> open(const QualitySpec& spec, bool hardware, QString& error);

private:
    static std::unique_ptr<VideoEncoder> open_ffmpeg(const QualitySpec& spec, bool hardware, const char* name, QString& error);
    static std::unique_ptr<VideoEncoder> open_openh264(const QualitySpec& spec, QString& error);
    static std::unique_ptr<VideoEncoder> open_x264_process(const QualitySpec& spec, QString& error);
    //  The context that only says what the stream is (OpenH264, ffmpeg).
    static bool describe(VideoEncoder& encoder, const QualitySpec& spec, QString& error);

    bool send_openh264(AVFrame* frame, Output& output, QString& error);
    bool send_x264_process(AVFrame* frame, Output& output, QString& error);
    bool write_annexb(const std::vector<uint8_t>& data, int64_t pts, bool key, Output& output, QString& error);

private:
    std::string m_name;
    CodecPtr m_codec;
    //  VAAPI: the picture on the graphics chip.
    FramePtr m_hw_frame;
    //  OpenH264: the encoder, the picture as I420, the H.264 that comes out.
    std::unique_ptr<OpenH264Encoder> m_openh264;
    std::vector<uint8_t> m_u;
    std::vector<uint8_t> m_v;
    std::vector<uint8_t> m_h264;
    //  x264 of ffmpeg: the program, and the times of the pictures it has.
    std::unique_ptr<X264Process> m_x264;
    std::deque<int64_t> m_x264_pts;
};

std::unique_ptr<VideoEncoder> VideoEncoder::open(const QualitySpec& spec, bool hardware, QString& error){
    //  Each in turn: an encoder that FFmpeg has may still not open (NVIDIA's
    //  without an NVIDIA card, VAAPI without Intel's or AMD's driver).
    QString errors;
    for (const char* name : video_encoders(hardware)){
        QString this_error;
        const std::string text = name;
        std::unique_ptr<VideoEncoder> encoder = text == "openh264"
            ? open_openh264(spec, this_error)
            : text == "x264-process"
            ? open_x264_process(spec, this_error)
            : open_ffmpeg(spec, hardware, name, this_error);
        if (encoder){
            return encoder;
        }
        if (!this_error.isEmpty()){
            errors += (errors.isEmpty() ? "" : " ") + encoder_label(name) + ": " + this_error;
        }
    }
    if (errors.isEmpty()){
        QString names;
        for (const char* candidate : video_encoders(hardware)){
            names += (names.isEmpty() ? "" : ", ") + encoder_label(candidate);
        }
        errors = "FFmpeg has no H.264 encoder that AIPlaysAll can use here (" + names + ").";
    }
    error = errors;
    return nullptr;
}

std::unique_ptr<VideoEncoder> VideoEncoder::open_ffmpeg(const QualitySpec& spec, bool hardware, const char* name, QString& error){
    const FFmpeg& ff = ffmpeg();
    const AVCodec* codec = ff.avcodec_find_encoder_by_name(name);
    if (codec == nullptr){
        //  Not in this FFmpeg: no error of its own, the next is tried.
        return nullptr;
    }
    std::unique_ptr<VideoEncoder> encoder(new VideoEncoder());
    encoder->m_name = name;
    encoder->m_codec.reset(ff.avcodec_alloc_context3(codec));
    AVCodecContext* context = encoder->m_codec.get();
    if (context == nullptr){
        error = "out of memory.";
        return nullptr;
    }
    context->width = spec.width;
    context->height = spec.height;
    context->time_base = AVRational{1, spec.fps};
    context->framerate = AVRational{spec.fps, 1};
    context->pix_fmt = AV_PIX_FMT_NV12;
    context->bit_rate = (int64_t)spec.video_kbps * 1000;
    context->rc_max_rate = context->bit_rate;
    context->rc_buffer_size = (int)(context->bit_rate * 2);
    //  A key frame every 2 seconds (what Twitch asks), no B-frames.
    context->gop_size = spec.fps * 2;
    context->max_b_frames = 0;
    context->color_range = AVCOL_RANGE_MPEG;
    context->colorspace = AVCOL_SPC_BT709;
    context->color_primaries = AVCOL_PRI_BT709;
    context->color_trc = AVCOL_TRC_BT709;
    context->flags |= AV_CODEC_FLAG_GLOBAL_HEADER;

    const std::string text = name;
    if (text == "h264_vaapi"){
        //  The graphics chip (the first one: /dev/dri/renderD128), and a
        //  pool of pictures on it that the NV12 pictures are copied to.
        AVBufferRef* device = nullptr;
        int result = ff.av_hwdevice_ctx_create(&device, AV_HWDEVICE_TYPE_VAAPI, nullptr, nullptr, 0);
        if (result < 0){
            error = "no graphics chip with VAAPI (Intel's or AMD's driver, /dev/dri): " + ff_error(result);
            return nullptr;
        }
        AVBufferRef* frames = ff.av_hwframe_ctx_alloc(device);
        ff.av_buffer_unref(&device);
        if (frames == nullptr){
            error = "out of memory.";
            return nullptr;
        }
        AVHWFramesContext* pool = reinterpret_cast<AVHWFramesContext*>(frames->data);
        pool->format = AV_PIX_FMT_VAAPI;
        pool->sw_format = AV_PIX_FMT_NV12;
        pool->width = spec.width;
        pool->height = spec.height;
        pool->initial_pool_size = 16;
        result = ff.av_hwframe_ctx_init(frames);
        if (result < 0){
            ff.av_buffer_unref(&frames);
            error = "the graphics chip takes no NV12 pictures of " + QString::number(spec.width) + "x" + QString::number(spec.height) + ": " + ff_error(result);
            return nullptr;
        }
        context->pix_fmt = AV_PIX_FMT_VAAPI;
        context->hw_frames_ctx = frames;    //  (the context owns it now)
        encoder->m_hw_frame.reset(ff.av_frame_alloc());
        if (!encoder->m_hw_frame){
            error = "out of memory.";
            return nullptr;
        }
    }

    AVDictionary* options = nullptr;
    if (text == "h264_mf"){
        ff.av_dict_set(&options, "rate_control", "cbr", 0);
        ff.av_dict_set(&options, "hw_encoding", hardware ? "1" : "0", 0);
    }else if (text == "h264_videotoolbox"){
        ff.av_dict_set(&options, "realtime", "1", 0);
        ff.av_dict_set(&options, "allow_sw", hardware ? "0" : "1", 0);
        ff.av_dict_set(&options, "constant_bit_rate", "1", 0);
    }else if (text == "h264_nvenc"){
        ff.av_dict_set(&options, "preset", "p4", 0);
        ff.av_dict_set(&options, "tune", "ll", 0);
        ff.av_dict_set(&options, "rc", "cbr", 0);
    }else if (text == "h264_vaapi"){
        ff.av_dict_set(&options, "rc_mode", "CBR", 0);
        ff.av_dict_set(&options, "profile", "high", 0);
    }else if (text == "libx264"){
        ff.av_dict_set(&options, "preset", "veryfast", 0);
        ff.av_dict_set(&options, "tune", "zerolatency", 0);
        ff.av_dict_set(&options, "x264-params", "nal-hrd=cbr", 0);
    }
    const int result = ff.avcodec_open2(context, codec, &options);
    ff.av_dict_free(&options);
    if (result < 0){
        error = QString("the H.264 encoder on the %1 did not open: %2")
            .arg(hardware ? "graphics chip" : "processor")
            .arg(ff_error(result));
        return nullptr;
    }
    return encoder;
}

std::unique_ptr<VideoEncoder> VideoEncoder::open_openh264(const QualitySpec& spec, QString& error){
    std::unique_ptr<OpenH264Encoder> openh264 = OpenH264Encoder::open(
        spec.width, spec.height, spec.fps, spec.video_kbps, spec.fps * 2, error
    );
    if (!openh264){
        return nullptr;
    }
    std::unique_ptr<VideoEncoder> encoder(new VideoEncoder());
    encoder->m_name = "openh264";
    encoder->m_openh264 = std::move(openh264);
    if (!describe(*encoder, spec, error)){
        return nullptr;
    }
    encoder->m_u.resize((size_t)(spec.width / 2) * (size_t)(spec.height / 2));
    encoder->m_v.resize(encoder->m_u.size());
    return encoder;
}

std::unique_ptr<VideoEncoder> VideoEncoder::open_x264_process(const QualitySpec& spec, QString& error){
    std::unique_ptr<X264Process> x264 = X264Process::open(
        spec.width, spec.height, spec.fps, spec.video_kbps, spec.fps * 2, error
    );
    if (!x264){
        return nullptr;
    }
    std::unique_ptr<VideoEncoder> encoder(new VideoEncoder());
    encoder->m_name = "x264-process";
    encoder->m_x264 = std::move(x264);
    if (!describe(*encoder, spec, error)){
        return nullptr;
    }
    return encoder;
}

bool VideoEncoder::describe(VideoEncoder& encoder, const QualitySpec& spec, QString& error){
    const FFmpeg& ff = ffmpeg();
    //  What the stream is, for the output (FLV): H.264 of this size. The
    //  header (SPS and PPS) comes from the first key frame.
    encoder.m_codec.reset(ff.avcodec_alloc_context3(nullptr));
    AVCodecContext* context = encoder.m_codec.get();
    if (context == nullptr){
        error = "out of memory.";
        return false;
    }
    context->codec_type = AVMEDIA_TYPE_VIDEO;
    context->codec_id = AV_CODEC_ID_H264;
    context->width = spec.width;
    context->height = spec.height;
    context->time_base = AVRational{1, spec.fps};
    context->framerate = AVRational{spec.fps, 1};
    context->pix_fmt = AV_PIX_FMT_YUV420P;
    context->bit_rate = (int64_t)spec.video_kbps * 1000;
    context->color_range = AVCOL_RANGE_MPEG;
    context->colorspace = AVCOL_SPC_BT709;
    context->color_primaries = AVCOL_PRI_BT709;
    context->color_trc = AVCOL_TRC_BT709;
    return true;
}

bool VideoEncoder::send(AVFrame* frame, Output& output, QString& error){
    if (m_openh264){
        return send_openh264(frame, output, error);
    }
    if (m_x264){
        return send_x264_process(frame, output, error);
    }
    AVCodecContext* codec = m_codec.get();
    if (frame != nullptr && codec->hw_frames_ctx != nullptr){
        //  VAAPI: the picture to the graphics chip first.
        const FFmpeg& ff = ffmpeg();
        AVFrame* hw = m_hw_frame.get();
        ff.av_frame_unref(hw);
        int result;
        {
            UsageScope usage(UsagePart::STREAM_ENCODE);
            result = ff.av_hwframe_get_buffer(codec->hw_frames_ctx, hw, 0);
            if (result >= 0){
                result = ff.av_hwframe_transfer_data(hw, frame, 0);
            }
        }
        if (result < 0){
            error = "H.264 (VAAPI): the picture did not go to the graphics chip: " + ff_error(result);
            return false;
        }
        ff.av_frame_copy_props(hw, frame);
        return encode(codec, hw, output, true, error);
    }
    return encode(codec, frame, output, true, error);
}

bool VideoEncoder::send_openh264(AVFrame* frame, Output& output, QString& error){
    if (frame == nullptr){
        return true;    //  (OpenH264 keeps no pictures back)
    }
    bool key = false;
    {
        UsageScope usage(UsagePart::STREAM_ENCODE);
        //  NV12 to I420: the colours of each pair apart.
        const int w = frame->width / 2;
        const int h = frame->height / 2;
        for (int y = 0; y < h; y++){
            const uint8_t* uv = frame->data[1] + (ptrdiff_t)y * frame->linesize[1];
            uint8_t* u = m_u.data() + (size_t)y * (size_t)w;
            uint8_t* v = m_v.data() + (size_t)y * (size_t)w;
            for (int x = 0; x < w; x++){
                u[x] = uv[2 * x];
                v[x] = uv[2 * x + 1];
            }
        }
        const int64_t time_ms = frame->pts * 1000 * m_codec->time_base.num / m_codec->time_base.den;
        if (!m_openh264->encode(
            frame->data[0], frame->linesize[0], m_u.data(), w, m_v.data(), w,
            time_ms, m_h264, key, error
        )){
            return false;
        }
    }
    if (m_h264.empty()){
        return true;    //  skipped to keep the bit rate
    }
    return write_annexb(m_h264, frame->pts, key, output, error);
}

bool VideoEncoder::send_x264_process(AVFrame* frame, Output& output, QString& error){
    std::vector<X264Process::Unit> units;
    {
        UsageScope usage(UsagePart::STREAM_ENCODE);
        if (frame != nullptr){
            m_x264_pts.push_back(frame->pts);
            if (!m_x264->encode(frame->data[0], frame->linesize[0], frame->data[1], frame->linesize[1], units, error)){
                return false;
            }
        }else if (!m_x264->finish(units, error)){
            return false;
        }
    }
    //  One unit for each picture, in order (no B-frames).
    for (const X264Process::Unit& unit : units){
        if (m_x264_pts.empty()){
            error = "ffmpeg (x264) gave more pictures than it got.";
            return false;
        }
        const int64_t pts = m_x264_pts.front();
        m_x264_pts.pop_front();
        if (!write_annexb(unit.data, pts, unit.key, output, error)){
            return false;
        }
    }
    return true;
}

bool VideoEncoder::write_annexb(const std::vector<uint8_t>& data, int64_t pts, bool key, Output& output, QString& error){
    const FFmpeg& ff = ffmpeg();
    PacketPtr packet(ff.av_packet_alloc());
    if (!packet || ff.av_new_packet(packet.get(), (int)data.size()) < 0){
        error = "out of memory.";
        return false;
    }
    std::memcpy(packet->data, data.data(), data.size());
    packet->pts = pts;
    packet->dts = pts;
    if (key){
        packet->flags |= AV_PKT_FLAG_KEY;
    }
    return output.write(packet.get(), true, error);
}


//  The sound: from the card (any rate and channels) to 48 kHz stereo, in
//  frames of the AAC encoder, with silence where the card gives none.
class SoundTrack{
public:
    SoundTrack(AVCodecContext* codec)
        : m_codec(codec)
        , m_frame_size(codec->frame_size > 0 ? codec->frame_size : 1024)
    {}
    ~SoundTrack(){
        if (m_resampler != nullptr){
            ffmpeg().swr_free(&m_resampler);
        }
    }

    //  Samples of the card (interleaved float, "rate" and "channels").
    bool add(const std::vector<float>& samples, int rate, int channels, QString& error){
        if (samples.empty() || rate <= 0 || channels <= 0){
            return true;
        }
        const FFmpeg& ff = ffmpeg();
        if (m_resampler == nullptr || rate != m_in_rate || channels != m_in_channels){
            if (m_resampler != nullptr){
                ff.swr_free(&m_resampler);
            }
            AVChannelLayout in_layout{};
            AVChannelLayout out_layout{};
            ff.av_channel_layout_default(&in_layout, channels);
            ff.av_channel_layout_default(&out_layout, AUDIO_CHANNELS);
            int result = ff.swr_alloc_set_opts2(
                &m_resampler,
                &out_layout, AV_SAMPLE_FMT_FLTP, AUDIO_RATE,
                &in_layout, AV_SAMPLE_FMT_FLT, rate,
                0, nullptr
            );
            ff.av_channel_layout_uninit(&in_layout);
            ff.av_channel_layout_uninit(&out_layout);
            if (result >= 0){
                result = ff.swr_init(m_resampler);
            }
            if (result < 0){
                error = "the sound could not be converted: " + ff_error(result);
                return false;
            }
            m_in_rate = rate;
            m_in_channels = channels;
        }
        const int in_count = (int)(samples.size() / (size_t)channels);
        const int out_most = (int)((int64_t)in_count * AUDIO_RATE / rate) + 256;
        std::vector<float> left((size_t)out_most);
        std::vector<float> right((size_t)out_most);
        uint8_t* outs[2] = {reinterpret_cast<uint8_t*>(left.data()), reinterpret_cast<uint8_t*>(right.data())};
        const uint8_t* ins[1] = {reinterpret_cast<const uint8_t*>(samples.data())};
        const int made = ff.swr_convert(m_resampler, outs, out_most, ins, in_count);
        if (made < 0){
            error = "the sound could not be converted: " + ff_error(made);
            return false;
        }
        m_left.insert(m_left.end(), left.begin(), left.begin() + made);
        m_right.insert(m_right.end(), right.begin(), right.begin() + made);
        return true;
    }

    //  Keeps the sound near the clock of the stream ("expected" samples by
    //  now): silence when the card gives too little, less when too much.
    void keep_time(int64_t expected){
        const int64_t have = m_sent + (int64_t)m_left.size();
        if (have < expected - AUDIO_RATE * 3 / 10){
            const size_t add = (size_t)(expected - AUDIO_RATE / 10 - have);
            m_left.insert(m_left.end(), add, 0.0f);
            m_right.insert(m_right.end(), add, 0.0f);
        }else if (have > expected + AUDIO_RATE / 2 && !m_left.empty()){
            const size_t drop = std::min(m_left.size(), (size_t)(have - expected - AUDIO_RATE / 10));
            m_left.erase(m_left.begin(), m_left.begin() + (std::ptrdiff_t)drop);
            m_right.erase(m_right.begin(), m_right.begin() + (std::ptrdiff_t)drop);
        }
    }

    //  Encodes all whole frames.
    bool flush(Output& output, QString& error){
        const FFmpeg& ff = ffmpeg();
        while (m_left.size() >= (size_t)m_frame_size){
            FramePtr frame(ff.av_frame_alloc());
            if (!frame){
                error = "out of memory.";
                return false;
            }
            frame->format = AV_SAMPLE_FMT_FLTP;
            frame->sample_rate = AUDIO_RATE;
            frame->nb_samples = m_frame_size;
            ff.av_channel_layout_default(&frame->ch_layout, AUDIO_CHANNELS);
            int result = ff.av_frame_get_buffer(frame.get(), 0);
            if (result < 0){
                error = "AAC: " + ff_error(result);
                return false;
            }
            std::memcpy(frame->data[0], m_left.data(), sizeof(float) * (size_t)m_frame_size);
            std::memcpy(frame->data[1], m_right.data(), sizeof(float) * (size_t)m_frame_size);
            //  The spoken commentary (AIPlaysAll_Commentary.h), over the
            //  game, which is quieter while it speaks.
            m_voice.resize((size_t)m_frame_size);
            const size_t spoken = Commentary::take_voice(m_voice.data(), m_voice.size());
            if (spoken > 0){
                float* left = reinterpret_cast<float*>(frame->data[0]);
                float* right = reinterpret_cast<float*>(frame->data[1]);
                for (size_t c = 0; c < spoken; c++){
                    left[c] = std::clamp(left[c] * 0.45f + m_voice[c] * 0.9f, -1.0f, 1.0f);
                    right[c] = std::clamp(right[c] * 0.45f + m_voice[c] * 0.9f, -1.0f, 1.0f);
                }
            }
            m_left.erase(m_left.begin(), m_left.begin() + m_frame_size);
            m_right.erase(m_right.begin(), m_right.begin() + m_frame_size);
            frame->pts = m_sent;
            m_sent += m_frame_size;
            if (!encode(m_codec, frame.get(), output, false, error)){
                return false;
            }
        }
        return true;
    }

private:
    AVCodecContext* m_codec;
    const int m_frame_size;
    SwrContext* m_resampler = nullptr;
    int m_in_rate = 0;
    int m_in_channels = 0;
    std::vector<float> m_voice;
    std::vector<float> m_left;
    std::vector<float> m_right;
    int64_t m_sent = 0;
};

}



//  ---------------------------------------------------------------------
//  The stream
//  ---------------------------------------------------------------------

namespace{

//  What a run of the stream needs, fixed at its start.
struct Plan{
    QString url;            //  with the key: never in the log
    QString shown;          //  for the log
    bool network = true;
    //  The second destination (empty: none), likewise.
    QString second_url;
    QString second_shown;
    QualitySpec spec;
    EncoderChoice encoder = EncoderChoice::AUTOMATIC;
    //  For the test: this many pictures, then the end (0: until stop).
    int test_frames = 0;
    //  The test makes its own pictures and sound (no card).
    bool test_pattern = false;
    //  The scene (AIPlaysAll_DirectStreamScene.h).
    PictureChoice picture = PictureChoice::CAPTURE_CARD;
    bool overlay = false;
    bool chat = false;
    std::string channel;
    //  The phone: its agent (empty host: no phone is set up).
    QString phone_host;
    int phone_port = 0;
    QString phone_token;
};

//  The phone's picture is asked of the agent at this rate and width at most.
const int PHONE_FPS = 30;
const int PHONE_WIDTH = 720;
//  How often the overlay is drawn again (its timer counts seconds).
const int64_t OVERLAY_REDRAW_MS = 200;
//  The chat column is drawn again at least this often (and at each message).
const int64_t CHAT_REDRAW_MS = 5000;

class Streamer{
public:
    static Streamer& instance(){
        static Streamer streamer;
        return streamer;
    }
    ~Streamer(){
        m_stop.store(true);
        m_wake.notify_all();
        if (m_thread.joinable()){
            m_thread.join();
        }
    }

    bool start(QString& error){
        if (running()){
            return true;
        }
        const FFmpeg& ff = ffmpeg();
        if (!ff.ok){
            error = ff.error;
            log_line("cannot start: " + ff.error.toStdString(), true);
            return false;
        }
        const DirectStreamOption& settings = direct_settings();
        Plan plan;
        plan.url = ingest_url(QString::fromStdString(settings.SERVER), stream_key());
        if (plan.url.isEmpty()){
            error = "no stream key is saved (panel Twitch, Stream).";
            log_line("cannot start: " + error.toStdString(), true);
            return false;
        }
        plan.shown = shown_url(QString::fromStdString(settings.SERVER));
        const SecondChoice second = settings.SECOND;
        QString second_error;
        if (second != SecondChoice::NONE){
            const QString server = second_server(second, QString::fromStdString(settings.SECOND_SERVER));
            plan.second_url = ingest_url(server, second_stream_key());
            plan.second_shown = shown_url(server);
            if (plan.second_url.isEmpty()){
                second_error = server.isEmpty() ? "its address is not filled in." : "no stream key of it is saved.";
                log_line("the second destination gets no stream: " + second_error.toStdString(), true);
            }
        }
        plan.spec = quality_spec(settings.QUALITY);
        plan.encoder = settings.ENCODER;
        plan.picture = settings.PICTURE;
        plan.overlay = settings.OVERLAY;
        plan.chat = settings.CHAT;
        plan.channel = Twitch::global_twitch_settings().CHANNEL;
        plan.phone_host = QString::fromStdString(std::string(GlobalSettings::instance().MOBILE_HOST)).trimmed();
        plan.phone_port = (int)GlobalSettings::instance().MOBILE_PORT.current_value();
        if (!plan.phone_host.isEmpty()){
            plan.phone_token = mobile_token();
        }
        if (plan.picture == PictureChoice::PHONE && plan.phone_host.isEmpty()){
            error = "no phone is set up (the Android phone in the setup), and the panel asks for the phone.";
            log_line("cannot start: " + error.toStdString(), true);
            return false;
        }
        if (plan.chat && plan.channel.empty()){
            log_line("no channel is set (panel Twitch, tab Settings): the stream has no chat column.", true);
        }
        if (m_thread.joinable()){
            m_thread.join();
        }
        //  Stopped and waited for when the program closes (not later, when
        //  the sound of Qt is gone).
        static bool quit_connected = false;
        QCoreApplication* app = QCoreApplication::instance();
        if (!quit_connected && app != nullptr){
            quit_connected = true;
            QObject::connect(app, &QCoreApplication::aboutToQuit, app, []{
                Streamer::instance().shutdown();
            });
        }
        start_sound(settings.SOUND);
        {
            std::lock_guard<std::mutex> lg(m_lock);
            m_status = Status();
            m_status.state = State::STARTING;
            m_status.sound = m_audio != nullptr;
            m_status.target_fps = plan.spec.fps;
            m_status.target_kbps = plan.spec.video_kbps;
            m_status.second = second;
            m_status.second_error = second_error;
            m_card_sound = m_audio != nullptr;
        }
        m_phone_ms.store(0);
        m_stop.store(false);
        m_running.store(true);
        g_wanted.store(true);
        log_line("starting to " + plan.shown.toStdString() +
            (plan.second_url.isEmpty() ? std::string() : " and " + plan.second_shown.toStdString()) + ", " +
            std::to_string(plan.spec.width) + "x" + std::to_string(plan.spec.height) + " " +
            std::to_string(plan.spec.fps) + " fps, " + std::to_string(plan.spec.video_kbps) + " kbps (" +
            ff.version.toStdString() + ").");
        m_thread = PoolThread([this, plan]{
            usage_name_thread(STREAM_THREAD_NAME);
#ifdef _WIN32
            //  As the threads that press the buttons: on a computer that is
            //  full, its pictures were made too late for a steady stream.
            set_thread_priority(global_logger_tagged(), DEFAULT_PRIORITY_REALTIME);
#endif
            run(plan);
        });
        return true;
    }

    void stop(){
        if (!running()){
            return;
        }
        log_line("stopping.");
        set_state(State::STOPPING);
        m_stop.store(true);
        m_wake.notify_all();
        stop_sound();
    }

    bool running() const{
        return m_running.load();
    }
    bool on_air(){
        std::lock_guard<std::mutex> lg(m_lock);
        return is_on_air(m_status.state);
    }

    //  The program closes: stops and waits.
    void shutdown(){
        m_stop.store(true);
        m_wake.notify_all();
        stop_sound();
        if (m_thread.joinable()){
            m_thread.join();
        }
    }

    Status status(){
        std::lock_guard<std::mutex> lg(m_lock);
        Status out = m_status;
        if (is_on_air(out.state)){
            out.live_ms = m_live_since > 0 ? now_ms() - m_live_since : 0;
        }
        const int64_t last = out.phone ? m_phone_ms.load() : g_frame_ms.load();
        out.picture = last != 0 && now_ms() - last <= PICTURE_RECENT_MS;
        out.chat = out.chat && m_chat.connected();
        return out;
    }

    //  The test of the program: the same path to a file, with made-up
    //  pictures and sound, in this thread. Returns what went wrong, empty
    //  when it went well; "encoder" says which one was used.
    //  "second_file": the second destination (empty: none), and what went
    //  wrong there.
    static QString run_test(
        const QString& file, bool& skipped, QString& encoder,
        const QString& second_file = QString(), QString* second_error = nullptr
    ){
        Plan plan;
        plan.url = file;
        plan.shown = file;
        plan.second_url = second_file;
        plan.second_shown = second_file;
        plan.network = false;
        plan.spec = {640, 360, 30, 1000, 128};
        plan.test_frames = 60;
        plan.test_pattern = true;
        plan.overlay = true;
        plan.chat = true;
        plan.channel = "aiplaysall";
        std::atomic<bool> stop{false};
        Session session(plan, stop, nullptr, nullptr);
        QString error;
        const Session::Result result = session.run(error);
        skipped = result == Session::Result::NO_ENCODER;
        encoder = session.encoder_text();
        if (!session.encoder_label_text().isEmpty()){
            encoder += " (" + session.encoder_label_text() + ")";
        }
        if (second_error != nullptr){
            *second_error = session.second_error();
        }
        return result == Session::Result::DONE ? QString() : error;
    }

private:
    Streamer() = default;

    void set_state(State state, const QString& error = QString()){
        std::lock_guard<std::mutex> lg(m_lock);
        if (state == State::LIVE && m_live_since == 0){
            m_live_since = now_ms();
        }
        if (state == State::OFF){
            m_live_since = 0;
        }
        m_status.state = state;
        if (!error.isEmpty() || state == State::LIVE){
            m_status.error = error;
        }
    }

    void start_sound(bool on){
        stop_sound();
        if (!on){
            log_line("sound off (settings): the stream is silent.");
            return;
        }
        const std::string id = setup_card_audio_id();
        QAudioDevice device;
        for (const QAudioDevice& input : QMediaDevices::audioInputs()){
            if (!id.empty() && input.id().toStdString() == id){
                device = input;
                break;
            }
        }
        if (device.isNull()){
            log_line("no sound of a capture card is known (the setup page picks it): the stream is silent.", true);
            return;
        }
        QAudioFormat format;
        format.setSampleRate(AUDIO_RATE);
        format.setChannelCount(AUDIO_CHANNELS);
        format.setSampleFormat(QAudioFormat::Float);
        if (!device.isFormatSupported(format)){
            format = device.preferredFormat();
        }
        m_sound.set_format(format);
        if (!m_sound.isOpen()){
            m_sound.open(QIODevice::WriteOnly);
        }
        m_audio.reset(new QAudioSource(device, format));
        m_audio->start(&m_sound);
        log_line("sound: " + device.description().toStdString() + ", " +
            std::to_string(format.sampleRate()) + " Hz, " + std::to_string(format.channelCount()) + " channels.");
    }
    void stop_sound(){
        if (m_audio){
            m_audio->stop();
            m_audio.reset();
        }
        m_sound.clear();
    }

    class Session;

    void run(Plan plan){
        if (plan.chat && !plan.channel.empty()){
            m_chat.start(plan.channel);
            std::lock_guard<std::mutex> lg(m_lock);
            m_status.chat = true;
        }
        bool first = true;
        while (!m_stop.load()){
            set_state(first ? State::STARTING : State::RECONNECTING);
            Session session(plan, m_stop, this, &m_sound);
            QString error;
            const Session::Result result = session.run(error);
            {
                std::lock_guard<std::mutex> lg(m_lock);
                m_status.encoder = session.encoder_text();
            }
            if (m_stop.load()){
                break;
            }
            if (result == Session::Result::NO_ENCODER || result == Session::Result::FATAL){
                log_line("stopped: " + error.toStdString(), true);
                std::lock_guard<std::mutex> lg(m_lock);
                m_status.error = error;
                break;
            }
            log_line("the connection was lost (" + error.toStdString() + "); trying again in " +
                std::to_string(RETRY_MS / 1000) + " seconds.", true);
            {
                std::lock_guard<std::mutex> lg(m_lock);
                m_status.error = error;
                m_status.state = State::RECONNECTING;
            }
            first = false;
            std::unique_lock<std::mutex> lg(m_wait_lock);
            m_wake.wait_for(lg, std::chrono::milliseconds(RETRY_MS), [this]{ return m_stop.load(); });
        }
        m_chat.stop();
        g_wanted.store(false);
        {
            std::lock_guard<std::mutex> lg(g_frame_lock);
            g_frames.clear();
        }
        {
            std::lock_guard<std::mutex> lg(m_lock);
            const QString error = m_status.error;
            m_status = Status();
            m_status.error = error;
            m_live_since = 0;
        }
        log_line("stopped.");
        m_running.store(false);
    }

    //  One connection: from opening the encoders to the end of the stream
    //  or a lost connection.
    class Session{
    public:
        enum class Result{
            DONE,           //  stopped, or the test is done
            LOST,           //  the connection: try again
            NO_ENCODER,     //  no H.264 encoder here
            FATAL,          //  something else that another try will not fix
        };

        Session(const Plan& plan, const std::atomic<bool>& stop, Streamer* owner, SoundBuffer* sound)
            : m_plan(plan)
            , m_stop(stop)
            , m_owner(owner)
            , m_sound(sound)
        {}

        QString encoder_text() const{
            return m_encoder;
        }
        //  Which encoder: "VAAPI, Intel or AMD", "OpenH264", ...
        QString encoder_label_text() const{
            return m_encoder_label;
        }
        //  The last problem of the second destination (after run()).
        QString second_error() const{
            return m_second_error;
        }

        Result run(QString& error){
            const FFmpeg& ff = ffmpeg();
            if (!ff.ok){
                error = ff.error;
                return Result::FATAL;
            }
            //  The encoder: the graphics chip first, unless the processor is asked.
            std::unique_ptr<VideoEncoder> video;
            QString video_error;
            if (m_plan.encoder == EncoderChoice::AUTOMATIC){
                video = VideoEncoder::open(m_plan.spec, true, video_error);
                if (video){
                    m_encoder = "the graphics chip";
                }
            }
            if (!video){
                QString software_error;
                video = VideoEncoder::open(m_plan.spec, false, software_error);
                if (video){
                    m_encoder = "the processor";
                    if (!video_error.isEmpty()){
                        log_line("no H.264 on the graphics chip (" + video_error.toStdString() + "): the processor makes it.");
                    }
                }else{
                    error = video_error.isEmpty() ? software_error : video_error + " " + software_error;
                    return Result::NO_ENCODER;
                }
            }
            CodecPtr audio = open_audio(m_plan.spec, error);
            if (!audio){
                return Result::FATAL;
            }
            m_encoder_label = encoder_label(video->name());
            log_line("H.264 on " + m_encoder.toStdString() + " (" + encoder_label(video->name()).toStdString() + "), AAC " + std::to_string(m_plan.spec.audio_kbps) + " kbps.");
            if (m_owner != nullptr){
                m_owner->set_encoder(m_encoder);
            }

            StreamFormat format;
            if (!format.take(video->context(), audio.get(), error)){
                return Result::FATAL;
            }
            Output output(m_stop);
            if (!output.open(m_plan.url, m_plan.network, format, error)){
                error = QString("%1 does not answer: %2").arg(m_plan.shown, error);
                return m_plan.network ? Result::LOST : Result::FATAL;
            }
            if (m_plan.network){
                log_line("connected to " + m_plan.shown.toStdString() + ".");
            }
            //  The second destination, as long as this connection.
            std::unique_ptr<SecondOutput> second;
            if (!m_plan.second_url.isEmpty()){
                second = std::make_unique<SecondOutput>(
                    m_plan.second_url, m_plan.second_shown, m_plan.network, std::move(format),
                    [this](bool live, const QString& problem){
                        if (m_owner != nullptr){
                            m_owner->set_second(live, problem);
                        }else if (!problem.isEmpty()){
                            m_second_error = problem;
                        }
                    }
                );
                output.also_to([to = second.get()](const AVPacket* packet, bool is_video){
                    to->offer(packet, is_video);
                });
            }

            //  "base": the game and the chat column, as they last came;
            //  "picture": a copy of it with the overlay, for the encoder.
            FramePtr base(ff.av_frame_alloc());
            FramePtr picture(ff.av_frame_alloc());
            if (!base || !picture){
                error = "out of memory.";
                return Result::FATAL;
            }
            int result = 0;
            for (AVFrame* frame : {base.get(), picture.get()}){
                frame->format = AV_PIX_FMT_NV12;
                frame->width = m_plan.spec.width;
                frame->height = m_plan.spec.height;
                result = ff.av_frame_get_buffer(frame, 0);
                if (result < 0){
                    error = "a picture: " + ff_error(result);
                    return Result::FATAL;
                }
                fill_black(frame);
            }
            const SceneParts parts = scene_parts(
                m_plan.spec.width, m_plan.spec.height,
                m_plan.chat && !m_plan.channel.empty(), m_plan.overlay
            );
            const QString channel = QString::fromStdString(m_plan.channel);
            QImage overlay_image;
            int64_t overlay_drawn = 0;
            //  Who plays players 2 to 4 (the panel Co-op), once a second.
            QImage coop_image;
            QPoint coop_at;
            int64_t coop_drawn = 0;
            uint64_t chat_serial = 0;
            bool chat_connected = false;
            int64_t chat_drawn = 0;
            //  Where the cards end in the chat column: the chat stays under it.
            int chat_top = 0;
            //  The phone, opened when its picture is wanted.
            std::unique_ptr<MobileVideo> phone_video;
            std::shared_ptr<MobileAudio> phone_audio;
            quint64 phone_serial = 0;
            quint64 phone_sound_at = 0;
            int64_t phone_unused_since = 0;
            bool showing_phone = false;
            int64_t phone_picture_ms = 0;
            const int64_t session_start = now_ms();
            //  The card while no picture comes: drawn once, kept.
            QImage no_picture_image;
            bool no_picture_phone = false;
            //  The commentator's line (AIPlaysAll_Commentary.h): drawn
            //  again only for a new line.
            QImage commentary_image;
            uint64_t commentary_serial = 0;
            int commentary_room = 0;
            //  The commentator's figure (AIPlaysAll_Avatar.h): drawn again
            //  only when its pose changes.
            QImage avatar_image;
            Avatar::Pose avatar_pose;
            int avatar_style = -1;
            int avatar_size = 0;
            Avatar::Idle avatar_idle = Avatar::Idle::NONE;
            int64_t avatar_idle_checked = 0;

            SoundTrack sound(audio.get());
            Scaler scaler;
            QString said_problem;
            if (m_sound != nullptr){
                m_sound->clear();
            }

            const int fps = m_plan.spec.fps;
            const auto start = std::chrono::steady_clock::now();
            int64_t index = 0;
            uint64_t last_frame = 0;
            bool live_said = false;
            //  For the log, once a minute when the stream was not steady:
            //  the pictures that were left out, and the longest time without a
            //  new picture of the card.
            int64_t minute_start = now_ms();
            int64_t minute_index = 0;
            int64_t minute_left_out = 0;
            int64_t minute_longest = 0;
            int64_t last_frame_time = 0;
            //  For the rates.
            int64_t window_start = now_ms();
            int64_t window_frames = 0;
            uint64_t window_bytes = 0;

            while (!m_stop.load()){
                if (m_plan.test_frames > 0 && index >= m_plan.test_frames){
                    break;
                }
                //  The time of this picture. A bit late: it is made at once,
                //  with the card's picture of its own time; too late: some are
                //  left out.
                auto due = start + std::chrono::microseconds(index * 1000000 / fps);
                if (!m_plan.test_pattern){
                    const auto now = std::chrono::steady_clock::now();
                    if (now < due){
                        std::this_thread::sleep_until(due);
                    }else{
                        const int64_t late = std::chrono::duration_cast<std::chrono::microseconds>(now - due).count();
                        const int64_t left_out = pictures_to_leave_out(late, fps);
                        if (left_out > 0){
                            index += left_out;
                            due = start + std::chrono::microseconds(index * 1000000 / fps);
                            minute_left_out += left_out;
                            if (m_owner != nullptr){
                                m_owner->add_late((uint64_t)left_out);
                            }
                        }
                    }
                }

                const int64_t now_tick = now_ms();

                //  The game: the card or the phone.
                bool use_phone = false;
                if (!m_plan.test_pattern && !m_plan.phone_host.isEmpty()){
                    switch (m_plan.picture){
                    case PictureChoice::PHONE:
                        use_phone = true;
                        break;
                    case PictureChoice::CAPTURE_CARD:
                        break;
                    case PictureChoice::AUTOMATIC:{
                        const int64_t last = g_frame_ms.load();
                        const bool card = last != 0 && now_tick - last <= PICTURE_RECENT_MS;
                        use_phone = !card && now_tick - session_start >= PICTURE_RECENT_MS;
                        break;
                    }
                    }
                }
                if (use_phone && !phone_video){
                    log_line("the phone's picture and sound, from the agent on " + m_plan.phone_host.toStdString() + ".");
                    phone_video = std::make_unique<MobileVideo>(
                        m_plan.phone_host, m_plan.phone_port, m_plan.phone_token,
                        std::min(PHONE_FPS, m_plan.spec.fps), PHONE_WIDTH, true, true
                    );
                    phone_video->start();
                    phone_audio = MobileAudio::shared(m_plan.phone_host, m_plan.phone_port, m_plan.phone_token);
                    phone_serial = 0;
                    phone_sound_at = 0;
                }
                if (use_phone){
                    phone_unused_since = 0;
                }else if (phone_video){
                    //  The card is back: the phone's video stops after a while.
                    if (phone_unused_since == 0){
                        phone_unused_since = now_tick;
                    }else if (now_tick - phone_unused_since > 30000){
                        log_line("the capture card gives pictures again: the phone is closed.");
                        phone_video.reset();
                        phone_audio.reset();
                    }
                }
                if (use_phone != showing_phone){
                    showing_phone = use_phone;
                    last_frame = 0;
                    last_frame_time = 0;
                    phone_serial = 0;
                    phone_picture_ms = 0;
                    fill_nv12(parts.game, Qt::black, base->data[0], base->linesize[0], base->data[1], base->linesize[1], base->width, base->height);
                    if (m_owner != nullptr){
                        m_owner->set_phone(use_phone, phone_audio != nullptr);
                    }
                }

                if (m_plan.test_pattern){
                    draw_test_pattern(base.get(), parts.game, index);
                }else if (use_phone){
                    QImage image;
                    quint64 serial = 0;
                    if (phone_video->latest(image, &serial) && serial != phone_serial){
                        phone_serial = serial;
                        phone_picture_ms = now_tick;
                        QString problem;
                        bool scaled = false;
                        {
                            UsageScope usage(UsagePart::STREAM_PICTURE);
                            scaled = scaler.scale(image, base.get(), parts.game, problem);
                        }
                        if (!scaled && problem != said_problem){
                            said_problem = problem;
                            log_line(problem.toStdString(), true);
                        }
                        if (m_owner != nullptr){
                            m_owner->phone_picture();
                        }
                    }else if (phone_serial != 0 && phone_video->follows_screen()){
                        //  Nothing new: the screen of the phone stands still,
                        //  and the picture on the stream is what it shows. No
                        //  "no picture" card over it.
                        phone_picture_ms = now_tick;
                        if (m_owner != nullptr){
                            m_owner->phone_picture();
                        }
                    }
                }else{
                    StreamFrames<QVideoFrame>::Item card;
                    {
                        std::lock_guard<std::mutex> lg(g_frame_lock);
                        card = g_frames.at(steady_us(due) - FRAME_DELAY_US);
                    }
                    if (card.serial != 0 && card.serial != last_frame){
                        last_frame = card.serial;
                        if (last_frame_time != 0){
                            minute_longest = std::max(minute_longest, card.time - last_frame_time);
                        }
                        last_frame_time = card.time;
                        QString problem;
                        bool scaled = false;
                        {
                            UsageScope usage(UsagePart::STREAM_PICTURE);
                            scaled = scaler.scale(card.frame, base.get(), parts.game, problem);
                        }
                        if (!scaled && problem != said_problem){
                            said_problem = problem;
                            log_line(problem.toStdString(), true);
                            if (m_owner != nullptr){
                                m_owner->set_error(problem);
                            }
                        }
                    }
                }

                //  The chat column: at each change, and now and then.
                if (!parts.chat.isEmpty()){
                    uint64_t serial = 0;
                    std::vector<ChatLine> lines;
                    bool connected = m_plan.test_pattern;
                    if (m_owner != nullptr){
                        serial = m_owner->chat().serial();
                        connected = m_owner->chat().connected();
                    }
                    if (chat_drawn == 0 || serial != chat_serial || connected != chat_connected || now_tick - chat_drawn >= CHAT_REDRAW_MS){
                        if (m_owner != nullptr){
                            lines = m_owner->chat().lines(serial);
                        }
                        chat_serial = serial;
                        chat_connected = connected;
                        chat_drawn = now_tick;
                        UsageScope usage(UsagePart::STREAM_SCENE);
                        const QImage column = draw_chat(lines, channel, connected, parts.chat.size(), chat_top, parts.scale);
                        blend_nv12(
                            column, parts.chat.x(), parts.chat.y(),
                            base->data[0], base->linesize[0], base->data[1], base->linesize[1], base->width, base->height
                        );
                    }
                }

                //  The picture for the encoder: the base with the overlay on it.
                std::unique_ptr<UsageScope> scene_usage = std::make_unique<UsageScope>(UsagePart::STREAM_SCENE);
                result = ff.av_frame_make_writable(picture.get());
                if (result < 0){
                    error = "a picture: " + ff_error(result);
                    return Result::FATAL;
                }
                result = ff.av_frame_copy(picture.get(), base.get());
                if (result < 0){
                    error = "a picture: " + ff_error(result);
                    return Result::FATAL;
                }
                if (!parts.overlay.isEmpty()){
                    if (now_tick - overlay_drawn >= OVERLAY_REDRAW_MS){
                        overlay_drawn = now_tick;
                        Twitch::StreamStatus game;
                        const bool have = m_plan.test_pattern ? (game = test_status(index), true) : overlay_status(game);
                        //  The chat's card, and where the story is (with its
                        //  badges) under it or alone, if a story runs.
                        const StoryProgress progress = m_plan.test_pattern ? StoryProgress() : story_progress();
                        const ProgramRun run = program_run();
                        const StoryProgress last_story = last_story_progress();
                        const auto draw_cards = [&](double scale){
                            if (have || progress.running){
                                return draw_scene_card(have ? &game : nullptr, progress, parts.overlay.size(), scale);
                            }
                            if (!m_plan.test_pattern){
                                //  No story and no chat game: what plays, or
                                //  why nothing does (MajorLOL, 13 December 2026).
                                return draw_pause_card(
                                    run, last_story, session_start, now_tick,
                                    !parts.chat.isEmpty(), parts.overlay.size(), scale
                                );
                            }
                            return QImage();
                        };
                        overlay_image = draw_cards(parts.scale);
                        //  Cards that run off the bottom of their box (a long
                        //  note, a narrow column) are drawn smaller until all
                        //  of them fits, down to 60% (13 December 2026: the
                        //  last line was cut off).
                        for (double smaller = 0.9; smaller >= 0.6 && !overlay_image.isNull() &&
                            drawn_bottom(overlay_image) >= overlay_image.height(); smaller -= 0.1
                        ){
                            overlay_image = draw_cards(parts.scale * smaller);
                        }
                        if (m_owner != nullptr){
                            m_owner->set_overlay(have);
                        }
                        //  The chat moves under the cards as they grow or
                        //  shrink (MajorLOL, 13 December 2026: its lines ran
                        //  under the cards).
                        int top = 0;
                        if (!parts.chat.isEmpty() && parts.overlay.intersects(parts.chat)){
                            const int bottom = drawn_bottom(overlay_image);
                            if (bottom > 0){
                                top = parts.overlay.y() - parts.chat.y() + bottom + std::max(2, (int)std::lround(8 * parts.scale));
                            }
                        }
                        if (top != chat_top){
                            chat_top = top;
                            chat_drawn = 0;
                        }
                    }
                    if (!overlay_image.isNull()){
                        blend_nv12(
                            overlay_image, parts.overlay.x(), parts.overlay.y(),
                            picture->data[0], picture->linesize[0], picture->data[1], picture->linesize[1],
                            picture->width, picture->height
                        );
                    }
                }
                //  Co-op: who plays players 2 to 4, and their delay, in the
                //  top left corner of the game (MajorLOL, 14 December 2026).
                if (!m_plan.test_pattern){
                    if (now_tick - coop_drawn >= 1000){
                        coop_drawn = now_tick;
                        CoopStatus coop;
                        coop_image = read_coop_status(coop) && !coop.empty()
                            ? draw_coop(coop, parts.game.size(), parts.scale, &coop_at)
                            : QImage();
                    }
                    if (!coop_image.isNull()){
                        blend_nv12(
                            coop_image, parts.game.x() + coop_at.x(), parts.game.y() + coop_at.y(),
                            picture->data[0], picture->linesize[0], picture->data[1], picture->linesize[1],
                            picture->width, picture->height
                        );
                    }
                }
                //  A line of the commentator, at the bottom of the game in
                //  the middle, while it is new (MajorLOL, 14 December 2026).
                //  The commentator's figure in the bottom left corner, while
                //  the commentary is on (MajorLOL, 15 December 2026); the
                //  line then stands to the right of it.
                if (!m_plan.test_pattern){
                    const int margin = std::max(2, (int)std::lround(16 * parts.scale));
                    const Twitch::TwitchStreamOption& twitch = Twitch::global_twitch_settings();
                    const Twitch::CommentaryAvatar choice = twitch.COMMENTARY_AVATAR;
                    const bool with_avatar = twitch.COMMENTARY && choice != Twitch::CommentaryAvatar::OFF;
                    Commentary::Line said;
                    const bool line = Commentary::line_now(said, now_tick);
                    int avatar_right = parts.game.x();
                    if (with_avatar){
                        const int size = std::min(
                            (int)std::lround(150 * parts.scale),
                            std::min(parts.game.width(), parts.game.height()) / 3
                        );
                        //  What goes on, for its face (four times a second):
                        //  a wild Pokemon, the chat's vote, a detour, training.
                        if (now_tick - avatar_idle_checked >= 250 || Commentary::startled(now_tick)){
                            avatar_idle_checked = now_tick;
                            Twitch::StreamStatus game;
                            const bool have = overlay_status(game);
                            if (Commentary::startled(now_tick)){
                                avatar_idle = Avatar::Idle::STARTLED;
                            }else if (have && game.phase == Twitch::Phase::VOTING){
                                avatar_idle = Avatar::Idle::VOTING;
                            }else if (have && (game.phase == Twitch::Phase::DEVIATION || game.phase == Twitch::Phase::RETURNING)){
                                avatar_idle = Avatar::Idle::DETOUR;
                            }else{
                                const StoryProgress story = story_progress();
                                avatar_idle = story.running && story.doing == "Training" ? Avatar::Idle::TRAINING : Avatar::Idle::NONE;
                            }
                        }
                        const Avatar::Pose pose = Avatar::pose_at(
                            now_tick, line, said.event, now_tick - said.when, said.text.size(),
                            Commentary::voice_level(now_tick), avatar_idle
                        );
                        const int style = (int)choice - 1;
                        if (avatar_image.isNull() || !(pose == avatar_pose) || style != avatar_style || size != avatar_size){
                            avatar_pose = pose;
                            avatar_style = style;
                            avatar_size = size;
                            //  Bigger for a moment at a badge, from its bottom
                            //  left corner (it stands where it stood).
                            avatar_image = Avatar::draw(
                                (Avatar::Style)style, pose.mood, pose.mouth, pose.blink,
                                (int)std::lround(size * pose.grow), pose.look
                            );
                        }
                        if (!avatar_image.isNull()){
                            blend_nv12(
                                avatar_image,
                                parts.game.x() + margin,
                                parts.game.y() + parts.game.height() - avatar_image.height() - margin,
                                picture->data[0], picture->linesize[0], picture->data[1], picture->linesize[1],
                                picture->width, picture->height
                            );
                            //  (Its own size: the line does not move while it grows.)
                            avatar_right = parts.game.x() + margin + std::min(avatar_image.width(), size);
                        }
                    }
                    if (line){
                        //  The room for the line: 80% of the game, and not
                        //  over the figure.
                        const int room = std::min(
                            parts.game.width() * 8 / 10,
                            parts.game.x() + parts.game.width() - margin - (avatar_right + margin / 2)
                        );
                        if (said.serial != commentary_serial || room != commentary_room){
                            commentary_serial = said.serial;
                            commentary_room = room;
                            commentary_image = draw_commentary(
                                QString::fromStdString(said.text), said.from_claude,
                                room, parts.scale
                            );
                        }
                        if (!commentary_image.isNull()){
                            const int centred = parts.game.x() + (parts.game.width() - commentary_image.width()) / 2;
                            const int left = avatar_right > parts.game.x()
                                ? std::max(centred, avatar_right + margin / 2)
                                : centred;
                            blend_nv12(
                                commentary_image,
                                left,
                                parts.game.y() + parts.game.height() - commentary_image.height() - margin,
                                picture->data[0], picture->linesize[0], picture->data[1], picture->linesize[1],
                                picture->width, picture->height
                            );
                        }
                    }
                }
                //  No picture for a few seconds: a card says so, instead of
                //  a game that stands still (the base keeps the last one).
                if (!m_plan.test_pattern){
                    const int64_t last = showing_phone ? phone_picture_ms : g_frame_ms.load();
                    const int64_t since = last > 0 ? last : session_start;
                    if (now_tick - since > PICTURE_RECENT_MS){
                        if (no_picture_image.isNull() || no_picture_phone != showing_phone){
                            no_picture_phone = showing_phone;
                            no_picture_image = draw_no_picture(parts.game.size(), parts.scale, showing_phone);
                        }
                        blend_nv12(
                            no_picture_image, parts.game.x(), parts.game.y(),
                            picture->data[0], picture->linesize[0], picture->data[1], picture->linesize[1],
                            picture->width, picture->height
                        );
                    }
                }
                scene_usage.reset();
                picture->pts = index;
                if (!video->send(picture.get(), output, error)){
                    return lost_or_fatal(output);
                }

                //  The sound up to the time of this picture.
                if (m_plan.test_pattern){
                    std::vector<float> tone((size_t)(AUDIO_RATE / fps) * AUDIO_CHANNELS);
                    for (size_t c = 0; c < tone.size() / AUDIO_CHANNELS; c++){
                        const double t = (double)(index * (AUDIO_RATE / fps) + (int64_t)c) / AUDIO_RATE;
                        const float value = (float)(0.2 * std::sin(2 * 3.14159265358979 * 440.0 * t));
                        tone[2 * c] = value;
                        tone[2 * c + 1] = value;
                    }
                    if (!sound.add(tone, AUDIO_RATE, AUDIO_CHANNELS, error)){
                        return Result::FATAL;
                    }
                }else{
                    if (m_sound != nullptr){
                        //  (Taken also while the phone is shown: none piles up.)
                        const std::vector<float> samples = m_sound->take();
                        if (!showing_phone && !sound.add(samples, m_sound->rate(), m_sound->channels(), error)){
                            return Result::FATAL;
                        }
                    }
                    if (showing_phone && phone_audio){
                        const QByteArray bytes = phone_audio->read_after(phone_sound_at);
                        std::vector<float> samples((size_t)bytes.size() / 2);
                        for (size_t c = 0; c < samples.size(); c++){
                            int16_t sample;
                            std::memcpy(&sample, bytes.constData() + 2 * c, 2);
                            samples[c] = (float)sample / 32768.0f;
                        }
                        if (!sound.add(samples, MobileAudio::SAMPLE_RATE, MobileAudio::CHANNELS, error)){
                            return Result::FATAL;
                        }
                    }
                    sound.keep_time((index + 1) * AUDIO_RATE / fps);
                }
                if (!sound.flush(output, error)){
                    return lost_or_fatal(output);
                }

                if (!live_said && output.header_written()){
                    live_said = true;
                    if (m_owner != nullptr){
                        m_owner->set_state(State::LIVE);
                        log_line("live.");
                    }
                }
                window_frames++;
                const int64_t now = now_ms();
                if (now - window_start >= 2000){
                    const uint64_t bytes = output.bytes();
                    if (m_owner != nullptr){
                        m_owner->set_rates(
                            (double)window_frames * 1000.0 / (double)(now - window_start),
                            (double)(bytes - window_bytes) * 8.0 / (double)(now - window_start),
                            (uint64_t)window_frames
                        );
                    }
                    window_start = now;
                    window_frames = 0;
                    window_bytes = bytes;
                }
                index++;
                if (now - minute_start >= 60000){
                    const int64_t pictures = index - minute_index;
                    if (!m_plan.test_pattern && (minute_left_out * 100 >= pictures || minute_longest >= 200000)){
                        log_line(
                            "not steady in the last minute: " + std::to_string(minute_left_out) + " of " + std::to_string(pictures) +
                            " pictures left out (the computer or the network was too slow), and at most " +
                            std::to_string(minute_longest / 1000) + " ms without a new picture of the card."
                        );
                    }
                    minute_start = now;
                    minute_index = index;
                    minute_left_out = 0;
                    minute_longest = 0;
                }
            }

            //  The end: what the encoders still have.
            if (!video->send(nullptr, output, error) ||
                !sound.flush(output, error) ||
                !encode(audio.get(), nullptr, output, false, error)
            ){
                if (m_plan.network){
                    return Result::DONE;    //  (stopped anyway)
                }
                return Result::FATAL;
            }
            output.close(true);
            if (second && !m_plan.network){
                second->finish();
            }
            return Result::DONE;
        }

    private:
        Result lost_or_fatal(Output& output){
            output.close(false);
            if (m_stop.load()){
                return Result::DONE;
            }
            return m_plan.network ? Result::LOST : Result::FATAL;
        }

        //  A picture that moves in "area", for the test.
        static void draw_test_pattern(AVFrame* frame, const QRect& area, int64_t index){
            const int x0 = std::max(0, area.left()) & ~1;
            const int y0 = std::max(0, area.top()) & ~1;
            const int x1 = std::min(frame->width, area.left() + area.width()) & ~1;
            const int y1 = std::min(frame->height, area.top() + area.height()) & ~1;
            for (int y = y0; y < y1; y++){
                uint8_t* row = frame->data[0] + (ptrdiff_t)y * frame->linesize[0];
                for (int x = x0; x < x1; x++){
                    row[x] = (uint8_t)(16 + ((x + y + index * 4) % 220));
                }
            }
            for (int y = y0 / 2; y < y1 / 2; y++){
                uint8_t* row = frame->data[1] + (ptrdiff_t)y * frame->linesize[1];
                for (int x = x0; x < x1; x += 2){
                    row[x] = (uint8_t)(64 + (x % 128));
                    row[x + 1] = (uint8_t)(64 + (y % 128));
                }
            }
        }
        //  The chat's game for the test: a vote that counts down.
        static Twitch::StreamStatus test_status(int64_t index){
            Twitch::StreamStatus status;
            status.phase = Twitch::Phase::VOTING;
            status.game = "Test: the stream without OBS";
            status.remaining_ms = std::max<int64_t>(0, 30000 - index * 1000 / 30);
            Twitch::Choice choice;
            choice.idea = "catch a Pikachu";
            choice.by = "ash";
            choice.votes = 2;
            status.choices.push_back(choice);
            return status;
        }

    private:
        const Plan m_plan;
        const std::atomic<bool>& m_stop;
        Streamer* m_owner;
        SoundBuffer* m_sound;
        QString m_encoder;
        QString m_encoder_label;
        QString m_second_error;
    };

    void add_late(uint64_t count){
        std::lock_guard<std::mutex> lg(m_lock);
        m_status.late += count;
    }
    void set_error(const QString& error){
        std::lock_guard<std::mutex> lg(m_lock);
        m_status.error = error;
    }
    void set_encoder(const QString& encoder){
        std::lock_guard<std::mutex> lg(m_lock);
        m_status.encoder = encoder;
    }
    void set_rates(double fps, double kbps, uint64_t frames){
        std::lock_guard<std::mutex> lg(m_lock);
        m_status.fps = fps;
        m_status.kbps = kbps;
        m_status.frames += frames;
    }
    //  The picture is the phone's (true) or the card's.
    void set_phone(bool phone, bool sound){
        std::lock_guard<std::mutex> lg(m_lock);
        m_status.phone = phone;
        m_status.sound = phone ? sound : m_card_sound;
    }
    void phone_picture(){
        m_phone_ms.store(now_ms());
    }
    //  The second destination (its thread).
    void set_second(bool live, const QString& error){
        std::lock_guard<std::mutex> lg(m_lock);
        m_status.second_live = live;
        m_status.second_error = error;
    }
    void set_overlay(bool on){
        std::lock_guard<std::mutex> lg(m_lock);
        m_status.overlay = on;
    }
    const ChatReader& chat() const{
        return m_chat;
    }

private:
    std::mutex m_lock;
    Status m_status;
    int64_t m_live_since = 0;

    std::atomic<bool> m_stop{false};
    std::atomic<bool> m_running{false};
    std::mutex m_wait_lock;
    std::condition_variable m_wake;
    PoolThread m_thread;

    //  The sound: made and stopped in the window's thread.
    SoundBuffer m_sound;
    std::unique_ptr<QAudioSource> m_audio;
    bool m_card_sound = false;
    //  When the last picture of the phone was taken.
    std::atomic<int64_t> m_phone_ms{0};
    //  The chat column: started and stopped in the thread of the stream.
    ChatReader m_chat;
};

}



//  ---------------------------------------------------------------------
//  The functions of the header
//  ---------------------------------------------------------------------

void offer(const QVideoFrame& frame){
    if (!g_wanted.load(std::memory_order_relaxed) || !frame.isValid()){
        return;
    }
    const int64_t arrived = steady_us(std::chrono::steady_clock::now());
    std::lock_guard<std::mutex> lg(g_frame_lock);
    g_frames.add(frame, arrived, frame.startTime());
    g_frame_ms.store(now_ms());
}

bool start(QString& error){
    return Streamer::instance().start(error);
}
void stop(){
    Streamer::instance().stop();
}
Status status(){
    return Streamer::instance().status();
}
bool running(){
    return Streamer::instance().running();
}
bool on_air(){
    return Streamer::instance().on_air();
}


namespace{

//  Whether a server answers and takes the key. "name": for the log.
void test_server(const QString& server, const QString& key, const std::string& name, std::function<void(bool ok)> done){
    const QString url = ingest_url(server, key);
    const QString shown = shown_url(server);
    const bool no_server = server.trimmed().isEmpty();
    PoolThread([url, shown, no_server, name, done]{
        bool ok = false;
        const FFmpeg& ff = ffmpeg();
        log_line("Test: start (" + shown.toStdString() + ").");
        if (!ff.ok){
            log_line("Test: FAILED: " + ff.error.toStdString(), true);
        }else if (no_server){
            log_line("Test: FAILED: no address of the server is filled in.", true);
        }else if (url.isEmpty()){
            log_line("Test: FAILED: no stream key is saved.", true);
        }else{
            AVIOContext* io = nullptr;
            AVDictionary* options = nullptr;
            ff.av_dict_set(&options, "rw_timeout", NETWORK_TIMEOUT_US, 0);
            const QByteArray bytes = url.toUtf8();
            const int result = ff.avio_open2(&io, bytes.constData(), AVIO_FLAG_WRITE, nullptr, &options);
            ff.av_dict_free(&options);
            if (result < 0){
                log_line("Test: FAILED: " + shown.toStdString() + " does not take the stream: " + ff_error(result).toStdString(), true);
            }else{
                ok = true;
                ff.avio_closep(&io);
                log_line("Test: passed: " + name + " answers and takes the key (" + ff.version.toStdString() + ").");
            }
        }
        QCoreApplication* app = QCoreApplication::instance();
        if (app != nullptr && done){
            QMetaObject::invokeMethod(app, [done, ok]{ done(ok); }, Qt::QueuedConnection);
        }
    }).detach();
}

}

void test_connection(std::function<void(bool ok)> done){
    test_server(QString::fromStdString(direct_settings().SERVER), stream_key(), "Twitch's server", std::move(done));
}
void test_second_connection(std::function<void(bool ok)> done){
    const SecondChoice choice = direct_settings().SECOND;
    test_server(
        second_server(choice, QString::fromStdString(direct_settings().SECOND_SERVER)), second_stream_key(),
        choice == SecondChoice::YOUTUBE ? "YouTube's server" : "the other server",
        std::move(done)
    );
}



//  ---------------------------------------------------------------------
//  The checks
//  ---------------------------------------------------------------------

bool stop_after_error(bool option_on, bool stream_running, bool failed, bool restarting){
    return option_on && stream_running && failed && !restarting;
}

void program_failed(bool restarting){
    if (!direct_settings().STOP_AFTER_ERROR){
        return;
    }
    if (!stop_after_error(true, running(), true, restarting)){
        if (restarting && running()){
            log_line("A program stopped by an error and starts again by itself: the stream stays.");
        }
        return;
    }
    QCoreApplication* app = QCoreApplication::instance();
    if (app == nullptr){
        return;
    }
    const int64_t started_when = program_run().started_when;
    log_line("A program stopped by an error: the stream stops in " + std::to_string(STOP_AFTER_ERROR_WAIT_MS / 1000) + " s "
        "(option \"Stop the stream when a program stops by an error\").");
    QMetaObject::invokeMethod(app, [app, started_when]{
        QTimer::singleShot(STOP_AFTER_ERROR_WAIT_MS, app, [started_when]{
            const ProgramRun run = program_run();
            if (run.running || run.started_when != started_when){
                log_line("A program started again: the stream stays.");
                return;
            }
            if (!running() || !direct_settings().STOP_AFTER_ERROR){
                return;
            }
            log_line("Stopped after the error of the program.");
            stop();
        });
    }, Qt::QueuedConnection);
}


int run_direct_stream_self_check(QString& log){
    int failed = 0;
    const auto check = [&](bool ok, const char* what){
        log += QString(ok ? "  OK      " : "  FAILED  ") + "stream without OBS: " + what + "\n";
        if (!ok){
            failed++;
        }
    };

    //  A program's error stops the stream only with the option on, while it
    //  runs, and when the program does not start again by itself.
    check(stop_after_error(true, true, true, false), "an error stops the stream when the option is on");
    check(!stop_after_error(false, true, true, false), "not with the option off");
    check(!stop_after_error(true, true, true, true), "not while the program starts again by itself");
    check(!stop_after_error(true, true, false, false), "not after Stop or a finished program");
    check(!stop_after_error(true, false, true, false), "nothing when the stream is off");

    //  When viewers can see it (what the program says in the chat by itself
    //  waits for that).
    check(is_on_air(State::LIVE) && is_on_air(State::RECONNECTING), "on the air: live, or connecting again");
    check(!is_on_air(State::OFF) && !is_on_air(State::STARTING) && !is_on_air(State::STOPPING),
        "not on the air: off, starting or stopping");

    //  The qualities: even sizes, within what Twitch takes.
    bool qualities = true;
    for (Quality quality : {Quality::HD720_30, Quality::HD720_60, Quality::HD1080_30, Quality::HD1080_60}){
        const QualitySpec spec = quality_spec(quality);
        qualities &= spec.width % 2 == 0 && spec.height % 2 == 0 && spec.fps > 0 && spec.video_kbps <= 6000 && spec.audio_kbps <= 320;
    }
    check(qualities, "the qualities have even sizes and at most 6000 kbps");

    //  The address: the key in it, never in what the log shows.
    check(ingest_url(" rtmps://example/app/ ", " live_123 ") == "rtmps://example/app/live_123", "the address of the server and the key");
    check(ingest_url(TWITCH_SERVER, "").isEmpty() && ingest_url("", "live_1").isEmpty(), "no address without a server or a key");
    check(!shown_url("rtmps://example/app").contains("live_") && shown_url("rtmps://example/app//") == "rtmps://example/app/<stream key>",
        "the log shows the address without the key");

    //  The second destination: off by default, its server, and the field of
    //  the server only for another server than YouTube's.
    {
        DirectStreamOption option;
        bool ok = option.SECOND == SecondChoice::NONE && option.SECOND_SERVER.visibility() == ConfigOptionState::HIDDEN;
        option.SECOND.set(SecondChoice::OTHER);
        ok &= option.SECOND_SERVER.visibility() == ConfigOptionState::ENABLED;
        option.SECOND.set(SecondChoice::YOUTUBE);
        ok &= option.SECOND_SERVER.visibility() == ConfigOptionState::HIDDEN;
        ok &= second_server(SecondChoice::NONE, "rtmps://example/app").isEmpty();
        ok &= second_server(SecondChoice::YOUTUBE, "rtmps://example/app") == YOUTUBE_SERVER;
        ok &= second_server(SecondChoice::OTHER, " rtmps://example/app ") == "rtmps://example/app";
        check(ok, "the second destination is off by default, and only another server than YouTube's is filled in");
    }

    //  The H.264 header from a key frame.
    {
        const uint8_t frame[] = {
            0, 0, 0, 1, 0x09, 0xf0,                 //  AUD
            0, 0, 0, 1, 0x67, 0x64, 0x00, 0x1f,     //  SPS
            0, 0, 1, 0x68, 0xee, 0x3c, 0x80,        //  PPS
            0, 0, 0, 1, 0x65, 0x88, 0x84, 0x00,     //  IDR
        };
        const uint8_t expected[] = {
            0, 0, 0, 1, 0x67, 0x64, 0x00, 0x1f,
            0, 0, 0, 1, 0x68, 0xee, 0x3c, 0x80,
        };
        const QByteArray sets = annexb_parameter_sets(frame, sizeof(frame));
        check(sets == QByteArray(reinterpret_cast<const char*>(expected), sizeof(expected)), "SPS and PPS are taken from a key frame");
        const uint8_t plain[] = {0, 0, 0, 1, 0x41, 0x9a, 0x00};
        check(annexb_parameter_sets(plain, sizeof(plain)).isEmpty(), "a frame without SPS gives no header");
    }

    //  The formats of the card.
    {
        bool swap = false;
        bool ok = av_format_of(QVideoFrameFormat::Format_NV12, swap) == AV_PIX_FMT_NV12 && !swap;
        ok &= av_format_of(QVideoFrameFormat::Format_YUYV, swap) == AV_PIX_FMT_YUYV422 && !swap;
        ok &= av_format_of(QVideoFrameFormat::Format_YV12, swap) == AV_PIX_FMT_YUV420P && swap;
        ok &= av_format_of(QVideoFrameFormat::Format_BGRA8888, swap) == AV_PIX_FMT_BGRA;
        ok &= av_format_of(QVideoFrameFormat::Format_Jpeg, swap) == AV_PIX_FMT_NONE;
        check(ok, "the pixel formats of a capture card");
    }
    {
        int x, y, w, h;
        fit(1920, 1080, 1280, 720, x, y, w, h);
        bool ok = x == 0 && y == 0 && w == 1280 && h == 720;
        fit(640, 480, 1280, 720, x, y, w, h);
        ok &= w == 960 && h == 720 && x == 160 && y == 0;
        fit(720, 480, 1280, 720, x, y, w, h);
        ok &= h == 720 && w % 2 == 0 && x % 2 == 0;
        check(ok, "a 4:3 picture gets black bars at the sides");
    }

    //  Which picture of the card goes in the stream: a card of 60 a second,
    //  whose pictures come up to 20 ms late, for a stream of 30.
    {
        const auto steps = [](bool card_time, const std::function<int64_t(int64_t index)>& wakes){
            StreamFrames<int64_t> frames;
            std::vector<int64_t> out;
            int64_t next = 0;
            int64_t last = -1;
            for (int64_t index = 6; index < 300; index++){
                const int64_t due = 7000000 + index * 1000000 / 30;
                const int64_t now = wakes(index) + due;
                for (;; next++){
                    const int64_t made = next * 1000000 / 60;
                    const int64_t arrived = 7000000 + made + (next * 7919) % 20000;
                    if (arrived > now){
                        break;
                    }
                    frames.add(next, arrived, card_time ? 900000 + made : 0);
                }
                const StreamFrames<int64_t>::Item item = frames.at(due - FRAME_DELAY_US);
                if (last >= 0){
                    out.push_back(item.serial == 0 ? -1 : item.frame - last);
                }
                last = item.frame;
            }
            return out;
        };
        const auto even = [](const std::vector<int64_t>& list){
            //  (The first second: the clock of the card is not known well yet.)
            return std::all_of(list.begin() + 30, list.end(), [](int64_t step){ return step == 2; });
        };
        check(even(steps(true, [](int64_t){ return (int64_t)0; })), "each picture of the stream is two pictures of the card further");
        check(even(steps(true, [](int64_t index){ return index % 50 < 6 ? 200000 - index % 50 * 33333 : (int64_t)0; })),
            "also when the stream is up to 200 ms late now and then");
        const std::vector<int64_t> without = steps(false, [](int64_t){ return (int64_t)0; });
        check(std::all_of(without.begin(), without.end(), [](int64_t step){ return step >= 0 && step <= 4; }),
            "a card that does not say when it made its pictures: by when they came");

        StreamFrames<int> kept;
        check(kept.at(1000000).serial == 0, "no picture before the first one");
        for (int c = 0; c < 600; c++){
            kept.add(c, 1000000 + c * 16667, 0);
        }
        const size_t most = kept.size();
        const StreamFrames<int>::Item newest = kept.at(1000000 + 600 * 16667);
        check(most >= 15 && most <= 24 && newest.frame == 599 && kept.size() == 1, "only the pictures of the last moments are kept");
        check(kept.at(0).serial == newest.serial, "without a new picture the last one stays");
        check(pictures_to_leave_out(200000, 30) == 0 && pictures_to_leave_out(-5000, 30) == 0 && pictures_to_leave_out(350000, 30) == 3,
            "a stream that is a bit late catches up, a later one leaves pictures out");
    }

    //  The scene: overlay, chat column, laying them on NV12.
    {
        QString scene_log;
        const int scene_failed = run_scene_self_check(scene_log);
        check(scene_failed == 0, "the scene (overlay, chat column) is drawn and laid on the picture");
        log += scene_log;
    }
    //  The card's picture made smaller.
    {
        QString pixels_log;
        const int pixels_failed = run_stream_pixels_self_check(pixels_log);
        check(pixels_failed == 0, "the card's picture is made as large as the stream");
        log += pixels_log;
    }

    //  The libraries, and two seconds to a file (in a thread of its own:
    //  Media Foundation does not work in the window's thread, whose COM is
    //  single-threaded).
    const FFmpeg& ff = ffmpeg();
    check(ff.ok, ff.ok ? "FFmpeg of Qt Multimedia is loaded" : "FFmpeg of Qt Multimedia is loaded (it is not: see below)");
    if (!ff.ok){
        log += "    " + ff.error + "\n";
        return failed;
    }
    log += "    " + ff.version + "\n";
    {
        //  Which of the H.264 encoders this system could use are in FFmpeg
        //  (Linux: whether Qt's FFmpeg has VAAPI), and OpenH264.
        QString found;
        for (bool hardware : {true, false}){
            for (const char* name : video_encoders(hardware)){
                if (std::string(name) != "openh264" && ff.avcodec_find_encoder_by_name(name) != nullptr){
                    found += (found.isEmpty() ? "" : ", ") + QString(name);
                }
            }
        }
        log += "    H.264 encoders in FFmpeg: " + (found.isEmpty() ? QString("none") : found) + "\n";
#if defined(__linux__)
        QString openh264;
        openh264_available(openh264);
        log += "    OpenH264: " + openh264 + "\n";
#endif
    }
    const QString file = QDir::temp().filePath(QString("AIPlaysAll-DirectStream-test-%1.flv").arg(QCoreApplication::applicationPid()));
    const QString second_file = QDir::temp().filePath(QString("AIPlaysAll-DirectStream-test-%1-second.flv").arg(QCoreApplication::applicationPid()));
    QFile::remove(file);
    QFile::remove(second_file);
    QString error;
    QString second_error;
    QString encoder;
    bool skipped = false;
    PoolThread worker([&]{
        error = Streamer::run_test(file, skipped, encoder, second_file, &second_error);
    });
    worker.join();
    if (skipped){
        log += "  SKIPPED stream without OBS: encoding (no H.264 encoder here: " + error + ")\n";
        QFile::remove(file);
        QFile::remove(second_file);
        return failed;
    }
    check(error.isEmpty(), "two seconds of a made-up picture with the overlay and the chat column, and a tone, are encoded to FLV");
    if (!error.isEmpty()){
        log += "    " + error + "\n";
    }else{
        log += "    H.264 on " + encoder + ", " + QString::number(QFileInfo(file).size()) + " bytes\n";
    }
    //  The files read back: one H.264 and one AAC stream each.
    const auto read_back = [&](const QString& path){
        AVFormatContext* input = nullptr;
        const QByteArray name = path.toUtf8();
        bool ok = ff.avformat_open_input(&input, name.constData(), nullptr, nullptr) >= 0;
        if (ok){
            ok = ff.avformat_find_stream_info(input, nullptr) >= 0 && input->nb_streams == 2;
            bool h264 = false;
            bool aac = false;
            for (unsigned c = 0; ok && c < input->nb_streams; c++){
                h264 |= input->streams[c]->codecpar->codec_id == AV_CODEC_ID_H264;
                aac |= input->streams[c]->codecpar->codec_id == AV_CODEC_ID_AAC;
            }
            ok = ok && h264 && aac;
            if (ok){
                const double seconds = input->duration > 0 ? (double)input->duration / AV_TIME_BASE : 0;
                log += "    read back: " + QString::number(seconds, 'f', 2) + " s\n";
                ok = seconds > 1.5 && seconds < 2.6;
            }
            ff.avformat_close_input(&input);
        }
        return ok;
    };
    if (error.isEmpty()){
        check(read_back(file), "the file has H.264 and AAC and lasts about two seconds");
        check(second_error.isEmpty() && read_back(second_file), "the second destination gets the same stream");
        if (!second_error.isEmpty()){
            log += "    " + second_error + "\n";
        }
    }
    QFile::remove(file);
    QFile::remove(second_file);
    //  A second destination that does not work (a folder that is not there):
    //  the first gets its stream all the same.
    {
        const QString nowhere = QDir::temp().filePath(QString("AIPlaysAll-no-such-folder-%1/second.flv").arg(QCoreApplication::applicationPid()));
        PoolThread again([&]{
            error = Streamer::run_test(file, skipped, encoder, nowhere, &second_error);
        });
        again.join();
        check(error.isEmpty() && !second_error.isEmpty() && read_back(file),
            "a second destination that does not answer leaves the first alone");
        QFile::remove(file);
    }
#if defined(__linux__)
    //  Linux: each encoder on the processor that is here, on its own (the
    //  run above takes the first that works).
    struct Alone{
        const char* name;
        bool here;
        const char* what;
    };
    QString why_not;
    const Alone alone[] = {
        {"x264-process", x264_process_available(why_not), "x264 of the system's ffmpeg"},
        {"openh264", openh264_available(why_not), "OpenH264"},
    };
    for (const Alone& one : alone){
        if (!one.here){
            log += QString("  SKIPPED stream without OBS: encoding with %1 (not installed)\n").arg(one.what);
            continue;
        }
        const QString one_file = QDir::temp().filePath(
            QString("AIPlaysAll-DirectStream-test-%1-%2.flv").arg(QCoreApplication::applicationPid()).arg(one.name)
        );
        QFile::remove(one_file);
        QString one_error;
        QString one_encoder;
        bool one_skipped = false;
        only_encoder.store(one.name);
        PoolThread one_worker([&]{
            one_error = Streamer::run_test(one_file, one_skipped, one_encoder);
        });
        one_worker.join();
        only_encoder.store(nullptr);
        const qint64 bytes = QFileInfo(one_file).size();
        check(one_error.isEmpty() && bytes > 1000, (std::string("two seconds are encoded with ") + one.what).c_str());
        if (one_error.isEmpty()){
            log += "    H.264 on " + one_encoder + ", " + QString::number(bytes) + " bytes\n";
        }else{
            log += "    " + one_error + "\n";
        }
        QFile::remove(one_file);
    }
#endif
    return failed;
}



}
}
}
