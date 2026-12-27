/*  Auto-Host Multi-Game
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <algorithm>
#include "Common/Cpp/PrettyPrint.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "CommonTools/StartupChecks/VideoResolutionCheck.h"
#include "CommonTools/VisualDetectors/BlackScreenDetector.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Options/NintendoSwitch_SlotDatabase.h"
#include "NintendoSwitch/Programs/NintendoSwitch_GameEntry.h"
#include "Pokemon/Pokemon_Strings.h"
#include "VideoGames/PokemonSV/PokemonSV_Settings.h"
#include "VideoGames/PokemonSV/Inference/Battles/PokemonSV_TeraBattleMenus.h"
#include "VideoGames/PokemonSV/Inference/Dialogs/PokemonSV_DialogDetector.h"
#include "VideoGames/PokemonSV/Inference/Tera/PokemonSV_TeraCardDetector.h"
#include "VideoGames/PokemonSV/Programs/PokemonSV_ConnectToInternet.h"
#include "VideoGames/PokemonSV/Programs/PokemonSV_GameEntry.h"
#include "VideoGames/PokemonSV/Programs/PokemonSV_MenuNavigation.h"
#include "VideoGames/PokemonSV/Programs/FastCodeEntry/PokemonSV_CodeEntry.h"
#include "VideoGames/PokemonSV/Programs/TeraRaids/PokemonSV_TeraBattler.h"
#include "PokemonSV_AutoHostTools.h"
#include "PokemonSV_AutoHostLobbyWaiter.h"
#include "PokemonSV_AutoHostMultiGame.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSV{

using namespace Pokemon;



MultiGameHostPlan::MultiGameHostPlan(std::vector<Entry> entries, uint16_t max_failures)
    : m_entries(std::move(entries))
    , m_max_failures(max_failures)
{
    if (m_entries.empty()){
        throw InternalProgramError(nullptr, PA_CURRENT_FUNCTION, "The list of games is empty.");
    }
}
uint8_t MultiGameHostPlan::home_position() const{
    return entry().game == m_first_on_home ? 1 : 2;
}
void MultiGameHostPlan::on_game_started(){
    m_first_on_home = entry().game;
}
bool MultiGameHostPlan::on_raid_played(){
    m_failures = 0;
    m_raids++;
    if (m_raids < entry().raids){
        return false;
    }
    next_entry();
    return true;
}
bool MultiGameHostPlan::on_failure(){
    m_failures++;
    if (m_failures < m_max_failures){
        return false;
    }
    next_entry();
    return true;
}
void MultiGameHostPlan::next_entry(){
    m_raids = 0;
    m_failures = 0;
    m_index = (m_index + 1) % m_entries.size();
}



AutoHostMultiGameRow::AutoHostMultiGameRow(EditableTableOption& parent_table)
    : EditableTableRow(parent_table)
    , game_slot(GameSlot_Database(), LockMode::LOCK_WHILE_RUNNING, 1)
    , user_slot(UserSlot_Database(), LockMode::LOCK_WHILE_RUNNING, 1)
    , raids(LockMode::LOCK_WHILE_RUNNING, 1, 1, 999)
    , description(false, LockMode::LOCK_WHILE_RUNNING, "", "Auto-Hosting Shiny Eevee")
{
    PA_ADD_OPTION(game_slot);
    PA_ADD_OPTION(user_slot);
    PA_ADD_OPTION(raids);
    PA_ADD_OPTION(description);
}
std::unique_ptr<EditableTableRow> AutoHostMultiGameRow::clone() const{
    std::unique_ptr<AutoHostMultiGameRow> ret(new AutoHostMultiGameRow(parent()));
    ret->game_slot.set_value(game_slot.current_value());
    ret->user_slot.set_value(user_slot.current_value());
    ret->raids.set(raids);
    ret->description.set(description);
    return ret;
}

AutoHostMultiGameTable::AutoHostMultiGameTable()
    : EditableTableOption_t<AutoHostMultiGameRow>(
        "<b>Games:</b><br>The program plays this list from top to bottom, again and again.<br>"
        "Game 1 is the first game on the HOME screen when the program starts, Game 2 the second. "
        "User 1 is the first user on the \"Select a user\" screen.",
        LockMode::LOCK_WHILE_RUNNING
    )
{
    set_default(make_defaults());
    restore_defaults();
}
std::vector<std::string> AutoHostMultiGameTable::make_header() const{
    return std::vector<std::string>{
        "Game",
        "User",
        "Raids",
        "Description",
    };
}
std::vector<std::unique_ptr<EditableTableRow>> AutoHostMultiGameTable::make_defaults(){
    std::vector<std::unique_ptr<EditableTableRow>> ret;
    for (uint8_t game = 1; game <= 2; game++){
        std::unique_ptr<AutoHostMultiGameRow> row(new AutoHostMultiGameRow(*this));
        row->game_slot.set_value(game);
        ret.emplace_back(std::move(row));
    }
    return ret;
}



AutoHostMultiGame_Descriptor::AutoHostMultiGame_Descriptor()
    : SingleSwitchProgramDescriptor(
        "PokemonSV:AutoHostMultiGame",
        STRING_POKEMON + " SV", "Auto-Host Multi-Game",
        "",
        "Auto-host the Tera raids of several games and users in turn. (experimental)<br>"
        "Every save must stand in front of its den, saved there, with autosave off. "
        "Every user needs their own Nintendo Switch Online membership to host online.",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_NoRestrictions,
        FeedbackType::REQUIRED,
        AllowCommandsWhenRunning::DISABLE_COMMANDS
    )
{}
struct AutoHostMultiGame_Descriptor::Stats : public StatsTracker{
    Stats()
        : m_raids(m_stats["Raids"])
        , m_empty(m_stats["Empty Raids"])
        , m_full(m_stats["Full Raids"])
        , m_raiders(m_stats["Total Raiders"])
        , m_wins(m_stats["Wins"])
        , m_losses(m_stats["Losses"])
        , m_banned(m_stats["Banned"])
        , m_skipped(m_stats["Skipped"])
        , m_errors(m_stats["Errors"])
    {
        m_display_order.emplace_back("Raids");
        m_display_order.emplace_back("Empty Raids");
        m_display_order.emplace_back("Full Raids");
        m_display_order.emplace_back("Total Raiders");
        m_display_order.emplace_back("Wins");
        m_display_order.emplace_back("Losses");
        m_display_order.emplace_back("Banned", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Skipped", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Errors", HIDDEN_IF_ZERO);
    }
    std::atomic<uint64_t>& m_raids;
    std::atomic<uint64_t>& m_empty;
    std::atomic<uint64_t>& m_full;
    std::atomic<uint64_t>& m_raiders;
    std::atomic<uint64_t>& m_wins;
    std::atomic<uint64_t>& m_losses;
    std::atomic<uint64_t>& m_banned;
    std::atomic<uint64_t>& m_skipped;   //  Entries that were left because they kept failing.
    std::atomic<uint64_t>& m_errors;
};
std::unique_ptr<StatsTracker> AutoHostMultiGame_Descriptor::make_stats() const{
    return std::unique_ptr<StatsTracker>(new Stats());
}



AutoHostMultiGame::AutoHostMultiGame()
    : SingleSwitchProgramInstance({"Notifs", "LiveHost"})
    , MAX_ENTRY_FAILURES(
        "<b>Failures before the Next Game:</b><br>Go on with the next line of the list if a raid fails this many times in a row.",
        LockMode::LOCK_WHILE_RUNNING,
        2, 1, 100
    )
    , MODE(
        "<b>Hosting Mode:</b>",
        {
            {HostingMode::LOCAL,            "local",            "Host Locally"},
            {HostingMode::ONLINE_CODED,     "online-coded",     "Host Online (link code)"},
            {HostingMode::ONLINE_EVERYONE,  "online-everyone",  "Host Online (everyone)"},
        },
        LockMode::UNLOCK_WHILE_RUNNING,
        HostingMode::ONLINE_CODED
    )
    , NOTIFICATIONS({
        &NOTIFICATION_RAID_POST,
        &NOTIFICATION_RAID_START,
        &NOTIFICATION_JOIN_REPORT,
        &NOTIFICATION_ERROR_RECOVERABLE,
        &NOTIFICATION_ERROR_FATAL,
    })
{
    PA_ADD_OPTION(GAMES);
    PA_ADD_OPTION(MAX_ENTRY_FAILURES);
    PA_ADD_OPTION(MODE);

    //  The same options as Auto-Host.
    PA_ADD_OPTION(LOBBY_WAIT_DELAY);
    PA_ADD_OPTION(START_RAID_PLAYERS);
    PA_ADD_OPTION(SHOW_RAID_CODE);
    PA_ADD_OPTION(REMOTE_KILL_SWITCH);
    PA_ADD_OPTION(CONSECUTIVE_FAILURE_PAUSE);
    PA_ADD_OPTION(FAILURE_PAUSE_MINUTES);

    PA_ADD_OPTION(ROLLOVER_PREVENTION);
    PA_ADD_OPTION(BATTLE_AI);

    PA_ADD_OPTION(BAN_LIST);
    PA_ADD_OPTION(JOIN_REPORT);

    PA_ADD_OPTION(NOTIFICATIONS);
}



bool AutoHostMultiGame::start_raid(
    SingleSwitchProgramEnvironment& env, ProControllerContext& context,
    WallClock lobby_start_time
){
    AdvanceDialogWatcher dialog(COLOR_YELLOW);
    WhiteScreenOverWatcher white_screen(COLOR_BLUE);
    TeraBattleMenuWatcher battle_menu(COLOR_CYAN);
    context.wait_for_all_requests();
    int ret = run_until<ProControllerContext>(
        env.console, context,
        [lobby_start_time](ProControllerContext& context){
            do{
                pbf_press_button(context, BUTTON_A, 160ms, 840ms);
                context.wait_for_all_requests();
            }while (current_time() < lobby_start_time + std::chrono::minutes(4));
        },
        {dialog, white_screen, battle_menu}
    );
    context.wait_for(std::chrono::milliseconds(100));
    switch (ret){
    case 0:
        env.log("Raid timed out!", COLOR_ORANGE);
        return false;
    case 1:
    case 2:
        env.log("Raid started!", COLOR_BLUE);
        return true;
    default:
        OperationFailedExceptionWithScreenshot::fire(
            ErrorReportMode::SEND_ERROR_REPORT,
            "Stuck in lobby for 4 minutes.",
            env.console
        );
    }
}
bool AutoHostMultiGame::host_raid(
    SingleSwitchProgramEnvironment& env, ProControllerContext& context,
    const std::string& description, HostingMode mode,
    MultiLanguageJoinTracker& join_tracker, const std::string& report_name
){
    AutoHostMultiGame_Descriptor::Stats& stats = env.current_stats<AutoHostMultiGame_Descriptor::Stats>();

    if (mode != HostingMode::LOCAL){
        connect_to_internet_from_overworld(env.program_info(), env.console, context);
    }
    if (!open_raid(env.console, context)){
        OperationFailedExceptionWithScreenshot::fire(
            ErrorReportMode::NO_ERROR_REPORT,
            "No Tera raid found.",
            env.console
        );
    }
    context.wait_for(std::chrono::milliseconds(100));

    BAN_LIST.refresh_online_table(env.logger());
    open_hosting_lobby(env, env.console, context, mode);

    //  Read the code and announce the raid.
    TeraLobbyWatcher lobby(env.logger(), COLOR_RED);
    int ret = wait_until(
        env.console, context,
        std::chrono::seconds(60),
        {{lobby, std::chrono::milliseconds(500)}}
    );
    if (ret < 0){
        OperationFailedExceptionWithScreenshot::fire(
            ErrorReportMode::SEND_ERROR_REPORT,
            "Unable to detect Tera lobby after 60 seconds.",
            env.console
        );
    }
    WallClock lobby_start_time = current_time();
    context.wait_for(std::chrono::seconds(1));

    std::string code = lobby.raid_code(env.logger(), env.console.video().snapshot());
    std::string lobby_code = code;
    normalize_code(lobby_code, code);
    send_host_announcement(
        env, env.console,
        lobby_code, SHOW_RAID_CODE,
        description,
        NOTIFICATION_RAID_POST
    );

    //  Wait for players.
    TeraLobbyWaiter waiter(
        env, env.console, context,
        1,
        lobby_code, lobby_start_time,
        LOBBY_WAIT_DELAY,
        START_RAID_PLAYERS,
        NOTIFICATION_RAID_START,
        BAN_LIST,
        JOIN_REPORT
    );
    TeraLobbyWaiter::LobbyResult result = waiter.run_lobby();
    if (result == TeraLobbyWaiter::LobbyResult::BANNED_PLAYER){
        stats.m_banned++;
    }
    if (result != TeraLobbyWaiter::LobbyResult::RAID_STARTED){
        return false;
    }
    if (!start_raid(env, context, lobby_start_time)){
        stats.m_empty++;
        return false;
    }

    uint8_t players = std::max<uint8_t>(waiter.last_known_players(), 1);
    if (players == 1){
        stats.m_empty++;
    }
    if (players == 4){
        stats.m_full++;
    }
    stats.m_raiders += players - 1;
    stats.m_raids++;
    env.update_stats();

    bool win = run_tera_battle(env, env.console, context, BATTLE_AI);
    if (win){
        stats.m_wins++;
    }else{
        stats.m_losses++;
    }
    env.update_stats();

    if (JOIN_REPORT.enabled() && (win || !JOIN_REPORT.wins_only)){
        join_tracker.append(waiter.names(), lobby_code);
        join_tracker.dump(report_name);
        send_program_notification_with_file(
            env,
            NOTIFICATION_JOIN_REPORT,
            Color(0),
            "Join Report",
            {}, "",
            report_name
        );
    }
    if (win){
        exit_tera_win_without_catching(env.program_info(), env.console, context, 0);
    }
    return true;
}
void AutoHostMultiGame::program(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    assert_16_9_720p_min(env.logger(), env.console);

    AutoHostMultiGame_Descriptor::Stats& stats = env.current_stats<AutoHostMultiGame_Descriptor::Stats>();

    std::vector<std::unique_ptr<AutoHostMultiGameRow>> rows = GAMES.copy_snapshot();
    if (rows.empty()){
        throw UserSetupError(env.console, "The list of games is empty.");
    }
    std::vector<MultiGameHostPlan::Entry> entries;
    for (const std::unique_ptr<AutoHostMultiGameRow>& row : rows){
        entries.emplace_back(MultiGameHostPlan::Entry{
            (uint8_t)row->game_slot.current_value(),
            (uint8_t)row->user_slot.current_value(),
            row->raids
        });
    }
    MultiGameHostPlan plan(std::move(entries), MAX_ENTRY_FAILURES);

    //  Connect the controller.
    require_player(env.console, context, BUTTON_L);

    std::string report_name = "PokemonSV-AutoHost-JoinReport-" + now_to_filestring() + ".txt";
    MultiLanguageJoinTracker join_tracker(1);

    TeraFailTracker fail_tracker(
        env, context,
        NOTIFICATION_ERROR_RECOVERABLE,
        CONSECUTIVE_FAILURE_PAUSE,
        FAILURE_PAUSE_MINUTES
    );
    KillSwitchTracker kill_switch(env);

    WallClock last_time_fix = WallClock::min();
    while (true){
        env.update_stats();

        fail_tracker.on_raid_start();

        size_t index = plan.index();
        {
            const MultiGameHostPlan::Entry& entry = plan.entry();
            std::string str =
                "Line " + std::to_string(index + 1) +
                ": game " + std::to_string(entry.game) +
                ", user " + std::to_string(entry.user);
            env.log("Next raid: " + str, COLOR_BLUE);
            env.console.overlay().add_log(str, COLOR_CYAN);
        }

        //  Store the mode locally in case the user changes in the middle of
        //  this iteration.
        HostingMode mode = MODE;

        bool played = false;
        try{
            //  Nothing was saved, so this also brings the last raid back.
            pbf_press_button(context, BUTTON_HOME, 160ms, GameSettings::instance().GAME_TO_HOME_DELAY1);
            if (ROLLOVER_PREVENTION){
                WallClock now = current_time();
                if (last_time_fix == WallClock::min() || now - last_time_fix > std::chrono::hours(4)){
                    set_time_to_12am_from_home(env.program_info(), env.console, context);
                    last_time_fix = now;
                }
            }
            close_game_from_home(env.console, context);
            start_game_from_home(
                env.console, context,
                true,
                plan.home_position(), plan.entry().user
            );
            plan.on_game_started();
            if (!enter_started_game(env.program_info(), env.console, context, 5000ms)){
                OperationFailedExceptionWithScreenshot::fire(
                    ErrorReportMode::NO_ERROR_REPORT,
                    "Failed to enter the game. Is it the right game and does this user have a save?",
                    env.console
                );
            }

            //  Check kill-switch now before we go online.
            if (mode != HostingMode::LOCAL){
                kill_switch.check_kill_switch(REMOTE_KILL_SWITCH);
            }

            played = host_raid(
                env, context,
                rows[index]->description, mode,
                join_tracker, report_name
            );
            if (played){
                fail_tracker.report_successful_raid();
            }
        }catch (OperationFailedExceptionWithScreenshot& e){
            stats.m_errors++;
            e.send_recoverable_error_notif_and_telemetry_report(env, NOTIFICATION_ERROR_RECOVERABLE);
            fail_tracker.report_raid_error();
        }

        if (played){
            plan.on_raid_played();
        }else if (plan.on_failure()){
            env.log("Too many failures. Going on with the next game.", COLOR_RED);
            stats.m_skipped++;
        }
    }
}



namespace{

class Test_MultiGameHostPlan : public UnitTest{
public:
    Test_MultiGameHostPlan()
        : UnitTest("PokemonSV::MultiGameHostPlan")
    {}

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        //  { line of the list, position on the HOME screen } of each game that is started.
        std::vector<std::pair<size_t, uint8_t>> starts;
        MultiGameHostPlan plan({{2, 1, 2}, {1, 1, 1}, {1, 3, 1}}, 2);
        const std::string RESULTS = "WWWWWFFWFWW";  //  Win or failure.
        size_t left = 0;
        for (char result : RESULTS){
            starts.emplace_back(plan.index(), plan.home_position());
            plan.on_game_started();
            if (result == 'W'){
                plan.on_raid_played();
            }else if (plan.on_failure()){
                left++;
            }
        }
        const std::vector<std::pair<size_t, uint8_t>> EXPECTED{
            {0, 2}, {0, 1}, //  Game 2 comes to the front and stays there.
            {1, 2},
            {2, 1},         //  Same game, other user.
            {0, 2},
            {0, 1}, {0, 1}, //  Fails twice after a win: next line.
            {1, 2},
            {2, 1}, {2, 1}, //  Fails once, then works.
            {0, 2},
        };
        if (starts != EXPECTED){
            return "Wrong order of games.";
        }
        if (left != 1){
            return "Wrong number of lines left early.";
        }
        return true;
    }
};

class Test_MultiGameHostPlanSingle : public UnitTest{
public:
    Test_MultiGameHostPlanSingle()
        : UnitTest("PokemonSV::MultiGameHostPlan - one line")
    {}

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        MultiGameHostPlan plan({{1, 5, 1}}, 1);
        for (size_t c = 0; c < 5; c++){
            if (plan.index() != 0 || plan.home_position() != 1 || plan.entry().user != 5){
                return "Left the only line.";
            }
            plan.on_game_started();
            if (!(c % 2 ? plan.on_failure() : plan.on_raid_played())){
                return "The turn did not end.";
            }
        }
        return true;
    }
};

}

void add_tests_AutoHostMultiGame(UnitTestDatabase& database){
    database.add<Test_MultiGameHostPlan>();
    database.add<Test_MultiGameHostPlanSingle>();
}


}
}
}
