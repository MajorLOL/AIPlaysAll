/*  Game Boy Story Generator: the story of Pokemon Crystal
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Its chapters are in Spec_Gen2_*.cpp.
 *
 */

#include "Spec_Gen2.h"

namespace GBStoryGen{


Story crystal_story(){
    Story story;
    story.name = "CRYSTAL";
    story.game = "Pokemon Crystal";
    story.starters = {"CHIKORITA", "CYNDAQUIL", "TOTODILE"};
    story.editions = {"Crystal"};
    Gen2::add_head(story);
    Gen2::add_all(story, true);
    return story;
}


}
