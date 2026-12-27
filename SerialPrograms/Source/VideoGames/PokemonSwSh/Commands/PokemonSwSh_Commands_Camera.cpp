/*  Camera Commands
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <format>
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "VideoGames/PokemonSwSh/PokemonSwSh_Settings.h"
#include "PokemonSwSh_Commands_Camera.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{


JoystickPosition camera_stick(
    const JoystickPosition& regular,
    bool vertical_inverted, bool horizontal_inverted
){
    return JoystickPosition(
        horizontal_inverted ? 0 - regular.x : regular.x,
        vertical_inverted ? 0 - regular.y : regular.y
    );
}

void pbf_move_camera(
    ProControllerContext& context,
    const JoystickPosition& regular,
    Milliseconds hold, Milliseconds release
){
    const GameSettings& settings = GameSettings::instance();
    pbf_move_right_joystick(
        context,
        camera_stick(
            regular,
            settings.VERTICAL_CAMERA_INVERTED,
            settings.HORIZONTAL_CAMERA_INVERTED
        ),
        hold, release
    );
}



namespace{

class Test_CameraStick : public UnitTest{
public:
    Test_CameraStick()
        : UnitTest("PokemonSwSh::CameraStick")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        const JoystickPosition REGULAR(+0.5, -1);
        struct Case{
            bool vertical;
            bool horizontal;
            JoystickPosition expected;
        };
        for (const Case& item : {
            Case{false, false, JoystickPosition(+0.5, -1)},
            Case{true,  false, JoystickPosition(+0.5, +1)},
            Case{false, true,  JoystickPosition(-0.5, -1)},
            Case{true,  true,  JoystickPosition(-0.5, +1)},
        }){
            JoystickPosition actual = camera_stick(REGULAR, item.vertical, item.horizontal);
            if (actual != item.expected){
                return std::format(
                    "Vertical inverted = {}, horizontal inverted = {}: ({}, {})",
                    item.vertical, item.horizontal, actual.x, actual.y
                );
            }
        }
        if (GameSettings::instance().VERTICAL_CAMERA_INVERTED.default_value() ||
            GameSettings::instance().HORIZONTAL_CAMERA_INVERTED.default_value()
        ){
            return "The camera must not be inverted by default.";
        }
        return true;
    }
};

}


void add_tests_CameraStick(UnitTestDatabase& database){
    database.add<Test_CameraStick>();
}


}
}
}
