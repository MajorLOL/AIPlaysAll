/*  Shiny Hunt Autonomous - Strong Spawn
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include "Common/Cpp/PrettyPrint.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "NintendoSwitch/NintendoSwitch_Settings.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_Superscalar.h"
#include "NintendoSwitch/Programs/NintendoSwitch_GameEntry.h"
#include "VideoGames/PokemonSwSh/PokemonSwSh_Settings.h"
#include "VideoGames/PokemonSwSh/Commands/PokemonSwSh_Commands_DateSpam.h"
#include "VideoGames/PokemonSwSh/Inference/Battles/PokemonSwSh_BattleMenuDetector.h"
#include "VideoGames/PokemonSwSh/Inference/Battles/PokemonSwSh_StartBattleDetector.h"
#include "VideoGames/PokemonSwSh/Inference/ShinyDetection/PokemonSwSh_ShinyEncounterDetector.h"
#include "VideoGames/PokemonSwSh/Programs/OverworldBot/PokemonSwSh_OverworldMovement.h"
#include "VideoGames/PokemonSwSh/Programs/PokemonSwSh_GameEntry.h"
#include "VideoGames/PokemonSwSh/Programs/PokemonSwSh_EncounterHandler.h"
#include "PokemonSwSh_ShinyHuntAutonomous-StrongSpawn.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{


ShinyHuntAutonomousStrongSpawn_Descriptor::ShinyHuntAutonomousStrongSpawn_Descriptor()
    : SingleSwitchProgramDescriptor(
        "PokemonSwSh:ShinyHuntAutonomousStrongSpawn",
        STRING_POKEMON + " SwSh", "Shiny Hunt Autonomous - Strong Spawn",
        "Programs/PokemonSwSh/ShinyHuntAutonomous-StrongSpawn.html",
        "Automatically hunt for shiny strong spawns using video feedback.",
        PanelQualityStanding::OFFICIAL,
        ProgramControllerClass::StandardController_NoRestrictions,
        FeedbackType::REQUIRED,
        AllowCommandsWhenRunning::DISABLE_COMMANDS
    )
{}
std::unique_ptr<StatsTracker> ShinyHuntAutonomousStrongSpawn_Descriptor::make_stats() const{
    return std::unique_ptr<StatsTracker>(
        new ShinyHuntTracker(
            true,
            {{"Timeouts", "Errors"}}
        )
    );
}



ShinyHuntAutonomousStrongSpawn::ShinyHuntAutonomousStrongSpawn()
    : GO_HOME_WHEN_DONE(false)
    , WALK_TIME(
        "<b>Walk After the Start:</b><br>For a " + STRING_POKEMON + " that does not attack by itself when the game starts, like the Wailord of the Isle of Armor: "
        "save so far away that it isn't there yet, and let the program walk, ride or swim to it for this long. After that it whistles and moves in circles. "
        "0 = stand still and wait. Not tested on a console yet.",
        LockMode::LOCK_WHILE_RUNNING,
        "0 ms"
    )
    , WALK_DIRECTION(
        "<b>Walk Direction:</b><br>Which way to hold the left stick to walk to the " + STRING_POKEMON + ".",
        WalkDirection_Database(),
        LockMode::LOCK_WHILE_RUNNING,
        WalkDirection::UP
    )
    , ENCOUNTER_BOT_OPTIONS(true, false)
    , NOTIFICATIONS({
        &ENCOUNTER_BOT_OPTIONS.NOTIFICATION_NONSHINY,
        &ENCOUNTER_BOT_OPTIONS.NOTIFICATION_SHINY,
        &NOTIFICATION_PROGRAM_FINISH,
        &NOTIFICATION_ERROR_FATAL,
    })
//    , m_advanced_options(
//        "<font size=4><b>Advanced Options:</b> You should not need to touch anything below here.</font>"
//    )
{
    PA_ADD_OPTION(START_LOCATION);
    PA_ADD_OPTION(GO_HOME_WHEN_DONE);
    PA_ADD_OPTION(TIME_ROLLBACK_HOURS);

    PA_ADD_OPTION(LANGUAGE);
    PA_ADD_OPTION(WALK_TIME);
    PA_ADD_OPTION(WALK_DIRECTION);

    PA_ADD_OPTION(ENCOUNTER_BOT_OPTIONS);
    PA_ADD_OPTION(NOTIFICATIONS);

//    if (PERSISTENT_SETTINGS().developer_mode){
//        PA_ADD_STATIC(m_advanced_options);
//    }
}



ShinyHuntAutonomousStrongSpawn::Walk ShinyHuntAutonomousStrongSpawn::walk_to_battle(
    SingleSwitchProgramEnvironment& env, ProControllerContext& context
) const{
    context.wait_for_all_requests();
    StandardBattleMenuWatcher battle_menu(false);
    StartBattleWatcher battle_start;
    int ret = run_until<ProControllerContext>(
        env.console, context,
        [&](ProControllerContext& context){
            pbf_move_left_joystick(context, walk_direction_to_stick(WALK_DIRECTION), WALK_TIME, 0ms);
            for (size_t c = 0; c < 5; c++){
                pbf_press_button(context, BUTTON_LCLICK, 160ms, 1500ms);
                move_in_circle_up(context, c % 2 == 0);
                pbf_wait(context, 500ms);
            }
            //  A battle that starts now is seen a moment later.
            pbf_wait(context, 5000ms);
        },
        {battle_menu, battle_start}
    );
    return ret < 0 ? Walk::NO_BATTLE : ret == 0 ? Walk::MISSED_START : Walk::BATTLE;
}


void ShinyHuntAutonomousStrongSpawn::program(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    if (START_LOCATION.start_in_grip_menu()){
        grip_menu_connect_go_home(context);
    }else{
        //  Connect the controller.
        require_player(env.console, context, BUTTON_B);
        ssf_press_button(context, BUTTON_HOME, GameSettings::instance().GAME_TO_HOME_DELAY_FAST0, 160ms);
    }

    WallDuration PERIOD = std::chrono::hours(TIME_ROLLBACK_HOURS);
    WallClock last_touch = current_time();

    ShinyHuntTracker& stats = env.current_stats<ShinyHuntTracker>();
    env.update_stats();

    StandardEncounterHandler handler(
        env, env.console, context,
        LANGUAGE,
        ENCOUNTER_BOT_OPTIONS,
        stats
    );

    size_t walks_without_battle = 0;
    while (true){
        WallClock now = current_time();
        if (TIME_ROLLBACK_HOURS > 0 && now - last_touch >= PERIOD){
            rollback_hours_from_home(
                env.console, context,
                TIME_ROLLBACK_HOURS,
                ConsoleSettings::instance().SETTINGS_TO_HOME_DELAY0
            );
            last_touch += PERIOD;
        }
        reset_game_from_home_with_inference(
            env.console, context,
            ConsoleSettings::instance().TOLERATE_SYSTEM_UPDATE_MENU_FAST
        );
        env.log("Starting Encounter: " + tostr_u_commas(stats.encounters() + 1));
        context.wait_for_all_requests();

        if (WALK_TIME.get() > 0ms){
            const Walk walk = walk_to_battle(env, context);
            if (walk == Walk::MISSED_START){
                OperationFailedExceptionWithScreenshot::fire(
                    ErrorReportMode::NO_ERROR_REPORT,
                    "A battle is there, but the program did not see how it started. It can't tell whether this one is shiny: look for yourself.",
                    env.console
                );
            }
            if (walk == Walk::NO_BATTLE){
                env.log("No battle started.", COLOR_RED);
                stats.add_error();
                env.update_stats();
                walks_without_battle++;
                if (walks_without_battle >= 5){
                    OperationFailedExceptionWithScreenshot::fire(
                        ErrorReportMode::NO_ERROR_REPORT,
                        "No battle started, 5 times in a row. Check \"Walk Direction\" and \"Walk After the Start\", and where you saved.",
                        env.console
                    );
                }
                pbf_press_button(context, BUTTON_HOME, 160ms, GameSettings::instance().GAME_TO_HOME_DELAY_SAFE0);
                continue;
            }
            walks_without_battle = 0;
        }

        //  Detect shiny.
        ShinyDetectionResult result = detect_shiny_battle(
            env.console, context,
            SHINY_BATTLE_REGULAR,
            std::chrono::seconds(30)
        );

        bool stop = handler.handle_standard_encounter(result);
        if (stop){
            break;
        }

        pbf_press_button(context, BUTTON_HOME, 160ms, GameSettings::instance().GAME_TO_HOME_DELAY_SAFE0);
    }

    env.update_stats();
    send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH);
    GO_HOME_WHEN_DONE.run_end_of_program(context);
}



}
}
}

