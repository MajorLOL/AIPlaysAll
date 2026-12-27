/*  Walk Direction
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  Which way to hold the left stick, for the programs that let the player choose it.
 */

#ifndef PokemonAutomation_PokemonSwSh_WalkDirection_H
#define PokemonAutomation_PokemonSwSh_WalkDirection_H

#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Controllers/Joystick.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{


enum class WalkDirection{
    UP,
    UP_RIGHT,
    RIGHT,
    DOWN_RIGHT,
    DOWN,
    DOWN_LEFT,
    LEFT,
    UP_LEFT,
};
const EnumDropdownDatabase<WalkDirection>& WalkDirection_Database();

JoystickPosition walk_direction_to_stick(WalkDirection direction);



}
}
}
#endif
