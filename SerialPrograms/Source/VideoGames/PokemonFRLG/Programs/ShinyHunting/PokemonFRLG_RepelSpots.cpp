/*  Repel Spots
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <string_view>
#include "Pokemon/Pokemon_EncountersDatabase.h"
#include "PokemonFRLG_RepelSpots.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{

namespace{


//  The chance of each slot in percent, in the order of the game's lists.
const int GRASS_SLOTS[12] = {20, 20, 10, 10, 10, 10, 5, 5, 4, 4, 1, 1};
const int WATER_SLOTS[5] = {60, 30, 5, 4, 1};

//  One turn in place: TURN_HOLD and TURN_RELEASE of AIPlaysAll_TurnInPlace.h.
const double SECONDS_PER_TURN = 0.183;

//  From the start of one battle to the first turn after it: the wild Pokemon
//  and the lead come out, the program looks and listens for a shiny, and
//  runs. An estimate: nobody has timed it on a console yet.
const double SECONDS_PER_BATTLE = 17;

//  A Repel that gives less than this much more is not worth the setup.
const double WORTH_IT = 1.2;

//  A lead level that gives at least this part of the best one is fine too.
const double NEARLY_AS_GOOD = 0.9;


struct PlaceRate{
    std::string_view location;
    int rate;
};

//  The places that differ from the rest of their group.
const PlaceRate GRASS_RATES[] = {
    {"altering_cave", 5},
    {"digletts_cave", 5},
    {"lost_cave", 5},               //  1 to 10 in the first ten rooms, 5 in the rooms with items.
    {"mt_moon_b1f", 5},
    {"pokemon_mansion_basement", 5},
    {"pokemon_tower_3f", 2},
    {"pokemon_tower_4f", 4},
    {"pokemon_tower_5f", 6},
    {"pokemon_tower_6f", 8},
    {"pokemon_tower_7f", 10},
    {"route_21", 14},
    {"three_isle_port", 1},
    {"viridian_forest", 14},
};
//  The groups: how the names of their places begin.
const PlaceRate GRASS_GROUPS[] = {
    {"cerulean_cave_", 7},
    {"icefall_cave_", 7},
    {"mt_ember_ruby_path_", 7},
    {"mt_ember_summit_path_", 7},
    {"mt_moon_", 7},
    {"pokemon_mansion_", 7},
    {"power_plant", 7},
    {"rock_tunnel_", 7},
    {"seafoam_islands_", 7},
    {"tanoby_ruins_", 7},
    {"victory_road_", 7},
    {"berry_forest", 21},
    {"bond_bridge", 21},
    {"cape_brink", 21},
    {"five_isle_meadow", 21},
    {"kindle_road", 21},
    {"memorial_pillar", 21},
    {"mt_ember_exterior", 21},
    {"pattern_bush", 21},
    {"route_", 21},
    {"ruin_valley", 21},
    {"safari_zone_", 21},
    {"sevault_canyon", 21},
    {"treasure_beach", 21},
    {"water_path", 21},
};
//  On the water it is 2, and 1 in the towns.
const std::string_view TOWN_WATERS[] = {
    "celadon_city", "cerulean_city", "cinnabar_island", "five_island", "fuchsia_city",
    "one_island", "pallet_town", "ss_anne", "vermilion_city", "viridian_city",
};


//  The mean number of turns until a battle starts.
double turns_to_battle(int rate, double passes, bool repel, bool illuminate){
    if (rate <= 0 || passes <= 0){
        return HUGE_VAL;
    }

    //  After a battle, the first turns are quiet: only 1 in 20 of them can
    //  start one.
    int quiet_turns = rate >= 80 ? 0 : (rate < 10 ? 8 : 8 - rate / 10);
    double quiet_looks = 0.05;

    //  Illuminate halves those turns, and doubles both chances.
    if (illuminate){
        quiet_turns /= 2;
        quiet_looks *= 2;
        rate *= 2;
    }

    //  Without a Repel, each turn that starts no battle makes the next one
    //  more likely. With a Repel on, the game does not count them.
    double built_up = 0;

    double turns = 0;
    double still_turning = 1;
    for (int turn = 0; turn < 100000 && still_turning > 1e-9; turn++){
        const double chance = std::min(1600., rate * 16 + std::floor(built_up * 16 / 200)) / 1600;
        if (turn >= quiet_turns && repel){
            //  The same chance from here on.
            return turns + still_turning / (chance * passes);
        }
        const double looks = turn >= quiet_turns ? 1.0 : quiet_looks;
        turns += still_turning;
        if (!repel){
            built_up += rate * looks * (1 - chance);
        }
        still_turning *= 1 - looks * chance * passes;
    }
    return turns;
}


}


std::string RepelPlace::slug() const{
    return (ground == RepelGround::GRASS ? "grass/" : "surfing/") + location;
}


int repel_encounter_rate(RepelGround ground, const std::string& location){
    if (ground == RepelGround::WATER){
        const bool town = std::find(std::begin(TOWN_WATERS), std::end(TOWN_WATERS), location) != std::end(TOWN_WATERS);
        return town ? 1 : 2;
    }
    for (const PlaceRate& place : GRASS_RATES){
        if (location == place.location){
            return place.rate;
        }
    }
    for (const PlaceRate& group : GRASS_GROUPS){
        if (location.starts_with(group.location)){
            return group.rate;
        }
    }
    return 0;
}

std::vector<RepelPlace> load_repel_places(bool leafgreen){
    const Pokemon::EncountersDatabase database(
        leafgreen ? "PokemonFRLG/EncounterSlotsLG.json" : "PokemonFRLG/EncounterSlotsFR.json"
    );
    std::vector<RepelPlace> ret;
    auto add = [&](RepelGround ground, const char* type, const int* chances, size_t count){
        for (const auto& item : database.get_throw(type)){
            const int rate = repel_encounter_rate(ground, item.first);
            if (rate == 0 || item.second.size() != count){
                //  A place this file doesn't know: leave it out.
                continue;
            }
            RepelPlace place{ground, item.first, rate, {}};
            for (size_t c = 0; c < count; c++){
                const Pokemon::EncounterSlot& slot = item.second[c];
                place.wild.emplace_back(RepelSlot{
                    slot.species,
                    std::min(slot.minlevel, slot.maxlevel),
                    std::max(slot.minlevel, slot.maxlevel),
                    chances[c] / 100.
                });
            }
            ret.emplace_back(std::move(place));
        }
    };
    add(RepelGround::GRASS, "grass", GRASS_SLOTS, std::size(GRASS_SLOTS));
    add(RepelGround::WATER, "surfing", WATER_SLOTS, std::size(WATER_SLOTS));
    return ret;
}


//  The part of a slot's levels that a Repel lets through.
static double slot_passes(const RepelSlot& slot, int lead_level){
    const int levels = slot.max_level - slot.min_level + 1;
    const int allowed = slot.max_level - std::max(slot.min_level, lead_level) + 1;
    return std::max(allowed, 0) / (double)levels;
}

RepelChance repel_chance(const RepelPlace& place, const std::string& species, int lead_level){
    RepelChance ret;
    for (const RepelSlot& slot : place.wild){
        const double chance = slot.chance * slot_passes(slot, lead_level);
        ret.passes += chance;
        if (slot.species == species){
            ret.target += chance;
        }
    }
    return ret;
}

std::vector<std::string> repel_species_left(const RepelPlace& place, int lead_level){
    std::set<std::string> ret;
    for (const RepelSlot& slot : place.wild){
        if (slot.max_level >= lead_level){
            ret.insert(slot.species);
        }
    }
    return {ret.begin(), ret.end()};
}

double repel_seconds_to_battle(const RepelPlace& place, int lead_level, bool illuminate){
    const double passes = repel_chance(place, "", lead_level).passes;
    return SECONDS_PER_TURN * turns_to_battle(place.encounter_rate, passes, lead_level > 0, illuminate);
}

double repel_species_per_hour(const RepelPlace& place, const std::string& species, int lead_level, bool illuminate){
    const RepelChance chance = repel_chance(place, species, lead_level);
    if (chance.target <= 0){
        return 0;
    }
    return chance.share() * 3600 / (SECONDS_PER_BATTLE + repel_seconds_to_battle(place, lead_level, illuminate));
}


double best_normal_per_hour(const std::vector<RepelPlace>& places, const std::string& species, const RepelPlace*& best){
    best = nullptr;
    double ret = 0;
    for (const RepelPlace& place : places){
        const double per_hour = repel_species_per_hour(place, species, 0, false);
        if (per_hour > ret){
            ret = per_hour;
            best = &place;
        }
    }
    return ret;
}

std::vector<RepelHunt> repel_hunts(const std::vector<RepelPlace>& places, const std::string& species){
    std::vector<RepelHunt> ret;
    for (const RepelPlace& place : places){
        int highest = 0;
        for (const RepelSlot& slot : place.wild){
            if (slot.species == species){
                highest = std::max(highest, slot.max_level);
            }
        }
        if (highest == 0){
            continue;
        }

        //  The highest level of the lead that is the best: a stronger lead
        //  runs from more battles at the first try.
        std::vector<double> per_hour((size_t)highest + 1);
        int best = 0;
        for (int level = 1; level <= highest; level++){
            per_hour[level] = repel_species_per_hour(place, species, level, false);
            if (best == 0 || per_hour[level] >= per_hour[best] * (1 - 1e-9)){
                best = level;
            }
        }
        const double normal = repel_species_per_hour(place, species, 0, false);
        if (per_hour[best] < normal * WORTH_IT){
            continue;
        }

        int lowest = best;
        while (lowest > 1 && per_hour[lowest - 1] >= per_hour[best] * NEARLY_AS_GOOD){
            lowest--;
        }
        int top = best;
        while (top < highest && per_hour[top + 1] >= per_hour[best] * NEARLY_AS_GOOD){
            top++;
        }
        ret.emplace_back(RepelHunt{
            &place, best, lowest, top,
            repel_chance(place, species, best), per_hour[best],
            repel_chance(place, species, 0).share(), normal
        });
    }
    std::stable_sort(ret.begin(), ret.end(), [](const RepelHunt& x, const RepelHunt& y){
        return x.per_hour > y.per_hour;
    });

    const RepelPlace* normal_place = nullptr;
    const double normal = best_normal_per_hour(places, species, normal_place);
    if (!ret.empty() && ret[0].per_hour < normal * WORTH_IT){
        ret.clear();
    }
    return ret;
}

std::vector<std::string> repel_species(const std::vector<RepelPlace>& places){
    std::set<std::string> all;
    for (const RepelPlace& place : places){
        for (const RepelSlot& slot : place.wild){
            all.insert(slot.species);
        }
    }
    std::vector<std::string> ret;
    for (const std::string& species : all){
        if (!repel_hunts(places, species).empty()){
            ret.emplace_back(species);
        }
    }
    return ret;
}



namespace{

//  Worked out by hand and with a script of its own from the tables in
//  pokefirered (not with this file).
struct KnownSpot{
    bool leafgreen;
    std::string place;
    std::string species;
    int lead_level;
    double passes;
    double share;
    double normal_share;
    double turns;           //  To a battle, with the Repel.
    double normal_turns;
};
const std::vector<KnownSpot>& known_spots(){
    static const std::vector<KnownSpot> spots{
        {false, "grass/safari_zone_area_1_east",    "scyther",      28, 0.11,   1/11.,      0.01, 48.97,  10.25},
        {true,  "grass/safari_zone_area_1_east",    "pinsir",       28, 0.11,   1/11.,      0.01, 48.97,  10.25},
        {false, "grass/safari_zone_area_2_north",   "venomoth",     32, 0.05,   1,          0.05, 100.93, 10.25},
        {false, "grass/digletts_cave",              "dugtrio",      29, 0.05,   1,          0.05, 407.60, 26.18},
        {false, "grass/power_plant",                "electabuzz",   32, 0.10,   0.5,        0.05, 150.45, 21.10},
        {true,  "grass/route_23",                   "sandslash",    44, 0.06,   5/6.,       0.05, 85.06,  10.25},
        {false, "surfing/icefall_cave_back_cavern", "lapras",       30, 0.2125, 0.01/0.2125, 0.01, 242.89, 50.44},
    };
    return spots;
}

class Test_RepelSpots : public UnitTest{
public:
    Test_RepelSpots()
        : UnitTest("PokemonFRLG::RepelSpots")
    {}

    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        std::string failures;
        auto expect = [&](bool good, const std::string& what){
            if (!good){
                failures += "Error: " + what + "\n";
            }
        };
        auto expect_near = [&](double value, double target, double tolerance, const std::string& what){
            expect(
                std::abs(value - target) <= tolerance,
                what + " is " + std::to_string(value) + ", not " + std::to_string(target)
            );
        };

        for (bool leafgreen : {false, true}){
            const std::string game = leafgreen ? "LeafGreen: " : "FireRed: ";
            const std::vector<RepelPlace> places = load_repel_places(leafgreen);

            //  Every place of the resources is known here, and its slots
            //  make 100%.
            expect(places.size() == 87 + 49, game + std::to_string(places.size()) + " places instead of 136.");
            for (const RepelPlace& place : places){
                expect_near(repel_chance(place, "", 0).passes, 1, 1e-9, game + place.slug());
            }

            for (const KnownSpot& spot : known_spots()){
                if (spot.leafgreen != leafgreen){
                    continue;
                }
                const std::string name = game + spot.place + ", " + spot.species + ": ";
                const auto place = std::find_if(places.begin(), places.end(), [&](const RepelPlace& item){
                    return item.slug() == spot.place;
                });
                const std::vector<RepelHunt> hunts = repel_hunts(places, spot.species);
                const auto hunt = std::find_if(hunts.begin(), hunts.end(), [&](const RepelHunt& item){
                    return item.place->slug() == spot.place;
                });
                if (place == places.end() || hunt == hunts.end()){
                    expect(false, name + "not in the list");
                    continue;
                }

                const RepelChance chance = repel_chance(*place, spot.species, spot.lead_level);
                expect_near(chance.passes, spot.passes, 1e-9, name + "what passes");
                expect_near(chance.share(), spot.share, 1e-9, name + "the share");
                expect_near(repel_chance(*place, spot.species, 0).share(), spot.normal_share, 1e-9, name + "the normal share");
                expect_near(
                    repel_seconds_to_battle(*place, spot.lead_level, false) / SECONDS_PER_TURN,
                    spot.turns, 0.01, name + "the turns to a battle"
                );
                expect_near(
                    repel_seconds_to_battle(*place, 0, false) / SECONDS_PER_TURN,
                    spot.normal_turns, 0.01, name + "the normal turns to a battle"
                );
                expect(hunt->lead_level == spot.lead_level, name + "the lead is Lv. " + std::to_string(hunt->lead_level));
            }

            //  Illuminate: half the quiet turns, and twice the chance. (The
            //  same place in a simulation of 60,000 battles: 74.8.)
            for (const RepelPlace& place : places){
                if (!leafgreen && place.slug() == "grass/power_plant"){
                    expect_near(
                        repel_seconds_to_battle(place, 32, true) / SECONDS_PER_TURN,
                        75.02, 0.01, game + "the turns to a battle in the Power Plant with Illuminate"
                    );
                }
            }

            //  What the list says holds: the lead lets the species through,
            //  and it comes more often than without the Repel.
            const std::vector<std::string> all = repel_species(places);
            for (const std::string& species : all){
                const std::vector<RepelHunt> hunts = repel_hunts(places, species);
                for (size_t c = 0; c < hunts.size(); c++){
                    const RepelHunt& hunt = hunts[c];
                    const std::string name = game + species + " at " + hunt.place->slug();
                    const bool good =
                        hunt.chance.target > 0 &&
                        hunt.per_hour > hunt.normal_per_hour &&
                        hunt.lead_level_min <= hunt.lead_level && hunt.lead_level <= hunt.lead_level_max &&
                        (c == 0 || hunt.per_hour <= hunts[c - 1].per_hour);
                    expect(good, name + " is no good hunt");
                }
                const RepelPlace* normal_place = nullptr;
                const double normal = best_normal_per_hour(places, species, normal_place);
                const RepelHunt& best = hunts[0];
                logger.log(
                    game + species + ": " + best.place->slug() + ", Lv. " + std::to_string(best.lead_level_min) + "-" +
                    std::to_string(best.lead_level) + "-" + std::to_string(best.lead_level_max) + ", " +
                    std::to_string(best.per_hour) + " an hour, " + std::to_string(best.per_hour / normal) +
                    " times as many as at " + normal_place->slug()
                );
            }
            logger.log(game + std::to_string(all.size()) + " species that a Repel helps to find.");
            expect(all.size() > 20, game + "only " + std::to_string(all.size()) + " species");
        }
        if (!failures.empty()){
            return failures;
        }
        return true;
    }
};

}


void add_tests_RepelSpots(UnitTestDatabase& database){
    database.add<Test_RepelSpots>();
}



}
}
}
