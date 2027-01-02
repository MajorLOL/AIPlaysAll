/*  Pokemon Trade Guide
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 *  Which Pokemon one save cannot get without trading, for every game that two
 *  Switches can trade in:
 *
 *    - those that only the other version has;
 *    - those of which a save gets only one line: the starters, the fossils of
 *      Mt. Moon;
 *    - those that one evolves into only when it is traded.
 *
 *  And what two saves can do for each other. Nothing here looks at a screen or
 *  presses a button. All names are those of NATIONAL_DEX_SLUGS().
 *
 *  The lists are facts of the games, looked up on Serebii (version exclusives)
 *  and in the evolution table of PokeAPI, and held against the collection of
 *  FireRed and LeafGreen that is generated from the game's own data (the tests).
 *
 */

#ifndef PokemonAutomation_Pokemon_TradeGuide_H
#define PokemonAutomation_Pokemon_TradeGuide_H

#include <array>
#include <set>
#include <string>
#include <vector>

namespace PokemonAutomation{
class UnitTestDatabase;
namespace Pokemon{
namespace TradeGuide{


//  "from" becomes "to" when it is traded.
struct Evolution{
    std::string from;
    std::string to;
    std::string item;       //  what it has to hold, in English; empty: nothing
    std::string partner;    //  only when it is traded for this one; empty: for any
};

struct Version{
    std::string id;         //  "firered"
    std::string name;       //  "FireRed"
    //  What the other version of the game does not have: caught, hatched and
    //  what these evolve into. In the order of the National Pokedex.
    std::vector<std::string> only;
    //  The same for a form, of which the other version has the species in
    //  another form. For the eye only: "Alolan Vulpix".
    std::vector<std::string> only_forms;
};

//  Of one of these groups, a save gets only one line.
using Choice = std::vector<std::vector<std::string>>;

struct Game{
    std::string id;                         //  the start of its programs' identifiers: "PokemonFRLG"
    std::array<Version, 2> versions;        //  Legends: Z-A has one: the second has no id
    std::vector<Choice> choices;
    std::vector<Evolution> evolutions;
    //  Two Switches next to this computer can trade with each other in it by
    //  a program of AIPlaysAll.
    bool has_program = false;

    bool two_versions() const{ return !versions[1].id.empty(); }
};

const std::vector<Game>& games();
//  nullptr: it is not one of them.
const Game* find_game(const std::string& id);
//  0 or 1, -1: not one of this game.
int version_index(const Game& game, const std::string& version);


enum class Why{
    NO_TRADE,       //  it can be had without a trade (or not at all)
    OTHER_VERSION,
    CHOICE,         //  the other line was chosen, maybe
    EVOLUTION,      //  only by evolving it in a trade, or by catching it where the game has it in the wild
};
//  Why a save of this version can need a trade for this species. A version
//  that is empty or not known: as if it is the other one.
Why why_trade(const Game& game, const std::string& version, const std::string& slug);

//  The evolutions of "slug" in a trade (Clamperl has two).
std::vector<Evolution> evolutions_of(const Game& game, const std::string& slug);
//  The one that leads to "slug". nullptr: none.
const Evolution* evolution_to(const Game& game, const std::string& slug);


//  ---- What two saves can do for each other ---------------------------------

struct Save{
    std::string version;            //  empty: not known
    std::set<std::string> have;     //  in its Pokedex
    std::set<std::string> hold;     //  in its party or boxes now
};

struct Wish{
    std::string slug;       //  what one misses
    int side = 0;           //  which of the two misses it: 0 or 1
    Why why = Why::NO_TRADE;

    //  What to trade for it: "give" from the side "from", and back. It is the
    //  species itself, or the one that evolves into it on the way. Empty: no
    //  one has it yet.
    std::string give;
    int from = 0;
    std::string item;       //  what it has to hold
    std::string partner;    //  what it has to be traded for

    //  Nobody has it: what to catch or get first, and in which save.
    std::string first;
    int first_side = 0;

    bool ready() const{ return !give.empty(); }
};

//  Everything that can only come by trading and that one of the two misses,
//  first what can be traded now. In the order of the National Pokedex.
std::vector<Wish> wishes(const Game& game, const std::array<Save, 2>& saves);


void add_tests(UnitTestDatabase& database);


}
}
}
#endif
