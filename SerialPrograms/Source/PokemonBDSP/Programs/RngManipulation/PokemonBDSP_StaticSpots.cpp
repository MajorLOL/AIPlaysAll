/*  BDSP Static Spots
 *
 *  From: AIPlaysAll
 *
 *  Ramanas Park is ported from dayfine/GamePilot (MIT): the way in, the walk up, where the eye is
 *  in the rooms they played, and the advances after the last press.
 *
 */

#include "PokemonBDSP/Rng/PokemonBDSP_RngDatabases.h"
#include "PokemonBDSP/Rng/PokemonBDSP_RngTargets.h"
#include "PokemonBDSP_StaticSpots.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{

using namespace std::chrono_literals;
using namespace Pokemon;


namespace{


const ImageFloatBox NOT_MEASURED{0, 0, 0, 0};

//  A box in pixels of a 1920 x 1080 picture.
ImageFloatBox pixel_box(double x, double y, double width, double height){
    return ImageFloatBox(x / 1920, y / 1080, width / 1920, height / 1080);
}

//  GamePilot found the player's eye in these rooms of the Mystery Space
//  at x 961-967 and y 734-737 (Groudon), x 960-966 and y 743-746 (Kyogre),
//  x 966-970 and y 586-589 (Latias and Latios), and x 968 and y 716 (Mewtwo),
//  18 wide and 20 tall (30 for Latias and Latios).
//  These boxes leave about 8 pixels around that. The one for Mewtwo is larger: light moves over
//  the player there, and in GamePilot's recording a tight box never looks still for long.
const ImageFloatBox GROUDON_KYOGRE_EYE = pixel_box(952, 726, 42, 48);
const ImageFloatBox LATIAS_LATIOS_EYE = pixel_box(958, 578, 38, 48);
const ImageFloatBox MEWTWO_EYE = pixel_box(956, 680, 54, 90);

StaticSpot ramanas(
    const char* slug,
    uint64_t start_advances = 85,
    const ImageFloatBox& eye_box = NOT_MEASURED,
    std::vector<std::string> same_slate = {}
){
    StaticSpot spot;
    spot.target_slug = slug;
    spot.blinks = true;
    spot.roams = false;
    //  GamePilot walks up for 2.2 s, and one A press brings up the dialogue box.
    spot.walk = StaticSpotWalk{StaticEntrance::Slate, 2200, DPAD_UP, 1, 1};
    //  GamePilot counts the 85 from the press itself, and keeps 0.3 s clear of any blink around it.
    spot.start_advances = start_advances;
    spot.battle_gap_seconds = 0;
    spot.battle_gap_spread_seconds = 0.3;
    spot.eye_box = eye_box;
    spot.same_slate = std::move(same_slate);
    if (spot.same_slate.empty()){
        spot.same_slate = {slug};
    }
    return spot;
}

StaticSpot own_spot(
    const char* slug, bool blinks, bool roams, const StaticSpotWalk& walk, uint64_t start_advances
){
    StaticSpot spot;
    spot.target_slug = slug;
    spot.blinks = blinks;
    spot.roams = roams;
    spot.walk = walk;
    spot.start_advances = start_advances;
    //  As measured for the Pokemon in PokemonBDSP_StaticEncounters.
    spot.battle_gap_seconds = 0.6;
    spot.battle_gap_spread_seconds = 0.25;
    spot.eye_box = NOT_MEASURED;
    spot.same_slate = {slug};
    return spot;
}


}


const std::vector<StaticSpot>& static_spots(){
    using Entrance = StaticEntrance;
    static const std::vector<std::string> KANTO{"articuno", "zapdos", "moltres"};
    static const std::vector<std::string> JOHTO{"raikou", "entei", "suicune"};
    static const std::vector<std::string> DISCOVERY{"regirock", "regice", "registeel"};
    static const std::vector<std::string> SOUL{"latias", "latios"};
    static const std::vector<StaticSpot> spots{
        ramanas("articuno", 85, NOT_MEASURED, KANTO),
        ramanas("zapdos", 85, NOT_MEASURED, KANTO),
        ramanas("moltres", 85, NOT_MEASURED, KANTO),
        ramanas("raikou", 85, NOT_MEASURED, JOHTO),
        ramanas("entei", 85, NOT_MEASURED, JOHTO),
        ramanas("suicune", 85, NOT_MEASURED, JOHTO),
        ramanas("regirock", 85, NOT_MEASURED, DISCOVERY),
        ramanas("regice", 85, NOT_MEASURED, DISCOVERY),
        ramanas("registeel", 85, NOT_MEASURED, DISCOVERY),
        ramanas("latias", 85, LATIAS_LATIOS_EYE, SOUL),
        ramanas("latios", 85, LATIAS_LATIOS_EYE, SOUL),
        ramanas("mewtwo", 85, MEWTWO_EYE),
        ramanas("lugia"),
        ramanas("ho-oh"),
        ramanas("kyogre", 85, GROUDON_KYOGRE_EYE),
        ramanas("groudon", 87, GROUDON_KYOGRE_EYE),
        ramanas("rayquaza"),

        //  Nobody measured these walks, so they are long: the Pokemon stops the player.
        //  The advances are the ones that guides give.
        own_spot("giratina", true, false, {Entrance::WalkUp, 5000, DPAD_UP, 1, 1}, 85),
        own_spot("heatran", true, false, {Entrance::WalkUp, 8000, DPAD_UP, 1, 1}, 85),
        own_spot("regigigas", true, false, {Entrance::WalkUp, 6000, DPAD_UP, 1, 1}, 86),
        own_spot("darkrai", true, false, {Entrance::WalkUp, 8000, DPAD_UP, 1, 1}, 85),
        own_spot("arceus", true, false, {Entrance::AzureFlute, 8000, DPAD_UP, 1, 1}, 85),
        own_spot("drifloon", true, false, {Entrance::WalkDown, 1500, DPAD_DOWN, 1, 1}, 84),

        //  No model before the battle.
        //  Rotom: the third A press on the television starts the battle.
        own_spot("rotom", false, false, {Entrance::SameArea, 0, DPAD_UP, 2, 1}, 89),
        own_spot("spiritomb", false, false, {Entrance::SameArea, 0, DPAD_UP, 1, 1}, 84),

        //  These are made on the first A press, and then run off.
        //  Straight up in Verity Cavern takes as long as to Uxie in Acuity Cavern.
        own_spot("mesprit", true, true, {Entrance::WalkUp, 5500, DPAD_UP, 0, 1}, 103),
        own_spot("cresselia", true, true, {Entrance::WalkUp, 8000, DPAD_UP, 0, 1}, 103),
    };
    return spots;
}

