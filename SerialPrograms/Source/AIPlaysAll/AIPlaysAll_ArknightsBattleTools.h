/*  AIPlaysAll Arknights: a battle for AI Plays
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Two tools for the AI, so that a battle does not go on for the half minute that
 *  each of its touches takes to think of: battle_look says what the battle is like
 *  and which tile has which number, and battle_orders carries out a few lines of a
 *  script (AIPlaysAll_ArknightsScript.h) one after the other. The game is paused
 *  while the AI thinks.
 *
 *  Experimental: not tried on a phone yet.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_ArknightsBattleTools_H
#define PokemonAutomation_AIPlaysAll_ArknightsBattleTools_H

#include <memory>
#include "AIPlaysAll_PhonePlay.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace Arknights{


//  For the make_tools of a preset. What the limits forbid is not touched by these either.
std::unique_ptr<Android::PhoneTools> make_battle_tools(PhoneGame::Host& phone, const Android::PhoneLimits& limits);


}
}
}
#endif
