/*  BDSP AutoStory - Fly
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Fly goes from the Town Map: X, then Plus ("Check map", as the Grand
 *  Underground programs open it), the cursor to the town, A and Yes.
 *
 */

#ifndef PokemonAutomation_PokemonBDSP_AutoStoryFly_H
#define PokemonAutomation_PokemonBDSP_AutoStoryFly_H

#include <optional>
#include <string>
#include "CommonFramework/Tools/VideoStream.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"
#include "Pokemon/AutoStory/Pokemon_StoryFailure.h"
#include "Pokemon/AutoStory/Types/Pokemon_GridPose.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{


//  From "pose", outdoors, to the town of the JSON map "to". The map must name
//  the town under the cursor, and the banner of the town must show where we
//  land (or the save screen name it).
std::optional<Pokemon::StoryFailure> fly_to(
    VideoStream& stream, ProControllerContext& context,
    const Pokemon::GridPose& pose, const std::string& to
);



}
}
}
#endif
