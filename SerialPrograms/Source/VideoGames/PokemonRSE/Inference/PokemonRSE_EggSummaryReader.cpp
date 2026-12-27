/*  Egg Summary Reader
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cstdlib>
#include <string>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/Color.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "VideoGames/PokemonRSE/Inference/PokemonRSE_ShinyNumberDetector.h"
#include "VideoGames/PokemonRSE/PokemonRSE_Settings.h"
#include "PokemonRSE_EggSummaryReader.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonRSE{


namespace{


struct Rgb{
    int r;
    int g;
    int b;
    int low() const{ return std::min({r, g, b}); }
    int high() const{ return std::max({r, g, b}); }
};

//  How many pixels of a box of the game's picture are like that (0 to 1).
double part_of(
    const ImageViewRGB32& screen, double x, double y, double width, double height,
    bool (*like)(const Rgb& color)
){
    const ImageFloatBox box(x / 240, y / 160, width / 240, height / 160);
    const ImageViewRGB32 image = extract_box_reference(screen, GameSettings::instance().GAME_BOX.inner_to_outer(box));
    size_t count = 0;
    for (size_t r = 0; r < image.height(); r++){
        for (size_t c = 0; c < image.width(); c++){
            const uint32_t p = image.pixel(c, r);
            count += like(Rgb{(int)((p >> 16) & 0xff), (int)((p >> 8) & 0xff), (int)(p & 0xff)}) ? 1 : 0;
        }
    }
    return (double)count / (double)std::max<size_t>(1, image.width() * image.height());
}

bool light(const Rgb& c){ return c.low() >= 200; }
bool dark(const Rgb& c){ return c.high() <= 130; }
//  The panels, (156, 222, 164).
bool green(const Rgb& c){ return c.g >= 150 && c.g - c.r >= 35 && c.g - c.b >= 30; }
bool white(const Rgb& c){ return c.low() >= 200 && c.high() - c.low() <= 40; }
//  The number of a shiny, (238, 238, 172).
bool yellow(const Rgb& c){ return c.low() >= 90 && c.r >= 190 && c.r - c.b >= 40 && std::abs(c.r - c.g) <= 30; }


}   //  namespace



SummaryOf read_summary_of(const ImageViewRGB32& screen){
    //  The bar, the dot of this page, and the panel at the bottom left.
    if (part_of(screen, 160, 3, 70, 9, light) < 0.9 ||
        part_of(screen, 93, 6, 2, 2, white) < 0.7 ||
        part_of(screen, 82, 3, 8, 9, light) > 0.2 ||
        part_of(screen, 4, 146, 40, 11, green) < 0.7
    ){
        return SummaryOf::NOT_SHOWN;
    }
    int pages = 0;
    int empty = 0;
    for (double x : {109, 125, 141}){
        pages += part_of(screen, x, 6, 2, 2, dark) >= 0.7 ? 1 : 0;
        empty += part_of(screen, x, 6, 2, 2, light) >= 0.9 ? 1 : 0;
    }
    //  The right half of the line: the ability's name is short.
    const double box_green = part_of(screen, 170, 75, 64, 11, green);
    const double box_white = part_of(screen, 170, 75, 64, 11, white);
    if (pages == 3 && box_green >= 0.7){
        return SummaryOf::POKEMON;
    }
    if (empty == 3 && box_white >= 0.5 && box_green <= 0.1){
        return SummaryOf::EGG;
    }
    return SummaryOf::NOT_SHOWN;
}


SummaryNumber read_summary_number(const ImageViewRGB32& screen){
    const double in_white = part_of(screen, 7, 17, 31, 14, white);
    const double in_yellow = part_of(screen, 7, 17, 31, 14, yellow);
    //  Behind it the panel.
    if (part_of(screen, 7, 17, 31, 14, green) < 0.3){
        return SummaryNumber::UNCLEAR;
    }
    if (in_yellow >= 0.04 && in_white <= in_yellow / 4){
        return SummaryNumber::YELLOW;
    }
    if (in_white >= 0.04 && in_yellow <= in_white / 4){
        return SummaryNumber::WHITE;
    }
    return SummaryNumber::UNCLEAR;
}



//  ---------------------------------------------------------------- the tests

namespace{


//  The page, drawn from the places and colors above: no picture of the game.
class DrawnSummary{
public:
    DrawnSummary(bool egg)
        : m_image(240, 160)
    {
        m_image.fill(combine_rgb(0, 106, 98));
        //  The bar.
        rect(0, 0, 240, 16, combine_rgb(255, 230, 255));
        rect(0, 0, egg ? 101 : 149, 15, combine_rgb(213, 148, 246));
        rect(0, 0, 101, 15, combine_rgb(189, 106, 213));
        rect(92, 5, 5, 5, combine_rgb(255, 255, 255));
        if (!egg){
            for (size_t x : {108u, 124u, 140u}){
                rect(x, 5, 5, 5, combine_rgb(74, 65, 57));
            }
        }
        //  The left side.
        const uint32_t panel = combine_rgb(156, 222, 164);
        rect(0, 16, 80, 126, panel);
        rect(0, 145, 48, 14, panel);
        rect(48, 144, 31, 15, combine_rgb(246, 255, 255));
        for (size_t y = 32; y < 96; y++){
            rect(8, y, 64, 1, y % 2 == 0 ? combine_rgb(222, 230, 246) : combine_rgb(213, 213, 189));
        }
        //  The right side: three boxes, green above and white below.
        for (size_t y : {32u, 72u, 112u}){
            const bool all_white = y == 112 || (y == 72 && egg);
            rect(83, y + 1, 155, y == 112 ? 46 : 30, combine_rgb(246, 255, 255));
            if (!all_white){
                rect(83, y + 1, 155, 15, panel);
            }
            letters(88, y + 1, 9, combine_rgb(98, 98, 98), combine_rgb(213, 213, 205));
        }
        letters(8, 97, 8, combine_rgb(255, 255, 255), combine_rgb(98, 98, 98));
    }

    void rect(size_t x, size_t y, size_t width, size_t height, uint32_t color){
        for (size_t r = y; r < y + height; r++){
            for (size_t c = x; c < x + width; c++){
                m_image.pixel(c, r) = color;
            }
        }
    }
    //  Letters like an "E", 6 pixels apart.
    void letters(size_t x, size_t y, size_t count, uint32_t color, uint32_t shadow){
        for (size_t k = 0; k < count; k++, x += 6){
            for (size_t bar : {3u, 7u, 11u}){
                rect(x + 1, y + bar + 1, 5, 1, shadow);
                rect(x, y + bar, 5, 1, color);
            }
            rect(x + 1, y + 3, 1, 10, shadow);
            rect(x, y + 3, 1, 9, color);
        }
    }
    void number(bool shiny){
        letters(
            8, 16, 5,
            shiny ? combine_rgb(238, 238, 172) : combine_rgb(255, 255, 255),
            shiny ? combine_rgb(164, 164, 98) : combine_rgb(98, 98, 98)
        );
    }
    //  As the capture card shows it: the picture of the game in its box, a
    //  little darker or brighter.
    ImageRGB32 screen(size_t width, size_t height, int brighter) const{
        const ImageFloatBox box = GameSettings::instance().GAME_BOX.inner_to_outer({0, 0, 1, 1});
        ImageRGB32 out(width, height);
        for (size_t r = 0; r < height; r++){
            const double y = (((double)r + 0.5) / (double)height - box.y) / box.height * 160;
            for (size_t c = 0; c < width; c++){
                const double x = (((double)c + 0.5) / (double)width - box.x) / box.width * 240;
                if (x < 0 || x >= 240 || y < 0 || y >= 160){
                    out.pixel(c, r) = combine_rgb(0, 0, 0);
                    continue;
                }
                const uint32_t p = m_image.pixel((size_t)x, (size_t)y);
                const auto shade = [&](int bits){
                    return (uint32_t)std::clamp((int)((p >> bits) & 0xff) + brighter, 0, 255);
                };
                out.pixel(c, r) = 0xff000000u | (shade(16) << 16) | (shade(8) << 8) | shade(0);
            }
        }
        return out;
    }

private:
    ImageRGB32 m_image;
};


class Test_EggSummaryReader : public UnitTest{
public:
    Test_EggSummaryReader()
        : UnitTest("PokemonRSE::read_summary_of() - drawn screens")
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        std::string error;
        const auto check = [&](const std::string& what, const DrawnSummary& drawn, SummaryOf of, SummaryNumber number){
            for (size_t height : {480u, 720u, 1080u}){
                for (int brighter : {-10, 0, 10}){
                    const ImageRGB32 screen = drawn.screen(height * 16 / 9, height, brighter);
                    std::string wrong;
                    if (read_summary_of(screen) != of){
                        wrong = "not known as that";
                    }else if (read_summary_number(screen) != number){
                        wrong = "the color of the number is wrong";
                    }else if (number != SummaryNumber::UNCLEAR &&
                        ShinyNumberDetector(COLOR_RED).read(logger, screen) != (number == SummaryNumber::YELLOW)
                    ){
                        wrong = "ShinyNumberDetector does not agree";
                    }
                    if (!wrong.empty() && error.empty()){
                        error = what + " at " + std::to_string(height) + "p: " + wrong + ".";
                    }
                }
            }
        };

        DrawnSummary egg(true);
        check("an egg", egg, SummaryOf::EGG, SummaryNumber::UNCLEAR);
        DrawnSummary no_number(false);
        check("a Pokemon without a number", no_number, SummaryOf::POKEMON, SummaryNumber::UNCLEAR);
        for (bool shiny : {false, true}){
            DrawnSummary pokemon(false);
            pokemon.number(shiny);
            check(
                shiny ? "a shiny" : "a Pokemon", pokemon, SummaryOf::POKEMON,
                shiny ? SummaryNumber::YELLOW : SummaryNumber::WHITE
            );
            //  Its picture jumps up, in front of the number.
            DrawnSummary covered(false);
            covered.number(shiny);
            covered.rect(8, 17, 26, 40, combine_rgb(230, 200, 90));
            check("a Pokemon in front of its number", covered, SummaryOf::POKEMON, SummaryNumber::UNCLEAR);
        }

        //  Other screens.
        for (uint32_t color : {
            combine_rgb(0, 0, 0), combine_rgb(255, 255, 255), combine_rgb(156, 222, 164), combine_rgb(255, 230, 255),
        }){
            DrawnSummary other(false);
            other.rect(0, 0, 240, 160, color);
            check("a screen of one color", other, SummaryOf::NOT_SHOWN, SummaryNumber::UNCLEAR);
        }
        if (!error.empty()){
            return error;
        }
        return true;
    }
};


}   //  namespace


void add_tests_EggSummaryReader(UnitTestDatabase& database){
    database.add<Test_EggSummaryReader>();
}



}
}
}
