/*  PokemonSwSh AutoStory: three strong Pokemon from the Max Lair
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Every Pokemon that is caught in a Dynamax Adventure is of level 65, and one of
 *  each adventure can come along. The story needs three of them. What an
 *  adventure is on the console is in PokemonSwSh_AutoStoryLairConsole.h.
 *
 */

#ifndef PokemonAutomation_PokemonSwSh_AutoStoryLair_H
#define PokemonAutomation_PokemonSwSh_AutoStoryLair_H

#include <stddef.h>
#include <functional>
#include <optional>
#include <set>
#include <string>
#include <vector>
#include "PokemonSwSh_AutoStoryBackend.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{


//  What a step of the story needs to play Dynamax Adventures.
struct StoryLairCatch{
    //  How many Pokemon to bring home.
    size_t want = 3;
    //  Adventures at most, won or lost.
    size_t max_adventures = 12;
    //  How many strong ones the party has before that. The party is looked at
    //  first, so what an earlier try brought home counts.
    size_t before = 0;
};
//  Plays them, from in front of the scientist and back to there. Set by the
//  program, since it needs the console itself and not only the backend.
using StoryLairPlayer = std::function<StoryResult(SwShStoryBackend& backend, const StoryLairCatch& lair)>;


//
//  Which one to take
//

//  Every species that one Pokemon can be, by its name in the data of the Max
//  Lair ("raichu-alola"). Empty: not known.
using StoryLairSpecies = std::set<std::string>;

//  What a species is worth for the rest of the story, 0 to 100.
int story_lair_value(const std::string& species);
//  The same, less for each weakness that it shares with the ones that the player
//  has ("owned"). When it can be more than one species: the lowest.
int story_lair_score(const StoryLairSpecies& species, const std::vector<std::string>& owned);

struct StoryLairPick{
    std::vector<std::string> owned = {};
    //  The least score that is good enough.
    int least = 0;
    //  The first adventure of a try at the step: the save can have been loaded since
    //  the last one, with the balls of before it.
    bool first = false;
};
//  How good it has to be in which adventure, 0 is the first. In the last one
//  everything is good enough.
int least_story_lair_score(size_t adventure, size_t max_adventures);

//  Whether to throw a ball at the next one, after "caught" in this adventure: only
//  when it is good enough and better than those. Never at the boss.
bool worth_a_story_ball(
    const StoryLairPick& pick, const std::vector<StoryLairSpecies>& caught,
    const StoryLairSpecies& next, bool boss
);
//  Which row of the last screen of an adventure to take, or none of them. It shows
//  "total" Pokemon; "caught" is what a ball was thrown at. Never the fourth, that
//  is the boss: once taken it can never be caught again.
std::optional<size_t> choose_story_lair_catch(
    const StoryLairPick& pick, const std::vector<StoryLairSpecies>& caught, size_t total
);


//
//  Steps
//

//  One adventure, from in front of the scientist until the player can walk there
//  again. "took": it brought one home.
using StoryLairAdventure = std::function<StoryResult(SwShStoryBackend& backend, const StoryLairPick& pick, bool& took)>;

//  Adventures until the party has as many as the plan wants.
StoryResult catch_in_max_lair(SwShStoryBackend& backend, const StoryLairCatch& lair, const StoryLairAdventure& play);

//  The three strong ones into the first, third and fifth row of the party, the best
//  one first, with Slowpoke second and Sobble fourth.
StoryResult order_story_lair_party(SwShStoryBackend& backend);
//  Which row of the party goes into each row for that. None: it is another party.
std::optional<std::vector<size_t>> story_lair_party_order(const StoryParty& party);

//  From in front of the scientist out of the Max Lair, up to the player who stands
//  on Slippery Slope with the cave behind.
StoryResult leave_max_lair(SwShStoryBackend& backend);



}
}
}
#endif
