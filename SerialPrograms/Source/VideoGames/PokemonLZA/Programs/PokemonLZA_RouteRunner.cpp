/*  PokemonLZA - Route Runner
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 */

#include <algorithm>
#include <format>
#include <memory>
#include "Common/Cpp/Exceptions.h"
#include "CommonFramework/Exceptions/OperationFailedException.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_Superscalar.h"
#include "NintendoSwitch/NintendoSwitch_ConsoleHandle.h"
#include "VideoGames/PokemonLZA/Inference/PokemonLZA_OverworldPartySelectionDetector.h"
#include "PokemonLZA_BasicNavigation.h"
#include "PokemonLZA_FastTravelNavigation.h"
#include "PokemonLZA_RouteRunner.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{

using namespace std::chrono_literals;


bool is_day_night_change(Milliseconds away){
    return away >= 6s;
}

namespace{

void move(const RouteStep& step, const RouteHooks& hooks){
    //  A day or a night takes minutes, so two changes under one move is one that
    //  was read wrong.
    Milliseconds left = step.duration;
    for (size_t changes = 0; changes < 3 && left > 0ms; changes++){
        const RouteMove done = hooks.move(step, left);
        if (!done.away || !is_day_night_change(*done.away)){
            return;
        }
        left -= std::min(left, done.moved);
    }
}

bool enter(const RouteStep& step, const RouteHooks& hooks){
    //  A press can be lost to a change of day and night.
    for (size_t tries = 0; tries < 3; tries++){
        if (step.duration > 0ms && !hooks.find_button_A(step)){
            return false;
        }
        if (hooks.enter()){
            return true;
        }
    }
    return false;
}

std::string run_step(const RouteStep& step, const RouteHooks& hooks){
    switch (step.action){
    case RouteAction::FLY_TO:
        return hooks.fly_to(step.location)
            ? "" : "Could not fast travel to " + get_location_item_from_enum(step.location).slug + ".";
    case RouteAction::FLY_IN_PLACE:
        return hooks.fly_in_place() ? "" : "Could not fast travel to where the player is.";
    case RouteAction::RUN:
    case RouteAction::WALK:
    case RouteAction::ROLL:
        move(step, hooks);
        return "";
    case RouteAction::ENTER:
        return enter(step, hooks) ? "" : "The A button did not show, or did not lead anywhere.";
    case RouteAction::SIT_ON_BENCH:
        hooks.sit_on_bench();
        return "";
    case RouteAction::CENTER_CAMERA:
        hooks.center_camera();
        return "";
    case RouteAction::PRESS_BUTTON:
        hooks.press(step.button);
        return "";
    case RouteAction::WAIT:
        hooks.wait(step.duration);
        return "";
    }
    throw InternalProgramError(nullptr, PA_CURRENT_FUNCTION, "Unknown step of a route.");
}

}  // namespace


std::optional<RouteFailure> run_route(const std::vector<RouteStep>& steps, const RouteHooks& hooks){
    for (size_t c = 0; c < steps.size(); c++){
        std::string reason;
        try{
            reason = run_step(steps[c], hooks);
        }catch (OperationFailedException& e){
            reason = e.message();
        }
        if (!reason.empty()){
            return RouteFailure{c + 1, std::move(reason)};
        }
    }
    return std::nullopt;
}


std::optional<RouteFailure> run_route_hunt(
    const std::vector<RouteStep>& start, const std::vector<RouteStep>& round,
    const RouteHooks& hooks, const RouteHuntCallbacks& callbacks
){
    bool at_start = false;
    size_t failures = 0;
    while (callbacks.keep_going()){
        std::optional<RouteFailure> failure;
        if (!at_start){
            failure = run_route(start, hooks);
        }
        at_start = true;
        if (!failure){
            failure = run_route(round, hooks);
            if (failure){
                failure->step += start.size();
            }
        }
        if (!failure){
            failures = 0;
            callbacks.round_done();
            continue;
        }
        at_start = false;
        callbacks.failed(*failure);
        failures++;
        if (failures >= MOST_ROUTE_FAILURES){
            return failure;
        }
    }
    return std::nullopt;
}


void check_route(const std::vector<RouteStep>& steps, Logger& logger, Language language){
    const bool reads_names = std::any_of(steps.begin(), steps.end(), [](const RouteStep& step){
        return step.action == RouteAction::FLY_TO;
    });
    if (reads_names && language == Language::None){
        throw UserSetupError(logger, "Choose the language of the game: the route has a fast travel to a place, which is read from the list of the game.");
    }
}


