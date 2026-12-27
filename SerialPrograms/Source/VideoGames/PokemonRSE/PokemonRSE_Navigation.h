/*  Pokemon RSE Navigation
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  Soft reset, menus, etc.
 *
 */

#ifndef PokemonAutomation_PokemonRSE_Navigation_H
#define PokemonAutomation_PokemonRSE_Navigation_H

#include "CommonFramework/Tools/VideoStream.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
    class ConsoleHandle;
    class ProController;
    using ProControllerContext = ControllerContext<ProController>;
namespace PokemonRSE{
    class ResetWaitOption;

// Press A+B+Select+Start at the same time to soft reset, then re-enter the game.
// This is intended for R/S (E's RNG is broken).
// AIPlaysAll: The message of a dry battery is closed, see enter_load_menu(). But the clock stands still then, so
// R/S start with the same seed each time (as E does): only the wait below makes a difference.
// For R/S, the initial seed is based on the real time clock and changes every minute
// A randomized wait is used after loading in to avoid hitting the same frame
// AIPlaysAll: With "reset_wait" that wait grows by one frame each time for a game without a working clock, see
// PokemonRSE_ResetWait.h. Give it for each reset after which the hunt looks for a shiny.
uint64_t soft_reset(ConsoleHandle& console, ProControllerContext& context, ResetWaitOption* reset_wait = nullptr);

// AIPlaysAll: From "PRESS START" to the menu after it, with the cursor on its first row: CONTINUE, or NEW GAME
// without a save. Closes the message of a dry battery (PokemonRSE_BatteryDryDetector.h) that comes before the menu.
// Returns false if the menu was not seen. "battery_dry" is set if that message was.
bool enter_load_menu(ConsoleHandle& console, ProControllerContext& context, bool* battery_dry = nullptr);

// AIPlaysAll: The same after closing the option menu, which shows that message again: back to the first row.
bool return_to_load_menu(ConsoleHandle& console, ProControllerContext& context);

// Run from battle.
// AIPlaysAll: Up to ten tries, for a lead without a Smoke Ball that is slower. Never attacks: the legendary Pokemon
// that call this have to be met again. An error when the battle does not let go.
void flee_battle(VideoStream& stream, ProControllerContext& context);

// AIPlaysAll: The same for a wild Pokemon that may faint: when running is refused again and again (Shadow Tag, Arena
// Trap), the lead fights with its first move until the battle is over. See PokemonRSE_LeaveBattle.h.
void flee_or_fight_battle(VideoStream& stream, ProControllerContext& context);

// After press A/walking up to enter a battle, run this handle the battle start and to check if opponent is shiny.
// Set send_out_lead to true and then use flee_battle() after if game is Emerald.
// For R/S, send_out_lead as false and then soft_reset() to save time.
bool handle_encounter(ConsoleHandle& console, ProControllerContext& context, bool send_out_lead);

// Go to home to check that scaling is 100%. Then resume game.
// Skips checks if not Switch.
void home_black_border_check(ConsoleHandle& console, ProControllerContext& context);

// AIPlaysAll: for the hunts that listen for the shiny sound. Stops them if the
// game runs in the built-in mGBA, which gives no sound.
void shiny_sound_check(ConsoleHandle& console);

// AIPlaysAll: the same for the hunts that look with handle_encounter() only. It
// reads the game's memory on mGBA, so these run there without a sound, in the
// games whose memory is known (gen3_memory_is_known()).
void shiny_sound_check(ConsoleHandle& console, ProControllerContext& context);


}
}
}
#endif
