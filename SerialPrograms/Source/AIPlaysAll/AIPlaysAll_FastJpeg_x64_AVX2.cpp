/*  AIPlaysAll - Fast JPEG (x64 AVX2)
 */

#include "Common/Cpp/CpuId/CpuId.h"
#ifdef PA_AutoDispatch_x64_13_Haswell

#include <bit>
#include <immintrin.h>
#include "Common/Compiler.h"
#include "AIPlaysAll_FastJpeg_x64_AVX2.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace{


//  ---------------------------------------------------------------------
//  The cosine transform
//  ---------------------------------------------------------------------

//  Eight numbers, one in each row; for eight columns at once. The method of Arai,
//  Agui and Nakajima: what comes out still has to be multiplied by a number for
//  each place, which is in the tables together with the quality.
PA_FORCE_INLINE void transform(__m256 (&r)[8]){
    const __m256 s0 = _mm256_add_ps(r[0], r[7]);
    const __m256 s1 = _mm256_add_ps(r[1], r[6]);
    const __m256 s2 = _mm256_add_ps(r[2], r[5]);
    const __m256 s3 = _mm256_add_ps(r[3], r[4]);
    const __m256 d0 = _mm256_sub_ps(r[0], r[7]);
    const __m256 d1 = _mm256_sub_ps(r[1], r[6]);
    const __m256 d2 = _mm256_sub_ps(r[2], r[5]);
    const __m256 d3 = _mm256_sub_ps(r[3], r[4]);

    //  The even ones.
    const __m256 half = _mm256_set1_ps(0.707106781f);
    {
        const __m256 a = _mm256_add_ps(s0, s3);
        const __m256 b = _mm256_add_ps(s1, s2);
        const __m256 c = _mm256_sub_ps(s1, s2);
        const __m256 d = _mm256_sub_ps(s0, s3);
        const __m256 e = _mm256_mul_ps(_mm256_add_ps(c, d), half);
        r[0] = _mm256_add_ps(a, b);
        r[4] = _mm256_sub_ps(a, b);
        r[2] = _mm256_add_ps(d, e);
        r[6] = _mm256_sub_ps(d, e);
    }

    //  The odd ones.
    {
        const __m256 a = _mm256_add_ps(d3, d2);
        const __m256 b = _mm256_mul_ps(_mm256_add_ps(d2, d1), half);
        const __m256 c = _mm256_add_ps(d1, d0);
        const __m256 e = _mm256_mul_ps(_mm256_sub_ps(a, c), _mm256_set1_ps(0.382683433f));
        const __m256 f = _mm256_add_ps(_mm256_mul_ps(a, _mm256_set1_ps(0.541196100f)), e);
        const __m256 g = _mm256_add_ps(_mm256_mul_ps(c, _mm256_set1_ps(1.306562965f)), e);
        const __m256 h = _mm256_add_ps(d0, b);
        const __m256 i = _mm256_sub_ps(d0, b);
        r[5] = _mm256_add_ps(i, f);
        r[3] = _mm256_sub_ps(i, f);
        r[1] = _mm256_add_ps(h, g);
        r[7] = _mm256_sub_ps(h, g);
    }
}

//  Rows become columns.
PA_FORCE_INLINE void transpose(__m256 (&r)[8]){
    const __m256 a0 = _mm256_unpacklo_ps(r[0], r[1]);
    const __m256 a1 = _mm256_unpackhi_ps(r[0], r[1]);
    const __m256 a2 = _mm256_unpacklo_ps(r[2], r[3]);
    const __m256 a3 = _mm256_unpackhi_ps(r[2], r[3]);
    const __m256 a4 = _mm256_unpacklo_ps(r[4], r[5]);
    const __m256 a5 = _mm256_unpackhi_ps(r[4], r[5]);
    const __m256 a6 = _mm256_unpacklo_ps(r[6], r[7]);
    const __m256 a7 = _mm256_unpackhi_ps(r[6], r[7]);
    const __m256 b0 = _mm256_shuffle_ps(a0, a2, 0x44);
    const __m256 b1 = _mm256_shuffle_ps(a0, a2, 0xEE);
    const __m256 b2 = _mm256_shuffle_ps(a1, a3, 0x44);
    const __m256 b3 = _mm256_shuffle_ps(a1, a3, 0xEE);
    const __m256 b4 = _mm256_shuffle_ps(a4, a6, 0x44);
    const __m256 b5 = _mm256_shuffle_ps(a4, a6, 0xEE);
    const __m256 b6 = _mm256_shuffle_ps(a5, a7, 0x44);
    const __m256 b7 = _mm256_shuffle_ps(a5, a7, 0xEE);
    r[0] = _mm256_permute2f128_ps(b0, b4, 0x20);
    r[1] = _mm256_permute2f128_ps(b1, b5, 0x20);
    r[2] = _mm256_permute2f128_ps(b2, b6, 0x20);
    r[3] = _mm256_permute2f128_ps(b3, b7, 0x20);
    r[4] = _mm256_permute2f128_ps(b0, b4, 0x31);
    r[5] = _mm256_permute2f128_ps(b1, b5, 0x31);
    r[6] = _mm256_permute2f128_ps(b2, b6, 0x31);
    r[7] = _mm256_permute2f128_ps(b3, b7, 0x31);
}


