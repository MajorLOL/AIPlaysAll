/*  BDSP AutoStory - Battle
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  Adapted from PokemonAutomation/Arduino-Source#1717 by Developer-Butters.
 *
 *  Fighting a battle with the best move on the menu: the move names are read
 *  and scored by power, so it works whatever the starter knows.
 *
 */

#ifndef PokemonAutomation_PokemonBDSP_AutoStoryBattle_H
#define PokemonAutomation_PokemonBDSP_AutoStoryBattle_H

#include <string>
#include "CommonFramework/Tools/VideoStream.h"
#include "CommonTools/VisualDetector.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"
#include "PokemonBDSP/Inference/PokemonBDSP_DialogDetector.h"
#include "PokemonBDSP_AutoStoryBattleMoves.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{


//  A battle's text box, as a watcher.
class BattleDialogWatcher : public DetectorToFinder<BattleDialogDetector>{
public:
    BattleDialogWatcher(Color color = COLOR_RED);
};

//  One opponent, or two (a tag or twin battle, which asks for a target).
enum class BattleFormat{
    SINGLES,
    DOUBLES,
};

//  The speeches after a battle, to their end: talk_over(), B through the
//  lines until the overworld is quiet. Roark's badge lines pause for the
//  fanfare, and someone may walk off before the next line, so a moment
//  with no box is not the end. Fails with a screenshot after two minutes.
void confirm_battle_overworld(VideoStream& stream, ProControllerContext& context, const std::string& label);

//  A story battle that may go badly: the best move each turn, Potions
//  under 35 %, the next Pokemon when one faints, and "Keep old moves"
//  on level-up prompts. `doubles` confirms the default target each
//  turn in DOUBLES. The best move is the best against `foe`. Returns once
//  the battle has ended, won or lost; after a loss we stand in the last
//  Pokemon Center.
void fight_story_battle(
    VideoStream& stream, ProControllerContext& context, const std::string& label,
    BattleFormat format, const FoeTeam& foe
);

//  Any trainer battle, whatever the starter: the best move on the menu each
//  turn until the battle ends, then the text after it.
void fight_trainer(VideoStream& stream, ProControllerContext& context, const std::string& label);

//  A wild battle at its battle menu, fought with the best move until it ends.
//  If the lead faints and another Pokemon switches in, flees immediately and
//  returns false so training can heal instead of fighting with the backup.
bool fight_wild_battle(VideoStream& stream, ProControllerContext& context, const std::string& label);

//  AIPlaysAll: Dialga or Palkia on the Spear Pillar, from the scene before it: the
//  Master Ball at the first menu, and to the overworld. Without that ball, or
//  when it is not read, the battle is fought, which the story takes as well.
void catch_legendary(VideoStream& stream, ProControllerContext& context, const std::string& label, const FoeTeam& foe);



} // namespace PokemonBDSP
} // namespace NintendoSwitch
} // namespace PokemonAutomation
#endif
