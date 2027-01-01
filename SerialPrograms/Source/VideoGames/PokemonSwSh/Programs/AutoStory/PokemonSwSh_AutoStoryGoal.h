/*  PokemonSwSh AutoStory: the goal of the story
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The X menu says at the bottom what the player has to do next, such as "Sure
 *  you haven't forgotten anything you might need before you set out?". It is
 *  another one after each part of the story. It is compared by its looks, so this
 *  works in every language.
 *
 */

#ifndef PokemonAutomation_PokemonSwSh_AutoStoryGoal_H
#define PokemonAutomation_PokemonSwSh_AutoStoryGoal_H

#include <string>
#include <vector>

namespace PokemonAutomation{
    class ImageViewRGB32;
namespace NintendoSwitch{
namespace PokemonSwSh{


struct StoryGoal{
    //  How much letter there is in each part of the box, 0 to 1, row after row.
    //  Empty: the X menu shows no goal.
    std::vector<float> ink = {};
    //  What it says, for the log. Only in English, and empty when it is not read.
    std::string text = {};

    bool shows() const{
        return !ink.empty();
    }
};

//  From a frame with the X menu. Leaves the text empty.
StoryGoal read_story_goal(const ImageViewRGB32& frame);
//  Slow (OCR).
std::string read_story_goal_text(const ImageViewRGB32& frame);

//  Both show, and they say the same.
bool same_story_goal(const StoryGoal& a, const StoryGoal& b);



}
}
}
#endif
