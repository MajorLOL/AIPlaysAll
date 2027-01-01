/*  Sinnoh Story Generator: the guide to the checkpoints
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  docs/BDSP-AUTOSTORY.md: how to use the Auto Story of Brilliant Diamond and
 *  Shining Pearl, and for each checkpoint where it starts and what happens in it, from
 *  the story as it was played. With a small plan of each start, drawn from the
 *  tiles (nothing of the game's own graphics).
 *
 */

#ifndef PokemonAutomation_SinnohStoryGen_Guide_H
#define PokemonAutomation_SinnohStoryGen_Guide_H

#include "Story.h"

#include <map>
#include <string>

namespace PokemonAutomation{
namespace SinnohStoryGen{


struct Guide{
    std::string text;                           //  The page
    std::map<std::string, std::string> plans;   //  File name -> SVG
};

//  `plans` is where the page finds the plans, from its own folder.
Guide chapter_guide(Story& story, const std::string& plans);


}
}
#endif
