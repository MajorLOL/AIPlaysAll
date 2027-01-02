/*  Sinnoh Story Generator: the puzzles of Platinum that are no scripts
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  Where Platinum's gyms and other rooms with native code differ from those of
 *  Diamond (World_Natives.cpp).
 *
 */

#include "World.h"
#include "Decomp_Platinum.h"
#include "ScriptTable.h"
#include "Tiles.h"

#include <algorithm>
#include <cstdint>
#include <iterator>
#include <string>

namespace PokemonAutomation{
namespace SinnohStoryGen{


//  Eterna: a clock of flowers. The player walks over its rim and its two hands,
//  and each trainer who is beaten turns them. Where the rim and a hand do not
//  touch he jumps. One row of tiles each, bit 0 in the west, set: flowers.
enum EternaClock : int{
    ETERNA_X = 5,
    ETERNA_Z = 7,
    ETERNA_TILES = 13,
    ETERNA_STATES = 5,
    ETERNA_FOUNTAIN_Z = 19,     //  Water across the whole room, at both sides at first
    ETERNA_FOUNTAIN_LEFT = 4,
    ETERNA_FOUNTAIN_RIGHT = 18,
    ETERNA_WIDTH = 21,
};
const uint16_t ETERNA_FLOWERS[ETERNA_STATES][ETERNA_TILES] = {
    {0x1FFF, 0x1FFF, 0x1FFF, 0x1FFF, 0x1FFF, 0x1FFF, 0x1FFF, 0x1FFF, 0x1FFF, 0x1FFF, 0x1FFF, 0x1FFF, 0x0C06},
    {0x0FFF, 0x1FFF, 0x1FFF, 0x0FFF, 0x0FFF, 0x0FBF, 0x001F, 0x0FBF, 0x0FBF, 0x0FBF, 0x1FBF, 0x1FBF, 0x0C06},
    {0x0FFE, 0x1FFF, 0x1FFF, 0x0FFE, 0x0FFE, 0x0FBE, 0x0000, 0x0FBE, 0x0FFE, 0x0FFE, 0x1FFF, 0x1FFF, 0x0C06},
    {0x0C06, 0x1FBF, 0x1FBF, 0x0FBE, 0x0FBE, 0x0FBE, 0x0F00, 0x0FBE, 0x0FFE, 0x0FFE, 0x1FFF, 0x1FFF, 0x0C06},
    {0x0C06, 0x1FBF, 0x1FBF, 0x0FBE, 0x0FBE, 0x0FBE, 0x0F1E, 0x0FBE, 0x0FBE, 0x0FBE, 0x1FBF, 0x1FBF, 0x0C06},
};
struct ClockJump{
    int x, z;
    bool north_south;
};
const ClockJump ETERNA_JUMPS[ETERNA_STATES] = {
    {-1, -1, false}, {11, 18, true}, {6, 13, false}, {11, 8, true}, {11, 8, true},
};


//  Veilstone: punching bags that swing away when the player walks into them, on
//  to the end of their rail. One that hits a stack of tires knocks it over.
enum BagRail : int{
    RAIL_Z = 7,
    BAG_COUNT = 9,
    TIRE_COUNT = 11,
};
struct RoomTile{
    int x, z;
};
const RoomTile BAGS[BAG_COUNT] = {
    {3, 10}, {4, 22}, {8, 7}, {8, 20}, {15, 26}, {16, 10}, {20, 17}, {21, 24}, {23, 11},
};
const RoomTile TIRES[TIRE_COUNT] = {
    {3, 21}, {8, 10}, {8, 12}, {8, 14}, {12, 7}, {12, 10}, {19, 10}, {20, 11}, {20, 26}, {22, 7}, {23, 28},
};
//  From row 7 on, where a bag can hang: bit 0 in the west.
const uint32_t BAG_RAILS[] = {
    0x3FFF00, 0x000000, 0x000000, 0x07FE08, 0x800008, 0x9000F8, 0x900018, 0x9000F8, 0x900010, 0xB00010,
    0xB001F8, 0xA00118, 0xA00118, 0xA001F8, 0xA00010, 0xA00010, 0xA00000, 0xA00000, 0x800000, 0x8F8000, 0x800000,
};
//  One stops here also when the rail goes on.
const RoomTile BAG_STOPS[] = {{11, 7}, {13, 10}, {16, 10}, {21, 20}};
//  And does not go this way from here.
struct BagWall{
    int x, z;
    bool west, east;
};
const BagWall BAG_WALLS[] = {{3, 12, true, true}, {3, 13, true, true}, {4, 12, true, false}, {20, 16, true, true}, {20, 17, true, true}};

bool on_rail(int x, int z){
    return z >= RAIL_Z && z < RAIL_Z + static_cast<int>(std::size(BAG_RAILS)) && x >= 0 && x < 32 && ((BAG_RAILS[z - RAIL_Z] >> x) & 1) != 0;
}
//  The stack that stands there, or -1.
int tires_at(uint32_t tires, int x, int z){
    for (int i = 0; i < TIRE_COUNT; i++){
        if (((tires >> i) & 1) != 0 && TIRES[i].x == x && TIRES[i].z == z){
            return i;
        }
    }
    return -1;
}
//  Can a bag that hangs here not go on?
bool bag_ends(uint32_t tires, int x, int z, Dir dir){
    for (const BagWall& wall : BAG_WALLS){
        if (wall.x == x && wall.z == z && ((dir == Dir::West && wall.west) || (dir == Dir::East && wall.east))){
            return true;
        }
    }
    const int next_x = x + DIR_DX[static_cast<int>(dir)];
    const int next_z = z + DIR_DZ[static_cast<int>(dir)];
    return !on_rail(next_x, next_z) || tires_at(tires, next_x, next_z) >= 0;
}
const int ROOM_WIDTH = 32;


uint32_t World::bag_room(const BagRoom& room) const{
    const auto found = m_bag_numbers.find(room);
    if (found != m_bag_numbers.end()){
        return found->second;
    }
    const uint32_t number = static_cast<uint32_t>(m_bag_rooms.size());
    m_bag_rooms.emplace_back(room);
    m_bag_numbers.emplace(room, number);
    return number;
}

//  The player walks into a bag: it goes, he stays.
bool World::platinum_push(const Place& from, Dir dir, Place& to) const{
    if (m_puzzle != Puzzle::Bags){
        return false;
    }
    const int d = static_cast<int>(dir);
    int x = from.x + DIR_DX[d];
    int z = from.z + DIR_DZ[d];
    BagRoom room = m_bag_rooms.at(from.parts);
    const auto bag = std::find(room.bags.begin(), room.bags.end(), z * ROOM_WIDTH + x);
    if (bag == room.bags.end() || bag_ends(room.tires, x, z, dir)){
        return false;
    }
    bool stop = false;
    while (!stop){
        x += DIR_DX[d];
        z += DIR_DZ[d];
        stop = bag_ends(room.tires, x, z, dir);
        for (const RoomTile& tile : BAG_STOPS){
            stop = stop || (tile.x == x && tile.z == z);
        }
    }
    *bag = z * ROOM_WIDTH + x;
    const int hit = tires_at(room.tires, x + DIR_DX[d], z + DIR_DZ[d]);
    if (hit >= 0){
        room.tires &= ~(1u << hit);
    }
    to = from;
    to.parts = bag_room(room);
    return true;
}


int World::eterna_clock() const{
    const int state = var(m_decomp->platinum()->constant("VAR_ETERNA_GYM_FLOWER_CLOCK_STATE"));
    if (state < 0 || state >= ETERNA_STATES){
        throw WorldError(where() + ": the clock of the gym stands at " + std::to_string(state));
    }
    return state;
}

bool World::platinum_block(const Place& from, int x, int z) const{
    switch (m_puzzle){
    case Puzzle::Eterna:{
        const int state = eterna_clock();
        if (x >= ETERNA_X && z >= ETERNA_Z && x < ETERNA_X + ETERNA_TILES && z < ETERNA_Z + ETERNA_TILES){
            if (((ETERNA_FLOWERS[state][z - ETERNA_Z] >> (x - ETERNA_X)) & 1) != 0){
                return true;
            }
        }
        if (z != ETERNA_FOUNTAIN_Z){
            return false;
        }
        return (state < 3 && x >= 1 && x <= ETERNA_FOUNTAIN_LEFT) || (state < 2 && x >= ETERNA_FOUNTAIN_RIGHT && x <= ETERNA_WIDTH);
    }
    case Puzzle::Bags:{
        const BagRoom& room = m_bag_rooms.at(from.parts);
        return tires_at(room.tires, x, z) >= 0 || std::find(room.bags.begin(), room.bags.end(), z * ROOM_WIDTH + x) != room.bags.end();
    }
    case Puzzle::Distortion:
        return distortion_wall(x, z);
    default:
        return false;
    }
}

//  How far the player jumps when he walks onto this tile.
int World::platinum_jump(int x, int z, Dir dir) const{
    if (m_puzzle != Puzzle::Eterna){
        return 0;
    }
    const ClockJump& jump = ETERNA_JUMPS[eterna_clock()];
    const bool north_south = dir == Dir::North || dir == Dir::South;
    return jump.x == x && jump.z == z && jump.north_south == north_south ? 2 : 0;
}


//  Snowpoint: ice with slopes. Down a slope the player gets faster, up it
//  slower, and with no speed left he slides back a tile. With some speed he goes
//  through a snowball. He can only turn where he stands still.
enum Snow : int{
    SNOW_GFX_BALL = 0x76,
    SNOW_FASTEST = 3,
    SNOW_WALL = 20 * 4096,          //  A step that is too high
    SNOW_LEVEL = 256,               //  Less than this is flat
    SNOW_TILES = 200,
};

void World::platinum_room(){
    if (map().name == "SNOWPOINT_CITY_GYM"){
        m_puzzle = Puzzle::Snow;
    }
}

int32_t World::slope(const Place& at, Dir dir) const{
    const Matrix& matrix = m_decomp->matrix(m_matrix);
    const LandData& land = m_decomp->land(matrix.land_at(at.x / CELL_TILES, at.z / CELL_TILES));
    const int32_t x = ((at.x % CELL_TILES) * 16 + 8 - 256) * 4096;
    const int32_t z = ((at.z % CELL_TILES) * 16 + 8 - 256) * 4096;
    int32_t here;
    int32_t next;
    if (
        !land.height_at(at.y, x, z, here) ||
        !land.height_at(at.y, x + DIR_DX[static_cast<int>(dir)] * 4 * 4096, z + DIR_DZ[static_cast<int>(dir)] * 4 * 4096, next)
    ){
        return 0;
    }
    return std::abs(next - here) < SNOW_LEVEL ? 0 : next - here;
}

bool World::snow_gone(const ObjectSpot& spot, uint32_t parts) const{
    if (spot.gfx != SNOW_GFX_BALL || spot.index < 0){
        return false;
    }
    return ((parts >> m_objects[static_cast<size_t>(spot.index)].event.id) & 1) != 0;
}

std::vector<Place> World::snow_slide(const Plan& plan, Place at, Dir dir) const{
    std::vector<Place> ret;
    int speed = 0;
    while (true){
        ret.emplace_back(at);
        if (ret.size() > SNOW_TILES){
            throw WorldError(where() + ": the slide over the ice never ends");
        }
        if (behaviour(at.x, at.z) != Tiles::ICE){
            return ret;
        }
        const int32_t up = slope(at, dir);
        Place next = at;
        next.x += DIR_DX[static_cast<int>(dir)];
        next.z += DIR_DZ[static_cast<int>(dir)];
        height(next.x, next.z, at.y, next.y);
        bool stop =
            blocked_tile(next.x, next.z) || Tiles::blocks(behaviour(next.x, next.z), opposite(dir)) ||
            std::abs(next.y - at.y) >= SNOW_WALL;
        const auto range = plan.objects.equal_range({next.x, next.z});
        for (auto iter = range.first; iter != range.second; ++iter){
            const ObjectSpot& spot = iter->second;
            if (snow_gone(spot, at.parts)){
                continue;
            }
            if (speed > 0 && spot.gfx == SNOW_GFX_BALL && spot.index >= 0){
                at.parts |= 1u << m_objects[static_cast<size_t>(spot.index)].event.id;
                ret.back().parts = at.parts;
                next.parts = at.parts;
                continue;
            }
            stop = true;
        }
        if (stop && up <= 0){
            return ret;
        }
        if (stop || (up > 0 && speed == 0)){
            //  Back down.
            Place back = at;
            back.x -= DIR_DX[static_cast<int>(dir)];
            back.z -= DIR_DZ[static_cast<int>(dir)];
            height(back.x, back.z, at.y, back.y);
            if (!blocked_tile(back.x, back.z) && plan.objects.count({back.x, back.z}) == 0){
                ret.emplace_back(back);
            }
            return ret;
        }
        speed = std::min(speed + (up > 0 ? -1 : up < 0 ? 1 : 0), static_cast<int>(SNOW_FASTEST));
        at = next;
    }
}

//  In a real step.
void World::slide_on_snow(const std::vector<Place>& slide){
    const size_t number = m_happenings.size();
    happened(Happening::Walk, 0, 0, 1);
    for (size_t i = 0; i < slide.size(); i++){
        followers_to(m_place);
        m_place = slide[i];
        for (auto iter = m_objects.begin(); iter != m_objects.end();){
            const bool broken = iter->event.gfx == SNOW_GFX_BALL && ((m_place.parts >> iter->event.id) & 1) != 0;
            iter = broken ? m_objects.erase(iter) : std::next(iter);
        }
        m_happenings[number].count++;
        m_happenings[number].x = m_place.x;
        m_happenings[number].z = m_place.z;
        if (after_step() && i + 1 < slide.size()){
            throw WorldError(where() + ": something happens in the middle of a slide over the ice; that is not modelled");
        }
    }
}


//  The commands of these rooms. False: not one of them.
bool World::command_platinum_room(const Instruction& instruction){
    switch (instruction.opcode){
    case PtOp::GetOverworldWeather:
        //  Only Route 213 asks, for the sound of the rain.
        set_var(static_cast<int>(instruction.args[0]), 0);
        return true;
    case PtOp::InitPersistedMapFeaturesForEternaGym:
        m_puzzle = Puzzle::Eterna;
        m_place.parts = 0;
        return true;
    case PtOp::AdvanceEternaGymClock:
        set_var(m_decomp->platinum()->constant("VAR_ETERNA_GYM_FLOWER_CLOCK_STATE"), std::min(eterna_clock() + 1, ETERNA_STATES - 1));
        return true;
    case Op::InitPersistedMapFeaturesForVeilstoneGym:{
        BagRoom room;
        for (size_t i = 0; i < room.bags.size(); i++){
            room.bags[i] = BAGS[i].z * ROOM_WIDTH + BAGS[i].x;
        }
        room.tires = (1u << TIRE_COUNT) - 1;
        m_puzzle = Puzzle::Bags;
        m_place.parts = bag_room(room);
        return true;
    }
    case Op::InitPersistedMapFeaturesForHearthomeGym:
        //  Drawn again each time the player comes in.
        m_puzzle = Puzzle::Doors;
        m_place.parts = 0;
        return true;
    default:
        return command_distortion(instruction);
    }
}


}
}
