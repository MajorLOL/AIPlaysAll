/*  Sinnoh Story Generator: the training and the shopping in the plans
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  Diamond's story does not say when the team trains or what it buys. These two
 *  tables do: the plans (Plans.cpp) make both trips in the World at the start of
 *  the checkpoint, before its own steps, so every walk and door of them is one
 *  that the maps allow.
 *
 */

#ifndef PokemonAutomation_SinnohStoryGen_PlanTeam_H
#define PokemonAutomation_SinnohStoryGen_PlanTeam_H

#include <vector>

namespace PokemonAutomation{
namespace SinnohStoryGen{


//  Wild battles until the lead has this level, on a tile of grass (or of a cave) with
//  a wall south of it and grass on the three north of it: the program walks up and
//  down there. The levels are worked out in ../BattleSim (the highest of the three
//  starters'; the program knows which one is for its own), the tiles are chosen by hand.
struct PlanTraining{
    const char* checkpoint;         //  "02.02": at its start
    int level;
    //  The maps from the start to the grass, each joining the one before (or
    //  through a door): empty when the grass is on the map of the start. The
    //  nurse heals in `center` on the way. When the checkpoint starts at its door, the
    //  program can go back there to heal, and save when it is done.
    std::vector<const char*> way;
    //  The tile, as the program's map counts it.
    int x, z;
    std::vector<const char*> back;
    //  The Pokemon Center to heal in at the end; nullptr: none.
    const char* center;
};

struct PlanItem{
    const char* item;               //  As the program calls it: "super-potion"
    int count;                      //  How many to have
};
//  At the counter of a Poke Mart. The program leaves out what its starter has no use
//  for (the battle items of another one, Poke Balls, Flamethrower's TM). What the shops
//  of the remakes sell and ask is on Serebii's pages; the counters are Diamond's.
struct PlanShopping{
    const char* checkpoint;
    std::vector<const char*> way;   //  The last one is the Poke Mart; empty: we are in it
    int clerk;                      //  Its number on the map there
    std::vector<PlanItem> items;
    std::vector<const char*> back;
};


//  Both lists are in the order in which the trips are made; shopping goes first.
inline const std::vector<PlanShopping>& plan_shopping(){
    static const std::vector<PlanShopping> LIST{
        {"02.02", {"FLOAROMA_TOWN_MART"}, 2, {{"super-potion", 6}}, {"FLOAROMA_TOWN"}},
        {"02.04", {"ETERNA_CITY_MART"}, 2, {{"poke-ball", 6}, {"super-potion", 9}}, {"ETERNA_CITY"}},
        {"03.01", {"ETERNA_CITY_MART"}, 2, {{"super-potion", 8}}, {"ETERNA_CITY"}},
        {"03.04", {"HEARTHOME_CITY_MART"}, 0, {{"super-potion", 8}}, {"HEARTHOME_CITY"}},
        {"03.06", {"VEILSTONE_STORE_1F", "VEILSTONE_STORE_2F", "VEILSTONE_STORE_3F"}, 4, {{"tm35", 1}}, {}},
        {"03.06", {"VEILSTONE_STORE_2F"}, 4, {{"x-defense", 2}, {"x-sp-atk", 2}, {"x-speed", 1}}, {}},
        {"03.06", {"VEILSTONE_STORE_1F"}, 5, {{"super-potion", 10}}, {"VEILSTONE_CITY"}},
        {"04.02", {"VEILSTONE_STORE_1F", "VEILSTONE_STORE_2F"}, 4, {{"x-attack", 2}, {"x-defense", 3}, {"x-sp-atk", 6}, {"x-sp-def", 2}, {"x-speed", 4}}, {}},
        {"04.02", {"VEILSTONE_STORE_1F"}, 5, {{"super-potion", 12}, {"revive", 3}}, {"VEILSTONE_CITY"}},
        {"06.01", {"HEARTHOME_CITY_MART"}, 0, {{"hyper-potion", 8}, {"revive", 3}}, {"HEARTHOME_CITY"}},
        {"07.01", {"CANALAVE_CITY_MART"}, 2, {{"hyper-potion", 10}, {"revive", 3}}, {"CANALAVE_CITY"}},
        {"07.04", {"SNOWPOINT_CITY_MART"}, 0, {{"hyper-potion", 10}, {"revive", 3}}, {"SNOWPOINT_CITY"}},
        {"08.02", {"VEILSTONE_STORE_1F", "VEILSTONE_STORE_2F", "VEILSTONE_STORE_3F"}, 4, {{"tm13", 1}, {"tm24", 1}}, {}},
        {"08.02", {"VEILSTONE_STORE_2F"}, 4, {{"x-attack", 3}, {"x-defense", 7}, {"x-sp-atk", 14}, {"x-sp-def", 5}, {"x-speed", 8}}, {}},
        {"08.02", {"VEILSTONE_STORE_1F"}, 5, {{"revive", 3}, {"hyper-potion", 8}}, {"VEILSTONE_CITY"}},
        {"08.03", {"VEILSTONE_STORE_1F"}, 5, {{"hyper-potion", 8}, {"max-potion", 8}}, {"VEILSTONE_CITY"}},
        {"08.06", {"SUNYSHORE_CITY_MART"}, 0, {{"hyper-potion", 12}}, {"SUNYSHORE_CITY"}},
        {"09.01", {"SUNYSHORE_CITY_MART"}, 0, {{"full-restore", 16}}, {"SUNYSHORE_CITY"}},
        {"09.04", {}, 1, {{"revive", 3}, {"full-restore", 25}}, {}},
    };
    return LIST;
}
inline const std::vector<PlanTraining>& plan_training(){
    static const std::vector<PlanTraining> LIST{
        {"02.03", 17, {"FLOAROMA_TOWN_POKECENTER_1F", "FLOAROMA_TOWN", "ROUTE_205_SOUTH"}, 20, 74, {"FLOAROMA_TOWN"}, "FLOAROMA_TOWN_POKECENTER_1F"},
        {"02.04", 20, {"ETERNA_CITY_POKECENTER_1F", "ETERNA_CITY", "ROUTE_211_WEST"}, 6, 23, {"ETERNA_CITY"}, "ETERNA_CITY_POKECENTER_1F"},
        {"03.01", 23, {"ETERNA_CITY_POKECENTER_1F", "ETERNA_CITY", "ROUTE_211_WEST"}, 6, 23, {"ETERNA_CITY"}, "ETERNA_CITY_POKECENTER_1F"},
        {"03.02", 28, {"ETERNA_CITY_POKECENTER_1F", "ETERNA_CITY", "ROUTE_211_WEST"}, 6, 23, {"ETERNA_CITY"}, "ETERNA_CITY_POKECENTER_1F"},
        {"03.05", 35, {"SOLACEON_TOWN_POKECENTER_1F", "SOLACEON_TOWN", "ROUTE_209"}, 58, 17, {"SOLACEON_TOWN"}, "SOLACEON_TOWN_POKECENTER_1F"},
        {"03.06", 32, {"VEILSTONE_CITY_POKECENTER_1F", "VEILSTONE_CITY", "ROUTE_215_GATE_TO_VEILSTONE_CITY", "ROUTE_215"}, 82, 9, {"ROUTE_215_GATE_TO_VEILSTONE_CITY", "VEILSTONE_CITY"}, "VEILSTONE_CITY_POKECENTER_1F"},
        {"07.01", 44, {"CANALAVE_CITY_POKECENTER_1F", "CANALAVE_CITY", "ROUTE_218_GATE_TO_CANALAVE_CITY", "ROUTE_218"}, 15, 27, {"ROUTE_218_GATE_TO_CANALAVE_CITY", "CANALAVE_CITY"}, "CANALAVE_CITY_POKECENTER_1F"},
        {"07.04", 55, {"SNOWPOINT_CITY_POKECENTER_1F", "SNOWPOINT_CITY", "ACUITY_LAKEFRONT"}, 50, 49, {"SNOWPOINT_CITY"}, "SNOWPOINT_CITY_POKECENTER_1F"},
        {"09.02", 70, {"POKEMON_LEAGUE_SOUTH_POKECENTER_1F", "POKEMON_LEAGUE", "VICTORY_ROAD_1F"}, 13, 78, {"POKEMON_LEAGUE"}, "POKEMON_LEAGUE_SOUTH_POKECENTER_1F"},
    };
    return LIST;
}


}
}
#endif
