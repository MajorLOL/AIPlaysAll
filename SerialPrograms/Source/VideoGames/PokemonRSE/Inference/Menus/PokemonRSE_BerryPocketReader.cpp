/*  Berry Pocket Reader
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <array>
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "Pokemon/Inference/Pokemon_BerryNameReader.h"
#include "VideoGames/PokemonRSE/PokemonRSE_Settings.h"
#include "PokemonRSE_BerryPocketReader.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonRSE{


namespace{


//  A box of the GBA picture (240 x 160).
ImageViewRGB32 gba_part(const ImageViewRGB32& frame, double x, double y, double width, double height){
    const ImageFloatBox box(x / 240, y / 160, width / 240, height / 160);
    return extract_box_reference(frame, GameSettings::instance().GAME_BOX.inner_to_outer(box));
}
template <typename Kind>
double part_of(const ImageViewRGB32& image, const Kind& kind){
    size_t count = 0;
    for (size_t y = 0; y < image.height(); y++){
        for (size_t x = 0; x < image.width(); x++){
            const uint32_t p = image.pixel(x, y);
            count += kind(
                static_cast<int>((p >> 16) & 0xff),
                static_cast<int>((p >> 8) & 0xff),
                static_cast<int>(p & 0xff)
            ) ? 1 : 0;
        }
    }
    return static_cast<double>(count) / static_cast<double>(std::max<size_t>(image.width() * image.height(), 1));
}

//  The bar over the list is a lighter yellow in Emerald.
bool is_emerald(const ImageViewRGB32& frame){
    return part_of(gba_part(frame, 118, 7, 108, 6), [](int, int g, int){ return g >= 214; }) >= 0.5;
}

//  The red frame that Ruby and Sapphire have as the cursor, (255, 99, 90): one pixel wide.
bool is_red_frame(int r, int g, int b){
    return r >= 200 && g >= 44 && g <= 154 && b >= 35 && b <= 145 && r - g >= 90;
}


}   //  namespace


bool bag_list_shown(const ImageViewRGB32& frame){
    //  The bar over the list: (255, 230, 139) or (255, 197, 90). A scroll arrow may be on it.
    const double bar = part_of(gba_part(frame, 118, 7, 108, 6), [](int r, int g, int b){
        return r >= 200 && g >= 160 && r - b >= 65 && g - b >= 45 && r >= g;
    });
    //  The list itself is lighter. Its letters and their shadows take a third of it.
    const double paper = part_of(gba_part(frame, 112, 17, 120, 86), [](int r, int g, int b){
        return r >= 215 && g >= 190 && b >= 135 && r - b >= 25 && r >= g;
    });
    return bar >= 0.7 && paper >= 0.5;
}

int bag_list_cursor(const ImageViewRGB32& frame){
    //  Each game by its own cursor: the "No" and the letters of Ruby and Sapphire are as dark as Emerald's arrow, and in
    //  the same place.
    const bool emerald = is_emerald(frame);
    int best = -1;
    double most = 0;
    for (int row = 0; row < BAG_LIST_ROWS; row++){
        const double seen = emerald
            ? part_of(gba_part(frame, 112, 18 + 16 * row, 7, 12), [](int r, int g, int b){
                return std::max({r, g, b}) <= 125;
            })
            : part_of(gba_part(frame, 109, 18 + 16 * row, 6, 12), is_red_frame);
        if (seen >= 0.12 && seen > most){
            most = seen;
            best = row;
        }
    }
    return best;
}

std::string read_bag_berry(Logger& logger, Language language, const ImageViewRGB32& frame, int row){
    //  Without the number before the name, and without how many there are. The letters are dark in both, (74, 74, 74) in
    //  Ruby and Sapphire.
    const OCR::StringMatchResult result = Pokemon::BerryNameReader::instance().read_substring(
        logger, language,
        is_emerald(frame) ? gba_part(frame, 142, 16 + 16 * row, 66, 16) : gba_part(frame, 135, 16 + 16 * row, 72, 16),
        {{combine_rgb(0, 0, 0), combine_rgb(150, 150, 150)}}
    );
    return result.results.empty() ? std::string() : result.results.begin()->second.token;
}


namespace{


//  The digits as the games write them in the bag, one row after the other.
struct DigitShapes{
    int width;
    int height;
    //  From one digit to the next.
    int step;
    //  The last digit, in the first row of the list.
    int x;
    int y;
    std::array<const char*, 10> shapes;
};
const DigitShapes EMERALD_DIGITS = {
    4, 9, 5, 226, 20,
    {
        ".##." "#..#" "#..#" "#..#" "#..#" "#..#" "#..#" "#..#" ".##.",
        ".##." "..#." "..#." "..#." "..#." "..#." "..#." "..#." ".###",
        ".##." "#..#" "#..#" "...#" "...#" "..#." ".#.." "#..." "####",
        ".##." "#..#" "...#" "...#" ".##." "...#" "...#" "#..#" ".##.",
        "..##" ".#.#" "#..#" "#..#" "#..#" "#..#" "####" "...#" "...#",
        "####" "#..." "#..." "#..." "###." "...#" "...#" "...#" "###.",
        ".##." "#..#" "#..." "#..." "###." "#..#" "#..#" "#..#" ".##.",
        "####" "...#" "...#" "...#" "..#." "..#." "..#." ".#.." ".#..",
        ".##." "#..#" "#..#" "#..#" ".##." "#..#" "#..#" "#..#" ".##.",
        ".##." "#..#" "#..#" "#..#" ".###" "...#" "...#" "#..#" ".##.",
    }
};
const DigitShapes RUBY_SAPPHIRE_DIGITS = {
    5, 11, 6, 226, 18,
    {
        "..##." ".#..#" ".#..#" ".#..#" ".#..#" ".#..#" ".#..#" ".#..#" ".#..#" ".#..#" "..##.",
        ".##.." "..#.." "..#.." "..#.." "..#.." "..#.." "..#.." "..#.." "..#.." "..#.." ".###.",
        ".###." "#...#" "#...#" "#...#" "....#" "...#." "...#." "..#.." ".#..." "#...." "#####",
        ".###." "#...#" "#...#" "....#" "....#" "..##." "....#" "....#" "....#" "#...#" ".###.",
        "..##." ".#.#." ".#.#." "#..#." "#..#." "#..#." "#..#." "#..#." "#####" "...#." "...#.",
        "#####" "#...." "#...." "#...." "####." "....#" "....#" "....#" "....#" "#...#" ".###.",
        ".###." "#...#" "#...." "#...." "####." "#...#" "#...#" "#...#" "#...#" "#...#" ".###.",
        "#####" "....#" "....#" "....#" "....#" "...#." "...#." "..#.." "..#.." "..#.." "..#..",
        ".###." "#...#" "#...#" "#...#" "#...#" ".###." "#...#" "#...#" "#...#" "#...#" ".###.",
        ".###." "#...#" "#...#" "#...#" "#...#" ".####" "....#" "....#" "....#" "#...#" ".###.",
    }
};


}   //  namespace


int read_bag_quantity(const ImageViewRGB32& frame, int row){
    const DigitShapes& digits = is_emerald(frame) ? EMERALD_DIGITS : RUBY_SAPPHIRE_DIGITS;
    const ImageFloatBox& game = GameSettings::instance().GAME_BOX;
    const auto written = [&](double x, double y){
        const double px = (game.x + game.width * x / 240) * static_cast<double>(frame.width());
        const double py = (game.y + game.height * y / 160) * static_cast<double>(frame.height());
        const uint32_t p = frame.pixel(
            std::min(static_cast<size_t>(std::max(px, 0.)), frame.width() - 1),
            std::min(static_cast<size_t>(std::max(py, 0.)), frame.height() - 1)
        );
        return ((p >> 16) & 0xff) <= 150;
    };

    //  From the last digit to the first. At most a pixel from where they should be, and all of them the same.
    int best_number = -1;
    double best_score = 0;
    for (int shift = 0; shift < 25; shift++){
        const double shift_x = 0.5 * (shift % 5) - 1;
        const double shift_y = 0.5 * (shift / 5) - 1;
        int number = 0;
        int scale = 1;
        double score = 0;
        for (int place = 0; place < 3; place++, scale *= 10){
            int digit = -1;
            int most = digits.width * digits.height * 85 / 100;
            for (int c = 0; c < 10; c++){
                int same = 0;
                for (int k = 0; k < digits.width * digits.height; k++){
                    same += written(
                        digits.x - digits.step * place + k % digits.width + 0.5 + shift_x,
                        digits.y + 16 * row + k / digits.width + 0.5 + shift_y
                    ) == (digits.shapes[static_cast<size_t>(c)][k] == '#') ? 1 : 0;
                }
                if (same > most){
                    most = same;
                    digit = c;
                }
            }
            if (digit < 0){
                break;
            }
            number += digit * scale;
            score += most;
        }
        if (number > 0 && score > best_score){
            best_score = score;
            best_number = number;
        }
    }
    return best_number;
}


}
}
}