//  ---------------------------------------------------------------------
//  The bits
//  ---------------------------------------------------------------------

struct Writer{
    uint64_t bits;
    int count;
    uint8_t* out;

    //  At most 32 bits.
    PA_FORCE_INLINE void put(uint32_t value, int length){
        bits = bits << length | value;
        count += length;
        if (count < 32){
            return;
        }
        count -= 32;
        const uint32_t word = (uint32_t)(bits >> count);
        const uint32_t inverse = ~word;
        if (((inverse - 0x01010101u) & word & 0x80808080u) == 0){
            out[0] = (uint8_t)(word >> 24);
            out[1] = (uint8_t)(word >> 16);
            out[2] = (uint8_t)(word >> 8);
            out[3] = (uint8_t)word;
            out += 4;
            return;
        }
        //  A byte of 255 is followed by a 0, or it would be a mark in the file.
        for (int shift = 24; shift >= 0; shift -= 8){
            const uint8_t byte = (uint8_t)(word >> shift);
            *out++ = byte;
            if (byte == 0xFF){
                *out++ = 0;
            }
        }
    }

    //  A code, and the number that it is the size of.
    PA_FORCE_INLINE void put(const uint32_t* codes, int index, int value, int size){
        const uint32_t code = codes[index];
        const uint32_t low = (uint32_t)(value + (value >> 31)) & (((uint32_t)1 << size) - 1);
        put(code >> 8 << size | low, (int)(code & 255) + size);
    }
};

PA_FORCE_INLINE int size_of(int value){
    return (int)std::bit_width((uint32_t)(value < 0 ? -value : value));
}


//  A block of 8 x 8 numbers, a row in each: from there to the bits.
PA_FORCE_INLINE void write_block(
    __m256 (&r)[8], const FastJpegTables& tables, int kind, int& last_dc, Writer& writer
){
    transform(r);
    transpose(r);
    transform(r);

    alignas(32) int16_t numbers[64];
    __m256i v[4];
    for (int c = 0; c < 4; c++){
        const float* scale = tables.scale[kind] + 16 * c;
        const __m256i a = _mm256_cvtps_epi32(_mm256_mul_ps(r[2 * c + 0], _mm256_load_ps(scale + 0)));
        const __m256i b = _mm256_cvtps_epi32(_mm256_mul_ps(r[2 * c + 1], _mm256_load_ps(scale + 8)));
        v[c] = _mm256_permute4x64_epi64(_mm256_packs_epi32(a, b), 0xD8);
        _mm256_store_si256((__m256i*)(numbers + 16 * c), v[c]);
    }

    //  A bit for each number that is not 0. Most are.
    const __m256i zero = _mm256_setzero_si256();
    const __m256i low = _mm256_permute4x64_epi64(_mm256_packs_epi16(v[0], v[1]), 0xD8);
    const __m256i high = _mm256_permute4x64_epi64(_mm256_packs_epi16(v[2], v[3]), 0xD8);
    const uint64_t zeros_low = (uint32_t)_mm256_movemask_epi8(_mm256_cmpeq_epi8(low, zero));
    const uint64_t zeros_high = (uint32_t)_mm256_movemask_epi8(_mm256_cmpeq_epi8(high, zero));
    uint64_t set = ~(zeros_low | zeros_high << 32);

    //  The first one: how much it differs from the block before.
    const int change = numbers[0] - last_dc;
    last_dc = numbers[0];
    {
        const int size = size_of(change);
        writer.put(tables.dc[kind], size, change, size);
    }

    //  The others, in the order of the file.
    uint64_t ordered = 0;
    for (set &= ~(uint64_t)1; set != 0; set &= set - 1){
        ordered |= (uint64_t)1 << tables.order[std::countr_zero(set)];
    }
    int before = 0;
    for (; ordered != 0; ordered &= ordered - 1){
        const int k = std::countr_zero(ordered);
        int skipped = k - before - 1;
        before = k;
        for (; skipped >= 16; skipped -= 16){
            writer.put(tables.ac[kind], 0xF0, 0, 0);
        }
        const int value = numbers[tables.place[k]];
        const int size = size_of(value);
        writer.put(tables.ac[kind], skipped << 4 | size, value, size);
    }
    if (before != 63){
        writer.put(tables.ac[kind], 0x00, 0, 0);
    }
}


