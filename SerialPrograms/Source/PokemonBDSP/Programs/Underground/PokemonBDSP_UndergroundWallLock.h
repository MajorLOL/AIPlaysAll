/*  Underground Wall Lock
 *
 *  From: AIPlaysAll
 *
 *  At a dig spot of the map: find the sparkle on the wall with a pulse of the radar, stand in front
 *  of it and press A.
 *
 *  Ported from dayfine/GamePilot (MIT): Wall_lock of bdsp/programs/underground.
 *
 */

#ifndef PokemonAutomation_PokemonBDSP_UndergroundWallLock_H
#define PokemonAutomation_PokemonBDSP_UndergroundWallLock_H

#include <functional>
#include "CommonFramework/Tools/VideoStream.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"
#include "PokemonBDSP_UndergroundRoute.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{


//  "on_dialog" is called when A gives a dialog, with the direction in which the player looks. It
//  returns true if that was a dig.
//  "on_battle" is called when a wild Pokemon attacked. It has to end the battle.
//  Returns true if there was a dig. Ends against the outer wall of the tunnel.
bool dig_at_stop(
    VideoStream& stream, ProControllerContext& context,
    const RingStop& stop, const RunTiming& timing,
    const std::function<bool(MapDirection facing)>& on_dialog,
    const std::function<void()>& on_battle
);


}
}
}
#endif
