/*  Sinnoh Story Generator: the puzzles that are no scripts
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  The gyms with water, walls, lifts and gears, and the lifts of the League,
 *  are native code in the game. Here they are the "parts" of a Place, so the
 *  search for a way solves them by itself.
 *
 */

#include "World.h"
#include "ScriptTable.h"
#include "Tiles.h"

#include <algorithm>
#include <iterator>
#include <map>
#include <string>

namespace PokemonAutomation{
namespace SinnohStoryGen{


const int DX[] = {0, 0, -1, 1};
const int DZ[] = {-1, 1, 0, 0};


//  Pastoria: the floor floats on water at three levels; each button sets one.
//  The parts are the level: 0 low, 1 middle, 2 high.
enum PastoriaWater : int32_t{
    PASTORIA_LEVEL = 2 * 65536,
    PASTORIA_X = 1,
    PASTORIA_Z = 2,
    PASTORIA_WIDTH = 25,
    PASTORIA_LENGTH = 38,
};
//  The scripts of the buttons: 2 blue, 3 green, 4 orange.
int pastoria_level(int script){
    switch (script){
    case 2: return 2;
    case 3: return 1;
    case 4: return 0;
    default: return -1;
    }
}


//  Hearthome: one lift, up (1) or down (0); it goes as soon as the player stands on it.
enum HearthomeLift : int32_t{
    HEARTHOME_FLOOR = 10 * 65536,
    HEARTHOME_X = 8,
    HEARTHOME_Z = 13,
    HEARTHOME_WIDTH = 3,
    HEARTHOME_LENGTH = 2,
};
//  Never set by a script: the lift then waits below when the player comes in there.
const int FLAG_HEARTHOME_LIFT_DOWN = 0x98D;


//  Veilstone: walls that slide one way or the other. Bit = the second place.
struct SlidingWall{
    int z;
    struct{ int x, width; } blocks[2][2];
};
const SlidingWall VEILSTONE_WALLS[] = {
    { 9, {{{ 9, 2}, {12, 1}}, {{10, 2}, {13, 1}}}},
    {10, {{{ 3, 1}, { 5, 2}}, {{ 4, 1}, { 6, 2}}}},
    {10, {{{11, 1}, {13, 2}}, {{12, 1}, {14, 2}}}},
    {10, {{{18, 1}, {20, 1}}, {{19, 1}, {21, 1}}}},
    {12, {{{ 4, 1}, { 0, 0}}, {{ 5, 4}, { 0, 0}}}},
    {13, {{{16, 4}, { 0, 0}}, {{20, 1}, { 0, 0}}}},
    {14, {{{19, 4}, { 0, 0}}, {{22, 1}, { 0, 0}}}},
    {16, {{{ 4, 2}, { 7, 1}}, {{ 7, 2}, {10, 1}}}},
    {16, {{{16, 2}, {19, 1}}, {{17, 2}, {20, 1}}}},
    {18, {{{ 4, 1}, { 0, 0}}, {{ 5, 4}, { 0, 0}}}},
    {19, {{{19, 4}, { 0, 0}}, {{22, 1}, { 0, 0}}}},
    {20, {{{ 3, 4}, { 0, 0}}, {{ 8, 4}, { 0, 0}}}},
};
const uint32_t VEILSTONE_START = 0xA9C;     //  Walls 2, 3, 4, 7, 9 and 11
//  Where the player pushes: eastward when the wall is at its first place,
//  westward at its second.
struct WallPush{
    int x, z;
    bool second;
    int wall;
};
const WallPush VEILSTONE_PUSHES[] = {
    {12, 20, true, 11}, {2, 20, false, 11}, {18, 19, false, 10}, {9, 18, true, 9}, {21, 16, true, 8},
    {15, 16, false, 8}, {11, 16, true, 7}, {18, 14, false, 6}, {15, 13, false, 5}, {9, 12, true, 4},
    {22, 10, true, 3}, {16, 10, true, 2}, {2, 10, false, 1}, {8, 9, false, 0},
};


//  Canalave: lifts that go up and down, and floors that slide, each between two
//  places. One goes as soon as the player stands on it. Bit = the second place.
//  The walls of the four floors are not on the map: one row of tiles each, bit 0
//  in the west.
enum CanalaveFloor : int32_t{
    CANALAVE_FLOOR = 10 * 65536,
    CANALAVE_TILES = 32,
};
struct Platform{
    int x, y, z;
    int x2, y2, z2;
};
const Platform CANALAVE_PLATFORMS[] = {
    {16,  0,  9, 16, 30,  9},
    {11,  0, 13, 11, 10, 13},
    {15,  0, 13, 15, 10, 13},
    {19,  0, 13, 19, 10, 13},
    {24,  0, 13, 24, 10, 13},
    {21,  0, 22, 21, 10, 22},
    {25,  0,  9, 25, 10,  9},
    {25,  0, 22, 25, 10, 22},
    {29,  0, 22, 29, 10, 22},
    { 5, 10, 26,  5, 20, 26},
    {11, 10, 22, 18, 10, 22},
    {29, 10,  9, 29, 20,  9},
    {10, 20,  4, 14, 20,  4},
    {19, 20,  4, 22, 20,  4},
    { 7, 20, 12, 22, 20, 12},
    { 9, 20, 26, 21, 20, 26},
    { 2, 20, 19,  2, 20, 22},
    {26, 20, 16, 26, 20, 22},
    {29, 20, 16, 29, 20, 22},
    { 7,  0,  9,  7, 30,  9},
    {19, 30,  4, 26, 30,  4},
    { 5, 30, 26, 26, 30, 26},
    {29, 30,  7, 29, 30, 23},
    { 2, 30, 12,  2, 30, 23},
};
const uint32_t CANALAVE_START = 0xAD0DC0;
const uint32_t CANALAVE_WALLS[4][CANALAVE_TILES] = {
    {
        0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF,
        0xF800023F, 0xF800023F, 0xF800023F, 0xFFFFFE3F, 0xF802003F, 0xF802003F, 0xF802003F, 0xF802003F,
        0xF800003F, 0xF800003F, 0xF80FFE3F, 0xF808003F, 0xF8F8003F, 0x8888003F, 0x8888003F, 0x8888003F,
        0x8F88003F, 0x800C403F, 0x8008003F, 0x8008003F, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF,
    },
    {
        0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0x8040023F, 0x8040023F, 0x8040023F, 0x8F4FE23F, 0x8848223F,
        0x884BA3FF, 0x884BA3FF, 0x884BA3FF, 0xFFFFE23F, 0x804223FF, 0x804223FF, 0x804223FF, 0x804FFFFF,
        0x9FCFFFFF, 0x880FFFFF, 0x880FFFFF, 0x880FFFFF, 0x88FFFC01, 0x888FFC01, 0x8883F0F9, 0x888FFC81,
        0xFFFFFC81, 0xFFFFFC81, 0xFFFFFC81, 0xFFFFFC81, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF,
    },
    {
        0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0x80FCFE09, 0x80303809, 0x80FCFE09, 0x80F03E09, 0xFBF03FC9,
        0x8AF3BFC9, 0x8AF3BFC9, 0x8AF3BFC9, 0x8AFFFFCF, 0x8A3FFF01, 0x8AFFFFC1, 0x8AFFFFC1, 0xDBFFFFC1,
        0xDBFFFFC1, 0xFFFFFFC1, 0xFFFFFFFB, 0xFFFFFFFB, 0xFFFFFFFF, 0xFFFFFFFF, 0xDBFFFFFB, 0xDBFFFFFB,
        0x817FFF01, 0x817FFF01, 0x811FFC01, 0x817FFF01, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF,
    },
    {
        0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0x8FFEFFFF, 0x83F07FFF, 0x8FFC7FFF, 0xDFF83FFF, 0xDFF83FFF,
        0xFFF83E01, 0xFFF83E01, 0xFFF83E01, 0xFFFFFFFB, 0xFFFFFFFB, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF,
        0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xDFFFFFFB,
        0xDFFFFFFB, 0x8FFFFFF1, 0x83FFFFC1, 0x8FFFFFF1, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF,
    },
};


//  Sunyshore: gears with bridges on them. A button turns them all by a quarter;
//  the parts are the quarters. In each quarter, some bridges are away.
struct GearGap{
    int x, z, width, length;
};
struct GearRoom{
    uint64_t gaps[4];
    GearGap places[40];
};
const GearRoom SUNYSHORE_ROOMS[] = {
    {
        {0xC36ull, 0x663ull, 0x3C9ull, 0x99Cull},
        {
            {1, 8, 2, 1}, {3, 6, 1, 2}, {4, 8, 2, 1}, {3, 9, 1, 2},
            {6, 8, 2, 1}, {8, 6, 1, 2}, {9, 8, 2, 1}, {8, 9, 1, 2},
            {11, 8, 2, 1}, {13, 6, 1, 2}, {14, 8, 2, 1}, {13, 9, 1, 2},
        },
    },
    {
        {0x9FB6ull, 0x7873ull, 0x237E9ull, 0x12CDCull},
        {
            {4, 8, 2, 1}, {6, 6, 1, 2}, {7, 8, 2, 1}, {6, 9, 1, 2},
            {9, 8, 2, 1}, {11, 6, 1, 2}, {12, 8, 2, 1}, {11, 9, 1, 2},
            {15, 6, 1, 5}, {2, 11, 1, 5}, {4, 13, 2, 1}, {6, 11, 1, 2},
            {7, 13, 2, 1}, {6, 14, 1, 2}, {9, 13, 2, 1}, {11, 11, 1, 2},
            {12, 13, 2, 1}, {11, 14, 1, 2},
        },
    },
    {
        {0xC0B222C8C4ull, 0xC64519492ull, 0x924A892231ull, 0x211D047168ull},
        {
            {4, 8, 2, 1}, {6, 6, 1, 2}, {7, 8, 2, 1}, {6, 9, 1, 2},
            {9, 8, 2, 1}, {11, 6, 1, 2}, {12, 8, 2, 1}, {11, 9, 1, 2},
            {14, 8, 2, 1}, {16, 6, 1, 2}, {17, 8, 2, 1}, {16, 9, 1, 2},
            {2, 11, 1, 5}, {4, 13, 2, 1}, {6, 11, 1, 2}, {7, 13, 2, 1},
            {6, 14, 1, 2}, {9, 13, 2, 1}, {11, 11, 1, 2}, {12, 13, 2, 1},
            {11, 14, 1, 2}, {14, 13, 2, 1}, {16, 11, 1, 2}, {17, 13, 2, 1},
            {16, 14, 1, 2}, {20, 11, 1, 5}, {2, 16, 1, 5}, {4, 18, 2, 1},
            {6, 16, 1, 2}, {7, 18, 2, 1}, {6, 19, 1, 2}, {9, 18, 2, 1},
            {11, 16, 1, 2}, {12, 18, 2, 1}, {11, 19, 1, 2}, {14, 18, 2, 1},
            {16, 16, 1, 2}, {17, 18, 2, 1}, {16, 19, 1, 2}, {20, 16, 1, 5},
        },
    },
};
//  By which door the player comes in: through the front one they stand at 0.
const int SUNYSHORE_FRONT_Z[] = {14, 21, 25};
const uint32_t SUNYSHORE_START[] = {2, 1, 0};
//  What a button does, by the room and its script: 0 a quarter on, 1 a quarter
//  back, 2 half around.
int sunyshore_button(int room, int script){
    switch (script){
    case 2: return 0;
    case 3: return room == 1 ? 1 : 2;
    default: return -1;
    }
}
uint32_t sunyshore_turn(uint32_t parts, int button){
    const uint32_t QUARTERS[] = {1, 3, 2};
    return (parts + QUARTERS[button]) % 4;
}


namespace{

//  The lifts of the Pokemon League (platform_lift.c): 3x2 tiles that go up once,
//  when the player stands in the middle; from below only.
struct PlatformLift{
    const char* map;
    int x;
    int z;
    int32_t top;        //  In tiles
    int bottom_warp_z;  //  Who comes in here finds the lift below
};
const PlatformLift LIFTS[] = {
    {"POKEMON_LEAGUE_ELEVATOR_TO_AARON_ROOM", 3, 11, 10, 15},
    {"POKEMON_LEAGUE_ELEVATOR_TO_BERTHA_ROOM", 3, 11, 5, 15},
    {"POKEMON_LEAGUE_ELEVATOR_TO_FLINT_ROOM", 3, 11, 5, 15},
    {"POKEMON_LEAGUE_ELEVATOR_TO_LUCIAN_ROOM", 3, 11, 5, 15},
    {"POKEMON_LEAGUE_ELEVATOR_TO_CHAMPION_ROOM", 3, 19, 5, 23},
    {"POKEMON_LEAGUE_CHAMPION_ROOM", 7, 8, 15, 18},
};
const int LIFT_WIDTH = 3;
const int LIFT_LENGTH = 2;

}


bool World::parts_height(int x, int z, uint32_t parts, int32_t& y) const{
    switch (m_puzzle){
    case Puzzle::Lift:{
        const PlatformLift& lift = LIFTS[m_puzzle_room];
        if (x < lift.x || z < lift.z || x >= lift.x + LIFT_WIDTH || z >= lift.z + LIFT_LENGTH){
            return false;
        }
        y = static_cast<int32_t>(parts) * lift.top * 65536;
        return true;
    }
    case Puzzle::Pastoria:
        if (x < PASTORIA_X || z < PASTORIA_Z || x >= PASTORIA_X + PASTORIA_WIDTH || z >= PASTORIA_Z + PASTORIA_LENGTH){
            return false;
        }
        y = static_cast<int32_t>(parts) * PASTORIA_LEVEL;
        return true;
    case Puzzle::Hearthome:
        if (x < HEARTHOME_X || z < HEARTHOME_Z || x >= HEARTHOME_X + HEARTHOME_WIDTH || z >= HEARTHOME_Z + HEARTHOME_LENGTH){
            return false;
        }
        y = static_cast<int32_t>(parts) * HEARTHOME_FLOOR;
        return true;
    default:
        return false;
    }
}

bool World::parts_floor(int x, int z, int32_t y) const{
    if (x < 0 || z < 0 || x >= CANALAVE_TILES || z >= CANALAVE_TILES){
        return false;
    }
    int floor = std::clamp(y / CANALAVE_FLOOR, 0, 3);
    return ((CANALAVE_WALLS[floor][z] >> x) & 1) == 0;
}

bool World::parts_block(const Place& from, int x, int z) const{
    switch (m_puzzle){
    case Puzzle::Pastoria:{
        int tile = behaviour(x, z);
        return
            (tile == Tiles::PASTORIA_HIGH && from.y != 0) ||
            (tile == Tiles::PASTORIA_MIDDLE && from.y != PASTORIA_LEVEL) ||
            (tile == Tiles::PASTORIA_LOW && from.y != 2 * PASTORIA_LEVEL);
    }
    case Puzzle::Veilstone:{
        uint32_t bit = from.parts;
        for (const SlidingWall& wall : VEILSTONE_WALLS){
            if (wall.z == z){
                for (const auto& block : wall.blocks[bit & 1]){
                    if (x >= block.x && x < block.x + block.width){
                        return true;
                    }
                }
            }
            bit >>= 1;
        }
        return false;
    }
    case Puzzle::Canalave:
        return !parts_floor(x, z, from.y);
    case Puzzle::Sunyshore:{
        const GearRoom& room = SUNYSHORE_ROOMS[m_puzzle_room];
        for (size_t i = 0; i < std::size(room.places); i++){
            const GearGap& gap = room.places[i];
            if (
                ((room.gaps[from.parts] >> i) & 1) != 0 &&
                x >= gap.x && x < gap.x + gap.width && z >= gap.z && z < gap.z + gap.length
            ){
                return true;
            }
        }
        return false;
    }
    default:
        return is_platinum() && platinum_block(from, x, z);
    }
}

bool World::parts_push(const Place& from, Dir dir, Place& to) const{
    switch (m_puzzle){
    case Puzzle::Veilstone:
        for (const WallPush& push : VEILSTONE_PUSHES){
            if (push.x != from.x || push.z != from.z || dir != (push.second ? Dir::West : Dir::East)){
                continue;
            }
            if (((from.parts >> push.wall) & 1) != (push.second ? 1u : 0u)){
                continue;
            }
            to = from;
            to.parts ^= 1u << push.wall;
            to.x += DX[static_cast<int>(dir)];
            to.z += DZ[static_cast<int>(dir)];
            return true;
        }
        return false;
    default:
        return is_platinum() && platinum_push(from, dir, to);
    }
}

bool World::parts_step(Place& place) const{
    if (m_puzzle == Puzzle::Distortion){
        return distortion_ride(place);
    }
    if (m_puzzle == Puzzle::Canalave){
        for (size_t i = 0; i < std::size(CANALAVE_PLATFORMS); i++){
            const Platform& platform = CANALAVE_PLATFORMS[i];
            bool second = ((place.parts >> i) & 1) != 0;
            if (
                place.x != (second ? platform.x2 : platform.x) ||
                place.z != (second ? platform.z2 : platform.z) ||
                place.y != (second ? platform.y2 : platform.y) * 65536
            ){
                continue;
            }
            place.x = second ? platform.x : platform.x2;
            place.z = second ? platform.z : platform.z2;
            place.y = (second ? platform.y : platform.y2) * 65536;
            place.parts ^= 1u << i;
            return true;
        }
        return false;
    }
    const CoordEvent* here = nullptr;
    for (const CoordEvent& event : m_events.triggers){
        if (event.x == place.x && event.z == place.z){
            here = &event;
        }
    }
    if (here == nullptr){
        return false;
    }
    switch (m_puzzle){
    case Puzzle::Pastoria:{
        int level = pastoria_level(here->script);
        if (level < 0){
            return false;
        }
        place.parts = static_cast<uint32_t>(level);
        return true;
    }
    case Puzzle::Hearthome:
        place.parts = place.y == 0 ? 1 : 0;
        place.y = static_cast<int32_t>(place.parts) * HEARTHOME_FLOOR;
        return true;
    case Puzzle::Sunyshore:{
        int button = sunyshore_button(m_puzzle_room, here->script);
        if (button < 0){
            return false;
        }
        place.parts = sunyshore_turn(place.parts, button);
        return true;
    }
    case Puzzle::Lift:
        if (place.parts != 0){
            return false;
        }
        place.parts = 1;
        place.y = LIFTS[m_puzzle_room].top * 65536;
        return true;
    default:
        return false;
    }
}


bool World::command_gym(const Instruction& instruction){
    switch (instruction.opcode){
    case Op::InitPersistedMapFeaturesForPastoriaGym:
        m_puzzle = Puzzle::Pastoria;
        m_place.parts = 1;
        return true;
    case Op::PressPastoriaGymButton:
        m_place.parts = static_cast<uint32_t>(pastoria_level(m_script));
        height(m_place.x, m_place.z, m_place.y, m_place.y);
        return true;
    case Op::InitPersistedMapFeaturesForHearthomeGym:
        m_puzzle = Puzzle::Hearthome;
        m_place.parts = m_place.z == 22 && flag(FLAG_HEARTHOME_LIFT_DOWN) ? 0 : 1;
        return true;
    case Op::MoveHearthomeGymDPLift:
        parts_step(m_place);
        return true;
    case Op::InitPersistedMapFeaturesForVeilstoneGym:
        m_puzzle = Puzzle::Veilstone;
        m_place.parts = VEILSTONE_START;
        return true;
    case Op::InitPersistedMapFeaturesForCanalaveGym:
        m_puzzle = Puzzle::Canalave;
        m_place.parts = CANALAVE_START;
        return true;
    case Op::InitPersistedMapFeaturesForSunyshoreGym:
        m_puzzle_room = static_cast<int>(instruction.args[0]);
        if (m_puzzle_room < 0 || m_puzzle_room >= static_cast<int>(std::size(SUNYSHORE_ROOMS))){
            not_modelled(instruction, "a room that is not there");
        }
        m_puzzle = Puzzle::Sunyshore;
        m_place.parts = m_place.z >= SUNYSHORE_FRONT_Z[m_puzzle_room] - 1 ? 0 : SUNYSHORE_START[m_puzzle_room];
        return true;
    case Op::PressSunyshoreGymButton:
        m_place.parts = sunyshore_turn(m_place.parts, static_cast<int>(instruction.args[0]) % 3);
        return true;
    case Op::InitPersistedMapFeaturesForPlatformLift:
        for (size_t i = 0; i < std::size(LIFTS); i++){
            if (map().name != LIFTS[i].map){
                continue;
            }
            m_puzzle = Puzzle::Lift;
            m_puzzle_room = static_cast<int>(i);
            m_place.parts = m_place.z == LIFTS[i].bottom_warp_z ? 0 : 1;
            return true;
        }
        not_modelled(instruction, "this lift");
        return true;
    case Op::CheckPlatformLiftNotUsedWhenEnteredMap:
        set_var(static_cast<int>(instruction.args[0]), m_place.parts == 0 ? 1 : 0);
        return true;
    case Op::TriggerPlatformLift:
        m_place.parts = 1;
        m_place.y = LIFTS[m_puzzle_room].top * 65536;
        return true;
    default:
        return false;
    }
}

//  A lift asks where the player came from (field_menu.c of Platinum, field menu
//  of Diamond): the floors above that map.
int World::floors_above() const{
    static const std::map<std::string, int> FLOORS{
        {"VISTA_LIGHTHOUSE", 0},
        {"SUNYSHORE_CITY", 1},
        {"HEARTHOME_CITY_SOUTHEAST_HOUSE_2F", 0},
        {"HEARTHOME_CITY_NORTHEAST_HOUSE_2F", 0},
        {"RESORT_AREA_RIBBON_SYNDICATE_2F", 0},
        {"VEILSTONE_STORE_B1F", 5},
        {"VEILSTONE_STORE_1F", 4},
        {"VEILSTONE_STORE_2F", 3},
        {"VEILSTONE_STORE_3F", 2},
        {"VEILSTONE_STORE_4F", 1},
        {"VEILSTONE_STORE_5F", 0},
        {"JUBILIFE_TV_1F", 3},
        {"JUBILIFE_TV_2F", 2},
        {"JUBILIFE_TV_3F", 1},
        {"JUBILIFE_TV_4F", 0},
    };
    if (m_special.map < 0){
        return 1;
    }
    auto found = FLOORS.find(m_decomp->map(m_special.map).name);
    return found == FLOORS.end() ? 1 : found->second;
}


}
}
