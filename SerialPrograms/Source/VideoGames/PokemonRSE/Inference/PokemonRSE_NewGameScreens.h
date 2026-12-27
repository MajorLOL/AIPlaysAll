/*  RSE New Game Screens
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The screens between NEW GAME and the moving truck, seen without reading a
 *  word: the places come from pret/pokeemerald and pret/pokeruby (main_menu.c,
 *  naming_screen.c).
 *
 *  Experimental: made from drawn screens, not tried on a console yet.
 *
 */

#ifndef PokemonAutomation_PokemonRSE_NewGameScreens_H
#define PokemonAutomation_PokemonRSE_NewGameScreens_H

#include "CommonFramework/VideoPipeline/VideoOverlayScopes.h"
#include "CommonTools/InferenceCallbacks/VisualInferenceCallback.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonRSE{


//  The menu after "PRESS START" begins with CONTINUE and not with NEW GAME. For
//  a picture on which LoadMenuDetector sees that menu.
bool load_menu_has_save(const ImageViewRGB32& screen);

//  Emerald's screen for the player's name, on its page with capitals.
bool is_naming_screen(const ImageViewRGB32& screen);


//  PROF. BIRCH's menu BOY / GIRL: stops when it is there.
class GenderMenuWatcher : public VisualInferenceCallback{
public:
    GenderMenuWatcher();
    virtual void make_overlays(VideoOverlaySet& items) const override;
    virtual bool process_frame(const ImageViewRGB32& frame, WallClock timestamp) override;

private:
    WallClock m_since = WallClock::max();
};

//  Stops as soon as the naming screen is seen.
class NamingScreenWatcher : public VisualInferenceCallback{
public:
    NamingScreenWatcher();
    virtual void make_overlays(VideoOverlaySet& items) const override;
    virtual bool process_frame(const ImageViewRGB32& frame, WallClock timestamp) override;
};

//  Stops when the naming screen was not seen in the time it should be there.
//  The presses go out blind: this makes sure that START, which opens the menu
//  with SAVE in a game that goes on, is never pressed anywhere else than on
//  the naming screen.
class NamingScreenMissing : public VisualInferenceCallback{
public:
    NamingScreenMissing(WallClock from, WallClock until);
    virtual void make_overlays(VideoOverlaySet& items) const override;
    virtual bool process_frame(const ImageViewRGB32& frame, WallClock timestamp) override;

private:
    const WallClock m_from;
    const WallClock m_until;
    bool m_seen = false;
};

//  Stops when PROF. BIRCH's text box gets black: the introduction is over. With
//  "from_name_screen" (Emerald) it first waits for the naming screen, and also
//  keeps when that got black. Both times come from the picture, so the delay of
//  the capture card is the same in both. Pictures from before "from" do not
//  count: those of the last try, and the title screen.
class NewGameTimesWatcher : public VisualInferenceCallback{
public:
    NewGameTimesWatcher(bool from_name_screen, WallClock from = WallClock::min());
    virtual void make_overlays(VideoOverlaySet& items) const override;
    virtual bool process_frame(const ImageViewRGB32& frame, WallClock timestamp) override;

    WallClock name_black() const{ return m_name_black; }
    WallClock text_black() const{ return m_text_black; }

private:
    enum class State{
        NAME_SCREEN,
        NAME_SCREEN_BLACK,
        TEXT,
        TEXT_BLACK,
        DONE,
    };
    const WallClock m_from;
    State m_state;
    WallClock m_text_since = WallClock::max();
    WallClock m_name_black = WallClock::min();
    WallClock m_text_black = WallClock::min();
};


}
}
}
#endif
