/*  Open Closed Game
 *
 *  AIPlaysAll's own.
 *
 *  For the start of a program. When the game is closed the console shows its Home menu,
 *  or a window in front of it, and every look at the game waits for nothing.
 *
 */

#ifndef PokemonAutomation_PokemonSV_OpenClosedGame_H
#define PokemonAutomation_PokemonSV_OpenClosedGame_H

#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"

namespace PokemonAutomation{
    struct ProgramInfo;
namespace NintendoSwitch{
    class ConsoleHandle;
namespace PokemonSV{


//  Starts the last played game if it is closed. A game that waits behind the Home menu
//  comes back to the screen as it was, and nothing is pressed in a game that shows.
//  Returns true if it started the game: call enter_started_game() to load its save.
//  Throws a UserSetupError if the console stays on its Home menu.
bool start_game_if_closed(ConsoleHandle& console, ProControllerContext& context);

//  As start_game_if_closed(), and loads the save, also of a game that starts already.
//  Throws if it does not get into the game.
//  Returns true if it started the game, which is then at its last save. A game that was open, or
//  that started already, can be anywhere.
bool enter_game_if_closed(const ProgramInfo& info, ConsoleHandle& console, ProControllerContext& context);


}
}
}
#endif
