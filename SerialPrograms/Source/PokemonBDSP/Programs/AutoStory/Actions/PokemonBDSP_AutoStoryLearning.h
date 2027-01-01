/*  BDSP AutoStory - Learning
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  "Infernape wants to learn the move Flamethrower": yes when the plan of its line
 *  wants it more than one of its four moves, and only when the picture tells who
 *  asks and for which move; no in every other case.
 *
 */

#ifndef PokemonAutomation_PokemonBDSP_AutoStoryLearning_H
#define PokemonAutomation_PokemonBDSP_AutoStoryLearning_H

#include <cstddef>
#include <optional>
#include <set>
#include <string>
#include "CommonFramework/Tools/VideoStream.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"
#include "PokemonBDSP_AutoStoryBattler.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{


//  Which move goes for `next`, of the four of StoryBattler::learner(): its place, or nothing
//  to keep them. `who`: the Pokemon that the text can be about, by slug.
std::optional<size_t> learning_choice(const StoryBattler& battler, const std::set<std::string>& who, const std::string& next);

//  With "Forget a move" and "Keep old moves" on the screen: answers.
void answer_learning(VideoStream& stream, ProControllerContext& context, const std::string& label);

//  From the end of a battle to the overworld: its text, evolutions and new moves. A is only
//  pressed at a text box, since B stops an evolution and A at a question would answer it.
void leave_battle(VideoStream& stream, ProControllerContext& context, const std::string& label);



}
}
}
#endif
