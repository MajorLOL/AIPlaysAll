/*  Pokemon Trade Planner
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 *  Two consoles show a few Pokemon each (a party, or a box). Which of them to
 *  trade there and back, so that both Pokedexes get what only comes by
 *  trading: what evolves on the way, and what the other save cannot have
 *  otherwise (Pokemon_TradeGuide.h). Everything comes home again.
 *
 *  Nothing here looks at a screen or presses a button.
 *
 */

#ifndef PokemonAutomation_Pokemon_TradePlanner_H
#define PokemonAutomation_Pokemon_TradePlanner_H

#include <array>
#include <functional>
#include <string>
#include <vector>
#include "Pokemon_TradeGuide.h"

namespace PokemonAutomation{
class UnitTestDatabase;
namespace Pokemon{
namespace TradePlanner{


struct Offer{
    bool there = false;
    std::string slug;       //  empty: a nickname, an Egg, or not readable
};
using Offers = std::vector<Offer>;

//  One trade, there and back: a place in the offers of each side.
struct Exchange{
    std::array<int, 2> slot{0, 0};
    //  Why it goes to the other side. NO_TRADE: it only goes along.
    std::array<TradeGuide::Why, 2> why{TradeGuide::Why::NO_TRADE, TradeGuide::Why::NO_TRADE};

    bool operator==(const Exchange& other) const = default;
};

struct Rules{
    //  Also those that evolve only while they hold an item.
    bool with_items = false;
    //  Whether the games let it through now. Not set: everything.
    std::function<bool(const std::string& slug)> allowed;
    //  How well a Pokemon goes along with one that is wanted: the highest is
    //  chosen, 0 is never. Not set: any does.
    std::function<int(const std::string& slug)> goes_along;
};

struct Plan{
    std::vector<Exchange> exchanges;
    //  What is there and stays: its place, and a line for the log.
    struct Stays{
        int side = 0;
        int slot = 0;
        std::string why;
    };
    std::vector<Stays> stays;
};

//  "saves": what is known of both. What is not known (an empty "have") counts
//  as missing: then a trade can be one too many, never one too few.
Plan plan(
    const TradeGuide::Game& game,
    const std::array<Offers, 2>& offers,
    std::array<TradeGuide::Save, 2> saves,
    const Rules& rules
);

//  Why it goes, for the log: "evolves into alakazam".
std::string reason(const TradeGuide::Game& game, const std::string& slug, TradeGuide::Why why);


void add_tests(UnitTestDatabase& database);


}
}
}
#endif
