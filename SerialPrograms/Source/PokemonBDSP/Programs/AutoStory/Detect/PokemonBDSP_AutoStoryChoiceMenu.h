/*  BDSP AutoStory - Choice menu detector
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  A small white menu with an entry on each line and the black arrow before
 *  the one that is selected: Yes and No over a dialogue, "I'm here to buy" at
 *  a Poke Mart, "Use" in the Bag. It is found by its arrow, so it can be
 *  anywhere on the screen.
 *
 */

#ifndef PokemonAutomation_PokemonBDSP_AutoStoryChoiceMenu_H
#define PokemonAutomation_PokemonBDSP_AutoStoryChoiceMenu_H

#include <stddef.h>
#include <atomic>
#include <optional>
#include "Common/Cpp/Color.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonTools/InferenceCallbacks/VisualInferenceCallback.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{


struct ChoiceMenu{
    //  The entry with the arrow, from 0 at the top.
    size_t selected = 0;
    //  The arrow, and how far the white goes above and below it, as parts of
    //  the screen.
    ImageFloatBox arrow{0, 0, 0, 0};
    double top = 0;
    double bottom = 0;
};

//  The menu on the screen. Nothing when there is none, or more than one arrow.
std::optional<ChoiceMenu> read_choice_menu(const ImageViewRGB32& screen);


//  Fires when a menu has been there for a few frames in a row.
class ChoiceMenuWatcher : public VisualInferenceCallback{
public:
    explicit ChoiceMenuWatcher(Color color = COLOR_CYAN);

    virtual void make_overlays(VideoOverlaySet& items) const override;
    virtual bool process_frame(const ImageViewRGB32& frame, WallClock timestamp) override;

private:
    Color m_color;
    size_t m_frames = 0;
};



}
}
}
#endif
