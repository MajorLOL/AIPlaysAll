/*  PokemonLZA - Gift code Tests
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 */

#ifndef PokemonAutomation_PokemonLZA_GiftCode_Tests_H
#define PokemonAutomation_PokemonLZA_GiftCode_Tests_H

#include <cstddef>
#include <string>
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "NintendoSwitch/Controllers/NintendoSwitch_ControllerButtons.h"
#include "VideoGames/PokemonLZA/Inference/PokemonLZA_GiftCodeKeyboard.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{


//  A keyboard for a code, drawn where the real ones have their keys.
struct MadeUpKeyboardOptions{
    bool switch2 = false;
    CodeKeyboard::Layout layout = CodeKeyboard::Layout::QWERTY;
    //  The light one of a Switch 2, whose cursor is not read.
    bool cursor_shows = true;
    //  Lines under the places.
    bool field_shows = true;
    CodeKey start = {0, 0};
    //  What was typed before.
    std::string text = {};
    //  This press does not arrive (from 1).
    size_t lost_press = 0;
    //  A character shows only after this many pictures.
    size_t slow_field = 0;
};

class MadeUpKeyboard{
public:
    explicit MadeUpKeyboard(const MadeUpKeyboardOptions& options);

    void press(Button button);
    ImageRGB32 frame();

    const std::string& text() const{ return m_text; }
    //  A press that the program should not make.
    const std::string& wrong_press() const{ return m_wrong_press; }

private:
    MadeUpKeyboardOptions m_options;
    std::string m_text;
    std::string m_shown;
    size_t m_until_shown = 0;
    CodeKey m_cursor;
    size_t m_presses = 0;
    std::string m_wrong_press;
};


void add_tests_GiftCode(UnitTestDatabase& database);



} // namespace PokemonLZA
} // namespace NintendoSwitch
} // namespace PokemonAutomation
#endif
