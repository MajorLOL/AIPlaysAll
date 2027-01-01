/*  BDSP AutoStory - Bicycle
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  On and off the Bicycle by the Bag, so that it need not be registered, and
 *  the ride down the Cycling Road.
 *
 */

#ifndef PokemonAutomation_PokemonBDSP_AutoStoryBicycle_H
#define PokemonAutomation_PokemonBDSP_AutoStoryBicycle_H

#include <optional>
#include <string>
#include "CommonFramework/Tools/VideoStream.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"
#include "Pokemon/AutoStory/Pokemon_StoryFailure.h"
#include "Pokemon/Navigation/Grid/Maps/Pokemon_Grid.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{


//  Uses the Bicycle in the Key Items. The same button gets us on and off, and
//  the program does not see which it was: "on" is only for the log. Fails
//  when the Bicycle is not in the Bag, or cannot be used here.
std::optional<Pokemon::StoryFailure> use_bicycle(VideoStream& stream, ProControllerContext& context, bool on);

//  Rides "direction" until the door at the end takes us in. A trainer on the
//  way is fought; someone who stands in the way is passed a tile aside.
//  "banner": what the place behind the door is called, "" for none.
std::optional<Pokemon::StoryFailure> ride_to_door(
    VideoStream& stream, ProControllerContext& context,
    Pokemon::Direction direction, const std::string& banner
);

//  The tile aside to try after "tries" that did not help: 1, -2, 3, -4, ...:
//  to one side (positive) and back past the start to the other.
int ride_sidestep(size_t tries);



}
}
}
#endif
