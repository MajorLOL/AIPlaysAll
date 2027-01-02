/*  Pokemon LGPE AutoStory: the checkpoints
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Makes the checkpoints of the story engine (Pokemon/AutoStory/Engine) out of
 *  the story that the generator wrote (PokemonLGPE_AutoStoryData.h).
 *
 */

#ifndef PokemonAutomation_PokemonLGPE_AutoStoryPlan_H
#define PokemonAutomation_PokemonLGPE_AutoStoryPlan_H

#include <stddef.h>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>
#include "Pokemon/AutoStory/Types/Pokemon_StoryCheckpoint.h"
#include "PokemonLGPE_AutoStoryPlay.h"
#include "PokemonLGPE_AutoStoryRoute.h"
#include "PokemonLGPE_AutoStoryScreens.h"
#include "PokemonLGPE_AutoStoryScript.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLGPE{


//  A walk of the data, ready to follow. It is made once.
const Route& route_of(const WalkData& walk);


//  What the steps play on. They keep a reference to it.
struct LgpeStoryHooks{
    //  Not needed to only list the checkpoints.
    StoryPlayer* player = nullptr;
    //  Starts the game anew from HOME, for a new game.
    std::function<StoryResult()> start_game = {};
    StoryNewGame new_game = {};
};

//  All checkpoints in order.
std::vector<Pokemon::StoryCheckpoint> load_lgpe_story(const LgpeStoryHooks& hooks);

//  Where the cursor of the map has to be for StepType::FLY. None: not known here.
std::optional<StoryMapSquare> square_of_town(std::string_view town);
//  Its row in the list of a Poke Mart.
std::optional<size_t> row_of_ware(std::string_view ware);

//  The checkpoint makes a new game, so there is no save before it.
bool starts_new_game(const Pokemon::StoryCheckpoint& checkpoint);
//  The last one: the game has saved by itself, and shows its credits after it.
bool ends_the_story(const Pokemon::StoryCheckpoint& checkpoint);

//  The badges of the whole story, in the order they are won.
const std::vector<std::string>& lgpe_story_badges();
//  How many of them the player has when a checkpoint starts.
size_t badges_before(const std::string& checkpoint_id);
//  The one that the checkpoint wins. "": none.
std::string badge_of(const std::string& checkpoint_id);

//  The checkpoint to play after this one failed and its save was loaded: the
//  training right before it when that helps (StoryPlayer::needs_training()), and
//  otherwise itself. "of_kinds" (StoryPlayer::needs_kinds()): the first of the
//  trainings right before it, since each of them has other kinds of Pokemon.
std::string checkpoint_after_load(const std::string& checkpoint_id, bool needs_training, bool of_kinds = false);



}
}
}
#endif
