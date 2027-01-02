/*  Pokemon FRLG Autostory Shown
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  What people see of the story while it is played (the overlay of the stream
 *  and the programs page, AIPlaysAll_StoryProgress.h): what a step does, and
 *  the badges. For every story in the types of PokemonFRLG_AutoStoryScript.h:
 *  those of FireRed, LeafGreen, Emerald, Ruby and Sapphire.
 *
 */

#ifndef PokemonAutomation_PokemonFRLG_AutoStoryShown_H
#define PokemonAutomation_PokemonFRLG_AutoStoryShown_H

#include <stddef.h>
#include <string>
#include <vector>
#include "PokemonFRLG_AutoStoryScript.h"

namespace PokemonAutomation{
    class UnitTestDatabase;
namespace NintendoSwitch{
namespace PokemonFRLG{


//  What a step does. Many names are the route data's
//  ("LabToViridianMart_1", "Heal at ViridianCity_PokemonCenter_1F"), not for
//  viewers: only a name with spaces and without "_" is shown.
std::string step_for_viewers(const StoryStep& step);


//  The badges in the order of the story, and the part that wins each.
struct StoryBadges{
    std::vector<std::string> names;
    std::vector<size_t> segments;

    //  How many are had where this part starts.
    size_t before(size_t segment) const;
};
StoryBadges story_badges(const StoryScript& script);

//  The badge that the leader hands over in this step ("Boulder Badge +
//  TM39"); empty: none. Only the badge of this part: the guards of Route 23
//  name badges that were had long ago.
std::string badge_won_in(const StorySegment& segment, const StoryStep& step);


void add_tests_auto_story_shown(UnitTestDatabase& database);


}
}
}
#endif
