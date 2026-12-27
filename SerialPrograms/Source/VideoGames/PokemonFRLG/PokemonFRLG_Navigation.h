/*  Pokemon FRLG Navigation
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  Soft reset, menus, etc.
 *
 */

#ifndef PokemonAutomation_PokemonFRLG_Navigation_H
#define PokemonAutomation_PokemonFRLG_Navigation_H

#include <functional>
#include "Common/Cpp/Logging/AbstractLogger.h"
#include "CommonFramework/Language.h"
#include "CommonFramework/Tools/VideoStream.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"
#include "VideoGames/PokemonFRLG/Inference/Menus/PokemonFRLG_PartySlot.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
    class ConsoleHandle;
    class ProController;
    using ProControllerContext = ControllerContext<ProController>;
namespace PokemonFRLG{

using namespace std::chrono_literals;


enum class BattleResult{
    opponentfainted,
    playerfainted,
    outofpp,
    unknown
};

enum class KantoFlyLocation{
    pallettown,
    viridiancity,
    pewtercity,
    route4,
    ceruleancity,
    vermilioncity,
    route10,
    lavendertown,
    celadoncity,
    saffroncity,
    fuschiacity,
    cinnabarisland,
    indigoplateau,
};


// Press A+B+Select+Start at the same time to soft reset, then re-enters the game.
// There are two random waits, one before pressing start and another after loading in the game.
// This is to prevent repeatedly getting the same pokemon, due to FRLG's RNG.
// on_load_menu (optional): called on the load menu (CONTINUE, PLAYER, TIME,
// POKeDEX, BADGES), right before the save is loaded.
uint64_t soft_reset(
    ConsoleHandle& console, ProControllerContext &context,
    const std::function<void(ConsoleHandle& console, ProControllerContext& context)>& on_load_menu = nullptr
);

// From the overworld, open the summary of the Pokemon in slot 6. This assumes the menu cursor is in the top slot (POKEDEX)
uint64_t open_slot_six(ConsoleHandle& console, ProControllerContext& context);

// After press A/walking up to enter a battle, run this handle the battle start and to check if opponent is shiny.
// Set send_out_lead to true and then use flee_battle() after if for run away resets
// For soft resets, send_out_lead as false and then soft_reset() to save time.
bool handle_encounter(ConsoleHandle& console, ProControllerContext& context, bool send_out_lead);

// Mash A to keep using the first move until a Pokemon faints (either the player's or the opponent)
// Flees the battle if out of PP.
// Returns a BattleResult indicating how the battle ended
// After playerfainted, flee_battle() leaves the battle.
BattleResult spam_first_move(ConsoleHandle& console, ProControllerContext& context);

// Leave a wild battle: run, and try again after "Can't escape!" or a lost press. Returns in the overworld.
// AIPlaysAll: also for a battle in which the player's Pokemon has just fainted. When the game asks for the next
// Pokemon, it is sent in. When the game refuses to let the player run (Arena Trap, Shadow Tag, Wrap), the first
// move is used until the wild Pokemon faints: never call this for a Pokemon that has to stay alive (a shiny).
void flee_battle(ConsoleHandle& console, ProControllerContext& context);

// AIPlaysAll: the party menu is open in a wild battle. After a faint it cannot be closed: send in the next Pokemon
// that can fight. If a lost press opened it: close it.
// Returns true at the battle menu, false if it did not come back.
bool send_in_next_pokemon(ConsoleHandle& console, ProControllerContext& context);

// Exit a wild battle after winning. Checks if a Pokemon is learning a new move.
// If stop_on_move_learn is true, this exits early when a move is being learned without declining it. Otherwise, this returns to the overworld. 
// Returns true if a move was learned (even if it was rejected) and false otherwise.
bool exit_wild_battle(ConsoleHandle& console, ProControllerContext& context, bool stop_on_move_learn, bool prevent_evolution);

// Starting from the start menu, a sub-screen of the start menu, or the overworld, navigate to the party screen
enum class StartMenuContext {
    STANDARD,
    SAFARI_ZONE,
    NO_DEX,
};
void open_party_menu_from_overworld(ConsoleHandle& console, ProControllerContext& context, StartMenuContext menu_context = StartMenuContext::STANDARD);

// Starting from the party menu, detect the last occupied party slot
PartySlot detect_last_occupied_party_slot(ConsoleHandle& console);

// AIPlaysAll: Starting from the overworld, stop with a UserSetupError unless the party has exactly "needed" Pokemon.
// For the resets that look at the sixth slot only: with a full party the gift goes to the PC, so they would look at the
// same old Pokemon and reset forever. Returns to the overworld.
void require_party_size(ConsoleHandle& console, ProControllerContext& context, size_t needed);

// Starting from the start menu, a sub-screen of the start menu, or the overworld, navigate to the bag
void open_bag_from_overworld(ConsoleHandle& console, ProControllerContext& context, StartMenuContext menu_context = StartMenuContext::STANDARD);

// Uses Sweet Scent, assuming that the specified party member has it learned
// The last argument is the distance of the Sweet Scent user from the last party slot
void use_sweet_scent_from_overworld(ConsoleHandle& console, ProControllerContext& context, int from_last = 0);

// Uses Teleport to return to a PokeCenter. 
// Assumes that Teleport is usable and the last party member has it learned
void use_teleport_from_overworld(ConsoleHandle& console, ProControllerContext& context);

// Navigates to the fly map. Assumes that Fly is usable and the last member of your party has it learned
void open_fly_map_from_overworld(ConsoleHandle& console, ProControllerContext& context);

// Starting from the Kanto Fly map, fly to a specified location.
// Gives up after more than "max_errors" tries (AIPlaysAll: a town that was not visited yet cannot be picked).
void fly_from_kanto_map(ConsoleHandle& console, ProControllerContext& context, KantoFlyLocation destination, uint64_t max_errors = 5);

// Enter a PokeCenter. Assumes the player is standing in front of its door
void enter_pokecenter(ConsoleHandle& console, ProControllerContext& context);

// Leave a PokeCenter. Assumes the player is standing directly north of the exit
void leave_pokecenter(ConsoleHandle& console, ProControllerContext& context);

// Approach the counter and heal at a PokeCenter. Assumed the player is directly south of the nurse
// Combine with enter_pokecenter, leave_pokecenter, and use_teleport_from_overworld for automating healing your party
void heal_at_pokecenter(ConsoleHandle& console, ProControllerContext& context);

// Trigger encounters in grass without moving by tapping the left thumbstick in three directions in turn.
// The player must not face the direction of the first tap: that is right with leftright, and down without it.
// So use leftright when the player faces up or down, and swap it after every battle: the player then faces the
// direction of the turn that started the battle, and that is never the first one of the other order.
// returns -1 if no encounter is triggered, 0 if a non-shiny is encounter, and 1 if a shiny is encountered
// A spin that stops without starting a battle also returns -1, as long as the player is still in the overworld.
int grass_spin(ConsoleHandle& console, ProControllerContext& context, bool leftright, Seconds timeout = 60s);

// Trigger encounters by fishing with a registered rod. The player must be facing water.
// returns -1 if no encounter is triggered, 0 if a non-shiny is encounter, and 1 if a shiny is encountered
int fish_encounter(ConsoleHandle& console, ProControllerContext& context, Seconds timeout = 300s);

// tries to pull up the start menu to check if currently in the overworld
bool in_overworld(ConsoleHandle& console, ProControllerContext& context);

// Automatically catch a Pokemon.
// AIPlaysAll: when the player's Pokemon faints, the next one that can fight is sent in.
// Returns -1 if there are detection issues, 0 if the Pokemon was not caught, and the number of balls thrown if it was caught.
int auto_catch(
    ConsoleHandle& console,
    ProControllerContext& context,
    const uint64_t& max_ball_throws
);

// Automatically catch a Pokemon encountered in the Safari Zone. 
// uses optimal Safari Zone catching strategy.
// safari_balls_remaining is updated to reflect the number of balls remaining after the encounter.
// Returns -1 if there are detection issues, 0 if the Pokemon was not caught, and 1 if it was caught.
int auto_catch_safari(
    ConsoleHandle& console,
    ProControllerContext& context,
    Language game_language,
    int& safari_balls_remaining, 
    std::string encounter_name
);

// Go to home to check that scaling is 100%. Then resume game.
void home_black_border_check(ConsoleHandle& console, ProControllerContext& context);

}
}
}
#endif
