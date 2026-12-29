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
//  for (X Attack, X Sp. Atk, Flamethrower's TM). What the shops of the remakes sell and
//  ask is on Serebii's pages; the counters are Diamond's.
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
        {"02.04", {"ETERNA_CITY_MART"}, 2, {{"super-potion", 9}}, {"ETERNA_CITY"}},
        {"03.01", {"ETERNA_CITY_MART"}, 2, {{"super-potion", 8}}, {"ETERNA_CITY"}},
        {"03.04", {"HEARTHOME_CITY_MART"}, 0, {{"super-potion", 8}}, {"HEARTHOME_CITY"}},
        {"03.06", {"VEILSTONE_STORE_1F"}, 5, {{"super-potion", 10}}, {}},
        {"03.06", {"VEILSTONE_STORE_2F"}, 4, {{"x-speed", 1}, {"x-attack", 2}, {"x-sp-atk", 2}}, {}},
        {"03.06", {"VEILSTONE_STORE_3F"}, 4, {{"tm35", 1}}, {"VEILSTONE_STORE_2F", "VEILSTONE_STORE_1F", "VEILSTONE_CITY"}},
        {"04.02", {"VEILSTONE_STORE_1F"}, 5, {{"super-potion", 12}}, {}},
        {"04.02", {"VEILSTONE_STORE_2F"}, 4, {{"x-speed", 6}, {"x-attack", 12}, {"x-sp-atk", 12}}, {"VEILSTONE_STORE_1F", "VEILSTONE_CITY"}},
        {"06.01", {"HEARTHOME_CITY_MART"}, 0, {{"hyper-potion", 8}}, {"HEARTHOME_CITY"}},
        {"07.01", {"CANALAVE_CITY_MART"}, 2, {{"hyper-potion", 10}}, {"CANALAVE_CITY"}},
        {"07.04", {"SNOWPOINT_CITY_MART"}, 0, {{"hyper-potion", 10}}, {"SNOWPOINT_CITY"}},
        {"08.02", {"VEILSTONE_STORE_1F"}, 5, {{"hyper-potion", 12}}, {}},
        {"08.02", {"VEILSTONE_STORE_2F"}, 4, {{"x-speed", 10}, {"x-attack", 6}, {"x-sp-atk", 20}}, {}},
        {"08.02", {"VEILSTONE_STORE_3F"}, 4, {{"tm13", 1}, {"tm24", 1}}, {"VEILSTONE_STORE_2F", "VEILSTONE_STORE_1F", "VEILSTONE_CITY"}},
        {"08.06", {"SUNYSHORE_CITY_MART"}, 0, {{"hyper-potion", 12}}, {"SUNYSHORE_CITY"}},
        {"09.01", {"SUNYSHORE_CITY_MART"}, 0, {{"full-restore", 16}}, {"SUNYSHORE_CITY"}},
        {"09.04", {}, 1, {{"full-restore", 25}, {"revive", 3}}, {}},
    };
    return LIST;
}
inline const std::vector<PlanTraining>& plan_training(){
    static const std::vector<PlanTraining> LIST{
        {"02.03", 17, {"FLOAROMA_TOWN_POKECENTER_1F", "FLOAROMA_TOWN", "ROUTE_205_SOUTH"}, 20, 74, {"FLOAROMA_TOWN"}, "FLOAROMA_TOWN_POKECENTER_1F"},
        {"02.04", 33, {"ETERNA_CITY_POKECENTER_1F", "ETERNA_CITY", "ROUTE_211_WEST"}, 6, 23, {"ETERNA_CITY"}, "ETERNA_CITY_POKECENTER_1F"},
        {"03.01", 29, {"ETERNA_CITY_POKECENTER_1F", "ETERNA_CITY", "ROUTE_211_WEST"}, 6, 23, {"ETERNA_CITY"}, "ETERNA_CITY_POKECENTER_1F"},
        {"03.02", 28, {"ETERNA_CITY_POKECENTER_1F", "ETERNA_CITY", "ROUTE_211_WEST"}, 6, 23, {"ETERNA_CITY"}, "ETERNA_CITY_POKECENTER_1F"},
        {"03.05", 35, {"SOLACEON_TOWN_POKECENTER_1F", "SOLACEON_TOWN", "ROUTE_209"}, 58, 17, {"SOLACEON_TOWN"}, "SOLACEON_TOWN_POKECENTER_1F"},
        {"04.03", 40, {"PASTORIA_CITY_POKECENTER_1F", "PASTORIA_CITY", "ROUTE_213_GATE_TO_PASTORIA_CITY", "ROUTE_213"}, 7, 21, {"ROUTE_213_GATE_TO_PASTORIA_CITY", "PASTORIA_CITY"}, "PASTORIA_CITY_POKECENTER_1F"},
        {"04.06", 47, {"CELESTIC_TOWN_POKECENTER_1F", "CELESTIC_TOWN", "ROUTE_210_NORTH"}, 5, 23, {"CELESTIC_TOWN"}, "CELESTIC_TOWN_POKECENTER_1F"},
        {"06.02", 50, {"CANALAVE_CITY_POKECENTER_1F", "CANALAVE_CITY", "ROUTE_218_GATE_TO_CANALAVE_CITY", "ROUTE_218"}, 15, 27, {"ROUTE_218_GATE_TO_CANALAVE_CITY", "CANALAVE_CITY"}, "CANALAVE_CITY_POKECENTER_1F"},
        {"09.02", 91, {"POKEMON_LEAGUE_SOUTH_POKECENTER_1F", "POKEMON_LEAGUE", "VICTORY_ROAD_1F"}, 13, 78, {"POKEMON_LEAGUE"}, "POKEMON_LEAGUE_SOUTH_POKECENTER_1F"},
    };
    return LIST;
}


}
}
#endif
