/*  PokemonSwSh AutoStory: the names of places
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The save screen says where the player is ("Current location"), and the Town
 *  Map can name the place that its cursor is on. In English only.
 *
 */

#ifndef PokemonAutomation_PokemonSwSh_AutoStoryPlaceNames_H
#define PokemonAutomation_PokemonSwSh_AutoStoryPlaceNames_H

#include <string>
#include <vector>

namespace PokemonAutomation{
    class ImageViewRGB32;
namespace NintendoSwitch{
namespace PokemonSwSh{


//  Whether the game has a place with exactly this name. Pokemon Centers, shops,
//  hotels and houses have none of their own: they are part of their town.
bool is_story_place(const std::string& name);

//  The place that a text names, with a letter or two read wrong. "": none.
std::string story_place_in(const std::string& text);

enum class StoryPlaceMatch{
    SAME,
    OTHER,
    //  The text says too little.
    UNCLEAR,
};
//  Whether "text" names the place "place". A part of a place is that place too:
//  "Steamdrift Way" is "Route 8". Numbers have to be right.
StoryPlaceMatch match_story_place(const std::string& text, const std::string& place);

//  The current location, from a frame with the question of the save screen: the
//  name of a place, or what could be read of it. Slow (OCR).
std::string read_story_save_place(const ImageViewRGB32& frame);

//  The names of places anywhere on a frame of the Town Map, but not in the line
//  with the goal of the story at the top. Slow (OCR).
std::vector<std::string> read_story_map_places(const ImageViewRGB32& frame);



}
}
}
#endif
