/*  Hard Reset
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#ifndef PokemonAutomation_PokemonFRLG_HardReset_H
#define PokemonAutomation_PokemonFRLG_HardReset_H


#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"
#include "PokemonFRLG_BlindNavigation.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{

static const Milliseconds INITIAL_LAUNCH_DELAY = 950ms;

//  AIPlaysAll: the RNG programs start the game again from the HOME menu, and count in the seeds and the
//  2 advances per frame of the game on a Switch. Throws a UserSetupError when Device in the Game Settings
//  says something else (an emulator). Call it before anything is pressed.
void require_switch_for_rng(ConsoleHandle& console);

//  AIPlaysAll: how long to wait on the title screen when the game was started with "launch_delay". A launch
//  delay that was made longer lets the game run longer before HOME is pressed: that time is taken off here,
//  so that the seed stays where the calibration has it. "timed" is false when the program did not use the
//  launch delay, but waited until it saw the game start.
uint64_t seed_delay_after_launch(uint64_t seed_delay, Milliseconds launch_delay, bool timed);

void reset_and_perform_blind_sequence(
    ConsoleHandle& console, 
    ProControllerContext& context, 
    const Language& language,
    PokemonFRLG_RngTarget target,
    const SeedButton& seed_button,
    const BlackoutButton& extra_button,
    const RngTimings& timings,
    Milliseconds& launch_delay,
    bool safari_zone,
    uint8_t profile
);

#if 0
void reset_and_detect_copyright_text(
    ConsoleHandle& console, 
    ProControllerContext& context, 
    uint8_t PROFILE = 0
);
#endif

}
}
}
#endif



