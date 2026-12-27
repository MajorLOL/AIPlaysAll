/*  Box Sort Plan
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  From what is in the slots of the boxes to the swaps that sort them. Nothing
 *  here touches the console: see the tests for what goes in and what comes out.
 */

#ifndef PokemonAutomation_PokemonSV_BoxSortPlan_H
#define PokemonAutomation_PokemonSV_BoxSortPlan_H

#include <stddef.h>
#include <stdint.h>
#include <string>
#include <utility>
#include <vector>
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "Pokemon/Pokemon_CollectedPokemonInfo.h"
#include "VideoGames/PokemonSV/Inference/Boxes/PokemonSV_BoxInfoReader.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSV{


//  One slot, as the program has read it.
struct BoxSlot{
    BoxSlotKind kind = BoxSlotKind::UNKNOWN;
    Pokemon::CollectedPokemonInfo pokemon{.preferences = nullptr};

    //  What the sort rules need and could not be read.
    std::vector<std::string> unread;

    //  The safe rule for what was not read: a slot of which we do not know what
    //  is in it, or where that belongs, keeps what it has. It is never picked up
    //  and nothing is ever put there. The others are sorted around it.
    bool stays() const{ return kind == BoxSlotKind::UNKNOWN || !unread.empty(); }

    //  For the log: "pikachu, level 12, shiny, Tera electric".
    std::string to_str() const;
};

//  What we see now can be what we expect there. Something that was not read, now
//  or before, says nothing.
bool can_be_same_slot(const BoxSlot& expected, const BoxSlot& seen);


//  Where something belongs: the lower the rank, the closer to the front. Equal
//  ranks may trade places, so they are never swapped with each other.
//  Pokemon come first, then the eggs, then the empty slots.
const int32_t BOX_RANK_STAYS = -1;
const int32_t BOX_RANK_EMPTY = INT32_MAX;

std::vector<int32_t> rank_box_slots(
    const std::vector<BoxSlot>& slots,
    const std::vector<Pokemon::SortingRule>& rules
);

//  The rank that every slot has when all is sorted.
std::vector<int32_t> sorted_box_ranks(const std::vector<int32_t>& ranks);


//  Pick up what is in "from" and put it in "to". What was in "to" goes to "from".
//  "from" is never an empty slot.
struct BoxSwap{
    size_t from;
    size_t to;
    bool operator==(const BoxSwap& x) const{ return from == x.from && to == x.to; }
};

//  The swaps that sort the boxes, in the order in which they have to be done.
//  Each of them puts at least one slot right for good, and two where that is
//  possible. The cursor starts at "cursor".
std::vector<BoxSwap> plan_box_swaps(std::vector<int32_t> ranks, size_t cursor = 0);

//  About how long the cursor travels between two slots, in milliseconds.
uint32_t box_travel_time(size_t slot0, size_t slot1);


void add_tests_BoxSortPlan(UnitTestDatabase& database);


}
}
}
#endif
