/*  AIPlaysAll OpenH264: Cisco's H.264 encoder on the processor (Linux)
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The stream to Twitch without OBS needs an H.264 encoder. On Windows and
 *  macOS the system has one; on Linux the FFmpeg that comes with Qt has only
 *  the graphics chip's (NVIDIA, Intel/AMD through VAAPI) and no x264 (GPL).
 *  OpenH264 (Cisco, BSD) is the one on the processor: the program does not
 *  ship it, it uses the library that is on the computer (the package
 *  "libopenh264-7" or "openh264", or Cisco's own binary put next to the
 *  program). It is loaded at run time, the first time it is needed.
 *
 *  Experimental: built and tested on GitHub's Linux machines only.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_OpenH264_H
#define PokemonAutomation_AIPlaysAll_OpenH264_H

#include <stdint.h>
#include <memory>
#include <vector>
#include <QString>

namespace PokemonAutomation{
namespace AIPlaysAll{


//  Where the library is and its version ("2.4.1 (libopenh264.so.7)"), or why
//  there is none. Loaded once; Linux only (elsewhere: false).
bool openh264_available(QString& text);


class OpenH264Encoder{
public:
    ~OpenH264Encoder();

    //  An encoder for pictures of width x height (even) at "fps", "kbps"
    //  constant, a key frame every "key_interval" pictures. Null with the
    //  reason in "error".
    static std::unique_ptr<OpenH264Encoder> open(
        int width, int height, int fps, int kbps, int key_interval, QString& error
    );

    //  One picture in I420 (the three planes). "out" gets its H.264 (Annex
    //  B, with SPS and PPS before each key frame), or nothing when the
    //  encoder skips it to keep the bit rate.
    bool encode(
        const uint8_t* y, int y_stride,
        const uint8_t* u, int u_stride,
        const uint8_t* v, int v_stride,
        int64_t time_ms,
        std::vector<uint8_t>& out, bool& key, QString& error
    );

private:
    OpenH264Encoder() = default;
    struct Data;
    std::unique_ptr<Data> m_data;
};


}
}
#endif
