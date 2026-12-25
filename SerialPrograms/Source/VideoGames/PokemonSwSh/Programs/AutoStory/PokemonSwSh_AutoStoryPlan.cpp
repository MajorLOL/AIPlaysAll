/*  PokemonSwSh AutoStory: the checkpoints of the story
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <format>
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Json/JsonArray.h"
#include "Common/Cpp/Json/JsonValue.h"
#include "Pokemon/AutoStory/Data/Pokemon_StoryCheckpointJson.h"
#include "PokemonSwSh_AutoStoryMenus.h"
#include "PokemonSwSh_AutoStoryPlan.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{


namespace{

const char* const NEW_GAME_ACTION = "new_game";

using Play = std::function<StoryResult(SwShStoryBackend& backend)>;

Pokemon::StoryStepRun bound(const SwShStoryHooks& hooks, Play play){
    return [&hooks, play = std::move(play)](Pokemon::StoryBackend&, Pokemon::RunState&) -> StoryResult{
        if (hooks.backend == nullptr){
            throw InternalProgramError(nullptr, PA_CURRENT_FUNCTION, "The story was only loaded to list it.");
        }
        return play(*hooks.backend);
    };
}

//  A step without args.
Pokemon::StoryActionParser plain(const SwShStoryHooks& hooks, Play play){
    return [&hooks, play = std::move(play)](const JsonObject& args){
        Pokemon::reject_unknown_keys(args, {});
        return bound(hooks, play);
    };
}

StoryMash read_mash(const JsonObject& args){
    Pokemon::reject_unknown_keys(args, {"b_after_a", "timeout_ms"});
    StoryMash ret;
    if (args.get_value("b_after_a") != nullptr){
        ret.with_b = args.get_boolean_throw("b_after_a");
    }
    if (args.get_value("timeout_ms") != nullptr){
        ret.timeout = Milliseconds(args.get_integer_throw("timeout_ms"));
    }
    return ret;
}

StoryWalkEnd read_walk_end(const std::string& name){
    if (name == "done"){
        return StoryWalkEnd::DONE;
    }
    if (name == "wall"){
        return StoryWalkEnd::WALL;
    }
    if (name == "dialog"){
        return StoryWalkEnd::DIALOG;
    }
    if (name == "fade_black"){
        return StoryWalkEnd::FADE_BLACK;
    }
    if (name == "fade_white"){
        return StoryWalkEnd::FADE_WHITE;
    }
    throw ParseException(std::format("unknown end of a walk: \"{}\"", name));
}

Pokemon::StoryActionParser walk(const SwShStoryHooks& hooks, bool clear_battles){
    return [&hooks, clear_battles](const JsonObject& args){
        StoryWalk walk = read_story_walk(args, clear_battles);
        return bound(hooks, [walk = std::move(walk)](SwShStoryBackend& backend){ return walk_story(backend, walk); });
    };
}

}   //  namespace


StoryWalk read_story_walk(const JsonObject& args, bool clear_battles){
    Pokemon::reject_unknown_keys(args, {"legs", "end", "stall_check"});
    StoryWalk ret;
    ret.clear_battles = clear_battles;
    ret.end = read_walk_end(args.get_string_throw("end"));
    if (args.get_value("stall_check") != nullptr){
        ret.stall_check = args.get_boolean_throw("stall_check");
    }
    if (ret.end == StoryWalkEnd::WALL && !ret.stall_check){
        throw ParseException("a walk to a wall needs the stall check");
    }
    for (const JsonValue& value : args.get_array_throw("legs")){
        const JsonArray& leg = value.to_array_throw();
        if (leg.size() != 2){
            throw ParseException("a leg is [degrees, milliseconds]");
        }
        const StoryWalkLeg read{
            .degrees = leg[0].to_double_throw(),
            .duration = Milliseconds(leg[1].to_integer_throw()),
        };
        if (read.degrees < 0 || read.degrees >= 360 || read.duration <= Milliseconds(0)){
            throw ParseException("a leg goes 0 to 359 degrees, for more than 0 ms");
        }
        ret.legs.push_back(read);
    }
    if (ret.legs.empty()){
        throw ParseException("a walk needs a leg");
    }
    return ret;
}

std::vector<Pokemon::StoryCheckpoint> load_swsh_story(const SwShStoryHooks& hooks){
    Pokemon::StoryActions actions;
    actions[NEW_GAME_ACTION] = plain(hooks, [&hooks](SwShStoryBackend& backend) -> StoryResult{
        if (!hooks.new_game){
            throw InternalProgramError(nullptr, PA_CURRENT_FUNCTION, "No way to make a new game.");
        }
        return hooks.new_game(backend);
    });
    actions["set_options"] = plain(hooks, set_story_options);
    actions["use_potion"] = plain(hooks, use_story_potion);
    actions["talk"] = plain(hooks, [](SwShStoryBackend& backend){ return talk_story(backend, false); });
    actions["talk_until_battle"] = plain(hooks, [](SwShStoryBackend& backend){ return talk_story(backend, true); });
    actions["mash_until_overworld"] = [&hooks](const JsonObject& args){
        return bound(hooks, [mash = read_mash(args)](SwShStoryBackend& backend){ return mash_story(backend, mash); });
    };
    actions["walk"] = walk(hooks, false);
    actions["walk_clearing_battles"] = walk(hooks, true);

    std::vector<Pokemon::StoryCheckpoint> ret;
    for (const auto& [name, text] : swsh_autostory_checkpoint_json()){
        ret.push_back(Pokemon::read_story_checkpoint(parse_json(text), "swsh", name, actions));
    }
    return ret;
}

bool starts_new_game(const Pokemon::StoryCheckpoint& checkpoint){
    return !checkpoint.steps.empty() && checkpoint.steps.front().action == NEW_GAME_ACTION;
}



}
}
}
