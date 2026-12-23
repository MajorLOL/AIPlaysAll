/*  AIPlaysAll - Fast JPEG (x64 AVX2)
 *
 *  The part of AIPlaysAll_FastJpeg.cpp that is compiled for AVX2: from pixels to
 *  the bits of the file.
 */

#ifndef PokemonAutomation_AIPlaysAll_FastJpeg_x64_AVX2_H
#define PokemonAutomation_AIPlaysAll_FastJpeg_x64_AVX2_H

#include <stddef.h>
#include <stdint.h>

namespace PokemonAutomation{
namespace AIPlaysAll{


//  The first of each pair: brightness, the second: colors.
struct FastJpegTables{
    //  What each of the 64 numbers of a block is multiplied by. In the order in
    //  which they come out of the transform: the frequency across times 8, plus
    //  the one down.
    alignas(32) float scale[2][64];
    //  The codes: the bits times 256, plus how many bits.
    uint32_t dc[2][16];
    uint32_t ac[2][256];
    //  The zigzag order of the file: the place of its number k in the order
    //  above, and the other way around.
    uint8_t place[64];
    uint8_t order[64];
};

//  What goes on from one row of blocks to the next.
struct FastJpegState{
    uint64_t bits = 0;      //  not written yet: the last "count" of these
    int count = 0;
    int last_dc[3] = {0, 0, 0};
};

//  At most this many bytes come out for 16 x 16 pixels: 6 blocks with 64 numbers
//  of 26 bits, all of them 255 (each is followed by a 0).
constexpr size_t FAST_JPEG_BYTES_PER_16 = 6 * 64 * 26 / 8 * 2;

//  The next 16 rows of the picture ("rows": how many of them are there: the last
//  one goes on below it). Gives back where the writing stopped.
uint8_t* fast_jpeg_rows_x64_AVX2(
    const uint8_t* pixels, size_t bytes_per_row, int width, int rows,
    const FastJpegTables& tables, FastJpegState& state, uint8_t* out
);


}
}
#endif
