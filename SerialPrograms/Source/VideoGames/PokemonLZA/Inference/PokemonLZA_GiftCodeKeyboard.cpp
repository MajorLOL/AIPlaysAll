/*  PokemonLZA - Gift code keyboard
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 */

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <deque>
#include <utility>
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "NintendoSwitch/Inference/NintendoSwitch_SystemKeyboardDetector.h"
#include "PokemonLZA_GiftCodeKeyboard.h"
#include "PokemonLZA_PixelShares.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{

using Layout = CodeKeyboard::Layout;

const std::array<std::string_view, CODE_KEY_ROWS>& code_keys(Layout layout){
    static constexpr std::array<std::array<std::string_view, CODE_KEY_ROWS>, 3> KEYS{{
        {"1234567890", "QWERTYU..P", "ASDFGHJKL.", ".XCVBNM..."},
        {"1234567890", "QWERT.U..P", "ASDFGHJKL.", "YXCVBNM..."},
        {"1234567890", "A.ERTYU..P", "QSDFGHJKLM", "WXCVBN...."},
    }};
    return KEYS[(size_t)layout];
}

std::optional<CodeKey> find_code_key(Layout layout, char ch){
    const std::array<std::string_view, CODE_KEY_ROWS>& keys = code_keys(layout);
    for (size_t row = 0; row < CODE_KEY_ROWS; row++){
        const size_t col = keys[row].find(ch);
        if (ch != '.' && col != std::string_view::npos){
            return CodeKey{row, col};
        }
    }
    return std::nullopt;
}

std::vector<Button> code_key_path(Layout layout, const CodeKey& from, const CodeKey& to){
    if (from.col >= CODE_KEY_COLS){
        return {BUTTON_LEFT};
    }
    if (from.row >= CODE_KEY_ROWS){
        return {BUTTON_UP};
    }
    if (from == to){
        return {};
    }
    const std::array<std::string_view, CODE_KEY_ROWS>& keys = code_keys(layout);
    //  From the end, so that each key knows the next step. Left and right first:
    //  the fewest turns.
    std::array<std::array<std::optional<Button>, CODE_KEY_COLS>, CODE_KEY_ROWS> next{};
    std::deque<CodeKey> queue{to};
    while (!queue.empty() && queue.front() != from){
        const CodeKey key = queue.front();
        queue.pop_front();
        const auto come_from = [&](size_t row, size_t col, Button step){
            if (row >= CODE_KEY_ROWS || col >= CODE_KEY_COLS || next[row][col] || CodeKey{row, col} == to){
                return;
            }
            if (keys[row][col] == '.' && CodeKey{row, col} != from){
                return;
            }
            next[row][col] = step;
            queue.push_back({row, col});
        };
        come_from(key.row, key.col + 1, BUTTON_LEFT);
        come_from(key.row, key.col - 1, BUTTON_RIGHT);
        come_from(key.row + 1, key.col, BUTTON_UP);
        come_from(key.row - 1, key.col, BUTTON_DOWN);
    }
    std::vector<Button> path;
    for (CodeKey key = from; key != to && next[key.row][key.col];){
        const Button step = *next[key.row][key.col];
        path.emplace_back(step);
        switch (step){
        case BUTTON_LEFT:
            key.col--;
            break;
        case BUTTON_RIGHT:
            key.col++;
            break;
        case BUTTON_UP:
            key.row--;
            break;
        default:
            key.row++;
            break;
        }
    }
    //  Only the last key of the bottom row has none that types next to it.
    if (path.empty()){
        path.emplace_back(BUTTON_UP);
    }
    return path;
}


namespace{

//  In parts of the frame.
struct Geometry{
    double first_col;
    double col_step;
    std::array<double, CODE_KEY_ROWS> rows;
    bool is_switch2;

