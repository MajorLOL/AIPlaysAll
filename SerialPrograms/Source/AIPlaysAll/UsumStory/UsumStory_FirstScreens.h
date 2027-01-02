/*  AIPlaysAll Pokemon Ultra Sun and Ultra Moon: the screens before a new game begins
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The language, the photo of the player and the name. Each is a part of the game with a
 *  name of its own ("LangSelect", "HeroSelect", "StrInput"), which tells which one is up.
 *
 *  Nobody has seen yet where the cursor of these screens is in the memory. So the program
 *  presses the D-pad there and back and looks which number goes along, says in the log
 *  which one it was, and only presses A when that number is where it should be. The
 *  letters of the name are read back one by one: the keys can be at other places in
 *  another language. Where things are (version 1.2) is from Solstice (the classes),
 *  usum-onescreen (the keyboard, the language) and PKHeX (the save); where the key for
 *  "done" is also from 3DSRNGTool, which uses it for the name of the player on real 3DSes.
 *
 *  Experimental: not tried on a 3DS yet.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_UsumStory_FirstScreens_H
#define PokemonAutomation_AIPlaysAll_UsumStory_FirstScreens_H

#include <functional>
#include <optional>
#include <string>
#include "UsumStory_World.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace UsumStory{


//  The numbers that the game itself uses.
enum class Language{
    JAPANESE = 1,
    ENGLISH = 2,
    FRENCH = 3,
    ITALIAN = 4,
    GERMAN = 5,
    SPANISH = 7,
    KOREAN = 8,
    CHINESE_SIMPLIFIED = 9,
    CHINESE_TRADITIONAL = 10,
};
const char* language_name(Language language);

//  What is wrong with a name for the player, for the user. "": nothing. (Letters, digits,
//  the space and the signs of the English keyboard, in UTF-8.)
std::string problem_with_name(const std::string& name);

class FirstScreens{
public:
    FirstScreens(UsumRng::Console& console, World& world);

    enum class Screen{
        //  Something else: a film, a conversation, the world.
        NONE,
        LANGUAGE,
        PHOTO,
        KEYBOARD,
        //  "CONTINUE", "NEW GAME" and so on.
        TITLE_MENU,
    };
    Screen look();

    //  Each of these is for when its screen is up. True: the choice was made, and the screen
    //  is gone. False: that did not work; the log says why, and it can be tried again.
    //  They throw World::Gone.
    bool choose_language(Language language);
    //  0 to 7, in the order of the screen: from the left to the right, and then the next row.
    bool choose_photo(int photo);
    //  After it the game asks whether the name is right: that is a conversation (A is Yes).
    bool type_name(const std::string& name);

    //  After one of them said no: the program told the user to do this screen, because it is not
    //  sure and the choice cannot be changed later. Do not call it again then, but wait until
    //  look() says that another screen is up.
    bool left_to_the_user() const{ return m_by_hand != Screen::NONE; }

    //  The language that the game writes its texts in now. (The number in the memory is
    //  not that of "Language": Spanish is 6 there, and Korean 7.)
    std::optional<Language> language();
    //  Is this the name in the save? std::nullopt: there is none yet.
    std::optional<bool> name_in_save(const std::string& name);

private:
    Screen which_screen();
    //  Presses A until this part of the game is gone. "wrong": asked before each A after the
    //  first; true: B, and it is given up.
    bool go_on_until_gone(const char* module, const std::function<bool()>& wrong);
    //  "thoroughly": the 3DS searches its memory, which can take seconds.
    bool find_keyboard(bool thoroughly);

private:
    UsumRng::Console& m_console;
    World& m_world;
    //  The object with the text of the keyboard. 0: not found.
    uint32_t m_keyboard = 0;
    //  Since when the part of the game for the keyboard is loaded (-1: it is not), and when
    //  and how often it was looked for.
    double m_keyboard_since = -1;
    double m_keyboard_looked = -1;
    int m_keyboard_searches = 0;
    bool m_keyboard_done = false;
    Screen m_by_hand = Screen::NONE;
};


void add_tests_FirstScreens(UnitTestDatabase& database);


}
}
}
#endif
