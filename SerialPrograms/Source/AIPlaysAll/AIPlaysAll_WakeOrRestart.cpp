/*  AIPlaysAll Wake or Restart the Switch
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstdlib>
#include <functional>
#include <vector>
#include <QImage>
#include "Common/Cpp/Concurrency/AsyncTask.h"
#include "Common/Cpp/ScopeExit.h"
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/ImageTools/ImageDiff.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/ImageTypes/ImageRGB32_Qt.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/Tools/GlobalThreadPools.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonFramework/VideoPipeline/VideoOverlay.h"
#include "CommonFramework/VideoPipeline/VideoSession.h"
#include "CommonFramework/VideoPipeline/VideoSourceDescriptor.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "CommonTools/VisualDetectors/BlackBorderDetector.h"
#include "Controllers/ControllerTypes.h"
#include "GameConsole/Framework/ConsoleSystemSession.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Inference/NintendoSwitch_HomeMenuDetector.h"
#include "NintendoSwitch/Programs/NintendoSwitch_GameEntry.h"
#include "AIPlaysAll_CaptureCards.h"
#include "AIPlaysAll_CardClaim.h"
#include "AIPlaysAll_WakeOrRestart.h"

namespace PokemonAutomation{
namespace AIPlaysAll{

using namespace NintendoSwitch;



//
//  The rules
//

WakePlan::WakePlan(WakeTask task, uint64_t try_ms)
    : m_task(task)
    , m_try_ms(try_ms)
{}

WakeStep WakePlan::next(uint64_t now_ms, WakePicture picture){
    m_came_back = m_came_back || (m_presses_dark > 0 && picture != WakePicture::NOTHING);
    if (picture == WakePicture::HOME_MENU){
        return m_task == WakeTask::WAKE ? WakeStep::AWAKE : WakeStep::RESTART_GAME;
    }

    const bool now_dark = picture == WakePicture::NOTHING;
    if (!m_started || m_dark != now_dark){
        m_started = true;
        m_dark = now_dark;
        m_since = now_ms;
        m_still_since = now_ms;
    }
    return now_dark ? dark(now_ms) : with_picture(now_ms, picture == WakePicture::MOVING);
}

WakeStep WakePlan::dark(uint64_t now_ms){
    if (now_ms - m_since < DARK_MS || now_ms < m_wait_until){
        return WakeStep::LOOK;
    }
    if (m_presses_dark == 0){
        m_dark_start = now_ms;
    }else if (m_task == WakeTask::RESTART ? m_presses_dark >= 2 : now_ms - m_dark_start >= m_try_ms){
        return WakeStep::NO_PICTURE;
    }
    m_presses_dark++;
    m_wait_until = now_ms + (m_presses_dark <= 5 ? WAKE_WAIT_MS : WAKE_WAIT_LATER_MS);
    return WakeStep::PRESS_HOME;
}

WakeStep WakePlan::with_picture(uint64_t now_ms, bool moves){
    if (moves){
        m_still_since = now_ms;
        m_moved = m_moved || m_presses > 0;
    }

    //  It was woken. The same button three times opens the lock screen, and B
    //  does no harm when there is none.
    if (m_presses_dark > 0 && !m_unlocked){
        m_unlocked = true;
        m_still_since = now_ms;
        m_wait_until = now_ms + UNLOCK_WAIT_MS;
        return WakeStep::PRESS_B;
    }
    if (now_ms < m_wait_until){
        return WakeStep::LOOK;
    }

    if (m_task == WakeTask::WAKE){
        if (moves){
            return WakeStep::AWAKE;
        }
        if (m_presses == 0 && now_ms - m_still_since < STILL_MS){
            return WakeStep::LOOK;
        }
    }

    if (m_presses == 0){
        m_picture_start = now_ms;
    }else if (m_presses >= LEAST_PRESSES && now_ms - m_picture_start >= m_try_ms){
        return m_moved ? WakeStep::NO_HOME_MENU : WakeStep::STUCK;
    }

    //  A lock screen or a message of the console may be in front of it.
    if (!m_cleared && (m_presses == 1 || m_presses == 2)){
        m_cleared = true;
        m_wait_until = now_ms + UNLOCK_WAIT_MS;
        return m_presses == 1 ? WakeStep::PRESS_B : WakeStep::PRESS_A;
    }
    m_cleared = false;
    m_presses++;
    m_wait_until = now_ms + HOME_WAIT_MS;
    return WakeStep::PRESS_HOME;
}



//
//  The picture
//

bool is_no_picture(const ImageViewRGB32& screen){
    if (!screen || is_black_all_over(screen) || looks_like_color_bars(to_QImage_ref(screen))){
        return true;
    }

    //  One colour, blue for example, with "No signal" on it.
    const ImageRGB32 small_picture = screen.scale_to(64, 36);
    const size_t total = small_picture.total_pixels();
    std::array<std::vector<int>, 3> channels;
    for (size_t y = 0; y < small_picture.height(); y++){
        for (size_t x = 0; x < small_picture.width(); x++){
            const uint32_t pixel = small_picture.pixel(x, y);
            for (size_t c = 0; c < 3; c++){
                channels[c].push_back((int)((pixel >> (8 * c)) & 0xff));
            }
        }
    }
    std::array<int, 3> middle{};
    for (size_t c = 0; c < 3; c++){
        std::vector<int> sorted = channels[c];
        std::nth_element(sorted.begin(), sorted.begin() + total / 2, sorted.end());
        middle[c] = sorted[total / 2];
    }
    size_t same = 0;
    for (size_t i = 0; i < total; i++){
        bool ok = true;
        for (size_t c = 0; c < 3; c++){
            ok = ok && std::abs(channels[c][i] - middle[c]) <= 20;
        }
        same += ok ? 1 : 0;
    }
    return same * 100 >= total * 95;
}


namespace{

//  A second and a half of the picture.
WakePicture look_at_picture(ConsoleHandle& console, CancellableScope& scope){
    //  The frame around what is chosen in a menu glows: that does not count.
    const double MOVES = 3;

    HomeMenuDetector home_menu(console, COLOR_RED);
    ImageRGB32 before;
    size_t nothing = 0;
    size_t home = 0;
    double most = 0;
    for (int c = 0; c < 5; c++){
        if (c != 0){
            scope.wait_for(std::chrono::milliseconds(350));
        }
        const VideoSnapshot screen = console.video().snapshot();
        if (!screen || is_no_picture(*screen.frame)){
            nothing++;
            home = 0;
            before = ImageRGB32();
            continue;
        }
        nothing = 0;
        home = home_menu.detect(*screen.frame) ? home + 1 : 0;
        ImageRGB32 now = screen->scale_to(160, 90);
        if (before){
            most = std::max(most, ImageMatch::pixel_RMSD(before, now));
        }
        before = std::move(now);
    }
    if (home >= 2){
        return WakePicture::HOME_MENU;
    }
    if (nothing >= 2){
        return WakePicture::NOTHING;
    }
    return most > MOVES ? WakePicture::MOVING : WakePicture::STILL;
}

}



//
//  What is said at the end
//

std::string wake_error(WakeStep end, WakeTask task, WakeConsole console, bool taken, uint32_t home_presses){
    const std::string presses = std::to_string(home_presses) + (home_presses == 1 ? " time" : " times");
    const std::string power_button =
        "hold its power button for at least 20 seconds, let go, and press it once to start the console. ";

    if (end == WakeStep::NO_PICTURE){
        std::string text =
            "HOME was pressed " + presses + ", and no picture came. The console sleeps, is switched off, or hangs on a "
            "black screen; or its picture does not reach the capture card.\n\n";
        if (console == WakeConsole::SWITCH2_BOARD_WAKES){
            text +=
                "The wireless Switch 2 board called the console each time, and that should wake it. Check that the board is "
                "paired with this console, and not more than 1 m (3 ft) away.";
        }else{
            text += "This board cannot wake a console: its firmware does not have that.";
        }
        if (console == WakeConsole::SWITCH2 || console == WakeConsole::UNKNOWN){
            text += " A Switch 2 that sleeps: start the program \"Wake the Switch 2\" (it needs a second ESP32), and then this one again.";
        }
        if (console == WakeConsole::SWITCH1 || console == WakeConsole::UNKNOWN){
            text +=
                " A Switch that sleeps wakes from its own power button, or from HOME on a Joy-Con or Pro Controller "
                "that is paired with it.";
        }
        text +=
            "\n\nIf that does not help, the console itself hangs: " + power_button +
            "Nobody can do that from a distance."
            "\n\nSo that it does not fall asleep again: System Settings > Sleep Mode on the console, and set Auto-Sleep "
            "for the TV to Never.";
        if (task == WakeTask::RESTART){
            text += " (With \"Wake it and start the game again\" this program tries it for longer.)";
        }
        return text;
    }

    if (end == WakeStep::STUCK){
        return
            "The picture stands still, and HOME does nothing (pressed " + presses + "). The console itself hangs.\n\n"
            "Only its power button helps, and somebody has to be there for that: " + power_button +
            "Switching off the power of its dock does not help: the console goes on with its battery."
            "\n\nIf the picture is not that of the console but \"No signal\" of the capture card, the console sleeps or is off." +
            (taken ? "" : "\n\nThe console did not take the last button either. If it does react to its own controller, check the cable between the board and the console.");
    }

    return
        "The picture moves, but HOME does not lead to the HOME menu (pressed " + presses + ")." +
        std::string(taken
            ? " The console takes the buttons, so the program may not see its HOME menu: check that the picture has the "
              "right colours and no black border."
            : " The console does not take the buttons: check the cable between the board and the console, or whether the board is still paired with it.");
}



//
//  Tests
//

namespace{

//  A made-up console for the rules: "seen" says what the picture shows, after
//  the presses so far. The steps as letters, with a look every 1.5 seconds.
struct PlanRun{
    std::string steps;
    WakeStep end = WakeStep::LOOK;
    uint64_t end_ms = 0;
};
PlanRun run_plan(WakePlan& plan, const std::function<WakePicture(uint64_t now_ms, const std::string& steps)>& seen){
    PlanRun result;
    for (uint64_t now = 0; now < 3600000; now += 1500){
        const WakeStep step = plan.next(now, seen(now, result.steps));
        switch (step){
        case WakeStep::LOOK:        break;
        case WakeStep::PRESS_HOME:  result.steps += "H"; break;
        case WakeStep::PRESS_B:     result.steps += "B"; break;
        case WakeStep::PRESS_A:     result.steps += "A"; break;
        default:
            result.end = step;
            result.end_ms = now;
            return result;
        }
    }
    return result;
}

class Test_WakeOrRestart_Plan : public UnitTest{
public:
    Test_WakeOrRestart_Plan()
        : UnitTest("AIPlaysAll::WakeOrRestart - the steps for a console that sleeps or hangs")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string failures;
        auto check = [&](bool ok, const std::string& what, const PlanRun& result){
            if (!ok){
                failures += what + ": steps \"" + result.steps + "\", end " + std::to_string((int)result.end) + " after " + std::to_string(result.end_ms) + " ms\n";
            }
        };
        const uint64_t MINUTE = 60000;

        //  Awake: nothing is pressed.
        for (WakePicture picture : {WakePicture::MOVING, WakePicture::HOME_MENU}){
            WakePlan plan(WakeTask::WAKE, MINUTE);
            const PlanRun result = run_plan(plan, [&](uint64_t, const std::string&){ return picture; });
            check(result.steps.empty() && result.end == WakeStep::AWAKE && result.end_ms == 0, "awake", result);
        }
        //  A game that fades to black for a moment.
        {
            WakePlan plan(WakeTask::WAKE, MINUTE);
            const PlanRun result = run_plan(plan, [](uint64_t now, const std::string&){
                return now < 4000 ? WakePicture::NOTHING : WakePicture::MOVING;
            });
            check(result.steps.empty() && result.end == WakeStep::AWAKE && !plan.came_back(), "a fade to black", result);
        }
        //  Asleep, and it wakes at the second HOME: the lock screen, then the
        //  HOME menu.
        for (WakeTask task : {WakeTask::WAKE, WakeTask::WAKE_AND_RESTART}){
            WakePlan plan(task, MINUTE);
            const PlanRun result = run_plan(plan, [](uint64_t, const std::string& steps){
                return steps.size() < 2 ? WakePicture::NOTHING
                    : steps.back() == 'B' ? WakePicture::HOME_MENU : WakePicture::STILL;
            });
            check(result.steps == "HHB" && plan.came_back() &&
                result.end == (task == WakeTask::WAKE ? WakeStep::AWAKE : WakeStep::RESTART_GAME), "asleep, and it wakes", result);
        }
        //  Somebody else wakes it after eight minutes, in the game that it was
        //  in.
        {
            WakePlan plan(WakeTask::WAKE_AND_RESTART, 10 * MINUTE);
            const PlanRun result = run_plan(plan, [](uint64_t now, const std::string& steps){
                return now < 8 * 60000 ? WakePicture::NOTHING
                    : steps.size() >= 2 && steps.substr(steps.size() - 2) == "BH" ? WakePicture::HOME_MENU : WakePicture::MOVING;
            });
            check(result.end == WakeStep::RESTART_GAME && result.end_ms > 8 * MINUTE && result.end_ms < 9 * MINUTE &&
                std::count(result.steps.begin(), result.steps.end(), 'H') < 25, "woken by somebody else", result);
        }
        //  Asleep, and nothing wakes it.
        {
            WakePlan plan(WakeTask::WAKE, MINUTE);
            const PlanRun result = run_plan(plan, [](uint64_t, const std::string&){ return WakePicture::NOTHING; });
            check(result.end == WakeStep::NO_PICTURE && result.end_ms >= MINUTE && result.end_ms < 2 * MINUTE && result.steps == "HHHHHH", "asleep for good", result);
            check(plan.home_presses() == result.steps.size(), "the presses are counted", result);
        }
        //  Only a restart: not long on a console without a picture.
        {
            WakePlan plan(WakeTask::RESTART, 30 * MINUTE);
            const PlanRun result = run_plan(plan, [](uint64_t, const std::string&){ return WakePicture::NOTHING; });
            check(result.end == WakeStep::NO_PICTURE && result.steps == "HH" && result.end_ms < MINUTE, "only a restart, without a picture", result);
        }
        //  A game that hangs, on a console that works.
        for (WakeTask task : {WakeTask::WAKE, WakeTask::WAKE_AND_RESTART, WakeTask::RESTART}){
            WakePlan plan(task, MINUTE);
            const PlanRun result = run_plan(plan, [](uint64_t, const std::string& steps){
                return steps.empty() ? WakePicture::STILL : WakePicture::HOME_MENU;
            });
            check(result.steps == "H" && result.end == (task == WakeTask::WAKE ? WakeStep::AWAKE : WakeStep::RESTART_GAME), "HOME solves it", result);
        }
        //  The same on a black screen.
        {
            WakePlan plan(WakeTask::RESTART, MINUTE);
            const PlanRun result = run_plan(plan, [](uint64_t, const std::string& steps){
                return steps.empty() ? WakePicture::NOTHING : WakePicture::HOME_MENU;
            });
            check(result.steps == "H" && result.end == WakeStep::RESTART_GAME && plan.came_back(), "a game that hangs on a black screen", result);
        }
        //  A lock screen that was there already, and a message with only OK.
        for (const std::string wanted : {"HB", "HBHA"}){
            WakePlan plan(WakeTask::WAKE, MINUTE);
            const PlanRun result = run_plan(plan, [&](uint64_t, const std::string& steps){
                return steps == wanted ? WakePicture::HOME_MENU : WakePicture::STILL;
            });
            check(result.steps == wanted && result.end == WakeStep::AWAKE, "something in front of it (" + wanted + ")", result);
        }
        //  A talk in a game that somebody plays: it stands still for some
        //  seconds, and then it moves.
        {
            WakePlan plan(WakeTask::WAKE, MINUTE);
            const PlanRun result = run_plan(plan, [](uint64_t now, const std::string&){
                return now < 5000 ? WakePicture::STILL : WakePicture::MOVING;
            });
            check(result.steps.empty() && result.end == WakeStep::AWAKE, "it only stood still for a moment", result);
        }
        //  The console hangs.
        for (WakeTask task : {WakeTask::WAKE, WakeTask::RESTART}){
            WakePlan plan(task, MINUTE);
            const PlanRun result = run_plan(plan, [](uint64_t, const std::string&){ return WakePicture::STILL; });
            check(result.end == WakeStep::STUCK && result.steps.substr(0, 6) == "HBHAHH" && result.end_ms >= MINUTE && result.end_ms < 2 * MINUTE,
                "the console hangs", result);
        }
        //  A game that goes on while HOME does nothing.
        {
            WakePlan plan(WakeTask::RESTART, MINUTE);
            const PlanRun result = run_plan(plan, [](uint64_t, const std::string&){ return WakePicture::MOVING; });
            check(result.end == WakeStep::NO_HOME_MENU && plan.home_presses() >= WakePlan::LEAST_PRESSES, "HOME is not heard", result);
        }
        //  A normal game, started again.
        {
            WakePlan plan(WakeTask::RESTART, MINUTE);
            const PlanRun result = run_plan(plan, [](uint64_t, const std::string& steps){
                return steps.empty() ? WakePicture::MOVING : WakePicture::HOME_MENU;
            });
            check(result.steps == "H" && result.end == WakeStep::RESTART_GAME && !plan.came_back(), "a normal game", result);
        }

        //  What it says: a Switch 2 has a program for it, the first one does not.
        auto says = [&](WakeConsole console, const std::string& what){
            return wake_error(WakeStep::NO_PICTURE, WakeTask::WAKE, console, false, 6).find(what) != std::string::npos;
        };
        if (!says(WakeConsole::SWITCH2, "Wake the Switch 2") || says(WakeConsole::SWITCH1, "Wake the Switch 2") ||
            !says(WakeConsole::SWITCH1, "paired with it") || says(WakeConsole::SWITCH2, "paired with it") ||
            !says(WakeConsole::UNKNOWN, "Wake the Switch 2") || !says(WakeConsole::UNKNOWN, "paired with it") ||
            !says(WakeConsole::SWITCH2_BOARD_WAKES, "should wake it") || says(WakeConsole::SWITCH2_BOARD_WAKES, "cannot wake")
        ){
            failures += "the advice for each console\n";
        }

        if (failures.empty()){
            return true;
        }
        return failures;
    }
};

class Test_WakeOrRestart_Picture : public UnitTest{
public:
    Test_WakeOrRestart_Picture()
        : UnitTest("AIPlaysAll::WakeOrRestart - a capture card without a picture of the console")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string failures;
        auto check = [&](bool ok, const std::string& what){
            if (!ok){
                failures += what + "\n";
            }
        };
        auto plain = [](uint32_t colour){
            ImageRGB32 image(640, 360);
            image.fill(colour);
            return image;
        };
        auto with_box = [&](uint32_t colour, uint32_t box, size_t width, size_t height){
            ImageRGB32 image = plain(colour);
            for (size_t y = 180 - height / 2; y < 180 + height / 2; y++){
                for (size_t x = 320 - width / 2; x < 320 + width / 2; x++){
                    image.pixel(x, y) = box;
                }
            }
            return image;
        };
        check(is_no_picture(ImageRGB32()), "no picture at all");
        check(is_no_picture(plain(0xff000000)), "black");
        check(is_no_picture(plain(0xff101010)), "black of a card with the other range");
        check(is_no_picture(plain(0xff0000c0)), "blue");
        check(is_no_picture(with_box(0xff000000, 0xffffffff, 120, 24)), "\"No signal\" on black");
        check(is_no_picture(with_box(0xff0000c0, 0xffffffff, 120, 24)), "\"No signal\" on blue");
        ImageRGB32 bars(640, 360);
        const uint32_t colours[] = {0xffffffff, 0xffffff00, 0xff00ffff, 0xff00ff00, 0xffff00ff, 0xffff0000, 0xff0000ff, 0xff000000};
        for (size_t y = 0; y < 360; y++){
            for (size_t x = 0; x < 640; x++){
                bars.pixel(x, y) = colours[x / 80];
            }
        }
        check(is_no_picture(bars), "colour bars");

        check(!is_no_picture(with_box(0xff2d2d2d, 0xffebebeb, 400, 200)), "a page of the console with something on it");
        ImageRGB32 scene(640, 360);
        for (size_t y = 0; y < 360; y++){
            for (size_t x = 0; x < 640; x++){
                scene.pixel(x, y) = y < 160 ? 0xff80b0ff : (x / 40 + y / 40) % 2 == 0 ? 0xff308040 : 0xff409050;
            }
        }
        check(!is_no_picture(scene), "a sky above a field");

        if (failures.empty()){
            return true;
        }
        return failures;
    }
};

}

void add_tests_WakeOrRestart(UnitTestDatabase& database){
    database.add<Test_WakeOrRestart_Plan>();
    database.add<Test_WakeOrRestart_Picture>();
}



//
//  The program
//

WakeOrRestart_Descriptor::WakeOrRestart_Descriptor()
    : SingleSwitchProgramDescriptor(
        "NintendoSwitch:WakeOrRestart",
        "Nintendo Switch", "Wake or Restart the Switch",
        "",
        "From a distance: get a Switch out of a game that hangs, and start the game again.",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_NoRestrictions,
        FeedbackType::REQUIRED,
        AllowCommandsWhenRunning::DISABLE_COMMANDS
    )
{}

WakeOrRestart::WakeOrRestart()
    : HOW_TO(
        "<b>For when you are away and the Switch does not go on.</b> The program looks at the picture and does the "
        "least that helps: HOME, the lock screen, the HOME menu and, if you want, the game again. It says in the log "
        "what it sees, and sends a message with a picture at the end if you turned on messages.<br><br>"
        "<b>A console that sleeps:</b> an ordinary board cannot wake it, because its firmware does not have that. A "
        "Switch 2 does wake from a board with <i>Wireless Switch 2 Board</i>, or with a second board: use <i>Wake the "
        "Switch 2</i> first. A Switch only wakes from its power button, or from HOME on a Joy-Con or Pro Controller that "
        "is paired with it. This program takes over as soon as there is a picture. Better is to keep it awake: System "
        "Settings &gt; Sleep Mode on the console, and Auto-Sleep for the TV on Never.<br><br>"
        "<b>A console that hangs</b> and does not listen to HOME: only holding its power button helps. No program can "
        "do that.<br><br>"
        "Starting the game again loses what was not saved.<br><br>"
        "Experimental: not tried on a real console yet."
    )
    , TASK(
        "<b>What to do:</b>",
        {
            {WakeTask::WAKE, "wake", "Only wake it, or get out of a game that hangs"},
            {WakeTask::WAKE_AND_RESTART, "wake-and-restart", "Wake it and start the game again"},
            {WakeTask::RESTART, "restart", "Start the game again"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        WakeTask::WAKE_AND_RESTART
    )
    , MINUTES(
        "<b>How long to try (minutes):</b><br>A longer time only helps when somebody, or <i>Wake the Switch 2</i>, "
        "wakes the console in the meantime.",
        LockMode::LOCK_WHILE_RUNNING,
        1, 1, 720
    )
    , GAME_SLOT(
        "<b>Game to start:</b><br>0 = the game that was running, or the one that is chosen in the HOME menu. "
        "1 = the first game from the left, 2 = the second, and so on.",
        LockMode::LOCK_WHILE_RUNNING,
        0, 0, 12
    )
    , USER_SLOT(
        "<b>User:</b><br>1 = the first user from the left, 2 = the second, and so on. 0 = <i>User Profile Position</i> "
        "of the Nintendo Switch Settings.",
        LockMode::LOCK_WHILE_RUNNING,
        0, 0, 8
    )
    , NOTIFICATIONS({
        &NOTIFICATION_PROGRAM_FINISH,
        &NOTIFICATION_ERROR_FATAL,
    })
{
    PA_ADD_STATIC(HOW_TO);
    PA_ADD_OPTION(TASK);
    PA_ADD_OPTION(MINUTES);
    PA_ADD_OPTION(GAME_SLOT);
    PA_ADD_OPTION(USER_SLOT);
    PA_ADD_OPTION(NOTIFICATIONS);
}


void WakeOrRestart::run_start_program_checks(const ProgramDescriptor&, ProgramEnvironment& env){
    VideoStream& stream = static_cast<SingleSwitchProgramEnvironment&>(env).console;
    //  The other checks stop at a black picture, or at none.
    if (stream.video().snapshot()){
        return;
    }
    const std::string missing = missing_card_text(stream.video());
    if (!missing.empty()){
        throw UserSetupError(stream.logger(), missing);
    }
    const QString in_use = CardClaim::recently_refused();
    if (!in_use.isEmpty()){
        throw UserSetupError(stream.logger(), in_use.toStdString());
    }
    //  (Another card can be without a picture because the console sleeps.)
    const std::shared_ptr<const VideoSourceDescriptor> source =
        static_cast<SingleSwitchProgramEnvironment&>(env).console.system_session().video().descriptor();
    if (source == nullptr || source->type == VideoSourceType::None){
        throw UserSetupError(
            stream.logger(),
            "This program looks at the picture of the console, and no capture card is chosen. "
            "Click on the name of the card below the picture, pick it, and press Start again."
        );
    }
}


namespace{

//  False: "command" was not done after "limit", and was stopped.
bool run_with_limit(
    ProControllerContext& context, std::chrono::milliseconds limit,
    const std::function<void(ProControllerContext& context)>& command
){
    ProControllerContext subcontext(context, context.controller());
    bool done = false;
    {
        const AsyncTask timer = GlobalThreadPools::unlimited_normal().dispatch_now_blocking([&]{
            try{
                subcontext.wait_for(limit);
            }catch (...){
                //  The command was done first, or the program is stopped.
                return;
            }
            subcontext.cancel(nullptr);
        });
        ScopeExit stop_timer([&]{ subcontext.cancel(nullptr); });
        try{
            command(subcontext);
            subcontext.wait_for_all_requests();
            done = true;
        }catch (OperationCancelledException&){}
    }
    context.throw_if_cancelled();
    return done;
}

//  False: the console did not take it (all of them).
bool press(ProControllerContext& context, Button button, int times){
    //  Not long after its time: from a second on, ButtonWatch counts it as a
    //  button that the console does not take, and ends the program.
    const Milliseconds one(400);
    return run_with_limit(
        context, one * times + Milliseconds(700),
        [&](ProControllerContext& subcontext){
            for (int c = 0; c < times; c++){
                pbf_press_button(subcontext, button, Milliseconds(160), one - Milliseconds(160));
            }
        }
    );
}

WakeConsole console_of(ConsoleHandle& console){
    switch (console.system_session().controller(0).controller_type()){
    case ControllerType::NintendoSwitch2_WirelessProController:
        return WakeConsole::SWITCH2_BOARD_WAKES;
    case ControllerType::NintendoSwitch2_WiredProController:
        return WakeConsole::SWITCH2;
    default:
        break;
    }
    const ConsoleType type = console.state().console_type();
    return is_switch1(type) ? WakeConsole::SWITCH1 : is_switch2(type) ? WakeConsole::SWITCH2 : WakeConsole::UNKNOWN;
}

//  A game that starts: the update question, the user, a check of the license.
const std::chrono::minutes RESTART_LIMIT(5);

}


void WakeOrRestart::restart_game(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    ConsoleHandle& console = env.console;
    const bool started = run_with_limit(context, RESTART_LIMIT, [&](ProControllerContext& subcontext){
        env.log("Closing the game...", COLOR_BLUE);
        close_game_from_home(console, subcontext);
        env.log("Starting the game...", COLOR_BLUE);
        start_game_from_home(console, subcontext, true, GAME_SLOT, USER_SLOT);
    });
    if (!started){
        OperationFailedExceptionWithScreenshot::fire(
            ErrorReportMode::NO_ERROR_REPORT,
            "The console is awake, but the game did not start within " +
                std::to_string(RESTART_LIMIT.count()) + " minutes. The picture shows where it stopped.",
            console
        );
    }

    //  A game that stops at once, or one that the console may not start. (The
    //  check of a license shows the HOME menu for some seconds too.)
    HomeMenuWatcher home_menu(console, false, COLOR_RED, std::chrono::milliseconds(8000));
    if (wait_until(console, context, std::chrono::milliseconds(20000), {home_menu}) == 0){
        OperationFailedExceptionWithScreenshot::fire(
            ErrorReportMode::NO_ERROR_REPORT,
            "The console is awake, but the game went back to the HOME menu right after it was started.",
            console
        );
    }
}

void WakeOrRestart::program(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    ConsoleHandle& console = env.console;
    const WakeTask task = TASK;
    auto say = [&](const std::string& text, Color color){
        env.log(text, color);
        console.overlay().add_log(text, color);
    };
    auto finish = [&](const std::string& text){
        say(text, COLOR_GREEN);
        const VideoSnapshot screen = console.video().snapshot();
        send_program_finished_notification(
            env, NOTIFICATION_PROGRAM_FINISH, text,
            screen ? ImageViewRGB32(*screen.frame) : ImageViewRGB32()
        );
    };

    WakePlan plan(task, (uint64_t)(uint16_t)MINUTES * 60000);
    //  (Not the clock of the computer: that one can be set back.)
    const std::chrono::steady_clock::time_point start = std::chrono::steady_clock::now();
    bool first = true;
    bool taken = true;
    WakePicture last = WakePicture::NOTHING;
    while (true){
        const WakePicture picture = look_at_picture(console, context);
        if (first || picture != last){
            switch (picture){
            case WakePicture::NOTHING:      say("No picture of the console.", COLOR_ORANGE); break;
            case WakePicture::STILL:        say("The picture stands still.", COLOR_ORANGE); break;
            case WakePicture::MOVING:       say("The picture moves.", COLOR_BLUE); break;
            case WakePicture::HOME_MENU:    say("The HOME menu.", COLOR_BLUE); break;
            }
            first = false;
            last = picture;
        }

        const bool back_before = plan.came_back();
        const WakeStep step = plan.next(
            (uint64_t)std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start).count(),
            picture
        );
        if (plan.came_back() && !back_before){
            //  (Worth to know: no tester has seen a board wake a console yet.)
            say("There is a picture again, after pressing HOME " + std::to_string(plan.home_presses()) + "x.", COLOR_GREEN);
        }

        switch (step){
        case WakeStep::LOOK:
            break;
        case WakeStep::PRESS_HOME:
            say("Pressing HOME (" + std::to_string(plan.home_presses()) + ")...", COLOR_BLUE);
            taken = press(context, BUTTON_HOME, 1);
            break;
        case WakeStep::PRESS_B:
            say("Pressing B three times, for the lock screen...", COLOR_BLUE);
            taken = press(context, BUTTON_B, 3);
            break;
        case WakeStep::PRESS_A:
            say("Pressing A, for a message of the console...", COLOR_BLUE);
            taken = press(context, BUTTON_A, 1);
            break;
        case WakeStep::RESTART_GAME:
            restart_game(env, context);
            finish(plan.came_back() ? "There is a picture again, and the game was started again." : "The game was started again.");
            return;
        case WakeStep::AWAKE:
            finish(
                picture == WakePicture::HOME_MENU
                    ? "The console is awake, and shows the HOME menu."
                    : "The console is awake: the picture moves."
            );
            return;
        case WakeStep::NO_PICTURE:
            throw UserSetupError(env.logger(), wake_error(step, task, console_of(console), taken, plan.home_presses()));
        case WakeStep::STUCK:
        case WakeStep::NO_HOME_MENU:
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::NO_ERROR_REPORT,
                wake_error(step, task, console_of(console), taken, plan.home_presses()),
                console
            );
        }
        if ((step == WakeStep::PRESS_HOME || step == WakeStep::PRESS_B || step == WakeStep::PRESS_A) && !taken){
            env.log("The console did not take that button.", COLOR_ORANGE);
        }
    }
}


}
}
