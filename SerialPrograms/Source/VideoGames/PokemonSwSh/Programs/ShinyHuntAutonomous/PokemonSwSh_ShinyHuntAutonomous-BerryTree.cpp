/*  Shiny Hunt Autonomous - Berry Tree
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "NintendoSwitch/NintendoSwitch_Settings.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_Superscalar.h"
#include "NintendoSwitch/Programs/NintendoSwitch_GameEntry.h"
#include "NintendoSwitch/Programs/DateSpam/NintendoSwitch_HomeToDateTime.h"
#include "NintendoSwitch/Programs/DateSpam/NintendoSwitch_NeutralDateSkip.h"
#include "VideoGames/PokemonSwSh/PokemonSwSh_Settings.h"
#include "VideoGames/PokemonSwSh/Commands/PokemonSwSh_Commands_DateSpam.h"
#include "VideoGames/PokemonSwSh/Commands/PokemonSwSh_Commands_GameEntry.h"
#include "VideoGames/PokemonSwSh/Inference/Battles/PokemonSwSh_StartBattleDetector.h"
#include "VideoGames/PokemonSwSh/Inference/Battles/PokemonSwSh_BattleMenuDetector.h"
#include "VideoGames/PokemonSwSh/Inference/ShinyDetection/PokemonSwSh_ShinyEncounterDetector.h"
#include "VideoGames/PokemonSwSh/Programs/PokemonSwSh_GameEntry.h"
#include "VideoGames/PokemonSwSh/Programs/PokemonSwSh_EncounterHandler.h"
#include "PokemonSwSh_ShinyHuntAutonomous-BerryTree.h"

//#include <iostream>
//using std::cout;
//using std::endl;

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{


ShinyHuntAutonomousBerryTree_Descriptor::ShinyHuntAutonomousBerryTree_Descriptor()
    : SingleSwitchProgramDescriptor(
        "PokemonSwSh:ShinyHuntAutonomousBerryTree",
        STRING_POKEMON + " SwSh", "Shiny Hunt Autonomous - Berry Tree",
        "Programs/PokemonSwSh/ShinyHuntAutonomous-BerryTree.html",
        "Automatically hunt for shiny berry tree " + STRING_POKEMON + " using video feedback.",
        PanelQualityStanding::OFFICIAL,
        ProgramControllerClass::StandardController_PerformanceClassSensitive,
        FeedbackType::REQUIRED,
        AllowCommandsWhenRunning::DISABLE_COMMANDS
    )
{}
std::unique_ptr<StatsTracker> ShinyHuntAutonomousBerryTree_Descriptor::make_stats() const{
    return std::unique_ptr<StatsTracker>(new ShinyHuntTracker(true));
}



ShinyHuntAutonomousBerryTree::ShinyHuntAutonomousBerryTree()
    : GO_HOME_WHEN_DONE(false)
    , DATE_SKIP(
        "<b>Date Skip:</b><br>The tree gives something again on a new day, so the program moves the date before every "
        "encounter.<br>"
        "<b>Forward</b> is how this program always did it: the date runs through the years 2000 to 2060, and a "
        + STRING_POKEMON + " that you catch gets such a date.<br>"
        "<b>Forward and back</b> puts the date back each time, so the clock and the date of a catch stay right. It "
        "takes about a second longer per encounter. Set the clock to today before you start. Not tested on a "
        "console yet.",
        {
            {DateSkip::FORWARD, "forward",  "Forward"},
            {DateSkip::NEUTRAL, "neutral",  "Forward and back"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        DateSkip::FORWARD
    )
    , ENCOUNTER_BOT_OPTIONS(false, true)
    , NOTIFICATIONS({
        &ENCOUNTER_BOT_OPTIONS.NOTIFICATION_NONSHINY,
        &ENCOUNTER_BOT_OPTIONS.NOTIFICATION_SHINY,
        &ENCOUNTER_BOT_OPTIONS.NOTIFICATION_CATCH_SUCCESS,
        &ENCOUNTER_BOT_OPTIONS.NOTIFICATION_CATCH_FAILED,
        &NOTIFICATION_PROGRAM_FINISH,
        &NOTIFICATION_ERROR_FATAL,
    })
    , m_advanced_options(
        "<font size=4><b>Advanced Options:</b> You should not need to touch anything below here.</font>"
    )
    , EXIT_BATTLE_TIMEOUT0(
        "<b>Exit Battle Timeout:</b><br>After running, wait this long to return to overworld.",
        LockMode::LOCK_WHILE_RUNNING,
        "10 s"
    )
{
    PA_ADD_OPTION(START_LOCATION);
    PA_ADD_OPTION(GO_HOME_WHEN_DONE);
    PA_ADD_OPTION(DATE_SKIP);

    PA_ADD_OPTION(LANGUAGE);
    PA_ADD_OPTION(ENCOUNTER_BOT_OPTIONS);
    PA_ADD_OPTION(NOTIFICATIONS);

    PA_ADD_STATIC(m_advanced_options);
    PA_ADD_OPTION(EXIT_BATTLE_TIMEOUT0);
}



namespace{

//  AIPlaysAll: with "Forward and back", of so many skips in a row at least one should give a battle.
const size_t MAX_NEUTRAL_TIMEOUTS = 3;

//  AIPlaysAll: a day forward counts as a new day for the game, and a day back does nothing (with
//  the Y-Comm glitch it sees every change of the date at once). The Dex Rec Finder does the same.
//  With a date format that starts with the year or the day it is a month instead of a day.
void date_forward_and_back(ConsoleHandle& console, ProControllerContext& context){
    if (!is_switch1(console.state().console_type())){
        neutral_date_skip(console, context);
        return;
    }
    //  On a Switch 1 neutral_date_skip() leaves the menu with HOME instead of OK the second time, to save time.
    //  Here the date has to be right again, so press OK both times.
    for (DpadPosition direction : {SSF_SCROLL_UP, SSF_SCROLL_DOWN}){
        ssf_press_button_ptv(context, BUTTON_A, 160ms, 80ms);
        //  The cursor can still be on OK from the last time.
        for (size_t c = 0; c < 7; c++){
            ssf_issue_scroll_ptv(context, SSF_SCROLL_LEFT);
        }
        ssf_issue_scroll_ptv(context, SSF_SCROLL_RIGHT);
        ssf_issue_scroll_ptv(context, direction);
        //  OK is 5 further. It stays there.
        for (size_t c = 0; c < 6; c++){
            ssf_issue_scroll_ptv(context, SSF_SCROLL_RIGHT);
        }
        ssf_press_button_ptv(context, BUTTON_A, 160ms, 80ms);
    }
}
void home_neutral_date_skip_enter_game(ConsoleHandle& console, ProControllerContext& context){
    home_to_date_time(console, context, true);
    date_forward_and_back(console, context);
    settings_to_enter_game(context, true);
    resume_game_from_home(console, context, true);
}

}


void ShinyHuntAutonomousBerryTree::program(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    if (START_LOCATION.start_in_grip_menu()){
        grip_menu_connect_go_home(context);
        resume_game_no_interact(env.console, context, ConsoleSettings::instance().TOLERATE_SYSTEM_UPDATE_MENU_FAST);
    }else{
        //  Connect the controller.
        require_player(env.console, context, BUTTON_B);
    }

    ShinyHuntTracker& stats = env.current_stats<ShinyHuntTracker>();
    env.update_stats();

    StandardEncounterHandler handler(
        env, env.console, context,
        LANGUAGE,
        ENCOUNTER_BOT_OPTIONS,
        stats
    );

    uint8_t year = MAX_YEAR;
    size_t neutral_timeouts = 0;
    while (true){
        ssf_press_button(context, BUTTON_HOME, GameSettings::instance().GAME_TO_HOME_DELAY_FAST0, 160ms);
        if (DATE_SKIP == DateSkip::NEUTRAL){
            home_neutral_date_skip_enter_game(env.console, context);
        }else{
            home_roll_date_enter_game_autorollback(env.console, context, year);
        }
        pbf_mash_button(context, BUTTON_B, 720ms);
        context.wait_for_all_requests();

        {
            StandardBattleMenuWatcher battle_menu_detector(false);
            StartBattleWatcher start_battle_detector;

            int result = run_until<ProControllerContext>(
                env.console, context,
                [](ProControllerContext& context){
                    pbf_mash_button(context, BUTTON_A, 60s);
                },
                {
                    {battle_menu_detector},
                    {start_battle_detector},
                }
            );

            switch (result){
            case 0:
                env.log("Unexpected battle menu.", COLOR_RED);
                stats.add_error();
                env.update_stats();
                neutral_timeouts = 0;
                pbf_mash_button(context, BUTTON_B, 1000ms);
                run_away(env.console, context, EXIT_BATTLE_TIMEOUT0);
                continue;
            case 1:
                env.log("Battle started!");
                neutral_timeouts = 0;
                break;
            default:
                stats.add_error();
                env.update_stats();
                env.log("Timed out.");
                //  AIPlaysAll: without the Y-Comm glitch the game never sees a new day this way.
                if (DATE_SKIP == DateSkip::NEUTRAL && ++neutral_timeouts >= MAX_NEUTRAL_TIMEOUTS){
                    OperationFailedExceptionWithScreenshot::fire(
                        ErrorReportMode::NO_ERROR_REPORT,
                        "The tree gave no battle " + std::to_string(neutral_timeouts) + " times in a row with \"Date Skip\" "
                        "on \"Forward and back\". Check that you stand in front of the tree and that the Y-Comm glitch is "
                        "active, or set \"Date Skip\" to \"Forward\".",
                        env.console
                    );
                }
                continue;
            }
        }

        //  Detect shiny.
        ShinyDetectionResult result = detect_shiny_battle(
            env.console, context,
            SHINY_BATTLE_REGULAR,
            std::chrono::seconds(30)
        );

        bool stop = handler.handle_standard_encounter_end_battle(
            result, EXIT_BATTLE_TIMEOUT0
        );
        if (stop){
            break;
        }
//        pbf_mash_button(context, BUTTON_B, 10s);
    }

    pbf_press_button(context, BUTTON_HOME, 160ms, GameSettings::instance().GAME_TO_HOME_DELAY_SAFE0);

    home_to_date_time(env.console, context, false);
    pbf_press_button(context, BUTTON_A, 40ms, 40ms);
    pbf_press_button(context, BUTTON_A, 40ms, 80ms);
    pbf_press_button(context, BUTTON_HOME, 80ms, ConsoleSettings::instance().SETTINGS_TO_HOME_DELAY0);

    if (!GO_HOME_WHEN_DONE){
        go_home(env.console, context);
    }

    send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH);
}




}
}
}
