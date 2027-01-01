/*  Story Ride
 *
 *  AIPlaysAll's own.
 *
 *  Rides of the Auto Story along places on the map, see PokemonSV_PaldeaMap.h. A marker on the map leads
 *  straight ahead: with a rock in the way, the player rides against it until the time is over. This looks
 *  at the map every few seconds, rides around what is in the way, and goes on after a battle and after a
 *  dialog.
 *
 *  Tried in a made-up game only, on the real map of Paldea.
 *
 */

#ifndef PokemonAutomation_PokemonSV_StoryRide_H
#define PokemonAutomation_PokemonSV_StoryRide_H

#include <functional>
#include <vector>
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/Tools/VideoStream.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"
#include "PokemonSV_WalkByMap.h"

namespace PokemonAutomation{
    struct ProgramInfo;
namespace NintendoSwitch{
namespace PokemonSV{


//  The player sits on the ride. Goes along these places, until about 12 meters from the last one.
//  Wins the wild battles on the way, and heals the lead with items after every second one.
//  `on_dialog`: after a dialog on the way is over, with where the player is then.
//  Throws an OperationFailedException if it does not get there, or if a battle is lost.
void ride_by_map(
    const ProgramInfo& info, VideoStream& stream, ProControllerContext& context,
    const std::vector<MapPlace>& route,
    const std::function<void(const MapPlace& place)>& on_dialog = nullptr
);


//  From the north Pokemon Center of Cascarrafa to the one of Porto Marinada: along the north of the Asado
//  Desert, and up the road. Straight ahead there is a large rock that is not on the map, with the Quaking
//  Earth Titan behind it.
const std::vector<MapPlace>& route_from_cascarrafa_to_porto_marinada();

//  If a dialog here is the one with Kofu. In the desert it is Arven, who calls.
bool is_kofu_near(const MapPlace& place);

//  Starts at the north Pokemon Center of Cascarrafa, sees Kofu on the way, and ends at the Pokemon Center
//  of Porto Marinada after a flight to it.
void ride_to_porto_marinada(const ProgramInfo& info, VideoStream& stream, ProControllerContext& context);


//  A dialog has come up near a Titan. True if it was Arven on the phone: then the player is in the
//  overworld again. False if a battle begins.
bool was_phone_call(VideoStream& stream, ProControllerContext& context);


void add_tests_StoryRide(UnitTestDatabase& database);


}
}
}
#endif
