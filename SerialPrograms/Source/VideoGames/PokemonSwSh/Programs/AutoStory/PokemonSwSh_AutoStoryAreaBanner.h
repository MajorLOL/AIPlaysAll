/*  PokemonSwSh AutoStory: the banner with the name of an area
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  It slides in at the bottom right when the player comes into an area. Its
 *  name is told by its width and by where its letters are thick, so only some
 *  English names are known. The text of the others is read.
 *
 *  Ported from GamePilot (https://github.com/dayfine/GamePilot, MIT,
 *  Copyright (c) 2026 dayfine), with its measurements.
 *
 */

#ifndef PokemonAutomation_PokemonSwSh_AutoStoryAreaBanner_H
#define PokemonAutomation_PokemonSwSh_AutoStoryAreaBanner_H

#include <array>
#include <optional>
#include <string>

namespace PokemonAutomation{
    class ImageViewRGB32;
namespace NintendoSwitch{
namespace PokemonSwSh{


//  A name on the banner, once the banner stands still.
struct StoryAreaBanner{
    //  As part of the width of the banner.
    double width = 0;
    //  How much letter there is in each eighth of the name, 1 on average.
    std::array<double, 8> profile = {};
};

std::optional<StoryAreaBanner> read_story_area_banner(const ImageViewRGB32& frame);

bool same_area_name(const StoryAreaBanner& seen, const StoryAreaBanner& known);

//  The English name, or none if it is not one of the known ones.
std::optional<std::string> area_on_banner(const StoryAreaBanner& banner);

//  Any English name, as the text says it (OCR, slow). "": there is no banner, or
//  it still moves.
std::string read_story_area_name(const ImageViewRGB32& frame);
//  Whether that is most likely this name.
bool is_area_name(const std::string& read, const std::string& name);

//  The banner of one of the known areas, by its English name.
std::optional<StoryAreaBanner> banner_of_area(const std::string& name);



}
}
}
#endif
