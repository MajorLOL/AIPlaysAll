/*  PokemonLZA - Royale farmer
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 */

#include <atomic>
#include <format>
#include <optional>
#include <string>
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
#include "VideoGames/PokemonLZA/Programs/AutoStory/PokemonLZA_AutoStory.h"
#include "VideoGames/PokemonLZA/Programs/AutoStory/PokemonLZA_AutoStoryConsoleBackend.h"
#include "VideoGames/PokemonLZA/Programs/Pilot/PokemonLZA_PilotConsole.h"
#include "VideoGames/PokemonLZA/Programs/PokemonLZA_BasicNavigation.h"
#include "VideoGames/PokemonLZA/Programs/PokemonLZA_FastTravelNavigation.h"
#include "VideoGames/PokemonLZA/Programs/PokemonLZA_GameEntry.h"
#include "PokemonLZA_RoyaleFarmer.h"
#include "PokemonLZA_RoyaleRun.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{

using namespace std::chrono_literals;
using namespace Pokemon;


RoyaleFarmer_Descriptor::RoyaleFarmer_Descriptor()
    : SingleSwitchProgramDescriptor(
        "PokemonLZA:RoyaleFarmer",
        std::format("{} LZA", STRING_POKEMON), "Royale Farmer",
        "Programs/PokemonLZA/RoyaleFarmer.html",
        "Battle in the Battle Zones of the Z-A Royale, night after night, for ticket points and money. "
        "Start it on the overworld, once you can fly to a Battle Zone. "
        "It does not walk to promotion matches or missions: do those yourself.",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_NoRestrictions,
        FeedbackType::REQUIRED,
        AllowCommandsWhenRunning::DISABLE_COMMANDS
    )
{}

