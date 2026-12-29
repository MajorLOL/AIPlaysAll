/*  LGPE Story Generator: checks the story and writes it
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#ifndef PokemonAutomation_LGPEStoryGen_Generate_H
#define PokemonAutomation_LGPEStoryGen_Generate_H

#include <string>
#include <vector>
#include "Measure.h"

namespace PokemonAutomation{
namespace LGPEStoryGen{


//  Writes PokemonLGPE_AutoStoryData.h and LGPE-AUTOSTORY.md to "out", with the
//  start of the guide from "guide". Returns the exit code: 1 if the story has a
//  fault, and then it writes nothing.
int generate(const std::vector<MeasuredWalk>& walks, const std::string& guide, const std::string& out);


}
}
#endif
