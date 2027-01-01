/*  PokemonLZA - Auto Story: Mega Dimension
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 */

#include <atomic>
#include <format>
#include <string>
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/PersistentSettings.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonTools/ScreenEvents/ScreenEventTypes.h"
#include "CommonTools/StartupChecks/VideoResolutionCheck.h"
#include "AIPlaysAll/AIPlaysAll_StoryProgress.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Programs/NintendoSwitch_GameEntry.h"
#include "Pokemon/Pokemon_Strings.h"
#include "VideoGames/PokemonLZA/Programs/AutoStory/PokemonLZA_AutoStory.h"
#include "VideoGames/PokemonLZA/Programs/AutoStory/PokemonLZA_AutoStoryConsoleBackend.h"
#include "PokemonLZA_FollowStory.h"
#include "PokemonLZA_MegaDimension.h"
#include "PokemonLZA_StoryPilot.h"
#include "PokemonLZA_StoryPlan.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{

using namespace Pokemon;


MegaDimension_Descriptor::MegaDimension_Descriptor()
    : SingleSwitchProgramDescriptor(
        "PokemonLZA:MegaDimension",
        std::format("{} LZA", STRING_POKEMON), "Auto Story: Mega Dimension",
        "Programs/PokemonLZA/MegaDimension.html",
        "Play the story of the expansion Mega Dimension from where it is: make donuts, go into the distortions, "
        "collect the points of each survey, and battle and catch what the missions ask for. "
        "Start it on the overworld with the main story done, a strong party, and berries and "
        "Poke Balls in the bag. "
        "Where it cannot go on it stops and says what to do there: do that part yourself and start it again.",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_NoRestrictions,
        FeedbackType::REQUIRED,
        AllowCommandsWhenRunning::DISABLE_COMMANDS
    )
{}

