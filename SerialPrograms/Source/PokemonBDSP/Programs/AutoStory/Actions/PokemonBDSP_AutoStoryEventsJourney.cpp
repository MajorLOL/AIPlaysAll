/*  BDSP AutoStory - Journey Events
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The journey's steps (PokemonBDSP_AutoStoryJourney.h) on the console. Each
 *  looks at the screen for what it was meant to do, and fails when that did
 *  not come: the checkpoint loads its save and tries again.
 *
 */

#include <algorithm>
#include <format>
#include <string>
#include <variant>
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "Pokemon/AutoStory/Pokemon_StoryFailure.h"
#include "PokemonBDSP/Programs/AutoStory/PokemonBDSP_AutoStoryPlaces.h"
#include "PokemonBDSP/Programs/AutoStory/PokemonBDSP_AutoStoryStepIO.h"
#include "PokemonBDSP/Programs/AutoStory/Utils/PokemonBDSP_AutoStoryRouteInput.h"
#include "PokemonBDSP/Programs/AutoStory/Utils/PokemonBDSP_AutoStoryWalkScreen.h"
#include "PokemonBDSP_AutoStoryBicycle.h"
#include "PokemonBDSP_AutoStoryFieldMoves.h"
#include "PokemonBDSP_AutoStoryFly.h"
#include "PokemonBDSP_AutoStoryMenuSteps.h"
#include "PokemonBDSP_AutoStoryTalks.h"
#include "PokemonBDSP_AutoStoryTraining.h"
#include "PokemonBDSP_AutoStoryEvents.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{

using namespace std::chrono_literals;
using Pokemon::Direction;
using Pokemon::StoryFailure;


namespace{

template <typename Args>
const Args& args_of(const BdspStep& step){
    return std::get<Args>(std::get<JourneyStepArgs>(step.args));
}

//  Turns, unless we face that way: then the turn would be a step.
void face(VideoStream& stream, ProControllerContext& context, const BdspRunState& state, Direction direction){
    if (state.pose.facing != direction){
        route_turn(stream, context, direction);
        pbf_wait(context, 200ms);
        context.wait_for_all_requests();
    }
}

//  Whether a push moved only the boulder, or both of us, is the game's: each
//  tile is tapped until the picture has scrolled one.
std::optional<StoryFailure> push(
    VideoStream& stream, ProControllerContext& context,
    const BdspRunState& state, const PushArgs& args, const std::string& label
){
    constexpr size_t MAX_TAPS = 6;
    ConsoleStoryStepIO io(stream, context);
    face(stream, context, state, args.direction);
    for (size_t tile = 0; tile < args.tiles; tile++){
        bool moved = false;
        for (size_t tap = 0; tap < MAX_TAPS && !moved; tap++){
            const WalkResult walk = io.route().walk_taps(args.direction, 1, label);
            if (walk.stop == WalkStop::DIALOG || walk.stop == WalkStop::TRANSITION){
                return StoryFailure{
                    .code = "push_interrupted",
                    .detail = std::format("{}: {} at push {} of {}", label, walk_stop_name(walk.stop), tile + 1, args.tiles)
                };
            }
            moved = walk.moved_chunks > 0;
            if (!moved){
                pbf_wait(context, 400ms);
            }
        }
        if (!moved){
            return StoryFailure{
                .code = "push_blocked",
                .detail = std::format("{}: we did not move at push {} of {}", label, tile + 1, args.tiles)
            };
        }
    }
    return std::nullopt;
}

//  Waits until the picture stands still for 0.8 s, and returns the largest
//  change between two looks.
double wait_until_still(VideoStream& stream, ProControllerContext& context, Milliseconds limit){
    context.wait_for_all_requests();
    const WallClock deadline = current_time() + limit;
    VideoSnapshot last = stream.video().snapshot();
    double most = 0;
    size_t still = 0;
    while (still < 2 && current_time() < deadline){
        context.wait_for(400ms);
        VideoSnapshot now = stream.video().snapshot();
        if (!last || !now){
            last = std::move(now);
            continue;
        }
        const double change = walk_screen_change(*last.frame, *now.frame);
        most = std::max(most, change);
        still = change < WALK_BLOCKED_CHANGE ? still + 1 : 0;
        last = std::move(now);
    }
    return most;
}

std::optional<StoryFailure> slide(
    VideoStream& stream, ProControllerContext& context,
    const BdspRunState& state, const SlideArgs& args, const std::string& label
){
    ConsoleStoryStepIO io(stream, context);
    face(stream, context, state, args.direction);
    bool moved = false;
    for (size_t tap = 0; tap < 3 && !moved; tap++){
        const WalkResult walk = io.route().walk_taps(args.direction, 1, label);
        const double most = wait_until_still(stream, context, 25s);
        moved = walk.moved_chunks > 0 || walk.stop == WalkStop::TRANSITION || most >= WALK_BLOCKED_CHANGE;
        stream.log(std::format("[Slide] {}: the picture changed by at most {:.1f} between two looks.", label, most));
        if (walk.stop == WalkStop::DIALOG || dialogue_opens(stream, context, 300ms)){
            //  A trainer who saw us come by.
            io.fight("");
            moved = true;
        }
    }
    if (!moved){
        return StoryFailure{.code = "slide_did_not_start", .detail = label + ": we did not move"};
    }
    return std::nullopt;
}

std::optional<StoryFailure> choose(
    VideoStream& stream, ProControllerContext& context, const ChooseArgs& args, const std::string& label
){
    if (!wait_for_choice_menu(stream, context, label, {.limit = 60s, .lines = 12})){
        return StoryFailure{.code = "no_menu", .detail = label + ": no menu came up"};
    }
    return choose_entry(stream, context, label, args.index);
}

//  Behind which door the ride ends, by its banner ("" for a gate).
std::string arrival_banner(const BdspRunState& state, const BdspStep& step){
    return step.pose_after ? story_arrival_banner(state.pose.map, step.pose_after->map) : std::string();
}

}


void add_journey_events(StoryEvents& events){
    events["field_move"] = [](StoryEnv& console, BdspRunState&, const BdspStep& step){
        return use_field_move(console.env.console, console.context, args_of<FieldMoveArgs>(step));
    };
    events["push"] = [](StoryEnv& console, BdspRunState& state, const BdspStep& step){
        return push(console.env.console, console.context, state, args_of<PushArgs>(step), step.name);
    };
    events["slide"] = [](StoryEnv& console, BdspRunState& state, const BdspStep& step){
        return slide(console.env.console, console.context, state, args_of<SlideArgs>(step), step.name);
    };
    events["fly"] = [](StoryEnv& console, BdspRunState& state, const BdspStep& step){
        return fly_to(console.env.console, console.context, state.pose, args_of<FlyArgs>(step).to);
    };
    events["bike"] = [](StoryEnv& console, BdspRunState&, const BdspStep& step){
        return use_bicycle(console.env.console, console.context, args_of<BikeArgs>(step).on);
    };
    events["ride"] = [](StoryEnv& console, BdspRunState& state, const BdspStep& step){
        return ride_to_door(
            console.env.console, console.context,
            args_of<RideArgs>(step).direction, arrival_banner(state, step)
        );
    };
    events["buy"] = [](StoryEnv& console, BdspRunState&, const BdspStep& step){
        return buy_for_team(console.env.console, console.context, args_of<BuyArgs>(step).items);
    };
    events["choose"] = [](StoryEnv& console, BdspRunState&, const BdspStep& step){
        return choose(console.env.console, console.context, args_of<ChooseArgs>(step), step.name);
    };
}



}
}
}
