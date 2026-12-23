/*  AIPlaysAll - The pixels of the stream
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The stream without OBS makes the card's picture smaller, 30 or 60 times a
 *  second. FFmpeg's scaler took 6.5 ms for each on a full PC (13 December 2026):
 *  the libraries that Qt brings for Windows are built with Microsoft's compiler,
 *  which leaves out the fast part of that scaler (it is written for another one).
 *  This does the same with AVX2 in a tenth of the time.
 *
 *  AIPlaysAll_StreamPixels_x64_AVX2.h: the part with AVX2.
 */

#ifndef PokemonAutomation_AIPlaysAll_StreamPixels_H
#define PokemonAutomation_AIPlaysAll_StreamPixels_H

#include <stdint.h>
#include <vector>
#include <QString>
#include "AIPlaysAll_StreamPixels_x64_AVX2.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace DirectStream{


//  Makes NV12 pictures smaller, at most to half their width and height, as
//  FFmpeg's SWS_BILINEAR does it: each pixel out of all those that it covers, up
//  to 4 x 4. For one thread.
class Nv12Shrinker{
public:
    //  "planes", "strides": the brightness and the colors. Every size even.
    //  False, and nothing is written: this cannot do it (other sizes, or no
    //  AVX2); then FFmpeg's scaler has to.
    bool shrink(
        const uint8_t* const planes[2], const int strides[2], int width, int height,
        uint8_t* const out[2], const int out_strides[2], int out_width, int out_height
    );

private:
    //  (Not used on a processor of another kind, an Arm Mac.)
    [[maybe_unused]] int m_width = 0;
    [[maybe_unused]] int m_height = 0;
    [[maybe_unused]] int m_out_width = 0;
    [[maybe_unused]] int m_out_height = 0;
    //  For the brightness, for the colors.
    std::vector<ShrinkRow> m_rows[2];
    std::vector<ShrinkStep> m_steps[2];
    std::vector<uint8_t> m_row;
};


//  Pictures of many sizes, against the same done one pixel after the other.
//  Adds what it checked to "log"; the number of things that went wrong.
int run_stream_pixels_self_check(QString& log);


}
}
}
#endif
