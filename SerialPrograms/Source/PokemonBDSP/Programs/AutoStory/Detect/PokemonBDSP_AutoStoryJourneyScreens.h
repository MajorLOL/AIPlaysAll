/*  BDSP AutoStory - Journey screens
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  What the steps of the journey (PokemonBDSP_AutoStoryJourney.h) read from
 *  the screen: the Town Map, a Poke Mart's list, and the animation of a
 *  hidden move. Nobody has recorded these screens from a console for the
 *  program yet. Where things are was measured in a video of Shining Pearl
 *  (240 x 135 pixels), to about 0.01 of the screen; so the boxes are wide,
 *  and what can be found by its shape or its text is found that way.
 *
 */

#ifndef PokemonAutomation_PokemonBDSP_AutoStoryJourneyScreens_H
#define PokemonAutomation_PokemonBDSP_AutoStoryJourneyScreens_H

#include <optional>
#include <string>
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "CommonFramework/VideoPipeline/VideoOverlayScopes.h"
#include "CommonTools/InferenceCallbacks/VisualInferenceCallback.h"

namespace PokemonAutomation{
    class Logger;
namespace NintendoSwitch{
namespace PokemonBDSP{


//
//  Town Map
//

//  The name of the place under the cursor, in the blue bar at the left, as
//  lower-case letters and digits. Empty when there is none, UNREAD_LOCATION
//  when the game's language has no text reader.
std::string read_town_map_name(const ImageViewRGB32& screen);
//  Whether the Town Map is on the screen: its sea and its border, or the name
//  of a place in the bar.
bool town_map_showing(const ImageViewRGB32& screen);

class TownMapWatcher : public VisualInferenceCallback{
public:
    TownMapWatcher() : VisualInferenceCallback("TownMapWatcher") {}
    virtual void make_overlays(VideoOverlaySet& items) const override;
    virtual bool process_frame(const ImageViewRGB32& frame, WallClock timestamp) override;
};


//
//  Poke Mart
//

//  The red frame around the item that is selected in the list. Nothing when
//  the list is not on the screen.
std::optional<ImageFloatBox> mart_cursor(const ImageViewRGB32& screen);
//  The name in that line.
ImageFloatBox mart_name_box(const ImageFloatBox& cursor);

class MartListWatcher : public VisualInferenceCallback{
public:
    MartListWatcher() : VisualInferenceCallback("MartListWatcher") {}
    virtual void make_overlays(VideoOverlaySet& items) const override;
    virtual bool process_frame(const ImageViewRGB32& frame, WallClock timestamp) override;
};

//  How many of the selected item are in the Bag (at the bottom right), and
//  how many the clerk is asked for. Nothing when no number reads.
std::optional<int> read_mart_owned(Logger& logger, const ImageViewRGB32& screen);
std::optional<int> read_mart_quantity(Logger& logger, const ImageViewRGB32& screen);


//
//  Hidden moves
//

//  The band over the whole width of the screen, black with blue, in which
//  the Pokemon shows itself before it uses a hidden move or flies.
bool hidden_move_band_showing(const ImageViewRGB32& screen);

//  Remembers that the band was there. Never stops what it watches.
class HiddenMoveBandWatcher : public VisualInferenceCallback{
public:
    HiddenMoveBandWatcher() : VisualInferenceCallback("HiddenMoveBandWatcher") {}
    virtual void make_overlays(VideoOverlaySet& items) const override;
    virtual bool process_frame(const ImageViewRGB32& frame, WallClock timestamp) override;

    bool seen() const{
        return m_seen;
    }

private:
    bool m_seen = false;
};



}
}
}
#endif
