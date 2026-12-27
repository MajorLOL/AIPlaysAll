/*  Camera Commands
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  AIPlaysAll: the options of the game can invert the camera ("Vertical Camera Controls" and
 *  "Horizontal Camera Controls"). Every program that turns the camera with the right stick does
 *  it through here, so that the two check boxes in the game settings are enough.
 *
 *  Not for the right stick in menus, on the maps, or for stirring curry: these are not the camera.
 *
 */

#ifndef PokemonAutomation_PokemonSwSh_Commands_Camera_H
#define PokemonAutomation_PokemonSwSh_Commands_Camera_H

#include "Controllers/Joystick.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"

namespace PokemonAutomation{
    class UnitTestDatabase;
namespace NintendoSwitch{
namespace PokemonSwSh{


//  Where to hold the right stick to turn the camera the way that "regular" does with the
//  regular controls.
JoystickPosition camera_stick(
    const JoystickPosition& regular,
    bool vertical_inverted, bool horizontal_inverted
);

//  Turn the camera with the controls from the game settings. "regular" is what to hold with the
//  regular controls.
void pbf_move_camera(
    ProControllerContext& context,
    const JoystickPosition& regular,
    Milliseconds hold, Milliseconds release
);


void add_tests_CameraStick(UnitTestDatabase& database);


}
}
}
#endif
