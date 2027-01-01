/*  BDSP AutoStory - Journey
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  The steps that the story needs after Floaroma Town: the hidden moves,
 *  boulders and lifts, Fly, the Bicycle, the Poke Marts, catching, and the
 *  questions with more answers than yes and no.
 *
 */

#ifndef PokemonAutomation_PokemonBDSP_AutoStoryJourney_H
#define PokemonAutomation_PokemonBDSP_AutoStoryJourney_H

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>
#include "Pokemon/AutoStory/Grid/Pokemon_GridStoryArgs.h"
#include "Pokemon/Navigation/Grid/Maps/Pokemon_Grid.h"

namespace PokemonAutomation{
class JsonObject;
namespace NintendoSwitch{
namespace PokemonBDSP{


enum class FieldMove{
    CUT,
    ROCK_SMASH,
    STRENGTH,
    SURF,
    WATERFALL,
    ROCK_CLIMB,
};

//  "cut", "rock_smash", ... as the plans write them.
std::optional<FieldMove> read_field_move(std::string_view name);
std::string_view field_move_name(FieldMove move);


//  "field_move": faces `direction`, A, and through the Poketch's animation. A
//  tree or a rock is gone after it and we stand where we stood; SURF puts us
//  a tile further, on the water; WATERFALL and ROCK_CLIMB take us to the end
//  of the fall or the wall. `pose_after` says where.
struct FieldMoveArgs{
    FieldMove move = FieldMove::CUT;
    Pokemon::Direction direction = Pokemon::Direction::NORTH;
};

//  "push": `tiles` pushes of the boulder (or the like) in front of us, each a
//  tap that moves both of us a tile.
struct PushArgs{
    Pokemon::Direction direction = Pokemon::Direction::NORTH;
    size_t tiles = 1;
};

//  "slide": one tap `direction` after which the floor carries us (ice,
//  spinners, a lift, a gate's arrows) to `pose_after`.
struct SlideArgs{
    Pokemon::Direction direction = Pokemon::Direction::NORTH;
};

//  "fly": the town map from the Poketch, to the town of the JSON map `to`.
struct FlyArgs{
    std::string to;
};

//  "bike": on or off it.
struct BikeArgs{
    bool on = true;
};

//  "ride": holds `direction` on the Bicycle, with trainers fought on the
//  way, until the door at the end takes us in: the Cycling Road.
struct RideArgs{
    Pokemon::Direction direction = Pokemon::Direction::SOUTH;
};

//  "buy": at the Poke Mart clerk we face. Items by slug, with how many we
//  want to have; one that we cannot pay for is bought as far as the money goes.
struct BuyArgs{
    std::vector<Pokemon::StoryItem> items;
};

//  "choose": the open menu's or question's entry `index`, from 0 at the top.
struct ChooseArgs{
    size_t index = 0;
};

using JourneyStepArgs = std::variant<
    FieldMoveArgs,
    PushArgs,
    SlideArgs,
    FlyArgs,
    BikeArgs,
    RideArgs,
    BuyArgs,
    ChooseArgs
>;

//  The args of the journey step `action`, or nothing when it is not one.
//  Throws ParseException for bad args.
std::optional<JourneyStepArgs> parse_journey_args(std::string_view action, const JsonObject& args);



}
}
}
#endif
