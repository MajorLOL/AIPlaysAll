/*  Story Klawf
 *
 *  AIPlaysAll's own.
 *
 *  Klawf, the Stony Cliff Titan. It hangs on a wall in the east of South Province (Area Three), and runs
 *  up to higher ground when the player comes near. A narrow path leads up there: a wall on the left, and
 *  on the right a slope that the player falls off. Pokemon Automation's way goes up there without a look
 *  at the map, in fixed directions for fixed times. On a Switch that failed in 7 of 7 tries: the player
 *  started a few meters next to the place for it, fell off or stood against the wall, and once the battle
 *  with a wild Pokemon was taken for the one with Klawf.
 *
 *  This looks at the map after every few meters, wins the wild battles, and goes on to Klawf.
 *
 *  Where the path and Klawf are, is from the map and from pictures of these tries. The rest is tried in a made-up
 *  game only.
 *
 */

#ifndef PokemonAutomation_PokemonSV_StoryKlawf_H
#define PokemonAutomation_PokemonSV_StoryKlawf_H

#include <optional>
#include <vector>
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/Tools/VideoStream.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"
#include "PokemonSV_WalkByMap.h"

namespace PokemonAutomation{
    struct ProgramInfo;
namespace NintendoSwitch{
namespace PokemonSV{


//  From the Pokemon Center of South Province (Area Three), along the road, to the foot of the wall.
const std::vector<MapPlace>& route_to_klawf();
//  From there up to the higher ground.
const std::vector<MapPlace>& path_up_to_klawf();
//  From the foot of the wall to next to the west Pokemon Center of Artazon.
const std::vector<MapPlace>& route_from_klawf_to_artazon();


//  Along a narrow path, in steps of a few meters: each one to a place on the path that is a little
//  further on. So the player comes back to the middle of it all the time.
class NarrowPath{
public:
    struct Step{
        double direction;       //  As in DirectionDetector.
        Milliseconds duration;
        MapPlace expected;      //  Where the player is after it.
    };

    NarrowPath(std::vector<MapPlace> path);

    //  `place`: where the player is now. Nothing if that is the end of the path.
    std::optional<Step> next(const MapPlace& place);

    //  The last step was not walked to its end, so it says nothing about what is in the way.
    void forget_step(){ m_stepped = false; }
    //  The player fell down into the valley after the end of the path.
    void restart(){
        m_farthest = 0;
        m_stuck = 0;
        m_falls = 0;
        m_stepped = false;
    }
    //  The player does not get ahead any more.
    bool gave_up() const;

    //  In meters, from the closest place of the path.
    double away_from(const MapPlace& place) const;

private:
    //  In meters along the path, for the closest place of it.
    double along(const MapPlace& place) const;
    //  `aside`: in meters, to the right of it.
    MapPlace at(double along, double aside = 0) const;

    const std::vector<MapPlace> m_path;
    double m_length = 0;
    double m_farthest = 0;
    size_t m_stuck = 0;         //  Steps since the player got ahead.
    size_t m_falls = 0;         //  Times that the player was suddenly back in the valley.
    double m_fell_at = 0;
    bool m_stepped = false;
};


//  In a battle that has just begun: is it the one with a Titan, with its HP in the top middle?
bool is_titan_battle(VideoStream& stream, ProControllerContext& context);


//  From the Pokemon Center of South Province (Area Three) to the battle with Klawf. Ends in that battle.
//  Throws an OperationFailedException if it does not get there.
void walk_to_klawf(const ProgramInfo& info, VideoStream& stream, ProControllerContext& context);
//  The same for a player who is somewhere below the wall or on the path, after another way did not get
//  to Klawf.
void climb_to_klawf(const ProgramInfo& info, VideoStream& stream, ProControllerContext& context);

//  After the first part of the battle, Klawf is down at the foot of the wall again. Ends in the dialog
//  before the second part, or in that battle.
void walk_down_to_klawf(const ProgramInfo& info, VideoStream& stream, ProControllerContext& context);

//  After the battle, to the west Pokemon Center of Artazon. Ends with a flight to it.
void walk_from_klawf_to_artazon(const ProgramInfo& info, VideoStream& stream, ProControllerContext& context);


void add_tests_StoryKlawf(UnitTestDatabase& database);


}
}
}
#endif