struct RoyaleFarmer_Descriptor::Stats : public StatsTracker{
    Stats()
        : nights(m_stats["Nights"])
        , battles(m_stats["Battles"])
        , losses(m_stats["Losses"])
        , heals(m_stats["Heals"])
        , reloads(m_stats["Reloads"])
        , errors(m_stats["Errors"])
    {
        m_display_order.emplace_back("Nights");
        m_display_order.emplace_back("Battles");
        m_display_order.emplace_back("Losses", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Heals", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Reloads", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Errors", HIDDEN_IF_ZERO);
    }
    std::atomic<uint64_t>& nights;
    std::atomic<uint64_t>& battles;
    std::atomic<uint64_t>& losses;
    std::atomic<uint64_t>& heals;
    std::atomic<uint64_t>& reloads;
    std::atomic<uint64_t>& errors;
};
std::unique_ptr<StatsTracker> RoyaleFarmer_Descriptor::make_stats() const{
    return std::make_unique<Stats>();
}


RoyaleFarmer::RoyaleFarmer()
    : GAME_LANGUAGE(
        "<b>Game Language:</b><br>For the names of the places to fly to.",
        new_game_language_database(),
        LockMode::LOCK_WHILE_RUNNING,
        NewGameLanguage::English
    )
    , NIGHTS(
        "<b>Nights:</b><br>Stop after this many nights. 0 = no limit.",
        LockMode::LOCK_WHILE_RUNNING,
        /*default_value=*/5, /*min_value=*/0
    )
    , BATTLES(
        "<b>Battles:</b><br>Stop at the first quiet moment after this many battles. 0 = no limit.",
        LockMode::LOCK_WHILE_RUNNING,
        /*default_value=*/0, /*min_value=*/0
    )
    , BENCH(
        "<b>Sleep Through the Day:</b><br>Fly to the Magenta Pok\u00e9mon Center and sit on the bench there until the night, "
        "instead of waiting up to 16 minutes. You must be able to fly there.",
        LockMode::LOCK_WHILE_RUNNING,
        /*default_value=*/true
    )
    , RELOADS(
        "<b>Loads of the save:</b><br>When it cannot go on, load the latest save and try again, "
        "up to this many times without a battle in between. What was won after that save is lost.",
        LockMode::LOCK_WHILE_RUNNING,
        /*default_value=*/1, /*min_value=*/0, /*max_value=*/5
    )
    , GO_HOME_WHEN_DONE(true)
    , NOTIFICATION_STATUS("Status Update", true, false, std::chrono::seconds(3600))
    , NOTIFICATIONS({
        &NOTIFICATION_STATUS,
        &NOTIFICATION_PROGRAM_FINISH,
        &NOTIFICATION_ERROR_RECOVERABLE,
        &NOTIFICATION_ERROR_FATAL,
    })
{
    PA_ADD_OPTION(GAME_LANGUAGE);
    PA_ADD_OPTION(NIGHTS);
    PA_ADD_OPTION(BATTLES);
    PA_ADD_OPTION(BENCH);
    PA_ADD_OPTION(RELOADS);
    PA_ADD_OPTION(BATTLE_AI);
    PA_ADD_OPTION(GO_HOME_WHEN_DONE);
    PA_ADD_OPTION(NOTIFICATIONS);
}


namespace{

//  The bench beside the Magenta Pokemon Center: the way is the one of the
//  Helioptile Hunter.
bool sleep_until_night(SingleSwitchProgramEnvironment& env, ProControllerContext& context, Language language){
    env.log("[Royale] It is day: to the bench of the Magenta Pokemon Center.");
    try{
        const FastTravelState flight = open_map_and_fly_to(
            env.console, context, language,
            Location::MAGENTA_POKEMON_CENTER, /*zoom_to_max=*/false, /*clear_filters=*/true
        );
        if (flight != FastTravelState::SUCCESS){
            env.log("[Royale] Could not fly to the Magenta Pokemon Center.", COLOR_RED);
            map_to_overworld(env.console, context);
            return false;
        }
        context.wait_for_all_requests();
        pbf_move_left_joystick(context, {-1, 0}, 700ms, 200ms);
        pbf_move_left_joystick(context, {0, +1}, 500ms, 200ms);
        sit_on_bench(env.console, context);
        //  Away from it, or an A would sit down again.
        pbf_move_left_joystick(context, {0, -1}, 500ms, 200ms);
        context.wait_for_all_requests();
        return true;
    }catch (OperationFailedException& e){
        env.log("[Royale] The bench: " + e.message(), COLOR_RED);
        pbf_mash_button(context, BUTTON_B, 3000ms);
        context.wait_for_all_requests();
        return false;
    }
}

std::string advice(const RoyaleResult& result){
    switch (result.end){
    case RoyaleEnd::NIGHTS_DONE:
        return "All nights are done";
    case RoyaleEnd::BATTLES_DONE:
        return "All battles are done";
    case RoyaleEnd::NO_BATTLES:
        return "Two nights in a row without a battle. "
            "Fly to a Battle Zone yourself by night: if nobody battles there, a promotion match or a mission may be waiting.";
    case RoyaleEnd::NO_NIGHT:
        return "The night does not come. The story does not let the time pass here: play it on first.";
    case RoyaleEnd::LOSING:
        return "Too many battles were lost in a row. Put stronger Pokemon in the party, or moves that suit them better.";
    case RoyaleEnd::NOT_RUNNING:
        return "The HOME menu of the Switch shows. Go back into the game and start the program again.";
    case RoyaleEnd::STUCK:
        break;
    }
    return std::format("It got stuck: {}. Go on from there yourself and start the program again.", result.failure);
}

} // namespace


void RoyaleFarmer::program(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    RoyaleFarmer_Descriptor::Stats& stats = env.current_stats<RoyaleFarmer_Descriptor::Stats>();
    assert_16_9_720p_min(env.logger(), env.console);
    AIPlaysAll::RunResetsScope resets_scope("RoyaleFarmer", (int)(uint8_t)RELOADS);

    StoryEnv story{
        .env = env, .context = context, .battle_ai = BATTLE_AI,
        .new_game = NewGameChoices{.language = GAME_LANGUAGE},
    };
    PlzaConsoleBackend backend(story);
    require_player(env.console, context, BUTTON_L);
    if (backend.observe().events.has(ScreenEvent::SWITCH_HOME_MENU)){
        throw UserSetupError(env.console, "Go into Pokemon Legends: Z-A, stand on the overworld and start the program again.");
    }

    PilotConsole console(story, backend, PilotConsoleOptions{.royale = true});
    RoyaleHooks hooks{
        .pilot = console.hooks(),
        .reload = [&](const StoryFailure& failure){
            AIPlaysAll::run_resets_count();
            const VideoSnapshot frame = env.console.video().snapshot();
            send_program_recoverable_error_notification(
                env, NOTIFICATION_ERROR_RECOVERABLE,
                std::format("{}. Loading the latest save.", failure),
                frame ? ImageViewRGB32(frame) : ImageViewRGB32()
            );
            go_home(env.console, context);
            if (const std::optional<StoryFailure> not_loaded = reload_latest_save(story)){
                env.log(std::format("[Royale] {}", *not_loaded), COLOR_RED);
                return false;
            }
            return true;
        },
        .on_progress = [&, told = RoyaleProgress()](const RoyaleProgress& now) mutable{
            stats.nights += now.nights - told.nights;
            stats.battles += now.battles - told.battles;
            stats.losses += now.losses - told.losses;
            stats.heals += now.heals - told.heals;
            stats.reloads += now.reloads - told.reloads;
            told = now;
            env.update_stats();
            send_program_status_notification(env, NOTIFICATION_STATUS);
        },
    };
    if (BENCH){
        const Language language = new_game_ocr_language(GAME_LANGUAGE);
        hooks.pass_day = [&env, &context, language]{ return sleep_until_night(env, context, language); };
    }

    const RoyaleResult result = run_royale(backend, hooks, RoyaleLimits{
        .nights = NIGHTS,
        .battles = BATTLES,
        .reloads = RELOADS,
    });

    const std::string told = std::format(
        "Royale Farmer: {} battles in {} nights. {}",
        result.done.battles, result.done.nights, advice(result)
    );
    env.log(told, COLOR_BLUE);
    if (result.end == RoyaleEnd::NIGHTS_DONE || result.end == RoyaleEnd::BATTLES_DONE){
        send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH, told);
        GO_HOME_WHEN_DONE.run_end_of_program(context);
        return;
    }

    stats.errors++;
    env.update_stats();
    //  The game waits behind the HOME menu: nothing can attack meanwhile.
    const VideoSnapshot frame = env.console.video().snapshot();
    if (result.end != RoyaleEnd::NOT_RUNNING){
        go_home(env.console, context);
    }
    OperationFailedExceptionWithScreenshot::fire(
        result.end == RoyaleEnd::STUCK ? ErrorReportMode::SEND_ERROR_REPORT : ErrorReportMode::NO_ERROR_REPORT,
        told, env.console, frame.frame
    );
}



} // namespace PokemonLZA
} // namespace NintendoSwitch
} // namespace PokemonAutomation
