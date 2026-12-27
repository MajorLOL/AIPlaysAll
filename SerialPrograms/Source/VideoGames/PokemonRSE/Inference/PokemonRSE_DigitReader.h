/*  RSE Digit Reader
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Reads digits in the text font of Ruby, Sapphire and Emerald, the same in
 *  every language: the Trainer ID on the Trainer Card, and numbers whose place
 *  is known (the stats of the summary).
 *
 *  Every digit of that font is 6 pixels of the game wide. So the shapes of all
 *  digits together are laid over the picture, a half pixel at a time, and the
 *  best place counts. That also takes the few pixels of difference between one
 *  language, capture card or Game Box and another.
 *
 */

#ifndef PokemonAutomation_PokemonRSE_DigitReader_H
#define PokemonAutomation_PokemonRSE_DigitReader_H

#include <stdint.h>
#include <optional>
#include <string>

namespace PokemonAutomation{
    class Logger;
    class ImageViewRGB32;
    class UnitTestDatabase;
namespace NintendoSwitch{
namespace PokemonRSE{


enum class DigitFont{
    EMERALD,
    RUBY_SAPPHIRE,
};
enum class DigitColor{
    DARK,           //  Darker than what is behind them.
    LIGHT,
};

struct DigitsReading{
    //  As they stand there: "00123". Empty when no digits were found.
    std::string digits;
    //  How well the worst of them fits: 1 is perfect.
    double score = 0;
    //  The top left corner of the first digit (the top of the digit itself),
    //  in the pixels of the game (240 x 160).
    double x = 0;
    double y = 0;
};

//  "count" digits next to each other. The first one starts between these
//  places, in the pixels of the game. "screen" is the whole picture.
DigitsReading read_digits(
    const ImageViewRGB32& screen, DigitFont font, DigitColor color, size_t count,
    double min_x, double max_x, double min_y, double max_y
);

//  A number of 1 to "max_digits" digits, whose last digit ends at "right" and
//  whose top is at "top", each up to a pixel off. Nothing when it cannot be read.
std::optional<uint32_t> read_number(
    const ImageViewRGB32& screen, DigitFont font, DigitColor color, size_t max_digits,
    double right, double top
);

//  The five digits on the Trainer Card. Nothing when there are none, or no ID.
std::optional<uint16_t> read_trainer_id(Logger& logger, const ImageViewRGB32& screen, DigitFont font);


void add_tests_DigitReader(UnitTestDatabase& database);


}
}
}
#endif
