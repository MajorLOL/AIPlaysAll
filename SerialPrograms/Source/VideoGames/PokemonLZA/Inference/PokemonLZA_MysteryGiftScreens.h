/*  PokemonLZA - Mystery Gift screens
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 *  Which screen shows between the main menu and a Mystery Gift from the
 *  Internet. The places and colors are those of dayfine's GamePilot (MIT),
 *  measured on their own Switch.
 *
 */

#ifndef PokemonAutomation_PokemonLZA_MysteryGiftScreens_H
#define PokemonAutomation_PokemonLZA_MysteryGiftScreens_H

#include <cstddef>
#include <optional>
#include <string>
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "CommonFramework/Language.h"

namespace PokemonAutomation{

class Logger;

namespace NintendoSwitch{
namespace PokemonLZA{


//  Rows of the main menu once Link Play, the last one, is in it.
constexpr size_t MAIN_MENU_ROWS = 6;
constexpr size_t LINK_PLAY_ROW = 5;

//  Gifts that show at once.
constexpr size_t GIFT_LIST_ROWS = 6;

//  Rows of the Mystery Gift menu.
constexpr size_t GIFT_MENU_ROWS = 3;
constexpr size_t VIA_INTERNET_ROW = 0;
constexpr size_t WITH_CODE_ROW = 1;


struct GiftScreen{
    enum class Kind{
        UNKNOWN,
        MAIN_MENU,      //  `row` is selected.
        GIFT_MENU,      //  The Mystery Gift menu. `row` is selected.
        GIFT_LIST,      //  `row` is selected.
        GIFT_CARD,      //  A gift was received.
        NOTICE,         //  The game's white card: "received before", or any other message on it.
        TEXT_ONLY,      //  Only the text box.
        CODE_KEYBOARD,  //  The keyboard for a code.
    };
    //  The text box: a line to read on from, or a question and its answer.
    enum class Text{
        NONE,
        LINE,
        YES,
        NO,
    };

    Kind kind = Kind::UNKNOWN;
    Text text = Text::NONE;
    size_t row = 0;

    bool operator==(const GiftScreen&) const = default;
};

std::string to_string(const GiftScreen& screen);

GiftScreen read_gift_screen(const ImageViewRGB32& frame);

//  The row of the gift list that names a Vivillon, in the language of the game.
std::optional<size_t> find_vivillon_gift(Logger& logger, Language language, const ImageViewRGB32& frame);

//  How much a text is like Vivillon's name: the lower, the more. Nothing when
//  it is too little to call it that.
std::optional<double> likeness_to_vivillon(Language language, const std::string& text);

//  Whether a gift shows in `row` of the list.
bool gift_row_is_filled(const ImageViewRGB32& frame, size_t row);
size_t count_gift_rows(const ImageViewRGB32& frame);



} // namespace PokemonLZA
} // namespace NintendoSwitch
} // namespace PokemonAutomation
#endif
