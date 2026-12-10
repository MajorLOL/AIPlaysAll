/*  FRLG Story Generator: the Emerald story
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  The C++ form of SerialPrograms/Scripts/PokemonRSE/AutoStory/story_spec_emerald.py
 *  (Spec_Emerald.cpp): part 1 of Pokemon Emerald, from the moving truck to
 *  Roxanne, in the format of the FRLG story (Spec.h).
 *
 */

#ifndef PokemonAutomation_FRLGStoryGen_SpecEmerald_H
#define PokemonAutomation_FRLGStoryGen_SpecEmerald_H

#include <string>
#include <vector>
#include "Json.h"

namespace PokemonAutomation{
namespace FRLGStoryGen{
namespace Spec{
namespace Emerald{


extern const std::vector<std::string> STARTERS;

//  {"segments": [...], "initial_state": {...}}
const Json& story_spec();



}
}
}
}
#endif
