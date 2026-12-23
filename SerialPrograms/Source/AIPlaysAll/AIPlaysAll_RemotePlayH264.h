/*  AIPlaysAll Remote Play H.264: the picture for player 2, made small and fast
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Part 2 of player 2 over the internet (MajorLOL, 14 December 2026: "quicksync
 *  eerst"). The picture of the capture card goes to player 2 as H.264, made by
 *  the video chip of this computer where there is one: on Windows Media
 *  Foundation's encoder (h264_mf, on an Intel processor QuickSync), on macOS
 *  VideoToolbox, on Linux NVIDIA's encoder or x264 of the FFmpeg that came with
 *  Qt. Set for the least delay: no B-frames, no look-ahead, one picture in and
 *  one out, a key frame only at the start and when player 2's browser asks for
 *  one. The browser unpacks it with WebCodecs (its own video chip).
 *
 *  A picture is about 20 times smaller than the JPEG of part 1, so the line
 *  carries 60 pictures a second where JPEG gave 20 to 30.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_RemotePlayH264_H
#define PokemonAutomation_AIPlaysAll_RemotePlayH264_H

#include <stdint.h>
#include <memory>
#include <string>
#include <vector>
#include <QByteArray>
#include <QImage>
#include <QString>

class QVideoFrame;

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace RemotePlay{


//  The encoders tried, in turn, on this system (FFmpeg's names).
std::vector<std::string> live_h264_encoders();

//  One H.264 stream of a fixed size.
class LiveH264{
public:
    LiveH264();
    ~LiveH264();
    LiveH264(const LiveH264&) = delete;
    void operator=(const LiveH264&) = delete;

    //  The first encoder of live_h264_encoders() (or "only" when it is not
    //  empty) that opens for this size. Width and height are made even.
    bool open(int width, int height, int fps, int kbps, QString& error, const std::string& only = std::string());
    bool is_open() const;
    const std::string& name() const;
    int width() const;
    int height() const;

    //  One picture (any size: it is scaled to the stream's). "key": make it a
    //  key frame. What came out goes to "out" as Annex B (start codes), a key
    //  frame with its SPS and PPS in front; it can be empty while the encoder
    //  still holds the picture (the next call gives it). "is_key" says whether
    //  "out" is a key frame.
    bool encode(const QImage& image, bool key, QByteArray& out, bool& is_key, QString& error);

    //  The same in two steps, for a picture as the capture card gives it (NV12).
    //  take() makes it smaller with the stream's own code (AIPlaysAll_StreamPixels.h),
    //  without making it RGB first: 0.5 ms for 1920 x 1080, where RGB and back
    //  took 6 (with the FFmpeg that Qt brings for Windows). False: not for this
    //  picture (another format or range, much larger, no AVX2); then it has to
    //  become an image, for the function above.
    bool take(const QVideoFrame& picture);
    bool encode_taken(bool key, QByteArray& out, bool& is_key, QString& error);

private:
    struct Data;
    std::unique_ptr<Data> m;
};


//  The parts of an Annex B stream: the type of each unit (7 = SPS, 8 = PPS,
//  5 = a key frame's slice).
std::vector<int> annexb_unit_types(const uint8_t* data, size_t size);

//  "avc1.PPCCLL" for WebCodecs, from the SPS in an Annex B key frame; empty
//  when there is none.
std::string avc_codec_string(const uint8_t* data, size_t size);


//  One message of the "h264" channel: a part of one picture.
//    0     'H'
//    1     flags: 1 = key frame
//    2-3   the milliseconds this computer took to make it (uint16, LE)
//    4-7   the number of the picture (uint32, LE)
//    8     the number of this part (from 0)
//    9     how many parts the picture has
//    10-   the bytes
constexpr size_t H264_HEADER = 10;
constexpr size_t H264_PART = 48 * 1024;
std::vector<QByteArray> h264_messages(const QByteArray& picture, bool key, uint32_t number, int encode_ms);


//  For the setup test: the encoders, the parts and the codec string. Returns
//  how many checks failed.
int run_live_h264_self_check(QString& log);


}
}
}
#endif
