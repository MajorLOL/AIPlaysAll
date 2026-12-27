/*  FRLG Story Generator: what the chapters of the Emerald story share
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <map>
#include "SpecEmeraldHelpers.h"

namespace PokemonAutomation{
namespace FRLGStoryGen{
namespace Spec{
namespace Emerald{


const std::vector<std::string> STARTERS{"TREECKO", "TORCHIC", "MUDKIP"};

const std::string& PC_OF(const std::string& key){
    static const std::map<std::string, std::string> PC{
        {"OLDALE", "MAP_OLDALE_TOWN_POKEMON_CENTER_1F"},
        {"PETALBURG", "MAP_PETALBURG_CITY_POKEMON_CENTER_1F"},
        {"RUSTBORO", "MAP_RUSTBORO_CITY_POKEMON_CENTER_1F"},
        {"DEWFORD", "MAP_DEWFORD_TOWN_POKEMON_CENTER_1F"},
        {"SLATEPORT", "MAP_SLATEPORT_CITY_POKEMON_CENTER_1F"},
        {"MAUVILLE", "MAP_MAUVILLE_CITY_POKEMON_CENTER_1F"},
        {"FALLARBOR", "MAP_FALLARBOR_TOWN_POKEMON_CENTER_1F"},
        {"LAVARIDGE", "MAP_LAVARIDGE_TOWN_POKEMON_CENTER_1F"},
    };
    return PC.at(key);
}

//  Levels the lead trains to, 0: no training. The C++ adds the user's "extra
//  levels" option on top. They come from "rse-sim" (Sim_Rse.cpp), which plays
//  the battles of the whole story in order: the levels with the least time,
//  training and lost battles together. README.md, "The Emerald simulation".
int LEVEL(const std::string& key, const std::string& starter){
    static const std::map<std::string, std::map<std::string, int>> LEVELS{
        //  MAY on Route 103: the starter that beats ours, level 5. TORCHIC has
        //  no EMBER until 10: with random IVs it wins 46% at 6 and 99% at 8.
        {"RIVAL1",  {{"TREECKO", 0},  {"TORCHIC", 8},  {"MUDKIP", 7}}},
        //  The Team Aqua grunt in Petalburg Woods (POOCHYENA 9).
        {"WOODS",   {{"TREECKO", 9},  {"TORCHIC", 9},  {"MUDKIP", 9}}},
        //  GEODUDE 12, GEODUDE 12, NOSEPASS 15. TREECKO has BULLET SEED and
        //  beats the three trainers of the gym for experience; TORCHIC has
        //  nothing against rock until COMBUSKEN (16) learns DOUBLE KICK. MUDKIP
        //  has WATER GUN, but below 16 (MARSHTOMP) all hangs on its IVs: is it
        //  faster than NOSEPASS, then that uses ROCK TOMB (39% at 11, 62% at 14).
        {"ROXANNE", {{"TREECKO", 0},  {"TORCHIC", 16}, {"MUDKIP", 16}}},
        //  MACHOP 16, MEDITITE 16, MAKUHITA 19 (BULK UP).
        {"BRAWLY",  {{"TREECKO", 23}, {"TORCHIC", 20}, {"MUDKIP", 20}}},
        //  MAY on Route 110: 18, 18 and the starter that beats ours, level 20.
        {"RIVAL2",  {{"TREECKO", 29}, {"TORCHIC", 27}, {"MUDKIP", 27}}},
        //  Mt. Chimney: two grunts, TABITHA and MAXIE (CAMERUPT 24), then
        //  FLANNERY (TORKOAL 29). She is the wall of TREECKO: at 38 one story in
        //  17 does not win within the 20 tries of a save, at 39 one in 100.
        {"MAXIE",   {{"TREECKO", 39}, {"TORCHIC", 35}, {"MUDKIP", 37}}},
    };
    return LEVELS.at(key).at(starter);
}

Json grind_all_rse(const std::string& key, const std::string& map_id, const Json& tiles, const std::string& pc,
                   const std::string& label, int every){
    Json out = Json::array();
    for (const std::string& v : STARTERS){
        const int level = LEVEL(key, v);
        if (level > 0){
            out.push_back(only(strings({v}), L(grind(map_id, tiles, pc, level, label, {.every = every}))));
        }
    }
    return out;
}

//  A list of steps with one more at the end.
Json plus(Json steps, Json last){
    steps.push_back(std::move(last));
    return steps;
}

Json xy(int x, int y){
    Json out = Json::array();
    out.push_back(Json(x));
    out.push_back(Json(y));
    return out;
}
//  [[x, y], ...] for a list of tiles.
Json tiles(std::initializer_list<std::pair<int, int>> list){
    Json out = Json::array();
    for (const auto& t : list){
        out.push_back(xy(t.first, t.second));
    }
    return out;
}
Json placed(const std::string& key, Json where){
    return obj({{key, std::move(where)}});
}
Json smash(const std::string& map_id, int x, int y, const std::string& label){
    return obj({{"smash", obj({{"map", map_id}, {"xy", xy(x, y)}})}, {"label", label}});
}



}
}
}
}
