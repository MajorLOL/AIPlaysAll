/*  PokemonLZA - Shiny Hunt - Own Route
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 */

#include <format>
#include "Common/Cpp/Exceptions.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonFramework/VideoPipeline/VideoOverlay.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "CommonTools/StartupChecks/VideoResolutionCheck.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Programs/NintendoSwitch_GameEntry.h"
#include "Pokemon/Pokemon_Strings.h"
#include "VideoGames/PokemonLA/Inference/Sounds/PokemonLA_ShinySoundDetector.h"
#include "VideoGames/PokemonLZA/Inference/Map/PokemonLZA_LocationNameReader.h"
#include "VideoGames/PokemonLZA/Programs/PokemonLZA_RouteRunner.h"
#include "PokemonLZA_ShinyHunt_OwnRoute.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{

using namespace Pokemon;
using namespace std::chrono_literals;


ShinyHunt_OwnRoute_Descriptor::ShinyHunt_OwnRoute_Descriptor()
    : SingleSwitchProgramDescriptor(
        "PokemonLZA:ShinyHunt-OwnRoute",
        STRING_POKEMON + " LZA", "Own Route",
        "",
        "Shiny hunt anywhere: write down a route that makes the wild " + STRING_POKEMON + " appear again (fast travel, stairs, a warp pad, "
        "walking out of view), or pick one of the spots.",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_NoRestrictions,
        FeedbackType::REQUIRED,
        AllowCommandsWhenRunning::DISABLE_COMMANDS
    )
{}
class ShinyHunt_OwnRoute_Descriptor::Stats : public StatsTracker{
public:
    Stats()
        : rounds(m_stats["Rounds"])
        , shinies(m_stats["Shiny Sounds"])
        , errors(m_stats["Errors"])
    {
        m_display_order.emplace_back("Rounds");
        m_display_order.emplace_back("Shiny Sounds");
        m_display_order.emplace_back("Errors", HIDDEN_IF_ZERO);
    }

    std::atomic<uint64_t>& rounds;
    std::atomic<uint64_t>& shinies;
    std::atomic<uint64_t>& errors;
};
std::unique_ptr<StatsTracker> ShinyHunt_OwnRoute_Descriptor::make_stats() const{
    return std::unique_ptr<StatsTracker>(new Stats());
}


namespace{

//  In through the gate, as far as `run`, and back to the gate by fast travel.
HuntRoute wild_zone_route(Location zone, Milliseconds run){
    return HuntRoute{
        .start = {
            {.action = RouteAction::FLY_TO, .location = zone},
        },
        .round = {
            {.action = RouteAction::ENTER, .y = 1, .duration = 10s},
            {.action = RouteAction::RUN, .y = 1, .duration = run},
            {.action = RouteAction::WAIT, .duration = 1000ms},
            {.action = RouteAction::FLY_IN_PLACE},
        },
    };
}

std::string spot_notes(HuntSpot spot){
    switch (spot){
    case HuntSpot::OWN_ROUTE:
        return "Fill in the two tables. A round has to end where it began.";
    case HuntSpot::CENTRICO_PLAZA:
        return "Fast travels to Centrico Plaza over and over. Wild Zone 20 is next to it, and its Pokémon can be heard from there.<br>"
            "<b>Not tried on a console yet.</b>";
    case HuntSpot::WILD_ZONE_20:
        return "Into Wild Zone 20 by its gate, and back by fast travel. "
            "Most of its alphas are further in than this route goes: put the steps in the tables and make it longer.<br>"
            "<b>Not tried on a console yet.</b>";
    case HuntSpot::ALPHA_CLAWITZER:
        return "Into Wild Zone 11 by its gate, and back by fast travel. "
            "Where the alpha stands is not in the route yet: put the steps in the tables and lead them there.<br>"
            "<b>Not tried on a console yet.</b>";
    case HuntSpot::ALPHA_PIKACHU:
        return "Into Wild Zone 6 by its gate, and back by fast travel. "
            "Where the alpha stands is not in the route yet: put the steps in the tables and lead them there.<br>"
            "<b>Not tried on a console yet.</b>";
    case HuntSpot::STAIRS_OR_WARP_PAD:
        return "Through the stairs, the door or the warp pad and back again. "
            "Stand right in front of it (or on it), with the A button showing.<br>"
            "<b>Not tried on a console yet.</b>";
    case HuntSpot::OUT_OF_VIEW:
        return "Runs away from the spot and back again, far enough for its Pokémon to go away and come back. "
            "Stand at the spot with your back to free ground, and the camera behind you.<br>"
            "<b>Not tried on a console yet.</b>";
    }
    throw InternalProgramError(nullptr, PA_CURRENT_FUNCTION, "Unknown spot.");
}

}  // namespace

