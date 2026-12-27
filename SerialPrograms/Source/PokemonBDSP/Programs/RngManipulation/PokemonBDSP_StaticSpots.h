/*  BDSP Static Spots
 *
 *  From: AIPlaysAll
 *
 *  The Pokemon that Static RNG meets besides the ones in PokemonBDSP_StaticEncounters:
 *  the legendaries of Ramanas Park, and the ones met at a spot the user describes.
 *
 */

#ifndef PokemonAutomation_PokemonBDSP_StaticSpots_H
#define PokemonAutomation_PokemonBDSP_StaticSpots_H

#include <stdint.h>
#include <optional>
#include <string>
#include <vector>
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "NintendoSwitch/Controllers/NintendoSwitch_ControllerButtons.h"
#include "Pokemon/Pokemon_Xorshift128.h"
#include "PokemonBDSP/Rng/PokemonBDSP_RngCalibration.h"
#include "PokemonBDSP/Rng/PokemonBDSP_TargetAdvancer.h"
#include "PokemonBDSP_StaticEncounters.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{


//  How the player gets from the save to the Pokemon.
enum class StaticEntrance{
    //  Walk through a door or a cave mouth, then up to the Pokemon.
    WalkUp,
    WalkDown,
    //  No door in between. Only people blink at the save.
    SameArea,
    //  Walk up into the Spear Pillar, play the Azure Flute there, and walk up again.
    AzureFlute,
    //  Ramanas Park: put the slate in the pedestal, which leads into the Mystery Space.
    Slate,
};

//  What the user can change about a spot. A slate's room is always the same.
struct StaticSpotWalk{
    StaticEntrance entrance = StaticEntrance::WalkUp;
    //  How long to walk on after the entrance, the same way: up, or down after WalkDown.
    //  The Pokemon stops the player, so it can be longer than needed.
    uint16_t walk_milliseconds = 0;
    //  From where the player ends up, the way to the Pokemon.
    //  If it is another way than the walk, the player steps that way too, which faces the Pokemon.
    DpadPosition toward_pokemon = DPAD_UP;
    //  A presses before the one that makes the Pokemon.
    uint8_t presses = 1;
    //  The people that blink next to the Pokemon, the player included.
    uint8_t humanoids = 1;
};

struct StaticSpot{
    const char* target_slug;    //  the slug in the RNG target table

    //  Whether a model of the Pokemon stands there and blinks before the battle.
    //  Without one, the state is found once, on the spot, from the blinks of people alone.
    bool blinks;
    //  Whether it runs off to roam instead of starting a battle.
    bool roams;

    StaticSpotWalk walk;

    //  Advances from the last A press to the Pokemon being made.
    uint64_t start_advances;
    //  Before those, the overworld keeps rolling for about this long after the press is sent,
    //  give or take the spread.
    double battle_gap_seconds;
    double battle_gap_spread_seconds;

    //  The player's eye next to the Pokemon, facing the camera. Zero if nobody measured it,
    //  and then the user draws it.
    ImageFloatBox eye_box;

    //  The Pokemon that the same slate can bring, this one included.
    //  The game picks one when the slate goes in.
    std::vector<std::string> same_slate;

    bool slate() const{ return walk.entrance == StaticEntrance::Slate; }
    bool eye_box_measured() const{ return eye_box.width > 0; }
};


//  Ramanas Park first, then the others.
const std::vector<StaticSpot>& static_spots();

//  The spot for a target, or nullptr if it is not one of these.
const StaticSpot* static_spot(const std::string& target_slug);

//  The same spot in the form the rest of Static RNG works with.
StaticEncounter static_spot_encounter(const StaticSpot& spot, const StaticSpotWalk& walk);

//  How long before the last A press to leave the blinks, with "presses" to make before it.
double static_spot_ahead_seconds(uint8_t presses);

//  A state is not worth the slate if its first target is sooner than this:
//  the walk in and finding the state again take about this many advances.
//  From GamePilot's Static RNG.
const uint64_t STATIC_SPOT_WALK_ADVANCES = 400;

//  The first wanted advance that leaves time for the walk, and comes no later than "max_advances" after that.
//  "now" is where the state is. Nothing if there is none.
std::optional<uint64_t> first_target_after_walk(
    const TargetSearch& search, const Pokemon::Xorshift128State& state,
    uint64_t now, uint64_t max_advances
);

//  With a slate that brings one of several Pokemon, the one whose stats fit what was read,
//  or "wanted" if none does.
//  The rolls are the same for each, so they only differ in stats and gender.
std::string static_spot_species_met(
    const StaticSpot& spot, const std::string& wanted,
    const Pokemon::Xorshift128State& state, uint64_t target_advance, uint64_t radius,
    const BdspObservedPokemon& observed, uint8_t synchronize_nature
);


}
}
}
#endif
