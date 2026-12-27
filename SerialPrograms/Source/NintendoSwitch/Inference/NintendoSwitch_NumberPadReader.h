/*  Number Pad Reader
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 *  The console's own keyboard with only the digits: the games ask for a link
 *  code with it. Its size and place are the same in every game.
 *
 */

#ifndef PokemonAutomation_NintendoSwitch_NumberPadReader_H
#define PokemonAutomation_NintendoSwitch_NumberPadReader_H

#include <optional>
#include <string>

namespace PokemonAutomation{
    class ImageViewRGB32;
namespace NintendoSwitch{


struct NumberPad{
    //  The key under the cursor, '0' to '9'. 0 when it is on no digit.
    char cursor = 0;

    bool operator==(const NumberPad&) const = default;
};

//  Nothing when the screen does not show the number pad.
std::optional<NumberPad> read_number_pad(const ImageViewRGB32& screen);

//  The digits that were typed. Empty when there are none, or when they are not
//  sure to be only digits.
std::string read_number_pad_text(const ImageViewRGB32& screen);

//  The digits of a line of text of the field. Nothing when it is another text,
//  such as the count of the digits ("8/8").
std::string number_pad_digits(const std::string& line);


}
}
#endif