    double x(size_t col) const{ return first_col + col_step * (double)col; }
};
constexpr std::array<Geometry, 2> GEOMETRIES{{
    {0.0777, 0.0750, {0.5046, 0.5926, 0.6824, 0.7713}, false},
    {0.1028, 0.0697, {0.5593, 0.6296, 0.7000, 0.7700}, true},
}};

//  How far the letter of a key stands out: about 175 for one that types and 30 for
//  one that does not, and on a still of a Switch 2 150 and 50. No higher than the
//  letter: the border of the cursor comes close to the keys above and below it.
double label_contrast(const ImageViewRGB32& frame, const Geometry& geometry, size_t row, size_t col){
    const ImageViewRGB32 key = extract_box_reference(frame, ImageFloatBox(
        geometry.x(col) - 0.014, geometry.rows[row] - 0.020, 0.028, 0.040
    ));
    std::array<size_t, 256> counts{};
    for (size_t y = 0; y < key.height(); y++){
        for (size_t x = 0; x < key.width(); x++){
            const Color pixel(key.pixel(x, y));
            counts[((size_t)pixel.red() + pixel.green() + pixel.blue()) / 3]++;
        }
    }
    //  Without the brightest and the darkest 2%.
    const size_t left_out = key.width() * key.height() / 50;
    const auto end_of = [&](bool from_top){
        size_t seen = 0;
        for (size_t c = 0; c < counts.size(); c++){
            const size_t value = from_top ? counts.size() - 1 - c : c;
            seen += counts[value];
            if (seen > left_out){
                return (double)value;
            }
        }
        return 0.0;
    };
    return end_of(true) - end_of(false);
}

//  By which keys type and which do not. One of the 40 may be misread, but not
//  one that the answer depends on.
std::optional<Layout> read_layout(const ImageViewRGB32& frame, const Geometry& geometry){
    std::array<std::array<double, CODE_KEY_COLS>, CODE_KEY_ROWS> contrast{};
    for (size_t row = 0; row < CODE_KEY_ROWS; row++){
        for (size_t col = 0; col < CODE_KEY_COLS; col++){
            contrast[row][col] = label_contrast(frame, geometry, row, col);
        }
    }
    std::array<double, CODE_KEY_COLS> digits = contrast[0];
    std::nth_element(digits.begin(), digits.begin() + CODE_KEY_COLS / 2, digits.end());
    const double typical = digits[CODE_KEY_COLS / 2];
    if (typical < 60){
        return std::nullopt;
    }
    std::optional<Layout> best;
    size_t fewest = 2;
    for (const Layout layout : {Layout::QWERTY, Layout::QWERTZ, Layout::AZERTY}){
        size_t wrong = 0;
        for (size_t row = 0; row < CODE_KEY_ROWS; row++){
            for (size_t col = 0; col < CODE_KEY_COLS; col++){
                const bool types = contrast[row][col] > 0.5 * typical;
                wrong += types != (code_keys(layout)[row][col] != '.') ? 1 : 0;
            }
        }
        if (wrong < fewest){
            fewest = wrong;
            best = layout;
        }else if (wrong == fewest){
            best.reset();
        }
    }
    return best;
}

//  How bright the border of a key is.
double border_brightness(const ImageViewRGB32& frame, const Geometry& geometry, size_t row, size_t col){
    constexpr double HALF_WIDTH = 0.0375, HALF_HEIGHT = 0.0405;
    constexpr double THICK_X = 0.006, THICK_Y = 0.0107;
    const double left = geometry.x(col) - HALF_WIDTH - THICK_X / 2;
    const double top = geometry.rows[row] - HALF_HEIGHT - THICK_Y / 2;
    const std::array<ImageFloatBox, 4> sides{
        ImageFloatBox(left, top, 2 * HALF_WIDTH + THICK_X, THICK_Y),
        ImageFloatBox(left, top + 2 * HALF_HEIGHT, 2 * HALF_WIDTH + THICK_X, THICK_Y),
        ImageFloatBox(left, top, THICK_X, 2 * HALF_HEIGHT + THICK_Y),
        ImageFloatBox(left + 2 * HALF_WIDTH, top, THICK_X, 2 * HALF_HEIGHT + THICK_Y),
    };
    double sum = 0;
    size_t count = 0;
    for (const ImageFloatBox& side : sides){
        const ImageViewRGB32 area = extract_box_reference(frame, side);
        for (size_t y = 0; y < area.height(); y++){
            for (size_t x = 0; x < area.width(); x++){
                const Color pixel(area.pixel(x, y));
                sum += std::max({pixel.red(), pixel.green(), pixel.blue()});
            }
        }
        count += area.width() * area.height();
    }
    return count == 0 ? 0 : sum / (double)count;
}

//  On a Switch 2 the border runs from white to blue and violet, and is the only
//  bright one on its dark keyboard.
std::optional<CodeKey> read_switch2_cursor(const ImageViewRGB32& frame, const Geometry& geometry){
    CodeKey brightest;
    double first = 0, second = 0;
    for (size_t row = 0; row < CODE_KEY_ROWS; row++){
        for (size_t col = 0; col < CODE_KEY_COLS; col++){
            const double brightness = border_brightness(frame, geometry, row, col);
            if (brightness > first){
                second = first;
                first = brightness;
                brightest = {row, col};
            }else{
                second = std::max(second, brightness);
            }
        }
    }
    if (first < 100 || first < 1.4 * second){
        return std::nullopt;
    }
    return brightest;
}

std::optional<CodeKey> read_cursor(const ImageViewRGB32& frame, const Geometry& geometry){
    if (geometry.is_switch2){
        return read_switch2_cursor(frame, geometry);
    }
    const std::optional<SystemKeyboardKey> key = read_system_keyboard_cursor(frame);
    return key ? std::optional<CodeKey>(CodeKey{key->row, key->col}) : std::nullopt;
}


//  Not the blue line where the next character comes: on a Switch 2 it is light.
bool is_white_enough(Color pixel){
    return pixel.red() > 130 && pixel.green() > 130 && pixel.blue() > 130 && pixel.blue() < pixel.red() + 40;
}

using Run = std::pair<size_t, size_t>;      //  Its first pixel, and its width.

std::vector<Run> white_runs(const ImageViewRGB32& image, size_t y, size_t least){
    std::vector<Run> runs;
    size_t start = 0;
    bool in_run = false;
    for (size_t x = 0; x <= image.width(); x++){
        const bool white = x < image.width() && is_white_enough(Color(image.pixel(x, y)));
        if (white && !in_run){
            start = x;
        }else if (!white && in_run && x - start >= least){
            runs.emplace_back(start, x - start);
        }
        in_run = white;
    }
    return runs;
}

bool are_alike(const std::vector<Run>& runs, double least, double most){
    return std::all_of(runs.begin(), runs.end(), [&](const Run& run){
        const double width = (double)run.second;
        return width >= least && width <= most && width >= 0.7 * (double)runs[0].second && width <= 1.4 * (double)runs[0].second;
    });
}

//  The lines under the 16 places, or under the four groups when a small picture
//  closes the gaps between the places.
std::vector<Run> places_on_line(const ImageViewRGB32& image, size_t y, double frame_width){
    std::vector<Run> runs = white_runs(image, y, (size_t)(0.01 * frame_width));
    constexpr size_t GROUP = 4;
    if (runs.size() == GIFT_CODE_PLACES && are_alike(runs, 0.015 * frame_width, 0.05 * frame_width)){
        return runs;
    }
    if (runs.size() != GIFT_CODE_PLACES / GROUP || !are_alike(runs, 0.07 * frame_width, 0.20 * frame_width)){
        return {};
    }
    std::vector<Run> places;
    for (const Run& group : runs){
        for (size_t c = 0; c < GROUP; c++){
            places.emplace_back(group.first + group.second * c / GROUP, group.second / GROUP);
        }
    }
    return places;
}

std::optional<size_t> read_typed(const ImageViewRGB32& frame){
    const ImageViewRGB32 field = extract_box_reference(frame, ImageFloatBox(0.08, 0.15, 0.84, 0.27));
    const double height = (double)frame.height();
    //  A character stands this far above its line.
    const size_t above = (size_t)(0.058 * height);
    const size_t gap = (size_t)(0.010 * height);
    for (size_t y = above; y < field.height(); y++){
        const std::vector<Run> places = places_on_line(field, y, (double)frame.width());
        if (places.empty()){
            continue;
        }
        size_t typed = 0;
        for (size_t c = 0; c < places.size(); c++){
            size_t white = 0, total = 0;
            for (size_t row = y - above; row < y - gap; row++){
                for (size_t x = places[c].first; x < places[c].first + places[c].second; x++){
                    white += is_white_enough(Color(field.pixel(x, row))) ? 1 : 0;
                    total++;
                }
            }
            //  A "1" fills about 4% of its place.
            if ((double)white < 0.015 * (double)total){
                continue;
            }
            if (typed != c){
                return std::nullopt;
            }
            typed++;
        }
        return typed;
    }
    return std::nullopt;
}

} // namespace


std::optional<CodeKeyboard> read_code_keyboard(const ImageViewRGB32& frame){
    if (!frame){
        return std::nullopt;
    }
    for (const Geometry& geometry : GEOMETRIES){
        if (const std::optional<Layout> layout = read_layout(frame, geometry)){
            return CodeKeyboard{
                .layout = *layout,
                .cursor = read_cursor(frame, geometry),
                .typed = read_typed(frame),
            };
        }
    }
    return std::nullopt;
}

bool code_keyboard_shows(const ImageViewRGB32& frame){
    return frame && std::any_of(GEOMETRIES.begin(), GEOMETRIES.end(), [&](const Geometry& geometry){
        return read_layout(frame, geometry).has_value();
    });
}



} // namespace PokemonLZA
} // namespace NintendoSwitch
} // namespace PokemonAutomation
