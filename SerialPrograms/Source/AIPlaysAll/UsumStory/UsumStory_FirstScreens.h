/*  AIPlaysAll Pokemon Ultra Sun and Ultra Moon: the screens before a new game begins
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The language, the photo of the player and the name. Each is a part of the game with a
 *  name of its own ("LangSelect", "HeroSelect", "StrInput"). On a real 2DS the last two are
 *  loaded together, and stay until the name is done: there the keyboard itself has to tell
 *  which one is up.
 *
 *  Where the cursor is in the memory comes from a run on a real 2DS (the language and the
 *  photo). When it is not there the program presses the D-pad there and back and looks which
 *  number goes along. It only presses A when that number is where it should be. The
 *  letters of the name are read back one by one: the keys can be at other places in
 *  another language. Where things are (version 1.2) is from Solstice (the classes),
 *  usum-onescreen (the keyboard, the language) and PKHeX (the save); where the key for
 *  "done" is also from 3DSRNGTool, which uses it for the name of the player on real 3DSes.
 *
 *  Experimental: on a real 2DS (Ultra Sun 1.2) it chose the language and the photo. The name
 *  was not typed there yet.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_UsumStory_FirstScreens_H
#define PokemonAutomation_AIPlaysAll_UsumStory_FirstScreens_H

#include <functional>
#include <optional>
#include <string>
#include <vector>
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
    //  first; true: B, and it is given up. "past": asked there too, with how often A was pressed;
    //  true: the game is past this screen, also when this part of it is still loaded.
    bool go_on_until_gone(
        const char* module, const std::function<bool()>& wrong, const std::function<bool(int)>& past = nullptr, int most = 14
    );
    //  Is a keyboard open that was found before? Two readings each.
    bool known_keyboard_is_open();
    //  Looks for an open keyboard: the 3DS searches the part of its memory where it should be,
    //  about a second on a real 2DS. "thoroughly": all of it, about 15 seconds.
    bool find_keyboard(bool thoroughly);
    //  The photo was chosen: what comes now is the keyboard, or the question after it.
    void photo_is_done();

private:
    UsumRng::Console& m_console;
    World& m_world;
    //  The object with the text of the open keyboard. 0: not found.
    uint32_t m_keyboard = 0;
    //  All of those that were seen, also closed ones, and where the last one was.
    std::vector<uint32_t> m_keyboards;
    uint32_t m_keyboard_near = 0;
    //  Since when the part of the game for the keyboard is loaded (-1: it is not), and when
    //  and how often it was looked for.
    double m_keyboard_since = -1;
    double m_keyboard_looked = -1;
    int m_keyboard_searches = 0;
    bool m_keyboard_done = false;
    //  The part of the game with the photos is still loaded, but it is past them.
    bool m_photo_done = false;
    Screen m_by_hand = Screen::NONE;
};


void add_tests_FirstScreens(UnitTestDatabase& database);


}
}
}
#endif
