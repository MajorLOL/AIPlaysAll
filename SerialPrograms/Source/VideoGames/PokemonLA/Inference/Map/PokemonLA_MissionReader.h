/*  Mission Reader
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  What the map says about the mission that is followed: its title and what is
 *  next for it, in the raised "Missions & Requests" tab at the lower right.
 *
 */

#ifndef PokemonAutomation_PokemonLA_MissionReader_H
#define PokemonAutomation_PokemonLA_MissionReader_H

#include <string>
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/Language.h"

namespace PokemonAutomation{
    class ImageViewRGB32;
namespace NintendoSwitch{
namespace PokemonLA{


struct MissionText{
    std::string title;
    std::string objective;
};

//  The panel of the tab.
extern const ImageFloatBox MISSION_PANEL;
//  Upper left on the map: "Obsidian Fieldlands".
extern const ImageFloatBox MAP_REGION_TITLE;

//  The map is on the screen, with the tab raised (is_map_mission_tab_raised()).
MissionText read_mission_text(const ImageViewRGB32& screen, Language language);

//  From the lines that were read in the panel: the first with some length is the
//  title.
MissionText mission_text_of(const std::string& lines);


}
}
}
#endif
