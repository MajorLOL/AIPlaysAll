/*  Pokemon LGPE AutoStory: what is on the screen
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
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
//  pixels of a picture 1920 wide.
template <typename Test>
double share(const ImageViewRGB32& frame, const ImageFloatBox& box, Test test){
    constexpr double STEP_X = 1 / 480.;
    constexpr double STEP_Y = 1 / 270.;
    const size_t columns = std::max<size_t>(1, (size_t)(box.width / STEP_X));
    const size_t rows = std::max<size_t>(1, (size_t)(box.height / STEP_Y));
    size_t passed = 0;
    for (size_t r = 0; r < rows; r++){
        const double y = box.y + box.height * ((double)r + 0.5) / (double)rows;
        const size_t py = std::min((size_t)(y * (double)frame.height()), frame.height() - 1);
        for (size_t c = 0; c < columns; c++){
            const double x = box.x + box.width * ((double)c + 0.5) / (double)columns;
            const size_t px = std::min((size_t)(x * (double)frame.width()), frame.width() - 1);
            const Color pixel(frame.pixel(px, py));
            passed += test(Shade{pixel.red(), pixel.green(), pixel.blue()}) ? 1 : 0;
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
    const ImageFloatBox answer{0.868, 0.715, 0.070, 0.045};
    return share(frame, answer, is_white) >= 0.60
        && is_edge(frame, answer, {0.965, 0.690, 0.020, 0.070}, 12)
        && share(frame, {0.840, 0.600, 0.110, 0.170}, [](const Shade& p){
            return p.r >= 200 && p.g >= 190 && p.r - p.b >= 30 && p.g - p.b >= 20;
        }) >= 0.05;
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

//  The cursor of the moves is a white arrow left of its row.
constexpr double MOVE_TOP = 0.743;
constexpr double MOVE_STEP = 0.0705;
std::optional<size_t> move_cursor(const ImageViewRGB32& frame){
    std::optional<size_t> ret;
    for (size_t c = 0; c < 4; c++){
        const double y = MOVE_TOP + MOVE_STEP * (double)c;
        const bool arrow = share(frame, {0.7015, y - 0.013, 0.010, 0.026}, [](const Shade& p){
            return p.least() >= 185;
        }) >= 0.60;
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
//  Bars at the top right, the one under the cursor yellow with a white arrow
//  before it.
bool lesson(const ImageViewRGB32& frame){
    //  Over the bar with the hints, which hint_bar() does not see on a light floor.
    if (share(frame, {0.120, 0.970, 0.440, 0.022}, [](const Shade& p){
            return p.least() >= 222;
        }) < 0.85
    ){
        return false;
    }
    for (double y = 0.098; y < 0.45; y += 0.008){
        if (share(frame, {0.680, y - 0.012, 0.230, 0.024}, [](const Shade& p){
                return p.r >= 190 && p.g >= 185 && p.r - p.b >= 80 && p.g - p.b >= 80;
            }) >= 0.85
            && share(frame, {0.608, y - 0.006, 0.012, 0.012}, [](const Shade& p){
                return p.least() >= 185;
            }) >= 0.60
        ){
            return true;
        }
    }
    return false;
}

constexpr double CATCH_ROWS[] = {0.697, 0.780, 0.864, 0.947};
std::optional<size_t> catch_cursor(const ImageViewRGB32& frame){
    std::optional<size_t> ret;
    size_t ends = 0;
    for (size_t c = 0; c < 4; c++){
        const ImageFloatBox row{0.035, CATCH_ROWS[c] - 0.024, 0.150, 0.048};
        const double orange = share(frame, row, [](const Shade& p){
            return p.r >= 200 && p.r - p.b >= 60 && p.r - p.g >= 15 && p.g >= 120;
        });
        const double gray = share(frame, row, [](const Shade& p){
            return p.least() >= 130 && p.most() - p.least() <= 50;
        });
        if (orange >= 0.50 && !ret){
            ret = c;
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
    return share(frame, {0.010, 0.332, 0.980, 0.012}, is_white) >= 0.90
        && share(frame, {0.010, 0.655, 0.980, 0.010}, is_white) >= 0.70
        && share(frame, {0.010, 0.200, 0.980, 0.020}, is_white) < 0.50;
}

constexpr double MENU_ICONS[] = {0.170, 0.334, 0.497, 0.661, 0.825};
bool main_menu(const ImageViewRGB32& frame){
    //  The purple tile to save is never gray.
    return share(frame, {0.795, 0.605, 0.060, 0.110}, [](const Shade& p){
            return p.b > 110 && p.b - p.g > 45;
        }) >= 0.35;
}
std::optional<size_t> menu_cursor(const ImageViewRGB32& frame){
    std::optional<size_t> ret;
    for (size_t c = 0; c < 5; c++){
        const double orange = share(frame, {MENU_ICONS[c] - 0.045, 0.797, 0.090, 0.024}, [](const Shade& p){
            return p.r >= 170 && p.r - p.b >= 80 && p.r - p.g >= 20;
        });
        if (orange >= 0.15){
            if (ret){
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
    case StoryShows::LEARN:         return "a move to learn";
    case StoryShows::LESSON:        return "the moves of a teacher";
    case StoryShows::MAIN_MENU:     return "the menu";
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
    const ImageFloatBox all{0.01, 0.01, 0.98, 0.98};
    if (share(frame, all, is_black) >= 0.985){
        ret.shows = StoryShows::BLACK;
    }else if (share(frame, all, [](const Shade& p){ return p.least() >= 215; }) >= 0.95){
        ret.shows = StoryShows::WHITE;
    }else if (keyboard(frame) || white_keyboard(frame)){
        ret.shows = StoryShows::KEYBOARD;
    }else if (const std::optional<size_t> language = language_cursor(frame)){
        ret.shows = StoryShows::LANGUAGES;
        ret.cursor = language;
    }else if (const std::optional<size_t> action = catch_cursor(frame); action && !battle_bar(frame)){
        ret.shows = StoryShows::CATCH_MENU;
        ret.cursor = action;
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
    }else if (lesson(frame)){
        ret.shows = StoryShows::LESSON;
    }else if (learn_page(frame)){
        ret.shows = StoryShows::LEARN;
        ret.rows = 5;
        ret.fighting = learns_fighting(frame) ? std::optional<size_t>(4) : std::nullopt;
        ret.electric = learns_electric(frame) ? std::optional<size_t>(4) : std::nullopt;
    }else if (const bool bar = battle_bar(frame); bar || middle_box(frame)){
        ret.shows = choice_box(frame) ? StoryShows::CHOICE : StoryShows::TEXT;
        ret.battle = bar;
        ret.experience = !bar && experience_cards(frame);
    }else if (hint_bar(frame)){
        ret.shows = main_menu(frame) ? StoryShows::MAIN_MENU : StoryShows::PAGE;
        ret.cursor = ret.shows == StoryShows::MAIN_MENU ? menu_cursor(frame) : std::nullopt;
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
        || share(frame, {0.9905, 0.060, 0.0045, 0.040}, teal) < 0.60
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
    for (size_t r = 0; r < GroundPicture::HEIGHT; r++){
        for (size_t c = 0; c < GroundPicture::WIDTH; c++){
            int sum = 0;
            for (size_t i = 0; i < DOTS; i++){
                const size_t y = (r * DOTS + i) * frame.height() / (GroundPicture::HEIGHT * DOTS);
                for (size_t j = 0; j < DOTS; j++){
                    const size_t x = (c * DOTS + j) * frame.width() / (GroundPicture::WIDTH * DOTS);
                    const Color pixel(frame.pixel(x, y));
                    sum += pixel.red() * 77 + pixel.green() * 150 + pixel.blue() * 29;
                }
            }
            ret.brightness[r * GroundPicture::WIDTH + c] = (float)sum / (256.f * DOTS * DOTS);
        }
    }
    return ret;
}



}
}
}
