/*  Paldea Map
 *
 *  AIPlaysAll's own. The places of the Pokemon Centers are from the map of Serebii, see CREDITS.md.
 *
 *  Where the map of the game is open. The icons of the Pokemon Centers around it look like no other
 *  part of the map, so with a few of them in sight it is known to a few meters. With that the player
 *  can fly to any Pokemon Center, not only to the closest one, and walk to a place without a road.
 *
 *  Reading the map is tried on pictures of the real game, the flights in a made-up game only.
 *
 */

#ifndef PokemonAutomation_PokemonSV_PaldeaMap_H
#define PokemonAutomation_PokemonSV_PaldeaMap_H

#include <functional>
#include <optional>
#include <vector>
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/Tools/VideoStream.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"
#include "PokemonSV_WalkByMap.h"

namespace PokemonAutomation{
    struct ProgramInfo;
namespace NintendoSwitch{
namespace PokemonSV{


//  From the coordinates of the game, in meters: x to the east, z to the south.
//  MapPlace is seen from the north west corner here, not from a Pokemon Center.
MapPlace paldea_place(double x, double z);

const std::vector<MapPlace>& paldea_pokecenters();
MapPlace los_platos_pokecenter();
MapPlace porto_marinada_pokecenter();
MapPlace medali_west_pokecenter();
MapPlace glaseado_mountain_pokecenter();
MapPlace montenevera_pokecenter();
MapPlace glaseado_gym_pokecenter();
MapPlace north_province_area_one_pokecenter();
MapPlace north_province_area_three_pokecenter();
MapPlace south_province_area_three_pokecenter();
MapPlace artazon_west_pokecenter();

//  In meters.
double paldea_distance(const MapPlace& a, const MapPlace& b);

MapPlace closest_pokecenter(const MapPlace& place);
//  The one closest to this Pokemon Center, and with `nth` the ones after that.
MapPlace next_pokecenter(const MapPlace& pokecenter, size_t nth = 0);


//  What is known before looking at the map.
struct PaldeaGuess{
    //  Without a place, the map is centered on some Pokemon Center: the player stands at one.
    std::optional<MapPlace> place;
    //  How far it can be from there, in pixels of MapPlace.
    double within = 200;
    //  After a walk every place within it is as likely as the next one. Otherwise the closest one is
    //  taken if two places look the same.
    bool anywhere = false;
};

//  The place in the middle of the map, from the icons of the Pokemon Centers on it. Nothing if they do
//  not fit, or if they fit at two places.
std::optional<MapPlace> locate_on_map(
    const std::vector<ImageFloatBox>& icons, int zoom_level, const PaldeaGuess& guess
);

//  Opens the map, reads where the player is, and closes it.
std::optional<MapPlace> locate_player(
    const ProgramInfo& info, VideoStream& stream, ProControllerContext& context,
    const PaldeaGuess& guess
);
//  The same with the map closer by, for a narrow path. Only near some Pokemon Centers: fewer are in sight.
//  `guess` needs a place.
std::optional<MapPlace> locate_player_closely(
    const ProgramInfo& info, VideoStream& stream, ProControllerContext& context,
    const PaldeaGuess& guess
);
//  The same right after a flight. The player stands with its back to the desk then, and the camera looks
//  it in the face. The map turns the player: on a Switch to about 47 degrees from where the camera looks.
//  heal_at_pokecenter() walks past the desk then. So after the map this turns the player back.
std::optional<MapPlace> locate_after_flight(
    const ProgramInfo& info, VideoStream& stream, ProControllerContext& context,
    const PaldeaGuess& guess
);

//  Flies to this Pokemon Center, and looks at the map there. `from`: where the player is now. That can
//  be this Pokemon Center too: then the player stands where a flight ends after it.
//  Throws an OperationFailedException if that did not work, or an UnexpectedBattleException.
//  `check_landing`: without that look it is 8 seconds faster. The cursor was seen on this Pokemon
//  Center then, but not where the player landed.
void fly_to_pokecenter_at(
    const ProgramInfo& info, VideoStream& stream, ProControllerContext& context,
    const MapPlace& pokecenter, const PaldeaGuess& from, bool check_landing = true
);
//  The same without a look at where the player landed. Returns false if the map has no "Fly" for it, as
//  long as the player has not been right at it yet. Then the map is still open, with a menu on it.
[[nodiscard]] bool try_to_fly_to_pokecenter_at(
    const ProgramInfo& info, VideoStream& stream, ProControllerContext& context,
    const MapPlace& pokecenter, const PaldeaGuess& from
);
//  The same with more than one try, and by way of another Pokemon Center if the direct way fails.
void fly_to_pokecenter_with_retries(
    const ProgramInfo& info, VideoStream& stream, ProControllerContext& context,
    const MapPlace& pokecenter, PaldeaGuess from, bool check_landing = true
);

//  Flies to this Pokemon Center and heals at its desk, without a look at the map in between: on a Switch
//  that went well 227 of 228 times, and with the look 2 of 23 times. So nobody has looked yet if it is the
//  right one. The player stands at the desk after it.
//  Throws an OperationFailedException if nobody answers there, or an UnexpectedBattleException.
void fly_to_pokecenter_and_heal(
    const ProgramInfo& info, VideoStream& stream, ProControllerContext& context,
    const MapPlace& pokecenter, PaldeaGuess from
);


//  A walk along places, with a look at the map every few seconds. It can be interrupted by a battle.
class PaldeaWalk{
public:
    //  `careful_from`: from this point of the route on, `careful` walks instead of the stick. It gets
    //  how long to walk ahead. `speed`: on the ride it is MAP_RIDE_SPEED.
    PaldeaWalk(std::vector<MapPlace> route, size_t careful_from, double speed = MAP_WALK_SPEED);

    //  Goes on until the end of the route. After a battle, call it again.
    void go_on(
        const ProgramInfo& info, VideoStream& stream, ProControllerContext& context,
        const std::function<void(ProControllerContext& context, Milliseconds duration)>& careful
    );
    bool is_done() const{ return m_done; }
    const MapPlace& expected() const{ return m_planner.expected(); }

private:
    const std::vector<MapPlace> m_route;
    const size_t m_careful_from;
    WalkByMapPlanner m_planner;
    size_t m_looks = 0;
    size_t m_not_seen = 0;
    size_t m_farthest_point = 0;
    size_t m_at_one_point = 0;      //  Looks since the last new point of the route.
    bool m_done = false;
};


void add_tests_PaldeaMap(UnitTestDatabase& database);


}
}
}
#endif
