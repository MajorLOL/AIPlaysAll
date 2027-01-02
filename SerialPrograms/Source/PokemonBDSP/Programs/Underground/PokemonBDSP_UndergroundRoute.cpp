/*  Underground Route
 *
 *  From: AIPlaysAll
 *
 *  Ported from dayfine/GamePilot (MIT).
 *
 */

#include <algorithm>
#include <array>
#include <cmath>
#include "PokemonBDSP_UndergroundRoute.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{


namespace{


//  The squares that can be walked on.
const int MIN_X = 1;
const int MAX_X = 14;
const int EAST_MIN_X = 12;
const int TOP_MIN_Y = 1;
const int TOP_MAX_Y = 3;
const int BOTTOM_MIN_Y = 20;
const int BOTTOM_MAX_Y = 22;

//  The track that the route keeps to: along y = 20, x = 14 and y = 1. Its corners, as a distance
//  from the south doorway.
const int EAST_X = 14;
const int BOTTOM_Y = 20;
const int TOP_Y = 1;
const int SOUTH_EAST_CORNER = EAST_X - MIN_X;
const int NORTH_EAST_CORNER = SOUTH_EAST_CORNER + BOTTOM_Y - TOP_Y;

const std::array<int, RING_BUCKETS> BUCKET_BOTTOM_X{2, 3, 5, 7, 8, 10, 12, 14};
const std::array<int, RING_BUCKETS> BUCKET_EAST_Y{19, 16, 14, 12, 9, 7, 5, 2};


int track_position(const RingTile& tile){
    if (tile.y == BOTTOM_Y){
        return tile.x - MIN_X;
    }
    if (tile.y == TOP_Y){
        return NORTH_EAST_CORNER + EAST_X - tile.x;
    }
    return SOUTH_EAST_CORNER + BOTTOM_Y - tile.y;
}
RingTile track_tile(int position){
    if (position <= SOUTH_EAST_CORNER){
        return RingTile{MIN_X + position, BOTTOM_Y};
    }
    if (position <= NORTH_EAST_CORNER){
        return RingTile{EAST_X, BOTTOM_Y - (position - SOUTH_EAST_CORNER)};
    }
    return RingTile{EAST_X - (position - NORTH_EAST_CORNER), TOP_Y};
}

bool is_floor(int x, int y){
    if (x < MIN_X || x > MAX_X || y < TOP_MIN_Y || y > BOTTOM_MAX_Y){
        return false;
    }
    return y <= TOP_MAX_Y || y >= BOTTOM_MIN_Y || x >= EAST_MIN_X;
}
RingTile next_tile(const RingTile& tile, MapDirection direction){
    switch (direction){
    case MapDirection::North:   return RingTile{tile.x, tile.y - 1};
    case MapDirection::East:    return RingTile{tile.x + 1, tile.y};
    case MapDirection::South:   return RingTile{tile.x, tile.y + 1};
    case MapDirection::West:    return RingTile{tile.x - 1, tile.y};
    }
    return tile;
}
bool has_wall(const RingTile& tile, MapDirection direction){
    const RingTile next = next_tile(tile, direction);
    return !is_floor(next.x, next.y);
}

bool is_across(MapDirection direction){
    return direction == MapDirection::East || direction == MapDirection::West;
}
bool contains(const std::vector<MapDirection>& walls, MapDirection direction){
    return std::find(walls.begin(), walls.end(), direction) != walls.end();
}

//  One square of the game on the screen while the player runs past it, as a part of the screen.
const double SCREEN_TILE_WIDTH = 0.085;
const double SCREEN_TILE_HEIGHT = 0.105;
const int SCREEN_TILE_ACROSS_MS = 130;
const int SCREEN_TILE_UP_DOWN_MS = 135;
const int SCREEN_START_MS = 110;
const int MAX_SCREEN_TILES = 5;


}  //  namespace



const char* to_string(MapDirection direction){
    switch (direction){
    case MapDirection::North:   return "north";
    case MapDirection::East:    return "east";
    case MapDirection::South:   return "south";
    case MapDirection::West:    return "west";
    }
    return "?";
}
MapDirection opposite(MapDirection direction){
    switch (direction){
    case MapDirection::North:   return MapDirection::South;
    case MapDirection::East:    return MapDirection::West;
    case MapDirection::South:   return MapDirection::North;
    case MapDirection::West:    return MapDirection::East;
    }
    return direction;
}


std::string to_string(const std::vector<RingTarget>& targets){
    if (targets.empty()){
        return "none";
    }
    std::string ret;
    for (const RingTarget& target : targets){
        if (!ret.empty()){
            ret += ", ";
        }
        switch (target.tunnel){
        case RingTunnel::BottomEast:    ret += "bottom"; break;
        case RingTunnel::EastVertical:  ret += "east"; break;
        case RingTunnel::TopEast:       ret += "top"; break;
        }
        ret += "[" + std::to_string(target.bucket) + "]";
    }
    return ret;
}
RingTile ring_tile_of(const RingTarget& target){
    const size_t bucket = (size_t)std::clamp(target.bucket, 0, RING_BUCKETS - 1);
    switch (target.tunnel){
    case RingTunnel::BottomEast:    return RingTile{BUCKET_BOTTOM_X[bucket], BOTTOM_Y};
    case RingTunnel::EastVertical:  return RingTile{EAST_X, BUCKET_EAST_Y[bucket]};
    case RingTunnel::TopEast:       return RingTile{BUCKET_BOTTOM_X[RING_BUCKETS - 1 - bucket], TOP_Y};
    }
    return RING_SOUTH_DOOR;
}
std::vector<MapDirection> ring_walls_at(const RingTile& tile){
    std::vector<MapDirection> ret;
    for (MapDirection direction : {
        MapDirection::North, MapDirection::East, MapDirection::South, MapDirection::West
    }){
        if (has_wall(tile, direction)){
            ret.push_back(direction);
        }
    }
    return ret;
}


