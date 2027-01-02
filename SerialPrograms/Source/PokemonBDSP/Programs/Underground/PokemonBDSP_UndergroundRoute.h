/*  Underground Route
 *
 *  From: AIPlaysAll
 *
 *  The tunnel around the Grassland Cave in the middle of the Grand Underground: where the dig
 *  spots of the map are, how to run to them and which wall to face. Only numbers: no pictures and
 *  no buttons.
 *
 *  Ported from dayfine/GamePilot (MIT): Ring_grid of bdsp/underground, and Ring_navigator and
 *  Wall_lock of bdsp/programs/underground.
 *
 *  Only the right half of the ring is used. It is a grid of 16 x 24 squares, y going down:
 *
 *      (1, 1)   North doorway -------- (14, 1)
 *                                         |
 *                                         |
 *      (1, 20)  South doorway -------- (14, 20)
 *
 *  Each tunnel is 3 squares wide. The route keeps to the north walls and the east wall: there are
 *  no dig spots on the south walls.
 *
 */

#ifndef PokemonAutomation_PokemonBDSP_UndergroundRoute_H
#define PokemonAutomation_PokemonBDSP_UndergroundRoute_H

#include <optional>
#include <string>
#include <vector>
#include "Common/Cpp/Time.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{


enum class MapDirection{
    North,
    East,
    South,
    West,
};
const char* to_string(MapDirection direction);
MapDirection opposite(MapDirection direction);


struct RingTile{
    int x = 0;
    int y = 0;

    friend bool operator==(const RingTile&, const RingTile&) = default;
};
const RingTile RING_SOUTH_DOOR{1, 20};
const RingTile RING_NORTH_DOOR{1, 1};


//  A dig spot as the map shows it: one of the three tunnels, and how far along it (0 to 7) coming
//  from the south doorway.
enum class RingTunnel{
    BottomEast,
    EastVertical,
    TopEast,
};
const int RING_BUCKETS = 8;
struct RingTarget{
    RingTunnel tunnel;
    int bucket;

    friend bool operator==(const RingTarget&, const RingTarget&) = default;
};
std::string to_string(const std::vector<RingTarget>& targets);
RingTile ring_tile_of(const RingTarget& target);

//  The directions in which this square has a wall.
std::vector<MapDirection> ring_walls_at(const RingTile& tile);


struct RingLeg{
    MapDirection direction;
    int tiles;
    bool to_wall;   //  Ends against a wall, so running too long does no harm.
};
struct RingStop{
    RingTile tile;
    std::vector<RingLeg> legs;
    std::vector<MapDirection> walls;
};
struct RingRoute{
    std::vector<RingStop> stops;
    RingTile return_door;
    std::vector<RingLeg> return_legs;
};
std::vector<RingLeg> plan_ring_legs(const RingTile& from, const RingTile& to);

//  Past every dig spot, starting at or near one of the two doorways, and on to the nearest doorway.
RingRoute plan_ring_route(const RingTile& start, std::vector<RingTarget> targets);

//  At the end of the tunnel that is the furthest from this doorway, just before the other doorway.
RingTile far_end_of_ring(const RingTile& door);


//  How long to run. The three times are GamePilot's, measured with B held on a Switch.
struct RunTiming{
    //  From pressing, standing still, to the first step under way.
    int start_ms = 250;
    //  Per square. The camera is tilted, so a row takes longer than a column.
    int across_ms = 100;
    int up_down_ms = 150;
    //  Out of 100: from the option of the program.
    int percent = 100;

    Milliseconds run(MapDirection direction, int tiles) const;
};
//  Extra time to be sure to reach a wall.
const Milliseconds RUN_TO_WALL_MARGIN = std::chrono::milliseconds(4500);

struct TimedRun{
    MapDirection direction;
    Milliseconds hold;
};
//  "destination" is where the legs end.
std::vector<TimedRun> time_ring_legs(
    const std::vector<RingLeg>& legs, const RingTile& destination, const RunTiming& timing
);


//  Where the sparkle on the wall is, seen from the player. As a part of the screen's width and
//  height; dx and dy are -1, 0 or 1.
struct SparkleOffset{
    int dx = 0;
    int dy = 0;
    double dx_part = 0;
    double dy_part = 0;
};

//  The wall to face when no sparkle is seen, "along" being the direction the player came from.
MapDirection default_wall(MapDirection along, const std::vector<MapDirection>& walls);
//  The wall that the sparkle is on.
MapDirection wall_of_sparkle(
    MapDirection along, const std::vector<MapDirection>& walls, const SparkleOffset& offset
);
//  Which way to go along the wall to stand in front of the sparkle, or nothing: already there.
std::optional<MapDirection> step_to_sparkle(MapDirection facing, const SparkleOffset& offset);
Milliseconds time_to_sparkle(MapDirection facing, const SparkleOffset& offset);


}
}
}
#endif
