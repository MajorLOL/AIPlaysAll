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
 *  The framing (scrcpy's demuxer.c, since scrcpy 4.0): 4 bytes first, the codec
 *  ("h264"); then packets that start with 12 bytes. When the first bit of those
 *  is 1 they are all of it: a new video starts here (the first one, and again
 *  when the phone was turned), with its width and height in the last 8 bytes
 *  (big-endian 32-bit). Else they are 8 bytes of PTS and flags (bit 62:
 *  SPS/PPS, bit 61: key frame) and 4 bytes of length, and its bytes come after
 *  them. (Until 28 December 2026 this was scrcpy 3.3.3: the width and height
 *  behind the codec, and the flags one bit higher.) Every packet is one picture, so a picture is unpacked the moment
 *  it is complete (plain H.264 would wait for the next one to know where it ends).
 *
 *  Unpacking twenty pictures a second took 4.5% of a 6-core PC (22 December
 *  2026), the largest part of an installation that plays Pokemon GO. The
 *  graphics chip of nearly every computer has a part of its own for that
 *  (D3D11VA on Windows). It is used once it has shown that it gives the same
 *  pictures as the processor: both unpack the first ones, and they are compared
 *  to the last bit. A chip that cannot, gives another picture or stops later on:
 *  the processor does it, as before.
 *
 *  Experimental: checked with a made-up stream (--mobile-test); not yet with a
 *  real phone.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_PhoneH264_H
#define PokemonAutomation_AIPlaysAll_PhoneH264_H

#include <stdint.h>
#include <atomic>
#include <functional>
#include <memory>
#include <mutex>
#include <vector>
#include <QByteArray>
#include <QImage>
#include <QSize>
#include <QString>

struct AVFrame;

namespace PokemonAutomation{
namespace AIPlaysAll{


//  A picture of FFmpeg, freed when it is let go of.
struct FreeAVFrame{
    void operator()(AVFrame* frame) const;
};
using AVFramePtr = std::unique_ptr<AVFrame, FreeAVFrame>;


//  A picture of the phone as the video has it (YUV). Its pixels are made when
//  someone asks for them, as wide as is asked: most pictures are never looked
//  at (the bot looks a few times a second, nobody looks at a window that is
//  hidden), and making the pixels of all of them took as much time as
//  unpacking the video. What was made is kept, so who asks for the same
//  width again gets it at once. For every thread.
class PhoneFrame{
public:
    //  Takes the picture over from the decoder. One that the graphics chip
    //  unpacked stays in its memory until someone asks for the pixels; "lost" is
    //  set when it cannot be read back from there.
    explicit PhoneFrame(AVFramePtr frame, std::shared_ptr<std::atomic<bool>> lost = nullptr);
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
    //  (m_lock is held, for all three.) False: the graphics chip does not give it back.
    bool in_memory() const;
    //  One that was made before, or null; and a new one.
    QImage kept(const QSize& size) const;
    QImage make(const QSize& size) const;

    mutable AVFramePtr m_frame;
    std::shared_ptr<std::atomic<bool>> m_lost;
    int m_width;
    int m_height;
    mutable std::mutex m_lock;
    mutable std::vector<QImage> m_made;
};


//  One decoder of FFmpeg for that video. For one thread.
class H264Unpacker{
public:
    virtual ~H264Unpacker() = default;

    //  The pictures that this packet completes. Below zero: FFmpeg's error.
    virtual int unpack(const QByteArray& packet, bool key, std::vector<AVFramePtr>& pictures) = 0;

    //  For the graphics chip's: its first pictures were the processor's, and it
    //  goes on alone. Or it gave another one, or stopped: it is not used again.
    virtual void trusted(){}
    virtual void give_up(const QString& why){
        (void)why;
    }
};
//  The one that calculates on the processor. Null: this computer has none ("error").
std::unique_ptr<H264Unpacker> processor_h264(QString& error);
//  The graphics chip's. Null: this computer has none, or it went wrong since the
//  program was started ("error").
std::unique_ptr<H264Unpacker> graphics_h264(QString& error);


class ScrcpyH264Decoder{
public:
    //  "graphics": where the graphics chip's decoder comes from (the test has its own).
    using GraphicsFn = std::function<std::unique_ptr<H264Unpacker>(QString& error)>;
    explicit ScrcpyH264Decoder(GraphicsFn graphics = graphics_h264);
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

    //  The graphics chip unpacks the video (it gave the same pictures), and how
    //  many of the pictures were its own.
    bool on_graphics() const{ return m_graphics != nullptr && m_processor == nullptr; }
    uint64_t graphics_pictures() const{ return m_graphics_pictures; }
    //  It did, and stopped: the pictures go on from the next key frame only, so
    //  the caller connects again. (The processor unpacks them then.)
    bool graphics_lost();

    //  So many pictures have to be the same before the processor stops.
    static constexpr int SAME_PICTURES = 60;

private:
    bool decode(const QByteArray& packet, bool key, const PictureFn& picture, QString& error);
    bool start_at_key_frame(QString& error);
    void compare(const std::vector<AVFramePtr>& right, int right_result, const std::vector<AVFramePtr>& its, int its_result);
    void stop_graphics(const QString& why);

    const GraphicsFn m_graphics_from;
    std::unique_ptr<H264Unpacker> m_processor;
    std::unique_ptr<H264Unpacker> m_graphics;
    bool m_graphics_off = false;                    //  not (again) for this video
    int m_same = 0;                                 //  pictures that were the same in both
    std::shared_ptr<std::atomic<bool>> m_lost;      //  (see PhoneFrame)
    uint64_t m_graphics_pictures = 0;

    QByteArray m_buffer;
    bool m_header = false;
    QByteArray m_config;            //  SPS and PPS: they go with the next packet
    QByteArray m_last_config;       //  (kept: another one is another video)
    int m_video_width = 0;
    int m_video_height = 0;
    uint64_t m_packets = 0;
    uint64_t m_pictures = 0;
};


}
}
#endif