HuntRoute built_in_route(HuntSpot spot){
    switch (spot){
    case HuntSpot::OWN_ROUTE:
        return {};
    case HuntSpot::CENTRICO_PLAZA:
        return HuntRoute{
            .start = {{.action = RouteAction::FLY_TO, .location = Location::CENTRICO_PLAZA}},
            .round = {{.action = RouteAction::FLY_IN_PLACE}},
        };
    case HuntSpot::WILD_ZONE_20:
        return wild_zone_route(Location::WILD_ZONE_20_NO_DISTORTION, 3000ms);
    case HuntSpot::ALPHA_CLAWITZER:
        return wild_zone_route(Location::WILD_ZONE_11, 3000ms);
    case HuntSpot::ALPHA_PIKACHU:
        return wild_zone_route(Location::WILD_ZONE_6, 3000ms);
    case HuntSpot::STAIRS_OR_WARP_PAD:
        return HuntRoute{
            .start = {},
            .round = {
                {.action = RouteAction::ENTER},
                {.action = RouteAction::WAIT, .duration = 1000ms},
                //  The player comes out with the back to it.
                {.action = RouteAction::ENTER, .y = -1, .duration = 1500ms},
                {.action = RouteAction::WAIT, .duration = 1000ms},
            },
        };
    case HuntSpot::OUT_OF_VIEW:
        //  The times that Shuttle Run of the Hyperspace Hunter starts from.
        return HuntRoute{
            .start = {},
            .round = {
                {.action = RouteAction::RUN, .y = -1, .duration = 5000ms},
                {.action = RouteAction::RUN, .y = 1, .duration = 5500ms},
                {.action = RouteAction::WAIT, .duration = 1000ms},
            },
        };
    }
    throw InternalProgramError(nullptr, PA_CURRENT_FUNCTION, "Unknown spot.");
}


