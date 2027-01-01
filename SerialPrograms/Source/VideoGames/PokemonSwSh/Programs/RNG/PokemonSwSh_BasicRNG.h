/*  Basic RNG manipulation
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#ifndef PokemonAutomation_PokemonSwSh_BasicRNG_H
#define PokemonAutomation_PokemonSwSh_BasicRNG_H

#include <functional>
#include <optional>
#include <utility>
#include <vector>
#include "CommonFramework/Tools/VideoStream.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"
#include "Pokemon/Pokemon_Xoroshiro128Plus.h"


namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{

using namespace Pokemon;

// Performs 128 Orbeetle attack animations. 
// Returns the state after those animations.
Xoroshiro128PlusState find_rng_state(
    VideoStream& stream, ProControllerContext& context,
    bool save_screenshots, bool log_values
);

// Where the attack animations started in a sequence of last bits.
struct AnimationMatch{
    bool found;
    size_t start;
    size_t animations;  // How many were needed.
};

// Asks for attack animations (true = special) until they fit only one of the first
// "start_positions" places in the sequence, and then for "confirmations" more that have to
// fit there too. Never asks for more than the sequence has after those places.
AnimationMatch match_animations(
    const std::vector<bool>& last_bit_sequence,
    size_t start_positions,
    size_t confirmations,
    const std::function<bool()>& next_animation
);

// A state outside the range fits somewhere by chance in 7 of 10 cases.
// Every animation (about 3 seconds) that has to fit after that halves this.
const size_t DEFAULT_CONFIRMATIONS = 5;

// Performs Orbeetle attack animations until only one possible state is left,
// and "confirmations" more that have to fit it.
// Returns the state after those animations.
// The first animation has to be min_advances to max_advances (min <= max) after the last known state.
Xoroshiro128PlusState refind_rng_state(
    VideoStream& stream,
    ProControllerContext& context,
    Xoroshiro128PlusState last_known_state,
    size_t min_advances,
    size_t max_advances,
    bool save_screenshots,
    bool log_values,
    size_t confirmations = DEFAULT_CONFIRMATIONS
);

// Performs Orbeetle attack animations until only one possible state is left,
// and "confirmations" more that have to fit it.
// Returns a pair:
// first: current RNG state
// second: the number of animations required to find the state
std::pair<Xoroshiro128PlusState, uint64_t> refind_rng_state_and_animations(
    VideoStream& stream,
    ProControllerContext& context,
    Xoroshiro128PlusState last_known_state,
    size_t min_advances,
    size_t max_advances,
    bool save_screenshots,
    bool log_values,
    size_t confirmations = DEFAULT_CONFIRMATIONS
);

void do_rng_advances(
    VideoStream& stream, ProControllerContext& context,
    Xoroshiro128Plus& rng,
    size_t advances,
    Milliseconds press_duration,
    Milliseconds release_duration
);

// AIPlaysAll
// A click can be lost, and then all that was calculated from the state is wrong. So with more advances to go than
// this the state is read again when so many are left. Reading it takes 10 to 25 advances and about half a minute.
const size_t MAX_UNCHECKED_ADVANCES = 300;
const size_t ADVANCES_LEFT_AFTER_CHECK = 50;

// Goes on until no advances are needed anymore. "needed_advances" gets a state and says how many it is from the target.
// "click" does so many clicks; what comes after the last time is not checked. "read_again" gets the state before the clicks and how
// many advances from it the game can be, and returns where it is.
void advance_to_target(
    Xoroshiro128Plus& rng,
    const std::function<size_t(Xoroshiro128PlusState)>& needed_advances,
    const std::function<void(size_t advances, bool checked)>& click,
    const std::function<Xoroshiro128PlusState(Xoroshiro128PlusState before, size_t min_advances, size_t max_advances)>& read_again
);

// The same with the clicks on the party screen. Clicks that are not checked are not faster than five a second.
void do_rng_advances_to_target(
    VideoStream& stream, ProControllerContext& context,
    Xoroshiro128Plus& rng,
    const std::function<size_t(Xoroshiro128PlusState)>& needed_advances,
    Milliseconds press_duration,
    Milliseconds release_duration,
    bool save_screenshots,
    bool log_values
);

Xoroshiro128PlusState predict_state_after_menu_close(Xoroshiro128PlusState current_state, uint8_t num_npcs);

// Returns every NPC count up to max_npcs that explains current_state: the state after the menu
// was closed and that many animations were played.
std::vector<uint8_t> possible_npc_counts(
    Xoroshiro128PlusState state_before_menu_close,
    Xoroshiro128PlusState current_state,
    uint64_t animations,
    uint8_t max_npcs
);

// AIPlaysAll
struct NpcCount{
    std::optional<uint8_t> npcs;    // Empty: no number fitted often enough.
    size_t checks = 0;
    size_t unexplained = 0;         // Checks that no number up to the maximum explains.
};

// Counts the NPCs from what they do to the RNG when the menu closes. "reopen_party" gets the current state,
// closes the menu, opens it again and finds the new state: it returns that state and the number of animations
// it played for it. Stops when one number, and only that one, fitted "needed" times.
// "rng" ends at the state of the last check.
NpcCount count_npcs(
    Logger& logger,
    Xoroshiro128Plus& rng,
    uint8_t max_npcs, size_t max_checks, size_t needed,
    const std::function<std::pair<Xoroshiro128PlusState, uint64_t>(Xoroshiro128PlusState)>& reopen_party
);



}
}
}
#endif
