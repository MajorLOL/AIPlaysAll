/*  PokemonLZA - Tracked mission reader
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 *  The full map has a bar at the top left with the mission that the game
 *  guides to. Its color tells which kind of mission it is.
 *
 */

#ifndef PokemonAutomation_PokemonLZA_TrackedMissionReader_H
#define PokemonAutomation_PokemonLZA_TrackedMissionReader_H

#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{


enum class TrackedMission{
    NONE,
    MAIN,       //  Orange.
    SIDE,       //  Cyan.
    HYPERSPACE, //  Blue to purple: a main mission of Mega Dimension.
};

//  The full map is open: its header at the top left. MapDetector also wants
//  the button to fly, which is not there before the story brings it.
bool map_header_shows(const ImageViewRGB32& screen);

//  Where the mission's name is in the bar.
const ImageFloatBox& TRACKED_MISSION_NAME_BOX();

//  `screen` shows the full map.
TrackedMission read_tracked_mission(const ImageViewRGB32& screen);



} // namespace PokemonLZA
} // namespace NintendoSwitch
} // namespace PokemonAutomation
#endif