//  ---------------------------------------------------------------------
//  The pixels
//  ---------------------------------------------------------------------

//  Two factors for a pair of numbers of 16 bits.
PA_FORCE_INLINE __m256i pair(int first, int second){
    return _mm256_set1_epi32((int)((uint32_t)(uint16_t)second << 16 | (uint32_t)(uint16_t)first));
}

//  Eight pixels: blue and red, and green (with the byte that does not count).
struct Pixels{
    __m256i br;
    __m256i g;

    PA_FORCE_INLINE explicit Pixels(const uint8_t* ptr){
        const __m256i x = _mm256_loadu_si256((const __m256i*)ptr);
        br = _mm256_and_si256(x, _mm256_set1_epi16(0x00FF));
        g = _mm256_srli_epi16(x, 8);
    }
    PA_FORCE_INLINE Pixels(const Pixels& a, const Pixels& b)
        : br(_mm256_add_epi16(a.br, b.br))
        , g(_mm256_add_epi16(a.g, b.g))
    {}
    //  Each pixel times the factors for blue, green and red (32768 is 1).
    PA_FORCE_INLINE __m256i times(int blue, int green, int red) const{
        return _mm256_add_epi32(
            _mm256_madd_epi16(br, pair(blue, red)),
            _mm256_madd_epi16(g, pair(green, 0))
        );
    }
    //  The brightness, with 0 in the middle.
    PA_FORCE_INLINE __m256 brightness() const{
        return _mm256_cvtepi32_ps(_mm256_sub_epi32(times(3735, 19235, 9798), _mm256_set1_epi32(128 << 15)));
    }
};

//  Neighbors added up: the eight of "a", then the eight of "b".
PA_FORCE_INLINE __m256 neighbors(__m256i a, __m256i b){
    return _mm256_cvtepi32_ps(_mm256_permute4x64_epi64(_mm256_hadd_epi32(a, b), 0xD8));
}

//  16 x 16 pixels: four blocks of brightness, and one of each color for all four.
PA_FORCE_INLINE void write_pixels(
    const uint8_t* pixels, size_t bytes_per_row,
    const FastJpegTables& tables, FastJpegState& state, Writer& writer
){
    __m256 light[4][8];
    __m256 blue[8];
    __m256 red[8];
    for (int row = 0; row < 16; row += 2){
        const uint8_t* first = pixels + (size_t)row * bytes_per_row;
        const uint8_t* second = first + bytes_per_row;
        const Pixels a0(first);
        const Pixels b0(first + 32);
        const Pixels a1(second);
        const Pixels b1(second + 32);
        const int block = row < 8 ? 0 : 2;
        const int line = row & 7;
        light[block + 0][line + 0] = a0.brightness();
        light[block + 1][line + 0] = b0.brightness();
        light[block + 0][line + 1] = a1.brightness();
        light[block + 1][line + 1] = b1.brightness();
        const Pixels a(a0, a1);
        const Pixels b(b0, b1);
        blue[row / 2] = neighbors(a.times(16384, -10855, -5529), b.times(16384, -10855, -5529));
        red[row / 2] = neighbors(a.times(-2664, -13720, 16384), b.times(-2664, -13720, 16384));
    }
    for (__m256 (&block)[8] : light){
        write_block(block, tables, 0, state.last_dc[0], writer);
    }
    write_block(blue, tables, 1, state.last_dc[1], writer);
    write_block(red, tables, 1, state.last_dc[2], writer);
}


}


uint8_t* fast_jpeg_rows_x64_AVX2(
    const uint8_t* pixels, size_t bytes_per_row, int width, int rows,
    const FastJpegTables& tables, FastJpegState& state, uint8_t* out
){
    Writer writer{state.bits, state.count, out};
    int x = 0;
    if (rows >= 16){
        for (; x + 16 <= width; x += 16){
            write_pixels(pixels + (size_t)x * 4, bytes_per_row, tables, state, writer);
        }
    }
    //  What sticks out at the right or below: the last pixel or row goes on.
    for (; x < width; x += 16){
        alignas(32) uint32_t edge[16 * 16];
        for (int row = 0; row < 16; row++){
            const uint32_t* from = (const uint32_t*)(pixels + (size_t)(row < rows ? row : rows - 1) * bytes_per_row);
            for (int c = 0; c < 16; c++){
                edge[16 * row + c] = from[x + c < width ? x + c : width - 1];
            }
        }
        write_pixels((const uint8_t*)edge, 16 * 4, tables, state, writer);
    }
    state.bits = writer.bits;
    state.count = writer.count;
    return writer.out;
}


}
}
#endif
