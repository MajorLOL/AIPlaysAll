/*  PokemonSwSh AutoStory: party and boxes
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  From the overworld, through the X menu and the party, and back to it. The
 *  screens are not read: the steps know where each Pokemon is.
 *
 *  Ported from GamePilot (https://github.com/dayfine/GamePilot, MIT,
 *  Copyright (c) 2026 dayfine), with its timings.
 *
 */

#ifndef PokemonAutomation_PokemonSwSh_AutoStoryBoxes_H
#define PokemonAutomation_PokemonSwSh_AutoStoryBoxes_H

#include <vector>
#include "PokemonSwSh_AutoStoryBackend.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{


//  Moves Pokemon of the party into Box 1.
struct StoryDeposit{
    //  Their rows in the party, 0 to 4 from the top (the box has no sixth row),
    //  in rising order. At least one Pokemon has to stay.
    std::vector<size_t> party_rows = {};
    //  The first of them goes into this column of the box, the next one into
    //  the column after it, and so on. Where it goes in that column is its row
    //  in the party (see box_slots_of()).
    size_t first_column = 0;
};
struct StoryBoxSlot{
    size_t column = 0;
    size_t row = 0;

    bool operator==(const StoryBoxSlot&) const = default;
};
//  Where they go.
std::vector<StoryBoxSlot> box_slots_of(const StoryDeposit& deposit);

StoryResult deposit_story_party(SwShStoryBackend& backend, const StoryDeposit& deposit);

//  Moves Pokemon from Box 1 to the end of the party.
struct StoryWithdrawal{
    std::vector<StoryBoxSlot> slots = {};
    //  How many are in the party before it.
    size_t party_size = 0;
};
StoryResult withdraw_story_party(SwShStoryBackend& backend, const StoryWithdrawal& withdrawal);



}
}
}
#endif
