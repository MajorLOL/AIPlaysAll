/*  System Sleep Tests
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 */

#include <algorithm>
#include <chrono>
#include <string>
#include <thread>
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "SystemSleep.h"
#include "SystemSleep_Tests.h"

namespace PokemonAutomation{


//  Two parts of the program that ask at the same time, such as the switch "Keep
//  the screen on" and a program that runs: when one ends, the other one's request
//  must still hold. This asks the system itself, for a moment.
class Test_SystemSleep_Requests : public UnitTest{
public:
    Test_SystemSleep_Requests()
        : UnitTest("SystemSleep: a state holds as long as somebody asks for it")
    {}

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        //  The program itself may be asking already.
        const SleepSuppress before = SystemSleepController::instance().current_state();
        const SleepSuppress no_sleep = std::max(before, SleepSuppress::NO_SLEEP);

        SleepSuppressScope screen(SleepSuppress::SCREEN_ON);
        if (!becomes(SleepSuppress::SCREEN_ON)){
            return {UnitTestResult::SKIPPED, "This system does not let the program keep the screen on."};
        }
        SleepSuppressScope program(SleepSuppress::NO_SLEEP);
        if (!becomes(SleepSuppress::SCREEN_ON)){
            return "The screen did not stay on when a program started.";
        }
        program = SleepSuppress::NONE;
        if (!becomes(SleepSuppress::SCREEN_ON)){
            return "The screen did not stay on when the program ended.";
        }
        program = SleepSuppress::SCREEN_ON;
        program = SleepSuppress::NONE;
        if (!becomes(SleepSuppress::SCREEN_ON)){
            return "The screen did not stay on when the second of two requests for it ended.";
        }
        screen = SleepSuppress::NONE;
        if (!becomes(before)){
            return "The last request ended, and the screen stayed on.";
        }

        program = SleepSuppress::NO_SLEEP;
        if (!becomes(no_sleep)){
            return {UnitTestResult::SKIPPED, "This system does not let the program keep the computer awake."};
        }
        screen = SleepSuppress::SCREEN_ON;
        if (!becomes(SleepSuppress::SCREEN_ON)){
            return "The screen did not stay on when that was asked for while a program ran.";
        }
        screen = SleepSuppress::NONE;
        if (!becomes(no_sleep)){
            return "The computer did not stay awake when only the program was left.";
        }
        program = SleepSuppress::NONE;
        if (!becomes(before)){
            return "The program ended, and the computer stayed awake.";
        }
        return true;
    }

private:
    //  Windows and Linux do it on a thread of their own. So give it time, and
    //  then see if it stays that way.
    static bool becomes(SleepSuppress state){
        const SystemSleepController& controller = SystemSleepController::instance();
        const auto until = std::chrono::steady_clock::now() + std::chrono::seconds(5);
        while (controller.current_state() != state){
            if (std::chrono::steady_clock::now() > until){
                return false;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        return controller.current_state() == state;
    }
};


void add_tests_SystemSleep(UnitTestDatabase& database){
    database.add<Test_SystemSleep_Requests>();
}



}
