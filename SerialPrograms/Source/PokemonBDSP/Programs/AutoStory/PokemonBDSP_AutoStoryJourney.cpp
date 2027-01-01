/*  BDSP AutoStory - Journey
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <array>
#include <format>
#include <utility>
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Json/JsonObject.h"
#include "Common/Cpp/Json/JsonValue.h"
#include "Pokemon/AutoStory/Data/Pokemon_StoryCheckpointJson.h"
#include "PokemonBDSP_AutoStoryJourney.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{


namespace{

constexpr std::array<std::pair<FieldMove, std::string_view>, 6> FIELD_MOVES{{
    {FieldMove::CUT, "cut"},
    {FieldMove::ROCK_SMASH, "rock_smash"},
    {FieldMove::STRENGTH, "strength"},
    {FieldMove::SURF, "surf"},
    {FieldMove::WATERFALL, "waterfall"},
    {FieldMove::ROCK_CLIMB, "rock_climb"},
}};

Pokemon::Direction direction_of(const JsonObject& args){
    return Pokemon::read_direction(args.get_string_throw("direction"), "direction");
}

}


std::optional<FieldMove> read_field_move(std::string_view name){
    for (const auto& [move, slug] : FIELD_MOVES){
        if (slug == name){
            return move;
        }
    }
    return std::nullopt;
}

std::string_view field_move_name(FieldMove move){
    for (const auto& [known, slug] : FIELD_MOVES){
        if (known == move){
            return slug;
        }
    }
    return "?";
}

std::optional<JourneyStepArgs> parse_journey_args(std::string_view action, const JsonObject& args){
    if (action == "field_move"){
        Pokemon::reject_unknown_keys(args, {"move", "direction", "pose_after"});
        const std::string& name = args.get_string_throw("move");
        const std::optional<FieldMove> move = read_field_move(name);
        if (!move){
            throw ParseException(std::format("unknown field move \"{}\"", name));
        }
        return FieldMoveArgs{.move = *move, .direction = direction_of(args)};
    }
    if (action == "push"){
        Pokemon::reject_unknown_keys(args, {"direction", "tiles", "pose_after"});
        const int64_t tiles = args.get_integer_throw("tiles");
        if (tiles <= 0){
            throw ParseException("push \"tiles\" must be positive");
        }
        return PushArgs{.direction = direction_of(args), .tiles = (size_t)tiles};
    }
    if (action == "slide"){
        Pokemon::reject_unknown_keys(args, {"direction", "pose_after"});
        return SlideArgs{.direction = direction_of(args)};
    }
    if (action == "fly"){
        Pokemon::reject_unknown_keys(args, {"to", "pose_after"});
        return FlyArgs{.to = args.get_string_throw("to")};
    }
    if (action == "bike"){
        Pokemon::reject_unknown_keys(args, {"on", "pose_after"});
        return BikeArgs{.on = args.get_boolean_throw("on")};
    }
    if (action == "ride"){
        Pokemon::reject_unknown_keys(args, {"direction", "pose_after"});
        return RideArgs{.direction = direction_of(args)};
    }
    if (action == "buy"){
        Pokemon::reject_unknown_keys(args, {"items", "pose_after"});
        return BuyArgs{.items = Pokemon::read_story_items(args.get_value_throw("items"), "items")};
    }
    if (action == "choose"){
        Pokemon::reject_unknown_keys(args, {"index", "pose_after"});
        const int64_t index = args.get_integer_throw("index");
        if (index < 0){
            throw ParseException("choose \"index\" must not be negative");
        }
        return ChooseArgs{.index = (size_t)index};
    }
    return std::nullopt;
}



}
}
}
