/*  FRLG Story Generator: Ruby and Sapphire
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The story of the two games (Spec_RubyStory.cpp and Spec_RubyChapter*.cpp), in
 *  the format of the Emerald story, and the walks of the Level Trainer
 *  (PokemonRSE_LevelTrainer), from a town's nurse to a patch of grass and back,
 *  at the places where the Emerald story trains.
 *
 */

#ifndef PokemonAutomation_FRLGStoryGen_SpecRuby_H
#define PokemonAutomation_FRLGStoryGen_SpecRuby_H

#include "Json.h"

namespace PokemonAutomation{
namespace FRLGStoryGen{
namespace Spec{
namespace Ruby{


enum class Version{ RUBY, SAPPHIRE };

//  {"segments": [...], "initial_state": {...}}: the story of one of the games.
const Json& story_spec(Version version);

//  {"segments": [...], "initial_state": {...}}: a segment for each place, with
//  one GRIND. Its label is the one of the same place in the Emerald story.
const Json& training_spec();



}
}
}
}
#endif
