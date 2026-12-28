/*  AIPlaysAll Remote Play audio: the sound of the capture card for player 2
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cmath>
#include <cstring>
#include <mutex>
#include <QAudioDevice>
#include <QAudioFormat>
#include <QAudioSource>
#include <QIODevice>
#include <QMediaDevices>
#include "AIPlaysAll_CaptureCards.h"
#include "AIPlaysAll_FFmpeg.h"
#include "AIPlaysAll_RemotePlayAudio.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace RemotePlay{


namespace{

QByteArray sound_message(uint8_t format, uint32_t number, const char* data, size_t size){
    QByteArray message;
    message.resize((qsizetype)(SOUND_HEADER + size));
    uint8_t* out = reinterpret_cast<uint8_t*>(message.data());
    out[0] = 'A';
    out[1] = format;
    out[2] = (uint8_t)(number & 0xff);
    out[3] = (uint8_t)((number >> 8) & 0xff);
    out[4] = (uint8_t)((number >> 16) & 0xff);
    out[5] = (uint8_t)((number >> 24) & 0xff);
    if (size > 0){
        memcpy(out + SOUND_HEADER, data, size);
    }
    return message;
}

}


struct SoundEncoder::Data{
    uint8_t format = SOUND_PCM;
    std::string name = "PCM";
    AVCodecContext* codec = nullptr;
    AVFrame* frame = nullptr;
    AVPacket* packet = nullptr;
    int piece = SOUND_PIECE;
    std::vector<float> pending;     //  interleaved
    uint32_t number = 0;
    int64_t pts = 0;

    ~Data(){
        const FFmpegLibrary& ff = ffmpeg_library();
        if (frame != nullptr){
            ff.av_frame_free(&frame);
        }
        if (packet != nullptr){
            ff.av_packet_free(&packet);
        }
        if (codec != nullptr){
            ff.avcodec_free_context(&codec);
        }
    }
};

SoundEncoder::SoundEncoder() : m(new Data()) {}
SoundEncoder::~SoundEncoder() = default;

uint8_t SoundEncoder::format() const{
    return m->format;
}
std::string SoundEncoder::name() const{
    return m->name;
}

void SoundEncoder::open(bool opus){
    m.reset(new Data());
    if (!opus){
        return;
    }
    const FFmpegLibrary& ff = ffmpeg_library();
    if (!ff.ok){
        return;
    }
    for (const char* name : {"libopus", "opus"}){
        const AVCodec* codec = ff.avcodec_find_encoder_by_name(name);
        if (codec == nullptr){
            continue;
        }
        AVCodecContext* context = ff.avcodec_alloc_context3(codec);
        if (context == nullptr){
            return;
        }
        const bool own = std::string(name) == "opus";
        context->sample_rate = SOUND_RATE;
        context->sample_fmt = own ? AV_SAMPLE_FMT_FLTP : AV_SAMPLE_FMT_FLT;
        ff.av_channel_layout_default(&context->ch_layout, SOUND_CHANNELS);
        context->bit_rate = 96000;
        context->time_base = AVRational{1, SOUND_RATE};
        //  FFmpeg's own Opus encoder is marked experimental.
        context->strict_std_compliance = FF_COMPLIANCE_EXPERIMENTAL;
        AVDictionary* options = nullptr;
        if (!own){
            ff.av_dict_set(&options, "application", "lowdelay", 0);
            ff.av_dict_set(&options, "frame_duration", "20", 0);
        }else{
            //  Its own looks ahead up to 157.5 ms by default (frames of 2.5 ms
            //  in a queue): at most 20 ms, as libopus's pieces.
            ff.av_dict_set(&options, "opus_delay", "20", 0);
        }
        const int result = ff.avcodec_open2(context, codec, &options);
        ff.av_dict_free(&options);
        if (result < 0 || context->frame_size <= 0){
            ff.avcodec_free_context(&context);
            continue;
        }
        AVFrame* frame = ff.av_frame_alloc();
        AVPacket* packet = ff.av_packet_alloc();
        bool ok = frame != nullptr && packet != nullptr;
        if (ok){
            frame->format = context->sample_fmt;
            frame->nb_samples = context->frame_size;
            frame->sample_rate = SOUND_RATE;
            ff.av_channel_layout_default(&frame->ch_layout, SOUND_CHANNELS);
            ok = ff.av_frame_get_buffer(frame, 0) >= 0;
        }
        if (!ok){
            if (frame != nullptr){
                ff.av_frame_free(&frame);
            }
            if (packet != nullptr){
                ff.av_packet_free(&packet);
            }
            ff.avcodec_free_context(&context);
            return;
        }
        m->codec = context;
        m->frame = frame;
        m->packet = packet;
        m->piece = context->frame_size;
        m->format = SOUND_OPUS;
        m->name = own ? "Opus (FFmpeg's own)" : "Opus (libopus)";
        return;
    }
}

std::vector<QByteArray> SoundEncoder::push(const float* samples, size_t frames){
    std::vector<QByteArray> messages;
    m->pending.insert(m->pending.end(), samples, samples + frames * SOUND_CHANNELS);
    const size_t piece = (size_t)m->piece * SOUND_CHANNELS;
    size_t used = 0;
    while (m->pending.size() - used >= piece){
        const float* in = m->pending.data() + used;
        used += piece;
        if (m->format == SOUND_PCM){
            std::vector<int16_t> pcm(piece);
            for (size_t c = 0; c < piece; c++){
                const float v = std::clamp(in[c], -1.0f, 1.0f);
                pcm[c] = (int16_t)std::lround(v * 32767.0f);
            }
            messages.push_back(sound_message(
                SOUND_PCM, m->number++, reinterpret_cast<const char*>(pcm.data()), pcm.size() * sizeof(int16_t)
            ));
            continue;
        }
        const FFmpegLibrary& ff = ffmpeg_library();
        AVFrame* frame = m->frame;
        if (ff.av_frame_make_writable(frame) < 0){
            continue;
        }
        if (frame->format == AV_SAMPLE_FMT_FLTP){
            float* left = reinterpret_cast<float*>(frame->data[0]);
            float* right = reinterpret_cast<float*>(frame->data[1]);
            for (int c = 0; c < m->piece; c++){
                left[c] = in[2 * c];
                right[c] = in[2 * c + 1];
            }
        }else{
            memcpy(frame->data[0], in, piece * sizeof(float));
        }
        frame->pts = m->pts;
        m->pts += m->piece;
        if (ff.avcodec_send_frame(m->codec, frame) < 0){
            continue;
        }
        while (ff.avcodec_receive_packet(m->codec, m->packet) == 0){
            messages.push_back(sound_message(
                SOUND_OPUS, m->number++, reinterpret_cast<const char*>(m->packet->data), (size_t)m->packet->size
            ));
            ff.av_packet_unref(m->packet);
        }
    }
    m->pending.erase(m->pending.begin(), m->pending.begin() + (std::ptrdiff_t)used);
    return messages;
}


//  ---- the sound of the card

namespace{

//  Any rate and number of channels to 48 kHz stereo, by straight lines
//  between the samples (enough for game sound over the internet).
class Resampler{
public:
    void reset(){
        m_position = 0;
        m_has_last = false;
    }
    void run(const float* in, size_t frames, int rate, int channels, std::vector<float>& out){
        out.clear();
        if (frames == 0 || rate <= 0 || channels <= 0){
            return;
        }
        auto left = [&](size_t c){ return in[c * (size_t)channels]; };
        auto right = [&](size_t c){ return in[c * (size_t)channels + (channels > 1 ? 1 : 0)]; };
        if (rate == SOUND_RATE){
            out.resize(frames * 2);
            for (size_t c = 0; c < frames; c++){
                out[2 * c] = left(c);
                out[2 * c + 1] = right(c);
            }
            return;
        }
        //  The sample before this block counts as sample -1.
        const double step = (double)rate / SOUND_RATE;
        while (true){
            const double at = m_position;
            const long index = (long)std::floor(at);
            if (index + 1 >= (long)frames){
                break;
            }
            const double t = at - (double)index;
            float l0, r0;
            if (index < 0){
                l0 = m_has_last ? m_last_left : left(0);
                r0 = m_has_last ? m_last_right : right(0);
            }else{
                l0 = left((size_t)index);
                r0 = right((size_t)index);
            }
            const float l1 = left((size_t)(index + 1));
            const float r1 = right((size_t)(index + 1));
            out.push_back((float)(l0 + (l1 - l0) * t));
            out.push_back((float)(r0 + (r1 - r0) * t));
            m_position += step;
        }
        m_position -= (double)frames;
        m_last_left = left(frames - 1);
        m_last_right = right(frames - 1);
        m_has_last = true;
    }
private:
    double m_position = 0;
    bool m_has_last = false;
    float m_last_left = 0;
    float m_last_right = 0;
};

std::mutex g_lock;
SoundSink g_sink;
SoundEncoder g_encoder;
bool g_encoder_open = false;
Resampler g_resampler;
std::vector<float> g_resampled;
std::string g_how;

//  What the QAudioSource writes, as floats, straight to push_sound().
class SoundTap : public QIODevice{
public:
    void set_format(const QAudioFormat& format){
        m_format = format;
    }
protected:
    virtual qint64 readData(char*, qint64) override{
        return -1;
    }
    virtual qint64 writeData(const char* data, qint64 bytes) override{
        m_samples.clear();
        switch (m_format.sampleFormat()){
        case QAudioFormat::UInt8:
            for (qint64 c = 0; c < bytes; c++){
                m_samples.push_back(((float)(unsigned char)data[c] - 128.0f) / 128.0f);
            }
            break;
        case QAudioFormat::Int16:
            for (qint64 c = 0; c + 1 < bytes; c += 2){
                int16_t sample;
                memcpy(&sample, data + c, 2);
                m_samples.push_back((float)sample / 32768.0f);
            }
            break;
        case QAudioFormat::Int32:
            for (qint64 c = 0; c + 3 < bytes; c += 4){
                int32_t sample;
                memcpy(&sample, data + c, 4);
                m_samples.push_back((float)((double)sample / 2147483648.0));
            }
            break;
        case QAudioFormat::Float:
            for (qint64 c = 0; c + 3 < bytes; c += 4){
                float sample;
                memcpy(&sample, data + c, 4);
                m_samples.push_back(sample);
            }
            break;
        default:
            break;
        }
        const int channels = std::max(1, m_format.channelCount());
        push_sound(m_samples.data(), m_samples.size() / (size_t)channels, m_format.sampleRate(), channels);
        return bytes;
    }
private:
    QAudioFormat m_format;
    std::vector<float> m_samples;
};

SoundTap& tap(){
    static SoundTap instance;
    return instance;
}
std::unique_ptr<QAudioSource>& source(){
    static std::unique_ptr<QAudioSource> instance;
    return instance;
}

}


void push_sound(const float* samples, size_t frames, int rate, int channels){
    std::lock_guard<std::mutex> lg(g_lock);
    if (!g_sink.wanted || !g_sink.wanted()){
        //  Nobody hears it: what waits is dropped, so a new player 2 starts
        //  with the sound of now.
        g_encoder_open = false;
        g_resampler.reset();
        return;
    }
    const bool pcm = g_sink.wants_pcm && g_sink.wants_pcm();
    if (!g_encoder_open || (g_encoder.format() == SOUND_PCM) != pcm){
        g_encoder.open(!pcm);
        g_encoder_open = true;
    }
    g_resampler.run(samples, frames, rate, channels, g_resampled);
    const std::vector<QByteArray> messages = g_encoder.push(g_resampled.data(), g_resampled.size() / 2);
    if (!messages.empty()){
        g_how = g_encoder.name();
        if (g_sink.send){
            g_sink.send(messages);
        }
    }
}

std::string sound_how(){
    std::lock_guard<std::mutex> lg(g_lock);
    return g_how;
}

std::string start_sound(SoundSink sink){
    stop_sound();
    {
        std::lock_guard<std::mutex> lg(g_lock);
        g_sink = std::move(sink);
        g_encoder_open = false;
        g_resampler.reset();
        g_how.clear();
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
        return "no sound of a capture card is known (the setup page picks it): the players hear nothing.";
    }
    QAudioFormat format;
    format.setSampleRate(SOUND_RATE);
    format.setChannelCount(SOUND_CHANNELS);
    format.setSampleFormat(QAudioFormat::Float);
    if (!device.isFormatSupported(format)){
        format = device.preferredFormat();
    }
    tap().set_format(format);
    if (!tap().isOpen()){
        tap().open(QIODevice::WriteOnly);
    }
    source().reset(new QAudioSource(device, format));
    //  Small pieces from the card: 10 ms at a time.
    source()->setBufferSize((qsizetype)format.bytesForDuration(10000));
    source()->start(&tap());
    return "the sound for the players: " + device.description().toStdString() + ", " +
        std::to_string(format.sampleRate()) + " Hz, " + std::to_string(format.channelCount()) + " channels.";
}

void stop_sound(){
    if (source()){
        source()->stop();
        source().reset();
    }
    std::lock_guard<std::mutex> lg(g_lock);
    g_sink = SoundSink();
    g_encoder_open = false;
    g_how.clear();
}


int run_sound_self_check(QString& log){
    int failed = 0;
    auto check = [&](bool ok, const QString& what){
        log += QString(ok ? "  PASSED " : "  FAILED ") + what + "\n";
        if (!ok){
            failed++;
        }
    };

    //  PCM: 50 ms in pieces of 20 ms, the rest waits.
    {
        SoundEncoder encoder;
        encoder.open(false);
        std::vector<float> samples(2400 * 2, 0.5f);
        const std::vector<QByteArray> messages = encoder.push(samples.data(), 2400);
        bool ok = messages.size() == 2;
        for (size_t c = 0; ok && c < messages.size(); c++){
            ok = messages[c].size() == (qsizetype)(SOUND_HEADER + SOUND_PIECE * 2 * 2);
            if (!ok){
                break;
            }
            const uint8_t* m = reinterpret_cast<const uint8_t*>(messages[c].constData());
            int16_t first;
            memcpy(&first, m + SOUND_HEADER, 2);
            ok = m[0] == 'A' && m[1] == SOUND_PCM && m[2] == c && first == 16384;
        }
        check(ok, "50 ms of sound gives two PCM pieces of 20 ms, numbered, with their samples");
        const std::vector<QByteArray> more = encoder.push(samples.data(), 480);
        check(more.size() == 1, "the 10 ms that waited and 10 ms more give one piece");
    }

    //  44.1 kHz mono to 48 kHz stereo.
    {
        Resampler resampler;
        std::vector<float> out;
        std::vector<float> all;
        std::vector<float> in(441);
        for (int block = 0; block < 10; block++){
            for (size_t c = 0; c < in.size(); c++){
                in[c] = (float)std::sin(2 * 3.14159265 * 1000 * (double)(block * 441 + (int)c) / 44100);
            }
            resampler.run(in.data(), in.size(), 44100, 1, out);
            all.insert(all.end(), out.begin(), out.end());
        }
        const size_t frames = all.size() / 2;
        bool same = true;
        double largest_step = 0;
        for (size_t c = 0; c < frames; c++){
            same = same && all[2 * c] == all[2 * c + 1];
            if (c > 0){
                largest_step = std::max(largest_step, (double)std::fabs(all[2 * c] - all[2 * c - 2]));
            }
        }
        check(frames >= 4790 && frames <= 4801, QString("100 ms at 44.1 kHz become about 4800 samples at 48 kHz (%1)").arg(frames));
        check(same, "mono is played on both sides");
        check(largest_step < 0.2, "the 1 kHz tone stays smooth over the blocks (no jumps between them)");
    }

    //  Opus, when this FFmpeg has it.
    {
        SoundEncoder encoder;
        encoder.open(true);
        if (encoder.format() != SOUND_OPUS){
            log += "  SKIPPED Opus: this FFmpeg has no Opus encoder; player 2 gets PCM (1.5 Mbit/s).\n";
        }else{
            std::vector<float> samples(48000 * 2);
            for (size_t c = 0; c < 48000; c++){
                samples[2 * c] = samples[2 * c + 1] = (float)(0.3 * std::sin(2 * 3.14159265 * 440 * (double)c / 48000));
            }
            const std::vector<QByteArray> messages = encoder.push(samples.data(), 48000);
            size_t bytes = 0;
            for (const QByteArray& message : messages){
                bytes += (size_t)message.size();
            }
            check(messages.size() >= 45, QString("one second gives about 50 Opus pieces (%1, %2)")
                .arg(messages.size()).arg(QString::fromStdString(encoder.name())));
            check(bytes > 2000 && bytes < 30000, QString("one second of Opus is small (%1 bytes)").arg(bytes));
        }
    }
    return failed;
}


}
}
}
