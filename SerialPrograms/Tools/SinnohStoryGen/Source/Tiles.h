/*  Sinnoh Story Generator: what the tiles do
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  The behaviour of a tile is the low byte of its two; the names are those of
 *  pret/pokeplatinum.
 *
 */

#ifndef PokemonAutomation_SinnohStoryGen_Tiles_H
#define PokemonAutomation_SinnohStoryGen_Tiles_H

#include "Decomp.h"

namespace PokemonAutomation{
namespace SinnohStoryGen{
namespace Tiles{


enum : int{
    TALL_GRASS = 0x02,
    VERY_TALL_GRASS = 0x03,
    WATERFALL = 0x13,
    ICE = 0x20,
    ROCK_CLIMB_NS = 0x4B,
    ROCK_CLIMB_EW = 0x4C,
    PASTORIA_HIGH = 0x56,
    PASTORIA_MIDDLE = 0x57,
    PASTORIA_LOW = 0x58,
    DYNAMIC_HEIGHT = 0x59,
    STAIRS_EAST = 0x5E,
    STAIRS_WEST = 0x5F,
    WARP_PANEL = 0x67,
    DOOR = 0x69,
    ESCALATOR_FLIP = 0x6A,
    ESCALATOR = 0x6B,
    BRIDGE_START = 0x70,
    TABLE = 0x80,
    PC = 0x83,
    BIKE_RAMP_EAST = 0xD7,
    BIKE_RAMP_WEST = 0xD8,
    BIKE_SLOPE_TOP = 0xD9,
    BIKE_SLOPE_BOTTOM = 0xDA,
    BIKE_PARKING = 0xDB,
};

inline bool is_grass(int tile){ return tile == TALL_GRASS || tile == VERY_TALL_GRASS || tile == 0xA6 || tile == 0xA7; }
//  0xA4 to 0xA7: mud, deep mud, and both with grass
inline bool is_mud(int tile){ return tile >= 0xA4 && tile <= 0xA7; }
inline bool is_surfable(int tile){
    switch (tile){
    case 0x10: case 0x11: case 0x12: case 0x13: case 0x14: case 0x15: case 0x19: case 0x22: case 0x2A:
    case 0x50: case 0x51: case 0x52: case 0x53: case 0x73: case 0x78: case 0x7C:
        return true;
    default:
        return false;
    }
}
inline bool has_encounters(int tile){
    switch (tile){
    case 0x02: case 0x03: case 0x05: case 0x06: case 0x08: case 0x0B: case 0x10: case 0x11: case 0x12: case 0x15:
    case 0x22: case 0x24: case 0x25: case 0x2A: case 0x72: case 0x77: case 0x7B: case 0xA6: case 0xA7:
        return true;
    default:
        return false;
    }
}
//  Not the start of one.
inline bool is_bridge(int tile){ return tile >= 0x71 && tile <= 0x7D; }
inline bool is_bike_bridge_ns(int tile){ return tile >= 0x76 && tile <= 0x79; }
inline bool is_bike_bridge_ew(int tile){ return tile >= 0x7A && tile <= 0x7D; }

inline bool blocks(int tile, Dir dir){
    switch (dir){
    case Dir::East:  return tile == 0x30 || tile == 0x34 || tile == 0x36 || tile == 0x4A;
    case Dir::West:  return tile == 0x31 || tile == 0x35 || tile == 0x37 || tile == 0x4A;
    case Dir::North: return tile == 0x32 || tile == 0x34 || tile == 0x35 || tile == 0x49;
    case Dir::South: return tile == 0x33 || tile == 0x36 || tile == 0x37 || tile == 0x49;
    }
    return false;
}
//  How many tiles a jump over this tile goes, 0 when there is none.
inline int jump_length(int tile, Dir dir){
    switch (dir){
    case Dir::East:  return tile == 0x38 ? 2 : tile == 0x5D ? 3 : 0;
    case Dir::West:  return tile == 0x39 ? 2 : tile == 0x5C ? 3 : 0;
    case Dir::North: return tile == 0x3A ? 2 : tile == 0x5A ? 3 : 0;
    case Dir::South: return tile == 0x3B ? 2 : tile == 0x5B ? 3 : 0;
    }
    return 0;
}
//  Leads away as soon as the player steps on it.
inline bool warps_on_step(int tile){
    return tile == 0x64 || tile == 0x6E || tile == WARP_PANEL || tile == ESCALATOR || tile == ESCALATOR_FLIP;
}
//  Leads away when the player walks on from it, against the wall.
inline bool warps_towards(int tile, Dir dir){
    switch (dir){
    case Dir::East:  return tile == 0x62 || tile == 0x6C || tile == STAIRS_EAST;
    case Dir::West:  return tile == 0x63 || tile == 0x6D || tile == STAIRS_WEST;
    case Dir::South: return tile == 0x65 || tile == 0x6F;
    case Dir::North: return false;
    }
    return false;
}
inline bool is_rock_climb(int tile, Dir dir){
    return dir == Dir::North || dir == Dir::South ? tile == ROCK_CLIMB_NS : tile == ROCK_CLIMB_EW;
}


}
}
}
#endif