std::vector<RingLeg> plan_ring_legs(const RingTile& from, const RingTile& to){
    std::vector<RingLeg> ret;
    int position = track_position(from);
    const int goal = track_position(to);
    while (position != goal){
        const bool forward = goal > position;
        //  Up to the next corner.
        int stop = goal;
        MapDirection direction;
        if (forward){
            if (position < SOUTH_EAST_CORNER){
                stop = std::min(goal, SOUTH_EAST_CORNER);
                direction = MapDirection::East;
            }else if (position < NORTH_EAST_CORNER){
                stop = std::min(goal, NORTH_EAST_CORNER);
                direction = MapDirection::North;
            }else{
                direction = MapDirection::West;
            }
        }else{
            if (position > NORTH_EAST_CORNER){
                stop = std::max(goal, NORTH_EAST_CORNER);
                direction = MapDirection::East;
            }else if (position > SOUTH_EAST_CORNER){
                stop = std::max(goal, SOUTH_EAST_CORNER);
                direction = MapDirection::South;
            }else{
                direction = MapDirection::West;
            }
        }
        ret.push_back(RingLeg{direction, std::abs(stop - position), has_wall(track_tile(stop), direction)});
        position = stop;
    }
    return ret;
}

RingTile far_end_of_ring(const RingTile& door){
    const int BEFORE_DOOR = 2;
    return door == RING_NORTH_DOOR
        ? RingTile{RING_SOUTH_DOOR.x + BEFORE_DOOR, RING_SOUTH_DOOR.y}
        : RingTile{RING_NORTH_DOOR.x + BEFORE_DOOR, RING_NORTH_DOOR.y};
}

RingRoute plan_ring_route(const RingTile& start, std::vector<RingTarget> targets){
    if (start.y == RING_NORTH_DOOR.y){
        std::reverse(targets.begin(), targets.end());
    }
    RingRoute ret;
    RingTile at = start;
    for (const RingTarget& target : targets){
        const RingTile tile = ring_tile_of(target);
        ret.stops.push_back(RingStop{tile, plan_ring_legs(at, tile), ring_walls_at(tile)});
        at = tile;
    }
    const int position = track_position(at);
    const int to_south = position - track_position(RING_SOUTH_DOOR);
    const int to_north = track_position(RING_NORTH_DOOR) - position;
    ret.return_door = to_north < to_south ? RING_NORTH_DOOR : RING_SOUTH_DOOR;
    ret.return_legs = plan_ring_legs(at, ret.return_door);
    return ret;
}


Milliseconds RunTiming::run(MapDirection direction, int tiles) const{
    const int per_tile = is_across(direction) ? across_ms : up_down_ms;
    return Milliseconds((start_ms + tiles * per_tile) * percent / 100);
}
std::vector<TimedRun> time_ring_legs(
    const std::vector<RingLeg>& legs, const RingTile& destination, const RunTiming& timing
){
    std::vector<TimedRun> ret;
    for (size_t c = 0; c < legs.size(); c++){
        const RingLeg& leg = legs[c];
        //  The south-east corner has no wall below the track, but there is one 2 squares further.
        //  Run on to that one: it is better to know where the player is.
        bool to_wall = leg.to_wall;
        if (leg.direction == MapDirection::South){
            to_wall |= c + 1 < legs.size()
                ? legs[c + 1].direction == MapDirection::West
                : destination.y >= RING_SOUTH_DOOR.y;
        }
        Milliseconds hold = timing.run(leg.direction, leg.tiles);
        if (to_wall){
            hold += RUN_TO_WALL_MARGIN;
        }
        ret.push_back(TimedRun{leg.direction, hold});
    }
    return ret;
}


MapDirection default_wall(MapDirection along, const std::vector<MapDirection>& walls){
    if (is_across(along) && contains(walls, MapDirection::North)){
        return MapDirection::North;
    }
    for (MapDirection wall : walls){
        if (wall != MapDirection::South){
            return wall;
        }
    }
    return is_across(along) ? MapDirection::North : MapDirection::East;
}
MapDirection wall_of_sparkle(
    MapDirection along, const std::vector<MapDirection>& walls, const SparkleOffset& offset
){
    if (is_across(along) && offset.dy < 0 && contains(walls, MapDirection::North)){
        return MapDirection::North;
    }
    if (offset.dx > 0 && contains(walls, MapDirection::East)){
        return MapDirection::East;
    }
    if (offset.dx < 0 && contains(walls, MapDirection::West)){
        return MapDirection::West;
    }
    return default_wall(along, walls);
}
std::optional<MapDirection> step_to_sparkle(MapDirection facing, const SparkleOffset& offset){
    if (is_across(facing)){
        if (offset.dy == 0){
            return std::nullopt;
        }
        return offset.dy < 0 ? MapDirection::North : MapDirection::South;
    }
    if (offset.dx == 0){
        return std::nullopt;
    }
    return offset.dx < 0 ? MapDirection::West : MapDirection::East;
}
Milliseconds time_to_sparkle(MapDirection facing, const SparkleOffset& offset){
    const bool up_down = is_across(facing);
    const double distance = up_down
        ? std::abs(offset.dy_part) / SCREEN_TILE_HEIGHT
        : std::abs(offset.dx_part) / SCREEN_TILE_WIDTH;
    const int tiles = std::clamp((int)std::lround(distance), 1, MAX_SCREEN_TILES);
    return Milliseconds(SCREEN_START_MS + tiles * (up_down ? SCREEN_TILE_UP_DOWN_MS : SCREEN_TILE_ACROSS_MS));
}


}
}
}
