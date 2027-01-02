/*  Sinnoh Story Generator: the guides to the checkpoints of the games on the DS
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  docs/PLATINUM-AUTOSTORY.md and docs/DIAMOND-PEARL-AUTOSTORY.md: for each
 *  checkpoint where it starts and what happens in it, from the story as it was
 *  played.
 *
 */

#ifndef PokemonAutomation_SinnohStoryGen_PlatinumGuide_H
#define PokemonAutomation_SinnohStoryGen_PlatinumGuide_H

#include "Story.h"

#include <string>

namespace PokemonAutomation{
namespace SinnohStoryGen{


std::string ds_guide(Story& story);

//  The page of Diamond and Pearl up to the list of the checkpoints. DiamondGuide.cpp
const char* diamond_guide_head();


}
}
#endif
