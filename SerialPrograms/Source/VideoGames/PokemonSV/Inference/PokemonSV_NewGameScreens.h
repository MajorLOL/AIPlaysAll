/*  New Game Screens
 *
 *  AIPlaysAll's own.
 *
 *  The screens of a new game, from the choice of the language to the enrollment
 *  form that the first cutscene starts with.
 *
 */

#ifndef PokemonAutomation_PokemonSV_NewGameScreens_H
#define PokemonAutomation_PokemonSV_NewGameScreens_H

#include <stddef.h>
#include <optional>
#include <string>
#include "CommonFramework/Language.h"

namespace PokemonAutomation{
    class ImageViewRGB32;
    class UnitTestDatabase;
namespace NintendoSwitch{
namespace PokemonSV{


constexpr size_t NEW_GAME_LANGUAGES = 9;
constexpr size_t NEW_GAME_LOOKS = 8;


enum class NewGameScreen{
    NONE,
    TITLE,              //  "PRESS (A) BUTTON".
    LANGUAGE_LIST,      //  "Which language will you play in?"
    LOOK_PICKER,        //  "Choose a look for yourself."
    NAME_KEYBOARD,      //  The keyboard of the console: "What is your name?"
    READY_MENU,         //  "Are you ready to start the game with these settings?"
    ENROLLMENT_FORM,    //  "Enrollment Application", waiting for A.
};

const char* new_game_screen_name(NewGameScreen screen);

NewGameScreen detect_new_game_screen(const ImageViewRGB32& screen);


//  The highlighted row of the list of languages, 0 to 8. Nothing on any other screen.
std::optional<size_t> read_language_list_cursor(const ImageViewRGB32& screen);

//  Where a language can be in the list: the language of the console comes first
//  (English if the game does not have it), the others follow in a fixed order.
//  So it is one of three rows. Nothing for a language that the game does not have.
struct LanguageListRows{
    size_t first = 0;
    size_t second = 0;
    size_t third = 0;
};
std::optional<LanguageListRows> language_list_rows(Language language);

//  True if "text", read in "language" from a row of the list, is the name of "language".
bool is_name_of_language(Language language, const std::string& text);

//  Reads a row of the list, and tells whether it is "language".
bool language_list_row_is(const ImageViewRGB32& screen, size_t row, Language language, std::string& text);


//  The highlighted portrait: 0 to 3 are the top row, 4 to 7 the bottom row.
//  Nothing on any other screen, and as long as no portrait is highlighted.
std::optional<size_t> read_look_picker_cursor(const ImageViewRGB32& screen);


//  The highlighted row of the last menu: 0 is "Ready!". Nothing on any other screen.
std::optional<size_t> read_ready_menu_cursor(const ImageViewRGB32& screen);

//  The name on the right of the last menu.
std::string read_ready_menu_name(const ImageViewRGB32& screen);

//  False if "read" cannot be "name": letters that look alike count as the same.
bool may_be_same_name(const std::string& name, const std::string& read);


//  The keyboard has the letters in the order of the console's language. It does
//  not say which one that is, but a name that was typed on the wrong one does.
enum class NameKeys{
    QWERTY,
    QWERTZ,
    AZERTY,
};

//  The keyboard that turns "name" into "read" when it is typed as on QWERTY.
//  Nothing if it was not that.
std::optional<NameKeys> find_other_keys(const std::string& name, const std::string& read);

//  On the keyboard: it has the bar above the keys that suggests words, as those for
//  Simplified and Traditional Chinese and Korean.
bool keyboard_suggests_words(const ImageViewRGB32& screen);

//  On the keyboard: no letters typed yet.
bool is_name_field_empty(const ImageViewRGB32& screen);


void add_tests_NewGameScreens(UnitTestDatabase& database);


}
}
}
#endif
