/*  PokemonLZA - Follow the story
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 */

#include <atomic>
#include <format>
#include <memory>
#include <string>
#include <utility>
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/PersistentSettings.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonTools/ScreenEvents/ScreenEventTypes.h"
#include "CommonTools/StartupChecks/VideoResolutionCheck.h"
#include "AIPlaysAll/AIPlaysAll_StoryProgress.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Programs/NintendoSwitch_GameEntry.h"
#include "Pokemon/Pokemon_Strings.h"
#include "VideoGames/PokemonLZA/Inference/PokemonLZA_IntroScreens.h"
#include "VideoGames/PokemonLZA/Programs/AutoStory/PokemonLZA_AutoStory.h"
#include "VideoGames/PokemonLZA/Programs/AutoStory/PokemonLZA_AutoStoryConsoleBackend.h"
#include "PokemonLZA_FollowStory.h"
#include "PokemonLZA_LumioseMap.h"
#include "PokemonLZA_PilotConsole.h"
#include "PokemonLZA_PortalConsole.h"
#include "PokemonLZA_StoryPilot.h"
#include "PokemonLZA_StoryPlan.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{

using namespace std::chrono_literals;
using namespace Pokemon;


FollowStory_Descriptor::FollowStory_Descriptor()
    : SingleSwitchProgramDescriptor(
        "PokemonLZA:FollowStory",
        std::format("{} LZA", STRING_POKEMON), "Follow the Story",
        "Programs/PokemonLZA/FollowStory.html",
        "Play the story on from where it is, Main Missions 4 to 42: through the streets and over the roofs "
        "to each mission, read on through the talks, battle and catch. "
        "Start it on the overworld, after Main Mission 3. "
        "Where it cannot go on it stops and says what to do there: do that part yourself and start it again.",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_NoRestrictions,
        FeedbackType::REQUIRED,
        AllowCommandsWhenRunning::DISABLE_COMMANDS
    )
{}

struct FollowStory_Descriptor::Stats : public StatsTracker{
    Stats()
        : missions(m_stats["Missions"])
        , talks(m_stats["Talks"])
        , battles(m_stats["Battles"])
        , royale(m_stats["Royale Battles"])
        , losses(m_stats["Losses"])
        , heals(m_stats["Heals"])
        , reloads(m_stats["Reloads"])
        , errors(m_stats["Errors"])
    {
        m_display_order.emplace_back("Missions");
        m_display_order.emplace_back("Talks");
        m_display_order.emplace_back("Battles");
        m_display_order.emplace_back("Royale Battles", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Losses", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Heals", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Reloads", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Errors", HIDDEN_IF_ZERO);
    }
    std::atomic<uint64_t>& missions;
    std::atomic<uint64_t>& talks;
    std::atomic<uint64_t>& battles;
    std::atomic<uint64_t>& royale;
    std::atomic<uint64_t>& losses;
    std::atomic<uint64_t>& heals;
    std::atomic<uint64_t>& reloads;
    std::atomic<uint64_t>& errors;
};
std::unique_ptr<StatsTracker> FollowStory_Descriptor::make_stats() const{
    return std::make_unique<Stats>();
}


FollowStory::FollowStory()
    : GAME_LANGUAGE(
        "<b>Game Language:</b><br>For the names of the places to fly to.",
        new_game_language_database(),
        LockMode::LOCK_WHILE_RUNNING,
        NewGameLanguage::English
    )
    , MAIN_MISSION(
        "<b>Main Mission:</b><br>The number of the main mission that the story is at, as the mission list of the game shows it. "
        "0 lets the program find it out by itself, which can take a while.",
        LockMode::LOCK_WHILE_RUNNING,
        /*default_value=*/0, /*min_value=*/0, /*max_value=*/42
    )
    , ROYALE(
        "<b>Z-A Royale:</b><br>When the minimap shows no mission, the story often waits for ticket points: "
        "battle in the Battle Zones by night until it goes on. By day the program waits for the night.",
        LockMode::LOCK_WHILE_RUNNING,
        /*default_value=*/true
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
    PA_ADD_OPTION(MAIN_MISSION);
    PA_ADD_OPTION(ROYALE);
    PA_ADD_OPTION(RELOADS);
    PA_ADD_OPTION(BATTLE_AI);
    PA_ADD_OPTION(GO_HOME_WHEN_DONE);
    PA_ADD_OPTION(NOTIFICATIONS);
}


