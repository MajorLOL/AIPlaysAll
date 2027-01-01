/*  BDSP AutoStory - Hidden moves
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <format>
#include <string>
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "PokemonBDSP/Programs/AutoStory/Detect/PokemonBDSP_AutoStoryJourneyScreens.h"
#include "PokemonBDSP/Programs/AutoStory/Utils/PokemonBDSP_AutoStoryRouteInput.h"
#include "PokemonBDSP/Programs/AutoStory/Utils/PokemonBDSP_AutoStoryWalkScreen.h"
#include "PokemonBDSP_AutoStoryMenuSteps.h"
#include "PokemonBDSP_AutoStoryTalkOver.h"
#include "PokemonBDSP_AutoStoryTalks.h"
#include "PokemonBDSP_AutoStoryFieldMoves.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{

using namespace std::chrono_literals;
using Pokemon::StoryFailure;


namespace{

//  Turns to what is before us and presses A until a line opens. (A wild
//  Pokemon or a passer-by can take one press.)
bool ask_for_move(VideoStream& stream, ProControllerContext& context, const FieldMoveArgs& args){
    for (size_t attempt = 0; attempt < 3; attempt++){
        route_turn(stream, context, args.direction);
        pbf_wait(context, 300ms);
        pbf_press_button(context, BUTTON_A, 80ms, 0ms);
        context.wait_for_all_requests();
        if (dialogue_opens(stream, context, 2000ms)){
            return true;
        }
    }
    return false;
}

//  Through the Pokemon's animation to a quiet overworld. A wild Pokemon from
//  under a rock is run from.
void wait_out_the_move(VideoStream& stream, ProControllerContext& context, const std::string& label, HiddenMoveBandWatcher& band){
    //  The band is over soon after the Yes.
    wait_until(stream, context, 4000ms, {{band}});
    talk_over(stream, context, label, {.settle = settle_rule(SettleKind::TALK)});
}

}


std::optional<StoryFailure> use_field_move(
    VideoStream& stream, ProControllerContext& context, const FieldMoveArgs& args
){
    const std::string label(field_move_name(args.move));
    context.wait_for_all_requests();
    const VideoSnapshot before = stream.video().snapshot();
    if (!ask_for_move(stream, context, args)){
        return StoryFailure{
            .code = "field_move_no_prompt",
            .detail = std::format("{}: nothing there answers to A", label)
        };
    }
    if (!wait_for_choice_menu(stream, context, label, {.limit = 10s, .lines = 3})){
        talk_over(stream, context, label, {.settle = settle_rule(SettleKind::TALK)});
        //  Boulders say so when Strength is at work already.
        if (args.move == FieldMove::STRENGTH){
            stream.log("[Hidden move] strength: no question, so it is taken to be at work already.", COLOR_ORANGE);
            return std::nullopt;
        }
        return StoryFailure{
            .code = "field_move_not_ready",
            .detail = std::format("{}: the game does not offer the move (is the badge or the TM missing?)", label)
        };
    }
    if (std::optional<StoryFailure> failure = choose_entry(stream, context, label, 0)){
        return failure;
    }
    HiddenMoveBandWatcher band;
    wait_out_the_move(stream, context, label, band);
    stream.log(std::format("[Hidden move] {}: the Pokemon's band was {}.", label, band.seen() ? "seen" : "not seen"));

    switch (args.move){
    case FieldMove::CUT:
    case FieldMove::ROCK_SMASH:
        //  The way is free: A there gets no answer now.
        pbf_press_button(context, BUTTON_A, 80ms, 0ms);
        context.wait_for_all_requests();
        if (dialogue_opens(stream, context, 1500ms)){
            talk_over(stream, context, label, {.settle = settle_rule(SettleKind::TALK)});
            return StoryFailure{
                .code = "field_move_failed",
                .detail = std::format("{}: it is still in the way", label)
            };
        }
        return std::nullopt;
    case FieldMove::STRENGTH:
        return std::nullopt;
    case FieldMove::SURF:
    case FieldMove::WATERFALL:
    case FieldMove::ROCK_CLIMB:
        break;
    }
    const VideoSnapshot after = stream.video().snapshot();
    const double change = before && after ? walk_screen_change(*before.frame, *after.frame) : 0;
    stream.log(std::format("[Hidden move] {}: the picture changed by {:.1f}.", label, change));
    if (change < WALK_TAP_BLOCKED_CHANGE && !band.seen()){
        return StoryFailure{
            .code = "field_move_failed",
            .detail = std::format("{}: the player is still where they were", label)
        };
    }
    return std::nullopt;
}



}
}
}
