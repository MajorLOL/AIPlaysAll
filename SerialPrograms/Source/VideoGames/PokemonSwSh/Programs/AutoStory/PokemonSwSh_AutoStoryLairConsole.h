/*  PokemonSwSh AutoStory: a Dynamax Adventure on a Switch
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Plays it with the parts of the Max Lair programs: alone, with three Pokemon
 *  Trainers of the game.
 *
 */

#ifndef PokemonAutomation_PokemonSwSh_AutoStoryLairConsole_H
#define PokemonAutomation_PokemonSwSh_AutoStoryLairConsole_H

#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "CommonFramework/Language.h"
#include "CommonFramework/Tools/ProgramEnvironment.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"
#include "NintendoSwitch/NintendoSwitch_ConsoleHandle.h"
#include "PokemonSwSh_AutoStoryLair.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{


//  "language": of the game.
StoryLairAdventure story_lair_adventure_on_console(
    ProgramEnvironment& env, ConsoleHandle& console, ProControllerContext& context, Language language
);

//  The row that the cursor is on, on the screen with the "total" Pokemon that were
//  caught. None: it does not show.
std::optional<size_t> read_lair_catch_cursor(const ImageViewRGB32& screen, size_t total);



}
}
}
#endif
