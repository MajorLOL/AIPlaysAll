/*  PokemonLZA - Mission marker reader
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 *  The followed mission's marker in the picture itself, not on the minimap: an
 *  orange hexagon with a white "!" over the place, or at the picture's edge
 *  when the camera looks elsewhere. A mission of Mega Dimension has a diamond,
 *  purple at the top and blue at the bottom (known from the large map; no
 *  picture of the city has shown it yet).
 *
 */

#ifndef PokemonAutomation_PokemonLZA_MissionMarkerReader_H
#define PokemonAutomation_PokemonLZA_MissionMarkerReader_H

#include <optional>
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{


struct MissionMarker{
    //  The middle of the hexagon or the diamond, on a 1080p screen.
    double x = 0;
    double y = 0;
    //  At the edge of the picture: the place itself is outside of it.
    bool at_edge = false;
    //  Degrees from where the camera looks to the mission, right positive.
    double turn = 0;
    bool hyperspace = false;
};

//  None when it does not show. `with_minimap`: leaves the minimap's corner out,
//  which has a marker of its own.
std::optional<MissionMarker> read_mission_marker(const ImageViewRGB32& screen, bool with_minimap);



} // namespace PokemonLZA
} // namespace NintendoSwitch
} // namespace PokemonAutomation
#endif
