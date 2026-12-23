/*  AIPlaysAll - The pixels of the stream (x64 AVX2)
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include "Common/Cpp/CpuId/CpuId.h"
#ifdef PA_AutoDispatch_x64_13_Haswell

#include <immintrin.h>
#include "Common/Compiler.h"
#include "AIPlaysAll_StreamPixels_x64_AVX2.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace DirectStream{
namespace{


//  Numbers of 16 bits (0 to 65535) divided by 255, rounded down: times 0x8081, divided by
//  2 to the power 23. (The number is written the way it fits in a signed one, or Visual C++
//  says that the cast truncates it.)
PA_FORCE_INLINE __m256i divide_255(__m256i x){
    return _mm256_srli_epi16(_mm256_mulhi_epu16(x, _mm256_set1_epi16(0x8081 - 0x10000)), 7);
}

//  Two factors for a pair of numbers of 16 bits.
PA_FORCE_INLINE __m256i pair(int first, int second){
    return _mm256_set1_epi32((int)((uint32_t)(uint16_t)second << 16 | (uint32_t)(uint16_t)first));
}

//  Eight pixels of the layer.
struct Pixels{
    __m256i br;             //  blue and red, 16 bits each
    __m256i ga;             //  green and alpha

    PA_FORCE_INLINE explicit Pixels(__m256i x)
        : br(_mm256_and_si256(x, _mm256_set1_epi16(0x00FF)))
        , ga(_mm256_srli_epi16(x, 8))
    {}
    //  Each pixel times the factors for blue, green and red (1024 is 1).
    PA_FORCE_INLINE __m256i times(int blue, int green, int red) const{
        return _mm256_add_epi32(
            _mm256_madd_epi16(br, pair(blue, red)),
            _mm256_madd_epi16(ga, pair(green, 0))
        );
    }
    PA_FORCE_INLINE __m256i alpha() const{
        return _mm256_srli_epi32(ga, 16);
    }
};

//  16 numbers of 32 bits as 16 bits, in their order.
PA_FORCE_INLINE __m256i pack(__m256i a, __m256i b){
    return _mm256_permute4x64_epi64(_mm256_packs_epi32(a, b), 0xD8);
}

//  16 bytes of the picture under what the layer has for them: "own", and
//  (255 - alpha) of 255 of the byte.
PA_FORCE_INLINE void lay(uint8_t* out, __m256i alpha, __m256i own){
    const __m256i under = _mm256_cvtepu8_epi16(_mm_loadu_si128((const __m128i*)out));
    const __m256i left = _mm256_mullo_epi16(under, _mm256_sub_epi16(_mm256_set1_epi16(255), alpha));
    const __m256i sum = _mm256_add_epi16(divide_255(_mm256_add_epi16(left, _mm256_set1_epi16(127))), own);
    _mm_storeu_si128(
        (__m128i*)out,
        _mm_packus_epi16(_mm256_castsi256_si128(sum), _mm256_extracti128_si256(sum, 1))
    );
}

//  A color's zero (16 of the brightness, 128 of the colors) as far as the layer
//  covers it.
PA_FORCE_INLINE __m256i zero_of(__m256i alpha, int zero){
    return divide_255(_mm256_add_epi16(
        _mm256_mullo_epi16(alpha, _mm256_set1_epi16((short)zero)), _mm256_set1_epi16(127)
    ));
}

PA_FORCE_INLINE void lay_brightness(uint8_t* out, const Pixels& a, const Pixels& b){
    const __m256i half = _mm256_set1_epi32(512);
    const __m256i alpha = pack(a.alpha(), b.alpha());
    const __m256i light = pack(
        _mm256_srai_epi32(_mm256_add_epi32(a.times(63, 629, 187), half), 10),
        _mm256_srai_epi32(_mm256_add_epi32(b.times(63, 629, 187), half), 10)
    );
    lay(out, alpha, _mm256_add_epi16(light, zero_of(alpha, 16)));
}

//  A number of 32 bits divided by 1024, rounded to 0.
PA_FORCE_INLINE __m256i divide_1024(__m256i x){
    return _mm256_srai_epi32(_mm256_add_epi32(x, _mm256_srli_epi32(_mm256_srai_epi32(x, 31), 22)), 10);
}

//  The average of each four pixels (two next to each other, in two rows): 16 bits
//  for each of blue and red, or of green and alpha.
PA_FORCE_INLINE __m256i four(__m256i row0, __m256i row1){
    const __m256i sum = _mm256_add_epi16(row0, row1);
    //  (Each second pixel to the place of the one before.)
    const __m256i both = _mm256_add_epi16(sum, _mm256_srli_epi64(sum, 32));
    return _mm256_srli_epi16(_mm256_add_epi16(both, _mm256_set1_epi16(2)), 2);
}

}


int blend_rows_x64_AVX2(
    const uint32_t* layer0, const uint32_t* layer1, int width,
    uint8_t* luma0, uint8_t* luma1, uint8_t* chroma
){
    const __m256i alphas = _mm256_set1_epi32((int)0xFF000000);
    int x = 0;
    for (; x + 16 <= width; x += 16){
        const __m256i p0 = _mm256_loadu_si256((const __m256i*)(layer0 + x));
        const __m256i p1 = _mm256_loadu_si256((const __m256i*)(layer0 + x + 8));
        const __m256i p2 = _mm256_loadu_si256((const __m256i*)(layer1 + x));
        const __m256i p3 = _mm256_loadu_si256((const __m256i*)(layer1 + x + 8));
        //  Most of a layer is empty.
        if (_mm256_testz_si256(_mm256_or_si256(_mm256_or_si256(p0, p1), _mm256_or_si256(p2, p3)), alphas)){
            continue;
        }
        const Pixels a0(p0);
        const Pixels b0(p1);
        const Pixels a1(p2);
        const Pixels b1(p3);
        lay_brightness(luma0 + x, a0, b0);
        lay_brightness(luma1 + x, a1, b1);

        //  The colors: four of the 8 places of 32 bits have an average.
        const __m256i br_a = four(a0.br, a1.br);
        const __m256i br_b = four(b0.br, b1.br);
        const __m256i ga_a = four(a0.ga, a1.ga);
        const __m256i ga_b = four(b0.ga, b1.ga);
        //  All 8 of them, in their order: 0 1 2 3 of "a", 0 1 2 3 of "b".
        const __m256i order = _mm256_setr_epi32(0, 2, 4, 6, 1, 3, 5, 7);
        const __m256i br = _mm256_permute2x128_si256(
            _mm256_permutevar8x32_epi32(br_a, order), _mm256_permutevar8x32_epi32(br_b, order), 0x20
        );
        const __m256i ga = _mm256_permute2x128_si256(
            _mm256_permutevar8x32_epi32(ga_a, order), _mm256_permutevar8x32_epi32(ga_b, order), 0x20
        );
        const __m256i u = divide_1024(_mm256_add_epi32(
            _mm256_madd_epi16(br, pair(450, -103)), _mm256_madd_epi16(ga, pair(-347, 0))
        ));
        const __m256i v = divide_1024(_mm256_add_epi32(
            _mm256_madd_epi16(br, pair(-41, 450)), _mm256_madd_epi16(ga, pair(-409, 0))
        ));
        //  U and V in turn, each with the alpha.
        const __m256i uv = _mm256_blend_epi16(u, _mm256_slli_epi32(v, 16), 0xAA);
        const __m256i alpha = _mm256_srli_epi32(ga, 16);
        const __m256i alpha_twice = _mm256_or_si256(alpha, _mm256_slli_epi32(alpha, 16));
        lay(chroma + x, alpha_twice, _mm256_add_epi16(uv, zero_of(alpha_twice, 128)));
    }
    return x;
}


void mix_rows_x64_AVX2(const uint8_t* const rows[4], const int8_t counts[4], int bytes, uint8_t* out){
    const __m256i counts01 = _mm256_set1_epi16((short)((uint8_t)counts[1] << 8 | (uint8_t)counts[0]));
    const __m256i counts23 = _mm256_set1_epi16((short)((uint8_t)counts[3] << 8 | (uint8_t)counts[2]));
    const __m256i half = _mm256_set1_epi16(32);
    int x = 0;
    for (;;){
        const __m256i a = _mm256_loadu_si256((const __m256i*)(rows[0] + x));
        const __m256i b = _mm256_loadu_si256((const __m256i*)(rows[1] + x));
        const __m256i c = _mm256_loadu_si256((const __m256i*)(rows[2] + x));
        const __m256i d = _mm256_loadu_si256((const __m256i*)(rows[3] + x));
        const __m256i low = _mm256_add_epi16(
            _mm256_maddubs_epi16(_mm256_unpacklo_epi8(a, b), counts01),
            _mm256_maddubs_epi16(_mm256_unpacklo_epi8(c, d), counts23)
        );
        const __m256i high = _mm256_add_epi16(
            _mm256_maddubs_epi16(_mm256_unpackhi_epi8(a, b), counts01),
            _mm256_maddubs_epi16(_mm256_unpackhi_epi8(c, d), counts23)
        );
        _mm256_storeu_si256((__m256i*)(out + x), _mm256_packus_epi16(
            _mm256_srli_epi16(_mm256_add_epi16(low, half), 6),
            _mm256_srli_epi16(_mm256_add_epi16(high, half), 6)
        ));
        if (x + 32 >= bytes){
            return;
        }
        //  (The last 32 again when the row ends in between: never past its end.)
        x = x + 64 <= bytes ? x + 32 : bytes - 32;
    }
}

namespace{

PA_FORCE_INLINE __m256i load(const void* first, const void* second){
    return _mm256_inserti128_si256(
        _mm256_castsi128_si256(_mm_loadu_si128((const __m128i*)first)),
        _mm_loadu_si128((const __m128i*)second), 1
    );
}
//  Two of the four bytes of 16 numbers: eight of "a", eight of "b".
PA_FORCE_INLINE __m256i two_of_four(const uint8_t* row, const ShrinkStep& a, const ShrinkStep& b, int which){
    const __m256i pairs = _mm256_shuffle_epi8(
        load(row + a.from[which], row + b.from[which]), load(a.bytes[which], b.bytes[which])
    );
    return _mm256_maddubs_epi16(pairs, load(a.counts[which], b.counts[which]));
}

}

void shrink_row_x64_AVX2(const uint8_t* row, const ShrinkStep* steps, int count, uint8_t* out){
    const __m256i half = _mm256_set1_epi16(32);
    for (int c = 0; c + 2 <= count; c += 2){
        const ShrinkStep& a = steps[c];
        const ShrinkStep& b = steps[c + 1];
        const __m256i sum = _mm256_add_epi16(two_of_four(row, a, b, 0), two_of_four(row, a, b, 1));
        const __m256i mixed = _mm256_srli_epi16(_mm256_add_epi16(sum, half), 6);
        const __m128i made = _mm_packus_epi16(_mm256_castsi256_si128(mixed), _mm256_extracti128_si256(mixed, 1));
        _mm_storel_epi64((__m128i*)(out + a.to), made);
        _mm_storeh_pd((double*)(void*)(out + b.to), _mm_castsi128_pd(made));
    }
}

}
}
}
#endif
