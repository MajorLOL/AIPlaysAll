/*  PokemonLZA AutoStory - Console actions
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  Console-only action handlers and story battle runner.
 *
 */

#ifndef PokemonAutomation_PokemonLZA_AutoStoryConsoleActions_H
#define PokemonAutomation_PokemonLZA_AutoStoryConsoleActions_H

#include "VideoGames/PokemonLZA/Programs/AutoStory/PokemonLZA_AutoStoryConsoleBackend.h"
#include "PokemonLZA_AutoStoryActionTable.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{


//  Builds the console-only action map for PlzaConsoleHooks::console.
//  Each handler catches OperationFailedException as a failed step; `env` must outlive it.
PlzaConsoleActions plza_console_actions(StoryEnv& env);



} // namespace PokemonLZA
} // namespace NintendoSwitch
} // namespace PokemonAutomation
#endif
