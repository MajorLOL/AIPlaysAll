/*  Game Entry
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#ifndef PokemonAutomation_NintendoSwitch_GameEntry_H
#define PokemonAutomation_NintendoSwitch_GameEntry_H

#include "CommonFramework/Tools/VideoStream.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"
#include "NintendoSwitch/Controllers/Joycon/NintendoSwitch_Joycon.h"
#include "NintendoSwitch/NintendoSwitch_ConsoleHandle.h"

namespace PokemonAutomation{
namespace NintendoSwitch{


void require_player(
    Logger& logger,
    ProControllerContext& context,
    Button connect_button,
    ControllerPlayerNumber required = ControllerPlayerNumber::PLAYER1
);


// Press Home button to go from game to Switch Home screen
void go_home(ConsoleHandle& console, ProControllerContext& context);
// Press Home button to go from game to Switch Home screen
void go_home(ConsoleHandle& console, JoyconContext& context);
void ensure_at_home(ConsoleHandle& console, ProControllerContext& context, size_t retries = 10);
void ensure_at_home(ConsoleHandle& console, JoyconContext& context, size_t retries = 10);

void close_game_from_home(ConsoleHandle& console, ProControllerContext& device);
void close_game_from_home(ConsoleHandle& console, JoyconContext& device);

void resume_game_from_home(
    ConsoleHandle& console, ProControllerContext& context,
    bool skip_home_press = false
);
void resume_game_from_home(
    ConsoleHandle& console, JoyconContext& context,
    bool skip_home_press = false
);

//  AIPlaysAll: the user to start a game with: the program's own choice, or the
//  console's "User Profile Position" if the program has none (0). Every program
//  that chooses a user on the user-select screen, or presses A on it, asks this.
//  0 = nobody chose: the user that the cursor is on. On a Switch 2 that is always
//  the first one, so the log then says so.
uint8_t user_slot_to_use(ConsoleHandle& console, uint8_t user_slot);

void move_to_user(ProControllerContext& context, uint8_t user_slot);
void move_to_user(JoyconContext& context, uint8_t user_slot);

//  AIPlaysAll: the windows of NintendoSwitch_UpdateNeededDetector.h, on the way from the
//  home menu into a game. Each is answered without the update: "Cancel", "OK", or "Start
//  Software". "times" counts them, from 0. Throws a UserSetupError when they keep coming
//  back: the 8th time. One start of a game can show two of them.
enum class GameUpdateWindow{
    UPDATE_NEEDED,
    ONE_BUTTON,
    DOWNLOADING,
};
void answer_game_update(ConsoleHandle& console, ProControllerContext& context, GameUpdateWindow window, size_t& times);
void answer_game_update(ConsoleHandle& console, JoyconContext& context, GameUpdateWindow window, size_t& times);

void start_game_from_home(
    ConsoleHandle& console, ProControllerContext& context,
    bool tolerate_update_menu,
    uint8_t game_slot,
    uint8_t user_slot
);
void start_game_from_home(
    ConsoleHandle& console, JoyconContext& context,
    uint8_t game_slot,
    uint8_t user_slot
);

//  From the home menu:
//      1.  Close the game.
//      2.  Restart the game using the current user.
//          (AIPlaysAll: or the one of user_slot_to_use().)
//  This does not enter all the way into the game. It only starts the reopens
//  the game.
void from_home_close_and_reopen_game(
    ConsoleHandle& console, ProControllerContext& context,
    bool tolerate_update_menu
);


bool openedgame_to_gamemenu(
    VideoStream& stream, ProControllerContext& context,
    Milliseconds timeout
);
bool openedgame_to_gamemenu(
    VideoStream& stream, JoyconContext& context,
    Milliseconds timeout
);


}
}
#endif
