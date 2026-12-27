/*  Den Stars Reader
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cmath>
#include "Common/Cpp/Color.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/ImageTools/ImageStats.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "VideoGames/PokemonSwSh/PokemonSwSh_CheckUnitTest.h"
#include "PokemonSwSh_DenStarsReader.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{

namespace{

//  The middle of the first star, and how far the next one is.
const double STAR_X = 0.0547;
const double STAR_Y = 0.0830;
const double STAR_PITCH = 0.0478;

double lowest(const FloatPixel& color){
    return std::min({color.r, color.g, color.b});
}
double highest(const FloatPixel& color){
    return std::max({color.r, color.g, color.b});
}

}


int read_den_stars(const ImageViewRGB32& screen){
    if (!screen){
        return 0;
    }

    int stars = 0;
    bool ended = false;
    for (int c = 0; c < 5; c++){
        const double x = STAR_X + STAR_PITCH * c;

        //  The middle of the star, and the background to the left and the right.
        const ImageStats star = image_stats(extract_box_reference(
            screen, ImageFloatBox(x - 0.0055, STAR_Y - 0.0100, 0.0110, 0.0200)
        ));
        const FloatPixel left = image_stats(extract_box_reference(
            screen, ImageFloatBox(x - 0.0274, STAR_Y + 0.0020, 0.0070, 0.0200)
        )).average;
        const FloatPixel right = image_stats(extract_box_reference(
            screen, ImageFloatBox(x + 0.0204, STAR_Y + 0.0020, 0.0070, 0.0200)
        )).average;

        //  The background is red or orange: it has little of at least one color.
        //  A star is white: it has a lot of all three.
        const double background = std::max(lowest(left), lowest(right));
        const bool is_star =
            star.stddev.sum() < 45 &&
            lowest(star.average) > 0.70 * highest(star.average) &&
            lowest(star.average) > background + 60;
        if (is_star){
            if (ended){
                return 0;   //  A hole in the row. This isn't a row of stars.
            }
            stars++;
            continue;
        }

        //  No star here: only background.
        if (star.stddev.sum() > 45 || lowest(star.average) > background + 30){
            return 0;
        }
        ended = true;
    }
    return stars;
}



const EnumDropdownDatabase<DenStarsFilter>& DenStarsFilter_Database(){
    static const EnumDropdownDatabase<DenStarsFilter> database({
        {DenStarsFilter::ANY,           "any",          "Any number of stars"},
        {DenStarsFilter::AT_LEAST_2,    "at-least-2",   "2 stars or more"},
        {DenStarsFilter::AT_LEAST_3,    "at-least-3",   "3 stars or more"},
        {DenStarsFilter::AT_LEAST_4,    "at-least-4",   "4 stars or more"},
        {DenStarsFilter::EXACTLY_1,     "exactly-1",    "Exactly 1 star"},
        {DenStarsFilter::EXACTLY_2,     "exactly-2",    "Exactly 2 stars"},
        {DenStarsFilter::EXACTLY_3,     "exactly-3",    "Exactly 3 stars"},
        {DenStarsFilter::EXACTLY_4,     "exactly-4",    "Exactly 4 stars"},
        {DenStarsFilter::EXACTLY_5,     "exactly-5",    "Exactly 5 stars"},
    });
    return database;
}
DenStarsFilterOption::DenStarsFilterOption()
    : EnumDropdownOption<DenStarsFilter>(
        "<b>Desired Stars:</b><br>"
        "Automatically stop at a raid with this many stars. Video output is required. "
        "With a Pokémon chosen above, both must be right.<br>"
        "The den never shows whether the Pokémon is shiny, so the program can't look for that.",
        DenStarsFilter_Database(),
        LockMode::LOCK_WHILE_RUNNING,
        DenStarsFilter::ANY
    )
{}

bool den_stars_match(DenStarsFilter filter, int stars){
    switch (filter){
    case DenStarsFilter::ANY:           return true;
    case DenStarsFilter::AT_LEAST_2:    return stars >= 2;
    case DenStarsFilter::AT_LEAST_3:    return stars >= 3;
    case DenStarsFilter::AT_LEAST_4:    return stars >= 4;
    case DenStarsFilter::EXACTLY_1:     return stars == 1;
    case DenStarsFilter::EXACTLY_2:     return stars == 2;
    case DenStarsFilter::EXACTLY_3:     return stars == 3;
    case DenStarsFilter::EXACTLY_4:     return stars == 4;
    case DenStarsFilter::EXACTLY_5:     return stars == 5;
    }
    return false;
}




namespace{

//  A drawn corner of the den's screen: the row of stars and the types below it.
//  "shown": which of the five stars are there.
ImageRGB32 draw_den(size_t width, size_t height, Color left, Color right, const std::vector<bool>& shown){
    ImageRGB32 image(width, height);
    const double PI = 3.14159265358979;
    const double radius = 0.0333 * (double)height;
    const double inner = 0.45 * radius;
    for (size_t y = 0; y < height; y++){
        for (size_t x = 0; x < width; x++){
            //  A slope from the one color to the other, as in the game.
            const double part = std::min(1.0, (double)x / (0.5 * (double)width));
            Color pixel(
                (uint8_t)(left.red()   + part * (right.red()   - left.red())),
                (uint8_t)(left.green() + part * (right.green() - left.green())),
                (uint8_t)(left.blue()  + part * (right.blue()  - left.blue()))
            );
            for (size_t c = 0; c < shown.size(); c++){
                if (!shown[c]){
                    continue;
                }
                const double dx = (double)x - (STAR_X + STAR_PITCH * (double)c) * (double)width;
                const double dy = (double)y - STAR_Y * (double)height;
                const double distance = std::sqrt(dx*dx + dy*dy);
                if (distance > radius){
                    continue;
                }
                //  Between a point (0) and a notch (1) of the star.
                double angle = std::fmod(std::atan2(dx, -dy) + 2*PI, 2*PI / 5) / (PI / 5);
                angle = angle > 1 ? 2 - angle : angle;
                const double edge = inner * radius * std::sin(PI / 5) / (
                    inner * std::sin(PI / 5 * (1 - angle)) + radius * std::sin(PI / 5 * angle)
                );
                if (distance <= edge){
                    pixel = Color(226, 229, 231);
                }
            }
            const double row = (double)y / (double)height;
            const double column = (double)x / (double)width;
            if (row > 0.155 && row < 0.196 && column > 0.030 && column < 0.134){
                pixel = Color(58, 72, 74);
            }
            image.pixel(x, y) = (uint32_t)pixel;
        }
    }
    return image;
}

//  What a capture card makes of it.
ImageRGB32 recolor(const ImageRGB32& image, double scale, int red, int green, int blue){
    ImageRGB32 ret(image.width(), image.height());
    auto fit = [](double value){
        return (uint8_t)std::max(0.0, std::min(255.0, value));
    };
    for (size_t y = 0; y < image.height(); y++){
        for (size_t x = 0; x < image.width(); x++){
            const Color pixel(image.pixel(x, y));
            ret.pixel(x, y) = (uint32_t)Color(
                fit(pixel.red()   * scale + red),
                fit(pixel.green() * scale + green),
                fit(pixel.blue()  * scale + blue)
            );
        }
    }
    return ret;
}

UnitTestResult test_den_stars_drawn(Logger&, CancellableScope&){
    struct Beam{
        const char* name;
        Color left;
        Color right;
    };
    //  The colors come from pictures of both kinds of den.
    const Beam BEAMS[] = {
        {"red beam",    Color(184, 17, 69),   Color(199, 52, 78)},
        {"purple beam", Color(172, 62, 8),    Color(214, 142, 16)},
    };
    struct Card{
        double scale; int red; int green; int blue;
    };
    const Card CARDS[] = {
        {1.0, 0, 0, 0}, {0.75, 0, 0, 0}, {0.75, 32, 32, 32}, {1.25, 0, 0, 0}, {1.0, 12, 0, -12}, {1.0, -14, 6, 10},
    };
    for (const Beam& beam : BEAMS){
        for (size_t height : {720, 1080}){
            for (int stars = 0; stars <= 5; stars++){
                std::vector<bool> shown;
                for (int c = 0; c < 5; c++){
                    shown.emplace_back(c < stars);
                }
                const ImageRGB32 image = draw_den(height * 16 / 9, height, beam.left, beam.right, shown);
                for (const Card& card : CARDS){
                    const int read = read_den_stars(recolor(image, card.scale, card.red, card.green, card.blue));
                    if (read != stars){
                        return std::string(beam.name) + ", " + std::to_string(stars) + " stars at scale "
                            + std::to_string(card.scale) + ": read " + std::to_string(read);
                    }
                }
            }
        }
    }
    return true;
}
UnitTestResult test_den_stars_unknown(Logger&, CancellableScope&){
    //  Not a row from the left, and screens without stars.
    const Color red(184, 17, 69);
    if (read_den_stars(draw_den(1920, 1080, red, red, {true, false, true, false, false})) != 0){
        return "A hole in the row was read as stars.";
    }
    if (read_den_stars(draw_den(1920, 1080, red, red, {false, true, true, false, false})) != 0){
        return "A row that does not start at the left was read as stars.";
    }
    ImageRGB32 plain(1920, 1080);
    for (Color color : {Color(255, 255, 255), Color(0, 0, 0), Color(120, 120, 120)}){
        plain.fill((uint32_t)color);
        if (read_den_stars(plain) != 0){
            return "A plain screen was read as stars.";
        }
    }
    return true;
}
UnitTestResult test_den_stars_filter(Logger&, CancellableScope&){
    const DenStarsFilter FILTERS[] = {
        DenStarsFilter::ANY,
        DenStarsFilter::AT_LEAST_2, DenStarsFilter::AT_LEAST_3, DenStarsFilter::AT_LEAST_4,
        DenStarsFilter::EXACTLY_1, DenStarsFilter::EXACTLY_2, DenStarsFilter::EXACTLY_3,
        DenStarsFilter::EXACTLY_4, DenStarsFilter::EXACTLY_5,
    };
    const std::string EXPECTED[] = {
        "11111", "01111", "00111", "00011", "10000", "01000", "00100", "00010", "00001",
    };
    for (size_t c = 0; c < 9; c++){
        std::string matches;
        for (int stars = 1; stars <= 5; stars++){
            matches += den_stars_match(FILTERS[c], stars) ? '1' : '0';
        }
        if (matches != EXPECTED[c]){
            return "Filter " + std::to_string(c) + ": " + matches;
        }
    }
    return true;
}

}


void add_tests_DenStarsReader(UnitTestDatabase& database){
    database.add<CheckUnitTest>("PokemonSwSh::DenStarsReader - Drawn stars", test_den_stars_drawn);
    database.add<CheckUnitTest>("PokemonSwSh::DenStarsReader - No stars", test_den_stars_unknown);
    database.add<CheckUnitTest>("PokemonSwSh::DenStarsReader - Filter", test_den_stars_filter);
}


}
}
}