namespace{

std::string no_mission_left(const StoryFailure& end, const std::string& program){
    if (end.code == "story_done"){
        return program + ": the last mission of the story is done.";
    }
    return std::format(
        "{}: {}. Either the story is done, or it waits for something else, such as side missions.", program, end.detail
    );
}

PilotProgress done_since(const PilotProgress& before, const PilotProgress& now){
    return {
        .missions = now.missions - before.missions,
        .goals = now.goals - before.goals,
        .talks = now.talks - before.talks,
        .menus = now.menus - before.menus,
        .battles = now.battles - before.battles,
        .losses = now.losses - before.losses,
        .heals = now.heals - before.heals,
        .recoveries = now.recoveries - before.recoveries,
        .royale_battles = now.royale_battles - before.royale_battles,
        .visits = now.visits - before.visits,
        .main_mission = now.main_mission,
        .others_done = now.others_done,
    };
}

//  What the player can do about it.
std::string advice(const StoryFailure& failure, const std::string& program){
    const std::string_view code = failure.code;
    const std::string after_it = std::format("start {} after it.", program);
    const std::string or_yourself = std::format("Then start {} again, or catch this Pokemon yourself first.", program);
    if (code == "nothing_at_mission" || code == "no_way_to_mission" || code == "walk_too_long"){
        return "Go to the mission yourself, which may be up on a roof or down some stairs, and " + after_it;
    }
    if (code == "way_blocked" || code == "fell_off" || code == "ladder_not_found"){
        return "Go up and over the roofs yourself and " + after_it;
    }
    if (code == "lift_not_working"){
        return "Have the Holovator repaired or go up another way, and " + after_it;
    }
    if (code == "not_caught"){
        return "See whether there are Poke Balls in the bag. " + or_yourself;
    }
    if (code == "battle_not_begun"){
        return "See whether there is a free place in the Boxes. " + or_yourself;
    }
    if (code == "lost_inside"){
        return "Do this part inside the building yourself and " + after_it;
    }
    if (code == "no_mission_marker"){
        return "Look in the mission list what the story waits for, do that and " + after_it;
    }
    if (code == "no_donut"){
        return "Get more berries. Those from the stalls make donuts of two stars at most. Stronger ones and those of the last "
            "missions take Hyper Berries from Hyperspace: most come from the blue Couriers in the red battle zones. Then start " +
            program + " again.";
    }
    if (code == "no_distortion"){
        return "Go into a distortion yourself, which may be up on a roof, and " + after_it;
    }
    if (code == "survey_in_vain"){
        return "See whether the party can beat the Pokemon of Hyperspace and the bag has Poke Balls, and start " + program + " again.";
    }
    if (code == GAME_NOT_RUNNING){
        return std::format("Go back into the game and start {}.", program);
    }
    if (code == "battle_too_long" || code == "battle_lost"){
        return "Win this battle yourself and " + after_it;
    }
    return "Do this part yourself and " + after_it;
}

} // namespace


void enter_game_from_home(
    SingleSwitchProgramEnvironment& env, ProControllerContext& context, StoryEnv& story, PlzaBackend& backend,
    const std::string& program
){
    const auto cursor_is_on_plza = [&]{
        context.wait_for_all_requests();
        const VideoSnapshot frame = env.console.video().snapshot();
        return frame && is_home_tile_plza(*frame.frame);
    };
    //  HOME goes back into the game that is open, whichever tile the cursor is on.
    const auto into_open_game = [&]{
        pbf_press_button(context, BUTTON_HOME, 160ms, 3000ms);
        context.wait_for_all_requests();
        constexpr size_t LOOKS = 5;
        for (size_t c = 0; c < LOOKS; c++){
            if (!backend.observe().events.has(ScreenEvent::SWITCH_HOME_MENU)){
                return true;
            }
            context.wait_for(1s);
        }
        return false;
    };

    const bool chosen = cursor_is_on_plza();
    if (into_open_game()){
        //  From a game, the HOME menu opens with the cursor on that game.
        go_home(env.console, context);
        if (!cursor_is_on_plza()){
            throw UserSetupError(
                env.console,
                "Another game is open. Save and close it, open Pokemon Legends: Z-A and start the program again."
            );
        }
        if (into_open_game() || into_open_game()){
            return;
        }
        throw UserSetupError(env.console, "Go into Pokemon Legends: Z-A and start the program again.");
    }
    if (!chosen){
        throw UserSetupError(
            env.console,
            "Open Pokemon Legends: Z-A first, or put the cursor of the HOME menu on it, and start the program again."
        );
    }
    env.console.log(program + ": the game is not running. Starting it from its latest save.");
    if (const std::optional<StoryFailure> failure = reload_latest_save(story)){
        throw UserSetupError(env.console, std::format("Start Pokemon Legends: Z-A yourself and then the program again: {}.", *failure));
    }
}


