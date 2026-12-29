/*  AIPlaysAll AI Plays: the routines of Legends: Arceus, for other programs
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  What the tools of the AI are made of (ClaudePlays_LegendsArceus.cpp), for a
 *  program that plays by itself: Auto Story. Of "console" they only use
 *  read_text().
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_ClaudePlays_LegendsArceusHands_H
#define PokemonAutomation_AIPlaysAll_ClaudePlays_LegendsArceusHands_H

#include <stddef.h>
#include <stdint.h>
#include <chrono>
#include <functional>
#include <string>
#include <vector>
#include "Common/Cpp/Time.h"
#include "VideoGames/PokemonLA/PokemonLA_WeatherAndTime.h"
#include "ClaudePlays_AnyGame.h"
#include "ClaudePlays_LegendsArceus.h"

namespace PokemonAutomation{
class VisualInferenceCallback;
namespace AIPlaysAll{
namespace ClaudePlays{
namespace LegendsArceus{
namespace Hands{


//  The first of "wanted" that comes (empty: any that the readers know). OTHER:
//  none in that time.
Screen wait_for_screen(RoutineTools& tools, std::chrono::milliseconds limit, const std::vector<Screen>& wanted);
Screen current_screen(RoutineTools& tools);

//  Does "action" until one of "wanted" comes, which it is then (else OTHER), or
//  until it is done. "beside": looks at the pictures all that time.
Screen act_until(
    RoutineTools& tools, const std::vector<Screen>& wanted,
    const std::function<void(ControllerContext<NintendoSwitch::ProController>& context)>& action,
    VisualInferenceCallback* beside = nullptr
);


//  "Mai: Where did you come from?"
std::string dialog(RoutineTools& tools, PlayConsole& console);
//  Before B goes on from a text: its answers can come a moment after it, and B
//  would decline.
bool question_came(RoutineTools& tools);
//  From the top.
std::vector<std::string> answers(RoutineTools& tools, PlayConsole& console);


struct BattleEnd{
    //  What came after it. OTHER: nothing that is known, for a minute.
    Screen screen = Screen::OTHER;
    size_t turns = 0;
    size_t fainted = 0;
    bool in_time = true;
    //  The moves did not open, or none of them could be used.
    bool no_move = false;
};
//  Turn after turn, with the next Pokemon when one faints. "choose" is called
//  with the list of moves on the screen, and says which one it is (0 to 3).
BattleEnd battle(RoutineTools& tools, const std::function<size_t()>& choose, WallClock deadline);

PlayResult run_away(RoutineTools& tools);

//  Throws a Pokemon of the team at the wild one that ZL locks on to.
PlayResult start_battle(RoutineTools& tools, PlayConsole& console, const std::string& pokemon);
//  "ball": of balls(), or "in-hand". In the open or from the battle menu.
PlayResult catch_pokemon(RoutineTools& tools, PlayConsole& console, const std::string& ball, int64_t most);

//  What ZL locks on to, as its tab says it. Empty: nothing.
std::string locked_on(RoutineTools& tools, PlayConsole& console);
std::string in_hand(RoutineTools& tools, PlayConsole& console, bool& item);
bool take_in_hand(RoutineTools& tools, PlayConsole& console, bool item, const std::string& wanted);


//  "wyrdeer", "ursaluna", "basculegion", "sneasler", "braviary", or "off".
PlayResult ride(RoutineTools& tools, const std::string& pokemon);

enum class Then{ STAY, REST, VILLAGE };
//  To the first camp of the region, from anywhere outside in it. "region": of
//  regions(), or -1 to read it from the map.
PlayResult first_camp(
    RoutineTools& tools, PlayConsole& console, int region, Then then,
    NintendoSwitch::PokemonLA::TimeOfDay time
);

//  From the moment the player can move in the arena.
PlayResult fight_noble(RoutineTools& tools, PlayConsole& console, const std::function<size_t()>& choose, int64_t losses);


}
}
}
}
}
#endif
