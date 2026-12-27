/*  AIPlaysAll Arknights: AI Plays (the phone, over USB)
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  AI Plays of AIPlaysAll_PhonePlay.h for Arknights: what no fixed rule can play,
 *  because it is new each time. The player chooses what to play (a minigame or the
 *  stages of an event, Integrated Strategies, Reclamation Algorithm, or a goal of
 *  their own), and the AI is told how that part of the game works.
 *
 *  Originite Prime, Orundum and money are never spent: the AI is told so, and the
 *  program reads each window before it lets a touch through (PhoneLimits).
 *
 *  Experimental: not tried on a phone yet.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_ArknightsAI_H
#define PokemonAutomation_AIPlaysAll_ArknightsAI_H

#include "AIPlaysAll_PhonePlay.h"

namespace PokemonAutomation{
    class UnitTestDatabase;
namespace AIPlaysAll{
namespace Arknights{


//  What AI Plays is for Arknights. Tools of its own for a battle belong in its make_tools.
const Android::PhonePreset& ai_preset();

void add_tests_ArknightsAI(UnitTestDatabase& database);


}
}
}
#endif
