/*  PokemonLZA - Route Runner
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 *  Plays the steps of a RouteTable.
 *
 */

#ifndef PokemonAutomation_PokemonLZA_RouteRunner_H
#define PokemonAutomation_PokemonLZA_RouteRunner_H

#include <functional>
#include <optional>
#include <string>
#include <vector>
#include "CommonFramework/Language.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"
#include "VideoGames/PokemonLZA/Options/PokemonLZA_RouteTable.h"

namespace PokemonAutomation{
namespace NintendoSwitch{

class ConsoleHandle;

namespace PokemonLZA{


//  What a move did to the screen.
struct RouteMove{
    //  How long the player moved for.
    Milliseconds moved = Milliseconds(0);

    //  The overworld went away under the move and came back after this long.
    std::optional<Milliseconds> away;
};

//  What a route needs of the game, for the tests to play it too. The flights
//  leave the game on the overworld, also when they fail.
struct RouteHooks{
    std::function<bool(Location)> fly_to;
    std::function<bool()> fly_in_place;
    std::function<RouteMove(const RouteStep& step, Milliseconds duration)> move;

    //  Runs until the A button shows. False when it did not.
    std::function<bool(const RouteStep& step)> find_button_A;

    //  Presses A, and waits for the screen to go away and come back. False when
    //  the screen stayed.
    std::function<bool()> enter;

    std::function<void()> sit_on_bench;
    std::function<void()> center_camera;
    std::function<void(RouteButton)> press;
    std::function<void(Milliseconds)> wait;
};

//  Why a route ended early: the number of the step (from 1) and what went wrong.
struct RouteFailure{
    size_t step;
    std::string reason;
};

//  Plays the steps in order. An OperationFailedException of a step is a failure
//  of it as well. A move that a change of day and night cuts short is
//  finished after it. One that goes through a door by itself (a short fade) ends there.
std::optional<RouteFailure> run_route(const std::vector<RouteStep>& steps, const RouteHooks& hooks);

//  A hunt that goes round and round. What a round needs to begin with (`start`)
//  is played first, and again after a round that failed.
struct RouteHuntCallbacks{
    std::function<bool()> keep_going;
    std::function<void()> round_done;
    std::function<void(const RouteFailure&)> failed;
};

//  Until keep_going() says no, or the last failure of `MOST_ROUTE_FAILURES` in a row.
constexpr size_t MOST_ROUTE_FAILURES = 5;
std::optional<RouteFailure> run_route_hunt(
    const std::vector<RouteStep>& start, const std::vector<RouteStep>& round,
    const RouteHooks& hooks, const RouteHuntCallbacks& callbacks
);

//  A fade of a door or stairs takes 1 to 2 s, a change of day and night 13 to 14
//  (see leave_zone_gate()).
bool is_day_night_change(Milliseconds away);

//  Throws UserSetupError when a table has a step that needs a language and there
//  is none.
void check_route(const std::vector<RouteStep>& steps, Logger& logger, Language language);

RouteHooks make_route_hooks(ConsoleHandle& console, ProControllerContext& context, Language language);



}
}
}
#endif
