/*  BDSP Static Spot Navigation
 *
 *  From: AIPlaysAll
 *
 *  The way to the Pokemon in PokemonBDSP_StaticSpots, and the talk before the last press.
 *
 */

#ifndef PokemonAutomation_PokemonBDSP_StaticSpotNavigation_H
#define PokemonAutomation_PokemonBDSP_StaticSpotNavigation_H

#include <stdint.h>
#include <string>
#include "Common/Cpp/Time.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"
#include "PokemonBDSP_StaticEncounters.h"
#include "PokemonBDSP_StaticSpots.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{


//  From the save, with the registered item's dialogue box up, get to the Pokemon.
//  This ends next to it, facing the camera.
bool walk_to_static_spot(
    SingleSwitchProgramEnvironment& env, ProControllerContext& context,
    StaticEntrance entrance, const StaticEncounter& encounter, std::string& failure
);

//  With the registered item's last B press to come, close it, turn to the Pokemon
//  and make "presses" A presses, all but the last one.
//  The first brings up the Pokemon's dialogue box.
//  Fails if they can't be made by "deadline".
bool turn_and_talk_to_static_pokemon(
    SingleSwitchProgramEnvironment& env, ProControllerContext& context,
    DpadPosition toward_pokemon, uint8_t presses,
    WallClock deadline, std::string& failure
);


}
}
}
#endif
