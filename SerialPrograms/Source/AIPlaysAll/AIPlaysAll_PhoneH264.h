/*  AIPlaysAll Phone H.264: the live picture of the phone as video
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Agent 0.6.0 gives the screen of the phone as scrcpy's server sends it
 *  (GET /v1/video.h264): H.264 with scrcpy's own framing, passed on by the
 *  agent as it comes. Before, the agent unpacked that video, made a JPEG
 *  of each picture (about ten a second at most) and the computer unpacked the
 *  JPEG again. Now the computer unpacks the video itself, with the FFmpeg that
 *  Qt Multimedia brings along (AIPlaysAll_FFmpeg): as many pictures as the
 *  screen changes (up to 30 a second here), sooner, and without the blur of JPEG.
 *
 *  The framing (scrcpy's demuxer.c): 12 bytes first, the codec ("h264") and
 *  the width and height (big-endian 32-bit); then each packet as 8 bytes of
 *  PTS and flags (bit 63: SPS/PPS, bit 62: key frame), 4 bytes of length and
 *  its bytes. Every packet is one picture, so a picture is unpacked the moment
 *  it is complete (plain H.264 would wait for the next one to know where it ends).
 *
 *  Experimental: checked with a made-up stream (--mobile-test); not yet with a
 *  real phone.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_PhoneH264_H
#define PokemonAutomation_AIPlaysAll_PhoneH264_H

#include <stdint.h>
#include <functional>
#include <memory>
#include <mutex>
#include <vector>
#include <QByteArray>
#include <QImage>
#include <QSize>
#include <QString>

struct AVCodecContext;
struct AVFrame;
struct AVPacket;

namespace PokemonAutomation{
namespace AIPlaysAll{


//  A picture of the phone as the video has it (YUV). Its pixels are made when
//  someone asks for them, as wide as is asked: most pictures are never looked
//  at (the bot looks a few times a second, nobody looks at a window that is
//  hidden), and making the pixels of all of them took as much time as
//  unpacking the video. What was made is kept, so who asks for the same
//  width again gets it at once. For every thread.
class PhoneFrame{
public:
    //  Takes the picture over from the decoder.
    explicit PhoneFrame(AVFrame* frame);
    ~PhoneFrame();
    PhoneFrame(const PhoneFrame&) = delete;
    PhoneFrame& operator=(const PhoneFrame&) = delete;

    //  As the video has it.
    int width() const{ return m_width; }
    int height() const{ return m_height; }
    //  The size of picture(width).
    QSize size_at(int width) const;
    //  The picture "width" pixels wide (0: as it came), as RGB32. Null: it
    //  cannot be made.
    QImage picture(int width) const;

    //  How many pictures were made in the whole program (for the test).
    static uint64_t made();

private:
    //  (m_lock is held.) One that was made before, or null; and a new one.
    QImage kept(const QSize& size) const;
    QImage make(const QSize& size) const;
    AVFrame* m_frame;
    int m_width;
    int m_height;
    mutable std::mutex m_lock;
    mutable std::vector<QImage> m_made;
};


class ScrcpyH264Decoder{
public:
    ScrcpyH264Decoder();
    ~ScrcpyH264Decoder();
    ScrcpyH264Decoder(const ScrcpyH264Decoder&) = delete;
    ScrcpyH264Decoder& operator=(const ScrcpyH264Decoder&) = delete;

    //  False when the computer cannot unpack H.264 ("error": FFmpeg is missing
    //  or has no H.264 decoder).
    bool open(QString& error);

    //  Takes the bytes as they came. Each picture that is complete is given to
    //  "picture", with the milliseconds that unpacking took. False: the bytes
    //  are not that stream ("error" says why).
    using PictureFn = std::function<void(const std::shared_ptr<const PhoneFrame>& picture, double msec)>;
    bool feed(const char* data, qsizetype size, const PictureFn& picture, QString& error);

    //  The size of the video as the phone sends it (0 before its header).
    int video_width() const{ return m_video_width; }
    int video_height() const{ return m_video_height; }
    //  Packets and pictures so far.
    uint64_t packets() const{ return m_packets; }
    uint64_t pictures() const{ return m_pictures; }

private:
    bool decode(const QByteArray& packet, bool key, const PictureFn& picture, QString& error);
    void close();

    AVCodecContext* m_codec = nullptr;
    AVPacket* m_packet = nullptr;
    AVFrame* m_frame = nullptr;

    QByteArray m_buffer;
    bool m_header = false;
    QByteArray m_config;            //  SPS and PPS: they go with the next packet
    int m_video_width = 0;
    int m_video_height = 0;
    uint64_t m_packets = 0;
    uint64_t m_pictures = 0;
};


}
}
#endif
