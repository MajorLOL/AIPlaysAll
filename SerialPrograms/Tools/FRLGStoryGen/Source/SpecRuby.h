/*  FRLG Story Generator: the training places of Ruby and Sapphire
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  There is no story of Ruby and Sapphire here: only the walks of the Level
 *  Trainer (PokemonRSE_LevelTrainer), from a town's nurse to a patch of grass
 *  and back, at the places where the Emerald story trains.
 *
 */

#ifndef PokemonAutomation_FRLGStoryGen_SpecRuby_H
#define PokemonAutomation_FRLGStoryGen_SpecRuby_H

#include "Json.h"

namespace PokemonAutomation{
namespace FRLGStoryGen{
namespace Spec{
namespace Ruby{


//  {"segments": [...], "initial_state": {...}}: a segment for each place, with
//  one GRIND. Its label is the one of the same place in the Emerald story.
const Json& training_spec();



}
}
}
}
#endif
