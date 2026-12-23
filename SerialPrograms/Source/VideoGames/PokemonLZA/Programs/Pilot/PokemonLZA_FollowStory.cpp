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
#include "PokemonLZA_PilotConsole.h"
#include "PokemonLZA_StoryPilot.h"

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
        "Play the story on from where it is: walk to the marker of the mission, "
        "read on through the talks and battle. "
        "Start it on the overworld, after Main Mission 3. "
        "It stops at what it cannot do yet, such as a mission on the roofs: do that part yourself and start it again.",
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
    PA_ADD_OPTION(ROYALE);
    PA_ADD_OPTION(RELOADS);
    PA_ADD_OPTION(BATTLE_AI);
    PA_ADD_OPTION(GO_HOME_WHEN_DONE);
    PA_ADD_OPTION(NOTIFICATIONS);
}


namespace{

const std::string NO_MISSION_LEFT =
    "Follow the Story: the mission list has no main mission left to guide to. "
    "Either the story is done, or it waits for something else, such as side missions.";

//  What the player can do about it.
std::string advice(const StoryFailure& failure){
    const std::string_view code = failure.code;
    if (code == "nothing_at_mission" || code == "no_way_to_mission" || code == "walk_too_long"){
        return "Go to the mission yourself, which may be up on a roof or down some stairs, and start the program again after it.";
    }
    if (code == "lost_inside"){
        return "Do this part inside the building yourself and start the program again.";
    }
    if (code == "no_mission_marker"){
        return "Look in the mission list what the story waits for, do that and start the program again.";
    }
    if (code == GAME_NOT_RUNNING){
        return "Go back into the game and start the program again.";
    }
    if (code == "battle_too_long" || code == "battle_lost"){
        return "Win this battle yourself and start the program again.";
    }
    return "Do this part yourself and start the program again.";
}

//  From the HOME menu into the game, as the last run left it.
void enter_game_from_home(SingleSwitchProgramEnvironment& env, ProControllerContext& context, StoryEnv& story, PlzaBackend& backend){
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
    env.console.log("Follow the Story: the game is not running. Starting it from its latest save.");
    if (const std::optional<StoryFailure> failure = reload_latest_save(story)){
        throw UserSetupError(env.console, std::format("Start Pokemon Legends: Z-A yourself and then the program again: {}.", *failure));
    }
}

} // namespace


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
        enter_game_from_home(env, context, story, backend);
    }

    size_t reloads_in_vain = 0;
    while (true){
        PilotConsole console(story, backend, PilotConsoleOptions{.royale = ROYALE});
        StoryPilot pilot(console.hooks());
        PilotProgress told;
        pilot.on_progress([&](const PilotProgress& now){
            stats.missions += now.missions - told.missions;
            stats.talks += now.talks - told.talks;
            stats.battles += now.battles - told.battles;
            stats.royale += now.royale_battles - told.royale_battles;
            stats.losses += now.losses - told.losses;
            stats.heals += now.heals - told.heals;
            //  Goals, talks and battles come again after a load.
            if (now.missions != told.missions){
                reloads_in_vain = 0;
            }
            if (now.missions != told.missions || now.battles != told.battles || now.talks != told.talks){
                AIPlaysAll::story_progress_note(std::format(
                    "{} missions, {} talks and {} battles in this run",
                    stats.missions.load(), stats.talks.load(), stats.battles.load()
                ));
            }
            told = now;
            env.update_stats();
        });

        const StoryFailure failure = pilot.play(backend);
        if (failure.code == "no_mission_left"){
            env.console.log(NO_MISSION_LEFT, COLOR_BLUE);
            break;
        }
        env.console.log(std::format("Follow the Story: {}", failure), COLOR_RED);

        if (!failure.repeats && reloads_in_vain < RELOADS){
            reloads_in_vain++;
            stats.reloads++;
            env.update_stats();
            AIPlaysAll::run_resets_count();
            const VideoSnapshot frame = env.console.video().snapshot();
            send_program_recoverable_error_notification(
                env, NOTIFICATION_ERROR_RECOVERABLE,
                std::format("{}. Loading the latest save.", failure),
                frame ? ImageViewRGB32(frame) : ImageViewRGB32()
            );
            go_home(env.console, context);
            const std::optional<StoryFailure> not_loaded = reload_latest_save(story);
            if (!not_loaded){
                continue;
            }
            env.console.log(std::format("Follow the Story: {}", *not_loaded), COLOR_RED);
        }

        stats.errors++;
        env.update_stats();
        //  The game waits behind the HOME menu: nothing can attack meanwhile.
        const VideoSnapshot frame = env.console.video().snapshot();
        if (failure.code != GAME_NOT_RUNNING){
            go_home(env.console, context);
        }
        OperationFailedExceptionWithScreenshot::fire(
            ErrorReportMode::SEND_ERROR_REPORT,
            std::format("Follow the Story stopped: {}. {}", failure, advice(failure)),
            env.console, frame.frame
        );
    }

    env.update_stats();
    send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH, NO_MISSION_LEFT);
    GO_HOME_WHEN_DONE.run_end_of_program(context);
}



} // namespace PokemonLZA
} // namespace NintendoSwitch
} // namespace PokemonAutomation