std::string follow_story(SingleSwitchProgramEnvironment& env, StoryEnv& story, PlzaBackend& backend, const FollowStoryRun& run){
    const std::string program = run.mega_dimension ? MEGA_DIMENSION_STORY : FOLLOW_THE_STORY;
    size_t reloads_in_vain = 0;
    //  A save from before the end of a mission brings that mission again after
    //  each load: so often in a row with one mission at most in between.
    constexpr size_t MORE_CLOSE_RELOADS = 3;
    size_t close_reloads = 0;
    PilotStory plan{
        .city = &LumioseMap::instance(),
        .plan = run.mega_dimension ? &StoryPlan::mega_dimension() : &StoryPlan::instance(),
        .mission = run.mission,
        .loads_save = run.reloads > 0,
        .others_done = run.others_done,
    };
    while (true){
        PilotConsole console(story, backend, PilotConsoleOptions{
            .royale = run.royale,
            .portals = run.mega_dimension ? make_portal_hooks(story, backend) : PortalHooks{},
        });
        StoryPilot pilot(console.hooks(), plan);
        PilotProgress told;
        pilot.on_progress([&](const PilotProgress& now){
            //  Goals, talks and battles come again after a load.
            if (now.missions != told.missions){
                reloads_in_vain = 0;
            }
            run.on_progress(done_since(told, now));
            told = now;
        });

        const StoryFailure failure = pilot.play(backend);
        if (failure.code == "story_done" || failure.code == "no_mission_left"){
            const std::string done = no_mission_left(failure, program);
            env.console.log(done, COLOR_BLUE);
            return done;
        }
        env.console.log(std::format("{}: {}", program, failure), COLOR_RED);

        close_reloads = told.missions <= 1 ? close_reloads : 0;
        if (!failure.repeats && reloads_in_vain < run.reloads && close_reloads < run.reloads + MORE_CLOSE_RELOADS){
            reloads_in_vain++;
            close_reloads++;
            run.on_reload();
            AIPlaysAll::run_resets_count();
            const VideoSnapshot frame = env.console.video().snapshot();
            send_program_recoverable_error_notification(
                env, run.recoverable,
                std::format("{}. Loading the latest save.", failure),
                frame ? ImageViewRGB32(frame) : ImageViewRGB32()
            );
            go_home(env.console, story.context);
            const std::optional<StoryFailure> not_loaded = reload_latest_save(story);
            if (!not_loaded){
                plan.mission = pilot.main_mission();
                plan.loaded = true;
                plan.others_done = pilot.others_done();
                continue;
            }
            env.console.log(std::format("{}: {}", program, *not_loaded), COLOR_RED);
        }

        run.on_stop();
        //  The game waits behind the HOME menu: nothing can attack meanwhile.
        const VideoSnapshot frame = env.console.video().snapshot();
        if (failure.code != GAME_NOT_RUNNING){
            go_home(env.console, story.context);
        }
        OperationFailedExceptionWithScreenshot::fire(
            ErrorReportMode::SEND_ERROR_REPORT,
            std::format("{} stopped: {}. {}", program, failure, advice(failure, program)),
            env.console, frame.frame
        );
    }
}


void FollowStory::program(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    FollowStory_Descriptor::Stats& stats = env.current_stats<FollowStory_Descriptor::Stats>();
    assert_16_9_720p_min(env.logger(), env.console);
    AIPlaysAll::RunResetsScope resets_scope("FollowStory", (int)(uint8_t)RELOADS);
    AIPlaysAll::StoryProgressScope progress_scope("Pokemon Legends: Z-A: Follow the Story", {});

    StoryEnv story{
        .env = env, .context = context, .battle_ai = BATTLE_AI,
        .new_game = NewGameChoices{.language = GAME_LANGUAGE},
    };
    PlzaConsoleBackend backend(story);
    require_player(env.console, context, BUTTON_L);
    if (backend.observe().events.has(ScreenEvent::SWITCH_HOME_MENU)){
        enter_game_from_home(env, context, story, backend, FOLLOW_THE_STORY);
    }

    const std::string done = follow_story(env, story, backend, FollowStoryRun{
        .royale = ROYALE,
        .reloads = RELOADS,
        .mission = MAIN_MISSION,
        .recoverable = NOTIFICATION_ERROR_RECOVERABLE,
        .on_progress = [&](const PilotProgress& more){
            stats.missions += more.missions;
            stats.talks += more.talks;
            stats.battles += more.battles;
            stats.royale += more.royale_battles;
            stats.losses += more.losses;
            stats.heals += more.heals;
            if (more.missions != 0 || more.battles != 0 || more.talks != 0){
                std::string note = std::format(
                    "{} missions, {} talks and {} battles in this run",
                    stats.missions.load(), stats.talks.load(), stats.battles.load()
                );
                if (more.main_mission != 0){
                    note = std::format("Main Mission {}: ", more.main_mission) + note;
                }
                AIPlaysAll::story_progress_note(note);
            }
            //  The next Start goes on from there.
            if (MAIN_MISSION != 0 && more.main_mission > MAIN_MISSION){
                MAIN_MISSION.set((uint8_t)more.main_mission);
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
