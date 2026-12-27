/*  Mark Walker
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <algorithm>
#include <cmath>
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/Exceptions/FatalProgramException.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/Exceptions/UnexpectedBattleException.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "CommonTools/StartupChecks/StartProgramChecks.h"
#include "CommonTools/StartupChecks/VideoResolutionCheck.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_Superscalar.h"
#include "NintendoSwitch/Programs/NintendoSwitch_GameEntry.h"
#include "Pokemon/Pokemon_Strings.h"
#include "VideoGames/PokemonSV/Inference/Battles/PokemonSV_NormalBattleMenus.h"
#include "VideoGames/PokemonSV/Inference/Dialogs/PokemonSV_DialogDetector.h"
#include "VideoGames/PokemonSV/Inference/Overworld/PokemonSV_DirectionDetector.h"
#include "VideoGames/PokemonSV/Inference/Overworld/PokemonSV_LetsGoHpReader.h"
#include "VideoGames/PokemonSV/Inference/Overworld/PokemonSV_OverworldDetector.h"
#include "VideoGames/PokemonSV/Inference/Overworld/PokemonSV_StationaryOverworldWatcher.h"
#include "VideoGames/PokemonSV/Programs/PokemonSV_GameEntry.h"
#include "VideoGames/PokemonSV/Programs/PokemonSV_MenuNavigation.h"
#include "VideoGames/PokemonSV/Programs/PokemonSV_SaveGame.h"
#include "VideoGames/PokemonSV/Programs/PokemonSV_WorldNavigation.h"
#include "VideoGames/PokemonSV/Programs/Battles/PokemonSV_Battles.h"
#include "PokemonSV_MarkWalker.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSV{

using namespace Pokemon;


MarkWalker_Descriptor::MarkWalker_Descriptor()
    : SingleSwitchProgramDescriptor(
        "PokemonSV:MarkWalker",
        STRING_POKEMON + " SV", "Mark Walker",
        "",
        "Walk for the Partner Mark or the Itemfinder Mark. (experimental)",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_NoRestrictions,
        FeedbackType::REQUIRED,
        AllowCommandsWhenRunning::DISABLE_COMMANDS
    )
{}
struct MarkWalker_Descriptor::Stats : public StatsTracker{
    Stats()
        : m_minutes(m_stats["Minutes Walked"])
        , m_rounds(m_stats["Rounds"])
        , m_battles(m_stats["Battles"])
        , m_heals(m_stats["Auto Heals"])
        , m_saves(m_stats["Saves"])
        , m_errors(m_stats["Errors"])
    {
        m_display_order.emplace_back("Minutes Walked", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Rounds", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Battles", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Auto Heals", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Saves", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Errors", HIDDEN_IF_ZERO);
    }
    std::atomic<uint64_t>& m_minutes;
    std::atomic<uint64_t>& m_rounds;
    std::atomic<uint64_t>& m_battles;
    std::atomic<uint64_t>& m_heals;
    std::atomic<uint64_t>& m_saves;
    std::atomic<uint64_t>& m_errors;
};
std::unique_ptr<StatsTracker> MarkWalker_Descriptor::make_stats() const{
    return std::unique_ptr<StatsTracker>(new Stats());
}



MarkWalker::~MarkWalker(){
    MARK.remove_listener(*this);
}
MarkWalker::MarkWalker()
    : INSTRUCTIONS_PARTNER(
        "Stand on a flat, open place without wild " + STRING_POKEMON + ", for example the Olive Roll field near Cortondo, on foot or on your ride.<br>"
        "Fill your party with " + STRING_POKEMON + " that like you a lot: with a friendship of 200 or more, each of them has a chance of 1 in 100 for every 10,000 steps that you walk. "
        "That is about 20 to 30 minutes on foot, so expect a day or two for one " + STRING_POKEMON + ".<br>"
        "<b>The game does not say when the mark is there.</b> Look at the Memories page of the summary."
    )
    , INSTRUCTIONS_ITEMFINDER(
        "Stand outside at a " + STRING_POKEMON + " Center with many sparkling items on flat land around it, not riding.<br>"
        "Put the " + STRING_POKEMON + " that you want the mark on first in your party. It walks ahead of you and picks up items: each item has a chance of 1 in 100 for the mark. "
        "This needs game version 2.0.1 or newer.<br>"
        "<b>The game does not say when the mark is there.</b> Look at the Memories page of the summary.<br>"
        "The program runs away from every battle, even from a shiny " + STRING_POKEMON + "."
    )
    , GO_HOME_WHEN_DONE(true)
    , MARK(
        "<b>Mark:</b>",
        {
            {Mark::PARTNER,     "partner",      "Partner Mark: walk in circles"},
            {Mark::ITEMFINDER,  "itemfinder",   "Itemfinder Mark (\"the Treasure Hunter\"): pick up items"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        Mark::PARTNER
    )
    , TIME_LIMIT_MINUTES(
        "<b>Time Limit (minutes):</b><br>Stop after this many minutes. 0 runs until you stop it.",
        LockMode::UNLOCK_WHILE_RUNNING,
        480, 0, 1000000
    )
    , WALK_SECONDS(
        "<b>Seconds per Round:</b><br>How long to walk away from the " + STRING_POKEMON + " Center before flying back to it. "
        "Another " + STRING_POKEMON + " Center must not come closer.",
        LockMode::UNLOCK_WHILE_RUNNING,
        30, 5, 180
    )
    , FIRST_DIRECTION(
        "<b>First Direction (degrees):</b><br>The direction of the first round. 0 is north, 90 is east, 180 is south, 270 is west.",
        LockMode::UNLOCK_WHILE_RUNNING,
        0, 0, 359
    )
    , DIRECTIONS(
        "<b>Number of Directions:</b><br>Take turns going this many ways, spread evenly and clockwise. 1 always goes the same way.",
        LockMode::UNLOCK_WHILE_RUNNING,
        8, 1, 36
    )
    , AUTO_HEAL_PERCENT(
        "<b>Auto-Heal %</b><br>Auto-heal if your HP drops below this percentage.",
        LockMode::UNLOCK_WHILE_RUNNING,
        60, 0, 100
    )
    , SAVE_MINUTES(
        "<b>Save the game every this many minutes:</b><br>0 never saves. "
        "For the Itemfinder Mark the game is restarted too, because players report that this brings back the items.",
        LockMode::UNLOCK_WHILE_RUNNING,
        30
    )
    , NOTIFICATION_STATUS_UPDATE("Status Update", true, false, std::chrono::seconds(3600))
    , NOTIFICATIONS({
        &NOTIFICATION_STATUS_UPDATE,
        &NOTIFICATION_PROGRAM_FINISH,
        &NOTIFICATION_ERROR_RECOVERABLE,
        &NOTIFICATION_ERROR_FATAL,
    })
    , m_start(WallClock::min())
    , m_last_save(WallClock::min())
    , m_walked(WallDuration::zero())
    , m_round(0)
    , m_heal(false)
{
    PA_ADD_OPTION(MARK);
    PA_ADD_OPTION(INSTRUCTIONS_PARTNER);
    PA_ADD_OPTION(INSTRUCTIONS_ITEMFINDER);
    PA_ADD_OPTION(TIME_LIMIT_MINUTES);
    PA_ADD_OPTION(WALK_SECONDS);
    PA_ADD_OPTION(FIRST_DIRECTION);
    PA_ADD_OPTION(DIRECTIONS);
    PA_ADD_OPTION(AUTO_HEAL_PERCENT);
    PA_ADD_OPTION(SAVE_MINUTES);
    PA_ADD_OPTION(GO_HOME_WHEN_DONE);
    PA_ADD_OPTION(NOTIFICATIONS);

    MarkWalker::on_config_value_changed(this);
    MARK.add_listener(*this);
}
void MarkWalker::on_config_value_changed(void* object){
    const bool partner = MARK == Mark::PARTNER;
    const ConfigOptionState for_partner     = partner ? ConfigOptionState::ENABLED : ConfigOptionState::HIDDEN;
    const ConfigOptionState for_itemfinder  = partner ? ConfigOptionState::HIDDEN : ConfigOptionState::ENABLED;

    INSTRUCTIONS_PARTNER.set_visibility(for_partner);

    INSTRUCTIONS_ITEMFINDER.set_visibility(for_itemfinder);
    WALK_SECONDS.set_visibility(for_itemfinder);
    FIRST_DIRECTION.set_visibility(for_itemfinder);
    DIRECTIONS.set_visibility(for_itemfinder);
    AUTO_HEAL_PERCENT.set_visibility(for_itemfinder);
}



namespace{

//  Every 10,000 steps are one chance for the Partner Mark. Nobody can read the
//  steps from the screen. Players need 2 to 3 minutes on foot for 1000 of them.
uint64_t partner_mark_chances(uint64_t minutes){
    return minutes / 25;
}

//  The direction to walk in this round, in degrees clockwise from north.
double heading_of_round(size_t round, uint16_t first_degrees, uint8_t directions){
    const size_t count = std::max<size_t>(directions, 1);
    return std::fmod(first_degrees + (double)(round % count) * 360. / (double)count, 360.);
}

//  Where the N of the minimap is when the camera looks into this direction, as
//  DirectionDetector::change_direction() wants it: in radians, clockwise from
//  the top. Looking east, the north is on the left.
double north_on_minimap(double heading_degrees){
    return std::fmod(360. - heading_degrees, 360.) * PI / 180.;
}

//  From the edge of the minimap down to the player in the middle of it. When
//  the camera turns, the colored edge turns with it. With a locked minimap it
//  is the yellow cone in front of the player that turns.
//  Measured on pictures of 1920x1080. Not tested on a video of somebody who
//  walks in circles.
const ImageFloatBox TURNING_PART_OF_MINIMAP{0.892, 0.706, 0.027, 0.130};

}


bool MarkWalker::is_done() const{
    const uint32_t minutes = TIME_LIMIT_MINUTES;
    return minutes != 0 && current_time() - m_start >= std::chrono::minutes(minutes);
}


void MarkWalker::go_to_overworld(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    MarkWalker_Descriptor::Stats& stats = env.current_stats<MarkWalker_Descriptor::Stats>();

    const WallClock deadline = current_time() + std::chrono::seconds(90);
    while (current_time() < deadline){
        OverworldWatcher overworld(env.console, COLOR_CYAN);
        NormalBattleMenuWatcher battle(COLOR_PURPLE);
        PromptDialogWatcher prompt(COLOR_YELLOW);
        AdvanceDialogWatcher dialog(COLOR_RED);
        context.wait_for_all_requests();
        int ret = wait_until(
            env.console, context,
            std::chrono::seconds(8),
            {overworld, battle, prompt, dialog}
        );
        switch (ret){
        case 0:
            return;
        case 1:
            env.log("Detected a battle. Running away.", COLOR_ORANGE);
            stats.m_battles++;
            env.update_stats();
            //  This returns when the trainer is back. If your Pokemon faints, then
            //  this is not the safe place that this program needs.
            try{
                run_from_battle(env.console, context);
            }catch (OperationFailedExceptionWithScreenshot& e){
                throw FatalProgramException(e.error_report_mode(), e.message(), e.video_stream(), e.screenshot());
            }
            continue;
        case 2:
            env.log("Detected a question. Answering no.");
            break;
        case 3:
            env.log("Detected a dialog.");
            break;
        default:
            env.log("Unknown screen.", COLOR_ORANGE);
        }
        pbf_press_button(context, BUTTON_B, 160ms, 840ms);
    }
    OperationFailedExceptionWithScreenshot::fire(
        ErrorReportMode::SEND_ERROR_REPORT,
        "Unable to get back to the overworld after 90 seconds.",
        env.console
    );
}


void MarkWalker::save_if_wanted(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    const uint16_t minutes = SAVE_MINUTES;
    if (minutes == 0 || current_time() - m_last_save < std::chrono::minutes(minutes)){
        return;
    }

    MarkWalker_Descriptor::Stats& stats = env.current_stats<MarkWalker_Descriptor::Stats>();
    save_game_from_overworld(env.program_info(), env.console, context);
    if (MARK == Mark::ITEMFINDER){
        reset_game(env.program_info(), env.console, context);
    }
    m_last_save = current_time();
    stats.m_saves++;
    env.update_stats();
}


void MarkWalker::fly_back(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    for (size_t attempt = 0; attempt < 5; attempt++){
        go_to_overworld(env, context);
        try{
            open_map_from_overworld(env.program_info(), env.console, context);
            fly_to_closest_pokecenter_on_map(env.program_info(), env.console, context);
            return;
        }catch (UnexpectedBattleException&){
            env.log("A wild " + STRING_POKEMON + " came before the map was open.", COLOR_ORANGE);
        }
    }
    OperationFailedExceptionWithScreenshot::fire(
        ErrorReportMode::SEND_ERROR_REPORT,
        "Unable to fly back after 5 battles.",
        env.console
    );
}


void MarkWalker::walk_circles(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    MarkWalker_Descriptor::Stats& stats = env.current_stats<MarkWalker_Descriptor::Stats>();

    //  Not longer than the time that is left.
    Milliseconds duration = std::chrono::minutes(5);
    const uint32_t limit = TIME_LIMIT_MINUTES;
    if (limit != 0){
        const Milliseconds left = std::chrono::duration_cast<Milliseconds>(m_start + std::chrono::minutes(limit) - current_time());
        duration = std::max<Milliseconds>(std::min(duration, left), 1000ms);
    }

    env.log("Walking in circles...");
    pbf_press_button(context, BUTTON_L, 400ms, 320ms);
    context.wait_for_all_requests();

    NormalBattleMenuWatcher battle(COLOR_PURPLE);
    AdvanceDialogWatcher dialog(COLOR_RED);
    StationaryOverworldWatcher not_turning(COLOR_YELLOW, TURNING_PART_OF_MINIMAP, 30);
    const WallClock start = current_time();
    int ret = run_until<ProControllerContext>(
        env.console, context,
        [&](ProControllerContext& context){
            //  The same circle that hatches eggs, see do_egg_cycle_motion().
            ssf_press_left_joystick(context, {0, +1}, 0ms, duration);
            ssf_press_right_joystick(context, {+1, 0}, 0ms, duration);
            pbf_press_button(context, BUTTON_LCLICK, duration, 0ms);
        },
        {battle, dialog, not_turning}
    );
    if (ret == 2){
        //  Something is on the screen, or the game does not listen.
        OperationFailedExceptionWithScreenshot::fire(
            ErrorReportMode::SEND_ERROR_REPORT,
            "The player did not turn for 30 seconds.",
            env.console
        );
    }

    //  This also checks that the overworld is still there.
    const WallDuration walked = current_time() - start;
    go_to_overworld(env, context);
    m_walked += walked;
    stats.m_minutes = (uint64_t)std::chrono::duration_cast<std::chrono::minutes>(m_walked).count();
    env.update_stats();
}


void MarkWalker::find_items(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    MarkWalker_Descriptor::Stats& stats = env.current_stats<MarkWalker_Descriptor::Stats>();

    if (m_heal){
        env.log("Healing your first " + STRING_POKEMON + "...");
        m_heal = false;
        auto_heal_from_menu_or_overworld(env.program_info(), env.console, context, 0, true);
        stats.m_heals++;
        env.update_stats();
    }

    const double heading = heading_of_round(m_round, FIRST_DIRECTION, DIRECTIONS);
    m_round++;
    env.log("Round " + std::to_string(m_round) + ": walking to " + std::to_string((int)heading) + " degrees.");
    env.console.overlay().add_log("Round " + std::to_string(m_round));

    LetsGoHpWatcher hp(COLOR_CYAN);
    NormalBattleMenuWatcher battle(COLOR_PURPLE);
    AdvanceDialogWatcher dialog(COLOR_RED);
    const Milliseconds duration = std::chrono::seconds((uint16_t)WALK_SECONDS);
    int ret = run_until<ProControllerContext>(
        env.console, context,
        [&](ProControllerContext& context){
            DirectionDetector().change_direction(env.program_info(), env.console, context, north_on_minimap(heading));
            //  This sends out your Pokemon (R) again and again while walking.
            walk_forward_while_clear_front_path(env.program_info(), env.console, context, duration);
        },
        {battle, dialog, hp}
    );
    if (ret >= 0){
        env.log("The walk was interrupted.", COLOR_ORANGE);
    }

    const double current_hp = hp.last_known_value();
    if (current_hp >= 0 && current_hp * 100 < AUTO_HEAL_PERCENT){
        env.log("HP: " + std::to_string((int)(current_hp * 100)) + "%.");
        m_heal = true;
    }

    fly_back(env, context);
    stats.m_rounds++;
    env.update_stats();
}


void MarkWalker::program(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    StartProgramChecks::check_performance_class_wired_or_wireless(context);
    assert_16_9_720p_min(env.logger(), env.console);

    MarkWalker_Descriptor::Stats& stats = env.current_stats<MarkWalker_Descriptor::Stats>();

    m_start = current_time();
    m_last_save = m_start;
    m_walked = WallDuration::zero();
    m_round = 0;
    m_heal = false;

    //  Connect the controller.
    require_player(env.console, context, BUTTON_L);

    size_t failures = 0;    //  In a row.
    while (!is_done()){
        env.update_stats();
        send_program_status_notification(env, NOTIFICATION_STATUS_UPDATE);

        try{
            go_to_overworld(env, context);
            save_if_wanted(env, context);
            if (MARK == Mark::PARTNER){
                walk_circles(env, context);
            }else{
                find_items(env, context);
            }
            failures = 0;
        }catch (OperationFailedException& e){
            stats.m_errors++;
            env.update_stats();
            failures++;
            if (failures >= 3){
                throw;
            }
            e.send_recoverable_error_notif_and_telemetry_report(env, NOTIFICATION_ERROR_RECOVERABLE);
            //  The next try closes what is in the way.
            pbf_mash_button(context, BUTTON_B, 3000ms);
        }
    }

    std::string message = "Look at the Memories page of the summary to see who got the mark.";
    const uint64_t chances = MARK == Mark::PARTNER ? partner_mark_chances(stats.m_minutes) : 0;
    if (chances > 0){
        message += " On foot, this was about " + std::to_string(chances)
            + " times a chance of 1 in 100 for each " + STRING_POKEMON + " with a friendship of 200 or more.";
    }
    env.log(message, COLOR_BLUE);

    env.update_stats();
    send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH, message);
    GO_HOME_WHEN_DONE.run_end_of_program(context);
}




namespace{

class Test_MarkWalkerDirection : public UnitTest{
public:
    Test_MarkWalkerDirection(size_t round, uint16_t first_degrees, uint8_t directions, double expected_heading, double expected_north)
        : UnitTest(
            "PokemonSV::MarkWalker - round " + std::to_string(round) + " of " + std::to_string(directions)
            + " directions from " + std::to_string(first_degrees) + " degrees"
        )
        , m_round(round)
        , m_first_degrees(first_degrees)
        , m_directions(directions)
        , m_expected_heading(expected_heading)
        , m_expected_north(expected_north)
    {}

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        const double heading = heading_of_round(m_round, m_first_degrees, m_directions);
        if (std::abs(heading - m_expected_heading) > 0.001){
            return "Wrong direction: " + std::to_string(heading);
        }
        const double north = north_on_minimap(heading);
        if (std::abs(north - m_expected_north) > 0.001){
            return "The north is in the wrong place: " + std::to_string(north);
        }
        return true;
    }

private:
    const size_t m_round;
    const uint16_t m_first_degrees;
    const uint8_t m_directions;
    const double m_expected_heading;
    const double m_expected_north;
};

class Test_MarkWalkerChances : public UnitTest{
public:
    Test_MarkWalkerChances()
        : UnitTest("PokemonSV::MarkWalker - chances for the Partner Mark")
    {}

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        return partner_mark_chances(0) == 0
            && partner_mark_chances(24) == 0
            && partner_mark_chances(25) == 1
            && partner_mark_chances(480) == 19;
    }
};

}

void add_tests_MarkWalker(UnitTestDatabase& database){
    //  North, east, south and west.
    database.add<Test_MarkWalkerDirection>((size_t)0, (uint16_t)0, (uint8_t)4, 0., 0.);
    database.add<Test_MarkWalkerDirection>((size_t)1, (uint16_t)0, (uint8_t)4, 90., 1.5 * PI);
    database.add<Test_MarkWalkerDirection>((size_t)2, (uint16_t)0, (uint8_t)4, 180., PI);
    database.add<Test_MarkWalkerDirection>((size_t)3, (uint16_t)0, (uint8_t)4, 270., 0.5 * PI);
    //  Around again.
    database.add<Test_MarkWalkerDirection>((size_t)4, (uint16_t)0, (uint8_t)4, 0., 0.);
    //  Past the north.
    database.add<Test_MarkWalkerDirection>((size_t)1, (uint16_t)315, (uint8_t)4, 45., 1.75 * PI);
    //  Always the same way. 0 is not possible in the option, but must not crash.
    database.add<Test_MarkWalkerDirection>((size_t)7, (uint16_t)120, (uint8_t)1, 120., 4. / 3. * PI);
    database.add<Test_MarkWalkerDirection>((size_t)7, (uint16_t)120, (uint8_t)0, 120., 4. / 3. * PI);
    database.add<Test_MarkWalkerChances>();
}



}
}
}
