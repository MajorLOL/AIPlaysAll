/*  AIPlaysAll AI Plays: the buttons of the emulator of a Nintendo DS
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  An emulator learns a button of a controller while its own window has the
 *  keyboard: click on the field of the button, press it on the controller. Nobody
 *  can do that with a virtual controller, whose buttons are pressed on a page of
 *  this program: the click there takes the keyboard away from the emulator. So
 *  this program presses them one after the other, and says which is next.
 *
 */

#include <memory>
#include <string>
#include <vector>
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "CommonFramework/Exceptions/ProgramFinishedException.h"
#include "CommonFramework/Panels/PanelTools.h"
#include "CommonFramework/VideoPipeline/VideoOverlay.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"
#include "AIPlaysAll/AIPlaysAll_3DS.h"
#include "ClaudePlays_DualScreen.h"
#include "ClaudePlays_Program.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace ClaudePlays{

using namespace NintendoSwitch;

namespace{


class DsButtons_Descriptor : public SingleSwitchProgramDescriptor{
public:
    DsButtons_Descriptor()
        : SingleSwitchProgramDescriptor(
            "NintendoDS:SetButtons",
            game_profile(GameId::NINTENDO_DS).category, "Set the Emulator's Buttons",
            "",
            "Press the buttons one after the other, so that you can assign them in your DS emulator.",
            PanelQualityStanding::EXPERIMENTAL,
            ProgramControllerClass::StandardController_NoRestrictions,
            FeedbackType::NONE,
            AllowCommandsWhenRunning::DISABLE_COMMANDS
        )
    {}
    virtual std::unique_ptr<GameConsole::ConsoleProgramInstance> make_instance(
        GameConsole::ConsoleSystemSession&
    ) const override;
};

class DsButtons : public SingleSwitchProgramInstance{
public:
    DsButtons()
        : HOW_TO(
            "<b>Once, before AI Plays:</b> the emulator has to know which button of the virtual controller is which. "
            "Put this window and the emulator next to each other.<br>"
            "<b>1.</b> Pick PC: Virtual Controller as the controller of this page.<br>"
            "<b>2.</b> Open the buttons in the emulator (melonDS: Config, Input and hotkeys), and pick the Xbox 360 "
            "controller there as the joystick.<br>"
            "<b>3.</b> Press Start here, and click in the emulator on the field of the button that is next: A, B, X, Y, "
            "LEFT, RIGHT, UP, DOWN, L, R, SELECT, START. The log and the video say which one, and when it is pressed. "
            "Then click on the next field.<br>"
            "<b>4.</b> Save it in the emulator. Missed one? Press Start again and only click on the fields that are "
            "missing.<br><br>"
            "Experimental: not tried with an emulator yet."
        )
        , SECONDS(
            "<b>Seconds for each button:</b><br>How long you have to click on the next field.",
            LockMode::LOCK_WHILE_RUNNING,
            6, 2, 60
        )
    {
        PA_ADD_STATIC(HOW_TO);
        PA_ADD_OPTION(SECONDS);
    }

    virtual void program(SingleSwitchProgramEnvironment& env, CancellableScope& scope) override{
        ProControllerContext context(scope, env.console.controller<ProController>());
        const std::string seconds = std::to_string((uint8_t)SECONDS);
        //  In the order in which melonDS has them.
        for (const char* name : {"A", "B", "X", "Y", "LEFT", "RIGHT", "UP", "DOWN", "L", "R", "SELECT", "START"}){
            const std::string next = std::string("Next: ") + name + ", in " + seconds + " seconds. Click on its field in the emulator.";
            env.log(next, COLOR_BLUE);
            env.console.overlay().add_log(next, COLOR_BLUE);
            context.wait_for(Milliseconds(1000 * (uint8_t)SECONDS));

            const std::string button_name = name;
            const DpadPosition dpad =
                button_name == "UP" ? DPAD_UP :
                button_name == "DOWN" ? DPAD_DOWN :
                button_name == "LEFT" ? DPAD_LEFT :
                button_name == "RIGHT" ? DPAD_RIGHT : DPAD_NONE;
            if (dpad != DPAD_NONE){
                pbf_press_dpad(context, dpad, Milliseconds(400), Milliseconds(200));
            }else{
                Button button = BUTTON_NONE;
                if (!button_of_pad(PadKind::NINTENDO_DS, button_name, button)){
                    throw InternalProgramError(&env.logger(), PA_CURRENT_FUNCTION, "No button " + button_name);
                }
                pbf_press_button(context, button, Milliseconds(400), Milliseconds(200));
            }
            context.wait_for_all_requests();
            env.console.overlay().add_log(std::string("Pressed ") + name + ".", COLOR_GREEN);
        }
        env.log("All twelve were pressed. Save it in the emulator, and try them there with a game.", COLOR_BLUE);
    }
    //  (It does not look at the screen.)
    virtual void start_program_border_check(VideoStream&, FeedbackType) override{}

private:
    StaticTextOption HOW_TO;
    SimpleIntegerOption<uint8_t> SECONDS;
};

std::unique_ptr<GameConsole::ConsoleProgramInstance> DsButtons_Descriptor::make_instance(
    GameConsole::ConsoleSystemSession&
) const{
    return std::make_unique<DsButtons>();
}


}   //  namespace


void add_dual_screen_programs(std::vector<PanelEntry>& list){
    list.emplace_back(std::make_unique<DsButtons_Descriptor>());
    list.emplace_back("---- A real DS or 3DS ----");
    list.emplace_back(ThreeDS::make_ds_play());
}



}
}
}
