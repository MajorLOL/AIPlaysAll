/*  Battery Dry Detector
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  A cartridge with a dry battery says so between "PRESS START" and the menu
 *  with CONTINUE, each time: "The internal battery has run dry. The game can
 *  be played." and, on a second page, "However, clock-based events will no
 *  longer occur." A or B turns the page, only A closes it. (main_menu.c of
 *  pret/pokeemerald, Task_WaitForBatteryDryErrorWindow(), and of
 *  pret/pokeruby, Task_MainMenuWaitForRtcErrorAck().) Closing the option menu
 *  shows it again: the game goes through the same start.
 *
 *  The box is at the bottom of a picture that is otherwise only blue. The
 *  game's messages about a damaged save use the same box, so this sees them
 *  too; they are closed the same way.
 *
 *  Experimental: not tried on a console yet.
 *
 */

#ifndef PokemonAutomation_PokemonRSE_BatteryDryDetector_H
#define PokemonAutomation_PokemonRSE_BatteryDryDetector_H

#include <chrono>
#include "Common/Cpp/Color.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonTools/VisualDetector.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonRSE{


class BatteryDryDetector : public StaticScreenDetector{
public:
    BatteryDryDetector(Color color);

    virtual void make_overlays(VideoOverlaySet& items) const override;
    virtual bool detect(const ImageViewRGB32& screen) override;

private:
    ImageFloatBox m_empty_box;
    ImageFloatBox m_message_box;
};
class BatteryDryWatcher : public DetectorToFinder<BatteryDryDetector>{
public:
    BatteryDryWatcher(Color color, FinderType finder_type = FinderType::PRESENT)
        : DetectorToFinder("BatteryDryWatcher", finder_type, std::chrono::milliseconds(250), color)
    {}
};


}
}
}
#endif
