/*  Link Trade: the way to a partner with a link code, and the trades of a box
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 *  The same for every game: the console comes as functions, and what is
 *  different in a game (its screens and the way through its menus) comes from
 *  that game. The tests play it against a made-up partner.
 *
 *  A wrong press gives a Pokemon away. So:
 *    - No button without a screen that is known and that stays.
 *    - No search before the code in the field was read back and is the right one:
 *      without a code the game looks for a stranger.
 *    - A on a Pokemon only when the number of its box was read, the box is one
 *      of the chosen ones and the cursor is on the slot.
 *    - A in a menu only on the line that offers the Pokemon or trades it, and on
 *      no question but the ones that give nothing away.
 *    - A slot that was agreed on is never offered again: the Pokemon of the
 *      partner may be in it.
 *
 */

#ifndef PokemonAutomation_NintendoSwitch_LinkTradeFlow_H
#define PokemonAutomation_NintendoSwitch_LinkTradeFlow_H

#include <stddef.h>
#include <functional>
#include <string>
#include "Common/Cpp/Time.h"
#include "NintendoSwitch/Controllers/NintendoSwitch_ControllerButtons.h"

namespace PokemonAutomation{
namespace NintendoSwitch{


constexpr size_t LINK_CODE_DIGITS = 8;
constexpr int LINK_TRADE_BOXES = 32;
constexpr int LINK_TRADE_BOX_ROWS = 5;
constexpr int LINK_TRADE_BOX_COLUMNS = 6;


struct LinkScreen{
    enum class Kind{
        UNKNOWN,        //  Everything that the game's reader does not know.
        BLACK,
        OVERWORLD,
        MAIN_MENU,      //  The cursor is on (row, col).
        PORTAL,         //  The menu with the ways to play together. `text`: its selected line.
        LINK_MENU,      //  The last menu before the code or the search.
        CODE_PAD,       //  The console's number pad. `text`: the digits, `cursor`: the key.
        LINE,           //  The game says something and waits for a button.
        QUESTION_YES,   //  The game asks something, with the cursor on Yes.
        QUESTION_NO,    //  The same on another answer, or one that could not be read.
        QUESTION_FREE,  //  On Yes, to something that gives nothing away: to see the
                        //  Pokemon that the partner offers, or to save.
        BOX,            //  The boxes, the cursor on (row, col).
        TRADE_LINE,     //  A menu with the cursor on "Offer up" or "Trade it".
    };

    Kind kind = Kind::UNKNOWN;
    //  Of the slots of a box, from 0. Next to them: -1, or the number of rows.
    int row = 0;
    int col = 0;
    //  The number in the title of the box. 0 when it could not be read.
    int box = 0;
    bool filled = false;
    bool shiny = false;
    char cursor = 0;
    std::string text = {};
};

//  Whether it is the same screen with the same selection.
bool is_same(const LinkScreen& a, const LinkScreen& b);
std::string to_string(const LinkScreen& screen);


struct LinkTradeConsole{
    //  What shows once the presses are done.
    std::function<LinkScreen()> look;
    std::function<void(Button button, Milliseconds hold, Milliseconds release)> press;
    std::function<void(Milliseconds duration)> wait;
    std::function<WallClock()> now;
    std::function<void(const std::string& line)> log;
};

//  What is different in each game.
struct LinkTradeWay{
    //  One step from this screen to the number pad. `tries`: how often this
    //  screen was there before without a way on. `after_search`: the search ended
    //  and the game has not been in its main menu since. False: there is no way on.
    std::function<bool(const LinkTradeConsole& console, const LinkScreen& screen, size_t tries, bool after_search)> to_code;
    //  From LINK_MENU, once the code is set. Without it, + on the number pad
    //  starts the search.
    std::function<void(const LinkTradeConsole& console)> start_search = nullptr;
    //  Whether the menus can show while the game still searches. If not, a menu
    //  means that the search ended, and the program searches again.
    bool menus_while_searching = false;
    //  LINK_MENU can stay behind a search for this long.
    Milliseconds search_lasts = Milliseconds(0);
};


enum class LinkTradeEnd{
    //  Of `connect()`.
    CONNECTED,
    //  Of `trade()`: the last box, or the wanted number of trades.
    DONE,

    NO_PARTNER,         //  Nobody came.
    PARTNER_LEFT,       //  Or the connection was lost.
    NO_ANSWER,          //  The partner is there and offers or agrees on nothing.
    CODE_NOT_SET,
    BOX_NOT_READ,
    UNKNOWN_SCREEN,
    NOT_POSSIBLE,       //  The game has no way on from here.
};

struct LinkTradeResult{
    LinkTradeEnd end = LinkTradeEnd::UNKNOWN_SCREEN;
    //  What happened, for the person.
    std::string message = {};

    bool good() const{ return end == LinkTradeEnd::CONNECTED || end == LinkTradeEnd::DONE; }
};

struct LinkTradePlan{
    //  Up to the last box: the trades do not go on in Box 1.
    int first_box = 1;
    int boxes = 1;
    //  0: no limit.
    size_t max_trades = 0;
    //  For the partner to offer a Pokemon, and again to agree on the trade.
    Milliseconds partner_wait = std::chrono::minutes(3);
    bool skip_shinies = true;
};

struct LinkTradeCounts{
    size_t trades = 0;
    size_t cancelled = 0;
    size_t empty = 0;
    size_t shinies = 0;
    size_t refused = 0;     //  (by the game: it opened no menu to offer it)
};


//  Only digits, and `LINK_CODE_DIGITS` of them.
bool is_link_code(const std::string& code);
//  A code that other players choose too, such as 11111111 or 12345678.
bool is_common_link_code(const std::string& code);
std::string random_link_code();


//  From the overworld or a menu on the way to the boxes of the trade.
LinkTradeResult connect_with_link_code(
    const LinkTradeConsole& console, const LinkTradeWay& way,
    const std::string& code, Milliseconds partner_wait
);

//  In the boxes of the trade: the cursor onto a slot. It reads the box first
//  and changes only the box and the cursor.
LinkTradeResult go_to_trade_slot(const LinkTradeConsole& console, int box, int row, int col);

//  In the boxes of the trade: offers the Pokemon of the chosen boxes one by one.
//  `on_change` runs whenever the counts change.
LinkTradeResult trade_boxes(
    const LinkTradeConsole& console, const LinkTradePlan& plan,
    LinkTradeCounts& counts, const std::function<void()>& on_change
);



}
}
#endif
