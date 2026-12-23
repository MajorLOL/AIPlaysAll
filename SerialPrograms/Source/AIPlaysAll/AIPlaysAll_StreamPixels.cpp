/*  AIPlaysAll - The pixels of the stream
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cmath>
#include <utility>
#include "Common/Cpp/CpuId/CpuId.h"
#include "AIPlaysAll_StreamPixels.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace DirectStream{

namespace{

#ifdef PA_AutoDispatch_x64_13_Haswell
//  Which four of "from" pixels in a row make pixel "index" of "to" pixels, and how
//  much each counts: the first of the four (-1 and less: before the row), and four
//  numbers that are 64 together.
struct Four{
    int first;
    int counts[4];
};
Four four_of(int index, int from, int to){
    //  A pixel counts for less, the further it is from the middle: nothing when
    //  it is as far as the new pixels are apart.
    const double apart = (double)from / to;
    const double middle = (index + 0.5) * apart - 0.5;
    const int first = (int)std::floor(middle) - 1;
    double counts[4];
    double sum = 0;
    for (int c = 0; c < 4; c++){
        counts[c] = std::max(0.0, 1 - std::abs(first + c - middle) / apart);
        sum += counts[c];
    }
    Four out{first, {}};
    int left = 64;
    int most = 0;
    for (int c = 0; c < 4; c++){
        out.counts[c] = (int)std::lround(counts[c] / sum * 64);
        left -= out.counts[c];
        most = counts[c] > counts[most] ? c : most;
    }
    out.counts[most] += left;
    return out;
}

//  Pixels at both ends of a row that are the first and the last again: at most
//  two are asked for at each end.
constexpr int BESIDE = 2;

std::vector<ShrinkRow> rows_of(int from, int to){
    std::vector<ShrinkRow> rows;
    for (int y = 0; y < to; y++){
        const Four four = four_of(y, from, to);
        ShrinkRow row{};
        for (int c = 0; c < 4; c++){
            row.rows[c] = std::clamp(four.first + c, 0, from - 1);
            row.counts[c] = (int8_t)four.counts[c];
        }
        rows.push_back(row);
    }
    return rows;
}
//  "each": the bytes of a pixel (1: the brightness, 2: the colors, U and V).
std::vector<ShrinkStep> steps_of(int from, int to, int each){
    std::vector<ShrinkStep> steps;
    const int pixels = 8 / each;                    //  in a step
    for (int done = 0; done < to; done += pixels){
        //  (The last step takes some pixels again when they are left over.)
        const int start = std::min(done, to - pixels);
        ShrinkStep step{};
        step.to = start * each;
        for (int which = 0; which < 2; which++){
            step.from[which] = (four_of(start, from, to).first + BESIDE + 2 * which) * each;
            for (int c = 0; c < 8; c++){
                const Four four = four_of(start + c / each, from, to);
                const int byte = (four.first + BESIDE + 2 * which) * each + c % each - step.from[which];
                step.bytes[which][2 * c + 0] = (uint8_t)byte;
                step.bytes[which][2 * c + 1] = (uint8_t)(byte + each);
                step.counts[which][2 * c + 0] = (int8_t)four.counts[2 * which + 0];
                step.counts[which][2 * c + 1] = (int8_t)four.counts[2 * which + 1];
            }
        }
        steps.push_back(step);
    }
    if (steps.size() % 2 != 0){
        steps.push_back(steps.back());
    }
    return steps;
}
#endif

}


#ifdef PA_AutoDispatch_x64_13_Haswell
bool Nv12Shrinker::shrink(
    const uint8_t* const planes[2], const int strides[2], int width, int height,
    uint8_t* const out[2], const int out_strides[2], int out_width, int out_height
){
    if (!CPU_CAPABILITY_CURRENT.OK_13_Haswell || (width | height | out_width | out_height) % 2 != 0 ||
        width < 32 || out_width < 8 || out_height < 2 ||
        out_width > width || width > 2 * out_width || out_height > height || height > 2 * out_height
    ){
        return false;
    }
    if (width != m_width || height != m_height || out_width != m_out_width || out_height != m_out_height){
        m_width = width;
        m_height = height;
        m_out_width = out_width;
        m_out_height = out_height;
        for (int plane = 0; plane < 2; plane++){
            const int each = plane + 1;
            m_rows[plane] = rows_of(height / each, out_height / each);
            m_steps[plane] = steps_of(width / each, out_width / each, each);
        }
        m_row.assign((size_t)width + 64, 0);
    }
    for (int plane = 0; plane < 2; plane++){
        const int each = plane + 1;
        uint8_t* row = m_row.data() + BESIDE * each;
        uint8_t* target = out[plane];
        for (const ShrinkRow& mix : m_rows[plane]){
            const uint8_t* rows[4];
            for (int c = 0; c < 4; c++){
                rows[c] = planes[plane] + (ptrdiff_t)mix.rows[c] * strides[plane];
            }
            mix_rows_x64_AVX2(rows, mix.counts, width, row);
            for (int c = 0; c < BESIDE * each; c++){
                row[-1 - c] = row[each - 1 - c % each];
                row[width + c] = row[width - each + c % each];
            }
            shrink_row_x64_AVX2(m_row.data(), m_steps[plane].data(), (int)m_steps[plane].size(), target);
            target += out_strides[plane];
        }
    }
    return true;
}
#else
bool Nv12Shrinker::shrink(
    const uint8_t* const[2], const int[2], int, int,
    uint8_t* const[2], const int[2], int, int
){
    return false;
}
#endif


int run_stream_pixels_self_check(QString& log){
    int failed = 0;
    const auto check = [&](bool ok, const QString& what){
        log += QString(ok ? "    OK      " : "    FAILED  ") + "pixels: " + what + "\n";
        failed += ok ? 0 : 1;
    };
    uint32_t seed = 1;
    const auto next = [&seed]{
        seed = seed * 1664525 + 1013904223;
        return seed >> 24;
    };

    struct Size{ int w, h, out_w, out_h; };
    const Size sizes[] = {
        {1920, 1080, 1280, 720}, {1620, 1080, 972, 648}, {1616, 1078, 1080, 720}, {1920, 1080, 960, 540},
        {1280, 720, 1280, 720}, {1280, 720, 1278, 718}, {642, 362, 326, 186}, {32, 4, 16, 2}, {34, 6, 18, 4},
    };
    Nv12Shrinker shrinker;
    bool here = false;
    int most = 0;
    bool outside = false;
    for (const Size& size : sizes){
        const int stride = size.w + 16;
        const int out_stride = size.out_w + 24;
        std::vector<uint8_t> planes[2];
        std::vector<uint8_t> outs[2];
        for (int plane = 0; plane < 2; plane++){
            //  (To the last byte: what reads or writes past it is found by the checkers of memory.)
            planes[plane].resize((size_t)stride * (size_t)(size.h >> plane) - 16);
            outs[plane].assign((size_t)out_stride * (size_t)(size.out_h >> plane), 77);
            //  Soft shapes with some noise.
            for (size_t c = 0; c < planes[plane].size(); c++){
                const int x = (int)(c % (size_t)stride);
                const int y = (int)(c / (size_t)stride);
                planes[plane][c] = (uint8_t)std::clamp((x * 3 / 4 + y * 2) % 200 + (int)(next() % 40), 0, 255);
            }
        }
        const uint8_t* in[2] = {planes[0].data(), planes[1].data()};
        uint8_t* out[2] = {outs[0].data(), outs[1].data()};
        const int strides[2] = {stride, stride};
        const int out_strides[2] = {out_stride, out_stride};
        if (!shrinker.shrink(in, strides, size.w, size.h, out, out_strides, size.out_w, size.out_h)){
            continue;
        }
        here = true;
        for (int plane = 0; plane < 2; plane++){
            const int each = plane + 1;
            const int w = size.w / each;
            const int out_w = size.out_w / each;
            const int h = size.h / each;
            const int out_h = size.out_h / each;
            for (int y = 0; y < out_h; y++){
                for (int x = 0; x < out_w * each; x++){
                    const auto near_to = [](int index, int from, int to, int c){
                        const double apart = (double)from / to;
                        const double middle = (index + 0.5) * apart - 0.5;
                        const int pixel = (int)std::floor(middle) - 1 + c;
                        return std::pair<int, double>(std::clamp(pixel, 0, from - 1), std::max(0.0, 1 - std::abs(pixel - middle) / apart));
                    };
                    double sum = 0;
                    double counts = 0;
                    for (int r = 0; r < 4; r++){
                        for (int c = 0; c < 4; c++){
                            const auto [py, count_y] = near_to(y, h, out_h, r);
                            const auto [px, count_x] = near_to(x / each, w, out_w, c);
                            sum += count_x * count_y * planes[plane][(size_t)py * (size_t)stride + (size_t)(px * each + x % each)];
                            counts += count_x * count_y;
                        }
                    }
                    const int right = (int)std::lround(sum / counts);
                    const int made = outs[plane][(size_t)y * (size_t)out_stride + (size_t)x];
                    most = std::max(most, std::abs(made - right));
                }
                for (int x = size.out_w; x < out_stride; x++){
                    outside = outside || outs[plane][(size_t)y * (size_t)out_stride + (size_t)x] != 77;
                }
            }
        }
    }
    if (!here){
        log += "    SKIPPED pixels: no AVX2 here, FFmpeg's scaler does it\n";
        return failed;
    }
    check(most <= 6, "a picture is made smaller as the numbers say (at most " + QString::number(most) + " of 255 beside it)");
    check(!outside, "and nothing is written next to it");
    {
        uint8_t* out[2] = {nullptr, nullptr};
        const uint8_t* in[2] = {nullptr, nullptr};
        const int strides[2] = {0, 0};
        check(!shrinker.shrink(in, strides, 1280, 720, out, strides, 1920, 1080) &&
            !shrinker.shrink(in, strides, 1920, 1080, out, strides, 640, 360) &&
            !shrinker.shrink(in, strides, 1921, 1080, out, strides, 1280, 720),
            "what gets larger, much smaller or has odd sizes is left to FFmpeg");
    }
    return failed;
}


}
}
}
