/*  BDSP Munchlax Watch
 *
 *  From: AIPlaysAll
 *
 *  What Intro Seed Finder and Trainer ID RNG share: finding the RNG state from Munchlax' blinks in
 *  the intro. This was the loop of Intro Seed Finder (Pokemon Automation), moved here unchanged.
 *
 */

#ifndef PokemonAutomation_PokemonBDSP_MunchlaxWatch_H
#define PokemonAutomation_PokemonBDSP_MunchlaxWatch_H

#include <stddef.h>
#include <string>
#include "Common/Cpp/Time.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"
#include "PokemonBDSP/Inference/Rng/PokemonBDSP_EyeBlinkDetector.h"
#include "PokemonBDSP/Inference/Rng/PokemonBDSP_EyeCapture.h"
#include "PokemonBDSP/Rng/PokemonBDSP_RngDisplays.h"
#include "PokemonBDSP/Rng/PokemonBDSP_StateSolver.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{


//  Where Munchlax's eye sits in the intro.
extern const BdspEyeTemplate MUNCHLAX_EYE;


//  Record Munchlax's open eye. Munchlax must be on screen.
EyeCaptureResult record_munchlax_eye(SingleSwitchProgramEnvironment& env, ProControllerContext& context);


//  Moves the camera now and then, so the Switch does not dim.
class MunchlaxNudge{
public:
    MunchlaxNudge();
    void run_if_due(ProControllerContext& context);

private:
    WallClock m_next;
};


struct MunchlaxSolution{
    //  Its "state" is the one just before the first blink that "watcher" saw.
    PokemonBlinkSolveResult result;
    size_t blinks = 0;
    double threshold = 0;
};

//  Watch until the state is known for sure. This takes about ten minutes.
//  "watcher" must be running already, and "scope" be the one that it runs in.
//  Returns a failure when there is no answer after 1500 seconds.
MunchlaxSolution watch_munchlax_for_state(
    SingleSwitchProgramEnvironment& env, ProControllerContext& context,
    CancellableScope& scope, const EyeBlinkWatcher& watcher,
    BlinkCollectionDisplay& display
);


//  The text that Rowan says, to find the same one again after closing the game.
//  Null if there is no text box.
ImageRGB32 read_intro_text(const ImageViewRGB32& screen);
bool is_same_intro_text(const ImageViewRGB32& a, const ImageViewRGB32& b);
//  Whether the box has the arrow that says that more text follows.
bool intro_text_has_arrow(const ImageViewRGB32& screen);

//  From the title screen of a user without a save, press A until this text is there.
//  The number of texts is not known and differs per language, so each one is compared with it.
//  Only A is pressed: that can't get past the screen where the name is typed.
//  Returns false if the text did not come in this time.
bool press_a_until_intro_text(
    VideoStream& stream, ProControllerContext& context,
    const ImageViewRGB32& wanted, Milliseconds timeout
);


}
}
}
#endif
