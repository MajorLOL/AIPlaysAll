/*  PokemonLZA - Gift code keyboard
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 *  The keyboard of the console as Mystery Gift opens it for a code: 16 places in
 *  four groups, and keys that type nothing (I, O, Z and the signs). Those keys
 *  tell it from the other keyboards, and also how its letters are laid out.
 *
 *  Measured on a Switch (dayfine's GamePilot, MIT) and on a still of a Switch 2.
 *
 */

#ifndef PokemonAutomation_PokemonLZA_GiftCodeKeyboard_H
#define PokemonAutomation_PokemonLZA_GiftCodeKeyboard_H

#include <array>
#include <cstddef>
#include <optional>
#include <string_view>
#include <vector>
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "NintendoSwitch/Controllers/NintendoSwitch_ControllerButtons.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{


constexpr size_t GIFT_CODE_PLACES = 16;

//  Row 0 has the digits. Right of column 9 are signs and the wide keys; row 4 has
//  the space bar.
struct CodeKey{
    size_t row = 0;
    size_t col = 0;

    bool operator==(const CodeKey&) const = default;
};

struct CodeKeyboard{
    enum class Layout{
        QWERTY,
        QWERTZ,
        AZERTY,
    };
    Layout layout = Layout::QWERTY;
    //  Nothing when it cannot be read: the light keyboard of a Switch 2.
    std::optional<CodeKey> cursor = {};
    //  How many places of the code are filled. Nothing when they cannot be read.
    std::optional<size_t> typed = {};

    bool operator==(const CodeKeyboard&) const = default;
};

//  Nothing when it does not show.
std::optional<CodeKeyboard> read_code_keyboard(const ImageViewRGB32& frame);
//  The same question without reading its cursor and its field.
bool code_keyboard_shows(const ImageViewRGB32& frame);

//  The keys by row, with a '.' for one that types nothing.
constexpr size_t CODE_KEY_ROWS = 4;
constexpr size_t CODE_KEY_COLS = 10;
const std::array<std::string_view, CODE_KEY_ROWS>& code_keys(CodeKeyboard::Layout layout);

//  The key that types `ch`, a digit or a capital.
std::optional<CodeKey> find_code_key(CodeKeyboard::Layout layout, char ch);

//  The shortest way to `to`, a key that types, over no key that does not. From
//  where there is none: one step back to the keys, after which to look again.
std::vector<Button> code_key_path(CodeKeyboard::Layout layout, const CodeKey& from, const CodeKey& to);



} // namespace PokemonLZA
} // namespace NintendoSwitch
} // namespace PokemonAutomation
#endif
