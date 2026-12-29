/*  Mission Marker Detector
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The mark of the mission in the world: a light disc in a black ring, with a
 *  dark diamond and rings in it, and the distance above it. It is as large from
 *  far away as from nearby.
 *
 */

#ifndef PokemonAutomation_PokemonLA_MissionMarkerDetector_H
#define PokemonAutomation_PokemonLA_MissionMarkerDetector_H

#include <deque>
#include <vector>
#include "Common/Cpp/Concurrency/SpinLock.h"
#include "CommonTools/InferenceCallbacks/VisualInferenceCallback.h"

namespace PokemonAutomation{
    class ImageRGB32;
    struct ImageFloatBox;
namespace NintendoSwitch{
namespace PokemonLA{


struct MissionMarker{
    //  Its middle, as a part of the screen.
    double x = 0;
    double y = 0;
    //  1: every part of it looks as it should.
    double likeness = 0;
};
//  The best one first.
std::vector<MissionMarker> find_mission_markers(const ImageViewRGB32& screen);

//  The same mark on the map, where it is two thirds as large. Those on a dark
//  label are left out: that of the place under the cursor, and that of the
//  panel with the missions.
std::vector<MissionMarker> find_mission_marks_on_map(const ImageViewRGB32& map, const ImageFloatBox& box);

//  What stands above it, or -1.
int read_mission_distance(const ImageViewRGB32& screen, const MissionMarker& marker);


//  Follows the marker while the player walks.
class MissionMarkerTracker final : public VisualInferenceCallback{
public:
    MissionMarkerTracker();

    struct Sight{
        double x = 0;
        double y = 0;
        //  -1: not known.
        double distance = -1;
    };
    //  False: it was not in sight for the last half second.
    bool get(Sight& sight, WallClock timestamp = current_time()) const;

    virtual void make_overlays(VideoOverlaySet& items) const override;

    using VisualInferenceCallback::process_frame;
    virtual bool process_frame(const ImageViewRGB32& frame, WallClock timestamp) override;

private:
    struct Sample{
        WallClock timestamp;
        MissionMarker marker;
        int distance;
    };
    mutable SpinLock m_lock;
    std::deque<Sample> m_history;
};


//  For the tests: draws the marker, with its middle at that place.
//  "size": 1 as in the world, MAP_MARK_SIZE as on the map.
constexpr double MAP_MARK_SIZE = 0.675;
void draw_mission_marker(ImageRGB32& screen, double x, double y, double size = 1);


}
}
}
#endif
