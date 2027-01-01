/*  BDSP AutoStory - Hall of Fame
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The end of the story: after the Champion the player goes into the Hall of
 *  Fame, the game saves by itself, and the credits run to the title screen.
 *
 */

#ifndef PokemonAutomation_PokemonBDSP_AutoStoryHallOfFame_H
#define PokemonAutomation_PokemonBDSP_AutoStoryHallOfFame_H

#include "CommonFramework/Tools/VideoStream.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{


//  From the Champion's last words: through the texts, the Hall of Fame and the
//  credits, until the title screen is there. False when it did not come in
//  half an hour. Never saves, resets or opens a menu.
bool watch_hall_of_fame(VideoStream& stream, ProControllerContext& context);



}
}
}
#endif
