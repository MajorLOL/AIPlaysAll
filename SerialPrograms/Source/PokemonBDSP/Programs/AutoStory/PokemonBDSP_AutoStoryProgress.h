/*  BDSP AutoStory - Progress
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  What a checkpoint means for the people who watch: its chapter and the
 *  badge it wins, for the stream's overlay and the messages on Discord.
 *
 */

#ifndef PokemonAutomation_PokemonBDSP_AutoStoryProgress_H
#define PokemonAutomation_PokemonBDSP_AutoStoryProgress_H

#include <stddef.h>
#include <string>
#include <vector>

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{


//  The badges of the story, in the order the story wins them.
const std::vector<std::string>& bdsp_story_badges();
//  How many of them are had when the checkpoint starts.
size_t bdsp_badges_before(const std::string& checkpoint_id);
//  The badge that the checkpoint wins, or empty.
std::string bdsp_badge_of(const std::string& checkpoint_id);
//  The last checkpoint: it ends in the Hall of Fame, where the game saves by
//  itself.
bool bdsp_ends_in_hall_of_fame(const std::string& checkpoint_id);
//  "01.04 Oreburgh Gym - Coal Badge", for the lists of the start and the end.
std::string bdsp_checkpoint_label(const std::string& checkpoint_id, const std::string& title);

//  "01.04" -> 1.
int bdsp_chapter_of(const std::string& checkpoint_id);

//  "walk_to_door" -> "Walk to door", for the viewers of a stream.
std::string bdsp_step_for_viewers(std::string name);



}
}
}
#endif
