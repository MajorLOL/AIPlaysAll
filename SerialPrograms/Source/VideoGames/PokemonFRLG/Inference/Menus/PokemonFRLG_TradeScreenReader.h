/*  Pokemon FRLG Trade Screen Reader
 *
 *  AIPlaysAll's own reader (experimental: written from the game's own
 *  layout, checked on drawn screens, not on a console yet).
 *
 *  The screen of a trade between two games (trade.c), in game pixels of the
 *  240 x 160 screen:
 *
 *    - Two blue panels, the player's on the left and the friend's on the
 *      right, 120 pixels further. An orange plate with the trainer's name
 *      stands on each.
 *    - A panel holds the party in two columns and three rows (slots 0 to 5,
 *      the friend's are 6 to 11): the icon and the level on a purple box,
 *      and the nickname under it, in white, centered in 64 pixels.
 *    - The cursor paints the place of the nickname orange. On CANCEL
 *      (slot 12) no nickname is painted.
 *    - Both picked one: each panel shows that Pokemon alone, with its moves in a
 *      grey box ("Is this trade okay?"), and YES/NO comes two seconds later.
 *    - Over all this: the menu SUMMARY / TRADE at the bottom right, YES/NO
 *      at the right, and a message in the middle.
 *
 *  Names are compared as the game draws them (NameLook), dot by dot. The two
 *  games draw the same nickname with the same dots, so this tells whether
 *  the friend on one console's screen is the other console, in every language and also
 *  for nicknames.
 *
 */

#ifndef PokemonAutomation_PokemonFRLG_TradeScreenReader_H
#define PokemonAutomation_PokemonFRLG_TradeScreenReader_H

#include <array>
#include <bitset>
#include <optional>
#include <string>
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/Language.h"

namespace PokemonAutomation{

class ImageViewRGB32;
class Logger;

namespace NintendoSwitch{
namespace PokemonFRLG{


//  The slots of the trade screen: the player's 0 to 5, the friend's 6 to 11.
const int TRADE_PARTY_SIZE = 6;
const int TRADE_SLOTS = 12;
const int TRADE_CANCEL = 12;


//  The dots of a nickname on the trade screen, 64 x 14 game pixels.
class TradeNameLook{
public:
    static constexpr int WIDTH = 64;
    static constexpr int HEIGHT = 14;

    void set(int x, int y){ m_dots.set((size_t)(y * WIDTH + x)); }
    bool dot(int x, int y) const;
    size_t count() const{ return m_dots.count(); }

    //  Nothing written there.
    bool empty() const{ return count() < 8; }

    //  How different two names are drawn: 0 for the same dots, 1 for no dot
    //  in common. One game pixel of shift is forgiven: the game's place in
    //  the video differs a little from one capture card to the other.
    double difference(const TradeNameLook& other) const;
    bool same_as(const TradeNameLook& other) const;

private:
    std::bitset<(size_t)WIDTH * HEIGHT> m_dots;
};


//  What a look at the trade screen shows.
struct TradeScreen{
    bool parties = false;       //  the two parties
    bool confirm = false;       //  "Is this trade okay?": one Pokemon each
    bool message = false;       //  a message in the middle
    bool action_menu = false;   //  SUMMARY / TRADE
    bool yes_no = false;        //  YES / NO at the right

    explicit operator bool() const{ return parties || confirm; }

    //  The party screen with nothing in front of it.
    bool free() const{ return parties && !message && !action_menu && !yes_no; }

    std::string to_str() const;
};

//  All of these take the whole picture of the console.
TradeScreen read_trade_screen(const ImageViewRGB32& screen);

//  Which of the 12 slots hold a Pokemon.
std::array<bool, TRADE_SLOTS> read_trade_slots(const ImageViewRGB32& screen);

//  The slot the cursor is on (TRADE_CANCEL: on none of the Pokemon), or -1
//  if that is not clear.
int read_trade_cursor(const ImageViewRGB32& screen);

//  The nickname of a slot, and the one of a side (0: the player, 1: the
//  friend) at "Is this trade okay?".
TradeNameLook read_trade_name_look(const ImageViewRGB32& screen, int slot);
TradeNameLook read_trade_confirm_look(const ImageViewRGB32& screen, int side);

//  The species a slot's name says, as a slug. Empty: no species' name
//  (a nickname, an Egg, or it could not be read).
std::string read_trade_species(
    Logger& logger, Language language,
    const ImageViewRGB32& screen, int slot
);

//  The entry the arrow of SUMMARY / TRADE or of YES / NO is at (0 or 1), or
//  -1 if there is no arrow.
int read_trade_action_arrow(const ImageViewRGB32& screen);
int read_trade_yes_no_arrow(const ImageViewRGB32& screen);


void add_tests_TradeScreenReader(UnitTestDatabase& database);


}
}
}
#endif
