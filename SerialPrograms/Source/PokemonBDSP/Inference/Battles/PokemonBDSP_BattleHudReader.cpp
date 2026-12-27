/*  Battle HUD Reader
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 *  Ported in part from dayfine/GamePilot (MIT), battle_hud.ml and battle_detector.ml.
 *
 */

#include <algorithm>
#include "CommonFramework/ImageTools/ImageStats.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "CommonFramework/VideoPipeline/VideoOverlayScopes.h"
#include "CommonTools/Images/SolidColorTest.h"
#include "PokemonBDSP_BattleHudReader.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{


ImageFloatBox opponent_hp_box(){
    return {0.767, 0.115, 0.199, 0.013};
}
ImageFloatBox own_hp_box(){
    return {0.046, 0.882, 0.199, 0.013};
}
ImageFloatBox opponent_name_box(){
    return {0.740, 0.066, 0.148, 0.042};
}

//  Parts of the plates that are white whatever is on them.
static ImageFloatBox opponent_plate_box(){
    return {0.745, 0.1370, 0.210, 0.006};   //  Below the bar.
}
static ImageFloatBox own_plate_box(){
    return {0.112, 0.9150, 0.130, 0.012};   //  Right of the HP in numbers.
}

//  The dark line above the bar. It tells an empty bar from a white screen, or from another white panel there.
static ImageFloatBox opponent_line_box(){
    return {0.775, 0.1085, 0.185, 0.0065};
}
static ImageFloatBox own_line_box(){
    return {0.055, 0.8755, 0.185, 0.0065};
}

const int MENU_ROWS = 4;
const double MENU_PITCH = 0.1075;

static ImageFloatBox menu_button_box(int row){
    return {0.817, 0.585 + row * MENU_PITCH, 0.150, 0.070};
}
static ImageFloatBox menu_cursor_box(int row, bool left){
    const double y = 0.575 + row * 0.109;
    return left
        ? ImageFloatBox{0.789, y, 0.017, 0.022}
        : ImageFloatBox{0.981, y, 0.013, 0.022};
}


double read_hp_bar(const ImageViewRGB32& bar){
    const size_t width = bar.width();
    const size_t height = bar.height();
    if (width == 0 || height == 0){
        return 0;
    }
    //  The upper and lower edge of the bar are shaded: look at the middle.
    const size_t top = height / 4;
    const size_t bottom = std::max(top + 1, height - height / 4);

    size_t filled = 0;
    for (size_t x = 0; x < width; x++){
        uint64_t red = 0;
        uint64_t green = 0;
        uint64_t blue = 0;
        for (size_t y = top; y < bottom; y++){
            const Color pixel(bar.pixel(x, y));
            red += pixel.red();
            green += pixel.green();
            blue += pixel.blue();
        }
        const double pixels = (double)(bottom - top);
        const double brightest = (double)std::max({red, green, blue}) / pixels;
        const double darkest = (double)std::min({red, green, blue}) / pixels;
        filled += brightest >= 90 && brightest - darkest >= 35;
    }
    return (double)filled / (double)width;
}

static bool has_dark_line(const ImageViewRGB32& area){
    for (size_t y = 0; y < area.height(); y++){
        size_t dark = 0;
        for (size_t x = 0; x < area.width(); x++){
            const Color pixel(area.pixel(x, y));
            dark += pixel.red() + pixel.green() + pixel.blue() < 240;
        }
        if (dark * 10 > area.width() * 9){
            return true;
        }
    }
    return false;
}

BattleHud read_battle_hud(const ImageViewRGB32& screen){
    BattleHud ret;
    if (is_white(extract_box_reference(screen, opponent_plate_box()), 600, 25)
        && has_dark_line(extract_box_reference(screen, opponent_line_box()))
    ){
        ret.opponent = read_hp_bar(extract_box_reference(screen, opponent_hp_box()));
    }
    if (is_white(extract_box_reference(screen, own_plate_box()), 600, 25)
        && has_dark_line(extract_box_reference(screen, own_line_box()))
    ){
        ret.own = read_hp_bar(extract_box_reference(screen, own_hp_box()));
    }
    return ret;
}


bool is_same_name(const ImageViewRGB32& name0, const ImageViewRGB32& name1){
    if (name0.width() != name1.width() || name0.height() != name1.height() || name0.width() == 0){
        return false;
    }
    size_t both = 0;
    size_t either = 0;
    for (size_t y = 0; y < name0.height(); y++){
        for (size_t x = 0; x < name0.width(); x++){
            const Color pixel0(name0.pixel(x, y));
            const Color pixel1(name1.pixel(x, y));
            const bool dark0 = pixel0.red() + pixel0.green() + pixel0.blue() < 300;
            const bool dark1 = pixel1.red() + pixel1.green() + pixel1.blue() < 300;
            both += dark0 && dark1;
            either += dark0 || dark1;
        }
    }
    return either > 0 && (double)both >= 0.6 * (double)either;
}


double cursor_orange(const ImageViewRGB32& area){
    const size_t total = area.width() * area.height();
    if (total == 0){
        return 0;
    }
    size_t orange = 0;
    for (size_t y = 0; y < area.height(); y++){
        for (size_t x = 0; x < area.width(); x++){
            const Color pixel(area.pixel(x, y));
            const int red = pixel.red();
            const int green = pixel.green();
            const int blue = pixel.blue();
            orange += red - blue > 150 && green - blue > 40 && red - green > 70;
        }
    }
    return (double)orange / (double)total;
}

static bool is_button(const ImageViewRGB32& screen, int row, const FloatPixel& color, double max_distance){
    const ImageStats stats = image_stats(extract_box_reference(screen, menu_button_box(row)));
    const double stddev = stats.stddev.sum();
    const double sum = stats.average.sum();
    if (stddev < 30 || stddev > 150 || sum <= 0){
        return false;
    }
    return euclidean_distance(stats.average / sum, color) <= max_distance;
}

std::optional<int> read_battle_menu_row(const ImageViewRGB32& screen){
    if (!is_button(screen, 0, {0.541961, 0.231317, 0.226722}, 0.18)){
        return std::nullopt;
    }
    if (!is_button(screen, 1, {0.255944, 0.582771, 0.161285}, 0.18) &&
        !is_button(screen, 3, {0.250977, 0.269868, 0.479155}, 0.18)
    ){
        return std::nullopt;
    }

    //  Both sides: while the menu slides in, the right corners show before the left ones.
    std::optional<int> ret;
    for (int row = 0; row < MENU_ROWS; row++){
        if (cursor_orange(extract_box_reference(screen, menu_cursor_box(row, true))) < CURSOR_ORANGE_NEEDED ||
            cursor_orange(extract_box_reference(screen, menu_cursor_box(row, false))) < CURSOR_ORANGE_NEEDED
        ){
            continue;
        }
        if (ret){
            return std::nullopt;
        }
        ret = row;
    }
    return ret;
}


void add_battle_hud_overlays(VideoOverlaySet& items, Color color){
    items.add(color, opponent_hp_box());
    items.add(color, own_hp_box());
    items.add(color, opponent_plate_box());
    items.add(color, own_plate_box());
    items.add(color, menu_button_box(0));
}



}
}
}
