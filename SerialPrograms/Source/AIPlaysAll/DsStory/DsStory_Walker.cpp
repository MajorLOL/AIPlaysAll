/*  AIPlaysAll Auto Story of the DS games: ways over a map
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <stddef.h>
#include <stdint.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <functional>
#include <map>
#include <optional>
#include <queue>
#include <set>
#include <tuple>
#include <utility>
#include <vector>
#include "DsStory_Memory.h"
#include "DsStory_StoryFile.h"
#include "DsStory_Walker.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace DsStory{

namespace{

//  16 is one tile. People on floors that lie further apart don't meet, and a
//  step up or down of more than this is a wall.
const double SAME_FLOOR = 16;
const double HEIGHT_WALL = 20;
const double FLAT = 1.0 / 16;       //  a slope of less than this is none
const uint32_t SNOWBALL = 0x76;     //  what a person looks like who is one

//  In tiles.
const int LONGEST_SLIDE = 64;
const int FASTEST_SLIDE = 3;
const int COST_GRASS = 2;
const int COST_SIGHT = 12;
const int COST_UNKNOWN = 10;    //  a tile of a floor with holes that can't be seen
const int COST_SHORE = 6;

const std::array<Facing, 4> DIRECTIONS = {Facing::UP, Facing::DOWN, Facing::LEFT, Facing::RIGHT};

}



//
//  Legs
//

namespace{

Leg::Kind leg_kind(PathKind kind){
    switch (kind){
    case PathKind::JUMP:    return Leg::Kind::JUMP;
    case PathKind::SLIDE:   return Leg::Kind::SLIDE;
    case PathKind::PUSH:    return Leg::Kind::PUSH;
    case PathKind::PRESS_A: return Leg::Kind::PRESS_A;
    case PathKind::WARP:    return Leg::Kind::WARP;
    case PathKind::HOP:     return Leg::Kind::HOP;
    case PathKind::CASCADE: return Leg::Kind::CASCADE;
    case PathKind::BICYCLE: return Leg::Kind::BICYCLE;
    default:                return Leg::Kind::STEP;
    }
}

//  What the events of a leg mean for whoever plays it.
void look_at_events(Leg& leg){
    bool seen = false;
    for (const PathEntry& event : leg.events){
        seen = seen || (event.kind == PathKind::BATTLE && event.battle.seen_by);
    }
    for (const PathEntry& event : leg.events){
        switch (event.kind){
        case PathKind::MAP:
            //  Only over the border between two maps.
            if (leg.walks() && event.spot.x == leg.to.x && event.spot.z == leg.to.z){
                leg.to = event.spot;
                continue;
            }
            break;
        case PathKind::BATTLE:
            if (event.battle.seen_by){
                continue;
            }
            break;
        case PathKind::MESSAGES:
        case PathKind::QUESTION:        //  HeartGold: "shall we trade numbers?"
            if (seen){
                continue;
            }
            break;
        default:
            break;
        }
        leg.quiet = false;
        leg.must = true;
    }
    leg.gate = leg.must || (!leg.walks() && leg.kind != Leg::Kind::SLIDE);
}

}

std::vector<Leg> legs_of(const StoryPath& path, const StorySpot& from, WorldSide side, size_t first_entry){
    std::vector<Leg> legs;
    PathCursor cursor{from, side};
    const auto begin = [&](const PathEntry& entry, size_t index){
        Leg leg;
        leg.kind = leg_kind(entry.kind);
        leg.side = cursor.side;
        leg.from = cursor.spot;
        leg.to = cursor.spot;
        leg.what = entry;
        leg.entry = index;
        leg.direction = entry.runs.empty() ? entry.direction : entry.runs[0].direction;
        return leg;
    };
    for (size_t c = first_entry; c < path.size(); c++){
        const PathEntry& entry = path[c];
        const bool comes_by_itself =
            !is_done_by_player(entry.kind) ||
            entry.kind == PathKind::CHOOSE_STARTER || entry.kind == PathKind::SHOP ||
            (entry.kind == PathKind::WARP && entry.by_step);
        if (comes_by_itself && !legs.empty()){
            advance(cursor, entry);
            legs.back().events.emplace_back(entry);
            legs.back().after = cursor.spot;
            continue;
        }
        if (entry.kind != PathKind::WALK){
            Leg leg = begin(entry, c);
            advance(cursor, entry);
            leg.to = cursor.spot;
            leg.after = cursor.spot;
            legs.emplace_back(std::move(leg));
            continue;
        }
        cursor.side = entry.side;
        for (const StoryRun& run : entry.runs){
            for (int tile = 0; tile < run.tiles; tile++){
                Leg leg = begin(PathEntry(), c);
                leg.direction = run.direction;
                add_step(cursor.spot, cursor.side, run.direction);
                leg.to = cursor.spot;
                leg.after = cursor.spot;
                legs.emplace_back(std::move(leg));
            }
        }
    }
    for (Leg& leg : legs){
        look_at_events(leg);
    }
    return legs;
}



//
//  Tiles
//

//  The numbers are the game's own, one byte for what a tile does.
namespace TileKind{

bool is_grass(uint8_t behaviour){
    return behaviour == 0x02 || behaviour == 0x03 || behaviour == 0xA6 || behaviour == 0xA7;
}
bool is_water(uint8_t behaviour){
    switch (behaviour){
    case 0x10: case 0x11: case 0x12: case 0x13: case 0x14: case 0x15: case 0x19: case 0x22: case 0x2A:
    case 0x50: case 0x51: case 0x52: case 0x53: case 0x73: case 0x78: case 0x7C:
        return true;
    default:
        return false;
    }
}
bool has_encounters(uint8_t behaviour){
    switch (behaviour){
    case 0x05: case 0x06: case 0x08: case 0x0B: case 0x10: case 0x11: case 0x12: case 0x15:
    case 0x22: case 0x24: case 0x25: case 0x2A: case 0x72: case 0x77: case 0x7B:
        return true;
    default:
        return is_grass(behaviour);
    }
}
bool is_counter(uint8_t behaviour){
    return behaviour == 0x80;
}
bool is_slope(uint8_t behaviour){
    return behaviour == 0xD9 || behaviour == 0xDA;
}
bool blocks(uint8_t behaviour, Facing direction){
    switch (direction){
    case Facing::RIGHT: return behaviour == 0x30 || behaviour == 0x34 || behaviour == 0x36 || behaviour == 0x4A;
    case Facing::LEFT:  return behaviour == 0x31 || behaviour == 0x35 || behaviour == 0x37 || behaviour == 0x4A;
    case Facing::UP:    return behaviour == 0x32 || behaviour == 0x34 || behaviour == 0x35 || behaviour == 0x49;
    case Facing::DOWN:  return behaviour == 0x33 || behaviour == 0x36 || behaviour == 0x37 || behaviour == 0x49;
    }
    return false;
}
int jump_length(uint8_t behaviour, Facing direction){
    switch (direction){
    case Facing::RIGHT: return behaviour == 0x38 ? 2 : behaviour == 0x5D ? 3 : 0;
    case Facing::LEFT:  return behaviour == 0x39 ? 2 : behaviour == 0x5C ? 3 : 0;
    case Facing::UP:    return behaviour == 0x3A ? 2 : behaviour == 0x5A ? 3 : 0;
    case Facing::DOWN:  return behaviour == 0x3B ? 2 : behaviour == 0x5B ? 3 : 0;
    }
    return 0;
}
bool is_ice(uint8_t behaviour){
    return behaviour == 0x20;
}
bool is_moving(uint8_t behaviour){
    switch (behaviour){
    case 0x13:                                              //  a waterfall
    case 0x20:                                              //  ice
    case 0x64: case 0x6E: case 0x67: case 0x6A: case 0x6B:  //  warps that it takes only a step for
    case 0xA5: case 0xA7:                                   //  deep mud
    case 0xD7: case 0xD8: case 0xD9: case 0xDA:             //  ramps and slopes for the bicycle
        return true;
    default:
        return false;
    }
}

bool is_bridge(uint8_t behaviour){
    return behaviour >= 0x71 && behaviour <= 0x7D;
}
bool is_bridge_start(uint8_t behaviour){
    return behaviour == 0x70;
}

}

Facing opposite(Facing direction){
    switch (direction){
    case Facing::UP:    return Facing::DOWN;
    case Facing::DOWN:  return Facing::UP;
    case Facing::LEFT:  return Facing::RIGHT;
    case Facing::RIGHT: return Facing::LEFT;
    }
    return direction;
}
Place next_to(const Place& place, Facing direction, int tiles){
    Place ret = place;
    ret.x += direction == Facing::RIGHT ? tiles : direction == Facing::LEFT ? -tiles : 0;
    ret.z += direction == Facing::DOWN ? tiles : direction == Facing::UP ? -tiles : 0;
    return ret;
}



//
//  Search
//

namespace{

struct Node{
    int x = 0;
    int z = 0;
    double height = 0;
    bool surfing = false;
    bool elevated = false;      //  on a bridge and not below it

    //  Two floors of the same place are two nodes.
    using Key = std::tuple<int, int, int, bool>;
    Key key() const{ return Key(x, z, (int)std::lround(height / 16), surfing); }
};
struct Reached{
    Node node;
    Node::Key before;
    Facing direction = Facing::UP;
    bool jumped = false;
    bool slid = false;
    int cost = 0;
};

class Search{
public:
    Search(const GameMemory& memory, const WaySearch& wanted)
        : m_memory(memory)
        , m_wanted(wanted)
        , m_grid(memory.grid())
    {
        for (const WayGoal& goal : wanted.goals){
            m_goals.emplace(goal.x, goal.z);
        }
        for (const MapObject& object : memory.objects()){
            if (object.id == MapObject::PLAYER || object.id == MapObject::FOLLOWER || object.id == MapObject::CAMERA){
                continue;
            }
            if (!wanted.through_people){
                m_people.emplace(std::make_pair(object.x, object.z), object.height);
                if (object.graphics == SNOWBALL){
                    m_snowballs.emplace(object.x, object.z);
                }
            }
            if (object.trainer != 0 && object.trainer_type != 0 && (!wanted.beaten || !wanted.beaten(object.trainer))){
                look(object);
            }
        }
    }

    //  "nearest": also a tile that is only nearer to a goal.
    std::optional<Way> run(bool nearest){
        Node start;
        start.x = m_wanted.from.x;
        start.z = m_wanted.from.z;
        start.height = m_wanted.height;
        start.surfing = m_wanted.surfing;
        const std::optional<Tile> below = tile(start.x, start.z);
        start.elevated = below && !start.surfing && TileKind::is_bridge(below->behaviour);

        using Entry = std::tuple<int, int, Node::Key>;
        std::priority_queue<Entry, std::vector<Entry>, std::greater<Entry>> open;
        int order = 0;
        m_reached[start.key()] = Reached{start, start.key()};
        open.emplace(0, order++, start.key());

        int best = -1;
        Node::Key best_key = start.key();
        size_t best_goal = 0;
        int best_distance = distance(start);
        std::set<Node::Key> done;
        while (!open.empty()){
            const auto [cost, number, key] = open.top();
            (void)number;
            open.pop();
            if (!done.insert(key).second){
                continue;
            }
            if (!nearest && best >= 0 && cost >= best){
                break;
            }
            const Node node = m_reached[key].node;
            for (const WayGoal& goal : m_wanted.goals){
                if (!nearest && goal.x == node.x && goal.z == node.z && (best < 0 || cost + goal.rest < best)){
                    best = cost + goal.rest;
                    best_key = key;
                    best_goal = goal.index;
                }
            }
            if (nearest && distance(node) < best_distance){
                best_distance = distance(node);
                best = cost;
                best_key = key;
            }
            for (Facing direction : DIRECTIONS){
                Reached next;
                if (!press(node, direction, next)){
                    continue;
                }
                next.cost += cost;
                next.before = key;
                const Node::Key to = next.node.key();
                const auto found = m_reached.find(to);
                if (found != m_reached.end() && found->second.cost <= next.cost){
                    continue;
                }
                open.emplace(next.cost, order++, to);
                m_reached[to] = next;
            }
        }
        if (best < 0){
            return std::nullopt;
        }
        return way_to(start.key(), best_key, best_goal);
    }

private:
    std::optional<Tile> tile(int x, int z){
        const auto found = m_tiles.find({x, z});
        if (found != m_tiles.end()){
            return found->second;
        }
        return m_tiles[{x, z}] = m_memory.tile(x, z);
    }

    //  The tiles that a trainer may look at. It may turn round.
    void look(const MapObject& object){
        for (Facing direction : DIRECTIONS){
            Place place{object.map, object.x, object.z};
            for (int c = 0; c < object.sight; c++){
                place = next_to(place, direction);
                const std::optional<Tile> there = tile(place.x, place.z);
                if (!there || there->blocked){
                    break;
                }
                m_seen.emplace(place.x, place.z);
            }
        }
    }

    bool occupied(const Node& node) const{
        const auto range = m_people.equal_range({node.x, node.z});
        for (auto iter = range.first; iter != range.second; ++iter){
            if (std::abs(iter->second - node.height) < SAME_FLOOR){
                return true;
            }
        }
        return false;
    }

    int distance(const Node& node) const{
        int ret = -1;
        for (const WayGoal& goal : m_wanted.goals){
            const int now = std::abs(goal.x - node.x) + std::abs(goal.z - node.z);
            ret = ret < 0 || now < ret ? now : ret;
        }
        return ret;
    }

    //  Where one press leads.
    bool press(const Node& from, Facing direction, Reached& ret){
        if (m_wanted.no_use.contains({from.x, from.z, direction})){
            return false;
        }
        const std::optional<Tile> here = tile(from.x, from.z);
        const Place place = next_to(Place{0, from.x, from.z}, direction);
        const std::optional<Tile> there = tile(place.x, place.z);
        if (!there || TileKind::blocks(here ? here->behaviour : (uint8_t)0, direction)){
            return false;
        }
        ret.direction = direction;
        ret.node = from;
        ret.cost = 1;

        const int jump = from.surfing ? 0 : TileKind::jump_length(there->behaviour, direction);
        if (jump > 0){
            const Place landing = next_to(Place{0, from.x, from.z}, direction, jump);
            const std::optional<Tile> ground = tile(landing.x, landing.z);
            if (!ground || ground->blocked || TileKind::is_ice(ground->behaviour)){
                return false;
            }
            ret.jumped = true;
            ret.cost = jump;
            return land(ret, landing, *ground);
        }

        if (there->blocked || TileKind::blocks(there->behaviour, opposite(direction))){
            return false;
        }
        const double height = m_memory.height(place.x, place.z, from.height).value_or(from.height);
        if (std::abs(height - from.height) >= HEIGHT_WALL){
            return false;
        }
        if (TileKind::is_ice(there->behaviour) && !from.surfing){
            return slide(ret);
        }
        const bool water = TileKind::is_water(there->behaviour) && !(from.elevated && TileKind::is_bridge(there->behaviour));
        if (water != from.surfing){
            if (water){
                return false;       //  only with Surf
            }
            ret.node.surfing = false;
            ret.cost += COST_SHORE;
        }
        return land(ret, place, *there);
    }

    //  Over ice he goes on until something stops him, or the ice ends. Down a
    //  slope he gets faster and up it slower, and with no speed left he slides
    //  back a tile. With some speed he goes through a snowball.
    bool slide(Reached& ret){
        Node& node = ret.node;
        const Node start = node;
        ret.slid = true;
        ret.cost = 0;
        int speed = 0;
        for (int c = 0; c < LONGEST_SLIDE; c++){
            const std::optional<Tile> here = tile(node.x, node.z);
            const bool on_ice = here && TileKind::is_ice(here->behaviour);
            if (c > 0 && !on_ice){
                break;
            }
            const double up = on_ice && c > 0 ? slope(node, ret.direction) : 0;
            Node next = node;
            bool stops = !next_over(node, ret.direction, next);
            if (!stops && occupied(next)){
                stops = speed == 0 || !m_snowballs.contains({next.x, next.z});
            }
            if (stops && up <= 0){
                break;
            }
            if (stops || (up > 0 && speed == 0)){
                Node back = node;
                if (next_over(node, opposite(ret.direction), back) && !occupied(back)){
                    node = back;
                }
                ret.cost++;
                break;
            }
            speed = std::clamp(speed + (up > 0 ? -1 : up < 0 ? 1 : 0), 0, FASTEST_SLIDE);
            node = next;
            ret.cost++;
        }
        const std::optional<Tile> end = tile(node.x, node.z);
        if (!end || (node.x == start.x && node.z == start.z)){
            return false;
        }
        return TileKind::is_ice(end->behaviour) || land(ret, Place{0, node.x, node.z}, *end);
    }
    bool next_over(const Node& from, Facing direction, Node& to){
        const std::optional<Tile> here = tile(from.x, from.z);
        const Place place = next_to(Place{0, from.x, from.z}, direction);
        const std::optional<Tile> there = tile(place.x, place.z);
        if (
            !there || there->blocked || TileKind::is_water(there->behaviour) ||
            TileKind::blocks(here ? here->behaviour : (uint8_t)0, direction) ||
            TileKind::blocks(there->behaviour, opposite(direction))
        ){
            return false;
        }
        to.x = place.x;
        to.z = place.z;
        to.height = m_memory.height(place.x, place.z, from.height).value_or(from.height);
        return std::abs(to.height - from.height) < HEIGHT_WALL;
    }
    double slope(const Node& node, Facing direction) const{
        const Place on = next_to(Place{0, 0, 0}, direction, 4);
        const std::optional<double> here = m_memory.height(node.x, node.z, node.height);
        const std::optional<double> there = m_memory.height(node.x, node.z, node.height, on.x, on.z);
        const double up = here && there ? *there - *here : 0;
        return std::abs(up) < FLAT ? 0 : up;
    }

    bool land(Reached& ret, const Place& place, const Tile& ground){
        Node& node = ret.node;
        node.x = place.x;
        node.z = place.z;
        node.height = m_memory.height(place.x, place.z, node.height).value_or(node.height);
        node.elevated = TileKind::is_bridge_start(ground.behaviour) || (node.elevated && TileKind::is_bridge(ground.behaviour));
        if (occupied(node)){
            return false;
        }
        const std::pair<int, int> at(node.x, node.z);
        if (!m_goals.contains(at) && (m_wanted.avoid.contains(at) || TileKind::is_moving(ground.behaviour))){
            return false;
        }
        if (TileKind::has_encounters(ground.behaviour) && !node.surfing){
            ret.cost += COST_GRASS;
        }
        if (m_seen.contains(at)){
            ret.cost += COST_SIGHT;
        }
        if (!m_wanted.known.empty() && !m_wanted.known.contains(at)){
            ret.cost += COST_UNKNOWN;
        }
        return true;
    }

    StorySpot spot_of(const Node& node) const{
        uint16_t map = m_grid ? m_grid->map_at(node.x, node.z) : (uint16_t)0xffff;
        return StorySpot{map == 0xffff || map == 0 ? m_wanted.from.map : map, node.x, node.z, std::nullopt};
    }

    Way way_to(const Node::Key& start, Node::Key key, size_t goal) const{
        Way way;
        way.goal = goal;
        while (key != start){
            const Reached& reached = m_reached.at(key);
            Leg leg;
            leg.kind = reached.slid ? Leg::Kind::SLIDE : reached.jumped ? Leg::Kind::JUMP : Leg::Kind::STEP;
            leg.direction = reached.direction;
            leg.what.told = reached.slid;
            leg.from = spot_of(m_reached.at(reached.before).node);
            leg.to = spot_of(reached.node);
            leg.after = leg.to;
            way.legs.emplace_back(std::move(leg));
            key = reached.before;
        }
        std::reverse(way.legs.begin(), way.legs.end());
        return way;
    }

private:
    const GameMemory& m_memory;
    const WaySearch& m_wanted;
    std::optional<MapGrid> m_grid;
    std::set<std::pair<int, int>> m_goals;
    std::multimap<std::pair<int, int>, double> m_people;
    std::set<std::pair<int, int>> m_snowballs;
    std::set<std::pair<int, int>> m_seen;
    std::map<std::pair<int, int>, std::optional<Tile>> m_tiles;
    std::map<Node::Key, Reached> m_reached;
};

}

std::optional<Way> find_way(const GameMemory& memory, const WaySearch& search){
    return Search(memory, search).run(false);
}
std::optional<Way> find_way_towards(const GameMemory& memory, const WaySearch& search){
    return Search(memory, search).run(true);
}


}
}
}