ShinyHunt_OwnRoute::~ShinyHunt_OwnRoute(){
    COPY_TO_TABLES.remove_listener(static_cast<ButtonListener&>(*this));
    SPOT.remove_listener(*this);
}
ShinyHunt_OwnRoute::ShinyHunt_OwnRoute()
    : DURATION("<b>Duration:</b><br>Run the program this long.", LockMode::UNLOCK_WHILE_RUNNING, "5 h")
    , SPOT(
        "<b>Hunt Route:</b>",
        {
            {HuntSpot::OWN_ROUTE,          "own-route",          "My own route (the tables below)"},
            {HuntSpot::CENTRICO_PLAZA,     "centrico-plaza",     "Centrico Plaza, by fast travel"},
            {HuntSpot::WILD_ZONE_20,       "wild-zone-20",       "Wild Zone 20"},
            {HuntSpot::ALPHA_CLAWITZER,    "alpha-clawitzer",    "Alpha Clawitzer (Wild Zone 11)"},
            {HuntSpot::ALPHA_PIKACHU,      "alpha-pikachu",      "Alpha Pikachu (Wild Zone 6)"},
            {HuntSpot::STAIRS_OR_WARP_PAD, "stairs-or-warp-pad", "Stairs, door or warp pad where you stand"},
            {HuntSpot::OUT_OF_VIEW,        "out-of-view",        "Run out of view and back where you stand"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        HuntSpot::CENTRICO_PLAZA
    )
    , SPOT_NOTES("")
    , COPY_TO_TABLES(
        "<b>Change this route:</b><br>Puts its steps in the tables of your own route. That replaces what is in them.",
        "Put the Steps in the Tables"
    )
    , START(
        "<b>To the Spot:</b><br>"
        "Played once, and again after a round that went wrong. Leave it empty to start where you stand."
    )
    , ROUND(
        "<b>Each Round:</b><br>"
        "Played over and over: whatever makes the wild Pokémon appear again, back to where it began."
    )
    , LANGUAGE(
        "<b>Game Language:</b><br>Only for \"Fast travel to\", which reads the names of the places.",
        LocationNameOCR::instance().languages(),
        LockMode::LOCK_WHILE_RUNNING,
        false
    )
    , SHINY_DETECTED("Shiny Detected", "", "1000 ms", ShinySoundDetectedAction::NOTIFY_ON_FIRST_ONLY)
    , NOTIFICATION_STATUS("Status Update", true, false, std::chrono::seconds(3600))
    , NOTIFICATIONS({
        &NOTIFICATION_STATUS,
        &SHINY_DETECTED.NOTIFICATIONS,
        &NOTIFICATION_PROGRAM_FINISH,
        &NOTIFICATION_ERROR_FATAL,
    })
{
    PA_ADD_STATIC(SHINY_REQUIRES_AUDIO);
    PA_ADD_OPTION(DURATION);
    PA_ADD_OPTION(SPOT);
    PA_ADD_STATIC(SPOT_NOTES);
    PA_ADD_STATIC(COPY_TO_TABLES);
    PA_ADD_OPTION(START);
    PA_ADD_OPTION(ROUND);
    PA_ADD_OPTION(LANGUAGE);
    PA_ADD_OPTION(SHINY_DETECTED);
    PA_ADD_OPTION(NOTIFICATIONS);

    ShinyHunt_OwnRoute::on_config_value_changed(this);
    SPOT.add_listener(*this);
    COPY_TO_TABLES.add_listener(static_cast<ButtonListener&>(*this));
}

void ShinyHunt_OwnRoute::on_config_value_changed(void* object){
    const HuntSpot spot = SPOT;
    const bool own = spot == HuntSpot::OWN_ROUTE;
    SPOT_NOTES.set_text(spot_notes(spot));
    COPY_TO_TABLES.set_visibility(own ? ConfigOptionState::HIDDEN : ConfigOptionState::ENABLED);
    START.set_visibility(own ? ConfigOptionState::ENABLED : ConfigOptionState::HIDDEN);
    ROUND.set_visibility(own ? ConfigOptionState::ENABLED : ConfigOptionState::HIDDEN);
}

void ShinyHunt_OwnRoute::on_press(ButtonCell& button){
    if (SPOT == HuntSpot::OWN_ROUTE){
        return;
    }
    const HuntRoute route = built_in_route(SPOT);
    START.set_steps(route.start);
    ROUND.set_steps(route.round);
    SPOT.set(HuntSpot::OWN_ROUTE);
}

HuntRoute ShinyHunt_OwnRoute::chosen_route() const{
    return SPOT == HuntSpot::OWN_ROUTE
        ? HuntRoute{START.snapshot(), ROUND.snapshot()}
        : built_in_route(SPOT);
}


void ShinyHunt_OwnRoute::program(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    const HuntRoute route = chosen_route();
    if (route.round.empty()){
        throw UserSetupError(env.console, "The table \"Each Round\" is empty.");
    }
    check_route(route.start, env.console, LANGUAGE);
    check_route(route.round, env.console, LANGUAGE);
    assert_16_9_720p_min(env.logger(), env.console);
    SHINY_DETECTED.check_audio_input(env.console, env.console, context);

    //  Connect the controller.
    require_player(env.console, context, BUTTON_L);

    ShinyHunt_OwnRoute_Descriptor::Stats& stats = env.current_stats<ShinyHunt_OwnRoute_Descriptor::Stats>();
    ShinySoundHandler shiny_sound_handler(SHINY_DETECTED);
    PokemonLA::ShinySoundDetector shiny_detector(env.console, [&](float error_coefficient) -> bool {
        //  Warning: This callback will be run from a different thread than this function.
        stats.shinies++;
        env.update_stats();
        env.console.overlay().add_log("Shiny Sound Detected!", COLOR_YELLOW);
        return shiny_sound_handler.on_shiny_sound(
            env, env.console,
            stats.shinies,
            error_coefficient
        );
    });

    const WallClock start_time = current_time();
    std::optional<RouteFailure> failure;
    run_until<ProControllerContext>(
        env.console, context,
        [&](ProControllerContext& scope){
            failure = run_route_hunt(
                route.start, route.round,
                make_route_hooks(env.console, scope, LANGUAGE),
                RouteHuntCallbacks{
                    .keep_going = [&]{
                        scope.wait_for_all_requests();
                        shiny_sound_handler.process_pending(scope);
                        send_program_status_notification(env, NOTIFICATION_STATUS);
                        return current_time() < start_time + DURATION.get();
                    },
                    .round_done = [&]{
                        scope.wait_for_all_requests();
                        stats.rounds++;
                        env.update_stats();
                    },
                    .failed = [&](const RouteFailure& failed){
                        stats.errors++;
                        env.update_stats();
                        env.log_warning(std::format("Step {} went wrong: {}", failed.step, failed.reason));
                        env.console.overlay().add_log(std::format("Step {} Went Wrong", failed.step), COLOR_RED);
                    },
                }
            );
        },
        {{shiny_detector}}
    );

    shiny_sound_handler.process_pending(context);
    if (failure){
        OperationFailedExceptionWithScreenshot::fire(
            ErrorReportMode::NO_ERROR_REPORT,
            std::format("{} rounds in a row went wrong. The last one at step {}: {}", MOST_ROUTE_FAILURES, failure->step, failure->reason),
            env.console
        );
    }
    go_home(env.console, context);
    send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH);
}



}
}
}
