/*  Dialog Menu Detector
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  AIPlaysAll: the choices ("Yes / No" and longer lists) above the white dialog box of somebody
 *  that you talk to.
 */

#ifndef PokemonAutomation_PokemonSwSh_DialogMenuDetector_H
#define PokemonAutomation_PokemonSwSh_DialogMenuDetector_H

#include "Common/Cpp/Color.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonTools/VisualDetector.h"
#include "CommonTools/InferenceCallbacks/VisualInferenceCallback.h"

namespace PokemonAutomation{
    class VideoOverlay;
namespace NintendoSwitch{
namespace PokemonSwSh{


//  Unlike SelectionArrowDetector this also wants the white dialog box below the choices, so that
//  nothing in the scenery passes for an arrow.
class DialogMenuDetector : public StaticScreenDetector{
public:
    DialogMenuDetector(VideoOverlay& overlay, Color color = COLOR_YELLOW);

    virtual void make_overlays(VideoOverlaySet& items) const override;
    virtual bool detect(const ImageViewRGB32& screen) override;

    //  Where the arrow was in the last picture with one.
    const ImageFloatBox& arrow() const{ return m_arrow; }

    //  The row of the arrow, counted from the bottom: the last choice is 1. With the cursor still on
    //  the first choice this is how many choices there are.
    size_t row_from_bottom() const{ return m_row_from_bottom; }

private:
    VideoOverlay& m_overlay;
    Color m_color;
    ImageFloatBox m_box;
    ImageFloatBox m_dialog;
    ImageFloatBox m_arrow;
    size_t m_row_from_bottom = 0;
};
class DialogMenuWatcher : public DetectorToFinder<DialogMenuDetector>{
public:
    DialogMenuWatcher(VideoOverlay& overlay, Color color = COLOR_YELLOW)
         : DetectorToFinder("DialogMenuWatcher", std::chrono::milliseconds(250), overlay, color)
    {}
};



void add_tests_DialogMenuDetector(UnitTestDatabase& database);



}
}
}
#endif
