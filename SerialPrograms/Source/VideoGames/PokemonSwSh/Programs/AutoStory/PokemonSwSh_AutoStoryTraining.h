/*  PokemonSwSh AutoStory: training for the battles ahead
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#ifndef PokemonAutomation_PokemonSwSh_AutoStoryTraining_H
#define PokemonAutomation_PokemonSwSh_AutoStoryTraining_H

#include <optional>
#include <string>
#include "PokemonSwSh_AutoStoryBackend.h"
#include "PokemonSwSh_AutoStoryWild.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{


//  The level of the first of the party, from the party menu and back to the
//  overworld. None: it cannot be read.
std::optional<size_t> look_at_story_lead_level(SwShStoryBackend& backend);

//  Goes on at the next step with the action "to" when the first of the party has
//  the level.
StoryResult skip_if_story_level(SwShStoryBackend& backend, size_t level, const std::string& to);
//  The same when it has all its HP. Where that cannot be read, it counts as hurt.
StoryResult skip_if_story_hp_full(SwShStoryBackend& backend, const std::string& to);

struct StoryTraining{
    //  Until the first of the party has it. One that has it already does not
    //  fight at all.
    size_t level = 75;
    size_t max_battles = 50;
    //  "battles" and "max_legs" count nothing here. When no wild Pokemon comes, the
    //  grass is looked for around the place that "enter" leads to.
    StoryGrass grass = {};
};
//  Ends with success as soon as it has won something and cannot go on: the save
//  keeps it. A lost battle is a failure.
StoryResult train_in_story_grass(SwShStoryBackend& backend, const StoryTraining& training);



}
}
}
#endif
