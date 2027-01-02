/*  FRLG Story Generator: what the chapters of the Ruby and Sapphire story share
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The level targets of Spec_RubyStory.cpp and Spec_RubyChapter*.cpp; the small
 *  helpers are those of the Emerald story (SpecEmeraldHelpers.h).
 *
 */

#ifndef PokemonAutomation_FRLGStoryGen_SpecRubyHelpers_H
#define PokemonAutomation_FRLGStoryGen_SpecRubyHelpers_H

#include <string>
#include "Spec.h"
#include "SpecEmerald.h"
#include "SpecEmeraldHelpers.h"
#include "SpecRuby.h"

namespace PokemonAutomation{
namespace FRLGStoryGen{
namespace Spec{
namespace Ruby{


using Emerald::PC_OF;
using Emerald::placed;
using Emerald::plus;
using Emerald::smash;
using Emerald::STARTERS;
using Emerald::tiles;
using Emerald::xy;

//  The evil team: Team Magma in Ruby, Team Aqua in Sapphire. "Team Magma"
std::string TEAM(Version version);
//  Its leader: MAXIE, ARCHIE.
std::string LEADER(Version version);

//  The level the lead trains to before a big fight, 0: no training. The C++
//  adds the user's "extra levels" option on top.
int LEVEL(Version version, const std::string& key, const std::string& starter);

//  Training up to LEVEL(key), for the starters that need it. "every": battles
//  between two ways to the nurse; the program goes earlier when the HP is low.
Json grind_all_rs(Version version, const std::string& key, const std::string& map_id, const Json& tiles,
                  const std::string& pc, const std::string& label, int every = 12);


//  ----------------------------------------------------------------- chapters
Json CHAPTER0(Version version);     //  the truck to the Running Shoes
Json CHAPTER1(Version version);     //  Petalburg, Petalburg Woods, Roxanne
Json CHAPTER2(Version version);     //  Rusturf Tunnel, Dewford (Brawly), Slateport (the museum)
Json CHAPTER3(Version version);     //  Route 110, Mauville (Wattson), to Fallarbor
Json CHAPTER4(Version version);     //  Meteor Falls, Mt. Chimney, Flannery
Json CHAPTER5(Version version);     //  Mauville, Rusturf Tunnel, Petalburg, Norman



}
}
}
}
#endif
