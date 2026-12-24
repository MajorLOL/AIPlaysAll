/*  Fishing Detector
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include "CommonFramework/ImageTools/ImageStats.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "CommonFramework/VideoPipeline/VideoOverlayScopes.h"
#include "VideoGames/PokemonRSE/PokemonRSE_Settings.h"
#include "PokemonRSE_FishingDetector.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonRSE{


namespace{

//  A box of the GBA picture (240 x 160 pixels) as a part of the game box.
ImageFloatBox gba_box(double x, double y, double width, double height){
    return ImageFloatBox(x / 240., y / 160., width / 240., height / 160.);
}

//  Letters in a part of the white text box: an empty one has a standard
//  deviation (of the three colors together) of at most 10, one with letters
//  60 to 170, also blurred by a capture card.
bool has_letters(const ImageViewRGB32& image){
    return image_stats(image).stddev.sum() >= 25;
}

}


FishingTextDetector::FishingTextDetector(Color color)
    : m_text_box(color)
    //  The feet of the letters of the first line. The dots end above them:
    //  they are in the middle of the line. (The line starts a pixel higher in
    //  Ruby and Sapphire than in Emerald.)
    , m_first_line(gba_box(28, 131.5, 180, 2.5))
    , m_second_line(gba_box(28, 139.5, 180, 9))
{}
void FishingTextDetector::make_overlays(VideoOverlaySet& items) const{
    const BoxOption& GAME_BOX = GameSettings::instance().GAME_BOX;
    m_text_box.make_overlays(items);
    items.add(COLOR_YELLOW, GAME_BOX.inner_to_outer(m_first_line));
    items.add(COLOR_YELLOW, GAME_BOX.inner_to_outer(m_second_line));
}
FishingText FishingTextDetector::read(const ImageViewRGB32& screen){
    if (!m_text_box.detect(screen)){
        return FishingText::NO_BOX;
    }
    const BoxOption& GAME_BOX = GameSettings::instance().GAME_BOX;
    if (has_letters(extract_box_reference(screen, GAME_BOX.inner_to_outer(m_first_line)))){
        return FishingText::MESSAGE;
    }
    if (has_letters(extract_box_reference(screen, GAME_BOX.inner_to_outer(m_second_line)))){
        return FishingText::BITE;
    }
    return FishingText::DOTS;
}



FishingReactions::Action FishingReactions::on_frame(FishingText text, WallClock timestamp){
    if (text != m_text || m_text_since == WallClock::min()){
        m_text = text;
        m_text_since = timestamp;
    }
    const WallDuration shown = timestamp - m_text_since;

    if (text == FishingText::BITE){
        m_fishing = true;
        m_no_bite_since = WallClock::min();
        if (m_pulled){
            return Action::NONE;
        }
        m_pulled = true;
        m_bites++;
        return Action::PULL;
    }

    //  The next bite is at least 40 frames of dots away: a text that is gone
    //  for only a frame or two is the same bite.
    if (m_no_bite_since == WallClock::min()){
        m_no_bite_since = timestamp;
    }
    if (timestamp - m_no_bite_since >= std::chrono::milliseconds(150)){
        m_pulled = false;
    }

    switch (text){
    case FishingText::DOTS:
        //  The first dots take at least 100 frames. The box of another text
        //  ("There's a time and place for everything!") is empty for a moment.
        if (shown >= std::chrono::milliseconds(1000)){
            m_fishing = true;
        }
        return Action::NONE;
    case FishingText::MESSAGE:
        return shown >= std::chrono::milliseconds(100) ? Action::CLOSE : Action::NONE;
    default:
        return Action::NONE;
    }
}



FishingWatcher::FishingWatcher(Color color)
    : VisualInferenceCallback("FishingWatcher")
    , m_detector(color)
    , m_action(FishingReactions::Action::NONE)
{}
void FishingWatcher::make_overlays(VideoOverlaySet& items) const{
    m_detector.make_overlays(items);
}
bool FishingWatcher::process_frame(const ImageViewRGB32& frame, WallClock timestamp){
    //  The frames go on until the program has closed the wait, on a busy
    //  computer more than one: the next frame has nothing to press, and must
    //  not wipe out the bite that ended the wait.
    if (m_action.load() != FishingReactions::Action::NONE){
        return true;
    }
    const FishingReactions::Action action = m_reactions.on_frame(m_detector.read(frame), timestamp);
    m_action = action;
    return action != FishingReactions::Action::NONE;
}



}
}
}
