/*  Shiny Hunt - Mass Outbreak
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <algorithm>
#include "Common/Cpp/PrettyPrint.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/Exceptions/ProgramFinishedException.h"
#include "CommonFramework/Exceptions/UnexpectedBattleException.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonFramework/VideoPipeline/VideoOverlay.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "CommonTools/StartupChecks/VideoResolutionCheck.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Programs/NintendoSwitch_GameEntry.h"
#include "Pokemon/Inference/Pokemon_NameReader.h"
#include "Pokemon/Pokemon_Strings.h"
#include "Tests/TestUtils.h"
#include "VideoGames/PokemonSV/Inference/Battles/PokemonSV_NormalBattleMenus.h"
#include "VideoGames/PokemonSV/Inference/Overworld/PokemonSV_OverworldDetector.h"
#include "VideoGames/PokemonSV/Inference/Overworld/PokemonSV_OverworldSensors.h"
#include "VideoGames/PokemonSV/Programs/PokemonSV_MenuNavigation.h"
#include "VideoGames/PokemonSV/Programs/PokemonSV_SaveGame.h"
#include "VideoGames/PokemonSV/Programs/Battles/PokemonSV_Battles.h"
#include "PokemonSV_LetsGoTools.h"
#include "PokemonSV_ShinyHunt-MassOutbreak.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSV{

using namespace Pokemon;


std::string OutbreakProgress::reason_to_stop(uint64_t kills, WallDuration since_last_kill) const{
    if (m_max_kills != 0 && kills >= m_max_kills){
        return "Knocked out " + std::to_string(kills) + " " + STRING_POKEMON + ". The mass outbreak should be over.";
    }
    if (m_max_minutes_without_kill != 0 && since_last_kill >= std::chrono::minutes(m_max_minutes_without_kill)){
        return "Knocked out nothing for " + std::to_string(m_max_minutes_without_kill)
            + " minutes. The mass outbreak is over, or you are no longer in it.";
    }
    return "";
}
bool OutbreakReach::add_round(bool knocked_out_something){
    if (knocked_out_something){
        m_rounds_without_kill = 0;
        return false;
    }
    m_rounds_without_kill++;
    if (m_rounds_without_kill < ROUNDS_PER_CIRCLE){
        return false;
    }
    m_rounds_without_kill = 0;
    m_step = (m_step + 1) % 3;
    return true;
}
std::string OutbreakProgress::milestone(uint64_t kills_before, uint64_t kills){
    //  https://www.serebii.net/scarletviolet/massoutbreaks.shtml
    //  Only the Pokemon of the outbreak count for this. The program also counts
    //  the others that it knocked out, so this is an estimate.
    if (kills_before < 60 && kills >= 60){
        return "About 60 knocked out: two more shiny rolls.";
    }
    if (kills_before < 30 && kills >= 30){
        return "About 30 knocked out: one more shiny roll.";
    }
    return "";
}



ShinyHuntMassOutbreak_Descriptor::ShinyHuntMassOutbreak_Descriptor()
    : SingleSwitchProgramDescriptor(
        "PokemonSV:ShinyHuntMassOutbreak",
        STRING_POKEMON + " SV", "Shiny Hunt - Mass Outbreak",
        "",
        "Shiny hunt a mass outbreak with Let's Go. (experimental)",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_NoRestrictions,
        FeedbackType::VIDEO_AUDIO,
        AllowCommandsWhenRunning::DISABLE_COMMANDS
    )
{}
struct ShinyHuntMassOutbreak_Descriptor::Stats : public LetsGoEncounterBotStats{
    Stats()
        : m_rounds(m_stats["Rounds"])
        , m_autoheals(m_stats["Auto Heals"])
        , m_errors(m_stats["Errors"])
    {
        m_display_order.insert(m_display_order.begin(), {"Rounds"});
        m_display_order.emplace_back("Auto Heals", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Errors", HIDDEN_IF_ZERO);
    }
    std::atomic<uint64_t>& m_rounds;
    std::atomic<uint64_t>& m_autoheals;
    std::atomic<uint64_t>& m_errors;
};
std::unique_ptr<StatsTracker> ShinyHuntMassOutbreak_Descriptor::make_stats() const{
    return std::unique_ptr<StatsTracker>(new Stats());
}



ShinyHuntMassOutbreak::ShinyHuntMassOutbreak()
    : INSTRUCTIONS(
        "Stand in the middle of a mass outbreak, on flat ground without water or cliffs nearby, and not riding. "
        "Mass Outbreak Finder finds one for you. This does not work for one in the water, such as of Finizen.<br>"
        "Put a strong " + STRING_POKEMON + " first in your party that is good against the type of the outbreak. "
        "It knocks out everything with Let's Go, but it refuses to fight a shiny " + STRING_POKEMON + ". "
        "Then the program throws a ball to start the battle, and stops there.<br>"
        "The sound of the game must be on, because the program hears what was knocked out. Take medicine along for the healing.<br>"
        "A sandwich with Sparkling Power improves the odds. The program does not make one."
    )
    , LANGUAGE(
        "<b>Game Language:</b>",
        PokemonNameReader::instance().languages(),
        LockMode::LOCK_WHILE_RUNNING,
        true
    )
    , WALK_TIME(
        "<b>Walk This Long:</b><br>The program walks this long away from where you stand and back again, in another direction each time. "
        "If it finds nothing there any more, it looks up to twice as far.",
        LockMode::UNLOCK_WHILE_RUNNING,
        "1500 ms"
    )
    , MAX_KILLS(
        "<b>Maximum Number of Knockouts:</b><br>Stop after knocking out this many. "
        "A mass outbreak is over after 100 to 120, but the program also counts other " + STRING_POKEMON + ". 0 disables this option.",
        LockMode::UNLOCK_WHILE_RUNNING,
        150
    )
    , MINUTES_WITHOUT_KILL(
        "<b>Minutes without a Knockout:</b><br>Stop if nothing was knocked out for this long. 0 disables this option.",
        LockMode::UNLOCK_WHILE_RUNNING,
        5
    )
    , AUTO_HEAL_PERCENT(
        "<b>Auto-Heal %</b><br>Auto-heal if your HP drops below this percentage.",
        LockMode::UNLOCK_WHILE_RUNNING,
        60, 0, 100
    )
    , GO_HOME_WHEN_DONE(true)
    , NOTIFICATION_STATUS_UPDATE("Status Update", true, false, std::chrono::seconds(3600))
    , NOTIFICATIONS({
        &NOTIFICATION_STATUS_UPDATE,
        &ENCOUNTER_BOT_OPTIONS.NOTIFICATION_NONSHINY,
        &ENCOUNTER_BOT_OPTIONS.NOTIFICATION_SHINY,
        &ENCOUNTER_BOT_OPTIONS.NOTIFICATION_CATCH_SUCCESS,
        &ENCOUNTER_BOT_OPTIONS.NOTIFICATION_CATCH_FAILED,
        &NOTIFICATION_PROGRAM_FINISH,
        &NOTIFICATION_ERROR_RECOVERABLE,
        &NOTIFICATION_ERROR_FATAL,
    })
    , m_start(WallClock::min())
    , m_reported_kills(0)
    , m_pending_save(false)
    , m_failures(0)
{
    PA_ADD_OPTION(INSTRUCTIONS);
    PA_ADD_OPTION(LANGUAGE);
    PA_ADD_OPTION(WALK_TIME);
    PA_ADD_OPTION(MAX_KILLS);
    PA_ADD_OPTION(MINUTES_WITHOUT_KILL);
    PA_ADD_OPTION(AUTO_HEAL_PERCENT);
    PA_ADD_OPTION(ENCOUNTER_BOT_OPTIONS);
    PA_ADD_OPTION(GO_HOME_WHEN_DONE);
    PA_ADD_OPTION(NOTIFICATIONS);
}


void ShinyHuntMassOutbreak::run_round(
    SingleSwitchProgramEnvironment& env, ProControllerContext& context,
    LetsGoEncounterBotTracker& tracker
){
    const Milliseconds walk_time((int64_t)((double)WALK_TIME.get().count() * m_reach.factor()));

    //  Every round ends with the player facing the other way than it began. So
    //  this turn makes the next round start 60 degrees further: after 6 rounds
    //  it went in all directions. The camera then goes behind the player.
    pbf_move_left_joystick(context, {-0.87, -0.5}, 160ms, 240ms);
    pbf_press_button(context, BUTTON_L, 160ms, 440ms);

    //  This sends out your Pokemon, throws a ball if it refuses to fight, and
    //  then waits until it has nothing left to fight.
    use_lets_go_to_clear_in_front(env.console, context, tracker, true, [&](ProControllerContext& subcontext){
        pbf_move_left_joystick(subcontext, {0, +1}, walk_time, 0ms);

        //  Turn around.
        pbf_move_left_joystick(subcontext, {0, -1}, 160ms, 240ms);
        pbf_press_button(subcontext, BUTTON_L, 160ms, 440ms);
    });
    use_lets_go_to_clear_in_front(env.console, context, tracker, true, [&](ProControllerContext& subcontext){
        pbf_move_left_joystick(subcontext, {0, +1}, walk_time, 0ms);
    });
}


void ShinyHuntMassOutbreak::run_rounds(
    SingleSwitchProgramEnvironment& env, ProControllerContext& context,
    OverworldSensors& sensors, LetsGoEncounterBotTracker& tracker
){
    ShinyHuntMassOutbreak_Descriptor::Stats& stats = env.current_stats<ShinyHuntMassOutbreak_Descriptor::Stats>();

    while (true){
        env.update_stats();
        send_program_status_notification(env, NOTIFICATION_STATUS_UPDATE);

        const uint64_t kills = stats.m_kills;
        const std::string milestone = OutbreakProgress::milestone(m_reported_kills, kills);
        if (!milestone.empty()){
            env.log(milestone, COLOR_BLUE);
            env.console.overlay().add_log(milestone, COLOR_BLUE);
        }
        m_reported_kills = kills;

        const std::string reason = OutbreakProgress(MAX_KILLS, MINUTES_WITHOUT_KILL).reason_to_stop(
            kills, current_time() - std::max(m_start, tracker.last_kill())
        );
        if (!reason.empty()){
            env.log(reason);
            return;
        }

        {
            OverworldWatcher overworld(env.logger(), COLOR_CYAN);
            context.wait_for_all_requests();
            int ret = wait_until(
                env.console, context,
                std::chrono::seconds(15),
                {overworld}
            );
            if (ret < 0){
                OperationFailedExceptionWithScreenshot::fire(
                    ErrorReportMode::SEND_ERROR_REPORT,
                    "Unable to detect the overworld after 15 seconds.",
                    env.console
                );
            }
        }

        if (m_pending_save){
            save_game_from_overworld(env.program_info(), env.console, context);
            m_pending_save = false;
        }

        const double hp = sensors.lets_go_hp.last_known_value() * 100;
        env.log("Last Known HP: " + (hp > 0 ? tostr_default(hp) + "%" : "?"), COLOR_BLUE);
        if (0 < hp && hp < AUTO_HEAL_PERCENT){
            auto_heal_from_menu_or_overworld(env.program_info(), env.console, context, 0, true);
            stats.m_autoheals++;
            env.update_stats();
        }

        run_round(env, context, tracker);
        sensors.throw_if_no_sound();
        stats.m_rounds++;
        m_failures = 0;
        if (m_reach.add_round(stats.m_kills != kills)){
            env.log("Knocked out nothing in any direction. Now walking " + tostr_default(m_reach.factor()) + " times as long.");
        }
    }
}


void ShinyHuntMassOutbreak::program(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    assert_16_9_720p_min(env.logger(), env.console);

    ShinyHuntMassOutbreak_Descriptor::Stats& stats = env.current_stats<ShinyHuntMassOutbreak_Descriptor::Stats>();

    //  Connect the controller.
    require_player(env.console, context, BUTTON_LCLICK);

    m_start = current_time();
    m_reported_kills = 0;
    m_reach = OutbreakReach();
    m_pending_save = false;
    m_failures = 0;

    OverworldSensors sensors(env.logger(), env.console, context);
    OverworldBattleTracker battle_tracker(env.logger(), sensors);
    LetsGoEncounterBotTracker encounter_tracker(env, env.console, stats, sensors.lets_go_kill);

    while (true){
        try{
            //  A wild Pokemon can attack at any time. And a ball that is thrown
            //  at a shiny one starts a battle.
            NormalBattleMenuWatcher battle_menu(COLOR_RED);
            int ret = run_until<ProControllerContext>(
                env.console, context,
                [&](ProControllerContext& subcontext){
                    run_rounds(env, subcontext, sensors, encounter_tracker);
                },
                {battle_menu}
            );
            if (ret < 0){
                break;
            }
            sensors.throw_if_no_sound();

            env.log("Detected battle.", COLOR_PURPLE);
            stats.m_encounters++;
            env.update_stats();
            encounter_tracker.encounter_rate_tracker().report_encounter();

            bool caught, should_save;
            process_battle(
                caught, should_save,
                env, ENCOUNTER_BOT_OPTIONS,
                env.console, context,
                battle_tracker,
                encounter_tracker.encounter_frequencies(),
                stats.m_shinies,
                LANGUAGE
            );
            m_pending_save |= should_save;
        }catch (ProgramFinishedException&){
            //  A shiny Pokemon. The battle is still going on.
            GO_HOME_WHEN_DONE.run_end_of_program(context);
            throw;
        }catch (OperationFailedException& e){
            stats.m_errors++;
            env.update_stats();
            m_failures++;
            if (m_failures >= 3){
                throw;
            }
            e.send_recoverable_error_notif_and_telemetry_report(env, NOTIFICATION_ERROR_RECOVERABLE);
            context.wait_for_all_requests();
            try{
                press_Bs_to_back_to_overworld(env.program_info(), env.console, context);
            }catch (UnexpectedBattleException&){
                //  Maybe a shiny one. The next time around this looks at it.
                env.log("This is a battle.");
            }
        }
    }

    env.update_stats();
    send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH);
    GO_HOME_WHEN_DONE.run_end_of_program(context);
}



namespace{

class Test_OutbreakProgress : public UnitTest{
public:
    Test_OutbreakProgress()
        : UnitTest("PokemonSV::ShinyHuntMassOutbreak - progress")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        using namespace std::chrono;

        const OutbreakProgress progress(150, 5);
        TEST_RESULT_EQUAL_STR(progress.reason_to_stop(0, minutes(4)), std::string());
        TEST_RESULT_EQUAL_STR(progress.reason_to_stop(149, seconds(0)), std::string());
        TEST_RESULT_EQUAL_STR(progress.reason_to_stop(150, seconds(0)).empty(), false);
        TEST_RESULT_EQUAL_STR(progress.reason_to_stop(80, minutes(5)).empty(), false);

        const OutbreakProgress no_limits(0, 0);
        TEST_RESULT_EQUAL_STR(no_limits.reason_to_stop(1000, hours(10)), std::string());

        //  Every milestone once, also if several were knocked out in one round.
        size_t milestones = 0;
        for (uint64_t kills = 0; kills < 120; kills += 7){
            milestones += OutbreakProgress::milestone(kills, kills + 7).empty() ? 0 : 1;
        }
        TEST_RESULT_EQUAL_STR(milestones, (size_t)2);
        TEST_RESULT_EQUAL_STR(OutbreakProgress::milestone(29, 30).empty(), false);
        TEST_RESULT_EQUAL_STR(OutbreakProgress::milestone(30, 31).empty(), true);
        TEST_RESULT_EQUAL_STR(OutbreakProgress::milestone(59, 60).empty(), false);

        //  Further after six rounds without a knockout, and then it stays there
        //  for as long as that helps.
        OutbreakReach reach;
        std::vector<double> factors;
        for (size_t round = 0; round < 40; round++){
            const bool changed = reach.add_round(round < 10 || round == 18);
            if (changed){
                factors.emplace_back(reach.factor());
            }
        }
        //  After round 15, 24, 30 and 36.
        TEST_RESULT_EQUAL_STR(factors == std::vector<double>({1.5, 2.0, 1.0, 1.5}), true);
        return true;
    }
};

}


void add_tests_ShinyHuntMassOutbreak(UnitTestDatabase& database){
    database.add<Test_OutbreakProgress>();
}


}
}
}
