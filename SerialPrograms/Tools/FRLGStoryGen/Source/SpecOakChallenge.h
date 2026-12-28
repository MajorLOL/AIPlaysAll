/*  FRLG Story Generator: the Professor Oak Challenge
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/). Experimental.
 *
 *  The ways of the program "Professor Oak Challenge": from the nurse of a
 *  Pokemon Center to the Mart, to the grass and to the PC, and back. In the
 *  format of the story (Spec.h), but no part of it: they are written to a
 *  header of their own.
 *
 */

#ifndef PokemonAutomation_FRLGStoryGen_SpecOakChallenge_H
#define PokemonAutomation_FRLGStoryGen_SpecOakChallenge_H

#include "Json.h"

namespace PokemonAutomation{
namespace FRLGStoryGen{
namespace Spec{
namespace OakChallenge{


//  Up to a gym: {"segments": [...]}. "part": 1, before Brock.
const Json& part_spec(int part);
//  How many parts there are.
extern const int PARTS;



}
}
}
}
#endif
