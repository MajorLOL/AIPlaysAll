/*  FRLG Story Generator: what the chapters of the Ruby and Sapphire story share
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <map>
#include "SpecRubyHelpers.h"

namespace PokemonAutomation{
namespace FRLGStoryGen{
namespace Spec{
namespace Ruby{


std::string TEAM(Version version){
    return version == Version::RUBY ? "Team Magma" : "Team Aqua";
}
std::string LEADER(Version version){
    return version == Version::RUBY ? "MAXIE" : "ARCHIE";
}

//  Levels the lead trains to, 0: no training. The C++ adds the user's "extra
//  levels" option on top. They come from "rse-sim --game ruby" (Sim_Rse.cpp),
//  which plays the battles of the whole story in order: the levels with the
//  least time, training and lost battles together, for a starter with random
//  IVs and nature. Where a level more costs next to nothing it is in here.
//  README.md, "The simulation of Ruby and Sapphire", has the table of it.
//  The two versions have other foes and wild Pokemon, but no level that is
//  better in one of them by more than 4 minutes: so far they share this list.
int LEVEL(Version version, const std::string& key, const std::string& starter){
    static const std::map<std::string, std::map<std::string, int>> LEVELS{
        //  MAY on Route 103: the starter that beats ours, level 5. TREECKO wins
        //  64% at 5 and 95% at 6.
        {"RIVAL1",  {{"TREECKO", 6},  {"TORCHIC", 7},  {"MUDKIP", 7}}},
        //  The grunt in Petalburg Woods (POOCHYENA 9).
        {"WOODS",   {{"TREECKO", 8},  {"TORCHIC", 9},  {"MUDKIP", 9}}},
        //  GEODUDE 14, NOSEPASS 15 (both ROCK TOMB). TREECKO has BULLET SEED
        //  and beats the two trainers of the gym for experience; TORCHIC never
        //  wins before COMBUSKEN (16) learns DOUBLE KICK. MUDKIP wins two times
        //  in three with WATER GUN at 14; as MARSHTOMP (16) always, but the two
        //  levels take longer than what is lost.
        {"ROXANNE", {{"TREECKO", 0},  {"TORCHIC", 16}, {"MUDKIP", 14}}},
        //  MACHOP 17, MAKUHITA 18. COMBUSKEN wins 61% at 19 and 92% at 20.
        {"BRAWLY",  {{"TREECKO", 21}, {"TORCHIC", 20}, {"MUDKIP", 20}}},
        //  MAY on Route 110: 18, 18 and the starter that beats ours, level 20.
        //  TREECKO beats her at 29 already: its wall is WATTSON (MAGNEMITE 22,
        //  VOLTORB 20, MAGNETON 23), and there is no better grass before him.
        {"RIVAL2",  {{"TREECKO", 31}, {"TORCHIC", 26}, {"MUDKIP", 29}}},
        //  Mt. Chimney (a grunt, the admin and MAXIE or ARCHIE, level 25), then
        //  FLANNERY (TORKOAL 28) and NORMAN (SLAKING 31). FLANNERY is the wall
        //  of TREECKO: at 37 one story in 20 does not win within the 20 tries of
        //  a save, at 38 one in 50. TORCHIC is BLAZIKEN (36) when it comes to her.
        //  MUDKIP comes to NORMAN at 38 or 39, and beats him three times in four:
        //  nine in ten with MUDDY WATER (39), but a level more of training here
        //  takes 15 minutes and wins 2.
        {"MAXIE",   {{"TREECKO", 38}, {"TORCHIC", 35}, {"MUDKIP", 37}}},
    };
    (void)version;
    return LEVELS.at(key).at(starter);
}

Json grind_all_rs(Version version, const std::string& key, const std::string& map_id, const Json& tiles,
                  const std::string& pc, const std::string& label, int every){
    Json out = Json::array();
    for (const std::string& v : STARTERS){
        const int level = LEVEL(version, key, v);
        if (level > 0){
            out.push_back(only(strings({v}), L(grind(map_id, tiles, pc, level, label, {.every = every}))));
        }
    }
    return out;
}



}
}
}
}
