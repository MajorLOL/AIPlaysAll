/*  PokemonLZA - Name plate of the locked target
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 */

#include <algorithm>
#include <cstddef>
#include <optional>
#include "Common/Cpp/Color.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "PokemonLZA_CaughtMarkReader.h"
#include "PokemonLZA_LockTargetPlate.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{


namespace{

//  The plate keeps its size: bars were 105 to 115 of 1920 pixels wide.
constexpr double LEAST_BAR_WIDTH = 0.050;
constexpr double MOST_BAR_WIDTH = 0.064;

//  Boxes above the bar, in widths of the bar from its top left corner.
struct PlateBox{
    double left;
    double right;
    double top;
    double bottom;
};
//  "Lv. 12" and the name, in white.
constexpr PlateBox LEVEL{0.00, 0.45, 0.78, 0.53};
constexpr PlateBox NAME{0.00, 1.00, 0.44, 0.08};
//  Where the Poke Ball of a caught species is.
constexpr PlateBox BALL{0.60, 1.50, 0.85, 0.45};

struct Counts{
    size_t pixels = 0;
    size_t white = 0;
    size_t reddish = 0;

    double white_part() const{
        return pixels == 0 ? 0 : (double)white / (double)pixels;
    }
};

Counts count(const ImageViewRGB32& screen, const ImageFloatBox& bar, const PlateBox& box){
    const double width = (double)screen.width();
    const double height = (double)screen.height();
    const double side = bar.width * width;
    const double left = bar.x * width;
    const double top = bar.y * height;
    const auto column = [&](double part){
        return (size_t)std::clamp(left + part * side, 0.0, width);
    };
    const auto row = [&](double part){
        return (size_t)std::clamp(top - part * side, 0.0, height);
    };
    Counts counts;
    for (size_t y = row(box.top); y < row(box.bottom); y++){
        for (size_t x = column(box.left); x < column(box.right); x++){
            const Color pixel(screen.pixel(x, y));
            const int red = pixel.red();
            const int green = pixel.green();
            const int blue = pixel.blue();
            counts.pixels++;
            counts.white += red > 200 && green > 200 && blue > 200;
            //  Looser than the Poke Ball's own red, for a pale or dark picture.
            //  The orange of the gender mark has much more green than blue.
            counts.reddish += red > 120 && red > green + 45 && red > blue + 30 && blue * 5 / 4 + 10 >= green;
        }
    }
    return counts;
}

//  Text: some white, with the ground in between.
bool is_text(const Counts& counts){
    return counts.white_part() >= 0.05 && counts.white_part() <= 0.60;
}

} // namespace


LockTargetPlate read_lock_target_plate(const ImageViewRGB32& screen){
    LockTargetPlate plate;
    const std::optional<ImageFloatBox> bar = lock_target_plate_bar(screen);
    if (!bar || bar->width < LEAST_BAR_WIDTH || bar->width > MOST_BAR_WIDTH){
        return plate;
    }
    //  A plate at the edge of the screen misses its text or its mark.
    const double tall = bar->width * (double)screen.width() / (double)screen.height();
    if (bar->y < BALL.top * tall || bar->x + BALL.right * bar->width > 1){
        return plate;
    }
    if (!is_text(count(screen, *bar, LEVEL)) || !is_text(count(screen, *bar, NAME))){
        return plate;
    }

    plate.x = bar->x + bar->width / 2;
    plate.y = bar->y + bar->height / 2;
    if (lock_target_caught(screen) == true){
        plate.reading = PlateReading::CAUGHT;
        return plate;
    }
    const double scale = (double)screen.height() / 720;
    const bool some_red = (double)count(screen, *bar, BALL).reddish >= 6 * scale * scale;
    plate.reading = some_red ? PlateReading::UNSURE : PlateReading::NOT_CAUGHT;
    return plate;
}



} // namespace PokemonLZA
} // namespace NintendoSwitch
} // namespace PokemonAutomation
