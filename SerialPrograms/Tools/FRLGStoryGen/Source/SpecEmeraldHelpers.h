/*  FRLG Story Generator: what the chapters of the Emerald story share
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  The Pokemon Centers, the level targets and the small helpers of
 *  Spec_Emerald.cpp and Spec_EmeraldChapter*.cpp, on top of Spec.h's.
 *
 */

#ifndef PokemonAutomation_FRLGStoryGen_SpecEmeraldHelpers_H
#define PokemonAutomation_FRLGStoryGen_SpecEmeraldHelpers_H

#include <initializer_list>
#include <string>
#include <utility>
#include "Spec.h"
#include "SpecEmerald.h"

namespace PokemonAutomation{
namespace FRLGStoryGen{
namespace Spec{
namespace Emerald{


//  The map of a town's Pokemon Center ("OLDALE").
const std::string& PC_OF(const std::string& key);

//  The level the lead trains to before a big fight, 0: no training. The C++
//  adds the user's "extra levels" option on top.
int LEVEL(const std::string& key, const std::string& starter);

//  Training up to LEVEL(key), for the starters that need it. "every": battles
//  between two ways to the nurse; the program goes earlier when the HP is low.
Json grind_all_rse(const std::string& key, const std::string& map_id, const Json& tiles, const std::string& pc,
                   const std::string& label, int every = 12);

//  A list of steps with one more at the end.
Json plus(Json steps, Json last);

Json xy(int x, int y);
//  [[x, y], ...] for a list of tiles.
Json tiles(std::initializer_list<std::pair<int, int>> list);
//  {key: where}
Json placed(const std::string& key, Json where);
//  Break the ROCK SMASH rock at (x, y), from the tile next to it (needs the
//  ability "rock_smash"). The rocks are back each time the map is entered.
Json smash(const std::string& map_id, int x, int y, const std::string& label);


//  ----------------------------------------------------------------- chapters
Json CHAPTER0();        //  the truck to the Running Shoes
Json CHAPTER1();        //  Petalburg, Petalburg Woods, Roxanne
Json CHAPTER2();        //  Rusturf Tunnel, Dewford (Brawly), Slateport (the museum)
Json CHAPTER3();        //  Route 110, Mauville (Wattson), to Fallarbor
Json CHAPTER4();        //  Meteor Falls, Mt. Chimney, Flannery
Json CHAPTER5();        //  Mauville, Rusturf Tunnel, Petalburg, Norman



}
}
}
}
#endif
