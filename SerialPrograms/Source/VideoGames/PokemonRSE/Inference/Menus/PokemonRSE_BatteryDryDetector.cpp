/*  Battery Dry Detector
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "CommonFramework/VideoPipeline/VideoOverlayScopes.h"
#include "CommonTools/Images/SolidColorTest.h"
#include "VideoGames/PokemonRSE/PokemonRSE_Settings.h"
#include "PokemonRSE_BatteryDryDetector.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonRSE{


//  Of the GBA picture (240 x 160): the part above the message, where the menu
//  has its boxes, and the right end of the message, past the longest line in
//  English. A line in another language can reach into it.
BatteryDryDetector::BatteryDryDetector(Color color)
    : m_empty_box(20 / 240., 6 / 160., 200 / 240., 98 / 160.)
    , m_message_box(207 / 240., 122 / 160., 7 / 240., 28 / 160.)
{}
void BatteryDryDetector::make_overlays(VideoOverlaySet& items) const{
    const BoxOption& GAME_BOX = GameSettings::instance().GAME_BOX;
    items.add(COLOR_BLUE, GAME_BOX.inner_to_outer(m_empty_box));
    items.add(COLOR_BLUE, GAME_BOX.inner_to_outer(m_message_box));
}
bool BatteryDryDetector::detect(const ImageViewRGB32& screen){
    const BoxOption& GAME_BOX = GameSettings::instance().GAME_BOX;
    //  White, with or without letters on it.
    if (!is_white(extract_box_reference(screen, GAME_BOX.inner_to_outer(m_message_box)), 500, 250)){
        return false;
    }
    //  The blue of the menu's background (LoadMenuDetector): bright in Emerald
    //  (140, 146, 254), dark in Ruby and Sapphire (75, 81, 139). White is only
    //  0.17 away from it: no farther than half of that.
    return is_solid(
        extract_box_reference(screen, GAME_BOX.inner_to_outer(m_empty_box)),
        {0.2565, 0.2725, 0.471}, 0.08, 10
    );
}



}
}
}