struct MegaDimension_Descriptor::Stats : public StatsTracker{
    Stats()
        : missions(m_stats["Missions"])
        , visits(m_stats["Hyperspace Visits"])
        , talks(m_stats["Talks"])
        , battles(m_stats["Battles"])
        , losses(m_stats["Losses"])
        , heals(m_stats["Heals"])
        , reloads(m_stats["Reloads"])
        , errors(m_stats["Errors"])
    {
        m_display_order.emplace_back("Missions");
        m_display_order.emplace_back("Hyperspace Visits");
        m_display_order.emplace_back("Talks");
        m_display_order.emplace_back("Battles");
        m_display_order.emplace_back("Losses", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Heals", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Reloads", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Errors", HIDDEN_IF_ZERO);
    }
    std::atomic<uint64_t>& missions;
    std::atomic<uint64_t>& visits;
    std::atomic<uint64_t>& talks;
    std::atomic<uint64_t>& battles;
    std::atomic<uint64_t>& losses;
    std::atomic<uint64_t>& heals;
    std::atomic<uint64_t>& reloads;
    std::atomic<uint64_t>& errors;
};
std::unique_ptr<StatsTracker> MegaDimension_Descriptor::make_stats() const{
    return std::make_unique<Stats>();
}


namespace{

//  Near the end one mission waits halfway for two others, which come in any
//  order. What is done by then is a part of the choice: the program goes on from
//  it at the next Start.
constexpr size_t OTHERS_DONE = 1000;

const PlanMission* mission_of(int number){
    for (const PlanMission& mission : StoryPlan::mega_dimension().missions()){
        if (mission.number == number){
            return &mission;
        }
    }
    return nullptr;
}

const IntegerEnumDropdownDatabase& mission_database(){
    static const IntegerEnumDropdownDatabase database = []{
        IntegerEnumDropdownDatabase ret;
        for (const PlanMission& mission : StoryPlan::mega_dimension().missions()){
            ret.add(
                (size_t)mission.number, std::format("mission-{}", mission.number),
                std::format("{}: {}", mission.name, mission.title)
            );
        }
        const StoryPlan& plan = StoryPlan::mega_dimension();
        for (const PlanMission& mission : plan.missions()){
            std::string done;
            for (const int other : plan.others_of(mission.number)){
                done += (done.empty() ? "" : ", ") + plan.mission(other)->name;
            }
            if (!done.empty()){
                ret.add(
                    (size_t)mission.number + OTHERS_DONE, std::format("mission-{}-others-done", mission.number),
                    std::format("{}: {} (done already: {})", mission.name, mission.title, done)
                );
            }
        }
        return ret;
    }();
    return database;
}

} // namespace


MegaDimension::MegaDimension()
    : GAME_LANGUAGE(
        "<b>Game Language:</b><br>For the names of the places to fly to and of the berries.",
        new_game_language_database(),
        LockMode::LOCK_WHILE_RUNNING,
        NewGameLanguage::English
    )
    , MISSION(
        "<b>Mission:</b><br>Where the story is, as the mission list of the game shows it. "
        "The program moves this on as it plays.",
        mission_database(),
        LockMode::LOCK_WHILE_RUNNING,
        /*default_value=*/1
    )
    , RELOADS(
        "<b>Loads of the save:</b><br>When it cannot go on, load the latest save and try again, "
        "up to this many times without a mission completed in between.",
        LockMode::LOCK_WHILE_RUNNING,
        /*default_value=*/1, /*min_value=*/0, /*max_value=*/5
    )
    , GO_HOME_WHEN_DONE(false)
    , NOTIFICATIONS({
        &NOTIFICATION_PROGRAM_FINISH,
        &NOTIFICATION_ERROR_RECOVERABLE,
        &NOTIFICATION_ERROR_FATAL,
    })
{
    PA_ADD_OPTION(GAME_LANGUAGE);
    PA_ADD_OPTION(MISSION);
    PA_ADD_OPTION(RELOADS);
    PA_ADD_OPTION(BATTLE_AI);
    PA_ADD_OPTION(GO_HOME_WHEN_DONE);
    PA_ADD_OPTION(NOTIFICATIONS);
}


void MegaDimension::program(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    MegaDimension_Descriptor::Stats& stats = env.current_stats<MegaDimension_Descriptor::Stats>();
    //  The readers of Hyperspace and of the berries need it.
    assert_16_9_1080p_min(env.logger(), env.console);
    AIPlaysAll::RunResetsScope resets_scope("MegaDimension", (int)(uint8_t)RELOADS);
    AIPlaysAll::StoryProgressScope progress_scope("Pokemon Legends: Z-A: Mega Dimension", {});

    StoryEnv story{
        .env = env, .context = context, .battle_ai = BATTLE_AI,
        .new_game = NewGameChoices{.language = GAME_LANGUAGE},
    };
    PlzaConsoleBackend backend(story);
    require_player(env.console, context, BUTTON_L);
    if (backend.observe().events.has(ScreenEvent::SWITCH_HOME_MENU)){
        enter_game_from_home(env, context, story, backend, MEGA_DIMENSION_STORY);
    }

    const std::string done = follow_story(env, story, backend, FollowStoryRun{
        .mega_dimension = true,
        .royale = false,
        .reloads = RELOADS,
        .mission = (int)(MISSION.current_value() % OTHERS_DONE),
        .others_done = MISSION.current_value() >= OTHERS_DONE,
        .recoverable = NOTIFICATION_ERROR_RECOVERABLE,
        .on_progress = [&](const PilotProgress& more){
            stats.missions += more.missions;
            stats.visits += more.visits;
            stats.talks += more.talks;
            stats.battles += more.battles;
            stats.losses += more.losses;
            stats.heals += more.heals;
            if (more.missions != 0 || more.visits != 0 || more.battles != 0 || more.talks != 0){
                std::string note = std::format(
                    "{} missions, {} visits to Hyperspace and {} battles in this run",
                    stats.missions.load(), stats.visits.load(), stats.battles.load()
                );
                if (const PlanMission* const mission = mission_of(more.main_mission)){
                    note = mission->name + ": " + note;
                }
                AIPlaysAll::story_progress_note(note);
            }
            //  The next Start goes on from there.
            const size_t now_at = (size_t)more.main_mission + (more.others_done ? OTHERS_DONE : 0);
            if (more.main_mission != 0 && now_at != MISSION.current_value() && MISSION.set_value(now_at)){
                request_panel_settings_save();
            }
            env.update_stats();
        },
        .on_reload = [&]{
            stats.reloads++;
            env.update_stats();
        },
        .on_stop = [&]{
            stats.errors++;
            env.update_stats();
        },
    });

    env.update_stats();
    send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH, done);
    GO_HOME_WHEN_DONE.run_end_of_program(context);
}



} // namespace PokemonLZA
} // namespace NintendoSwitch
} // namespace PokemonAutomation
