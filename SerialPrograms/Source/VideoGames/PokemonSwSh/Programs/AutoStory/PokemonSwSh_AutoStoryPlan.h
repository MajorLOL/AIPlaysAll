/*  PokemonSwSh AutoStory: the checkpoints of the story
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Most files in StoryData/ up to the fifth badge are GamePilot's checkpoints
 *  (https://github.com/dayfine/GamePilot, MIT, Copyright (c) 2026 dayfine). The
 *  others are made from public walkthroughs ("source" in the file says which).
 *  They have the format of Pokemon/AutoStory/Data/Pokemon_StoryCheckpointJson.h.
 *
 */

#ifndef PokemonAutomation_PokemonSwSh_AutoStoryPlan_H
#define PokemonAutomation_PokemonSwSh_AutoStoryPlan_H

#include <stddef.h>
#include <functional>
#include <string>
#include <utility>
#include <vector>
#include "Common/Cpp/Json/JsonObject.h"
#include "Pokemon/AutoStory/Data/Pokemon_StoryCheckpointJson.h"
#include "Pokemon/AutoStory/Types/Pokemon_StoryCheckpoint.h"
#include "PokemonSwSh_AutoStoryBackend.h"
#include "PokemonSwSh_AutoStoryLair.h"
#include "PokemonSwSh_AutoStoryWalks.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{


//  (name, text) by name, embedded by cmake/EmbedTextFiles.cmake.
const std::vector<std::pair<std::string, std::string>>& swsh_autostory_checkpoint_json();

//  What the steps play on. They keep a reference to it.
struct SwShStoryHooks{
    //  Not needed to only list the checkpoints.
    SwShStoryBackend* backend = nullptr;
    //  From HOME to the opening scene of a new game.
    std::function<StoryResult(SwShStoryBackend& backend)> new_game = {};
    StoryLairPlayer max_lair = {};
};

//  The steps that a checkpoint can have, by their name in its file.
Pokemon::StoryActions swsh_story_actions(const SwShStoryHooks& hooks);

//  All checkpoints in order. Throws ParseException if a file is wrong.
std::vector<Pokemon::StoryCheckpoint> load_swsh_story(const SwShStoryHooks& hooks);

//  The checkpoint makes a new game, so there is no save before it.
bool starts_new_game(const Pokemon::StoryCheckpoint& checkpoint);

//  How the battles of a checkpoint are fought, after it "lost" so many in this run.
StoryBattlePlan story_battle_plan(const std::string& checkpoint_id, size_t lost);
//  Who catches the three strong Pokemon in the Max Lair.
enum class StoryStrongThree{
    PROGRAM,
    PLAYER,
};
//  Whether the program plays this checkpoint: not the ones of the Max Lair when
//  the player does that.
bool played_by_story(const std::string& checkpoint_id, StoryStrongThree three);
//  Takes out the others. Returns the places that the rest had, in rising order.
std::vector<size_t> keep_story_played(std::vector<Pokemon::StoryCheckpoint>& checkpoints, StoryStrongThree three);

//  What the player does after this checkpoint before the next one can start:
//  nobody has a route for it yet, or the player chose to. "": nothing.
std::string own_part_after(
    const std::string& checkpoint_id, StoryStrongThree three = StoryStrongThree::PROGRAM
);

//  Older versions left the Max Lair, and the way from Hammerlocke's gate to
//  Stow-on-Side, to the player, and set the start to the checkpoint after it. So the
//  save can still be before that part. Returns the checkpoint to start at: the
//  chosen one, or the first one of that part. "": the save is somewhere else.
//  "place" is what the save screen says, and is only asked where it matters.
std::string story_start_by_place(const std::string& checkpoint_id, const std::function<std::string()>& place);

//  The badges of the whole story, in the order they are won.
const std::vector<std::string>& swsh_story_badges();
//  How many of them the player has when a checkpoint starts.
size_t badges_before(const std::string& checkpoint_id);
//  The one that the checkpoint wins. "": none.
std::string badge_of(const std::string& checkpoint_id);

//  The args of a step "walk". Throws ParseException if they are wrong.
StoryWalk read_story_walk(const JsonObject& args, bool clear_battles);



}
}
}
#endif
