/*  BDSP AutoStory - Bicycle
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <cmath>
#include <cstdlib>
#include <format>
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "PokemonBDSP/PokemonBDSP_Navigation.h"
#include "PokemonBDSP/Inference/PokemonBDSP_DialogDetector.h"
#include "PokemonBDSP/Programs/AutoStory/PokemonBDSP_AutoStoryStepIO.h"
#include "PokemonBDSP_AutoStoryBag.h"
#include "PokemonBDSP_AutoStoryMenuActions.h"
#include "PokemonBDSP_AutoStoryTalkOver.h"
#include "PokemonBDSP_AutoStoryTalks.h"
#include "PokemonBDSP_AutoStoryBicycle.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{

using namespace std::chrono_literals;
using Pokemon::Direction;
using Pokemon::StoryFailure;


namespace{

//  Whether the Bag is gone, and a line shows, within "limit" of "Use".
enum class AfterUse{ OVERWORLD, REFUSED, STILL_IN_BAG };
AfterUse after_use(VideoStream& stream, ProControllerContext& context, Milliseconds limit){
    context.wait_for_all_requests();
    const WallClock deadline = current_time() + limit;
    size_t closed = 0;
    while (current_time() < deadline){
        const VideoSnapshot frame = stream.video().snapshot();
        if (frame && ShortDialogDetector().detect(*frame.frame)){
            return AfterUse::REFUSED;
        }
        const bool bag = !frame || bag_pocket_position(*frame.frame) != 0;
        closed = bag ? 0 : closed + 1;
        if (closed >= 8){
            return AfterUse::OVERWORLD;
        }
        context.wait_for(150ms);
    }
    return AfterUse::STILL_IN_BAG;
}

Direction turned(Direction direction){
    return direction == Direction::NORTH || direction == Direction::SOUTH ? Direction::EAST : Direction::SOUTH;
}
Direction back_from(Direction direction){
    return direction == Direction::EAST ? Direction::WEST : Direction::NORTH;
}

}


std::optional<StoryFailure> use_bicycle(VideoStream& stream, ProControllerContext& context, bool on){
    const std::string label = on ? "On the Bicycle" : "Off the Bicycle";
    open_menu_icon(stream, context, MenuCursorPosition::BAG);
    pbf_wait(context, 1000ms);
    if (!find_bag_item_in_open_bag(stream, context, "bicycle", (int)BagPocket::KeyItems)){
        return StoryFailure{.code = "no_bicycle", .detail = "the Bicycle was not found in the Key Items"};
    }
    //  The item's options, then "Use", the first.
    pbf_press_button(context, BUTTON_A, 160ms, 1000ms);
    pbf_press_button(context, BUTTON_A, 160ms, 500ms);
    const AfterUse end = after_use(stream, context, 8s);
    if (end == AfterUse::OVERWORLD){
        talk_over(stream, context, label, {.settle = settle_rule(SettleKind::TALK)});
        stream.log(std::format("[Bicycle] {}: used.", label));
        return std::nullopt;
    }
    return StoryFailure{
        .code = "bicycle_refused",
        .detail = end == AfterUse::REFUSED ? label + ": the game says something instead" : label + ": the Bag stays open"
    };
}

int ride_sidestep(size_t tries){
    const int tiles = (int)tries + 1;
    return tries % 2 == 0 ? tiles : -tiles;
}

std::optional<StoryFailure> ride_to_door(
    VideoStream& stream, ProControllerContext& context,
    Direction direction, const std::string& banner
){
    //  The Cycling Road is four screens of trainers; each battle can take
    //  minutes, and only the riding counts here.
    constexpr size_t MAX_STRETCHES = 40;
    constexpr size_t MAX_SIDESTEPS = 8;
    const std::string label = "The ride " + Pokemon::direction_name(direction);

    ConsoleStoryStepIO io(stream, context);
    size_t sidesteps = 0;
    for (size_t stretch = 0; stretch < MAX_STRETCHES; stretch++){
        const WarpSeen seen = io.run_into_door(
            direction, false, {.drive_hold = 8000ms, .fade_timeout = 8000ms, .dark_from = 0ms}, banner
        );
        if (seen.fade != WarpFade::NONE || !seen.banner.empty()){
            io.settle(BUTTON_B, label, SettleKind::TALK, "");
            return std::nullopt;
        }
        if (dialogue_opens(stream, context, 1000ms)){
            io.fight("");
            sidesteps = 0;
            continue;
        }
        if (!io.route().holding_against_wall(direction, label)){
            sidesteps = 0;
            continue;
        }
        if (dialogue_opens(stream, context, 300ms)){
            io.fight("");
            continue;
        }
        if (sidesteps >= MAX_SIDESTEPS){
            return StoryFailure{.code = "ride_blocked", .detail = label + ": something stays in the way"};
        }
        const int aside = ride_sidestep(sidesteps++);
        const Direction side = aside > 0 ? turned(direction) : back_from(turned(direction));
        stream.log(std::format("[Bicycle] In the way: {} tiles {}.", std::abs(aside), Pokemon::direction_name(side)));
        const WalkResult walk = io.route().walk_taps(side, (size_t)std::abs(aside), label);
        if (walk.stop == WalkStop::DIALOG){
            io.fight("");
        }
    }
    return StoryFailure{.code = "ride_no_door", .detail = label + ": no door took us in"};
}



}
}
}
