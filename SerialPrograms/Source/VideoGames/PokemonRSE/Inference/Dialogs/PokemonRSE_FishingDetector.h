/*  Fishing Detector
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The text box while the player fishes in Ruby, Sapphire and Emerald, and
 *  what to press for it.
 *
 *  FireRed and LeafGreen go from the bite to the battle by themselves. Hoenn
 *  does not: it plays a small game (Task_Fishing() in field_player_avatar.c
 *  of pret/pokeemerald and pret/pokeruby, the same in both):
 *   -  A second after the rod is out, dots come in the first line of the text
 *      box, one every 20 frames. An A pressed now loses the fish.
 *   -  Then "Not even a nibble...", or "Oh! A bite!" in the second line, under
 *      the dots. Now A, within 36 frames with the Old Rod, 33 with the Good
 *      Rod and 30 with the Super Rod: half a second. Too late: "It got away...".
 *   -  After that A the dots start again (up to 3 rounds with the Good Rod, 6
 *      with the Super Rod), each round with a bite of its own, or "A POKeMON's
 *      on the hook!" comes.
 *   -  The messages (nibble, got away, on the hook) are in the first line and
 *      wait for A or B, without the red arrow. After the last one comes the
 *      battle.
 *
 *  So where the letters are tells what to do, without reading them: half a
 *  second is too short for OCR.
 *
 *  Experimental: not tried on a console yet.
 *
 */

#ifndef PokemonAutomation_PokemonRSE_FishingDetector_H
#define PokemonAutomation_PokemonRSE_FishingDetector_H

#include <atomic>
#include "Common/Cpp/Color.h"
#include "Common/Cpp/Time.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonTools/InferenceCallbacks/VisualInferenceCallback.h"
#include "PokemonRSE_DialogDetector.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonRSE{


enum class FishingText{
    NO_BOX,     //  No text box.
    DOTS,       //  Only dots in it, or nothing yet.
    BITE,       //  "Oh! A bite!" under the dots.
    MESSAGE,    //  Words in the first line.
};


//  Four small boxes of the picture: cheap enough for every frame.
class FishingTextDetector{
public:
    FishingTextDetector(Color color);

    void make_overlays(VideoOverlaySet& items) const;
    FishingText read(const ImageViewRGB32& screen);

private:
    DialogDetector m_text_box;
    ImageFloatBox m_first_line;
    ImageFloatBox m_second_line;
};


//  What to press, from what the text box says in each frame of one cast.
class FishingReactions{
public:
    enum class Action{
        NONE,
        PULL,   //  A, at once.
        CLOSE,  //  B: a message that waits for a button.
    };

    //  A bite is pulled in once: its text is still there for a while after the
    //  A (the picture is late), and an A too many falls in the next dots.
    Action on_frame(FishingText text, WallClock timestamp);

    //  The dots came: the rod is in the water.
    bool fishing() const{ return m_fishing; }
    int bites() const{ return m_bites; }

private:
    bool m_fishing = false;
    int m_bites = 0;
    bool m_pulled = false;
    FishingText m_text = FishingText::NO_BOX;
    WallClock m_text_since = WallClock::min();
    WallClock m_no_bite_since = WallClock::min();
};


//  Stops at each thing to press: see take_action().
class FishingWatcher : public VisualInferenceCallback{
public:
    FishingWatcher(Color color);

    virtual void make_overlays(VideoOverlaySet& items) const override;
    virtual bool process_frame(const ImageViewRGB32& frame, WallClock timestamp) override;

    //  What to press, once: the watcher goes on from here. To be asked when the
    //  wait is over, whatever ended it.
    FishingReactions::Action take_action(){ return m_action.exchange(FishingReactions::Action::NONE); }
    const FishingReactions& reactions() const{ return m_reactions; }

private:
    FishingTextDetector m_detector;
    FishingReactions m_reactions;
    std::atomic<FishingReactions::Action> m_action;
};


}
}
}
#endif
