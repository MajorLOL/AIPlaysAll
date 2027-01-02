/*  Pokemon LGPE AutoStory: the ground around the player
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The camera of Let's Go looks down at a fixed angle and goes along with the
 *  player. So the same place always gives the same picture, and a step aside
 *  moves the ground in it by one step. A GroundView is that ground as seen
 *  straight from above: how bright each quarter tile around the player is, next
 *  to what lies around it (so the time of the day in the game does not matter).
 *
 *  Two of them of places near each other tell how far apart the places are.
 *  The program has the views along the ways of the story
 *  (PokemonLGPE_AutoStoryData.h), as the FireRed AutoStory has the brightness
 *  of its maps. There is no picture of the game in them.
 *
 *  Plain C++ without Qt: the generator (SerialPrograms/Tools/LGPEStoryGen)
 *  makes the views of the data with the same code.
 *
 */

#ifndef PokemonAutomation_PokemonLGPE_AutoStoryGround_H
#define PokemonAutomation_PokemonLGPE_AutoStoryGround_H

#include <stddef.h>
#include <stdint.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

//  Every x64 processor has these instructions.
#if defined(__SSE2__) || defined(_M_X64)
#define PA_LGPE_GROUND_SSE2
#include <emmintrin.h>
#endif

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLGPE{


//  A place, or how far one is from another, in tiles: to the right and up.
struct GroundPoint{
    double x = 0;
    double y = 0;

    GroundPoint operator+(const GroundPoint& p) const{ return {x + p.x, y + p.y}; }
    GroundPoint operator-(const GroundPoint& p) const{ return {x - p.x, y - p.y}; }
    GroundPoint operator*(double k) const{ return {x * k, y * k}; }
    double length() const{ return std::hypot(x, y); }
};


namespace GroundCamera{
    //  How the camera stands, measured on pictures of Route 1 (December 2026).
    //  The picture is 1 high here, with (0, 0) in its middle.
    constexpr double SIN_PITCH = 0.642788;      //  40 degrees down.
    constexpr double COS_PITCH = 0.766044;
    constexpr double DISTANCE = 7.6;            //  Tiles to where it looks.
    constexpr double FOCAL = 1.163;
    //  The feet of the player, up from where the camera looks.
    constexpr double FEET_Y = -1.17;

    //  From the ground, seen from the feet of the player, to the picture: parts
    //  of its height, to the right and down from its middle.
    inline GroundPoint to_screen(const GroundPoint& ground){
        const double y = ground.y + FEET_Y;
        const double depth = DISTANCE + y * COS_PITCH;
        return {FOCAL * ground.x / depth, -FOCAL * y * SIN_PITCH / depth};
    }
}


//  The picture made small: 96 x 54, how bright each part is. Every reader of
//  the ground starts from it.
struct GroundPicture{
    static constexpr size_t WIDTH = 96;
    static constexpr size_t HEIGHT = 54;
    std::array<float, WIDTH * HEIGHT> brightness{};

    //  Between the middles of the parts.
    float at(double x, double y) const{
        x = std::clamp<double>(x, 0, WIDTH - 1.001);
        y = std::clamp<double>(y, 0, HEIGHT - 1.001);
        const size_t x0 = (size_t)x;
        const size_t y0 = (size_t)y;
        const float fx = (float)(x - (double)x0);
        const float fy = (float)(y - (double)y0);
        const float* row = &brightness[y0 * WIDTH + x0];
        return (row[0] * (1 - fx) + row[1] * fx) * (1 - fy)
            + (row[WIDTH] * (1 - fx) + row[WIDTH + 1] * fx) * fy;
    }
};


class GroundView{
public:
    //  Quarter tiles: 4.5 tiles to each side of the player, 5 up and 2.5 down.
    static constexpr size_t WIDTH = 36;
    static constexpr size_t HEIGHT = 30;
    static constexpr size_t CELLS = WIDTH * HEIGHT;
    static constexpr double CELL = 0.25;
    static constexpr double LEFT = -4.5;
    static constexpr double TOP = 5.0;

    GroundView() = default;

    explicit GroundView(const GroundPicture& picture){
        const std::array<bool, CELLS>& seen = cells_seen();
        std::array<float, CELLS> shade{};
        for (size_t r = 0; r < HEIGHT; r++){
            for (size_t c = 0; c < WIDTH; c++){
                const size_t i = r * WIDTH + c;
                if (!seen[i]){
                    continue;
                }
                const GroundPoint p = GroundCamera::to_screen(middle_of(c, r));
                shade[i] = picture.at(
                    GroundPicture::WIDTH / 2. + p.x * GroundPicture::HEIGHT - 0.5,
                    GroundPicture::HEIGHT / 2. + p.y * GroundPicture::HEIGHT - 0.5
                );
            }
        }
        flatten(shade);
    }

    //  The middle of a cell, seen from the feet of the player.
    static GroundPoint middle_of(size_t column, size_t row){
        return {LEFT + CELL * ((double)column + 0.5), TOP - CELL * ((double)row + 0.5)};
    }

    //  The cells that are in the picture, without the player and the bar with
    //  the name of the place at the bottom.
    static const std::array<bool, CELLS>& cells_seen(){
        static const std::array<bool, CELLS> SEEN = []{
            std::array<bool, CELLS> ret{};
            for (size_t r = 0; r < HEIGHT; r++){
                for (size_t c = 0; c < WIDTH; c++){
                    const GroundPoint ground = middle_of(c, r);
                    const GroundPoint p = GroundCamera::to_screen(ground);
                    const bool player = std::abs(ground.x) < 0.8 && ground.y > -0.6 && ground.y < 2.2;
                    ret[r * WIDTH + c] = !player
                        && std::abs(p.x) < 8. / 9 - 0.005
                        && p.y > -0.47 && p.y < 0.36;
                }
            }
            return ret;
        }();
        return SEEN;
    }

    //  Whether there is anything to go by: not a black, white or empty screen.
    bool has_ground() const{ return m_contrast >= 3; }
    //  How much the brightness goes up and down, 0 to 255.
    double contrast() const{ return m_contrast; }

    //  Written as text: two cells a letter, nine shades. For the data.
    static constexpr size_t TEXT_LENGTH = CELLS / 2;
    static constexpr int SHADES = 9;
    std::string to_text() const{
        std::string ret(TEXT_LENGTH, 0);
        for (size_t i = 0; i < TEXT_LENGTH; i++){
            ret[i] = letter(shade_of(m_cells[2 * i]) * SHADES + shade_of(m_cells[2 * i + 1]));
        }
        return ret;
    }
    //  "text" must be TEXT_LENGTH letters of to_text().
    static GroundView from_text(std::string_view text){
        GroundView ret;
        if (text.size() != TEXT_LENGTH){
            return ret;
        }
        for (size_t i = 0; i < TEXT_LENGTH; i++){
            const int code = code_of(text[i]);
            ret.m_cells[2 * i] = (float)(code / SHADES - SHADES / 2) * SHADE_STEP;
            ret.m_cells[2 * i + 1] = (float)(code % SHADES - SHADES / 2) * SHADE_STEP;
        }
        ret.m_contrast = 255;
        return ret;
    }

    float cell(size_t i) const{ return m_cells[i]; }

    //  For the sea. Its waves and sparks are one or two cells wide and move, and
    //  what is wider stays where it is: each cell with the 24 around it.
    GroundView without_waves() const{
        constexpr size_t AROUND = 2;
        const std::array<bool, CELLS>& seen = cells_seen();
        GroundView ret;
        ret.m_contrast = m_contrast;
        for (size_t r = 0; r < HEIGHT; r++){
            for (size_t c = 0; c < WIDTH; c++){
                if (!seen[r * WIDTH + c]){
                    continue;
                }
                float sum = 0;
                float count = 0;
                for (size_t y = r - std::min(r, AROUND); y <= std::min(r + AROUND, HEIGHT - 1); y++){
                    for (size_t x = c - std::min(c, AROUND); x <= std::min(c + AROUND, WIDTH - 1); x++){
                        if (seen[y * WIDTH + x]){
                            sum += m_cells[y * WIDTH + x];
                            count += 1;
                        }
                    }
                }
                ret.m_cells[r * WIDTH + c] = sum / count;
            }
        }
        return ret;
    }

    //  Of pictures of one place: what moves in them goes away.
    static GroundView mean_of(const std::vector<GroundView>& views){
        GroundView ret;
        for (const GroundView& view : views){
            for (size_t i = 0; i < CELLS; i++){
                ret.m_cells[i] += view.m_cells[i] / (float)views.size();
            }
            ret.m_contrast = std::max(ret.m_contrast, view.m_contrast);
        }
        return ret;
    }

    //  The view of a place of which there is no picture, from those of places
    //  near it. "from": where each is, seen from this place.
    static GroundView put_together(std::vector<std::pair<GroundPoint, const GroundView*>> from){
        std::stable_sort(from.begin(), from.end(), [](const auto& a, const auto& b){
            return a.first.length() < b.first.length();
        });
        const std::array<bool, CELLS>& seen = cells_seen();
        GroundView ret;
        for (size_t r = 0; r < HEIGHT; r++){
            for (size_t c = 0; c < WIDTH; c++){
                if (!seen[r * WIDTH + c]){
                    continue;
                }
                for (const auto& [at, view] : from){
                    const long x = (long)c - std::lround(at.x / CELL);
                    const long y = (long)r + std::lround(at.y / CELL);
                    if (x < 0 || y < 0 || x >= (long)WIDTH || y >= (long)HEIGHT || !seen[(size_t)y * WIDTH + (size_t)x]){
                        continue;
                    }
                    ret.m_cells[r * WIDTH + c] = view->m_cells[(size_t)y * WIDTH + (size_t)x];
                    break;
                }
            }
        }
        ret.m_contrast = 255;
        return ret;
    }


    //  A block of stone of Victory Road that the player can push. It is much
    //  brighter than the ground there.
    struct Block{
        //  How far its middle seems to be, in tiles. It stands up from the ground,
        //  so to the back that is one tile too many.
        double distance = 0;
        //  How much brighter than what is beside it. From 2 on it surely is one.
        double score = -1;
        //  How far beside the way, in tiles: to the right, or up where the way is
        //  to the left or right.
        double aside = 0;
    };
    //  The one in this direction: 0 up, 90 right, 180 down, 270 left.
    //  "wide": how much further beside the way it also looks, in tiles.
    Block block_ahead(int degrees, double wide = 0) const{
        constexpr double STEP = 0.125;
        const bool sideways = degrees == 90 || degrees == 270;
        const double way = degrees == 0 || degrees == 90 ? 1 : -1;
        Block ret;
        for (double distance = 0.5; distance < 3.3; distance += STEP){
            for (double aside = (sideways ? -0.25 : -0.5) - wide; aside < (sideways ? 1.1 : 0.6) + wide; aside += STEP){
                const double score = block_at(
                    sideways ? GroundPoint{way * distance, aside} : GroundPoint{aside, way * distance}
                );
                if (score > ret.score){
                    ret = {distance, score, aside};
                }
            }
        }
        return ret;
    }


    struct Match{
        //  How alike the two are: 1 the same, 0 nothing alike.
        double score = -1;
        //  How far the place of "now" is from the place of this view.
        GroundPoint offset;
    };
    //  Looks at every other offset up to "reach" cells away: rough, and four
    //  times as fast.
    Match rough_match(const GroundView& now, int reach) const{
        Match ret;
        for (int y = -reach; y <= reach; y += 2){
            for (int x = -reach; x <= reach; x += 2){
                const double score = score_at(now, x, y);
                if (score > ret.score){
                    ret.score = score;
                    ret.offset = {x * CELL, y * CELL};
                }
            }
        }
        return ret;
    }
    //  Looks at every offset up to "reach" cells from "around" (in cells: to
    //  the right, up).
    Match match(const GroundView& now, int reach, int around_x = 0, int around_y = 0) const{
        const int side = 2 * reach + 1;
        std::vector<double> scores((size_t)(side * side), -1.);
        int best = -1;
        for (int j = 0; j < side; j++){
            for (int i = 0; i < side; i++){
                const double score = score_at(now, around_x + i - reach, around_y + j - reach);
                scores[(size_t)(j * side + i)] = score;
                if (best < 0 || score > scores[(size_t)best]){
                    best = j * side + i;
                }
            }
        }
        const int i = best % side;
        const int j = best / side;
        Match ret;
        ret.score = scores[(size_t)best];
        double fx = 0, fy = 0;
        if (i > 0 && i < side - 1){
            fx = top_of(scores[(size_t)(best - 1)], ret.score, scores[(size_t)(best + 1)]);
        }
        if (j > 0 && j < side - 1){
            fy = top_of(scores[(size_t)(best - side)], ret.score, scores[(size_t)(best + side)]);
        }
        ret.offset = {(around_x + i - reach + fx) * CELL, (around_y + j - reach + fy) * CELL};
        return ret;
    }

    //  How alike the two are when "now" is (dx, dy) cells to the right of and up
    //  from this place.
    double score_at(const GroundView& now, int dx, int dy) const{
        const std::array<RowSpans, HEIGHT>& seen = spans_seen();
        const int width = (int)WIDTH;
        const int height = (int)HEIGHT;
        double aa = 0, bb = 0, ab = 0;
        int count = 0;
        //  A cell of the ground is at (c, r) here, and (c - dx, r + dy) now.
        for (int r = std::max(0, -dy); r < std::min(height, height - dy); r++){
            const int row_here = r * width;
            const int row_now = (r + dy) * width - dx;
            //  This runs thousands of times a second: only over the cells that
            //  are in both pictures, without a question at each.
            Products sums;
            for (const Span& here : seen[(size_t)r]){
                for (const Span& there : seen[(size_t)(r + dy)]){
                    const int first = std::max(here.first, there.first + dx);
                    const int end = std::min(here.end, there.end + dx);
                    if (first >= end){
                        continue;
                    }
                    sums.add(m_cells.data() + (row_here + first), now.m_cells.data() + (row_now + first), end - first);
                    count += end - first;
                }
            }
            aa += sums.aa;
            bb += sums.bb;
            ab += sums.ab;
        }
        return count < 200 ? -1. : ab / (std::sqrt(aa * bb) + 1e-6);
    }


private:
    //  How much brighter a block on this place is than the ground beside and
    //  before it. -1: too little of it is in the picture.
    double block_at(const GroundPoint& middle) const{
        const std::array<bool, CELLS>& seen = cells_seen();
        double on = 0, off = 0;
        size_t cells_on = 0, cells_off = 0;
        for (size_t i = 0; i < CELLS; i++){
            if (!seen[i]){
                continue;
            }
            const GroundPoint p = middle_of(i % WIDTH, i / WIDTH) - middle;
            const double aside = std::abs(p.x);
            //  Seen from above its side lies behind it, as if it were 2.5 tiles long.
            const bool along = p.y > -0.45 && p.y < 2.0;
            if (along && aside < 0.45){
                on += m_cells[i];
                cells_on++;
            }else if ((along && aside > 0.6 && aside < 1.15) || (aside < 0.45 && p.y < -0.55 && p.y > -1.1)){
                off += m_cells[i];
                cells_off++;
            }
        }
        return cells_on < 8 || cells_off < 8 ? -1 : on / (double)cells_on - off / (double)cells_off;
    }

    //  The sums of a * a, b * b and a * b over the cells of a row.
    struct Products{
        float aa = 0;
        float bb = 0;
        float ab = 0;

        void add(const float* a, const float* b, int count){
            int c = 0;
#ifdef PA_LGPE_GROUND_SSE2
            //  Four cells at a time.
            __m128 sum_aa = _mm_setzero_ps();
            __m128 sum_bb = _mm_setzero_ps();
            __m128 sum_ab = _mm_setzero_ps();
            for (; c + 4 <= count; c += 4){
                const __m128 pa = _mm_loadu_ps(a + c);
                const __m128 pb = _mm_loadu_ps(b + c);
                sum_aa = _mm_add_ps(sum_aa, _mm_mul_ps(pa, pa));
                sum_bb = _mm_add_ps(sum_bb, _mm_mul_ps(pb, pb));
                sum_ab = _mm_add_ps(sum_ab, _mm_mul_ps(pa, pb));
            }
            aa += sum_of(sum_aa);
            bb += sum_of(sum_bb);
            ab += sum_of(sum_ab);
#endif
            for (; c < count; c++){
                aa += a[c] * a[c];
                bb += b[c] * b[c];
                ab += a[c] * b[c];
            }
        }

#ifdef PA_LGPE_GROUND_SSE2
    private:
        static float sum_of(__m128 parts){
            const __m128 halves = _mm_add_ps(parts, _mm_movehl_ps(parts, parts));
            return _mm_cvtss_f32(_mm_add_ss(halves, _mm_shuffle_ps(halves, halves, 1)));
        }
#endif
    };

    //  The cells of a row that are in the picture: to the left and to the right
    //  of the player, or all in the first one.
    struct Span{
        int first = 0;
        int end = 0;
    };
    using RowSpans = std::array<Span, 2>;
    static const std::array<RowSpans, HEIGHT>& spans_seen(){
        static const std::array<RowSpans, HEIGHT> SPANS = []{
            const std::array<bool, CELLS>& seen = cells_seen();
            std::array<RowSpans, HEIGHT> ret{};
            for (size_t r = 0; r < HEIGHT; r++){
                size_t spans = 0;
                for (size_t c = 0; c < WIDTH; c++){
                    if (!seen[r * WIDTH + c]){
                        continue;
                    }
                    if (c == 0 || !seen[r * WIDTH + c - 1]){
                        ret[r].at(spans++).first = (int)c;
                    }
                    ret[r][spans - 1].end = (int)c + 1;
                }
            }
            return ret;
        }();
        return SPANS;
    }

    static constexpr float SHADE_STEP = 0.5f;

    static int shade_of(float cell){
        return std::clamp((int)std::lround(cell / SHADE_STEP), -(SHADES / 2), SHADES / 2) + SHADES / 2;
    }
    //  81 letters that need no escape in a C++ string: no ", \ or ?.
    static char letter(int code){
        const int c = '#' + code;
        return (char)(c == '?' ? 'u' : c == '\\' ? 'v' : c);
    }
    static int code_of(char c){
        const int ret = c == 'u' ? '?' - '#' : c == 'v' ? '\\' - '#' : c - '#';
        return std::clamp(ret, 0, SHADES * SHADES - 1);
    }

    //  The top of the curve through three scores next to each other.
    static double top_of(double before, double middle, double after){
        const double bend = before - 2 * middle + after;
        return bend < 0 ? std::clamp(0.5 * (before - after) / bend, -0.5, 0.5) : 0;
    }

    //  Each cell next to the mean of the 9 x 9 around it, in parts of the
    //  contrast of the whole.
    void flatten(const std::array<float, CELLS>& shade){
        const std::array<bool, CELLS>& seen = cells_seen();
        constexpr int R = 4;
        double sum2 = 0;
        size_t count = 0;
        for (int r = 0; r < (int)HEIGHT; r++){
            for (int c = 0; c < (int)WIDTH; c++){
                const size_t i = (size_t)(r * (int)WIDTH + c);
                if (!seen[i]){
                    continue;
                }
                float sum = 0;
                int near_cells = 0;
                for (int y = std::max(0, r - R); y <= std::min((int)HEIGHT - 1, r + R); y++){
                    for (int x = std::max(0, c - R); x <= std::min((int)WIDTH - 1, c + R); x++){
                        const size_t k = (size_t)(y * (int)WIDTH + x);
                        if (seen[k]){
                            sum += shade[k];
                            near_cells++;
                        }
                    }
                }
                m_cells[i] = shade[i] - sum / (float)near_cells;
                sum2 += (double)m_cells[i] * m_cells[i];
                count++;
            }
        }
        m_contrast = std::sqrt(sum2 / (double)std::max<size_t>(1, count));
        const float scale = 1 / ((float)m_contrast + 2);
        for (float& cell : m_cells){
            cell *= scale;
        }
    }

private:
    std::array<float, CELLS> m_cells{};
    double m_contrast = 0;
};



}
}
}
#endif
