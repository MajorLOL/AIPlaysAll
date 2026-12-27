/*  PokemonLZA - Name plate of the locked target
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 */

#include <algorithm>
#include <cstddef>
#include <optional>
#include <memory>
#include "Common/Cpp/Color.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonTools/Images/BinaryImage_FilterRgb32.h"
#include "Kernels/Waterfill/Kernels_Waterfill_Session.h"
#include "PokemonLZA_LockTargetPlate.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{

using namespace Kernels::Waterfill;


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


//  The HP bar, about (45, 198, 115), 106 x 21 pixels at 1080p. Capture cards
//  change its green: a Mac Mirabox makes it greener and its edge thicker, a
//  MYPIN darker (green about 173). Grass (68, 160, 80) has less blue.
std::optional<ImageFloatBox> find_bar(const ImageViewRGB32& screen){
    if (screen.width() == 0 || screen.height() == 0){
        return std::nullopt;
    }
    const double scale = (double)screen.height() / 1080;
    const ImageViewRGB32 upper = extract_box_reference(screen, ImageFloatBox(0, 0, 1, 0.68));
    PackedBinaryMatrix matrix = compress_rgb32_to_binary_range(
        upper,
        /*min_red=*/0, /*max_red=*/90,
        /*min_green=*/160, /*max_green=*/255,
        /*min_blue=*/90, /*max_blue=*/145
    );
    //  The waterfill clears what it finds: count the rows in a copy.
    const PackedBinaryMatrix green = matrix.copy();
    std::unique_ptr<WaterfillSession> session = make_WaterfillSession(matrix);
    std::unique_ptr<WaterfillIterator> iter = session->make_iterator((size_t)(150 * scale * scale));
    std::optional<ImageFloatBox> best;
    size_t best_width = 0;
    WaterfillObject object;
    while (iter->find_next(object, false)){
        const size_t width = object.width();
        if ((double)width < 80 * scale){
            continue;
        }
        //  Only the rows that are mostly green: a blurred edge of a row or two
        //  must not make the bar look too tall.
        size_t top = 0;
        size_t rows = 0;
        for (size_t y = object.min_y; y < object.max_y; y++){
            size_t in_row = 0;
            for (size_t x = object.min_x; x < object.max_x; x++){
                in_row += green.get(x, y);
            }
            if (in_row * 2 >= width){
                top = rows == 0 ? y : top;
                rows++;
            }
        }
        //  Flat, but not a thin line: the bar of a menu or the map is 3 pixels high.
        const bool flat = rows >= 1 && (double)rows <= 24 * scale && width >= 4 * rows && width <= 12 * rows;
        if (!flat || object.area * 2 < width * rows || width <= best_width){
            continue;
        }
        best_width = width;
        best = ImageFloatBox(
            (double)object.min_x / (double)screen.width(), (double)top / (double)screen.height(),
            (double)width / (double)screen.width(), (double)rows / (double)screen.height()
        );
    }
    return best;
}

//  The Poke Ball above the bar: pinkish red (blue about green, unlike the
//  orange gender mark next to it) over white.
bool has_ball(const ImageViewRGB32& screen, const ImageFloatBox& bar){
    const double width = (double)screen.width();
    const double height = (double)screen.height();
    const double side = bar.width * width;
    const size_t min_x = (size_t)std::clamp(bar.x * width + 0.6 * side, 0.0, width);
    const size_t max_x = (size_t)std::clamp(bar.x * width + 1.5 * side, 0.0, width);
    const size_t min_y = (size_t)std::clamp(bar.y * height - 0.85 * side, 0.0, height);
    const size_t max_y = (size_t)std::clamp(bar.y * height - 0.45 * side, 0.0, height);
    size_t red = 0;
    size_t white = 0;
    for (size_t y = min_y; y < max_y; y++){
        for (size_t x = min_x; x < max_x; x++){
            const Color pixel(screen.pixel(x, y));
            const int r = pixel.red();
            red += r > 190 && r > pixel.green() + 70 && r > pixel.blue() + 50 && pixel.blue() + 15 >= pixel.green();
            white += r > 215 && pixel.green() > 215 && pixel.blue() > 215;
        }
    }
    //  37 red and 42 white at 1280x720 on a caught Mareep.
    const double area_scale = (height / 720) * (height / 720);
    return (double)red >= 15 * area_scale && (double)white >= 15 * area_scale;
}

} // namespace


LockTargetPlate read_lock_target_plate(const ImageViewRGB32& screen){
    LockTargetPlate plate;
    const std::optional<ImageFloatBox> bar = find_bar(screen);
    if (!bar || bar->width < LEAST_BAR_WIDTH || bar->width > MOST_BAR_WIDTH){
        return plate;
    }
    //  A plate at the edge of the screen misses its text or its mark.
    const double tall = bar->width * (double)screen.width() / (double)screen.height();
    if (bar->y < BALL.top * tall || bar->x + BALL.right * bar->width > 1){
        return plate;
    }
    const Counts name = count(screen, *bar, NAME);
    if (!is_text(count(screen, *bar, LEVEL)) || !is_text(name)){
        return plate;
    }

    //  Red all over the name or the ball is a red part of the map, not a plate.
    const Counts ball = count(screen, *bar, BALL);
    if (name.reddish * 10 > name.pixels || ball.reddish * 5 > ball.pixels){
        return plate;
    }

    plate.x = bar->x + bar->width / 2;
    plate.y = bar->y + bar->height / 2;
    if (has_ball(screen, *bar)){
        plate.reading = PlateReading::CAUGHT;
        return plate;
    }
    const double scale = (double)screen.height() / 720;
    const bool some_red = (double)ball.reddish >= 6 * scale * scale;
    plate.reading = some_red ? PlateReading::UNSURE : PlateReading::NOT_CAUGHT;
    return plate;
}



} // namespace PokemonLZA
} // namespace NintendoSwitch
} // namespace PokemonAutomation
