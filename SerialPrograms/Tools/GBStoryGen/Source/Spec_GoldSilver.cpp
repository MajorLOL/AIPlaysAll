/*  Game Boy Story Generator: the story of Pokemon Gold and Silver
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Its chapters are in Spec_Gen2_*.cpp.
 *
 */

#include "Spec_Gen2.h"

namespace GBStoryGen{


Story gold_silver_story(){
    Story story;
    story.name = "GOLD_SILVER";
    story.game = "Pokemon Gold and Silver";
    story.starters = {"CHIKORITA", "CYNDAQUIL", "TOTODILE"};
    story.editions = {"Gold", "Silver"};
    Gen2::add_head(story);
    Gen2::add_all(story, false);
    return story;
}


}
