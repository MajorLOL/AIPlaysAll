/*  Pokemon FRLG Trade Plan
 *
 *  AIPlaysAll's own (experimental: not tested on a console yet).
 *
 *  What to trade between two games, and the ways through the menus on the
 *  way there. Nothing here looks at a screen or presses a button, so it can
 *  be tested on its own. From the game's code: evolution.h (what evolves
 *  when it is traded), trade.c (sCursorMoveDestinations: where the cursor
 *  goes) and the scripts of the DIRECT CORNER (cable_club.inc,
 *  union_room.c).
 *
 */

#ifndef PokemonAutomation_PokemonFRLG_TradePlan_H
#define PokemonAutomation_PokemonFRLG_TradePlan_H

#include <array>
#include <string>
#include <vector>
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "Pokemon/Pokemon_TradeGuide.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{
namespace TradePlan{


const int PARTY_SIZE = 6;
const int CANCEL = 12;


//  ---- What evolves ---------------------------------------------------------

enum class TradeEvolution{
    NONE,
    ALWAYS,         //  Kadabra, Machoke, Graveler, Haunter
    WITH_ITEM,      //  holding its item, once the game has the National Dex
};
TradeEvolution trade_evolution(const std::string& slug);


//  ---- What to trade --------------------------------------------------------

struct Member{
    bool there = false;
    std::string slug;       //  empty: a nickname, an Egg, or not readable
};
using Party = std::array<Member, PARTY_SIZE>;

//  A slot of each game, 0 to 5: console 0 and console 1.
struct Pair{
    int slot[2] = {0, 0};
    //  Whether the Pokemon that each of them gives is one to evolve.
    bool evolves[2] = {false, false};

    bool operator==(const Pair& other) const = default;
};

//  Every Pokemon that evolves in a trade, of both games: two at a time
//  where both have one, the others against a Pokemon that only goes along
//  and comes back. The slots stay the same after a trade and the trade back.
std::vector<Pair> plan_evolutions(const Party& party0, const Party& party1, bool with_items);

//  The ticked slots, each against the same slot of the other game. Slots
//  that are empty on one of them are left out and named in "left_out".
std::vector<Pair> plan_slots(
    const Party& party0, const Party& party1,
    const std::array<bool, PARTY_SIZE>& ticked,
    std::vector<int>& left_out
);

int members(const Party& party);

//  What fills the Pokedex of both: those that evolve in a trade and those that
//  the other save cannot get without one, as far as it misses them
//  (Pokemon_TradePlanner.h). "lines": what goes and why, for the log.
struct PokedexPlan{
    std::vector<Pair> pairs;
    std::vector<std::string> lines;
};
PokedexPlan plan_pokedex(
    const Party& party0, const Party& party1,
    const std::array<Pokemon::TradeGuide::Save, 2>& saves,
    bool with_items, bool national_dex
);


//  ---- The cursor of the trade screen ---------------------------------------

enum class Move{
    NONE,
    UP,
    DOWN,
    LEFT,
    RIGHT,
};
//  The next move from "cursor" (0 to 12) to one of the player's own slots
//  or to CANCEL. The game skips the slots that are empty and wraps around;
//  these moves only pass slots that are there, as long as the target is and
//  each side has two Pokemon or more.
Move next_move(int cursor, int target);


//  ---- The lady of the DIRECT CORNER ----------------------------------------

//  What a look at the screen shows while she is talked to.
enum class CornerLook{
    NOTHING,        //  no text box
    TEXT,           //  a text box
    TEXT_ARROW,     //  a text box with the red arrow: more to read
    ROOM_MENU,      //  TRADE CENTER / COLOSSEUM / ... / EXIT, on its first row
    ROLE_MENU,      //  JOIN GROUP / BECOME LEADER / EXIT
    YES,            //  YES / NO, on YES
    NO,             //  YES / NO, on NO
    TRADE_SCREEN,
};

enum class CornerAct{
    WAIT,
    PRESS_A,
    ROLE_MENU,          //  there: who leads is next
    TRADE_SCREEN,       //  trading already
    OTHER_SAVE,         //  she warns of a save that is not this game's
    GIVE_UP,            //  she turned the player away, or is not there
};

//  From the counter to JOIN GROUP / BECOME LEADER. A is right on every page:
//  the first room is the TRADE CENTER, and every question starts on YES
//  (to trade, to save, to save over the old save) but one: "There is a
//  different game file" starts on NO. That save must stay, so there the
//  talk ends. One look every half second.
struct CornerTalk{
    int quiet = 0;      //  looks in a row at the same thing
    int talks = 0;      //  times the talk was started
    CornerLook last = CornerLook::NOTHING;

    CornerAct next(CornerLook look);
};


//  ---- A move to learn after the evolution ----------------------------------

//  A Pokemon that evolves in a trade can want to learn a move while it knows
//  four: "Delete a move to make room?" gets B, "Stop learning it?" gets A.
//  Both have the same YES / NO: they are told apart by their order.
struct MoveQuestion{
    enum class Answer{
        NONE,
        PRESS_B,
        PRESS_A,
    };
    int looks = 0;          //  looks in a row at a YES / NO
    int answered = 0;       //  questions answered
    bool pressed = false;   //  this one, already

    //  "asked": YES / NO is on the screen. Once every quarter of a second.
    Answer next(bool asked);
};


void add_tests(UnitTestDatabase& database);


}
}
}
}
#endif
