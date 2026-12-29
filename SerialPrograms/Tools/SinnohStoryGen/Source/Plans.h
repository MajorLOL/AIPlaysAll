/*  Sinnoh Story Generator: the checkpoints for the program
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  Turns the story, as it was played in the World, into what the Auto Story of
 *  the program runs: a plan for each checkpoint ("pokesim-authored-checkpoint/1"),
 *  the maps that the plans walk on, and one index with the ground of every walk
 *  ("aiplaysall-sinnoh-index/1").
 *
 *  The program walks on flat maps without heights. So the ground of a walk is
 *  the map with corrections: what can be reached from the way itself stays
 *  open, the rest is shut. Trees that are cut by then, water for who surfs,
 *  the floor of a Gym as its buttons left it and the people who stand there at
 *  that moment are all in it. The rules of the program for a step
 *  (PokemonBDSP_AutoStoryWorld.cpp) are checked here against the World's, tile by tile.
 *
 */

#ifndef PokemonAutomation_SinnohStoryGen_Plans_H
#define PokemonAutomation_SinnohStoryGen_Plans_H

#include "Decomp.h"

#include <iosfwd>
#include <string>

namespace PokemonAutomation{
namespace SinnohStoryGen{


//  Plays the story and writes into the program's folder AutoStory:
//      StoryData/bdsp-02.01.plan.json ...      from checkpoint `from` on
//      MapData/<map>.json                      the maps that are not there yet
//      SinnohIndex/sinnoh.json                 the grounds
//  Maps that the program had before keep their files. False when the story
//  stopped, or when a walk does not fit on the program's rules.
bool write_plans(const Decomp& decomp, int starter, const std::string& folder, const std::string& from, std::ostream& out);


}
}
#endif
