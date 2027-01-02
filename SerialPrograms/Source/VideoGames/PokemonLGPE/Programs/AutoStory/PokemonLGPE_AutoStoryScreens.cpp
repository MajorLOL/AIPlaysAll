/*  Pokemon LGPE AutoStory: what is on the screen
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <array>
#include <numeric>
#include <vector>
#include "Common/Cpp/Color.h"
#include "PokemonLGPE_AutoStoryScreens.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLGPE{

namespace{


struct Shade{
    int r;
    int g;
    int b;
    int least() const{ return std::min({r, g, b}); }
    int most() const{ return std::max({r, g, b}); }
};

//  How much of a box passes the test, 0 to 1. It looks at a dot every four
//  pixels of a picture 1920 wide. With "least" it stops as soon as the share
//  can't be that much anymore, and says 0.
template <typename Test>
double share(const ImageViewRGB32& frame, const ImageFloatBox& box, Test test, double least = 0){
    constexpr double STEP_X = 1 / 480.;
    constexpr double STEP_Y = 1 / 270.;
    const size_t columns = std::max<size_t>(1, (size_t)(box.width / STEP_X));
    const size_t rows = std::max<size_t>(1, (size_t)(box.height / STEP_Y));
    //  Where the dots of a row are: the same for each row.
    std::array<size_t, 481> dots;
    for (size_t c = 0; c < std::min(columns, dots.size()); c++){
        const double x = box.x + box.width * ((double)c + 0.5) / (double)columns;
        dots[c] = std::min((size_t)(x * (double)frame.width()), frame.width() - 1);
    }
    size_t passed = 0;
    for (size_t r = 0; r < rows; r++){
        const double y = box.y + box.height * ((double)r + 0.5) / (double)rows;
        const size_t py = std::min((size_t)(y * (double)frame.height()), frame.height() - 1);
        for (size_t c = 0; c < std::min(columns, dots.size()); c++){
            const Color pixel(frame.pixel(dots[c], py));
            passed += test(Shade{pixel.red(), pixel.green(), pixel.blue()}) ? 1 : 0;
        }
        if ((double)(passed + (rows - r - 1) * columns) < least * (double)(rows * columns)){
            //  Too few of them, whatever the rest is.
            return 0;
        }
    }
    return (double)passed / (double)(rows * columns);
}


//  The white of the boxes goes over into lilac (225, 225, 250), and a dark
//  capture card makes a tenth less of it.
bool is_white(const Shade& p){
    return p.least() >= 190;
}
bool is_black(const Shade& p){
    return p.most() < 32;
}

//  The brightness of each dot of a box, from dark to light.
std::vector<int> brightness(const ImageViewRGB32& frame, const ImageFloatBox& box){
    std::vector<int> dots;
    share(frame, box, [&](const Shade& p){
        dots.emplace_back(p.least());
        return true;
    });
    std::sort(dots.begin(), dots.end());
    return dots;
}
double mean_brightness(const ImageViewRGB32& frame, const ImageFloatBox& box){
    const std::vector<int> dots = brightness(frame, box);
    return std::accumulate(dots.begin(), dots.end(), 0.) / (double)dots.size();
}
//  One side of a white box: inside it is lighter than right outside.
bool is_edge(
    const ImageViewRGB32& frame,
    const ImageFloatBox& inside, const ImageFloatBox& outside, double by
){
    return mean_brightness(frame, inside) >= mean_brightness(frame, outside) + by;
}

//  The box in the middle of something that the player gets or puts away: its top
//  goes over into green on the right, and below that into lilac.
bool middle_box_in_colors(const ImageViewRGB32& frame){
    return share(frame, {0.205, 0.810, 0.590, 0.145}, [](const Shade& p){
            return p.least() >= 180;
        }) >= 0.74
        && share(frame, {0.450, 0.815, 0.250, 0.030}, [](const Shade& p){
            return p.g - p.r >= 10;
        }) >= 0.60
        && share(frame, {0.740, 0.900, 0.040, 0.040}, [](const Shade& p){
            return p.b - p.g >= 8;
        }) >= 0.60;
}

//  The thin dark green line around the box in the middle. "across": from outside
//  to inside. It looks at every pixel on the way.
bool has_line(const ImageViewRGB32& frame, double x, double y, double across_x, double across_y){
    const size_t steps = (size_t)std::max(
        std::abs(across_x) * (double)frame.width(), std::abs(across_y) * (double)frame.height()
    ) + 1;
    int darkest = 255;
    int outside = 0;
    int inside = 0;
    for (size_t c = 0; c <= steps; c++){
        const double part = (double)c / (double)steps;
        const size_t px = std::min((size_t)((x + across_x * part) * (double)frame.width()), frame.width() - 1);
        const size_t py = std::min((size_t)((y + across_y * part) * (double)frame.height()), frame.height() - 1);
        const Color pixel(frame.pixel(px, py));
        const int least = Shade{pixel.red(), pixel.green(), pixel.blue()}.least();
        if (least < darkest){
            darkest = least;
            inside = 0;
        }
        outside = c * 4 < steps ? std::max(outside, least) : outside;
        inside = std::max(inside, least);
    }
    return inside >= 205 && darkest <= 175 && darkest + 25 <= outside;
}
bool has_outline(const ImageViewRGB32& frame){
    size_t left = 0;
    size_t right = 0;
    size_t above = 0;
    size_t below = 0;
    constexpr size_t POINTS = 12;
    for (size_t c = 0; c < POINTS; c++){
        const double part = ((double)c + 0.5) / (double)POINTS;
        left  += has_line(frame, 0.182, 0.830 + 0.115 * part, 0.026, 0) ? 1 : 0;
        right += has_line(frame, 0.826, 0.830 + 0.115 * part, -0.026, 0) ? 1 : 0;
        above += has_line(frame, 0.230 + 0.540 * part, 0.778, 0, 0.032) ? 1 : 0;
        below += has_line(frame, 0.230 + 0.540 * part, 0.996, 0, -0.030) ? 1 : 0;
    }
    //  A face or a shadow behind it can take a bit of it away.
    return std::min({left, right, above, below}) >= 5 && left + right + above + below >= 32;
}

//  The box in the middle.
bool middle_box(const ImageViewRGB32& frame){
    if (middle_box_in_colors(frame)){
        return true;
    }
    if (share(frame, {0.205, 0.810, 0.590, 0.145}, is_white) < 0.74){
        return false;
    }
    const double left = share(frame, {0.150, 0.830, 0.030, 0.100}, is_white);
    const double right = share(frame, {0.820, 0.830, 0.030, 0.100}, is_white);
    const double above = share(frame, {0.250, 0.745, 0.500, 0.025}, is_white);
    if (above < 0.60 && std::min(left, right) < 0.60){
        return true;
    }
    if (has_outline(frame)){
        return true;
    }
    //  The floor of the lab, the pavement of a city and the counter of a Pokemon
    //  Center are nearly white too. The box is lighter than those on all four
    //  sides, and equally light everywhere.
    if (!is_edge(frame, {0.215, 0.840, 0.030, 0.090}, {0.155, 0.840, 0.030, 0.090}, 8)
        || !is_edge(frame, {0.760, 0.840, 0.030, 0.090}, {0.815, 0.840, 0.030, 0.090}, 8)
        || !is_edge(frame, {0.250, 0.812, 0.500, 0.020}, {0.250, 0.745, 0.500, 0.030}, 14)
        || !is_edge(frame, {0.250, 0.920, 0.500, 0.030}, {0.250, 0.975, 0.500, 0.020}, 8)
    ){
        return false;
    }
    const std::vector<int> dots = brightness(frame, {0.215, 0.835, 0.570, 0.105});
    const int median = dots[dots.size() / 2];
    return median >= 200 && dots[dots.size() * 9 / 10] - median <= 12;
}
//  The bar with what the buttons do: whiter than any table or wall, from the
//  left edge up to the hints on the right, and than what is above it. A question
//  can stand in it.
bool hint_bar(const ImageViewRGB32& frame){
    auto bright = [](const Shade& p){
        return p.least() >= 222;
    };
    if (share(frame, {0.020, 0.965, 0.560, 0.029}, bright) < 0.70
        || share(frame, {0.020, 0.920, 0.560, 0.020}, bright) >= 0.45
    ){
        return false;
    }
    //  The wall along the water of Vermilion City has a white strip at its foot,
    //  which is not as high: the bar goes on to the bottom of the picture.
    return share(frame, {0.020, 0.968, 0.560, 0.006}, bright) >= 0.80
        && share(frame, {0.020, 0.988, 0.560, 0.008}, bright) >= 0.60
        && share(frame, {0.020, 0.965, 0.560, 0.029}, [](const Shade& p){
            return p.least() >= 235;
        }) >= 0.15;
}

//  The bar of a battle, from the left edge.
bool battle_bar(const ImageViewRGB32& frame){
    if (share(frame, {0.010, 0.850, 0.520, 0.135}, is_white) < 0.76){
        return false;
    }
    if (share(frame, {0.050, 0.765, 0.400, 0.030}, is_white) < 0.60
        && share(frame, {0.720, 0.850, 0.260, 0.130}, is_white) < 0.50
    ){
        return true;
    }
    //  On a light floor, such as that of the lab: it is lighter than the floor
    //  above it, and its top goes over into light green on the right. The box in
    //  the middle can have that green too, but begins further to the right.
    return share(frame, {0.010, 0.860, 0.160, 0.115}, is_white) >= 0.70
        && (is_edge(frame, {0.010, 0.870, 0.160, 0.090}, {0.010, 0.770, 0.160, 0.035}, 8)
            || (is_edge(frame, {0.250, 0.870, 0.250, 0.090}, {0.250, 0.770, 0.250, 0.035}, 12)
                && !is_edge(frame, {0.215, 0.870, 0.030, 0.080}, {0.155, 0.870, 0.030, 0.080}, 20)))
        && share(frame, {0.500, 0.835, 0.180, 0.050}, [](const Shade& p){
            return p.g >= 200 && p.g - p.r >= 10 && p.least() >= 165;
        }) >= 0.55
        && !hint_bar(frame);
}

//  The small box of the answers, above the right end of the text. The answer
//  under the cursor is yellow.
bool choice_box(const ImageViewRGB32& frame){
    //  The second answer. With the cursor on it, it is yellow and the first is white.
    const ImageFloatBox second{0.868, 0.715, 0.070, 0.045};
    const ImageFloatBox first{0.868, 0.665, 0.070, 0.035};
    auto yellow = [](const Shade& p){
        return p.r >= 200 && p.g >= 190 && p.r - p.b >= 60 && p.g - p.b >= 50;
    };
    const bool on_second = share(frame, second, yellow) >= 0.60
        && share(frame, {0.965, 0.715, 0.020, 0.045}, yellow) < 0.40;
    const ImageFloatBox& other = on_second ? first : second;
    return share(frame, other, is_white) >= 0.60
        && is_edge(frame, other, {0.965, 0.690, 0.020, 0.070}, 12)
        && share(frame, {0.840, 0.600, 0.110, 0.170}, [](const Shade& p){
            return p.r >= 200 && p.g >= 190 && p.r - p.b >= 30 && p.g - p.b >= 20;
        }) >= 0.05;
}

//  How many of the answers are below the yellow one.
std::optional<size_t> answers_below(const ImageViewRGB32& frame){
    constexpr double LAST = 0.732;
    constexpr double PITCH = 0.0605;
    for (size_t row = 0; row < 10; row++){
        const ImageFloatBox box{0.900, LAST - PITCH * (double)row - 0.018, 0.038, 0.036};
        if (share(frame, box, [](const Shade& p){
                return p.r >= 200 && p.g >= 190 && p.r - p.b >= 60 && p.g - p.b >= 50;
            }) >= 0.50
        ){
            return row;
        }
        if (share(frame, box, is_white) < 0.40){
            break;
        }
    }
    return std::nullopt;
}

bool battle_menu(const ImageViewRGB32& frame){
    return share(frame, {0.702, 0.845, 0.064, 0.105}, [](const Shade& p){
            return p.r > 170 && p.r - p.g > 40;
        }) >= 0.55
        && share(frame, {0.808, 0.845, 0.064, 0.105}, [](const Shade& p){
            return p.g > 150 && p.g - p.r > 40;
        }) >= 0.50
        && share(frame, {0.914, 0.845, 0.064, 0.105}, [](const Shade& p){
            return p.r > 150 && p.g > 130 && p.g - p.b > 40;
        }) >= 0.50;
}

//  Two against two, the second Pokemon has BACK on the right of the three, and
//  they stand further to the left.
bool second_battle_menu(const ImageViewRGB32& frame){
    return share(frame, {0.702, 0.845, 0.064, 0.105}, [](const Shade& p){
            return p.g > 150 && p.g - p.r > 40;
        }) >= 0.50
        && share(frame, {0.802, 0.845, 0.064, 0.105}, [](const Shade& p){
            return p.r > 150 && p.g > 130 && p.g - p.b > 40;
        }) >= 0.50
        && share(frame, {0.901, 0.845, 0.064, 0.105}, [](const Shade& p){
            return p.b > 140 && p.r > 110 && p.b - p.g > 50 && p.r - p.g > 25;
        }) >= 0.50;
}
//  Then an orange plate for each opponent, with its Pokemon on it, and the
//  arrow left of the one under the cursor.
constexpr double TARGETS[] = {0.826, 0.939};
bool targets(const ImageViewRGB32& frame){
    auto orange = [](const Shade& p){
        return p.r >= 185 && p.r - p.b >= 85 && p.r - p.g >= 55;
    };
    for (double x : TARGETS){
        //  Left and right of the Pokemon.
        for (double side : {-0.040, 0.024}){
            if (share(frame, {x + side, 0.765, 0.016, 0.060}, orange) < 0.70){
                return false;
            }
        }
    }
    //  Not a red carpet: nothing of it above them. And not a strip of bricks:
    //  nothing between them.
    return share(frame, {0.790, 0.690, 0.190, 0.025}, orange) < 0.30
        && share(frame, {0.8760, 0.765, 0.010, 0.060}, orange) < 0.50;
}
std::optional<size_t> target_cursor(const ImageViewRGB32& frame){
    std::optional<size_t> ret;
    for (size_t c = 0; c < 2; c++){
        const double arrow = share(frame, {TARGETS[c] - 0.064, 0.785, 0.010, 0.025}, [](const Shade& p){
            return p.least() >= 185;
        });
        if (arrow >= 0.50){
            if (ret){
                return std::nullopt;
            }
            ret = c;
        }
    }
    return ret;
}

//  The darkest dot of a small box.
int darkest(const ImageViewRGB32& frame, const ImageFloatBox& box){
    int ret = 255;
    share(frame, box, [&](const Shade& p){
        ret = std::min(ret, p.least());
        return true;
    });
    return ret;
}

//  The cursor of the moves is a white arrow left of its row.
constexpr double MOVE_TOP = 0.743;
constexpr double MOVE_STEP = 0.0705;
std::optional<size_t> move_cursor(const ImageViewRGB32& frame){
    std::vector<size_t> white;
    for (size_t c = 0; c < 4; c++){
        const double y = MOVE_TOP + MOVE_STEP * (double)c;
        if (share(frame, {0.7015, y - 0.013, 0.010, 0.026}, [](const Shade& p){
                return p.least() >= 185;
            }) >= 0.60
        ){
            white.emplace_back(c);
        }
    }
    if (white.size() <= 1){
        return white.empty() ? std::nullopt : std::optional<size_t>(white[0]);
    }
    if (middle_box_in_colors(frame) || has_outline(frame)){
        return std::nullopt;
    }
    //  A light floor, such as that of the lab. The arrow has a dark line around it.
    auto line = [&](double from, double to){
        return darkest(frame, {0.7005, from, 0.0015, to - from}) <= 155
            && darkest(frame, {0.7050, from, 0.0015, to - from}) <= 155;
    };
    std::optional<size_t> ret;
    for (size_t c : white){
        const double y = MOVE_TOP + MOVE_STEP * (double)c;
        if (!line(y - 0.032, y - 0.008) || !line(y + 0.008, y + 0.032)){
            continue;
        }
        if (ret){
            return std::nullopt;
        }
        ret = c;
    }
    return ret;
}
//  The numbers of the PP stand on dark gray at the end of each row, but for the
//  row of the cursor: that one shines in the color of its type.
size_t move_rows(const ImageViewRGB32& frame, size_t cursor){
    size_t rows = 0;
    while (rows < 4){
        const double y = MOVE_TOP + MOVE_STEP * (double)rows;
        const ImageFloatBox pp{0.925, y - 0.020, 0.055, 0.040};
        const double gray = share(frame, pp, [](const Shade& p){
            return p.most() - p.least() < 45 && p.most() < 175;
        });
        const double digits = share(frame, pp, [](const Shade& p){
            return p.least() >= 175;
        });
        if ((gray < 0.45 && rows != cursor) || digits < 0.03 || digits > 0.45){
            break;
        }
        rows++;
    }
    return rows;
}

//  The color of the type Fighting.
bool is_fighting(const Shade& p){
    return p.r >= 165 && p.r - p.g >= 65 && p.r - p.b >= 25 && p.b - p.g >= 8;
}
std::optional<size_t> fighting_row(const ImageViewRGB32& frame, size_t rows){
    for (size_t c = 0; c < rows; c++){
        const double y = MOVE_TOP + MOVE_STEP * (double)c;
        if (share(frame, {0.735, y - 0.020, 0.140, 0.040}, is_fighting) >= 0.50){
            return c;
        }
    }
    return std::nullopt;
}

bool is_electric(const Shade& p){
    return p.r >= 170 && p.g >= 150 && p.r - p.g >= 2 && p.r - p.g <= 45 && p.g - p.b >= 70;
}
std::optional<size_t> electric_row(const ImageViewRGB32& frame, size_t rows){
    std::optional<size_t> ret;
    for (size_t c = 0; c < rows; c++){
        const double y = MOVE_TOP + MOVE_STEP * (double)c;
        if (share(frame, {0.735, y - 0.020, 0.140, 0.040}, is_electric) >= 0.50){
            ret = c;
        }
    }
    return ret;
}

//  The colors of the types Flying and Psychic. Water is greener, and the gray of
//  Normal less blue.
bool is_against_grass(const Shade& p){
    const bool flying = p.b >= 150 && p.b - p.r >= 24 && p.b - p.g >= 14
        && p.g >= p.r && (p.g - p.r) * 5 <= (p.b - p.g) * 4;
    const bool psychic = p.r >= 200 && p.r - p.g >= 60 && p.g - p.b <= 35 && p.b - p.g < 8;
    return flying || psychic;
}
std::optional<size_t> against_grass_row(const ImageViewRGB32& frame, size_t rows){
    std::optional<size_t> ret;
    for (size_t c = 0; c < rows; c++){
        const double y = MOVE_TOP + MOVE_STEP * (double)c;
        if (share(frame, {0.735, y - 0.020, 0.140, 0.040}, is_against_grass) >= 0.50){
            ret = c;
        }
    }
    return ret;
}

//  The page of a Pokemon that wants to learn a fifth move: the four it knows at
//  the top left, and the new one below them.
constexpr double LEARN_ROWS[] = {0.092, 0.189, 0.286, 0.383, 0.539};
bool learn_page(const ImageViewRGB32& frame){
    for (double y : LEARN_ROWS){
        const ImageFloatBox pp{0.352, y - 0.020, 0.066, 0.040};
        const double gray = share(frame, pp, [](const Shade& p){
            return p.most() - p.least() < 45 && p.most() < 175;
        });
        const double digits = share(frame, pp, [](const Shade& p){
            return p.least() >= 175;
        });
        if (gray < 0.40 || digits < 0.05 || digits > 0.50){
            return false;
        }
    }
    return true;
}
bool learns_fighting(const ImageViewRGB32& frame){
    return share(frame, {0.115, LEARN_ROWS[4] - 0.020, 0.200, 0.040}, is_fighting) >= 0.50;
}

bool learns_electric(const ImageViewRGB32& frame){
    return share(frame, {0.115, LEARN_ROWS[4] - 0.020, 0.200, 0.040}, is_electric) >= 0.50;
}
bool learns_against_grass(const ImageViewRGB32& frame){
    return share(frame, {0.115, LEARN_ROWS[4] - 0.020, 0.200, 0.040}, is_against_grass) >= 0.50;
}
//  Bars at the top right, the one under the cursor yellow with a white arrow
//  before it.
std::optional<size_t> lesson_cursor(const ImageViewRGB32& frame){
    constexpr double TOP = 0.099;
    constexpr double STEP = 0.084;
    //  Over the bar with the hints, which hint_bar() does not see on a light floor.
    //  Its words reach to 0.26 ("Which floor would you like to go to?").
    if (share(frame, {0.300, 0.970, 0.440, 0.022}, [](const Shade& p){
            return p.least() >= 222;
        }) < 0.85
    ){
        return std::nullopt;
    }
    //  The arrow moves to and fro.
    auto arrow = [&](double y){
        for (double x = 0.602; x < 0.640; x += 0.006){
            if (share(frame, {x, y - 0.006, 0.012, 0.012}, [](const Shade& p){
                    return p.least() >= 185;
                }) >= 0.60
            ){
                return true;
            }
        }
        return false;
    };
    //  Ten bars at the most: a longer list moves below them.
    for (double y = 0.098; y < 0.90; y += 0.008){
        if (share(frame, {0.680, y - 0.012, 0.230, 0.024}, [](const Shade& p){
                return p.r >= 190 && p.g >= 185 && p.r - p.b >= 80 && p.g - p.b >= 80;
            }) >= 0.85
            && arrow(y)
        ){
            return (size_t)std::max(0., std::round((y - TOP) / STEP));
        }
    }
    return std::nullopt;
}

constexpr double CATCH_ROWS[] = {0.697, 0.780, 0.864, 0.947};
//  The very first one: only "Get ready" is there to choose, and the others are
//  gray. It is always on the grass of Route 1.
bool first_catch(const ImageViewRGB32& frame){
    for (size_t c = 1; c < 4; c++){
        const double y = CATCH_ROWS[c] - 0.024;
        if (share(frame, {0.035, y, 0.150, 0.048}, [](const Shade& p){
                return p.least() >= 100 && p.least() <= 175 && p.most() - p.least() <= 55;
            }) < 0.50
            || share(frame, {0.215, y, 0.020, 0.048}, [](const Shade& p){
                return p.g >= 150 && p.g - p.b >= 70;
            }) < 0.60
        ){
            return false;
        }
    }
    return true;
}
std::optional<size_t> catch_cursor(const ImageViewRGB32& frame){
    std::optional<size_t> ret;
    size_t ends = 0;
    for (size_t c = 0; c < 4; c++){
        const ImageFloatBox row{0.035, CATCH_ROWS[c] - 0.024, 0.150, 0.048};
        const double orange = share(frame, row, [](const Shade& p){
            return p.r >= 200 && p.r - p.b >= 90 && p.r - p.g >= 25 && p.g >= 120;
        });
        const double gray = share(frame, row, [](const Shade& p){
            return p.least() >= 130 && p.most() - p.least() <= 50;
        });
        if (orange >= 0.50 && !ret){
            ret = c;
            if (c == 0 && first_catch(frame)){
                return ret;
            }
        }else if (gray < 0.60){
            return std::nullopt;
        }else{
            ends += is_edge(frame, {0.170, row.y, 0.015, row.height}, {0.212, row.y, 0.020, row.height}, 20) ? 1 : 0;
        }
    }
    //  The floor of a Pokemon Center has these colors too, but goes on to the
    //  right.
    return ends >= 2 ? ret : std::nullopt;
}

//  The panel at the top right has the name of the wild Pokemon. At its left edge
//  there is a white ball on a blue disc for a kind that was caught before.
std::optional<bool> caught_before(const ImageViewRGB32& frame){
    const double panel = share(frame, {0.838, 0.070, 0.022, 0.070}, [](const Shade& p){
        return p.g >= 140 && p.b >= 110 && p.r <= 90;
    });
    if (panel < 0.80){
        return std::nullopt;
    }
    return share(frame, {0.7955, 0.078, 0.0165, 0.031}, is_white) >= 0.20;
}

//  In the corner at the bottom left is a blue sign then, with a white arrow to the
//  left: the way back to the menu.
bool ball_in_hand(const ImageViewRGB32& frame){
    auto blue = [](const Shade& p){
        return p.b >= 160 && p.b - p.r >= 75 && p.b - p.g >= 45;
    };
    return share(frame, {0.002, 0.921, 0.044, 0.008}, blue) >= 0.75
        && share(frame, {0.002, 0.961, 0.044, 0.008}, blue) >= 0.75
        && share(frame, {0.027, 0.930, 0.003, 0.008}, blue) >= 0.50
        && share(frame, {0.014, 0.938, 0.007, 0.014}, [](const Shade& p){
            return p.b >= 220 && p.g >= 185 && p.r >= 150;
        }) >= 0.60
        && share(frame, {0.088, 0.915, 0.030, 0.060}, blue) < 0.20;
}

//  Nine white bars on the right, the one of the cursor red.
constexpr double LANGUAGE_TOP = 0.1435;
constexpr double LANGUAGE_STEP = 0.0945;
std::optional<size_t> language_cursor(const ImageViewRGB32& frame){
    std::optional<size_t> ret;
    for (size_t c = 0; c < 9; c++){
        const double y = LANGUAGE_TOP + LANGUAGE_STEP * (double)c;
        //  Next to the name, which is in the middle.
        const ImageFloatBox row{0.625, y - 0.018, 0.060, 0.036};
        if (share(frame, row, is_white) >= 0.80){
            continue;
        }
        const double red = share(frame, row, [](const Shade& p){
            return p.r >= 180 && p.r - p.g >= 60 && p.r - p.b >= 60;
        });
        if (red < 0.70 || ret){
            return std::nullopt;
        }
        ret = c;
    }
    return ret;
}

//  A band across the picture with a card for each Pokemon of the party.
bool experience_cards(const ImageViewRGB32& frame){
    //  A band over the whole width, with a lighter strip at its top.
    auto light = [](const Shade& p){
        return p.least() >= 165;
    };
    return share(frame, {0.010, 0.328, 0.980, 0.018}, [](const Shade& p){
            return p.least() >= 208;
        }) >= 0.90
        && share(frame, {0.010, 0.690, 0.980, 0.014}, light) >= 0.90
        && share(frame, {0.010, 0.200, 0.980, 0.020}, light) < 0.50
        && share(frame, {0.010, 0.760, 0.980, 0.014}, light) < 0.50;
}
//  Before that, how much experience a catch gives: a teal card in the middle.
bool experience_of_catch(const ImageViewRGB32& frame){
    auto teal = [](const Shade& p){
        return p.r <= 100 && p.g >= 185 && p.b >= 145 && p.b <= 225;
    };
    return share(frame, {0.2610, 0.450, 0.0045, 0.150}, teal) >= 0.80
        && share(frame, {0.7390, 0.450, 0.0045, 0.150}, teal) >= 0.80
        && share(frame, {0.300, 0.450, 0.400, 0.150}, [](const Shade& p){
            return p.r >= 115 && p.g >= 190 && p.b >= 170;
        }) >= 0.60;
}
//  The partner at play: a berry on a light plate at the bottom right, and no bar
//  with hints.
bool partner_play(const ImageViewRGB32& frame){
    return share(frame, {0.932, 0.870, 0.018, 0.034}, [](const Shade& p){
            return p.r >= 190 && p.r - p.g >= 70 && p.b - p.g >= 10;
        }) >= 0.60
        && share(frame, {0.912, 0.868, 0.006, 0.030}, [](const Shade& p){
            return p.least() >= 185;
        }) >= 0.60
        && share(frame, {0.932, 0.839, 0.018, 0.008}, [](const Shade& p){
            return p.least() >= 185;
        }) >= 0.60;
}

//  The arrow of the cursor on the right, left of an icon at one of these heights.
//  It slides to and fro a little. None: the picture is light there everywhere.
std::optional<size_t> partner_cursor(const ImageViewRGB32& frame, const double* rows, size_t count){
    std::optional<size_t> ret;
    for (size_t c = 0; c < count; c++){
        bool arrow = false;
        for (double x : {0.868, 0.872, 0.876}){
            arrow |= share(frame, {x, rows[c] - 0.008, 0.006, 0.016}, [](const Shade& p){
                return p.least() >= 165;
            }) >= 0.80;
        }
        if (!arrow){
            continue;
        }
        if (ret){
            return std::nullopt;
        }
        ret = c;
    }
    return ret;
}
//  The bar at the bottom, with what the icon does. (hint_bar() takes it for a light
//  floor when the partner stands on one.)
bool partner_bar(const ImageViewRGB32& frame){
    return share(frame, {0.250, 0.970, 0.550, 0.022}, [](const Shade& p){
        return p.least() >= 215;
    }) >= 0.90;
}
//  Partner Play and Secret Techniques, below a small white diamond.
constexpr double PARTNER_ROWS[] = {0.2856, 0.651};
bool partner_page(const ImageViewRGB32& frame){
    return partner_bar(frame)
        && share(frame, {0.9646, 0.0478, 0.008, 0.014}, [](const Shade& p){
            return p.least() >= 185 && p.most() - p.least() <= 35;
        }) >= 0.60
        && share(frame, {0.9214, 0.2786, 0.008, 0.014}, [](const Shade& p){
            return p.b >= 185 && p.b - p.r >= 120 && p.b - p.g >= 70;
        }) >= 0.60
        && share(frame, {0.9457, 0.600, 0.008, 0.018}, [](const Shade& p){
            return p.r >= 190 && p.r - p.g >= 80 && p.r - p.b >= 55;
        }) >= 0.60;
}
//  Chop Down, Sky Dash, two with a lock on them, and Light Up.
constexpr double TECHNIQUE_ROWS[] = {0.1105, 0.293, 0.475, 0.660, 0.835};
bool technique_page(const ImageViewRGB32& frame){
    return partner_bar(frame)
        && share(frame, {0.925, 0.294, 0.012, 0.014}, [](const Shade& p){
            return p.b >= 170 && p.g >= 160 && p.b - p.r >= 40;
        }) >= 0.60
        && share(frame, {0.932, 0.822, 0.012, 0.016}, [](const Shade& p){
            return p.r >= 190 && p.g >= 160 && p.r - p.b >= 60;
        }) >= 0.60
        && share(frame, {0.932, 0.105, 0.014, 0.012}, [](const Shade& p){
            return p.g >= 140 && p.g - p.r >= 8 && p.g - p.b >= 5;
        }) >= 0.60;
}

//  The map: the sea around Kanto, the bay in it and the land south of it.
bool kanto_map(const ImageViewRGB32& frame){
    auto blue = [](const Shade& p){
        return p.b >= 180 && p.b - p.r >= 110 && p.b - p.g >= 35;
    };
    if (share(frame, {0.004, 0.400, 0.006, 0.200}, [](const Shade& p){
            return p.b >= 170 && p.r <= 70 && p.b - p.g >= 35;
        }) < 0.80
    ){
        return false;
    }
    //  The cursor can stand on one of them.
    int seen = 0;
    seen += share(frame, {0.270, 0.470, 0.020, 0.030}, blue) >= 0.80 ? 1 : 0;
    seen += share(frame, {0.054, 0.845, 0.012, 0.030}, blue) >= 0.80 ? 1 : 0;
    seen += share(frame, {0.325, 0.810, 0.012, 0.020}, [](const Shade& p){
        return p.g >= 125 && p.g - p.r >= 60 && p.g - p.b >= 40;
    }) >= 0.80 ? 1 : 0;
    return seen >= 2;
}
//  The cursor is four orange corners around a square.
std::optional<StoryMapSquare> map_cursor(const ImageViewRGB32& frame){
    constexpr double LEFT = 0.0141;
    constexpr double TOP = 0.;
    constexpr double WIDTH = 0.03125;
    constexpr double HEIGHT = 0.05556;
    std::optional<StoryMapSquare> ret;
    double best = 0.15;
    for (int row = 1; row <= 16; row++){
        for (int column = 1; column <= 17; column++){
            const double x = LEFT + WIDTH * column;
            const double y = TOP + HEIGHT * row;
            double least = 1;
            for (double left : {x - 0.0215, x + 0.0085}){
                for (double top : {y - 0.040, y + 0.016}){
                    least = std::min(least, share(frame, {left, top, 0.013, 0.024}, [](const Shade& p){
                        return p.r >= 185 && p.r - p.b >= 105 && p.r - p.g >= 45 && p.g >= 70;
                    }));
                }
            }
            if (least > best){
                best = least;
                ret = StoryMapSquare{.column = column, .row = row};
            }
        }
    }
    return ret;
}

//  "Go to Lavender Town using the Secret Technique Sky Dash?": a light band over
//  the whole width, with the two answers below each other in it.
std::optional<size_t> flight_question(const ImageViewRGB32& frame){
    auto light = [](const Shade& p){
        return p.least() >= 160;
    };
    if (share(frame, {0.010, 0.330, 0.980, 0.030}, light) < 0.90
        || share(frame, {0.010, 0.655, 0.980, 0.018}, light) < 0.90
        || share(frame, {0.010, 0.240, 0.980, 0.030}, light) >= 0.50
        || share(frame, {0.010, 0.720, 0.980, 0.030}, light) >= 0.50
    ){
        return std::nullopt;
    }
    std::optional<size_t> ret;
    for (size_t c = 0; c < 2; c++){
        //  Left of the words.
        const ImageFloatBox row{0.260, c == 0 ? 0.524 : 0.608, 0.160, 0.020};
        if (share(frame, row, is_white) >= 0.90){
            continue;
        }
        if (share(frame, row, [](const Shade& p){
                return p.r >= 200 && p.g >= 190 && p.r - p.b >= 60 && p.g - p.b >= 50;
            }) < 0.80 || ret
        ){
            return std::nullopt;
        }
        ret = c;
    }
    return ret;
}

constexpr double MENU_ICONS[] = {0.170, 0.334, 0.497, 0.661, 0.825};
//  The card with the money, at the top left of a Poke Mart. A dark blue clip holds
//  it.
bool money_card(const ImageViewRGB32& frame){
    return share(frame, {0.030, 0.056, 0.014, 0.022}, [](const Shade& p){
        return p.b >= 105 && p.b - p.r >= 70 && p.g <= 110;
    }) >= 0.60;
}
//  The list of a Poke Mart has nine rows. That of the cursor has the color of what
//  it sells, and the others are white.
struct ShopList{
    std::optional<size_t> cursor;
};
std::optional<ShopList> shop_list(const ImageViewRGB32& frame){
    constexpr size_t ROWS = 9;
    if (!money_card(frame)){
        return std::nullopt;
    }
    ShopList ret;
    for (size_t row = 0; row < ROWS; row++){
        //  Between the name and the price.
        const ImageFloatBox box{0.725, 0.057 + 0.1033 * (double)row, 0.035, 0.036};
        if (share(frame, box, is_white) >= 0.80){
            continue;
        }
        const double strong = share(frame, box, [](const Shade& p){
            return std::max({p.r, p.g, p.b}) - p.least() >= 90;
        });
        if (strong < 0.80 || ret.cursor){
            return std::nullopt;
        }
        ret.cursor = row;
    }
    return ret;
}
//  A light band from left to right, before the rest of the shop.
bool shop_amount(const ImageViewRGB32& frame){
    auto light = [](const Shade& p){ return p.least() >= 185; };
    return money_card(frame)
        && share(frame, {0.460, 0.375, 0.070, 0.240}, light) >= 0.90
        && share(frame, {0.460, 0.290, 0.070, 0.040}, light) < 0.20
        && share(frame, {0.460, 0.670, 0.070, 0.040}, light) < 0.20;
}

//  The pages of the bag: on the right its yellow side, and things in four columns
//  on paper.
constexpr double THING_COLUMNS[] = {0.1998, 0.3880, 0.5773, 0.7655};
constexpr double THING_ROWS[] = {0.1944, 0.3869, 0.5794, 0.7720};
bool bag_page(const ImageViewRGB32& frame){
    return share(frame, {0.965, 0.070, 0.025, 0.160}, [](const Shade& p){
            return p.r >= 195 && p.g >= 195 && p.r - p.b >= 60;
        }) >= 0.80
        && share(frame, {0.285, 0.130, 0.025, 0.290}, is_white) >= 0.95
        && share(frame, {0.480, 0.130, 0.018, 0.290}, is_white) >= 0.95
        && hint_bar(frame);
}
//  The arrow is left of the thing under the cursor.
std::optional<size_t> bag_cursor(const ImageViewRGB32& frame, size_t rows){
    std::optional<size_t> ret;
    for (size_t c = 0; c < rows * std::size(THING_COLUMNS); c++){
        const double x = THING_COLUMNS[c % std::size(THING_COLUMNS)];
        const double y = THING_ROWS[c / std::size(THING_COLUMNS)];
        if (share(frame, {x - 0.042, y - 0.026, 0.014, 0.054}, [](const Shade& p){ return p.least() < 185; }) < 0.10){
            continue;
        }
        if (ret){
            return std::nullopt;
        }
        ret = c;
    }
    return ret;
}
//  Below the things of a pocket is the party, on light blue and green. Below the
//  pockets themselves is the orange foot of the bag.
bool above_party(const ImageViewRGB32& frame){
    return share(frame, {0.006, 0.700, 0.020, 0.200}, [](const Shade& p){
        return p.least() >= 160 && p.b >= p.r;
    }) >= 0.90;
}
size_t count_things(const ImageViewRGB32& frame){
    size_t ret = 0;
    for (size_t c = 0; c < 2 * std::size(THING_COLUMNS); c++){
        const double x = THING_COLUMNS[c % std::size(THING_COLUMNS)];
        const double y = THING_ROWS[c / std::size(THING_COLUMNS)];
        if (share(frame, {x - 0.015, y - 0.030, 0.030, 0.060}, [](const Shade& p){ return p.least() < 160; }) >= 0.05){
            ret = c + 1;
        }
    }
    return ret;
}
//  A card for each Pokemon, yellow under the cursor.
constexpr double CARD_LEFT = 0.1170;
constexpr double CARD_STEP = 0.1538;
std::optional<size_t> party_cursor(const ImageViewRGB32& frame){
    for (size_t c = 0; c < 6; c++){
        if (share(frame, {CARD_LEFT + CARD_STEP * (double)c - 0.045, 0.614, 0.090, 0.018}, [](const Shade& p){
            return p.r >= 200 && p.g >= 200 && p.r - p.b >= 50;
        }) >= 0.85){
            return c;
        }
    }
    return std::nullopt;
}
//  The bar is green, yellow or red in a dark blue slot. It looks along its middle.
std::optional<double> party_hp(const ImageViewRGB32& frame, size_t card){
    const double middle = CARD_LEFT + CARD_STEP * (double)card;
    size_t most_slot = 0;
    size_t most_full = 0;
    for (double y : {0.861, 0.865, 0.869}){
        size_t slot = 0;
        size_t full = 0;
        const size_t row = std::min((size_t)(y * (double)frame.height()), frame.height() - 1);
        const size_t from = (size_t)((middle - 0.050) * (double)frame.width());
        const size_t to = std::min((size_t)((middle + 0.050) * (double)frame.width()), frame.width());
        for (size_t x = from; x < to; x++){
            const Color color(frame.pixel(x, row));
            const Shade p{color.red(), color.green(), color.blue()};
            slot += p.r < 90 && p.g < 115 && p.b >= 60 && p.b < 180 ? 1 : 0;
            full += p.most() >= 150 && p.b < 170 && p.most() - p.b >= 60 ? 1 : 0;
        }
        if (slot + full > most_slot + most_full){
            most_slot = slot;
            most_full = full;
        }
    }
    if ((double)(most_slot + most_full) < 0.050 * (double)frame.width()){
        return std::nullopt;
    }
    return (double)most_full / (double)(most_slot + most_full);
}
//  "Use this item", "Move this item" and "Cancel", on a light band from left to
//  right. The bag behind it is dark.
std::optional<size_t> item_cursor(const ImageViewRGB32& frame){
    auto light = [](const Shade& p){ return p.least() >= 160; };
    if (share(frame, {0.010, 0.200, 0.180, 0.300}, light) < 0.90
        || share(frame, {0.010, 0.060, 0.980, 0.050}, light) >= 0.50
        || share(frame, {0.010, 0.880, 0.980, 0.060}, light) >= 0.50
    ){
        return std::nullopt;
    }
    std::optional<size_t> ret;
    for (size_t c = 0; c < 3; c++){
        //  Left of the words.
        const ImageFloatBox row{0.260, 0.5975 + 0.0843 * (double)c, 0.120, 0.020};
        if (share(frame, row, is_white) >= 0.90){
            continue;
        }
        if (share(frame, row, [](const Shade& p){
                return p.r >= 200 && p.g >= 190 && p.r - p.b >= 60 && p.g - p.b >= 50;
            }) < 0.80 || ret
        ){
            return std::nullopt;
        }
        ret = c;
    }
    return ret;
}

bool main_menu(const ImageViewRGB32& frame){
    //  The purple tile to save is never gray. (On a light floor nothing tells the bar
    //  at the bottom from the floor.)
    return share(frame, {0.020, 0.965, 0.560, 0.029}, [](const Shade& p){
            return p.least() >= 222;
        }) >= 0.70
        && share(frame, {0.795, 0.605, 0.060, 0.110}, [](const Shade& p){
            return p.b > 110 && p.b - p.g > 45;
        }) >= 0.35;
}
//  The mean color of a small box.
Shade mean_color(const ImageViewRGB32& frame, const ImageFloatBox& box){
    Shade sum{0, 0, 0};
    int dots = 0;
    share(frame, box, [&](const Shade& p){
        sum = Shade{sum.r + p.r, sum.g + p.g, sum.b + p.b};
        dots++;
        return true;
    });
    return Shade{sum.r / dots, sum.g / dots, sum.b / dots};
}
//  An icon is a white drawing on its color. That of the cursor is a drawing in its
//  color on a light tile, so there the drawing is darker than the tile. What a new
//  game has not yet is a white drawing without a color. (Not the line under the
//  icon: that fades in and out.)
std::optional<size_t> menu_cursor(const ImageViewRGB32& frame){
    struct Icon{
        //  From the middle of the icon.
        double drawing_x, drawing_y;
        double tile_x, tile_y;
        //  Is the drawing red, orange, green, blue or purple?
        bool (*color)(const Shade& p);
    };
    static constexpr Icon ICONS[] = {
        {-0.024, 0.666, -0.040, 0.606, [](const Shade& p){ return p.r - std::max(p.g, p.b) >= 50; }},
        { 0.016, 0.684, -0.040, 0.606, [](const Shade& p){ return p.r >= p.g && p.g - p.b >= 30; }},
        { 0.028, 0.696, -0.040, 0.606, [](const Shade& p){ return p.g - std::max(p.r, p.b) >= 30; }},
        { 0.008, 0.696, -0.020, 0.672, [](const Shade& p){ return p.b >= p.g && p.g - p.r >= 50; }},
        {-0.024, 0.666, -0.032, 0.618, [](const Shade& p){ return p.b - std::max(p.r, p.g) >= 40; }},
    };
    std::optional<size_t> ret;
    for (size_t c = 0; c < 5; c++){
        const Icon& icon = ICONS[c];
        const Shade drawing = mean_color(frame, {MENU_ICONS[c] + icon.drawing_x, icon.drawing_y, 0.010, 0.016});
        const Shade tile = mean_color(frame, {MENU_ICONS[c] + icon.tile_x, icon.tile_y, 0.010, 0.016});
        if (tile.most() < 195 || tile.least() - drawing.least() < 40 || !icon.color(drawing)){
            continue;
        }
        if (ret){
            return std::nullopt;
        }
        ret = c;
    }
    if (ret){
        return ret;
    }
    //  The arrow left of the partner, above the icons.
    for (double x = 0.398; x < 0.431; x += 0.004){
        if (share(frame, {x, 0.391, 0.008, 0.018}, [](const Shade& p){
                return p.least() >= 165;
            }) >= 0.80
        ){
            return StoryScreen::THE_PARTNER;
        }
    }
    return std::nullopt;
}

//  The box at the top of the options, and of the page to choose a controller. It
//  goes over from green into lilac. (The gears around it turn.)
bool top_box(const ImageViewRGB32& frame){
    return share(frame, {0.300, 0.040, 0.250, 0.015}, [](const Shade& p){
            return p.g >= 200 && p.g - p.b >= 15 && p.g - p.r >= 10;
        }) >= 0.80
        && share(frame, {0.720, 0.150, 0.060, 0.020}, [](const Shade& p){
            return p.b >= 200 && p.b - p.g >= 12 && p.b - p.r >= 12;
        }) >= 0.80;
}
//  The options: eight white rows on a green page. That of the cursor is yellow.
struct OptionsPage{
    std::optional<size_t> cursor;
    //  "Would you like to make these changes?"
    bool asks = false;
};
std::optional<OptionsPage> options_page(const ImageViewRGB32& frame){
    auto yellow = [](const Shade& p){
        return p.r >= 200 && p.g >= 200 && p.g - p.b >= 60;
    };
    if (!top_box(frame)){
        return std::nullopt;
    }
    OptionsPage ret;
    size_t cursors = 0;
    for (size_t c = 0; c < 8; c++){
        //  Right of the words.
        const ImageFloatBox row{0.690, 0.252 + 0.0833 * (double)c, 0.050, 0.024};
        const double of_cursor = share(frame, row, yellow);
        if (of_cursor >= 0.90){
            ret.cursor = c;
            cursors++;
        }else if (of_cursor + share(frame, row, is_white) < 0.90){
            return std::nullopt;
        }
    }
    if (cursors != 1){
        ret.cursor = std::nullopt;
    }
    ret.asks = share(frame, {0.900, 0.325, 0.030, 0.020}, is_white) >= 0.90
        && share(frame, {0.900, 0.260, 0.030, 0.020}, [&](const Shade& p){ return is_white(p) || yellow(p); }) >= 0.90;
    return ret;
}

//  "Save your progress" and "Back to your adventure", below the card of the
//  player. The row of the cursor is yellow.
std::optional<size_t> save_cursor(const ImageViewRGB32& frame){
    if (share(frame, {0.340, 0.635, 0.350, 0.040}, is_white) < 0.90
        || share(frame, {0.400, 0.965, 0.450, 0.024}, is_white) < 0.90
        || share(frame, {0.300, 0.815, 0.400, 0.012}, is_white) >= 0.50
    ){
        return std::nullopt;
    }
    std::optional<size_t> ret;
    for (size_t c = 0; c < 2; c++){
        const double y = c == 0 ? 0.768 : 0.850;
        //  Beside the words.
        for (double x : {0.260, 0.620}){
            const ImageFloatBox row{x, y, 0.120, 0.026};
            if (share(frame, row, is_white) >= 0.90){
                continue;
            }
            if (share(frame, row, [](const Shade& p){
                    return p.r >= 200 && p.g >= 190 && p.r - p.b >= 60 && p.g - p.b >= 50;
                }) < 0.90
                || (ret && *ret != c)
            ){
                return std::nullopt;
            }
            ret = c;
        }
    }
    return ret;
}

bool keyboard(const ImageViewRGB32& frame){
    //  Its blue key for OK, on dark gray.
    return share(frame, {0.852, 0.745, 0.075, 0.110}, [](const Shade& p){
            return p.b >= 170 && p.g >= 120 && p.r <= 110;
        }) >= 0.60
        && share(frame, {0.060, 0.500, 0.700, 0.380}, [](const Shade& p){
            return p.most() < 110;
        }) >= 0.70;
}
//  The same, for a console with the white theme. The key for OK is gray there as
//  long as there is no text.
bool white_keyboard(const ImageViewRGB32& frame){
    auto gray = [](const Shade& p){
        return p.least() >= 190 && p.most() - p.least() <= 14;
    };
    return share(frame, {0.030, 0.445, 0.820, 0.014}, gray) >= 0.85
        && share(frame, {0.030, 0.460, 0.820, 0.420}, gray) >= 0.70
        && share(frame, {0.510, 0.840, 0.080, 0.036}, gray) >= 0.95
        && share(frame, {0.030, 0.350, 0.820, 0.060}, gray) <= 0.20;
}

//  Names on a white cloth with light blue squares, and the player on a small
//  world at the bottom right.
bool credits_roll(const ImageViewRGB32& frame){
    const ImageFloatBox names{0.010, 0.520, 0.330, 0.460};
    auto pale = [](const Shade& p){
        return p.r >= 170 && p.g >= 205 && p.b >= 220 && p.b >= p.g - 4 && p.g >= p.r - 4;
    };
    return share(frame, names, pale, 0.62) >= 0.62
        && share(frame, names, [&](const Shade& p){ return pale(p) && p.b - p.r >= 12; }, 0.45) >= 0.45;
}


}   //  namespace


const ImageFloatBox STORY_WILD_NAME_BOX{0.835, 0.040, 0.130, 0.062};


const char* name_of(StoryShows shows){
    switch (shows){
    case StoryShows::OTHER:         return "the world or a scene";
    case StoryShows::BLACK:         return "a black screen";
    case StoryShows::WHITE:         return "a white screen";
    case StoryShows::TEXT:          return "a text";
    case StoryShows::CHOICE:        return "a question";
    case StoryShows::BATTLE_MENU:   return "the menu of a battle";
    case StoryShows::MOVES:         return "the list of moves";
    case StoryShows::TARGETS:       return "the opponents to choose from";
    case StoryShows::CATCH_MENU:    return "a wild Pokemon";
    case StoryShows::BALL:          return "a ball in the hand";
    case StoryShows::LEARN:         return "a move to learn";
    case StoryShows::LESSON:        return "the moves of a teacher";
    case StoryShows::MAIN_MENU:     return "the menu";
    case StoryShows::SAVE_PAGE:     return "the page to save";
    case StoryShows::OPTIONS:       return "the options";
    case StoryShows::PARTNER:       return "the partner up close";
    case StoryShows::MAP:           return "the map";
    case StoryShows::FLIGHT:        return "where to fly to";
    case StoryShows::SHOP:          return "the list of a Poke Mart";
    case StoryShows::BAG:           return "the bag";
    case StoryShows::POCKET:        return "a pocket of the bag";
    case StoryShows::ITEM:          return "what to do with an item";
    case StoryShows::AMOUNT:        return "how many to buy";
    case StoryShows::PAGE:          return "a page of the menu";
    case StoryShows::KEYBOARD:      return "the keyboard";
    case StoryShows::LANGUAGES:     return "the languages of a new game";
    }
    return "?";
}

StoryScreen read_story_screen(const ImageViewRGB32& frame){
    StoryScreen ret;
    if (!frame){
        return ret;
    }
    ret.credits = credits_roll(frame);
    const ImageFloatBox all{0.01, 0.01, 0.98, 0.98};
    if (share(frame, all, is_black, 0.985) >= 0.985){
        ret.shows = StoryShows::BLACK;
    }else if (share(frame, all, [](const Shade& p){ return p.least() >= 215; }, 0.95) >= 0.95){
        ret.shows = StoryShows::WHITE;
    }else if (keyboard(frame) || white_keyboard(frame)){
        ret.shows = StoryShows::KEYBOARD;
    }else if (const std::optional<size_t> language = language_cursor(frame)){
        ret.shows = StoryShows::LANGUAGES;
        ret.cursor = language;
    }else if (const std::optional<OptionsPage> options = options_page(frame)){
        ret.shows = options->asks ? StoryShows::CHOICE : StoryShows::OPTIONS;
        ret.cursor = options->asks ? std::nullopt : options->cursor;
        ret.rows = 8;
    }else if (top_box(frame)){
        //  "Press a button on the controller you want to use."
        ret.shows = StoryShows::TEXT;
    }else if (const std::optional<size_t> answer = save_cursor(frame)){
        ret.shows = StoryShows::SAVE_PAGE;
        ret.cursor = answer;
        ret.rows = 2;
    }else if (kanto_map(frame)){
        ret.shows = StoryShows::MAP;
        ret.square = map_cursor(frame);
        //  The pink sign of a button, on the bar at the bottom.
        ret.can_fly = share(frame, {0.820, 0.966, 0.012, 0.018}, [](const Shade& p){
            return p.r >= 150 && p.r - p.g >= 45 && p.b >= p.g;
        }) >= 0.40;
    }else if (const std::optional<size_t> go = flight_question(frame)){
        ret.shows = StoryShows::FLIGHT;
        ret.cursor = go;
        ret.rows = 2;
    }else if (const std::optional<size_t> use = item_cursor(frame)){
        ret.shows = StoryShows::ITEM;
        ret.cursor = use;
        ret.rows = 3;
    }else if (partner_page(frame)){
        ret.shows = StoryShows::PARTNER;
        ret.cursor = partner_cursor(frame, PARTNER_ROWS, 2);
        ret.rows = 2;
    }else if (technique_page(frame)){
        ret.shows = StoryShows::PARTNER;
        ret.cursor = partner_cursor(frame, TECHNIQUE_ROWS, 5);
        ret.rows = 5;
    }else if (const std::optional<size_t> action = catch_cursor(frame); action && !battle_bar(frame)){
        ret.shows = StoryShows::CATCH_MENU;
        ret.cursor = action;
        ret.caught_before = caught_before(frame);
    }else if (ball_in_hand(frame)){
        ret.shows = StoryShows::BALL;
    }else if (battle_menu(frame)){
        ret.shows = StoryShows::BATTLE_MENU;
    }else if (second_battle_menu(frame)){
        ret.shows = StoryShows::BATTLE_MENU;
        ret.second = true;
    }else if (targets(frame)){
        ret.shows = StoryShows::TARGETS;
        ret.cursor = target_cursor(frame);
    }else if (const std::optional<size_t> move = move_cursor(frame);
        move && move_rows(frame, *move) >= std::max<size_t>(2, *move + 1)
    ){
        ret.shows = StoryShows::MOVES;
        ret.cursor = move;
        ret.rows = move_rows(frame, *move);
        ret.fighting = fighting_row(frame, ret.rows);
        ret.electric = electric_row(frame, ret.rows);
        ret.against_grass = against_grass_row(frame, ret.rows);
    }else if (const std::optional<size_t> row = lesson_cursor(frame)){
        ret.shows = StoryShows::LESSON;
        ret.cursor = row;
    }else if (learn_page(frame)){
        ret.shows = StoryShows::LEARN;
        ret.rows = 5;
        ret.fighting = learns_fighting(frame) ? std::optional<size_t>(4) : std::nullopt;
        ret.electric = learns_electric(frame) ? std::optional<size_t>(4) : std::nullopt;
        ret.against_grass = learns_against_grass(frame) ? std::optional<size_t>(4) : std::nullopt;
    }else if (const bool bar = battle_bar(frame); bar || middle_box(frame)){
        ret.shows = choice_box(frame) ? StoryShows::CHOICE : StoryShows::TEXT;
        if (ret.shows == StoryShows::CHOICE){
            ret.answers_below = answers_below(frame);
        }
        ret.battle = bar;
        ret.experience = !bar && experience_cards(frame);
    }else if (experience_of_catch(frame)){
        ret.shows = StoryShows::TEXT;
        ret.experience = true;
    }else if (bag_page(frame)){
        ret.shows = above_party(frame) ? StoryShows::POCKET : StoryShows::BAG;
        if (ret.shows == StoryShows::BAG){
            ret.cursor = bag_cursor(frame, 4);
        }else{
            ret.cursor = bag_cursor(frame, 2);
            ret.things = count_things(frame);
            ret.target = party_cursor(frame);
            for (size_t c = 0; c < ret.party.size(); c++){
                ret.party[c] = ret.target == c ? std::nullopt : party_hp(frame, c);
            }
        }
    }else if (const std::optional<size_t> icon = main_menu(frame) ? menu_cursor(frame) : std::nullopt){
        ret.shows = StoryShows::MAIN_MENU;
        ret.cursor = icon;
    }else if (const std::optional<ShopList> list = hint_bar(frame) ? shop_list(frame) : std::nullopt){
        ret.shows = StoryShows::SHOP;
        ret.cursor = list->cursor;
    }else if (hint_bar(frame) && shop_amount(frame)){
        ret.shows = StoryShows::AMOUNT;
    }else if (hint_bar(frame)){
        ret.shows = main_menu(frame) ? StoryShows::MAIN_MENU : StoryShows::PAGE;
    }else if (partner_play(frame)){
        ret.shows = StoryShows::PAGE;
    }
    return ret;
}


//  The panel of the opponent is teal, with a dark slot in it for the bar. The
//  bar is green, then yellow, then red.
std::optional<double> read_opponent_hp(const ImageViewRGB32& frame){
    constexpr double BAR_LEFT = 0.8135;
    constexpr double BAR_RIGHT = 0.9860;
    constexpr double BAR_Y = 0.0920;
    if (!frame){
        return std::nullopt;
    }
    auto teal = [](const Shade& p){
        return p.g >= 165 && p.b >= 80 && p.g - p.r >= 60;
    };
    if (share(frame, {0.8060, 0.070, 0.0045, 0.030}, teal) < 0.60
        || std::max(
            share(frame, {0.9868, 0.070, 0.0035, 0.030}, teal), share(frame, {0.9905, 0.060, 0.0045, 0.040}, teal)
        ) < 0.60
        || share(frame, {0.8200, 0.1005, 0.1600, 0.0050}, teal) < 0.60
    ){
        return std::nullopt;
    }
    constexpr size_t STEPS = 100;
    size_t full = 0;
    size_t in_a_row = 0;
    size_t strange = 0;
    for (size_t c = 0; c < STEPS; c++){
        const double x = BAR_LEFT + (BAR_RIGHT - BAR_LEFT) * ((double)c + 0.5) / (double)STEPS;
        const Color pixel(frame.pixel(
            (size_t)(x * (double)frame.width()), (size_t)(BAR_Y * (double)frame.height())
        ));
        const Shade p{pixel.red(), pixel.green(), pixel.blue()};
        const bool bright = p.most() >= 165;
        if (bright && p.b < 175 && in_a_row <= 3){
            full = c + 1;
            in_a_row = 0;
        }else{
            in_a_row++;
            strange += bright ? 1 : 0;
        }
    }
    //  The empty part of the bar is dark. A teal wall is not.
    if (strange > STEPS / 5){
        return std::nullopt;
    }
    return (double)full / (double)STEPS;
}


GroundPicture make_ground_picture(const ImageViewRGB32& frame){
    constexpr size_t DOTS = 5;
    GroundPicture ret;
    if (!frame){
        return ret;
    }
    std::array<size_t, GroundPicture::WIDTH * DOTS> columns;
    for (size_t c = 0; c < columns.size(); c++){
        columns[c] = c * frame.width() / columns.size();
    }
    for (size_t r = 0; r < GroundPicture::HEIGHT; r++){
        //  Red and blue in one number, side by side: 25 dots fit in its 16 bits.
        std::array<uint32_t, GroundPicture::WIDTH> red_blue{};
        std::array<uint32_t, GroundPicture::WIDTH> green{};
        for (size_t i = 0; i < DOTS; i++){
            const size_t y = (r * DOTS + i) * frame.height() / (GroundPicture::HEIGHT * DOTS);
            const uint32_t* row = (const uint32_t*)((const char*)frame.data() + y * frame.bytes_per_row());
            const size_t* column = columns.data();
            for (size_t c = 0; c < GroundPicture::WIDTH; c++){
                uint32_t rb = 0;
                uint32_t g = 0;
                for (size_t j = 0; j < DOTS; j++){
                    const uint32_t pixel = row[*column++];
                    rb += pixel & 0x00ff00ff;
                    g += pixel & 0x0000ff00;
                }
                red_blue[c] += rb;
                green[c] += g >> 8;
            }
        }
        for (size_t c = 0; c < GroundPicture::WIDTH; c++){
            const uint32_t sum = (red_blue[c] >> 16) * 77 + green[c] * 150 + (red_blue[c] & 0xffff) * 29;
            ret.brightness[r * GroundPicture::WIDTH + c] = (float)sum / (256.f * DOTS * DOTS);
        }
    }
    return ret;
}



}
}
}