namespace{

//  Tries a flight again while wild Pokemon are after the player. One that did
//  not start leaves the map or its menu open.
FastTravelState fly(ConsoleHandle& console, ProControllerContext& context, const std::function<FastTravelState()>& try_flight){
    for (size_t tries = 0; tries < 3; tries++){
        const FastTravelState state = try_flight();
        if (state == FastTravelState::SUCCESS){
            return state;
        }
        map_to_overworld(console, context);
        if (state != FastTravelState::PURSUED){
            return state;
        }
        console.log_warning("No fast travel from here now: wild Pokemon are after the player.");
        context.wait_for(5s);
    }
    return FastTravelState::PURSUED;
}

RouteMove move_player(ConsoleHandle& console, ProControllerContext& context, const RouteStep& step, Milliseconds duration){
    OverworldPartySelectionOverWatcher overworld_gone(COLOR_WHITE, &console.overlay(), 400ms);
    context.wait_for_all_requests();
    const WallClock start = current_time();
    const int ret = run_until<ProControllerContext>(
        console, context,
        [&](ProControllerContext& scope){
            switch (step.action){
            case RouteAction::ROLL:
                for (Milliseconds left = duration; left > 0ms; left -= std::min<Milliseconds>(left, 1000ms)){
                    pbf_controller_state(scope, BUTTON_Y, DPAD_NONE, {step.x, step.y}, {0, 0}, 160ms);
                    pbf_move_left_joystick(scope, {step.x, step.y}, 840ms, 0ms);
                }
                break;
            case RouteAction::RUN:
                ssf_press_button(scope, BUTTON_B, 0ms, std::min<Milliseconds>(duration, 500ms), 0ms);
                [[fallthrough]];
            default:
                pbf_move_left_joystick(scope, {step.x, step.y}, duration, 0ms);
                break;
            }
        },
        {overworld_gone}
    );
    context.wait_for_all_requests();
    const WallClock stopped = current_time();
    if (ret != 0){
        return RouteMove{duration, std::nullopt};
    }
    wait_until_overworld(console, context, 50s);
    RouteMove done;
    //  The watcher takes 400 ms to believe it.
    done.moved = std::max<Milliseconds>(0ms, std::chrono::duration_cast<Milliseconds>(stopped - start) - 400ms);
    done.away = std::chrono::duration_cast<Milliseconds>(current_time() - stopped);
    console.log_info(is_day_night_change(*done.away) ? "Day or night fell on the way." : "Went through a door on the way.");
    return done;
}

bool press_A_and_enter(ConsoleHandle& console, ProControllerContext& context){
    OverworldPartySelectionOverWatcher overworld_gone(COLOR_WHITE, &console.overlay(), 200ms);
    context.wait_for_all_requests();
    const int ret = run_until<ProControllerContext>(
        console, context,
        [](ProControllerContext& scope){
            pbf_press_button(scope, BUTTON_A, 160ms, 1840ms);
            pbf_press_button(scope, BUTTON_A, 160ms, 1840ms);
        },
        {overworld_gone}
    );
    if (ret != 0){
        return false;
    }
    wait_until_overworld(console, context, 50s);
    return true;
}

void press_button(ProControllerContext& context, RouteButton button){
    const auto press = [&](Button which){
        pbf_press_button(context, which, 160ms, 340ms);
    };
    const auto press_dpad = [&](DpadPosition position){
        pbf_press_dpad(context, position, 160ms, 340ms);
    };
    switch (button){
    case RouteButton::A:          press(BUTTON_A); break;
    case RouteButton::B:          press(BUTTON_B); break;
    case RouteButton::X:          press(BUTTON_X); break;
    case RouteButton::Y:          press(BUTTON_Y); break;
    case RouteButton::L:          press(BUTTON_L); break;
    case RouteButton::R:          press(BUTTON_R); break;
    case RouteButton::ZL:         press(BUTTON_ZL); break;
    case RouteButton::ZR:         press(BUTTON_ZR); break;
    case RouteButton::PLUS:       press(BUTTON_PLUS); break;
    case RouteButton::DPAD_UP:    press_dpad(DPAD_UP); break;
    case RouteButton::DPAD_DOWN:  press_dpad(DPAD_DOWN); break;
    case RouteButton::DPAD_LEFT:  press_dpad(DPAD_LEFT); break;
    case RouteButton::DPAD_RIGHT: press_dpad(DPAD_RIGHT); break;
    }
}

}  // namespace


RouteHooks make_route_hooks(ConsoleHandle& console, ProControllerContext& context, Language language){
    //  At the gate of a wild zone the map opens on its icon, elsewhere the icon
    //  is a little above the player (see ShinyHunt_FlySpotReset). What worked
    //  last comes first.
    auto push_cursor = std::make_shared<bool>(true);
    return RouteHooks{
        .fly_to = [&console, &context, language](Location location){
            return fly(console, context, [&]{
                return open_map_and_fly_to(console, context, language, location);
            }) == FastTravelState::SUCCESS;
        },
        .fly_in_place = [&console, &context, push_cursor]{
            for (size_t tries = 0; tries < 2; tries++){
                const FastTravelState state = fly(console, context, [&]{
                    if (!open_map(console, context, false, true)){
                        return FastTravelState::PURSUED;
                    }
                    if (*push_cursor){
                        pbf_move_left_joystick(context, {0, +0.5}, 100ms, 200ms);
                    }
                    return fly_from_map(console, context);
                });
                if (state != FastTravelState::NOT_AT_FLY_SPOT){
                    return state == FastTravelState::SUCCESS;
                }
                *push_cursor = !*push_cursor;
            }
            return false;
        },
        .move = [&console, &context](const RouteStep& step, Milliseconds duration){
            return move_player(console, context, step, duration);
        },
        .find_button_A = [&console, &context](const RouteStep& step){
            int ret = run_towards_gate_with_A_button(console, context, step.x, step.y, step.duration);
            if (ret == 1){
                ret = run_towards_gate_with_A_button(console, context, step.x, step.y, step.duration);
            }
            context.wait_for_all_requests();
            return ret == 0;
        },
        .enter = [&console, &context]{
            return press_A_and_enter(console, context);
        },
        .sit_on_bench = [&console, &context]{
            sit_on_bench(console, context);
            context.wait_for(100ms);
        },
        .center_camera = [&context]{
            pbf_press_button(context, BUTTON_L, 100ms, 500ms);
        },
        .press = [&context](RouteButton button){
            press_button(context, button);
        },
        .wait = [&context](Milliseconds duration){
            pbf_wait(context, duration);
        },
    };
}



}
}
}
