/*  AIPlaysAll Turn In Place
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Turning in place in the grass or a cave of the Gen 3 games (FireRed,
 *  LeafGreen, Ruby, Sapphire, Emerald): it can start a wild battle and takes
 *  no steps.
 *
 *  A press in the direction the player already faces is a step, not a turn. A
 *  step takes longer than the time to the next press, which the game then
 *  misses. With two directions in turn, one missed press is enough to walk on
 *  and on, out of the grass. Two things keep that from happening:
 *
 *    - Three directions in turn. When the game misses a press, the next one is
 *      still a turn. The player takes one step, and no more, when it misses two
 *      in a row, or the first one after a battle.
 *
 *    - After a battle the player faces the direction of the turn that started
 *      it, any of the three. So the next call starts with the fourth: swap
 *      "leftright" every time.
 *
 *  So over two calls the player faces all four directions. In FireRed and
 *  LeafGreen a turn is enough to leave through the exit of a cave from its own
 *  tile, and to open a sign above or below the player.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_TurnInPlace_H
#define PokemonAutomation_AIPlaysAll_TurnInPlace_H

#include <array>
#include "Common/Cpp/Time.h"
#include "Controllers/Joystick.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"

namespace PokemonAutomation{
class UnitTestDatabase;
namespace AIPlaysAll{


constexpr Milliseconds TURN_HOLD{33};
constexpr Milliseconds TURN_RELEASE{150};

//  The directions of the turns, which repeat. With "leftright" the first is
//  right (the player should not face right yet), and none is down. Without it
//  the first is down, and none is right.
std::array<JoystickPosition, 3> turn_in_place_order(bool leftright);

//  Presses the turns for about this long, and then waits for the black screen
//  of a battle that the last ones started. Run it with run_until() and the
//  watchers of a battle. With a time of 0 it only waits.
void turn_in_place(NintendoSwitch::ProControllerContext& context, bool leftright, Milliseconds time);


void add_tests_TurnInPlace(UnitTestDatabase& database);


}
}
#endif
