/*  Sinnoh Story Generator: the story as a file for the program
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  The form is told in README.md.
 *
 */

#ifndef PokemonAutomation_SinnohStoryGen_StoryJson_H
#define PokemonAutomation_SinnohStoryGen_StoryJson_H

#include "Story.h"
#include "../../FRLGStoryGen/Source/Json.h"

#include <set>
#include <string>

namespace PokemonAutomation{
namespace SinnohStoryGen{


//  All checkpoints that were played.
FRLGStoryGen::Json story_json(Story& story);
//  A line for each step.
std::string story_json_text(const FRLGStoryGen::Json& story);

//  Every map the player was on.
std::set<int> maps_entered(Story& story);


}
}
#endif
