/*  Game Entry
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#ifndef PokemonAutomation_PokemonSV_GameEntry_H
#define PokemonAutomation_PokemonSV_GameEntry_H

#include <stdint.h>
#include "CommonFramework/Tools/VideoStream.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"
#include "NintendoSwitch/NintendoSwitch_ConsoleHandle.h"

namespace PokemonAutomation{
    struct ProgramInfo;
    class ProgramEnvironment;
namespace NintendoSwitch{
namespace PokemonSV{



// From Switch Home menu, reset game and wait until the game menu screen (where
// "Press A" is displayed to enter the game) is shown.
bool reset_game_to_gamemenu(ConsoleHandle& console, ProControllerContext& context);

//  AIPlaysAll: the rest of reset_game_from_home(), for a program that starts the
//  game itself because it chooses which one and with which user. Call it right
//  after start_game_from_home(). Returns false if it did not enter the game.
bool enter_started_game(
    const ProgramInfo& info,
    ConsoleHandle& console, ProControllerContext& context,
    Milliseconds post_wait_time = Milliseconds(1000)
);

// From the game menu screen (where "Press A" is displayed to enter the game),
// mash A to enter the game and wait until the black screen is gone.
bool gamemenu_to_ingame(VideoStream& stream, ProControllerContext& context);

// From Switch Home menu, start game and wait until the player character appears in game.
// post_wait_time: how many ticks to wait after the black screen (shown when loading the map) is over.
// Return whether it successfully enters the game
bool reset_game_from_home(
    const ProgramInfo& info,
    ConsoleHandle& console, ProControllerContext& context,
    Milliseconds post_wait_time = Milliseconds(1000)
);
bool reset_game_from_home_zoom_out(
    const ProgramInfo& info,
    ConsoleHandle& console, ProControllerContext& context,
    Milliseconds post_wait_time = Milliseconds(1000)
);

// From within the game, reset the game.
// Will throw FatalProgramException if it fails to enter the game.
void reset_game(
    const ProgramInfo& info,
    ConsoleHandle& console, ProControllerContext& context
);






}
}
}
#endif
