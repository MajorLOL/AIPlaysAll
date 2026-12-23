/*  Video Frame Conversion (x64 AVX2)
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  AIPlaysAll: the bilinear conversion of VideoFrameConversion.cpp, 16 pixels
 *  at a time. The same numbers to the last bit.
 *
 */

#ifndef PokemonAutomation_VideoPipeline_VideoFrameConversion_x64_AVX2_H
#define PokemonAutomation_VideoPipeline_VideoFrameConversion_x64_AVX2_H

#include <stddef.h>
#include <stdint.h>

namespace PokemonAutomation{

struct YuvConversion;


//  Where a frame has its Y(row, column), and its color samples: U and V of a
//  sample row, as pointers with a step.
struct YuvLayout{
    const uint8_t* y = nullptr;
    int y_stride = 0;
    int y_step = 1;
    const uint8_t* u = nullptr;
    const uint8_t* v = nullptr;
    int uv_stride = 0;
    int uv_step = 1;
    int uv_width = 0;
    int uv_height = 0;
    bool vertical_subsampled = true;
};


//  The smallest width that yuv_to_rgb32_bilinear_x64_AVX2() converts.
constexpr size_t YUV_AVX2_MIN_WIDTH = 32;

//  A frame to ARGB32, with the colors between their samples ("bilinear" in
//  YUV_CONVERSIONS). Only on a processor with AVX2 (OK_13_Haswell).
void yuv_to_rgb32_bilinear_x64_AVX2(
    const YuvLayout& layout, const YuvConversion& conversion,
    size_t width, size_t height,
    uint32_t* out, size_t out_bytes_per_row
);


}
#endif
