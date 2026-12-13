/*  AIPlaysAll x264 through the system's ffmpeg (Linux)
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The stream without OBS on the processor, with x264: better pictures than
 *  OpenH264 for the same processor time. x264 is GPL, so it is not built
 *  into AIPlaysAll and the FFmpeg that comes with Qt does not have it; the
 *  program "ffmpeg" of the system (the package "ffmpeg", which on Ubuntu,
 *  Debian and Fedora has libx264) runs as a separate program: the pictures
 *  go in through a pipe as NV12, the H.264 comes back through another one.
 *
 *  Experimental: built and tested on GitHub's Linux machines only.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_X264Process_H
#define PokemonAutomation_AIPlaysAll_X264Process_H

#include <stdint.h>
#include <memory>
#include <vector>
#include <QString>

namespace PokemonAutomation{
namespace AIPlaysAll{


//  Where ffmpeg with libx264 is ("/usr/bin/ffmpeg"), or why there is none.
//  Looked for once; Linux only (elsewhere: false).
bool x264_process_available(QString& text);


class X264Process{
public:
    //  One picture of H.264 (Annex B, an access unit).
    struct Unit{
        std::vector<uint8_t> data;
        bool key = false;
    };

    ~X264Process();

    //  ffmpeg encoding pictures of width x height (even) at "fps", "kbps"
    //  constant, a key frame every "key_interval" pictures. Null with the
    //  reason in "error".
    static std::unique_ptr<X264Process> open(
        int width, int height, int fps, int kbps, int key_interval, QString& error
    );

    //  One picture in NV12. "out" gets the pictures that came back so far
    //  (with zerolatency usually this one), in order.
    bool encode(
        const uint8_t* y, int y_stride, const uint8_t* uv, int uv_stride,
        std::vector<Unit>& out, QString& error
    );
    //  The end: what ffmpeg still has.
    bool finish(std::vector<Unit>& out, QString& error);

private:
    X264Process() = default;
    struct Data;
    std::unique_ptr<Data> m_data;
};


}
}
#endif
