/*  Size Checker
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "CommonTools/StartupChecks/VideoResolutionCheck.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Programs/NintendoSwitch_GameEntry.h"
#include "Pokemon/Pokemon_Strings.h"
#include "VideoGames/PokemonSV/Inference/Dialogs/PokemonSV_DialogDetector.h"
#include "VideoGames/PokemonSV/Inference/Overworld/PokemonSV_OverworldDetector.h"
#include "VideoGames/PokemonSV/Inference/Boxes/PokemonSV_BoxDetection.h"
#include "VideoGames/PokemonSV/Inference/Boxes/PokemonSV_BoxEggDetector.h"
#include "VideoGames/PokemonSV/Programs/Boxes/PokemonSV_BoxRoutines.h"
#include "VideoGames/PokemonSV/Programs/PokemonSV_MenuNavigation.h"
#include "PokemonSV_SizeChecker.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSV{

using namespace Pokemon;


SizeChecker_Descriptor::SizeChecker_Descriptor()
    : SingleSwitchProgramDescriptor(
        "PokemonSV:SizeChecker",
        STRING_POKEMON + " SV", "Size Checker",
        "Programs/PokemonSV/SizeChecker.html",
        "Check boxes of " + STRING_POKEMON + " for size marks.",
        PanelQualityStanding::OFFICIAL,
        ProgramControllerClass::StandardController_NoRestrictions,
        FeedbackType::REQUIRED,
        AllowCommandsWhenRunning::DISABLE_COMMANDS
    )
{}
struct SizeChecker_Descriptor::Stats : public StatsTracker{
    Stats()
        : m_boxes(m_stats["Boxes Checked"])
        , m_checked(m_stats["Checked"])
        , m_empty(m_stats["Empty Slots"])
        , m_eggs(m_stats["Eggs"])
        , m_mark(m_stats["Mark/Ribbon"])
    {
        m_display_order.emplace_back("Boxes Checked");
        m_display_order.emplace_back("Checked");
        m_display_order.emplace_back("Empty Slots");
        m_display_order.emplace_back("Eggs");
        m_display_order.emplace_back("Mark/Ribbon");
    }
    std::atomic<uint64_t>& m_boxes;
    std::atomic<uint64_t>& m_checked;
    std::atomic<uint64_t>& m_empty;
    std::atomic<uint64_t>& m_eggs;
    std::atomic<uint64_t>& m_mark;
};
std::unique_ptr<StatsTracker> SizeChecker_Descriptor::make_stats() const{
    return std::unique_ptr<StatsTracker>(new Stats());
}



SizeChecker::SizeChecker()
    : GO_HOME_WHEN_DONE(false)
    , BOXES_TO_CHECK(
        "<b>Number of Boxes to Check:</b>",
        LockMode::LOCK_WHILE_RUNNING,
        2, 1, 32
    )
    , STOP_AFTER_MARKS(
        "<b>Stop after this many marks:</b><br>0 checks all the boxes.",
        LockMode::UNLOCK_WHILE_RUNNING,
        0, 0, 960
    )
    , NOTIFICATION_MARK("Mark/Ribbon Given", true, false, ImageAttachmentMode::JPG, { "Notifs" })
    , NOTIFICATIONS({
        &NOTIFICATION_MARK,
        &NOTIFICATION_PROGRAM_FINISH,
        &NOTIFICATION_ERROR_FATAL,
    })
{
    PA_ADD_OPTION(GO_HOME_WHEN_DONE);
    PA_ADD_OPTION(BOXES_TO_CHECK);
    PA_ADD_OPTION(STOP_AFTER_MARKS);
    PA_ADD_OPTION(NOTIFICATIONS);
}


namespace{

//  AIPlaysAll: Where a Pokemon is, counted from 1. Nobody reads the number of the
//  box, so box 1 is the one that was open at the start.
std::string slot_to_str(uint8_t box, uint8_t row, uint8_t col){
    return "box " + std::to_string(box + 1) + ", row " + std::to_string(row + 1) + ", column " + std::to_string(col + 1);
}

//  AIPlaysAll: The list for the end of the program. A notification only has room
//  for a part of a long list. The log has every one of them.
std::string marked_slots_to_str(const std::vector<std::string>& slots, size_t max_slots){
    if (slots.empty()){
        return "No marks or ribbons given.";
    }
    std::string str = "Marks/ribbons given: " + std::to_string(slots.size()) + ". Box 1 is the box that was open at the start.";
    for (size_t c = 0; c < slots.size() && c < max_slots; c++){
        str += "\n" + slots[c];
    }
    if (slots.size() > max_slots){
        str += "\nand " + std::to_string(slots.size() - max_slots) + " more, see the log.";
    }
    return str;
}

}


void SizeChecker::enter_check_mode(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    env.console.log("Enter box mode to check size...");
    WallClock start = current_time();

    while (true){
        if (current_time() - start > std::chrono::minutes(2)){
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::SEND_ERROR_REPORT,
                "enter_check_mode(): Failed to enter box mode after 2 minutes.",
                env.console
            );
        }
        
        AdvanceDialogWatcher dialog(COLOR_GREEN);
        OverworldWatcher overworld(env.console, COLOR_CYAN);
        GradientArrowWatcher prompt(COLOR_YELLOW, GradientArrowType::RIGHT, {0.72, 0.55, 0.05, 0.08});
        BoxWatcher box(COLOR_BLUE);
        
        context.wait_for_all_requests();

        int ret = wait_until(
            env.console, context,
            std::chrono::seconds(60),
            {dialog, overworld, prompt, box}
        );
        context.wait_for(std::chrono::milliseconds(100));

        switch (ret){

        case 0: // dialog
        case 1: // overworld
        case 2: // prompt
            pbf_press_button(context, BUTTON_A, 160ms, 40ms);
            continue;
        case 3: // box
            return;

        default:
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::SEND_ERROR_REPORT,
                "enter_check_mode(): No recognized state after 60 seconds.",
                env.console
            );
        }
    }

}



bool SizeChecker::exit_check_mode(
    SingleSwitchProgramEnvironment& env, ProControllerContext& context,
    VideoSnapshot screen, const std::string& slot
){
    SizeChecker_Descriptor::Stats& stats = env.current_stats<SizeChecker_Descriptor::Stats>();
    env.console.log("Check size and exit box mode...");
    WallClock start = current_time();
    bool marked = false;

    while (true){
        if (current_time() - start > std::chrono::minutes(2)){
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::SEND_ERROR_REPORT,
                "exit_check_mode(): Failed to exit box mode after 2 minutes.",
                env.console
            );
        }

        DialogBoxWatcher ribbon(COLOR_GREEN, true, std::chrono::milliseconds(250), DialogType::DIALOG_BLACK);
        DialogBoxWatcher dialog(COLOR_GREEN, true, std::chrono::milliseconds(250), DialogType::DIALOG_WHITE);
        OverworldWatcher overworld(env.console, COLOR_CYAN);
        
        context.wait_for_all_requests();

        int ret = wait_until(
            env.console, context,
            std::chrono::seconds(60),
            {ribbon, dialog, overworld}
        );
        context.wait_for(std::chrono::milliseconds(100));

        switch (ret){

        case 0: // ribbon
            stats.m_mark++;
            env.update_stats();
            marked = true;
            env.log("Mark/Ribbon given: " + slot, COLOR_BLUE);

            send_program_notification(
                env, NOTIFICATION_MARK,
                COLOR_ORANGE, "Mark/Ribbon Given",
                {{"Slot", slot}}, "",
                screen
            );
        case 1: // dialog
            pbf_press_button(context, BUTTON_A, 160ms, 40ms);
            continue;
        case 2: // overworld
            return marked;

        default:
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::SEND_ERROR_REPORT,
                "exit_check_mode(): No recognized state after 60 seconds.",
                env.console
            );
        }

    }

}



void SizeChecker::program(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    assert_16_9_720p_min(env.logger(), env.console);

    SizeChecker_Descriptor::Stats& stats = env.current_stats<SizeChecker_Descriptor::Stats>();

    //  Connect the controller.
    require_player(env.console, context, BUTTON_L);

    //  AIPlaysAll: Where the marks are, and whether there are enough of them.
    std::vector<std::string> marked_slots;
    bool stop = false;

    // Loop through boxes.
    for (uint8_t box = 0; box < BOXES_TO_CHECK && !stop; box++){
        enter_check_mode(env, context);
        context.wait_for_all_requests();

        if (box > 0){
            move_to_right_box(context);
        }
        context.wait_for_all_requests();

        // Loop through the rows and columns.
        for (uint8_t row = 0; row < 5 && !stop; row++){
            for (uint8_t col = 0; col < 6 && !stop; col++){
                enter_check_mode(env, context);
                context.wait_for_all_requests();
                move_box_cursor(env.program_info(), env.console, context, BoxCursorLocation::SLOTS, row, col);

                SomethingInBoxSlotDetector sth_in_box_detector(COLOR_RED);
                BoxCurrentEggDetector egg_detector;
                VideoOverlaySet overlays(env.console.overlay());
                sth_in_box_detector.make_overlays(overlays);
                egg_detector.make_overlays(overlays);
                context.wait_for_all_requests();

                VideoSnapshot screen = env.console.video().snapshot();

                if (!sth_in_box_detector.detect(screen)){
                    env.console.log("Detected empty cell.");
                    stats.m_empty++;
                    env.update_stats();
                    continue;
                }

                if (egg_detector.detect(screen)){
                    env.console.log("Detected egg in cell.");
                    stats.m_eggs++;
                    env.update_stats();
                    continue;
                }
                context.wait_for_all_requests();

                // Initiate size checking prompt.
                DialogBoxWatcher dialog(COLOR_GREEN, true, std::chrono::milliseconds(250), DialogType::DIALOG_WHITE);
                int ret = run_until<ProControllerContext>(
                    env.console, context,
                    [](ProControllerContext& context){
                        for (size_t c = 0; c < 10; c++){
                            pbf_press_button(context, BUTTON_A, 160ms, 840ms);
                        }
                    },
                    {dialog}
                );
                if (ret < 0){
                    OperationFailedExceptionWithScreenshot::fire(
                        ErrorReportMode::SEND_ERROR_REPORT,
                        "Unable to initiate check after 10 A presses.",
                        env.console
                    );
                }
                context.wait_for_all_requests();

                const std::string slot = slot_to_str(box, row, col);
                if (exit_check_mode(env, context, screen, slot)){
                    marked_slots.emplace_back(slot);
                    const uint16_t limit = STOP_AFTER_MARKS;
                    stop = limit != 0 && marked_slots.size() >= limit;
                }
                context.wait_for_all_requests();

                stats.m_checked++;
                env.update_stats();
            }
        }

        if (stop){
            env.log("Found enough marks. Stopping...");
            break;
        }

        stats.m_boxes++;
        env.update_stats();
    }

    // handle last box space being empty
    press_Bs_to_back_to_overworld(env.program_info(), env.console, context);

    env.log(marked_slots_to_str(marked_slots, marked_slots.size()), COLOR_BLUE);
    send_program_finished_notification(
        env, NOTIFICATION_PROGRAM_FINISH,
        marked_slots_to_str(marked_slots, 20)
    );
    GO_HOME_WHEN_DONE.run_end_of_program(context);
}




namespace{

class Test_SizeCheckerSlots : public UnitTest{
public:
    Test_SizeCheckerSlots()
        : UnitTest("PokemonSV::SizeChecker - list of the marks")
    {}

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        const std::string first = slot_to_str(0, 0, 0);
        const std::string last = slot_to_str(31, 4, 5);
        if (first != "box 1, row 1, column 1" || last != "box 32, row 5, column 6"){
            return "Wrong slot: " + first + " or " + last;
        }
        const std::string start = "Marks/ribbons given: 2. Box 1 is the box that was open at the start.\n";
        return marked_slots_to_str({}, 20) == "No marks or ribbons given."
            && marked_slots_to_str({first, last}, 2) == start + first + "\n" + last
            && marked_slots_to_str({first, last}, 1) == start + first + "\nand 1 more, see the log.";
    }
};

}

void add_tests_SizeChecker(UnitTestDatabase& database){
    database.add<Test_SizeCheckerSlots>();
}



}
}
}
