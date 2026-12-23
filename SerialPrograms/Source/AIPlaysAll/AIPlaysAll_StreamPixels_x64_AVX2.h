/*  AIPlaysAll - The pixels of the stream (x64 AVX2)
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  What the stream without OBS does with every pixel of every picture
 *  (AIPlaysAll_DirectStream.cpp, AIPlaysAll_DirectStreamScene.cpp), 8 to 32 at a
 *  time. Its pictures are NV12: a row of brightness for each row of pixels, and
 *  for each two rows one with both colors in turn, for each two pixels.
 *
 *  Only on a processor with AVX2 (OK_13_Haswell).
 */

#ifndef PokemonAutomation_AIPlaysAll_StreamPixels_x64_AVX2_H
#define PokemonAutomation_AIPlaysAll_StreamPixels_x64_AVX2_H

#include <stdint.h>

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace DirectStream{


//  Two rows of a layer (ARGB32, premultiplied) laid on the two rows of brightness
//  and the row of colors under them: the numbers of the loop in blend_nv12(), to
//  the last bit. How many pixels it did, from the left; the loop does the rest.
int blend_rows_x64_AVX2(
    const uint32_t* layer0, const uint32_t* layer1, int width,
    uint8_t* luma0, uint8_t* luma1, uint8_t* chroma
);


//  Rows and pixels are mixed out of four neighbors, with numbers that are 64
//  together.
struct ShrinkRow{
    int32_t rows[4];
    int8_t counts[4];
};
//  Eight bytes of a row that is made smaller: two of the four bytes that each is
//  made of (which of the 16 from "from" on, and how much they count), and the
//  other two.
struct ShrinkStep{
    int32_t to;
    int32_t from[2];
    uint8_t bytes[2][16];
    int8_t counts[2][16];
};

//  A row out of four. "bytes": 32 or more.
void mix_rows_x64_AVX2(const uint8_t* const rows[4], const int8_t counts[4], int bytes, uint8_t* out);
//  And made smaller. "steps": an even number of them.
void shrink_row_x64_AVX2(const uint8_t* row, const ShrinkStep* steps, int count, uint8_t* out);


}
}
}
#endif
