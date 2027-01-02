/*  PokemonSwSh AutoStory: the party screen, and the order of the party
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#ifndef PokemonAutomation_PokemonSwSh_AutoStoryParty_H
#define PokemonAutomation_PokemonSwSh_AutoStoryParty_H

#include <stddef.h>
#include <utility>
#include <vector>
#include "PokemonSwSh_AutoStoryBackend.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{


//  From the overworld to the party screen, and what it shows. All of the levels,
//  when they can be read.
StoryResult open_story_party(SwShStoryBackend& backend, StoryParty& party);
//  And back to the overworld.
StoryResult close_story_party(SwShStoryBackend& backend);
//  Both.
StoryResult look_at_story_party(SwShStoryBackend& backend, StoryParty& party);

//  Swaps two rows. The party screen shows "party", and the new one after it.
StoryResult swap_story_party_rows(SwShStoryBackend& backend, StoryParty& party, size_t first, size_t second);

//  The swaps, one after the other, that bring the party into an order. "order"
//  says for each row which row its Pokemon is in now.
std::vector<std::pair<size_t, size_t>> swaps_for_order(const std::vector<size_t>& order);



}
}
}
#endif
