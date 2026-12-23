/*  Video Frame Conversion (x64 AVX2)
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include "Common/Cpp/CpuId/CpuId.h"
#ifdef PA_AutoDispatch_x64_13_Haswell

#include <algorithm>
#include <vector>
#include <immintrin.h>
#include "Common/Compiler.h"
#include "VideoFrameConversion.h"
#include "VideoFrameConversion_x64_AVX2.h"

namespace PokemonAutomation{
namespace{


//  The color samples of a row of pixels: U and V in turn, mixed from the two
//  sample rows around it (times 4), with one more sample at each end (the
//  first and the last again), so that a sample always has its neighbors.
//
//      "w3" is the row that counts for three quarters, "w1" the other one.
void mix_samples(const YuvLayout& layout, const uint8_t* u3, const uint8_t* v3, const uint8_t* u1, const uint8_t* v1, uint16_t* mix){
    const size_t samples = (size_t)layout.uv_width;
    const size_t step = (size_t)layout.uv_step;
    size_t s = 0;
    if (step == 2){
        //  NV12 (U first) and NV21 (V first): 8 samples at a time, both
        //  colors in one load.
        const bool u_first = u3 < v3;
        const uint8_t* c3 = u_first ? u3 : v3;
        const uint8_t* c1 = u_first ? u1 : v1;
        const __m256i swap = _mm256_setr_epi8(
            2, 3, 0, 1, 6, 7, 4, 5, 10, 11, 8, 9, 14, 15, 12, 13,
            2, 3, 0, 1, 6, 7, 4, 5, 10, 11, 8, 9, 14, 15, 12, 13
        );
        for (; s + 8 <= samples; s += 8){
            const __m256i a = _mm256_cvtepu8_epi16(_mm_loadu_si128((const __m128i*)(c3 + 2 * s)));
            const __m256i b = _mm256_cvtepu8_epi16(_mm_loadu_si128((const __m128i*)(c1 + 2 * s)));
            __m256i sum = _mm256_add_epi16(_mm256_add_epi16(a, b), _mm256_slli_epi16(a, 1));
            if (!u_first){
                sum = _mm256_shuffle_epi8(sum, swap);
            }
            _mm256_storeu_si256((__m256i*)(mix + 2 * s), sum);
        }
    }
    for (; s < samples; s++){
        const size_t at = s * step;
        mix[2 * s + 0] = (uint16_t)(3 * u3[at] + u1[at]);
        mix[2 * s + 1] = (uint16_t)(3 * v3[at] + v1[at]);
    }
    mix[-2] = mix[0];
    mix[-1] = mix[1];
    mix[2 * samples + 0] = mix[2 * samples - 2];
    mix[2 * samples + 1] = mix[2 * samples - 1];
}


//  The factors, as pairs of 16 bits for the pairs (Y, 0) and (U, V).
struct Factors{
    __m256i offset;
    __m256i y;
    __m256i r;
    __m256i g;
    __m256i b;

    static __m256i pair(int first, int second){
        return _mm256_set1_epi32((int)(((uint32_t)(uint16_t)second << 16) | (uint32_t)(uint16_t)first));
    }
    explicit Factors(const YuvConversion& m)
        : offset(_mm256_set1_epi16((short)m.y_offset))
        , y(pair(m.y, 0))
        , r(pair(0, m.rv))
        , g(pair(-m.gu, -m.gv))
        , b(pair(m.bu, 0))
    {}
};

//  R, G and B of 8 pixels, from their Y (in the low 16 bits of each 32, less
//  the offset) and their U and V (less 128): (x + 512) >> 10, clamped later by
//  the saturation of the packing.
struct Pixels8{
    __m256i r;
    __m256i g;
    __m256i b;
};
PA_FORCE_INLINE Pixels8 to_rgb(const Factors& k, __m256i y, __m256i uv){
    const __m256i base = _mm256_add_epi32(_mm256_madd_epi16(y, k.y), _mm256_set1_epi32(512));
    Pixels8 ret;
    ret.r = _mm256_srai_epi32(_mm256_add_epi32(base, _mm256_madd_epi16(uv, k.r)), 10);
    ret.g = _mm256_srai_epi32(_mm256_add_epi32(base, _mm256_madd_epi16(uv, k.g)), 10);
    ret.b = _mm256_srai_epi32(_mm256_add_epi32(base, _mm256_madd_epi16(uv, k.b)), 10);
    return ret;
}

//  16 pixels, the first one with an even index. "mix" is at the color sample
//  of the first two.
PA_FORCE_INLINE void convert16(const Factors& k, const uint8_t* y, const uint16_t* mix, uint32_t* out){
    //  The colors of the even pixels lie between their sample and the one
    //  before, those of the odd pixels between their sample and the next.
    const __m256i before = _mm256_loadu_si256((const __m256i*)(mix - 2));
    const __m256i here   = _mm256_loadu_si256((const __m256i*)(mix));
    const __m256i after  = _mm256_loadu_si256((const __m256i*)(mix + 2));
    const __m256i here3  = _mm256_add_epi16(_mm256_add_epi16(here, _mm256_slli_epi16(here, 1)), _mm256_set1_epi16(8));
    const __m256i c128   = _mm256_set1_epi16(128);
    const __m256i uv_even = _mm256_sub_epi16(_mm256_srli_epi16(_mm256_add_epi16(before, here3), 4), c128);
    const __m256i uv_odd  = _mm256_sub_epi16(_mm256_srli_epi16(_mm256_add_epi16(here3, after), 4), c128);

    const __m256i luma = _mm256_sub_epi16(_mm256_cvtepu8_epi16(_mm_loadu_si128((const __m128i*)y)), k.offset);
    //  (The factor of the high 16 bits is 0: the odd pixels there do not count.)
    const Pixels8 even = to_rgb(k, luma, uv_even);
    const Pixels8 odd  = to_rgb(k, _mm256_srli_epi32(luma, 16), uv_odd);

    //  In each half: the even pixels 0, 2, 4, 6 and then the odd 1, 3, 5, 7.
    const __m256i r = _mm256_packs_epi32(even.r, odd.r);
    const __m256i g = _mm256_packs_epi32(even.g, odd.g);
    const __m256i b = _mm256_packs_epi32(even.b, odd.b);
    const __m256i br = _mm256_packus_epi16(b, r);
    const __m256i ga = _mm256_packus_epi16(g, _mm256_set1_epi16(255));
    const __m256i bg = _mm256_unpacklo_epi8(br, ga);
    const __m256i ra = _mm256_unpackhi_epi8(br, ga);
    const __m256i px_even = _mm256_unpacklo_epi16(bg, ra);
    const __m256i px_odd  = _mm256_unpackhi_epi16(bg, ra);
    const __m256i p0 = _mm256_unpacklo_epi32(px_even, px_odd);  //  0 -  3 |  8 - 11
    const __m256i p1 = _mm256_unpackhi_epi32(px_even, px_odd);  //  4 -  7 | 12 - 15
    _mm256_storeu_si256((__m256i*)(out + 0), _mm256_permute2x128_si256(p0, p1, 0x20));
    _mm256_storeu_si256((__m256i*)(out + 8), _mm256_permute2x128_si256(p0, p1, 0x31));
}


//  Y of a row with something between (YUYV, UYVY), closed up.
void gather_luma(const uint8_t* y, size_t step, size_t width, uint8_t* out){
    for (size_t c = 0; c < width; c++){
        out[c] = y[c * step];
    }
}


}



void yuv_to_rgb32_bilinear_x64_AVX2(
    const YuvLayout& layout, const YuvConversion& conversion,
    size_t width, size_t height,
    uint32_t* out, size_t out_bytes_per_row
){
    const Factors factors(conversion);

    //  (The loads of 16 bytes and of 16 color samples stay inside.)
    std::vector<uint16_t> mix_buffer(2 * (size_t)layout.uv_width + 4 + 32);
    uint16_t* mix = mix_buffer.data() + 2;
    std::vector<uint8_t> luma_buffer(layout.y_step == 1 ? 0 : width + 32);

    //  An odd width: its last pixel is converted as the first of a block of
    //  its own (copies of the row's end), as the loop takes even pixels only.
    const size_t even_width = width & ~(size_t)1;

    for (size_t row = 0; row < height; row++){
        //  The two sample rows around this row of pixels (chroma_tap()).
        size_t near_row = row;
        size_t far_row = row;
        if (layout.vertical_subsampled){
            near_row = row / 2;
            far_row = (row & 1) == 0
                ? (near_row == 0 ? 0 : near_row - 1)
                : std::min(near_row + 1, (size_t)layout.uv_height - 1);
        }
        mix_samples(
            layout,
            layout.u + near_row * layout.uv_stride, layout.v + near_row * layout.uv_stride,
            layout.u + far_row * layout.uv_stride, layout.v + far_row * layout.uv_stride,
            mix
        );

        const uint8_t* y = layout.y + row * layout.y_stride;
        if (layout.y_step != 1){
            gather_luma(y, (size_t)layout.y_step, width, luma_buffer.data());
            y = luma_buffer.data();
        }
        uint32_t* line = (uint32_t*)((char*)out + row * out_bytes_per_row);

        size_t c = 0;
        for (; c + 16 <= even_width; c += 16){
            convert16(factors, y + c, mix + c, line + c);
        }
        if (c < even_width){
            //  The rest: the last 16 again.
            c = even_width - 16;
            convert16(factors, y + c, mix + c, line + c);
        }
        if (even_width < width){
            uint8_t last_y[16];
            uint16_t last_mix[2 + 16 + 2];
            uint32_t last_px[16];
            std::fill(last_y, last_y + 16, y[width - 1]);
            const uint16_t* sample = mix + (width - 1);
            for (size_t i = 0; i < 10; i++){
                last_mix[2 * i + 0] = sample[i == 0 ? -2 : 0];
                last_mix[2 * i + 1] = sample[i == 0 ? -1 : 1];
            }
            convert16(factors, last_y, last_mix + 2, last_px);
            line[width - 1] = last_px[0];
        }
    }
}



}
#endif
