/*  AIPlaysAll Forza Horizon: driving on its own
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <atomic>
#include <string>
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"
#include "AIPlaysAll_VirtualPad.h"
#include "AIPlaysAll_Forza.h"

namespace PokemonAutomation{
namespace AIPlaysAll{

using namespace NintendoSwitch;



void add_forza_programs(std::vector<PanelEntry>& list){
    list.emplace_back("---- Forza Horizon ----");
    list.emplace_back(std::make_unique<ForzaDrive_Descriptor>());
}


std::vector<uint32_t> forza_drive_parts(uint32_t minutes, uint32_t restart_every){
    std::vector<uint32_t> parts;
    if (minutes == 0){
        return parts;
    }
    if (restart_every == 0 || restart_every >= minutes){
        parts.push_back(minutes);
        return parts;
    }
    uint32_t left = minutes;
    while (left > 0){
        const uint32_t part = left < restart_every ? left : restart_every;
        parts.push_back(part);
        left -= part;
    }
    return parts;
}


ForzaDrive_Descriptor::ForzaDrive_Descriptor()
    : SingleSwitchProgramDescriptor(
        "ForzaHorizon:DriveOnItsOwn",
        "Forza Horizon", "Drive on its own",
        "",
        "Hold the throttle and the stick on a track made to be driven unattended, for as long as you set.",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_NoRestrictions,
        FeedbackType::NONE,
        AllowCommandsWhenRunning::DISABLE_COMMANDS
    )
{}

struct ForzaDrive_Descriptor::Stats : public StatsTracker{
    Stats()
        : minutes(m_stats["Minutes"])
        , restarts(m_stats["Restarts"])
    {
        m_display_order.emplace_back("Minutes");
        m_display_order.emplace_back("Restarts");
    }

    std::atomic<uint64_t>& minutes;
    std::atomic<uint64_t>& restarts;
};
std::unique_ptr<StatsTracker> ForzaDrive_Descriptor::make_stats() const{
    return std::unique_ptr<StatsTracker>(new Stats());
}
std::unique_ptr<GameConsole::ConsoleProgramInstance> ForzaDrive_Descriptor::make_instance(
    GameConsole::ConsoleSystemSession&
) const{
    return std::make_unique<ForzaDrive>();
}


ForzaDrive::ForzaDrive()
    : HOW_TO(
        "<b>Before you start:</b> on the PC, Steam takes the wired board as a gamepad; without a board there is "
        "PC: Virtual Controller (the console \"Steam Deck and PC\" in the setup shows both). In Forza Horizon, RT is "
        "the throttle and the left stick steers. Start a "
        "track that is made to be driven unattended (in EventLab, an \"AFK\" map: the car goes round with the "
        "throttle held), and start this program once the car drives. It holds RT and the left stick where you "
        "set it. When the race ends after a while and has to be started again, set how often, and how many "
        "presses of A that takes.<br><br>"
        "Experimental: not tried on a PC yet. The program does not look at the screen: try a few minutes first, "
        "and keep the game in the front (a game in the back gets no pad)."
    )
    , MINUTES(
        "<b>Minutes:</b><br>How long to drive.",
        LockMode::LOCK_WHILE_RUNNING,
        60, 1, 1440
    )
    , STEER(
        "<b>Steering (-100 to 100):</b><br>Where the left stick is held: 0 straight ahead, -100 fully left, "
        "100 fully right. Most AFK maps need 0 or a little to one side.",
        LockMode::LOCK_WHILE_RUNNING,
        0, -100, 100
    )
    , RESTART_EVERY(
        "<b>Start the race again every (minutes):</b><br>0: never (a track that goes on for ever).",
        LockMode::LOCK_WHILE_RUNNING,
        0, 0, 1440
    )
    , RESTART_PRESSES(
        "<b>A to start again:</b><br>How many presses of A from the end of a race to the next start.",
        LockMode::LOCK_WHILE_RUNNING,
        4, 1, 30
    )
    , RESTART_MS(
        "<b>Wait after each A (ms):</b>",
        LockMode::LOCK_WHILE_RUNNING,
        3000, 200, 30000
    )
{
    PA_ADD_STATIC(HOW_TO);
    PA_ADD_OPTION(MINUTES);
    PA_ADD_OPTION(STEER);
    PA_ADD_OPTION(RESTART_EVERY);
    PA_ADD_OPTION(RESTART_PRESSES);
    PA_ADD_OPTION(RESTART_MS);
}

void ForzaDrive::program(SingleSwitchProgramEnvironment& env, CancellableScope& scope){
    ForzaDrive_Descriptor::Stats& stats = env.current_stats<ForzaDrive_Descriptor::Stats>();
    if (env.console.controller().controller_class() != ControllerClass::NintendoSwitch_ProController){
        throw UserSetupError(env.logger(), "Drive on its own plays a whole pad: pick NS1: Wired Controller or a Pro Controller.");
    }

    const std::vector<uint32_t> parts = forza_drive_parts((uint16_t)MINUTES, (uint16_t)RESTART_EVERY);
    const JoystickPosition stick{(double)(int16_t)STEER / 100.0, 0};
    const JoystickPosition center{0, 0};
    env.log(
        "Driving for " + std::to_string((uint16_t)MINUTES) + " minutes, the stick at " +
        std::to_string((int16_t)STEER) + (parts.size() > 1 ? ", starting again " + std::to_string(parts.size() - 1) + " times." : "."),
        COLOR_BLUE
    );

    //  The virtual controller is an Xbox one: the buttons go by their places,
    //  and its A is the lowest one.
    ProController& controller = env.console.controller<ProController>();
    const Button button_a = dynamic_cast<ProController_VirtualPad*>(&controller) != nullptr ? BUTTON_B : BUTTON_A;

    ProControllerContext context(scope, controller);
    for (size_t part = 0; part < parts.size(); part++){
        if (part > 0){
            //  The race is over: let go, and A through the results to the start.
            pbf_controller_state(context, BUTTON_NONE, DPAD_NONE, center, center, Milliseconds(500));
            for (uint8_t press = 0; press < (uint8_t)RESTART_PRESSES; press++){
                pbf_press_button(context, button_a, Milliseconds(100), Milliseconds((uint16_t)RESTART_MS));
            }
            context.wait_for_all_requests();
            stats.restarts++;
            env.update_stats();
        }
        //  The throttle and the stick, a minute at a time (so that the count
        //  goes up as it drives).
        for (uint32_t minute = 0; minute < parts[part]; minute++){
            for (int chunk = 0; chunk < 6; chunk++){
                pbf_controller_state(context, BUTTON_ZR, DPAD_NONE, stick, center, Milliseconds(10000));
            }
            context.wait_for_all_requests();
            stats.minutes++;
            env.update_stats();
        }
    }
    pbf_controller_state(context, BUTTON_NONE, DPAD_NONE, center, center, Milliseconds(200));
    context.wait_for_all_requests();
    env.log("The drive is over.", COLOR_BLUE);
}


namespace{

class Test_Forza : public UnitTest{
public:
    Test_Forza()
        : UnitTest("AIPlaysAll::Forza - the drive in parts")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string failures;
        auto check = [&](bool ok, const std::string& what){
            if (!ok){
                failures += what + "\n";
            }
        };
        check(forza_drive_parts(0, 10).empty(), "no minutes, no drive");
        check(forza_drive_parts(60, 0) == std::vector<uint32_t>{60}, "never started again");
        check(forza_drive_parts(60, 90) == std::vector<uint32_t>{60}, "a restart after the end is none");
        check(forza_drive_parts(60, 20) == std::vector<uint32_t>({20, 20, 20}), "three parts of twenty");
        check(forza_drive_parts(50, 20) == std::vector<uint32_t>({20, 20, 10}), "the last part is shorter");
        if (failures.empty()){
            return true;
        }
        return failures;
    }
};

}

void add_tests_Forza(UnitTestDatabase& database){
    database.add<Test_Forza>();
}



}
}
