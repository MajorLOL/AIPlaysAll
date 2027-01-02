/*  Story Ride
 *
 *  AIPlaysAll's own.
 *
 *  Rides of the Auto Story along places on the map, see PokemonSV_PaldeaMap.h. A marker on the map leads
 *  straight ahead: with a rock in the way, the player rides against it until the time is over. This looks
 *  at the map every few seconds, rides around what is in the way, and goes on after a battle and after a
 *  dialog.
 *
 *  The rides that still go to a marker notice when the player stands still, and go around too.
 *
 *  Tried in a made-up game only, on the real map of Paldea. What standing still looks like is measured in
 *  the video of a real ride against a rock.
 *
 */

#ifndef PokemonAutomation_PokemonSV_StoryRide_H
#define PokemonAutomation_PokemonSV_StoryRide_H

#include <functional>
#include <vector>
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/Tools/VideoStream.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonTools/InferenceCallbacks/VisualInferenceCallback.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"
#include "PokemonSV_StoryTraining.h"
#include "PokemonSV_WalkByMap.h"

namespace PokemonAutomation{
    struct ProgramInfo;
namespace NintendoSwitch{
namespace PokemonSV{


//  The player sits on the ride. Goes along these places, until about 12 meters from the last one.
//  Wins the wild battles on the way, and heals the lead with items after each one.
//  `on_dialog`: after a dialog on the way is over, with where the player is then.
//  `speed`: MAP_WALK_SPEED if the player is on foot.
//  `is_goal`: if a battle on the way is the one that the player came for. Then this returns true, with
//  that battle still going on.
//  Throws an OperationFailedException if it does not get there, or if a battle is lost.
bool ride_by_map(
    const ProgramInfo& info, VideoStream& stream, ProControllerContext& context,
    const std::vector<MapPlace>& route,
    const std::function<void(const MapPlace& place)>& on_dialog = nullptr,
    double speed = MAP_RIDE_SPEED,
    const std::function<bool(ProControllerContext& context)>& is_goal = nullptr
);

//  What ride_by_map() does with the battles and dialogs on the way, for other ways to get ahead. After a
//  battle or a dialog, `go_on` is called again. `expected`: about where the player is.
bool ride_with_battles(
    const ProgramInfo& info, VideoStream& stream, ProControllerContext& context,
    const std::function<bool()>& is_done,
    const std::function<MapPlace()>& expected,
    const std::function<void(ProControllerContext& context)>& go_on,
    const std::function<void(const MapPlace& place)>& on_dialog = nullptr,
    const std::function<bool(ProControllerContext& context)>& is_goal = nullptr
);

//  Holds the stick, and lets it go as soon as a battle or a dialog begins. Otherwise it moves the cursor
//  of the battle menu.
void ride_to(
    VideoStream& stream, ProControllerContext& context,
    const JoystickPosition& direction, Milliseconds duration
);

//  From next to a Pokecenter to its desk, one of these ways, and a flight to it. That puts the player
//  where the next step starts. `here`: where the player is now.
//  Seen on a Switch, in every try: from 22 meters next to it, the map does not let the player fly to it
//  yet.
void ride_up_to_pokecenter(
    const ProgramInfo& info, VideoStream& stream, ProControllerContext& context,
    MapPlace here, const MapPlace& pokecenter, const std::vector<std::vector<MapPlace>>& ways,
    double speed = MAP_RIDE_SPEED
);


//  From the north Pokemon Center of Cascarrafa to the one of Porto Marinada: along the north of the Asado
//  Desert, and up the road. Straight ahead there is a large rock that is not on the map, with the Quaking
//  Earth Titan behind it.
const std::vector<MapPlace>& route_from_cascarrafa_to_porto_marinada();

//  If a dialog here is the one with Kofu. In the desert it is Arven, who calls.
bool is_kofu_near(const MapPlace& place);

//  Starts at the north Pokemon Center of Cascarrafa, sees Kofu on the way, and ends at the Pokemon Center
//  of Porto Marinada after a flight to it.
void ride_to_porto_marinada(const ProgramInfo& info, VideoStream& stream, ProControllerContext& context);


//  From the Pokemon Center of Porto Marinada to the west one of Medali: the road, with its two bridges.
const std::vector<MapPlace>& route_from_porto_marinada_to_medali();

//  Another way than move_from_porto_marinada_to_medali(), with the same start and end: along the map, and
//  with items for the lead.
void ride_to_medali_by_map(const ProgramInfo& info, VideoStream& stream, ProControllerContext& context);


//  A dialog has come up near a Titan. True if it was Arven on the phone: then the player is in the
//  overworld again. False if a battle begins.
bool was_phone_call(VideoStream& stream, ProControllerContext& context);


//  Stops a ride when the player has stood still for so long: something is in the way.
class StoodStillWatcher : public VisualInferenceCallback{
public:
    StoodStillWatcher(Milliseconds still_for = Milliseconds(4000));

    virtual void make_overlays(VideoOverlaySet& items) const override{}
    virtual bool process_frame(const VideoSnapshot& frame) override;

private:
    const Milliseconds m_still_for;
    VideoSnapshot m_before;
    Milliseconds m_still = Milliseconds(0);
};


//  Around what is in the way, in a ride straight to a marker: aside first, to the left and then to the
//  right, until the way ahead is free. Then the ride turns to its marker again.
class RideAround{
public:
    //  False: it is of no use to look for it (any more).
    bool is_on() const{ return m_times < MAX_TIMES && !m_detour.gave_up(); }

    //  The player rode for `ridden` and stands against something, with the camera along the way.
    //  Returns in front of a free way, or after it gave up.
    void go_around(VideoStream& stream, ProControllerContext& context, Milliseconds ridden);

private:
    static const size_t MAX_TIMES = 12;     //  In one ride.

    StoryTrainingDetour m_detour;
    size_t m_times = 0;
};


void add_tests_StoryRide(UnitTestDatabase& database);


}
}
}
#endif
