/*  AIPlaysAll AI Plays: Metroid II: Return of Samus in an emulator
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cstdlib>
#include <map>
#include <queue>
#include <utility>
#include "../ClaudePlays_AnyGame.h"
#include "ClaudePlays_ExactPad.h"
#include "ClaudePlays_Metroid2.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace ClaudePlays{

namespace Metroid2{

namespace{

const int FIRST_BANK = 9;
const int BANKS = 7;
//  Tables of the cartridge.
const uint16_t SCREENS = 0x4000;
const uint16_t SCROLL = 0x4200;
const uint16_t DOORS = 0x4300;
const int DOOR_BANK = 5;
const uint16_t DOOR_SCRIPTS = 0x42e5;
const int TILE_BANK = 8;
const uint16_t COLLISIONS = 0x7eea;
const uint16_t SOLIDITIES = 0x7efa;
const uint16_t BLOCK_TILES = 0x7f1a;
const int THING_BANK = 3;
const uint16_t THINGS = 0x42e0;

const int SIDE_X[4] = {1, -1, 0, 0};
const int SIDE_Y[4] = {0, 0, -1, 1};

int word_at(const std::vector<uint8_t>& bytes, size_t at){
    return at + 1 < bytes.size() ? bytes[at] | (bytes[at + 1] << 8) : 0;
}
bool in_cartridge(int pointer){
    return pointer >= 0x4000 && pointer < 0x8000;
}

}


World::World(GameBus& bus, int bank, int metroids)
    : m_bus(bus)
    , m_metroids(metroids)
    , m_screens(BANKS * 256)
    , m_scroll(BANKS)
    , m_doors(BANKS)
{
    (void)bank;
    //  The first one: what the memory has now.
    Tileset now;
    judge(now, bus.read(0xda00, 0x200), bus.read(0xdc00, 0x100), bus.read8(0xd056));
    m_tilesets.push_back(now);
}

void World::judge(Tileset& tileset, const std::vector<uint8_t>& tiles, const std::vector<uint8_t>& properties, int threshold){
    for (size_t block = 0; block < tileset.kinds.size(); block++){
        int walls = 0;
        int from_below = 0;
        bool shoot = false;
        bool bomb = false;
        bool save = false;
        bool acid = false;
        bool spikes = false;
        bool water = false;
        for (size_t part = 0; part < 4 && block * 4 + part < tiles.size(); part++){
            const int tile = tiles[block * 4 + part];
            const int property = (size_t)tile < properties.size() ? properties[(size_t)tile] : 0;
            const bool wall = tile < threshold;
            walls += wall ? 1 : 0;
            from_below += wall && (property & 0x02) != 0 ? 1 : 0;
            shoot = shoot || (wall && (tile < 4 || (property & 0x20) != 0));
            bomb = bomb || (wall && (property & 0x40) != 0);
            save = save || (wall && (property & 0x80) != 0);
            spikes = spikes || (property & 0x08) != 0;
            acid = acid || (property & 0x10) != 0;
            water = water || (property & 0x01) != 0;
        }
        tileset.kinds[block] =
            shoot ? Block::SHOOT : bomb ? Block::BOMB : save ? Block::SAVE : spikes ? Block::SPIKES :
            walls > 0 && walls == from_below ? Block::PLATFORM : walls > 0 ? Block::WALL :
            acid ? Block::ACID : water ? Block::WATER : Block::OPEN;
    }
}

int World::make_tileset(int blocks, int collision, int solidity){
    for (size_t number = 0; number < m_tilesets.size(); number++){
        const Tileset& one = m_tilesets[number];
        if (one.blocks == blocks && one.collision == collision && one.solidity == solidity){
            return (int)number;
        }
    }
    Tileset ret;
    ret.blocks = blocks;
    ret.collision = collision;
    ret.solidity = solidity;
    const auto table = [&](uint16_t pointers, int number, size_t bytes, uint32_t now){
        const int pointer = number < 0 ? 0 : word_at(m_bus.read_bank(TILE_BANK, (uint16_t)(pointers + number * 2), 2), 0);
        return in_cartridge(pointer) ? m_bus.read_bank(TILE_BANK, (uint16_t)pointer, bytes) : m_bus.read(now, bytes);
    };
    const std::vector<uint8_t> threshold = solidity < 0 ? m_bus.read(0xd056, 1) :
        m_bus.read_bank(TILE_BANK, (uint16_t)(SOLIDITIES + solidity * 4), 1);
    judge(ret, table(BLOCK_TILES, blocks, 0x200, 0xda00), table(COLLISIONS, collision, 0x100, 0xdc00), threshold.empty() ? 0 : threshold[0]);
    m_tilesets.push_back(ret);
    return (int)m_tilesets.size() - 1;
}

const std::vector<uint8_t>& World::screen(int bank, int number){
    std::vector<uint8_t>& ret = m_screens[(size_t)((bank - FIRST_BANK) * 256 + number)];
    if (ret.empty()){
        const int pointer = word_at(m_bus.read_bank((uint16_t)bank, (uint16_t)(SCREENS + number * 2), 2), 0);
        if (in_cartridge(pointer)){
            ret = m_bus.read_bank((uint16_t)bank, (uint16_t)pointer, 0x100);
        }
        ret.resize(0x100, 0xff);
    }
    return ret;
}

Block World::block(const Place& place, int tileset){
    if (place.bank < FIRST_BANK || place.bank >= FIRST_BANK + BANKS || place.x < 0 || place.x > 255 || place.y < 0 || place.y > 255){
        return Block::WALL;
    }
    const std::vector<uint8_t>& blocks = screen(place.bank, (place.y / 16) * 16 + place.x / 16);
    const uint8_t number = blocks[(size_t)((place.y % 16) * 16 + place.x % 16)];
    return number < 128 ? m_tilesets[(size_t)tileset].kinds[number] : Block::WALL;
}

bool World::shut(const Place& place, int side){
    std::vector<uint8_t>& flags = m_scroll[(size_t)(place.bank - FIRST_BANK)];
    if (flags.empty()){
        flags = m_bus.read_bank((uint16_t)place.bank, SCROLL, 0x100);
        flags.resize(0x100, 0x0f);
    }
    return (flags[(size_t)((place.y / 16) * 16 + place.x / 16)] & (1 << side)) != 0;
}

//  What the door of a screen does: a small script.
World::Door World::door(int bank, int number, int tileset){
    std::vector<uint8_t>& doors = m_doors[(size_t)(bank - FIRST_BANK)];
    if (doors.empty()){
        doors = m_bus.read_bank((uint16_t)bank, DOORS, 0x200);
        doors.resize(0x200, 0);
    }
    int script = word_at(doors, (size_t)number * 2) & 0x07ff;
    Door ret;
    int blocks = m_tilesets[(size_t)tileset].blocks;
    int collision = m_tilesets[(size_t)tileset].collision;
    int solidity = m_tilesets[(size_t)tileset].solidity;
    for (int jumps = 0; jumps < 8 && script != 0; jumps++){
        const int pointer = word_at(m_bus.read_bank(DOOR_BANK, (uint16_t)(DOOR_SCRIPTS + script * 2), 2), 0);
        if (!in_cartridge(pointer)){
            break;
        }
        std::vector<uint8_t> bytes = m_bus.read_bank(DOOR_BANK, (uint16_t)pointer, 0x40);
        bytes.resize(0x50, 0xff);
        script = 0;
        size_t at = 0;
        while (at < 0x40 && bytes[at] != 0xff && script == 0){
            const int low = bytes[at] & 0x0f;
            switch (bytes[at] >> 4){
            case 0x0: at += 8; break;
            case 0x1: blocks = low; at++; break;
            case 0x2: collision = low; at++; break;
            case 0x3: solidity = low; at++; break;
            case 0x4:
                ret.leads = low >= FIRST_BANK && low < FIRST_BANK + BANKS;
                ret.bank = low;
                ret.screen = bytes[at + 1];
                at += 2;
                break;
            case 0x6: at += 3; break;
            case 0x8: at += 9; break;
            case 0x9:
                //  Another script when this few Metroids are left.
                if (bytes[at + 1] >= m_metroids){
                    script = word_at(bytes, at + 2) & 0x07ff;
                }
                at += 4;
                break;
            case 0xb: at += 4; break;
            default: at++; break;
            }
        }
    }
    if (ret.leads){
        ret.tileset = blocks < 0 && collision < 0 && solidity < 0 ? tileset : make_tileset(blocks, collision, solidity);
    }
    return ret;
}

bool World::next(const Place& from, int side, int tileset, Place& to, int& to_tileset, bool& through){
    to = Place{from.bank, from.x + SIDE_X[side], from.y + SIDE_Y[side]};
    to_tileset = tileset;
    through = false;
    if (to.x / 16 == from.x / 16 && to.y / 16 == from.y / 16 && to.x >= 0 && to.y >= 0){
        return true;
    }
    if (!shut(from, side)){
        return to.x >= 0 && to.x < 256 && to.y >= 0 && to.y < 256;
    }
    const Door door = this->door(from.bank, (from.y / 16) * 16 + from.x / 16, tileset);
    if (!door.leads){
        return false;
    }
    through = true;
    to_tileset = door.tileset;
    to.bank = door.bank;
    to.x = (door.screen % 16) * 16 + ((from.x + SIDE_X[side]) & 15);
    to.y = (door.screen / 16) * 16 + ((from.y + SIDE_Y[side]) & 15);
    return true;
}


namespace{

//  How a place is passed: 0 falls, 1 falls after a step to the side, more: can
//  still rise so many blocks minus one.
const int LEVELS = 9;

struct Node{
    int cost;
    uint32_t number;
    bool operator<(const Node& other) const{ return cost > other.cost; }
};
uint32_t node_number(const Place& place, int level){
    return (uint32_t)((((place.bank - FIRST_BANK) * 256 + place.y) * 256 + place.x) * LEVELS + level);
}
Place node_place(uint32_t number){
    const int cell = (int)(number / LEVELS);
    return Place{cell / 65536 + FIRST_BANK, cell % 256, cell / 256 % 256};
}

}

//  Dijkstra's way over the places and how high Samus can still rise. It knows
//  the height of her jumps and what fits where, not enemies; where it is wrong
//  the tools stop and say so.
std::vector<Way> World::ways(const Place& from, const std::vector<Place>& targets, const Gear& gear, size_t most, int reach){
    struct Known{
        uint16_t cost = 0xffff;
        uint8_t from_move = 0;
        uint32_t from = 0xffffffff;
    };
    std::vector<std::vector<Known>> known(BANKS);
    //  A screen has the blocks of the way that led to it.
    std::vector<int> tilesets(BANKS * 256, -1);
    std::map<uint32_t, int> goals;
    for (size_t number = 0; number < targets.size(); number++){
        for (int dy = -reach; dy <= reach; dy++){
            for (int dx = -reach; dx <= reach; dx++){
                const Place place{targets[number].bank, targets[number].x + dx, targets[number].y + dy};
                if (std::abs(dx) + std::abs(dy) <= reach && place.x >= 0 && place.x < 256 && place.y >= 0 && place.y < 256){
                    goals.emplace(node_number(place, 0), (int)number);
                }
            }
        }
    }
    std::vector<Way> ret;
    std::vector<bool> reached(targets.size(), false);

    const int rise = gear.space_jump ? 7 : gear.high_jump ? 7 : 3;
    const auto level_of = [](int left){ return left <= 0 ? 0 : std::min(left + 1, LEVELS - 1); };
    const auto screen_of = [](const Place& place){ return (size_t)((place.bank - FIRST_BANK) * 256 + place.y / 16 * 16 + place.x / 16); };
    const auto tileset_of = [&](const Place& place){ return std::max(0, tilesets[screen_of(place)]); };
    const auto at = [&](const Place& place){ return block(place, tileset_of(place)); };
    const auto beside = [&](const Place& place, int side, Place& to){
        int tileset = 0;
        bool door = false;
        return next(place, side, tileset_of(place), to, tileset, door) && !door;
    };
    const auto wall_at = [&](const Place& place, int side){
        Place to;
        return !beside(place, side, to) || at(to) >= Block::SHOOT;
    };
    //  Something to stand on.
    const auto ground = [&](const Place& place){
        Place to;
        return beside(place, 3, to) && at(to) >= Block::PLATFORM;
    };
    const auto head_room = [&](const Place& place){
        Place to;
        return beside(place, 2, to) && at(to) <= Block::PLATFORM;
    };
    const auto clings = [&](const Place& place){
        if (!gear.spider_ball){
            return false;
        }
        for (int side = 0; side < 4; side++){
            if (wall_at(place, side)){
                return true;
            }
        }
        for (int corner = 0; corner < 4; corner++){
            const Place to{place.bank, place.x + (corner % 2 == 0 ? 1 : -1), place.y + (corner < 2 ? 1 : -1)};
            if (to.x / 16 == place.x / 16 && to.y / 16 == place.y / 16 && to.x >= 0 && to.y >= 0 && at(to) >= Block::SHOOT){
                return true;
            }
        }
        return false;
    };

    std::priority_queue<Node> queue;
    const auto add = [&](const Place& place, int level, int cost, Move move, uint32_t came){
        const uint32_t number = node_number(place, level);
        std::vector<Known>& bank = known[(size_t)(place.bank - FIRST_BANK)];
        if (bank.empty()){
            bank.resize(65536 * LEVELS);
        }
        Known& one = bank[number % (65536 * LEVELS)];
        if (cost < one.cost && cost < 0xf000){
            one.cost = (uint16_t)cost;
            one.from_move = (uint8_t)move;
            one.from = came;
            queue.push(Node{cost, number});
        }
    };
    tilesets[screen_of(from)] = 0;
    add(from, ground(from) ? level_of(rise) : 0, 0, Move::WALK, 0xffffffff);

    while (!queue.empty() && ret.size() < most){
        const Node node = queue.top();
        queue.pop();
        const Place place = node_place(node.number);
        const int level = (int)(node.number % LEVELS);
        const Known& here = known[(size_t)(place.bank - FIRST_BANK)][node.number % (65536 * LEVELS)];
        if (node.cost != here.cost){
            continue;
        }
        const auto goal = goals.find(node_number(place, 0));
        if (goal != goals.end() && !reached[(size_t)goal->second]){
            reached[(size_t)goal->second] = true;
            Way way;
            way.target = goal->second;
            way.cost = node.cost;
            uint32_t back = node.number;
            while (true){
                const Place step = node_place(back);
                const Known& one = known[(size_t)(step.bank - FIRST_BANK)][back % (65536 * LEVELS)];
                if (one.from == 0xffffffff){
                    break;
                }
                WayStep add_step;
                add_step.place = step;
                add_step.move = (Move)one.from_move;
                add_step.block = at(step);
                add_step.ground = ground(step);
                add_step.ball = !head_room(step);
                //  The same place on another level is no step.
                if (way.steps.empty() || !(way.steps.back().place == step)){
                    way.steps.push_back(add_step);
                }
                back = one.from;
            }
            std::reverse(way.steps.begin(), way.steps.end());
            ret.push_back(std::move(way));
            if (ret.size() >= most){
                break;
            }
        }

        const bool stands = ground(place);
        const bool holds = clings(place);
        const int left = stands ? rise : level >= 2 ? level - 1 : 0;
        for (int side = 0; side < 4; side++){
            Place to;
            int tileset = 0;
            bool door = false;
            if (!next(place, side, tileset_of(place), to, tileset, door)){
                continue;
            }
            int& known_tileset = tilesets[screen_of(to)];
            if (known_tileset < 0){
                known_tileset = tileset;
            }
            const Block kind = at(to);
            int cost = 1;
            if (kind == Block::WALL || kind == Block::SAVE){
                continue;
            }
            if (kind == Block::SHOOT || kind == Block::BOMB){
                //  Aiming out of a jump is too much for the tools: from the
                //  ground, to the side or straight up over her head.
                Place feet;
                const bool over_head = side == 2 && !stands && beside(place, 3, feet) && ground(feet) && at(feet) <= Block::WATER;
                if (kind == Block::SHOOT ? !(stands && side < 2) && !over_head : !stands && !holds){
                    continue;
                }
            }
            if (kind == Block::BOMB){
                if (!gear.bombs && !gear.screw_attack){
                    continue;
                }
                cost += 10;
            }
            cost += kind == Block::SHOOT ? 5 : kind == Block::ACID ? 14 : kind == Block::SPIKES ? 16 : kind == Block::WATER ? 1 : door ? 4 : 0;
            if (kind == Block::PLATFORM && side != 2){
                continue;
            }
            const bool roomy = head_room(to);
            const Move door_or = door ? Move::DOOR : Move::WALK;
            if (side == 2){
                if (left > 0 && (roomy || gear.spring_ball)){
                    add(to, gear.space_jump ? level_of(rise) : level_of(left - 1), node.cost + cost, door ? Move::DOOR : Move::JUMP, node.number);
                }
            }else if (side == 3){
                if (!stands || kind == Block::SHOOT || kind == Block::BOMB){
                    add(to, gear.space_jump ? level_of(rise) : 0, node.cost + cost, door ? Move::DOOR : Move::FALL, node.number);
                }
            }else{
                const bool lands = ground(to);
                if (!roomy){
                    //  Only as a ball: from the ground, or out of a fall.
                    cost += 2;
                }
                if (stands){
                    add(to, lands ? level_of(rise) : 0, node.cost + cost, door_or, node.number);
                }
                if (roomy || gear.spring_ball){
                    if (left > 1 && (!stands || gear.spring_ball || head_room(place))){
                        add(to, level_of(gear.space_jump ? rise : left - 1), node.cost + cost + 1, door ? Move::DOOR : Move::JUMP, node.number);
                    }
                    if (!stands && level != 1 && lands){
                        add(to, level_of(rise), node.cost + cost, door ? Move::DOOR : Move::JUMP, node.number);
                    }
                    if (level != 1 && !door && !lands){
                        //  Down along a slope: a step to the side while falling.
                        Place below;
                        if (beside(to, 3, below) && at(below) <= Block::SPIKES){
                            const Block deep = at(below);
                            add(
                                below, 1, node.cost + cost + 1 + (deep == Block::ACID ? 14 : deep == Block::SPIKES ? 16 : 0),
                                Move::FALL, node.number
                            );
                        }
                    }
                }
            }
            if (holds && kind != Block::SPIKES && kind != Block::ACID && (clings(to) || door)){
                add(to, 0, node.cost + cost + 3, door ? Move::DOOR : Move::CLIMB, node.number);
            }
        }
    }
    return ret;
}

}


using namespace Metroid2;

namespace{

//  What the slots of enemies and the lists of the cartridge hold.
struct ThingName{
    uint8_t from;
    uint8_t to;
    const char* name;
};
const ThingName THING_NAMES[] = {
    {0x00, 0x03, "Tsumuri (crawls)"}, {0x04, 0x07, "Skreek (jumps out of the acid and spits)"}, {0x08, 0x08, "spit"},
    {0x09, 0x0b, "Drivel (drops acid)"}, {0x0c, 0x11, "drop of acid"}, {0x12, 0x13, "small bugs"}, {0x14, 0x15, "Hornoad (hops)"},
    {0x16, 0x16, "Senjoo"}, {0x17, 0x18, "Gawron (flies)"}, {0x19, 0x1a, "pipe that Gawrons come from"}, {0x1b, 0x1d, "Chute Leech"},
    {0x1e, 0x1e, "Autrack"}, {0x1f, 0x1f, "Wallfire"}, {0x20, 0x21, "Needler (crawls)"}, {0x28, 0x2b, "Skorp (spikes in and out)"},
    {0x2c, 0x2f, "Glow Fly"}, {0x30, 0x31, "Moheek (crawls)"}, {0x34, 0x37, "Rock Icicle (falls)"}, {0x38, 0x3a, "Yumee (flies)"},
    {0x3c, 0x3d, "pipe that Yumees come from"}, {0x3e, 0x40, "Octroll"}, {0x41, 0x44, "Autrack (shoots)"}, {0x45, 0x45, "laser"},
    {0x46, 0x47, "Autoad (hops)"}, {0x4a, 0x4b, "Wallfire (shoots)"}, {0x4d, 0x50, "shot of a Wallfire"}, {0x51, 0x53, "Gunzoo (shoots)"},
    {0x54, 0x5b, "shot of a Gunzoo"}, {0x5c, 0x5d, "Autom (shoots down)"}, {0x5e, 0x60, "shot of an Autom"}, {0x63, 0x64, "Shirk"},
    {0x65, 0x66, "Septogg (a platform)"}, {0x68, 0x69, "Moto (hard in front)"}, {0x6a, 0x6a, "Halzyn"}, {0x6b, 0x6c, "Ramulken"},
    {0x6e, 0x6e, "Proboscum (a platform)"}, {0x72, 0x74, "Proboscum (a platform)"}, {0x75, 0x75, "block that only missiles break"},
    {0x76, 0x7a, "Arachnus (a boss: bombs when it stands up)"}, {0x7b, 0x7c, "fireball"}, {0x80, 0x81, "Plasma Beam"},
    {0x82, 0x83, "Ice Beam"}, {0x84, 0x85, "Wave Beam"}, {0x86, 0x87, "Spazer Beam"}, {0x88, 0x89, "Bombs"}, {0x8a, 0x8b, "Screw Attack"},
    {0x8c, 0x8d, "Varia Suit"}, {0x8e, 0x8f, "High Jump Boots"}, {0x90, 0x91, "Space Jump"}, {0x92, 0x93, "Spider Ball"},
    {0x94, 0x95, "Spring Ball"}, {0x96, 0x97, "Energy Tank"}, {0x98, 0x99, "Missile Tank"}, {0x9a, 0x9a, "Blob Thrower"},
    {0x9b, 0x9b, "energy refill"}, {0x9c, 0x9c, "Arachnus"}, {0x9d, 0x9d, "missile refill"}, {0x9e, 0x9f, "blob"},
    {0xa0, 0xa0, "Alpha Metroid"}, {0xa1, 0xa2, "a Metroid that sheds its skin"}, {0xa3, 0xa4, "Alpha Metroid"},
    {0xa5, 0xa7, "egg"}, {0xa8, 0xab, "the baby Metroid"}, {0xad, 0xad, "Gamma Metroid"}, {0xae, 0xaf, "lightning"}, {0xb0, 0xb1, "Gamma Metroid"},
    {0xb3, 0xb3, "a Zeta Metroid that sheds its skin"}, {0xb4, 0xbd, "Zeta Metroid"}, {0xbe, 0xbe, "fireball of a Zeta Metroid"}, {0xbf, 0xc5, "Omega Metroid"},
    {0xc6, 0xcc, "fireball of an Omega Metroid"}, {0xce, 0xcf, "Metroid (a larva)"}, {0xd0, 0xd1, "Flitt (a platform)"}, {0xd3, 0xd7, "Gravitt"},
    {0xd8, 0xda, "Gullugg (flies in circles)"}, {0xe0, 0xe1, "energy"}, {0xec, 0xed, "energy"}, {0xee, 0xef, "missiles"},
    {0xf8, 0xf8, "door that only missiles open"},
};
const char* thing_name(int kind){
    for (const ThingName& one : THING_NAMES){
        if (kind >= one.from && kind <= one.to){
            return one.name;
        }
    }
    return nullptr;
}
bool is_item(int kind){
    return (kind >= 0x80 && kind <= 0x99) || kind == 0x9b || kind == 0x9d;
}
bool is_refill(int kind){
    return kind == 0x9b || kind == 0x9d;
}
//  In the lists of the cartridge a Metroid stands as what it sheds its skin
//  from, so the same number means another one there than on the screen.
struct MetroidStart{
    uint8_t kind;
    const char* name;
    int missiles;
};
const MetroidStart METROID_STARTS[] = {
    {0xa0, "Alpha Metroid", 5}, {0xa4, "Alpha Metroid", 5}, {0xa3, "Gamma Metroid", 10}, {0xad, "Zeta Metroid", 20},
    {0xb3, "Omega Metroid", 40}, {0xce, "Metroid (a larva)", 5},
};
const MetroidStart* metroid_start(int kind){
    for (const MetroidStart& one : METROID_STARTS){
        if (one.kind == kind){
            return &one;
        }
    }
    return nullptr;
}
std::string target_name(int kind){
    const MetroidStart* const start = metroid_start(kind);
    if (start != nullptr){
        return start->name;
    }
    const char* const name = thing_name(kind);
    return name == nullptr ? "something" : name;
}
//  In the slots: a Metroid to fight.
bool is_metroid(int kind){
    return kind == 0xa3 || kind == 0xa4 || (kind >= 0xad && kind <= 0xb1 && kind != 0xae && kind != 0xaf) ||
        (kind >= 0xb4 && kind <= 0xbd) || (kind >= 0xbf && kind <= 0xc5) || kind == 0xce || kind == 0xcf;
}
bool is_missile_block(int kind){
    return kind == 0x75 || kind == 0xf8;
}
bool is_platform(int kind){
    return kind == 0x65 || kind == 0x66 || kind == 0x6e || (kind >= 0x72 && kind <= 0x74) || kind == 0xd0 || kind == 0xd1;
}
bool is_drop(int kind){
    return kind == 0xe0 || kind == 0xe1 || (kind >= 0xec && kind <= 0xef);
}
bool hurts(int kind){
    return thing_name(kind) != nullptr && !is_item(kind) && !is_missile_block(kind) && !is_platform(kind) && !is_drop(kind) &&
        kind != 0x19 && kind != 0x1a && kind != 0x3c && kind != 0x3d && kind != 0xa0 && kind != 0xa1 && kind != 0xa2 &&
        kind != 0xb3 && !(kind >= 0xa5 && kind <= 0xab) && kind != 0x9c;
}
//  The planet shakes and the acid sinks when this many Metroids are left.
const int QUAKES[] = {46, 42, 34, 24, 23, 21, 14, 13, 12, 9, 1};

struct Creature{
    int slot = 0;
    int kind = 0;
    //  In pixels of the map.
    int x = 0;
    int y = 0;
    int health = 0;
};

struct Seen{
    int mode = 0;
    int bank = 0;
    int x = 0;
    int y = 0;
    int pose = 0;
    bool faces_right = false;
    int energy = 0;
    int tanks = 0;
    int full_tanks = 0;
    int missiles = 0;
    int most_missiles = 0;
    int weapon = 0;
    int beam = 0;
    int items = 0;
    int metroids = 0;
    int shown_metroids = 0;
    bool acid = false;
    bool water = false;
    bool save_point = false;
    bool door = false;
    bool scene = false;
    bool queen = false;
    int camera_x = 0;
    int camera_y = 0;
    std::vector<Creature> creatures;

    bool plays() const{ return mode == 4 && bank >= FIRST_BANK && bank < FIRST_BANK + BANKS; }
    int middle() const{ return x + 8; }
    //  The first pixel under her feet.
    int feet() const{ return y + 28; }
    Place place() const{ return Place{bank, middle() / 16 % 256, (feet() - 1) / 16 % 256}; }
    int total() const{ return tanks * 100 + energy; }
    bool has(int bit) const{ return (items & bit) != 0; }
    bool ball() const{ return pose == 5 || pose == 6 || pose == 8 || (pose >= 0x0b && pose <= 0x0e) || pose == 0x10 || pose == 0x12; }
    bool stands() const{ return (pose & 0x7f) == 0 || (pose & 0x7f) == 3 || pose == 4 || pose == 5 || pose == 0x13; }
    Gear gear() const{
        return Gear{has(0x01), has(0x02), has(0x04), has(0x08), has(0x10), has(0x20)};
    }
};

struct Target{
    Place place;
    int kind = 0;
};

std::string place_words(const Place& place){
    return "(" + std::to_string(place.x) + "," + std::to_string(place.y) + ")";
}


class Metroid2Expert : public GameExpert{
public:
    explicit Metroid2Expert(GameBus& bus) : m_bus(bus){}

    virtual std::string name() const override{ return "Metroid II"; }
    virtual std::string instructions() const override;
    virtual std::vector<PlayTool> tools() const override;
    virtual std::string sees() override;
    virtual std::string advice() override;
    virtual PlayResult run(const PlayCall& call, PlayConsole& console) override;
    virtual void player_played() override{ m_said_way.clear(); }

private:
    GameBus& m_bus;
    std::string m_said_way;

    Seen look();
    //  What is still there on the whole planet, from the cartridge.
    std::vector<Target> targets(const Seen& seen, bool items);
    std::string way_line(const Seen& seen);
    std::string way_words(const Seen& seen, const Way& way) const;
    static std::string state(const Seen& seen);
    std::string creatures(const Seen& seen) const;

    enum class End{ THERE, HURT, BLOCKED, TIME, OTHER };
    bool to_ball(ExactPad& pad, Seen& seen);
    bool to_feet(ExactPad& pad, Seen& seen);
    void choose(ExactPad& pad, Seen& seen, bool missiles);
    void face(ExactPad& pad, Seen& seen, bool right);
    void shoot_block(ExactPad& pad, Seen& seen, const Place& block, Block kind);
    bool follow_air(ExactPad& pad, Seen& seen, const std::vector<WayStep>& steps, size_t from, size_t to);
    bool pass_door(ExactPad& pad, Seen& seen, const std::string& button);
    bool clear_way(ExactPad& pad, Seen& seen, bool right, std::string& met);

    PlayResult go_to(const PlayCall& call, PlayConsole& console);
    PlayResult fight(const PlayCall& call, PlayConsole& console);
    PlayResult area_map(const PlayCall& call);
    PlayResult moves(const PlayCall& call, PlayConsole& console);
};


Seen Metroid2Expert::look(){
    Seen seen;
    const std::vector<uint8_t> high = m_bus.read(0xff80, 0x7f);
    const std::vector<uint8_t> numbers = m_bus.read(0xd000, 0xb0);
    const std::vector<uint8_t> slots = m_bus.read(0xc600, 0x200);
    const std::vector<uint8_t> scenes = m_bus.read(0xc400, 0x80);
    if (high.size() < 0x7f || numbers.size() < 0xb0 || slots.size() < 0x200 || scenes.size() < 0x80){
        return seen;
    }
    const auto at = [&](int address){ return (int)numbers[(size_t)(address - 0xd000)]; };
    const auto top = [&](int address){ return (int)high[(size_t)(address - 0xff80)]; };
    seen.mode = top(0xff9b);
    seen.y = (top(0xffc1) & 15) * 256 + top(0xffc0);
    seen.x = (top(0xffc3) & 15) * 256 + top(0xffc2);
    seen.bank = at(0xd058);
    seen.pose = at(0xd020);
    seen.faces_right = at(0xd02b) != 0;
    seen.energy = from_bcd((uint8_t)at(0xd051));
    seen.tanks = at(0xd052);
    seen.full_tanks = at(0xd050);
    seen.missiles = from_bcd((uint8_t)at(0xd053)) + 100 * from_bcd((uint8_t)at(0xd054));
    seen.most_missiles = from_bcd((uint8_t)at(0xd081)) + 100 * from_bcd((uint8_t)at(0xd082));
    seen.weapon = at(0xd04d);
    seen.beam = at(0xd055);
    seen.items = at(0xd045);
    seen.metroids = from_bcd((uint8_t)at(0xd089));
    seen.shown_metroids = from_bcd((uint8_t)at(0xd09a));
    seen.acid = at(0xd062) != 0;
    seen.water = at(0xd048) != 0;
    seen.save_point = at(0xd07d) != 0;
    seen.door = at(0xd00e) != 0;
    seen.queen = at(0xd08b) == 0x11;
    seen.scene = scenes[0x63] != 0;
    //  The camera is kept as the middle of the picture.
    seen.camera_x = (top(0xffcb) & 15) * 256 + top(0xffca) - 80;
    seen.camera_y = (top(0xffc9) & 15) * 256 + top(0xffc8) - 72;
    for (int slot = 0; slot < 16; slot++){
        const size_t start = (size_t)slot * 0x20;
        if ((slots[start] & 0x0f) != 0){
            continue;
        }
        Creature one;
        one.slot = slot;
        one.kind = slots[start + 3];
        one.health = slots[start + 0x0c];
        //  Kept from the corner of the picture, as the console has it.
        const int from_top = slots[start + 1] >= 0xf0 ? slots[start + 1] - 256 : slots[start + 1];
        const int from_left = slots[start + 2] >= 0xf0 ? slots[start + 2] - 256 : slots[start + 2];
        one.x = seen.camera_x + from_left - 8;
        one.y = seen.camera_y + from_top - 16;
        if (thing_name(one.kind) != nullptr){
            seen.creatures.push_back(one);
        }
    }
    return seen;
}

std::vector<Target> Metroid2Expert::targets(const Seen& seen, bool items){
    std::vector<Target> ret;
    const std::vector<uint8_t> now = m_bus.read(0xc500, 0x80);
    const std::vector<uint8_t> saved = m_bus.read(0xc900, 0x40 * BANKS);
    for (int bank = FIRST_BANK; bank < FIRST_BANK + BANKS; bank++){
        const std::vector<uint8_t> pointers = m_bus.read_bank(THING_BANK, (uint16_t)(THINGS + (bank - FIRST_BANK) * 0x200), 0x200);
        int empty = 0;
        for (int screen = 0; screen < 256; screen++){
            const int pointer = word_at(pointers, (size_t)screen * 2);
            if (!in_cartridge(pointer) || pointer == empty){
                continue;
            }
            const std::vector<uint8_t> list = m_bus.read_bank(THING_BANK, (uint16_t)pointer, 0x41);
            if (list.empty() || list[0] == 0xff){
                //  Most screens share one empty list.
                empty = pointer;
                continue;
            }
            for (size_t at = 0; at + 3 < list.size() && list[at] != 0xff; at += 4){
                const int number = list[at];
                const int kind = list[at + 1];
                if (items ? !is_item(kind) || is_refill(kind) : metroid_start(kind) == nullptr){
                    continue;
                }
                int state = 0xff;
                if (bank == seen.bank && (size_t)number < now.size()){
                    state = now[(size_t)number];
                }else if (number >= 0x40 && number < 0x80){
                    state = saved[(size_t)((bank - FIRST_BANK) * 0x40 + number - 0x40)];
                }
                if (state != 2){
                    ret.push_back(Target{Place{bank, screen % 16 * 16 + list[at + 2] / 16, screen / 16 * 16 + list[at + 3] / 16}, kind});
                }
            }
        }
    }
    return ret;
}

std::string Metroid2Expert::state(const Seen& seen){
    static const char* const BEAMS[5] = {"normal beam", "Ice Beam", "Wave Beam", "Spazer Beam", "Plasma Beam"};
    static const char* const ITEMS[7] = {
        "Bombs", "High Jump Boots", "Screw Attack", "Space Jump", "Spring Ball", "Spider Ball", "Varia Suit"
    };
    std::string ret = "Samus: block " + place_words(seen.place()) + " of map " + std::to_string(seen.bank - FIRST_BANK + 1) + ", faces " +
        (seen.faces_right ? "right" : "left") + ", ";
    ret += seen.ball() ? (seen.pose >= 0x0b && seen.pose <= 0x0e ? "Spider Ball" : "rolled up as a ball") : seen.pose == 4 ? "crouches" :
        seen.stands() ? "stands" : "in the air";
    ret += "; energy " + std::to_string(seen.energy) + " and " + std::to_string(seen.tanks) + " of " + count_words(seen.full_tanks, "tank", "tanks") +
        " full, missiles " + std::to_string(seen.missiles) + " of " + std::to_string(seen.most_missiles) + "; shoots with " +
        (seen.weapon == 8 ? "missiles" : "the beam") + " (" + BEAMS[seen.beam >= 0 && seen.beam < 5 ? seen.beam : 0] + ")";
    std::string has;
    for (int bit = 0; bit < 7; bit++){
        if (seen.has(1 << bit)){
            has += (has.empty() ? "" : ", ") + std::string(ITEMS[bit]);
        }
    }
    ret += has.empty() ? "." : "; has " + has + ".";
    if (seen.acid){
        ret += " She stands in acid: it hurts all the time, get out.";
    }
    if (seen.water){
        ret += " In water: slow, low jumps.";
    }
    if (seen.save_point){
        ret += " On a save point: START saves.";
    }
    int before_quake = 0;
    for (const int quake : QUAKES){
        if (seen.metroids > quake){
            before_quake = seen.metroids - quake;
            break;
        }
    }
    ret += " Metroids: " + std::to_string(seen.shown_metroids) + " left";
    if (before_quake > 0 && seen.metroids > 9){
        ret += ", " + std::to_string(before_quake) + " of them in this area; then the planet shakes, the acid sinks and the way down opens";
    }else if (seen.metroids <= 9){
        ret += ", the larvae and the Queen at the end (freeze a larva with the Ice Beam, then 5 missiles)";
    }
    return ret + ".";
}

std::string Metroid2Expert::creatures(const Seen& seen) const{
    std::string ret;
    for (const Creature& one : seen.creatures){
        ret += (ret.empty() ? "" : "; ") + std::string(thing_name(one.kind)) + " " + place_words(Place{seen.bank, one.x / 16, one.y / 16});
        if (hurts(one.kind)){
            ret += " hurts" + std::string(is_metroid(one.kind) ? ", " + std::to_string(one.health) + " missiles" : "");
        }
    }
    return ret.empty() ? "" : " On the screen: " + ret + ".";
}

std::string Metroid2Expert::way_words(const Seen& seen, const Way& way) const{
    std::string ret;
    Place from = seen.place();
    size_t at = 0;
    int legs = 0;
    while (at < way.steps.size() && legs < 9){
        const WayStep& first = way.steps[at];
        size_t last = at;
        const auto kind = [](const WayStep& step){
            return step.block == Block::SHOOT ? 10 : step.block == Block::BOMB ? 11 : step.move == Move::DOOR ? 12 : step.move == Move::CLIMB ? 13 :
                step.move == Move::WALK && step.ball ? 14 : step.move == Move::WALK ? 15 : 16;
        };
        //  A leg: what is done in one way, up to where she stands again.
        while (last + 1 < way.steps.size() && kind(way.steps[last + 1]) == kind(first) && kind(first) != 12 &&
            !(kind(first) == 16 && way.steps[last].ground)
        ){
            last++;
        }
        const Place& to = way.steps[last].place;
        const int right = to.x - from.x;
        const int down = to.y - from.y;
        const std::string sideways = right > 0 ? "right" : "left";
        std::string leg;
        switch (kind(first)){
        case 10: leg = "shoot the block at " + place_words(first.place) + " and go through"; break;
        case 11: leg = "bomb the block at " + place_words(first.place) + " and go through"; break;
        case 12:
            leg = std::string("out of the area on the ") +
                (first.place.x % 16 == 0 && from.x % 16 == 15 ? "right" : first.place.x % 16 == 15 && from.x % 16 == 0 ? "left" :
                first.place.y % 16 == 0 ? "bottom" : "top") + " to " + place_words(first.place) + " of map " + std::to_string(first.place.bank - FIRST_BANK + 1);
            break;
        case 13: leg = "climb as Spider Ball to " + place_words(to); break;
        case 14: leg = "roll " + sideways + " to " + place_words(to); break;
        case 15: leg = sideways + " to " + place_words(to); break;
        default:
            leg = (down < 0 ? "jump up " + std::to_string(-down) : down > 0 ? "drop " + std::to_string(down) : std::string("jump over")) +
                (right == 0 ? "" : " to the " + sideways) + " to " + place_words(to);
            break;
        }
        ret += (ret.empty() ? "" : ", ") + leg;
        from = to;
        at = last + 1;
        legs++;
    }
    return ret + (at < way.steps.size() ? ", and " + std::to_string(way.steps.size() - at) + " blocks more" : "");
}

std::string Metroid2Expert::way_line(const Seen& seen){
    const std::vector<Target> metroids = targets(seen, false);
    const std::vector<Target> items = targets(seen, true);
    std::vector<Place> places;
    for (const Target& one : metroids){
        places.push_back(one.place);
    }
    World world(m_bus, seen.bank, (int)m_bus.read8(0xd089));
    std::string ret;
    std::vector<Way> found = world.ways(seen.place(), places, seen.gear(), 1);
    if (!found.empty()){
        const Target& one = metroids[(size_t)found[0].target];
        ret = "Next Metroid: " + target_name(one.kind) + " (" + std::to_string(metroid_start(one.kind)->missiles) + " missiles) at block " +
            place_words(one.place) + " of map " + std::to_string(one.place.bank - FIRST_BANK + 1) + ". Way: " +
            (found[0].steps.empty() ? "it is right here" : way_words(seen, found[0])) + ".";
    }else if (!metroids.empty()){
        ret = "The program finds no way to a Metroid from here with what Samus has.";
        Gear all{true, true, true, true, true, true};
        found = world.ways(seen.place(), places, all, 1);
        if (!found.empty()){
            ret += " With more equipment (Bombs, Spider Ball, jumps) one would go: " + way_words(seen, found[0]) + ".";
        }
    }
    places.clear();
    for (const Target& one : items){
        places.push_back(one.place);
    }
    found = world.ways(seen.place(), places, seen.gear(), 3);
    if (!found.empty()){
        ret += " Things to get on the way (go_to with to=item goes to the first):";
        for (size_t number = 0; number < found.size(); number++){
            const Target& one = items[(size_t)found[number].target];
            ret += (number == 0 ? " " : ", ") + target_name(one.kind) + " " + place_words(one.place) +
                (one.place.bank == seen.bank ? "" : " of map " + std::to_string(one.place.bank - FIRST_BANK + 1)) + ", " +
                std::to_string(found[number].steps.size()) + " blocks away";
        }
        ret += ".";
    }
    return ret;
}

std::string Metroid2Expert::sees(){
    const Seen seen = look();
    if (seen.mode == 8 && seen.bank >= FIRST_BANK){
        return "Metroid II: paused (START goes on).";
    }
    if (seen.mode >= 5 && seen.mode <= 7){
        return "Metroid II: Samus died. START goes on from the last save.";
    }
    if (!seen.plays()){
        return "";
    }
    std::string ret = "Metroid II. " + state(seen) + creatures(seen);
    if (seen.queen){
        return ret + " The Queen: missiles into her open mouth; or roll into it as a ball and lay bombs inside.";
    }
    //  The way is long: only when Samus is on another screen than last time.
    const std::string here = std::to_string(seen.bank) + "/" + std::to_string(seen.place().x / 16) + "/" + std::to_string(seen.place().y / 16) + "/" +
        std::to_string(seen.metroids) + "/" + std::to_string(seen.items);
    if (here != m_said_way){
        m_said_way = here;
        ret += " " + way_line(seen);
    }
    return ret;
}

std::string Metroid2Expert::advice(){
    const Seen seen = look();
    return seen.plays() ? way_line(seen) : "";
}

std::string Metroid2Expert::instructions() const{
    return
        "Metroid II: Return of Samus. The program reads the game's memory and the map from the cartridge: trust its numbers. Goal: beat all "
        "Metroids of the planet, area by area, then the Queen. Blocks are 16x16 pixels, (column,row) counted over the whole map of an area; row "
        "numbers grow downward. go_to walks to the next Metroid (to=metroid), to the next thing worth having (to=item: energy tanks, missile "
        "tanks and equipment; get what is near first) or to a block; it stops when Samus is hurt, something is in the way or the way needs you. "
        "Call it again to go on. fight shoots what is near; Metroids are only hurt by missiles (Alpha 5, Gamma 10, Zeta 20, Omega 40). area_map "
        "draws the blocks around Samus. moves plays inputs that are exact to the frame for all the rest. Buttons: A jumps (longer is higher), B "
        "shoots, UP aims up, DOWN crouches and once more rolls up as a ball, UP gets up again, in the air DOWN aims down, SELECT changes between "
        "beam and missiles, START pauses or, on a save point, saves: save whenever one is near. As a ball, B lays a bomb; with the Spider Ball "
        "DOWN as a ball sticks to walls and ceilings (then the directions roll along them, A lets go). Acid hurts all the time: when it bars the "
        "way, not all Metroids of the area are beaten. Low on energy or missiles: beat small enemies that come out of pipes, they drop some. "
        "Look at the picture too: enemies are only listed when they are near the screen.";
}

std::vector<PlayTool> Metroid2Expert::tools() const{
    std::vector<PlayTool> ret;
    ret.push_back(PlayTool{
        "go_to",
        "Metroid II: walks, jumps, drops, rolls and shoots blocks on the way to the next Metroid, the next item or a block of this map, up to 40 "
        "seconds at a time. Stops and says why when Samus is hurt or the way needs something else (climbing as Spider Ball).",
        "{\"type\":\"object\",\"properties\":{\"to\":{\"type\":\"string\",\"enum\":[\"metroid\",\"item\",\"block\"]},"
        "\"column\":{\"type\":\"integer\",\"description\":\"With to=block.\"},\"row\":{\"type\":\"integer\"}},"
        "\"required\":[\"to\"],\"additionalProperties\":false}",
        false
    });
    ret.push_back(PlayTool{
        "fight",
        "Metroid II: turns to the nearest enemy, or the Metroid if there is one, and shoots it (missiles for Metroids) from where Samus stands, "
        "jumping when it is higher and away when it comes too close, for up to 15 seconds or until 40 energy are lost.",
        "{\"type\":\"object\",\"properties\":{\"seconds\":{\"type\":\"integer\",\"description\":\"1 to 15.\"},"
        "\"missiles\":{\"type\":\"boolean\",\"description\":\"Left out: only for Metroids and what else needs them.\"}},"
        "\"additionalProperties\":false}",
        false
    });
    ret.push_back(PlayTool{
        "area_map",
        "Metroid II: draws the blocks around Samus as text, from the memory: walls, blocks to shoot or bomb, acid, enemies, things to get.",
        "{\"type\":\"object\",\"properties\":{},\"additionalProperties\":false}",
        true
    });
    ret.push_back(PlayTool{
        "moves",
        "Metroid II: plays up to 24 inputs one right after the other, exact to the frame (60 a second), and tells where Samus is then. She walks "
        "1.5 pixels a frame, 1 in the air; a jump rises 3 blocks (7 with High Jump Boots) when A is held for 20 frames. Example: a jump to the "
        "right: [{\"buttons\":[\"RIGHT\"],\"frames\":8},{\"buttons\":[\"RIGHT\",\"A\"],\"frames\":24},{\"buttons\":[\"RIGHT\"],\"frames\":30}].",
        "{\"type\":\"object\",\"properties\":{\"steps\":{\"type\":\"array\",\"items\":{\"type\":\"object\",\"properties\":{\"buttons\":"
        "{\"type\":\"array\",\"items\":{\"type\":\"string\"}},\"frames\":{\"type\":\"integer\"}},\"required\":[\"buttons\",\"frames\"]}}},"
        "\"required\":[\"steps\"],\"additionalProperties\":false}",
        false
    });
    return ret;
}


//  A ball, or on her feet: DOWN and UP, with a pause so that each counts.
bool Metroid2Expert::to_ball(ExactPad& pad, Seen& seen){
    for (int tries = 0; tries < 5 && !seen.ball(); tries++){
        pad.press("DOWN", 4, 12);
        seen = look();
    }
    return seen.ball();
}
bool Metroid2Expert::to_feet(ExactPad& pad, Seen& seen){
    for (int tries = 0; tries < 5 && (seen.ball() || seen.pose == 4); tries++){
        pad.press("UP", 4, 12);
        seen = look();
    }
    return !seen.ball();
}
void Metroid2Expert::choose(ExactPad& pad, Seen& seen, bool missiles){
    for (int tries = 0; tries < 3 && (seen.weapon == 8) != missiles && (!missiles || seen.missiles > 0); tries++){
        pad.press("SELECT", 4, 8);
        seen = look();
    }
}
void Metroid2Expert::face(ExactPad& pad, Seen& seen, bool right){
    for (int tries = 0; tries < 3 && seen.faces_right != right; tries++){
        pad.press(right ? "RIGHT" : "LEFT", 3, 5);
        seen = look();
    }
}

//  A block beside or above her, or one to bomb anywhere close.
void Metroid2Expert::shoot_block(ExactPad& pad, Seen& seen, const Place& block, Block kind){
    const Place here = seen.place();
    const bool right = block.x > here.x;
    if (kind == Block::BOMB){
        if (!to_ball(pad, seen)){
            return;
        }
        pad.press("B", 4, 80);
        seen = look();
        return;
    }
    choose(pad, seen, false);
    if (block.x != here.x){
        if (seen.ball() && !to_feet(pad, seen)){
            return;
        }
        face(pad, seen, right);
        //  At the height of her head and of her feet.
        pad.press("B", 4, 20);
        if (block.y >= here.y){
            pad.press("DOWN", 4, 12);
            pad.press("B", 4, 20);
            pad.press("UP", 4, 12);
        }
    }else{
        to_feet(pad, seen);
        pad.hold({"UP"}, 6);
        pad.hold({"UP", "B"}, 4);
        pad.wait(20);
    }
    seen = look();
}

//  A jump or a fall along the steps "from" to "to", steered on the way: she
//  only goes to the side at the height where the way does.
bool Metroid2Expert::follow_air(ExactPad& pad, Seen& seen, const std::vector<WayStep>& steps, size_t from, size_t to){
    size_t apex = from;
    for (size_t at = from; at <= to; at++){
        apex = steps[at].place.y < steps[apex].place.y ? at : apex;
    }
    const int start_row = seen.place().y;
    const int bank = seen.bank;
    const int start_x = seen.x;
    const bool jumps = steps[apex].place.y < start_row || steps[from].move == Move::JUMP;
    //  High enough to stand on the highest block of the way.
    const int top = (std::min(steps[apex].place.y, start_row) + 1) * 16 - 2 - (steps[apex].place.y >= start_row ? 12 : 0);
    bool rising = jumps;
    bool in_air = false;
    const int first = pad.frames();
    while (pad.frames() - first < 220){
        const int row = (seen.feet() - 1) / 16;
        size_t aim = from;
        if (rising){
            while (aim < apex && steps[aim].place.y >= row && steps[aim + 1].place.y >= row){
                aim++;
            }
            if (row <= steps[apex].place.y){
                aim = apex;
            }
        }
        if (!rising || row <= steps[apex].place.y){
            aim = std::max(aim, apex);
            while (aim < to && steps[aim].place.y <= row){
                aim++;
            }
        }
        const int distance = steps[aim].place.x * 16 + 8 - seen.middle();
        std::vector<std::string> buttons;
        if (std::abs(distance) > 2){
            buttons.push_back(distance > 0 ? "RIGHT" : "LEFT");
        }
        if (rising && seen.feet() > top){
            buttons.push_back("A");
        }else{
            rising = false;
        }
        const int old_y = seen.y;
        pad.hold(buttons, 3);
        seen = look();
        if (!seen.plays() || seen.door || seen.bank != bank || std::abs(seen.x - start_x) > 200){
            return true;
        }
        in_air = in_air || !seen.stands();
        if (in_air && seen.stands()){
            return true;
        }
        if (rising && in_air && seen.y >= old_y && pad.frames() - first > 20){
            //  The ceiling.
            rising = false;
        }
        if (!in_air && pad.frames() - first > 40 && std::abs(distance) <= 2){
            return false;
        }
    }
    return false;
}

//  Until the next area is there.
bool Metroid2Expert::pass_door(ExactPad& pad, Seen& seen, const std::string& button){
    const int bank = seen.bank;
    const int screen = seen.place().y / 16 * 16 + seen.place().x / 16;
    const int first = pad.frames();
    bool goes = false;
    while (pad.frames() - first < 420){
        if (!goes){
            pad.hold({button}, 6);
        }else{
            pad.wait(8);
        }
        seen = look();
        goes = goes || seen.door || seen.bank != bank || !seen.plays();
        if (seen.plays() && !seen.door && (seen.bank != bank || seen.place().y / 16 * 16 + seen.place().x / 16 != screen)){
            pad.wait(8);
            seen = look();
            return true;
        }
        if (!goes && pad.frames() - first > 90){
            return false;
        }
    }
    return false;
}

//  Shoots what is right before her. False: it is still there.
bool Metroid2Expert::clear_way(ExactPad& pad, Seen& seen, bool right, std::string& met){
    for (int shots = 0; shots < 8; shots++){
        const Creature* ahead = nullptr;
        for (const Creature& one : seen.creatures){
            const int away = (one.x - seen.middle()) * (right ? 1 : -1);
            const int down = one.y - (seen.feet() - 14);
            if ((hurts(one.kind) || is_missile_block(one.kind)) && away > -8 && away < (is_missile_block(one.kind) ? 40 : 72) && std::abs(down) < 26){
                ahead = &one;
            }
        }
        if (ahead == nullptr){
            return true;
        }
        met = thing_name(ahead->kind);
        if (is_metroid(ahead->kind) || seen.ball()){
            return false;
        }
        const bool low = ahead->y > seen.feet() - 14;
        const bool missiles = is_missile_block(ahead->kind);
        if (missiles && seen.missiles == 0){
            return false;
        }
        choose(pad, seen, missiles);
        face(pad, seen, right);
        if (low && !missiles){
            pad.press("DOWN", 4, 6);
            pad.press("B", 3, 9);
            pad.press("B", 3, 9);
            pad.press("UP", 4, 6);
        }else{
            pad.press("B", 3, 11);
            pad.press("B", 3, 11);
        }
        seen = look();
        if (!seen.plays()){
            return false;
        }
    }
    return false;
}

PlayResult Metroid2Expert::go_to(const PlayCall& call, PlayConsole& console){
    const ToolInput input(call);
    const std::string to = input.word("to");
    Seen seen = look();
    const Seen before = seen;
    std::vector<Target> all;
    if (to == "block"){
        if (!input.has("column") || !input.has("row")){
            return tool_error("to=block needs column and row.");
        }
        all.push_back(Target{Place{seen.bank, input.integer("column", 0, 0, 255), input.integer("row", 0, 0, 255)}, -1});
    }else{
        all = targets(seen, to == "item");
    }
    if (all.empty()){
        return tool_error(to == "item" ? "Everything there is to get was got." : "No Metroid is left in the lists of the cartridge.");
    }
    std::vector<Place> places;
    for (const Target& one : all){
        places.push_back(one.place);
    }

    ExactPad pad(console);
    Way way;
    size_t at = 0;
    int plans = 0;
    std::map<uint32_t, int> tried;
    std::string note;
    bool planned = false;
    Place start;
    int energy = seen.total();
    const auto done = [&](const std::string& why){
        const Seen now = look();
        return tool_result(why + note + " " + (now.plays() ? state(now) + creatures(now) : ""));
    };
    while (true){
        if (!seen.plays()){
            return done("Stopped: the game is not in play now (a menu, a scene or Samus died).");
        }
        if (seen.scene){
            pad.wait(20);
            seen = look();
            if (pad.frames() > 2400){
                return done("A scene plays.");
            }
            continue;
        }
        if (seen.total() < energy){
            return done("Stopped: Samus was hurt (" + std::to_string(energy - seen.total()) + " energy).");
        }
        energy = seen.total();
        for (const Creature& one : seen.creatures){
            if (is_metroid(one.kind)){
                return done("Stopped: " + std::string(thing_name(one.kind)) + " is here. Use fight.");
            }
        }
        if (pad.frames() > 2400){
            return done("40 seconds are over; call it again to go on.");
        }
        const Place here = seen.place();
        //  Where on the way she is.
        if (planned){
            size_t found = way.steps.size();
            for (size_t step = at; step < way.steps.size() && step < at + 14; step++){
                if (way.steps[step].place == here){
                    found = step + 1;
                }
            }
            if (found == way.steps.size() && !way.steps.empty() && !(way.steps.back().place == here)){
                planned = at < way.steps.size() && (at > 0 ? way.steps[at - 1].place : start) == here;
            }else{
                at = found;
            }
        }
        if (!planned){
            if (++plans > 14){
                return done("Stopped: the way keeps changing. Look at area_map and use moves.");
            }
            if (!seen.stands()){
                for (int wait = 0; wait < 30 && !seen.stands() && seen.plays(); wait++){
                    pad.wait(6);
                    seen = look();
                }
                if (!seen.plays()){
                    continue;
                }
            }
            World world(m_bus, seen.bank, (int)m_bus.read8(0xd089));
            const std::vector<Way> found = world.ways(seen.place(), places, seen.gear(), 1, to == "block" ? 0 : 2);
            if (found.empty()){
                return done("The program finds no way there from block " + place_words(seen.place()) + " with what Samus has.");
            }
            way = found[0];
            at = 0;
            start = seen.place();
            planned = true;
            continue;
        }
        if (at >= way.steps.size()){
            const Target& target = all[(size_t)way.target];
            return done(
                "Samus is there" + (target.kind < 0 ? std::string(".") : ": " + target_name(target.kind) + " at block " +
                place_words(target.place) + (is_item(target.kind) ? ". Shoot its round shell if it has one, then touch it." :
                ". It may only come out when she is close; use fight."))
            );
        }
        if (++tried[node_number(here, 0)] > 6){
            return done(
                "Stopped at block " + place_words(here) + ": it does not go on here. Next would be: " +
                way_words(seen, Way{0, 0, std::vector<WayStep>(way.steps.begin() + (std::ptrdiff_t)at, way.steps.end())}) + ". Use area_map and moves."
            );
        }

        const WayStep& next = way.steps[at];
        const bool right = next.place.x > here.x || (next.move == Move::DOOR && here.x % 16 == 15);
        if (next.move == Move::DOOR){
            const bool sideways = here.x % 16 == 15 && next.place.x % 16 == 0 ? true : here.x % 16 == 0 && next.place.x % 16 == 15;
            const std::string button = sideways ? (right ? "RIGHT" : "LEFT") : next.place.y % 16 == 0 ? "DOWN" : "UP";
            std::string met;
            if (sideways && !clear_way(pad, seen, right, met)){
                return done("Stopped before a door: " + met + " is in the way.");
            }
            if (next.ball && sideways){
                to_ball(pad, seen);
            }
            const bool passed = !sideways && button == "UP" ? follow_air(pad, seen, way.steps, at, at) && seen.bank != here.bank :
                pass_door(pad, seen, button);
            if (!passed){
                planned = false;
            }else{
                at++;
                energy = std::min(energy, seen.total());
            }
            continue;
        }
        if (next.move == Move::CLIMB){
            size_t last = at;
            while (last + 1 < way.steps.size() && way.steps[last + 1].move == Move::CLIMB){
                last++;
            }
            return done(
                "Stopped at block " + place_words(here) + ": from here climb as Spider Ball to block " + place_words(way.steps[last].place) +
                " (DOWN, DOWN to roll up, DOWN once more to stick, then a direction along the wall; A lets go). Use moves."
            );
        }
        if (next.block == Block::SHOOT || next.block == Block::BOMB){
            shoot_block(pad, seen, next.place, next.block);
        }
        if (next.move == Move::WALK && next.ground){
            //  Along the ground, as far as the way stays on it.
            size_t last = at;
            while (last + 1 < way.steps.size() && last + 1 < at + 5 && way.steps[last + 1].move == Move::WALK && way.steps[last + 1].ground &&
                way.steps[last + 1].ball == next.ball && way.steps[last + 1].block <= Block::PLATFORM &&
                (way.steps[last + 1].place.x > way.steps[last].place.x) == right
            ){
                last++;
            }
            std::string met;
            if (!clear_way(pad, seen, right, met)){
                return done("Stopped: " + met + " is in the way at block " + place_words(here) + ".");
            }
            //  Out of a tunnel: up only when nothing is over her head any more.
            const bool in_tunnel = seen.ball() && at > 0 && way.steps[at - 1].ball;
            if (next.ball ? !to_ball(pad, seen) : seen.ball() && !in_tunnel && !to_feet(pad, seen)){
                planned = false;
                continue;
            }
            const int aim = way.steps[last].place.x * 16 + 8;
            int stuck = 0;
            while (seen.plays() && !seen.door && seen.stands() && std::abs(aim - seen.middle()) > 3 && (aim > seen.middle()) == right && stuck < 4){
                const int old_x = seen.x;
                const int old_energy = seen.total();
                pad.hold({right ? "RIGHT" : "LEFT"}, std::clamp(std::abs(aim - seen.middle()) / 2, 2, 12));
                seen = look();
                stuck = seen.x == old_x ? stuck + 1 : 0;
                if (seen.total() < old_energy || !clear_way(pad, seen, right, met)){
                    break;
                }
            }
            continue;
        }

        //  Up to where she stands again: a jump or a fall.
        size_t last = at;
        while (last + 1 < way.steps.size() && !way.steps[last].ground && way.steps[last + 1].move != Move::CLIMB &&
            way.steps[last + 1].move != Move::DOOR && way.steps[last + 1].block != Block::BOMB
        ){
            last++;
            if (way.steps[last].block == Block::SHOOT){
                shoot_block(pad, seen, way.steps[last].place, Block::SHOOT);
            }
        }
        if (!seen.plays()){
            continue;
        }
        if (!way.steps[last].ground && last + 1 == way.steps.size() && all[(size_t)way.target].kind >= 0 && !is_item(all[(size_t)way.target].kind)){
            //  The Metroid hangs in the air: close enough to fight it.
            at = way.steps.size();
            continue;
        }
        if (seen.ball() && next.move == Move::JUMP && !seen.has(0x10) && !to_feet(pad, seen)){
            planned = false;
            continue;
        }
        if (next.move == Move::WALK && next.ball && !to_ball(pad, seen)){
            planned = false;
            continue;
        }
        if (next.move == Move::JUMP){
            to_feet(pad, seen);
            //  From the middle of her block, or she hits the edge above.
            const int off = here.x * 16 + 8 - seen.middle();
            if (std::abs(off) > 2){
                pad.hold({off > 0 ? "RIGHT" : "LEFT"}, std::max(1, std::abs(off) * 2 / 3));
                pad.wait(3);
                seen = look();
            }
        }
        follow_air(pad, seen, way.steps, at, last);
        if (way.steps[last].ground ? !(seen.place() == way.steps[last].place) : last + 1 < way.steps.size()){
            planned = false;
        }else if (!way.steps[last].ground){
            //  Something in the air: she jumped through it.
            at = way.steps.size();
        }
    }
}

PlayResult Metroid2Expert::fight(const PlayCall& call, PlayConsole& console){
    const ToolInput input(call);
    const int most = input.integer("seconds", 15, 1, 15) * 60;
    ExactPad pad(console);
    Seen seen = look();
    const int energy = seen.total();
    const int count = seen.metroids;
    const auto find = [](const Seen& now) -> const Creature*{
        const Creature* ret = nullptr;
        int nearest = 100000;
        for (const Creature& one : now.creatures){
            const int away = std::abs(one.x - now.middle()) + std::abs(one.y - now.feet() + 16) + (is_metroid(one.kind) ? 0 : 10000);
            if (hurts(one.kind) && away < nearest){
                nearest = away;
                ret = &one;
            }
        }
        return ret;
    };
    const Creature* target = find(seen);
    if (target == nullptr){
        return tool_error("The program sees no enemy near the screen. A Metroid may only come out when Samus is close to its shell.");
    }
    const std::string enemy = thing_name(target->kind);
    const bool metroid = is_metroid(target->kind);
    const bool missiles = input.yes("missiles", metroid);
    if (missiles && seen.missiles == 0){
        return tool_error("No missiles are left" + std::string(metroid ? " and nothing else hurts a Metroid" : "") + ": find some first.");
    }
    const int health = target->health;
    int shots = 0;
    std::string end = "Time is over";
    int gone = 0;
    while (pad.frames() < most){
        if (!seen.plays()){
            end = "Stopped: the game is not in play now";
            break;
        }
        if (energy - seen.total() >= 40){
            end = "Stopped: Samus lost " + std::to_string(energy - seen.total()) + " energy";
            break;
        }
        if (seen.metroids < count){
            end = "The Metroid is beaten";
            break;
        }
        if (missiles && seen.missiles == 0){
            end = "The missiles are used up";
            break;
        }
        target = find(seen);
        if (target == nullptr){
            //  Beaten, or out of the picture for a moment.
            if (++gone > 5){
                end = metroid ? "The Metroid is out of the picture" : "No enemy is left";
                break;
            }
            pad.wait(12);
            seen = look();
            continue;
        }
        gone = 0;
        if (seen.scene || (seen.pose & 0x80) != 0){
            pad.wait(6);
            seen = look();
            continue;
        }
        if (seen.ball()){
            to_feet(pad, seen);
            continue;
        }
        choose(pad, seen, missiles);
        target = find(seen);
        if (target == nullptr){
            continue;
        }
        const int away = target->x - seen.middle();
        const bool right = away > 0;
        //  From the height of her gun, standing.
        const int up = seen.feet() - 21 - target->y;
        if (std::abs(away) < 14 && up > 12){
            pad.hold({"UP"}, 3);
            pad.hold({"UP", "B"}, 4);
            shots++;
            pad.wait(8);
        }else if (std::abs(away) < 26 && std::abs(up) < 30 && metroid){
            //  Too close: a jump away from it.
            pad.hold({right ? "LEFT" : "RIGHT"}, 4);
            pad.hold({right ? "LEFT" : "RIGHT", "A"}, 20);
            pad.hold({right ? "LEFT" : "RIGHT"}, 14);
        }else if (std::abs(up) <= 11){
            face(pad, seen, right);
            pad.hold({"B"}, 4);
            shots++;
            pad.wait(8);
        }else if (up < -11 && up > -26){
            face(pad, seen, right);
            pad.press("DOWN", 4, 4);
            pad.hold({"B"}, 4);
            shots++;
            pad.wait(8);
            pad.press("UP", 4, 4);
        }else if (up > 0 && up < 70){
            //  Up to its height, then the shot.
            face(pad, seen, right);
            for (int step = 0; step < 14; step++){
                pad.hold({"A"}, 2);
                seen = look();
                const Creature* now = find(seen);
                if (now == nullptr){
                    break;
                }
                if (seen.feet() - 13 <= now->y + 8){
                    pad.hold({"A", "B"}, 4);
                    shots++;
                    break;
                }
            }
            for (int wait = 0; wait < 12 && seen.plays() && !seen.stands(); wait++){
                pad.wait(6);
                seen = look();
            }
        }else{
            pad.wait(8);
        }
        seen = look();
    }
    const Seen now = look();
    int left = 0;
    for (const Creature& one : now.creatures){
        left = is_metroid(one.kind) ? std::max(left, one.health) : left;
    }
    return tool_result(
        end + " (" + enemy + ", " + count_words(shots, "shot", "shots") + (metroid && left > 0 ? ", it had " + std::to_string(health) + " and has " +
        std::to_string(left) + " left" : "") + "). " + (now.plays() ? state(now) + creatures(now) : "")
    );
}

PlayResult Metroid2Expert::area_map(const PlayCall&){
    const Seen seen = look();
    const Place middle = seen.place();
    World world(m_bus, seen.bank, (int)m_bus.read8(0xd089));
    const int left = middle.x - 14;
    const int top = middle.y - 9;
    //  Beyond a side where the picture stops is another area.
    const auto apart = [&](const Place& place){
        const int dx = (place.x >> 4) - middle.x / 16;
        const int dy = (place.y >> 4) - middle.y / 16;
        if (place.x < 0 || place.y < 0 || place.x > 255 || place.y > 255){
            return true;
        }
        return (dx > 0 && world.shut(middle, 0)) || (dx < 0 && world.shut(middle, 1)) || (dy < 0 && world.shut(middle, 2)) ||
            (dy > 0 && world.shut(middle, 3));
    };
    std::vector<std::string> rows;
    for (int row = 0; row < 18; row++){
        std::string line;
        for (int column = 0; column < 30; column++){
            const Place place{seen.bank, left + column, top + row};
            char ch = ' ';
            if (!apart(place)){
                switch (world.block(place, 0)){
                case Block::OPEN: ch = '.'; break;
                case Block::WATER: ch = 'w'; break;
                case Block::ACID: ch = '~'; break;
                case Block::SPIKES: ch = '^'; break;
                case Block::PLATFORM: ch = '='; break;
                case Block::SHOOT: ch = 's'; break;
                case Block::BOMB: ch = 'b'; break;
                case Block::SAVE: ch = 'P'; break;
                case Block::WALL: ch = '#'; break;
                }
            }
            line += ch;
        }
        rows.push_back(line);
    }
    const auto put = [&](const Place& place, char ch){
        if (place.bank == seen.bank && place.x >= left && place.x < left + 30 && place.y >= top && place.y < top + 18){
            rows[(size_t)(place.y - top)][(size_t)(place.x - left)] = ch;
        }
    };
    for (const Target& one : targets(seen, true)){
        put(one.place, 'i');
    }
    for (const Target& one : targets(seen, false)){
        put(one.place, 'M');
    }
    for (const Creature& one : seen.creatures){
        put(Place{seen.bank, one.x / 16, one.y / 16}, is_metroid(one.kind) ? 'M' : is_missile_block(one.kind) ? 'D' : hurts(one.kind) ? 'e' : 'o');
    }
    put(middle, 'S');
    if (!seen.ball()){
        put(Place{middle.bank, middle.x, middle.y - 1}, 'S');
    }
    std::string ret = "Columns " + std::to_string(left) + " to " + std::to_string(left + 29) + ", every line begins with its row.\n";
    for (size_t row = 0; row < rows.size(); row++){
        std::string number = std::to_string(top + (int)row);
        number.resize(4, ' ');
        ret += number + rows[row] + "\n";
    }
    return tool_result(
        ret + "S Samus, # wall, . open, = platform to jump through, s breaks when shot, b breaks with a bomb, ~ acid, ^ spikes, w water, P save "
        "point, D door or block for missiles, e enemy, M Metroid, i item, o other things, blank: another area (through a door). Blocks that were "
        "broken a moment ago are drawn as if they were still there."
    );
}

PlayResult Metroid2Expert::moves(const PlayCall& call, PlayConsole& console){
    const ToolInput input(call);
    std::string problem;
    const std::vector<PadStep> steps = input.steps("steps", 24, 900, problem);
    if (!problem.empty()){
        return tool_error(problem);
    }
    const Seen before = look();
    ExactPad pad(console);
    pad.play(steps);
    const Seen seen = look();
    if (!seen.plays()){
        return tool_result("Played. The game is not in play now: look at the picture.");
    }
    return tool_result(
        "Played " + std::to_string(pad.frames()) + " frames. Samus moved " + std::to_string(seen.x - before.x) + " pixels to the right and " +
        std::to_string(seen.y - before.y) + " down" + (seen.total() < before.total() ? " and lost " + std::to_string(before.total() - seen.total()) +
        " energy" : "") + ". " + state(seen) + creatures(seen)
    );
}

PlayResult Metroid2Expert::run(const PlayCall& call, PlayConsole& console){
    if (call.name == "moves"){
        return moves(call, console);
    }
    const Seen seen = look();
    if (!seen.plays()){
        return tool_error("Samus cannot be moved now: the title, a menu or a scene is on the screen. Look at the picture.");
    }
    if (call.name == "area_map"){
        return area_map(call);
    }
    if (call.name == "go_to"){
        return go_to(call, console);
    }
    if (call.name == "fight"){
        return fight(call, console);
    }
    return tool_error("There is no tool of this name.");
}

}


std::unique_ptr<GameExpert> make_metroid2_expert(GameBus& bus, const CartridgeHeader& header){
    if (!header.game_boy || header.title != "METROID2" || header.version != 0){
        return nullptr;
    }
    //  The tables have to be where this program looks for them: a changed game
    //  (a hack) may have moved them.
    for (const auto& table : {std::make_pair(TILE_BANK, COLLISIONS), std::make_pair(TILE_BANK, BLOCK_TILES), std::make_pair(THING_BANK, THINGS)}){
        const std::vector<uint8_t> pointers = bus.read_bank((uint16_t)table.first, table.second, 16);
        for (size_t number = 0; number < 8; number++){
            if (!in_cartridge(word_at(pointers, number * 2))){
                return nullptr;
            }
        }
    }
    return std::make_unique<Metroid2Expert>(bus);
}


}
}
}
