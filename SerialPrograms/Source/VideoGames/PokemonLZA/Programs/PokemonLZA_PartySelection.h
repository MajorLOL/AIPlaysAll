/*  Party Selection
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 *  Which Pokemon of the party the player sends out next, on the overworld.
 *
 */

#ifndef PokemonAutomation_PokemonLZA_PartySelection_H
#define PokemonAutomation_PokemonLZA_PartySelection_H

#include <stdint.h>
#include <functional>
#include <optional>
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"

namespace PokemonAutomation{
namespace NintendoSwitch{

class ConsoleHandle;

namespace PokemonLZA{


//  What the choice needs of the game, for the tests to play it too.
struct PartySelectionHooks{
    //  The place in the party of the Pokemon that is up next: 0 is the left
    //  one. None when the party does not show.
    std::function<std::optional<uint8_t>()> selected;
    std::function<void()> press_left;
};

//  Goes to the left one of the party, and looks after each press where it is.
//  False when the party did not show, or did not move with the presses.
bool select_first_in_party(const PartySelectionHooks& hooks);

bool select_first_in_party(ConsoleHandle& console, ProControllerContext& context);



}
}
}
#endif