const StaticSpot* static_spot(const std::string& target_slug){
    for (const StaticSpot& spot : static_spots()){
        if (target_slug == spot.target_slug){
            return &spot;
        }
    }
    return nullptr;
}


double static_spot_ahead_seconds(uint8_t presses){
    //  Without any, there is only the menu to close and the Pokemon to turn to.
    //  With them, the first brings up the dialogue box. GamePilot leaves 5.3 s after it.
    return presses == 0 ? 3 : 8 + 1.5 * (presses - 1);
}

StaticEncounter static_spot_encounter(const StaticSpot& spot, const StaticSpotWalk& walk){
    StaticEncounter encounter{};
    encounter.target_slug = spot.target_slug;
    encounter.humanoids = walk.humanoids;
    encounter.pokemon = spot.blinks ? 1 : 0;
    encounter.outside_eye_steadiness = 0.85;
    encounter.entrance_fade = ScreenFade::Black;    //  not used: either color counts
    DpadPosition onward = walk.entrance == StaticEntrance::WalkDown ? DPAD_DOWN : DPAD_UP;
    if (walk.walk_milliseconds > 0){
        encounter.walk_to_pokemon.push_back({onward, Milliseconds(walk.walk_milliseconds), 540ms});
    }
    if (walk.toward_pokemon != onward){
        //  Held longer than needed, as for the lake Pokemon, which only walks into the Pokemon.
        encounter.walk_to_pokemon.push_back({walk.toward_pokemon, 1000ms, 500ms});
    }
    if (walk.toward_pokemon != DPAD_DOWN){
        //  Face the camera, which shows the player's eye. This only turns the player.
        encounter.walk_to_pokemon.push_back({DPAD_DOWN, 100ms, 500ms});
    }
    encounter.beside_eye_box = spot.eye_box;
    //  Something may move near the eye, as it does near the lake Pokemon.
    //  In GamePilot's recording of the Mewtwo room it stays above 0.77 with the box above.
    encounter.eye_steadiness = 0.6;
    encounter.interaction = StaticInteraction::TurnAndTalk;
    encounter.interact_ahead_seconds = static_spot_ahead_seconds(walk.presses);
    encounter.interacting_eye_box = NOT_MEASURED;
    encounter.interacting_search_box = NOT_MEASURED;
    encounter.interact_least_rolls = 0;
    encounter.interact_most_rolls = 0;
    encounter.interact_none_chance = 0;
    encounter.start_advances = spot.start_advances;
    encounter.battle_gap_seconds = spot.battle_gap_seconds;
    encounter.battle_gap_spread_seconds = spot.battle_gap_spread_seconds;
    return encounter;
}


std::optional<uint64_t> first_target_after_walk(
    const TargetSearch& search, const Xorshift128State& state,
    uint64_t now, uint64_t max_advances
){
    uint64_t from = now + STATIC_SPOT_WALK_ADVANCES;
    std::vector<uint64_t> targets = search(state, from, from + max_advances);
    if (targets.empty()){
        return std::nullopt;
    }
    return targets[0];
}


std::string static_spot_species_met(
    const StaticSpot& spot, const std::string& wanted,
    const Xorshift128State& state, uint64_t target_advance, uint64_t radius,
    const BdspObservedPokemon& observed, uint8_t synchronize_nature
){
    //  The wanted one first, in case the stats fit more than one.
    std::vector<std::string> order{wanted};
    for (const std::string& slug : spot.same_slate){
        if (slug != wanted){
            order.emplace_back(slug);
        }
    }
    for (const std::string& slug : order){
        const BdspStaticTemplate& pokemon = bdsp_rng_target_info(slug).pokemon;
        BdspObservedPokemon read = observed;
        read.base_stats = bdsp_species_stats(slug).base_stats;
        read.level = pokemon.level;
        //  More than one advance may fit, since neighbors often make the same stats.
        if (identify_actual_advance(state, pokemon, target_advance, radius, read, synchronize_nature).candidates > 0){
            return slug;
        }
    }
    return wanted;
}


}
}
}
