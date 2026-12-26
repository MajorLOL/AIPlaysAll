/*  Synchro Machine Detector
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  What the screen shows while the player controls a Pokemon with the Synchro
 *  Machine, and what it shows when Synclaire gives BP for using it.
 */

#ifndef PokemonAutomation_PokemonSV_SynchroMachineDetector_H
#define PokemonAutomation_PokemonSV_SynchroMachineDetector_H

#include "Common/Cpp/Color.h"
#include "Common/Cpp/Concurrency/SpinLock.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonTools/InferenceCallbacks/VisualInferenceCallback.h"
#include "CommonTools/VisualDetector.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSV{


//  Detect the button guide at the bottom of the screen while synchronized:
//  "Move", "Attack" (only where wild Pokemon are) and "Quit Syncing", in white
//  on dark see-through bars. The words and the width of the bars differ per
//  language, so this looks only at the middle, which the bars always cover.
//
//  The guide appears already while the synchronization starts, and it stays
//  visible under the question whether to quit. The player can hide it with the
//  Minus button.
class SynchroGuideDetector : public StaticScreenDetector{
public:
    SynchroGuideDetector(Color color = COLOR_RED);

    virtual void make_overlays(VideoOverlaySet& items) const override;
    virtual bool detect(const ImageViewRGB32& screen) override;

private:
    Color m_color;
    ImageFloatBox m_bar_top;
    ImageFloatBox m_bar_bottom;
    ImageFloatBox m_text;
};
class SynchroGuideWatcher : public DetectorToFinder<SynchroGuideDetector>{
public:
    SynchroGuideWatcher(Color color, std::chrono::milliseconds duration = std::chrono::milliseconds(250))
         : DetectorToFinder("SynchroGuideWatcher", duration, color)
    {}
};



//  Keeps the last frame on which the green "+ 40" stood below the BP counter in
//  the top right corner. The counter still shows the old number of BP then: read
//  it with read_BP_from_image(). It is the same counter as on the quest panel.
//  This never stops a wait: ask for the frame afterwards.
class SynchroRewardWatcher : public VisualInferenceCallback{
public:
    SynchroRewardWatcher(Color color = COLOR_GREEN);

    //  Empty if there was no such frame.
    VideoSnapshot last_frame() const;

    static bool detect(const ImageViewRGB32& screen);

    virtual void make_overlays(VideoOverlaySet& items) const override;
    virtual bool process_frame(const VideoSnapshot& frame) override;

private:
    Color m_color;
    mutable SpinLock m_lock;
    VideoSnapshot m_last_frame;
};


void add_tests_SynchroMachineDetector(UnitTestDatabase& database);


}
}
}
#endif
