/*  Walk By Map
 *
 *  AIPlaysAll's own.
 *
 *  Walks to a Pokecenter with the map in hand. Walking for a fixed time in a fixed direction
 *  ends at the wrong place once a rock is in the way: the player keeps running against it until
 *  the time is over. This looks at the map every few seconds, steers for the next point of the
 *  route, and steps aside when the player did not get ahead.
 *
 */

#ifndef PokemonAutomation_PokemonSV_WalkByMap_H
#define PokemonAutomation_PokemonSV_WalkByMap_H

#include <optional>
#include <vector>
#include "Common/Cpp/Time.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/Tools/VideoStream.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"

namespace PokemonAutomation{
    struct ProgramInfo;
namespace NintendoSwitch{
namespace PokemonSV{


//  Where the player is, seen from the Pokecenter: x is east of it, y is north of it. In pixels of
//  a 1920x1080 picture of the map at zoom level 2, the level at which the map opens.
struct MapPlace{
    double x = 0;
    double y = 0;
};


//  How much larger a pixel at this zoom level is than one at zoom level 2.
double map_scale(int zoom_level);

//  The map is open. Brings it to this zoom level: false if it did not get there.
bool zoom_map_to(VideoStream& stream, ProControllerContext& context, int zoom_level);


//  Which zoom levels of the map to look at for the icon of the Pokecenter, best first, for a
//  player who is about here. Close to it, the icon of the player is on top of it when zoomed out.
//  Far from it, it is off the map when zoomed in.
std::vector<int> map_zoom_levels_to_look_at(const MapPlace& expected);

//  Where the player is, from the icons of Pokecenters on a map that is centered on the player.
//  Other Pokecenters can be on the map too: only an icon close to where it is expected counts.
std::optional<MapPlace> read_place_on_map(
    const std::vector<ImageFloatBox>& icons, int zoom_level, const MapPlace& expected
);


//  How far the player gets in a second, in pixels of MapPlace: on foot with
//  walk_forward_while_clear_front_path(), and on the ride.
constexpr double MAP_WALK_SPEED = 8.4;
constexpr double MAP_RIDE_SPEED = 14.6;

struct WalkStep{
    //  To do first, with the camera as it still is: -1 is to the left, +1 to the right, 0 is not needed.
    int sidestep = 0;
    Milliseconds sidestep_duration = Milliseconds(0);
    //  Then turn to here, as in DirectionDetector (0 is north, from there on to the west), and walk.
    double direction = 0;
    Milliseconds duration = Milliseconds(0);
};

//  Plans the walk along a route that ends at the Pokecenter, from each new place on the map.
class WalkByMapPlanner{
public:
    //  Where to walk from one place to the next. The first is the start, the last the Pokecenter.
    WalkByMapPlanner(std::vector<MapPlace> route, double speed = MAP_WALK_SPEED);

    //  `place` is where the player is now, read from the map. Without one, the player is taken to
    //  be where the last step would have ended.
    WalkStep next(const std::optional<MapPlace>& place);

    //  Where the player should be after the steps so far.
    const MapPlace& expected() const{ return m_expected; }
    //  Which point of the route the last step was meant to walk to.
    size_t next_point_of_route() const{ return m_next; }

    //  After a battle: the player can be somewhere else, back at the start if it was lost.
    void forget_place();

    //  If the player is close enough to try to fly. Not if the place is only a guess: at another
    //  Pokecenter that would fly there.
    bool is_near_pokecenter() const;

private:
    MapPlace next_point(const MapPlace& from);

private:
    const std::vector<MapPlace> m_route;
    const double m_speed;
    size_t m_next = 0;                          //  The point of the route to walk to, 0 is not known.
    MapPlace m_expected;
    MapPlace m_last;                            //  The place the last step started from,
    double m_direction = 0;                     //  its direction,
    Milliseconds m_walked = Milliseconds(0);    //  and how long it walked.
    size_t m_stuck = 0;                         //  Steps in a row that did not get ahead.
    bool m_place_is_known = false;
};


//  From the Pokecenter of Los Platos to the one at the south gate of Mesagoza, along the road.
//  Straight ahead there are rocks.
const std::vector<MapPlace>& route_from_los_platos_to_mesagoza();


//  Walks along the route and flies to the Pokecenter as soon as the game lets the player.
//  Wins the wild battles on the way. Throws an OperationFailedException if it does not get there.
void walk_to_pokecenter_by_map(
    const ProgramInfo& info,
    VideoStream& stream,
    ProControllerContext& context,
    const std::vector<MapPlace>& route
);


void add_tests_WalkByMap(UnitTestDatabase& database);


}
}
}
#endif
