/*  BDSP AutoStory - Wild battles
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  Adapted from PokemonAutomation/Arduino-Source#1717 by Developer-Butters.
 *
 *  The story's wild battles: the Starly the starter is chosen against, one
 *  found in the grass to fight or to catch, and running from one that
 *  interrupts a walk.
 *
 */

#ifndef PokemonAutomation_PokemonBDSP_AutoStoryWildBattle_H
#define PokemonAutomation_PokemonBDSP_AutoStoryWildBattle_H

#include "CommonFramework/Tools/VideoStream.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"
#include "PokemonBDSP/Inference/Battles/PokemonBDSP_BattleMenuDetector.h"
#include "PokemonBDSP/Programs/AutoStory/Utils/PokemonBDSP_AutoStoryWildBattlePolicy.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{


//  The Starly battle at Lake Verity, from its first text to the overworld.
void fight_starly(VideoStream& stream, ProControllerContext& context);

//  Finds one wild Pokemon in the grass by walking up and down a column
//  between two tree walls, and fights it with the best move. Does not heal.
//  AIPlaysAll: returns false when the lead fainted (and we ran). From Floaroma Town on the
//  column only needs a wall on its south side.
bool battle_1_pokemon(VideoStream& stream, ProControllerContext& context);

//  AIPlaysAll: to the south tile of that column, past any wild Pokemon on the way.
void end_on_south_tile(VideoStream& stream, ProControllerContext& context);

//  Finds one wild Pokemon the same way and catches it with the first ball
//  in the Bag, up to ten throws; ends on the overworld.
void catch_1_pokemon(VideoStream& stream, ProControllerContext& context);

//  AIPlaysAll: the two halves of it. Walks up and down the column until the menu of a wild
//  battle is up; then the balls, until the overworld is back.
void find_wild_battle(VideoStream& stream, ProControllerContext& context);
void catch_on_battle_menu(VideoStream& stream, ProControllerContext& context);

//  Leaves the wild battle on screen as `policy` says: Run on the battle menu
//  until the exit's black screen shows, or, once the game has refused the
//  escape `policy.run_refusals` times (a trapping move), fights it to its end
//  with the best move. Fails with a screenshot once the policy gives up and
//  the main menu does not prove the overworld either.
void escape_wild_battle(
    VideoStream& stream,
    ProControllerContext& context,
    BattleType battle_type = BattleType::STANDARD,
    const WildBattleEscapePolicy& policy = WildBattleEscapePolicy()
);

//  escape_wild_battle() for a standard wild battle, as the walker takes it
//  (WildBattleEscape): how the story's walks leave the battles that
//  interrupt them.
void run_from_wild_battle(VideoStream& stream, ProControllerContext& context);



} // namespace PokemonBDSP
} // namespace NintendoSwitch
} // namespace PokemonAutomation
#endif
