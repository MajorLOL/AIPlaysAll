/*  AIPlaysAll Splatoon Raiders: what is on the screen
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdlib>
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "AIPlaysAll_SplatoonRaidersScreen.h"

namespace PokemonAutomation{
namespace AIPlaysAll{



namespace{

struct Colour{
    int r;
    int g;
    int b;

    explicit Colour(uint32_t argb)
        : r((int)((argb >> 16) & 0xff))
        , g((int)((argb >> 8) & 0xff))
        , b((int)(argb & 0xff))
    {}
    int brightest() const{ return std::max(r, std::max(g, b)); }
};

//  A part of the picture, as fractions of its width and height.
struct Part{
    double x;
    double y;
    double width;
    double height;
};

Colour colour_at(const ImageViewRGB32& image, double x, double y){
    const size_t px = std::min((size_t)(x * (double)image.width()), image.width() - 1);
    const size_t py = std::min((size_t)(y * (double)image.height()), image.height() - 1);
    return Colour(image.pixel(px, py));
}

//  How much of the part has the colour, 0 to 1: looked at in a grid of
//  points, so that the size of the picture does not matter.
template <typename Test>
double share(const ImageViewRGB32& image, const Part& part, Test&& test, int columns = 32, int rows = 12){
    int hits = 0;
    for (int row = 0; row < rows; row++){
        for (int column = 0; column < columns; column++){
            const double x = part.x + part.width * (column + 0.5) / columns;
            const double y = part.y + part.height * (row + 0.5) / rows;
            hits += test(colour_at(image, x, y)) ? 1 : 0;
        }
    }
    return (double)hits / (columns * rows);
}

//  "a" is at least "tenths" tenths of "b".
bool at_least(int a, int tenths, int b){
    return a * 10 >= b * tenths;
}

//  The colours of the screens. Mostly how the three parts compare, and only
//  wide limits on how bright they are: capture cards differ in that.

bool is_black(const Colour& c){ return c.brightest() <= 24; }
bool is_nearly_black(const Colour& c){ return c.brightest() <= 40; }
bool is_dark(const Colour& c){ return c.brightest() <= 62; }

//  The dark grey of the Switch's own screens.
bool is_switch_grey(const Colour& c){
    return c.r >= 28 && c.r <= 62 && std::abs(c.r - c.g) <= 12 && std::abs(c.b - c.g) <= 12;
}
//  The card with the difficulties, and the lines on it.
bool is_maroon(const Colour& c){
    return c.r >= 22 && c.r <= 95 && at_least(c.r, 17, c.g) && at_least(c.r, 17, c.b);
}
bool is_card_red(const Colour& c){
    return c.r >= 110 && at_least(c.r, 17, c.g) && at_least(c.r, 17, c.b);
}
//  The foot of the card with the picture of the den.
bool is_den_brown(const Colour& c){
    return c.r >= 65 && c.r <= 150 &&
        at_least(c.r, 12, c.g) && !at_least(c.r, 20, c.g) &&
        at_least(c.r, 13, c.b) && !at_least(c.r, 24, c.b);
}
//  The sea of the map and the panels of the menus.
bool is_teal(const Colour& c){
    return c.g >= 60 && at_least(c.g, 14, c.r) && at_least(c.b, 6, c.g) && c.b <= c.g + 15;
}
//  The panel of the results alone: darker than the sea, and less green.
bool is_panel_teal(const Colour& c){
    return c.r <= 75 && c.g >= 80 && c.g <= 145 && c.b >= 70 && at_least(c.b, 8, c.g) && c.b <= c.g + 25;
}
bool is_selected_orange(const Colour& c){
    return c.r >= 170 && at_least(c.r, 14, c.g) && at_least(c.r, 20, c.b);
}
bool is_khaki(const Colour& c){
    return c.r >= 110 && std::abs(c.r - c.g) <= 28 && !at_least(c.b, 9, c.r) && at_least(c.b, 4, c.r);
}
bool is_treasure_red(const Colour& c){
    return c.r >= 170 && at_least(c.r, 17, c.g) && at_least(c.r, 25, c.b);
}
bool is_health(const Colour& c){
    return c.g >= 140 && at_least(c.g, 14, c.r) && at_least(c.b, 4, c.g);
}
bool is_egg_red(const Colour& c){
    return c.r >= 180 && at_least(c.r, 13, c.g) && at_least(c.r, 16, c.b);
}
bool is_egg_orange(const Colour& c){
    return c.r >= 180 && c.g >= 95 && at_least(c.r, 16, c.b);
}
//  Yellow light, nearly white in its middle.
bool is_chest_light(const Colour& c){
    return c.r > 215 && c.g > 195 && c.b < 150 && c.r - c.b > 90 && c.g * 100 > c.r * 84;
}


bool shows_raid_card(const ImageViewRGB32& image){
    return share(image, {0.59, 0.205, 0.055, 0.06}, is_maroon) >= 0.65 &&
        share(image, {0.70, 0.325, 0.10, 0.02}, is_card_red) >= 0.7 &&
        share(image, {0.24, 0.675, 0.10, 0.02}, is_den_brown) >= 0.7;
}
bool shows_map(const ImageViewRGB32& image){
    //  Never with the card on it: A on the map opens the card, and A on the
    //  card starts a raid.
    return share(image, {0.24, 0.675, 0.10, 0.02}, is_den_brown) >= 0.8 &&
        share(image, {0.00, 0.800, 0.05, 0.03}, is_teal) >= 0.8 &&
        share(image, {0.70, 0.325, 0.10, 0.02}, is_card_red) < 0.4;
}
bool shows_ship_menu(const ImageViewRGB32& image){
    return share(image, {0.35, 0.875, 0.45, 0.02}, is_teal) >= 0.8 &&
        share(image, {0.40, 0.130, 0.05, 0.02}, is_teal) >= 0.8;
}
bool shows_what_you_got(const ImageViewRGB32& image){
    return share(image, {0.05, 0.905, 0.40, 0.03}, is_teal) >= 0.9 &&
        share(image, {0.46, 0.250, 0.10, 0.08}, is_teal) >= 0.9;
}
bool shows_loot(const ImageViewRGB32& image){
    return share(image, {0.02, 0.30, 0.08, 0.40}, is_khaki) >= 0.9 &&
        share(image, {0.90, 0.30, 0.08, 0.40}, is_khaki) >= 0.9 &&
        share(image, {0.05, 0.90, 0.25, 0.05}, is_khaki) >= 0.9;
}
bool shows_treasure(const ImageViewRGB32& image){
    return share(image, {0.02, 0.02, 0.96, 0.96}, is_treasure_red) >= 0.33 &&
        share(image, {0.02, 0.55, 0.10, 0.35}, is_treasure_red) >= 0.7;
}
bool shows_failed(const ImageViewRGB32& image){
    //  A dark band over the middle of a picture that is not dark.
    auto is_lit = [](const Colour& c){ return !is_dark(c); };
    return share(image, {0.00, 0.44, 1.00, 0.13}, is_dark) >= 0.8 &&
        share(image, {0.00, 0.44, 0.30, 0.13}, is_dark) >= 0.95 &&
        share(image, {0.20, 0.20, 0.60, 0.15}, is_lit) >= 0.8 &&
        share(image, {0.20, 0.65, 0.60, 0.15}, is_lit) >= 0.8;
}
bool shows_pairing(const ImageViewRGB32& image){
    return share(image, {0.02, 0.30, 0.10, 0.40}, is_switch_grey) >= 0.95 &&
        share(image, {0.88, 0.30, 0.10, 0.40}, is_switch_grey) >= 0.95;
}
bool shows_descent(const ImageViewRGB32& image){
    //  Daylight at the top, the ground black at both sides.
    auto is_daylight = [](const Colour& c){ return std::min(c.r, std::min(c.g, c.b)) >= 90; };
    return share(image, {0.00, 0.25, 0.10, 0.70}, is_nearly_black) >= 0.95 &&
        share(image, {0.90, 0.25, 0.10, 0.70}, is_nearly_black) >= 0.95 &&
        share(image, {0.33, 0.00, 0.24, 0.02}, is_daylight) >= 0.7;
}
bool shows_results(const ImageViewRGB32& image){
    return share(image, {0.500, 0.38, 0.420, 0.30}, is_panel_teal) >= 0.4 &&
        share(image, {0.497, 0.44, 0.011, 0.20}, is_panel_teal) >= 0.8 &&
        share(image, {0.520, 0.17, 0.380, 0.12}, is_dark) >= 0.3;
}

//  How full the bar of the Power Eggs is; nothing if there is no such bar.
std::optional<double> read_power_eggs(const ImageViewRGB32& image){
    //  The red egg in front of the bar.
    if (share(image, {0.3515, 0.053, 0.014, 0.018}, is_egg_red, 4, 4) < 0.8){
        return std::nullopt;
    }
    //  Above the little lines of the bar.
    const int POINTS = 60;
    int full = 0;
    int empty = 0;
    for (int point = 0; point < POINTS; point++){
        const Colour colour = colour_at(image, 0.385 + 0.293 * (point + 0.5) / POINTS, 0.0555);
        if (is_egg_orange(colour)){
            full++;
        }else if (colour.brightest() <= 70){
            empty++;
        }
    }
    if ((full + empty) * 10 < POINTS * 8){
        return std::nullopt;
    }
    return (double)full / POINTS;
}

}



const char* raiders_screen_name(RaidersScreen screen){
    switch (screen){
    case RaidersScreen::UNKNOWN:        return "a screen it does not know";
    case RaidersScreen::BLACK:          return "a black screen";
    case RaidersScreen::PAIRING:        return "the Switch asking for a controller";
    case RaidersScreen::SHIP_MENU:      return "the menu of the ship";
    case RaidersScreen::MAP:            return "the treasure map";
    case RaidersScreen::RAID_CARD:      return "\"Go on a raid here?\"";
    case RaidersScreen::DESCENT:        return "the way down";
    case RaidersScreen::RAID:           return "the raid";
    case RaidersScreen::PLAYER:         return "the player, on the ship or before the clock starts";
    case RaidersScreen::TREASURE:       return "the treasure chest, taken";
    case RaidersScreen::FAILED:         return "\"Raid failed\"";
    case RaidersScreen::RESULTS:        return "the results";
    case RaidersScreen::LOOT:           return "the loot of the chest";
    case RaidersScreen::WHAT_YOU_GOT:   return "\"What you got\"";
    }
    return "";
}

RaidersPicture read_raiders_screen(const ImageViewRGB32& image){
    RaidersPicture picture;
    if (!image){
        return picture;
    }
    auto found = [&](RaidersScreen screen){
        picture.screen = screen;
        return picture;
    };

    if (share(image, {0.02, 0.05, 0.96, 0.60}, is_black) >= 0.97){
        return found(RaidersScreen::BLACK);
    }
    if (shows_raid_card(image)){
        return found(RaidersScreen::RAID_CARD);
    }
    if (shows_map(image)){
        return found(RaidersScreen::MAP);
    }
    if (shows_ship_menu(image)){
        picture.treasure_map_selected =
            share(image, {0.10, 0.265, 0.03, 0.02}, is_selected_orange) >= 0.6;
        return found(RaidersScreen::SHIP_MENU);
    }
    if (shows_what_you_got(image)){
        return found(RaidersScreen::WHAT_YOU_GOT);
    }
    if (shows_loot(image)){
        return found(RaidersScreen::LOOT);
    }
    if (shows_treasure(image)){
        return found(RaidersScreen::TREASURE);
    }
    if (shows_failed(image)){
        return found(RaidersScreen::FAILED);
    }
    if (shows_pairing(image)){
        return found(RaidersScreen::PAIRING);
    }
    if (shows_descent(image)){
        return found(RaidersScreen::DESCENT);
    }
    if (const std::optional<double> eggs = read_power_eggs(image)){
        picture.eggs = *eggs;
        return found(RaidersScreen::RAID);
    }
    if (shows_results(image)){
        return found(RaidersScreen::RESULTS);
    }
    if (share(image, {0.057, 0.925, 0.03, 0.02}, is_health) >= 0.8){
        return found(RaidersScreen::PLAYER);
    }
    return picture;
}



std::optional<ChestLight> find_chest_light(const ImageViewRGB32& image){
    if (!image){
        return std::nullopt;
    }

    //  The points of light in each column of a grid of 320 by 180, without
    //  the sides (ink) and the top and bottom of the picture (the bars).
    constexpr int WIDTH = 320;
    constexpr int HEIGHT = 180;
    constexpr int LEFT = 38;
    constexpr int RIGHT = 281;
    constexpr int TOP = 45;
    constexpr int BOTTOM = 118;
    constexpr int HALF_WINDOW = 8;
    std::array<int, WIDTH> columns{};
    for (int y = TOP; y < BOTTOM; y++){
        for (int x = LEFT; x < RIGHT; x++){
            columns[(size_t)x] += is_chest_light(colour_at(image, (x + 0.5) / WIDTH, (y + 0.5) / HEIGHT)) ? 1 : 0;
        }
    }

    //  The chest is where most of it is together.
    int best = 0;
    int best_points = 0;
    for (int x = LEFT; x < RIGHT; x++){
        int points = 0;
        for (int c = std::max(x - HALF_WINDOW, LEFT); c <= std::min(x + HALF_WINDOW, RIGHT - 1); c++){
            points += columns[(size_t)c];
        }
        if (points > best_points){
            best = x;
            best_points = points;
        }
    }
    if (best_points < 10){
        return std::nullopt;
    }
    double sum = 0;
    for (int c = std::max(best - HALF_WINDOW, LEFT); c <= std::min(best + HALF_WINDOW, RIGHT - 1); c++){
        sum += (c + 0.5) * columns[(size_t)c];
    }
    return ChestLight{sum / best_points / WIDTH, (size_t)best_points};
}



bool PowerEggs::see(double eggs){
    if (m_full){
        return true;
    }
    m_most = std::max(m_most, eggs);
    //  Twice in a row: a flash over the bar hides it for a moment.
    m_empty = m_most >= 0.7 && eggs <= 0.04 ? m_empty + 1 : 0;
    m_full = m_empty >= 2;
    return m_full;
}



}
}
