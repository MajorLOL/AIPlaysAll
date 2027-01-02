/*  Sinnoh Story Generator: walking, warps and who sees the player
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include "World.h"
#include "GameFacts.h"
#include "Tiles.h"

#include <algorithm>
#include <compare>
#include <cstdlib>
#include <functional>
#include <map>
#include <queue>
#include <tuple>
#include <unordered_map>
#include <utility>

namespace PokemonAutomation{
namespace SinnohStoryGen{


enum : int32_t{
    TILE_HEIGHT = 16 * 4096,
    //  A step up or down of this much is a wall.
    HEIGHT_WALL = 20 * 4096,
};
enum : int{
    COST_GRASS = 3,
    COST_SIGHT = 60,
    COST_TRIGGER = 2000,
    COST_FIELD_MOVE = 12,
    COST_PARTS = 8,

    SCRIPT_CUT = 10000,
    SCRIPT_ROCK_SMASH = 10001,
    SCRIPT_STRENGTH = 10002,
    SCRIPT_ROCK_CLIMB = 10003,
    SCRIPT_SURF = 10004,
    SCRIPT_WATERFALL = 10006,

    GFX_BOULDER = 0x54,

    SCRIPT_TRAINERS = 3000,
    SCRIPT_TRAINER_ATTACKS = 3850,
    BG_HIDDEN_ITEM = 2,
};




bool same_floor(int32_t a, int32_t b){
    return std::abs(a - b) < TILE_HEIGHT;
}

bool World::object_at(int x, int z, int32_t y, const Object* self) const{
    for (const Object& object : m_objects){
        if (&object != self && !object.follows() && object.x == x && object.z == z && same_floor(object.y, y)){
            return true;
        }
    }
    return false;
}

bool World::person_at(int x, int z) const{
    return object_at(x, z, m_place.y, nullptr);
}
bool World::person_ahead(Dir dir) const{
    return person_at(m_place.x + DIR_DX[static_cast<int>(dir)], m_place.z + DIR_DZ[static_cast<int>(dir)]);
}

//  Can an object, or its look, go one tile on?
bool World::path_free(const Place& from, Dir dir, const Object* self) const{
    int x = from.x + DIR_DX[static_cast<int>(dir)];
    int z = from.z + DIR_DZ[static_cast<int>(dir)];
    int32_t y;
    bool wall = m_puzzle == Puzzle::Canalave ? !parts_floor(x, z, from.y) : blocked_tile(x, z);
    if (wall || Tiles::blocks(behaviour(from.x, from.z), dir) || Tiles::blocks(behaviour(x, z), opposite(dir))){
        return false;
    }
    if (height(x, z, from.y, y) && std::abs(y - from.y) >= HEIGHT_WALL){
        return false;
    }
    if (m_puzzle == Puzzle::Bags && platinum_block(m_place, x, z)){
        return false;
    }
    return !object_at(x, z, from.y, self);
}


std::vector<Dir> World::looks(const Object& object) const{
    static const char* DIRS[] = {
        "", "", "NSWE", "NSWE", "NS", "WE", "NW", "NE", "SW", "SE", "NSW", "NSE", "NWE", "SWE",
        "N", "S", "W", "E", "NSWE", "NSWE",
    };
    std::string dirs;
    int type = object.movement;
    if (object.event.trainer_type == 2 || (type >= 21 && type <= 44) || object.event.trainer_type > 4){
        dirs = "NSWE";
    }else if (type >= 0 && type <= 19){
        dirs = DIRS[type];
    }else if (type == 20){
        dirs = object.facing == Dir::North || object.facing == Dir::South ? "NS" : "WE";
    }else if (type == 45){
        dirs = "NS";
    }else if (type == 46){
        dirs = "WE";
    }
    std::vector<Dir> ret;
    for (char ch : dirs){
        ret.emplace_back(ch == 'N' ? Dir::North : ch == 'S' ? Dir::South : ch == 'W' ? Dir::West : Dir::East);
    }
    if (ret.empty()){
        ret.emplace_back(object.facing);
    }
    return ret;
}

//  The tiles a trainer looks at, as far as nothing is in the way.
std::vector<std::pair<int, int>> World::sight_of(const Object& object) const{
    std::vector<std::pair<int, int>> ret;
    for (Dir dir : looks(object)){
        Place at;
        at.x = object.x;
        at.z = object.z;
        at.y = object.y;
        for (int i = 0; i < object.event.data0; i++){
            if (!path_free(at, dir, &object)){
                break;
            }
            at.x += DIR_DX[static_cast<int>(dir)];
            at.z += DIR_DZ[static_cast<int>(dir)];
            height(at.x, at.z, at.y, at.y);
            ret.emplace_back(at.x, at.z);
        }
    }
    return ret;
}

bool World::trainer_attacks(){
    m_approaching[0] = m_approaching[1] = -1;
    int seen = 0;
    for (size_t i = 0; i < m_objects.size() && seen < 2; i++){
        const Object& object = m_objects[i];
        int trainer = trainer_of(object);
        if (object.event.trainer_type < 1 || object.event.trainer_type > 8 || trainer == 0 || trainer_beaten(trainer)){
            continue;
        }
        if (!same_floor(object.y, m_place.y)){
            continue;
        }
        const std::vector<Trainer>& trainers = m_decomp->trainers();
        bool pair = static_cast<size_t>(trainer) < trainers.size() && trainers[static_cast<size_t>(trainer)].double_battle;
        if (pair && m_party_size < 2 && !m_partner){
            continue;
        }
        bool sees = false;
        for (const std::pair<int, int>& tile : sight_of(object)){
            sees = sees || (tile.first == m_place.x && tile.second == m_place.z);
        }
        if (!sees){
            continue;
        }
        m_approaching[seen] = static_cast<int>(i);
        seen++;
        if (pair){
            //  The other one of the two has the same trainer.
            for (size_t c = 0; c < m_objects.size(); c++){
                if (c != i && trainer_of(m_objects[c]) == trainer && seen < 2){
                    m_approaching[seen] = static_cast<int>(c);
                    seen++;
                }
            }
            break;
        }
        if (m_party_size < 2 && !m_partner){
            break;
        }
    }
    if (seen == 0){
        return false;
    }
    //  Platinum has more trainers in front of this script.
    const int attacks = is_platinum() ? SCRIPT_TRAINERS + static_cast<int>(m_decomp->trainers().size()) : SCRIPT_TRAINER_ATTACKS;
    run_script(attacks, m_objects[static_cast<size_t>(m_approaching[0])].event.id);
    m_approaching[0] = m_approaching[1] = -1;
    return true;
}


void World::prepare_plan(Plan& plan, const Goal& goal) const{
    auto add = [&](int x, int z, int cost){
        plan.cost[{x, z}] += cost;
    };
    for (size_t i = 0; i < m_objects.size(); i++){
        const Object& object = m_objects[i];
        if (object.follows()){
            continue;
        }
        plan.objects.emplace(
            std::make_pair(object.x, object.z),
            ObjectSpot{object.y, static_cast<int>(i), object.event.script, object.event.gfx}
        );
        if (plan.live){
            continue;
        }
        int trainer = trainer_of(object);
        const bool wanted = object.event.id == goal.object;
        if (object.event.trainer_type >= 1 && object.event.trainer_type <= 8 && trainer != 0 && !trainer_beaten(trainer) && !wanted){
            for (const std::pair<int, int>& tile : sight_of(object)){
                add(tile.first, tile.second, COST_SIGHT);
            }
        }
    }
    if (plan.live){
        return;
    }
    auto triggers = [&](const ZoneEvents& events, bool here){
        for (const CoordEvent& event : events.triggers){
            if (var(event.var) != event.value || (here && event.script == goal.trigger)){
                continue;
            }
            for (int z = event.z; z < event.z + event.length; z++){
                for (int x = event.x; x < event.x + event.width; x++){
                    Place place;
                    place.x = x;
                    place.z = z;
                    if (!here || m_puzzle == Puzzle::None || !parts_step(place)){
                        add(x, z, COST_TRIGGER);
                    }
                }
            }
        }
    };
    triggers(m_events, true);
    for (size_t i = 0; i < m_events.warps.size(); i++){
        if (static_cast<int>(i) != goal.warp){
            plan.warps.emplace(m_events.warps[i].x, m_events.warps[i].z);
        }
    }
    if (m_puzzle == Puzzle::Distortion){
        distortion_plan(plan, goal);
    }
    //  The maps that join this one, as they are before anyone comes there.
    const Matrix& matrix = m_decomp->matrix(m_matrix);
    if (!matrix.has_headers){
        return;
    }
    std::set<int> maps(matrix.headers.begin(), matrix.headers.end());
    for (int id : maps){
        if (id == m_map || id < 0 || static_cast<size_t>(id) >= m_decomp->maps().size()){
            continue;
        }
        const ZoneEvents& events = m_decomp->events(m_decomp->map(id).events);
        triggers(events, false);
        for (const WarpEvent& warp : events.warps){
            plan.warps.emplace(warp.x, warp.z);
        }
        for (const ObjectEvent& event : events.objects){
            if (event.script == 0xffff || (event.flag != 0 && flag(event.flag))){
                continue;
            }
            int32_t y = event.y;
            height(event.x, event.z, event.y, y);
            plan.objects.emplace(std::make_pair(event.x, event.z), ObjectSpot{y, -1, event.script, event.gfx});
        }
    }
}


World::Step World::next_step(const Plan& plan, const Place& from, Dir dir) const{
    Step none;
    const int dx = DIR_DX[static_cast<int>(dir)];
    const int dz = DIR_DZ[static_cast<int>(dir)];
    Step ret;
    if (m_puzzle == Puzzle::Distortion && distortion_step(plan, from, dir, ret)){
        return ret;
    }
    ret.to = from;
    ret.to.x += dx;
    ret.to.z += dz;
    int here = behaviour(from.x, from.z);
    int tile = behaviour(ret.to.x, ret.to.z);

    auto occupied = [&](int x, int z, int32_t y) -> const ObjectSpot*{
        auto range = plan.objects.equal_range({x, z});
        for (auto iter = range.first; iter != range.second; ++iter){
            if (same_floor(iter->second.y, y)){
                return m_puzzle == Puzzle::Snow && snow_gone(iter->second, from.parts) ? nullptr : &iter->second;
            }
        }
        return nullptr;
    };
    auto land_on = [&](Place& place, int at){
        height(place.x, place.z, place.y, place.y, place.parts);
        if (at == Tiles::BRIDGE_START){
            place.elevated = true;
        }else if (!Tiles::is_bridge(at)){
            place.elevated = false;
        }
    };

    if (m_puzzle != Puzzle::None){
        if (parts_push(from, dir, ret.to)){
            ret.kind = Step::Push;
            ret.cost = m_puzzle == Puzzle::Bags ? COST_PARTS : 1;
            return ret;
        }
        if (parts_block(from, ret.to.x, ret.to.z)){
            return none;
        }
    }

    int jump = Tiles::jump_length(tile, dir);
    if (m_puzzle != Puzzle::None && is_platinum()){
        jump = std::max(jump, platinum_jump(ret.to.x, ret.to.z, dir));
    }
    if (jump > 0 && !from.surf){
        ret.to.x = from.x + dx * jump;
        ret.to.z = from.z + dz * jump;
        land_on(ret.to, behaviour(ret.to.x, ret.to.z));
        if (blocked_tile(ret.to.x, ret.to.z) || occupied(ret.to.x, ret.to.z, ret.to.y) != nullptr){
            return none;
        }
        ret.kind = Step::Jump;
        ret.cost = jump;
        ret.length = jump;
        return ret;
    }

    if (Tiles::is_rock_climb(tile, dir)){
        if (from.surf || !can_use(FieldMove::RockClimb)){
            return none;
        }
        land_on(ret.to, tile);
        while (Tiles::is_rock_climb(behaviour(ret.to.x, ret.to.z), dir)){
            ret.to.x += dx;
            ret.to.z += dz;
            ret.length++;
            land_on(ret.to, behaviour(ret.to.x, ret.to.z));
        }
        ret.kind = Step::Talk;
        ret.cost = COST_FIELD_MOVE + ret.length;
        return ret;
    }

    bool wall = m_puzzle != Puzzle::Canalave && blocked_tile(ret.to.x, ret.to.z);
    int32_t y = from.y;
    height(ret.to.x, ret.to.z, from.y, y, from.parts);
    bool surfable = Tiles::is_surfable(tile) && !(from.elevated && Tiles::is_bridge(tile));

    if (from.surf && tile == Tiles::WATERFALL){
        if (dir != Dir::North && dir != Dir::South){
            return none;
        }
        if (dir == Dir::North && !can_use(FieldMove::Waterfall)){
            return none;
        }
        while (behaviour(ret.to.x, ret.to.z) == Tiles::WATERFALL){
            land_on(ret.to, Tiles::WATERFALL);
            ret.to.x += dx;
            ret.to.z += dz;
            ret.length++;
        }
        land_on(ret.to, behaviour(ret.to.x, ret.to.z));
        ret.kind = dir == Dir::North ? Step::Talk : Step::Walk;
        ret.cost = COST_FIELD_MOVE + ret.length;
        return ret;
    }

    if (wall || Tiles::blocks(here, dir) || Tiles::blocks(tile, opposite(dir))){
        return none;
    }
    if (std::abs(y - from.y) >= HEIGHT_WALL && !(surfable && !from.surf)){
        return none;
    }
    ret.to.y = y;

    const ObjectSpot* object = occupied(ret.to.x, ret.to.z, y);
    if (object != nullptr){
        bool away =
            (object->script == SCRIPT_CUT && can_use(FieldMove::Cut)) ||
            (object->script == SCRIPT_ROCK_SMASH && can_use(FieldMove::RockSmash));
        if (!away || from.surf){
            return none;
        }
        ret.kind = Step::Talk;
        ret.cost = COST_FIELD_MOVE;
        land_on(ret.to, tile);
        return ret;
    }

    if (surfable && !from.surf){
        if (!can_use(FieldMove::Surf) || from.elevated){
            return none;
        }
        ret.kind = Step::Talk;
        ret.cost = COST_FIELD_MOVE;
        land_on(ret.to, tile);
        ret.to.surf = true;
        return ret;
    }
    if (from.surf && !surfable){
        ret.to.surf = false;
        ret.cost = 3;
    }
    if (from.elevated && !m_bike){
        if (Tiles::is_bike_bridge_ns(tile) || Tiles::is_bike_bridge_ew(tile)){
            return none;
        }
    }
    if (tile == Tiles::BIKE_SLOPE_TOP || tile == Tiles::BIKE_SLOPE_BOTTOM){
        if (on_ds() && dir == Dir::South){
            //  Down the mud he slides, also on foot, to below it.
            while (tile == Tiles::BIKE_SLOPE_TOP || tile == Tiles::BIKE_SLOPE_BOTTOM){
                land_on(ret.to, tile);
                ret.to.x += dx;
                ret.to.z += dz;
                ret.length++;
                ret.cost++;
                tile = behaviour(ret.to.x, ret.to.z);
            }
            land_on(ret.to, tile);
            if (blocked_tile(ret.to.x, ret.to.z) || occupied(ret.to.x, ret.to.z, ret.to.y) != nullptr){
                return none;
            }
            ret.kind = Step::Walk;
            return ret;
        }
        if (!m_bike){
            return none;
        }
    }
    if (tile == Tiles::BIKE_RAMP_EAST || tile == Tiles::BIKE_RAMP_WEST){
        return none;
    }
    land_on(ret.to, tile);
    ret.kind = Step::Walk;
    //  In a real step the script does this.
    if (m_puzzle != Puzzle::None && !plan.live && parts_step(ret.to)){
        ret.cost = COST_PARTS;
    }

    if (m_puzzle == Puzzle::Snow && tile == Tiles::ICE){
        const std::vector<Place> slide = snow_slide(plan, ret.to, dir);
        ret.to = slide.back();
        ret.length = static_cast<int>(slide.size());
        ret.cost += ret.length;
        return ret;
    }

    //  Over ice: on, until something stops the player.
    while (tile == Tiles::ICE){
        Place next = ret.to;
        next.x += dx;
        next.z += dz;
        int next_tile = behaviour(next.x, next.z);
        int32_t next_y = ret.to.y;
        height(next.x, next.z, ret.to.y, next_y, next.parts);
        if (
            blocked_tile(next.x, next.z) || Tiles::blocks(next_tile, opposite(dir)) ||
            std::abs(next_y - ret.to.y) >= HEIGHT_WALL || occupied(next.x, next.z, next_y) != nullptr
        ){
            break;
        }
        land_on(next, next_tile);
        ret.to = next;
        ret.length++;
        ret.cost++;
        tile = next_tile;
    }
    return ret;
}


World::Around::Around(const World& world, const std::function<bool(const Object&)>& gone)
    : m_world(world)
    , m_plan(std::make_unique<Plan>())
{
    world.prepare_plan(*m_plan, Goal());
    if (!gone){
        return;
    }
    for (auto iter = m_plan->objects.begin(); iter != m_plan->objects.end();){
        const int index = iter->second.index;
        if (index >= 0 && gone(world.m_objects[static_cast<size_t>(index)])){
            iter = m_plan->objects.erase(iter);
        }else{
            ++iter;
        }
    }
}
World::Around::~Around() = default;

World::Around::Press World::Around::press(const Place& from, Dir dir) const{
    const Step step = m_world.next_step(*m_plan, from, dir);
    Press ret;
    ret.to = step.to;
    ret.length = step.length;
    switch (step.kind){
    case Step::None:    ret.kind = Press::None; break;
    case Step::Walk:    ret.kind = Press::Walk; break;
    case Step::Jump:    ret.kind = Press::Jump; break;
    case Step::Talk:    ret.kind = Press::Talk; break;
    case Step::Push:
    case Step::Boulder: ret.kind = Press::Push; break;
    }
    return ret;
}
bool World::Around::trigger_at(int x, int z) const{
    auto found = m_plan->cost.find({x, z});
    return found != m_plan->cost.end() && found->second >= COST_TRIGGER;
}
bool World::Around::warp_at(int x, int z) const{
    return m_plan->warps.count({x, z}) != 0;
}

std::vector<World::Watcher> World::watchers() const{
    std::vector<Watcher> ret;
    for (const Object& object : m_objects){
        const int trainer = trainer_of(object);
        if (object.event.trainer_type < 1 || object.event.trainer_type > 8 || trainer == 0 || trainer_beaten(trainer)){
            continue;
        }
        Watcher add;
        add.trainer = trainer;
        add.object = object.event.id;
        add.x = object.x;
        add.z = object.z;
        add.range = object.event.data0;
        add.looks = looks(object);
        add.sees = sight_of(object);
        ret.emplace_back(std::move(add));
    }
    return ret;
}

void World::forget_past(){
    m_watch = nullptr;
    m_happenings.clear();
    m_happenings.shrink_to_fit();
    m_footsteps.clear();
    m_footsteps.shrink_to_fit();
    m_battles.clear();
    m_battles.shrink_to_fit();
    m_journal = Journal();
}


struct PlaceKey{
    uint64_t place;
    uint32_t parts;
    bool operator==(const PlaceKey&) const = default;
    auto operator<=>(const PlaceKey&) const = default;
};
struct PlaceHash{
    size_t operator()(const PlaceKey& key) const{
        uint64_t mixed = (key.place ^ (static_cast<uint64_t>(key.parts) << 17)) * 0x9E3779B97F4A7C15u;
        return static_cast<size_t>(mixed ^ (mixed >> 29));
    }
};
PlaceKey place_key(const Place& place){
    uint64_t level = static_cast<uint64_t>((place.y / (TILE_HEIGHT / 2)) & 0xffff);
    return PlaceKey{
        (static_cast<uint64_t>(place.x & 0xffff) << 48) | (static_cast<uint64_t>(place.z & 0xffff) << 32) |
        (level << 8) | (place.surf ? 2u : 0u) | (place.elevated ? 1u : 0u),
        place.parts
    };
}

bool World::make_path(const Goal& goal, std::vector<PathStep>& path, int* total) const{
    Plan plan;
    prepare_plan(plan, goal);

    struct Node{
        Place place;
        int cost = 0;
        PlaceKey before = {};
        PathStep step;
        bool closed = false;
    };
    std::unordered_map<PlaceKey, Node, PlaceHash> nodes;
    using Entry = std::pair<int, PlaceKey>;
    std::priority_queue<Entry, std::vector<Entry>, std::greater<Entry>> open;

    const PlaceKey start = place_key(m_place);
    nodes[start].place = m_place;
    open.emplace(0, start);
    while (!open.empty()){
        const PlaceKey key = open.top().second;
        open.pop();
        Node node = nodes[key];
        if (node.closed){
            continue;
        }
        nodes[key].closed = true;
        if (goal.here(node.place)){
            path.clear();
            PlaceKey at = key;
            while (!(at == start)){
                const Node& back = nodes[at];
                path.emplace_back(back.step);
                at = back.before;
            }
            std::reverse(path.begin(), path.end());
            if (total != nullptr){
                *total = node.cost;
            }
            return true;
        }
        //  A warp that works on the step ends the way, unless it is the goal.
        if (!(key == start) && plan.warps.count({node.place.x, node.place.z}) != 0){
            if (m_puzzle == Puzzle::Distortion || Tiles::warps_on_step(behaviour(node.place.x, node.place.z))){
                continue;
            }
        }
        for (int d = 0; d < 4; d++){
            Dir dir = static_cast<Dir>(d);
            Step step = next_step(plan, node.place, dir);
            if (step.kind == Step::None){
                continue;
            }
            int cost = node.cost + step.cost;
            if (Tiles::is_grass(behaviour(step.to.x, step.to.z))){
                cost += COST_GRASS;
            }
            //  What a slide or a jump passes counts too.
            int touched = step.kind == Step::Jump ? 1 : step.length;
            for (int i = 0; i < touched; i++){
                auto iter = plan.cost.find({
                    step.to.x - DIR_DX[d] * i, step.to.z - DIR_DZ[d] * i
                });
                if (iter != plan.cost.end()){
                    cost += iter->second;
                }
            }
            const PlaceKey next = place_key(step.to);
            auto iter = nodes.find(next);
            if (iter != nodes.end() && (iter->second.closed || iter->second.cost <= cost)){
                continue;
            }
            Node& add = nodes[next];
            add.place = step.to;
            add.cost = cost;
            add.before = key;
            add.step.dir = dir;
            add.step.kind = step.kind;
            add.step.to = step.to;
            open.emplace(cost, next);
        }
    }
    return false;
}

//  The same search with the places of the boulders in it.
bool World::make_boulder_path(const Goal& goal, std::vector<PathStep>& path, int* total) const{
    if (!can_use(FieldMove::Strength)){
        return false;
    }
    Plan plan;
    prepare_plan(plan, goal);
    //  The boulders leave the plan: here they are part of the state.
    std::vector<std::pair<int, int>> boulders;
    std::vector<int32_t> levels;
    for (auto iter = plan.objects.begin(); iter != plan.objects.end();){
        if (iter->second.gfx == GFX_BOULDER && iter->second.index >= 0){
            boulders.emplace_back(iter->first);
            levels.emplace_back(iter->second.y);
            iter = plan.objects.erase(iter);
        }else{
            ++iter;
        }
    }
    if (boulders.empty()){
        return false;
    }

    using Key = std::pair<PlaceKey, std::vector<std::pair<int, int>>>;
    struct Node{
        Place place;
        int cost = 0;
        const Key* before = nullptr;
        PathStep step;
        bool closed = false;
        size_t number = 0;
    };
    std::map<Key, Node> nodes;
    //  Of two that cost the same, the one that was found first: never the order of
    //  their addresses, which is another one on every system.
    using Entry = std::tuple<int, size_t, const Key*>;
    std::priority_queue<Entry, std::vector<Entry>, std::greater<Entry>> open;
    auto start = nodes.emplace(Key{place_key(m_place), boulders}, Node()).first;
    start->second.place = m_place;
    open.emplace(0, size_t(0), &start->first);

    auto boulder_at = [&](const Key& key, int x, int z, int32_t y){
        for (size_t i = 0; i < key.second.size(); i++){
            if (key.second[i].first == x && key.second[i].second == z && same_floor(levels[i], y)){
                return static_cast<int>(i);
            }
        }
        return -1;
    };
    auto add = [&](const Key& from, Key&& next, const Place& place, const PathStep& step, int cost){
        auto [iter, fresh] = nodes.emplace(std::move(next), Node());
        Node& node = iter->second;
        if (fresh){
            node.number = nodes.size();
        }
        if (node.closed || (node.before != nullptr && node.cost <= cost) || &iter->first == &start->first){
            return;
        }
        node.place = place;
        node.cost = cost;
        node.before = &from;
        node.step = step;
        open.emplace(cost, node.number, &iter->first);
    };

    while (!open.empty() && nodes.size() < 4000000){
        const Key& key = *std::get<2>(open.top());
        open.pop();
        Node& node = nodes.find(key)->second;
        if (node.closed){
            continue;
        }
        node.closed = true;
        const Place place = node.place;
        const int cost = node.cost;
        if (goal.here(place)){
            path.clear();
            const Key* at = &key;
            while (at != &start->first){
                const Node& back = nodes.find(*at)->second;
                path.emplace_back(back.step);
                at = back.before;
            }
            std::reverse(path.begin(), path.end());
            if (total != nullptr){
                *total = cost;
            }
            return true;
        }
        if (&key != &start->first && plan.warps.count({place.x, place.z}) != 0){
            if (Tiles::warps_on_step(behaviour(place.x, place.z))){
                continue;
            }
        }
        for (int d = 0; d < 4; d++){
            Dir dir = static_cast<Dir>(d);
            Step step = next_step(plan, place, dir);
            if (step.kind == Step::None){
                continue;
            }
            PathStep made;
            made.dir = dir;
            made.kind = step.kind;
            made.to = step.to;
            int boulder = boulder_at(key, step.to.x, step.to.z, step.to.y);
            if (boulder >= 0){
                if (step.kind != Step::Walk || step.length != 1 || place.surf){
                    continue;
                }
                const size_t index = static_cast<size_t>(boulder);
                Place at;
                at.x = step.to.x;
                at.z = step.to.z;
                at.y = levels[index];
                const int x = at.x + DIR_DX[d];
                const int z = at.z + DIR_DZ[d];
                int32_t y = at.y;
                bool wall = blocked_tile(x, z) || Tiles::blocks(behaviour(at.x, at.z), dir) || Tiles::blocks(behaviour(x, z), opposite(dir));
                if (wall || (height(x, z, at.y, y) && std::abs(y - at.y) >= HEIGHT_WALL) || boulder_at(key, x, z, at.y) >= 0){
                    continue;
                }
                auto range = plan.objects.equal_range({x, z});
                bool taken = false;
                for (auto iter = range.first; iter != range.second; ++iter){
                    taken = taken || same_floor(iter->second.y, at.y);
                }
                if (taken){
                    continue;
                }
                Key next = key;
                next.second[index] = {x, z};
                made.kind = Step::Boulder;
                made.to = place;
                add(key, std::move(next), place, made, cost + 3);
                continue;
            }
            int more = step.cost;
            if (Tiles::is_grass(behaviour(step.to.x, step.to.z))){
                more += COST_GRASS;
            }
            auto iter = plan.cost.find({step.to.x, step.to.z});
            if (iter != plan.cost.end()){
                more += iter->second;
            }
            Key next = key;
            next.first = place_key(step.to);
            add(key, std::move(next), step.to, made, cost + more);
        }
    }
    return false;
}

bool World::can_reach(const Goal& goal) const{
    std::vector<PathStep> path;
    return make_path(goal, path, nullptr);
}
int World::distance(const Goal& goal) const{
    std::vector<PathStep> path;
    int cost;
    return make_path(goal, path, &cost) ? cost : -1;
}


void World::followers_to(const Place& place){
    for (Object& object : m_objects){
        if (object.follows()){
            object.facing = m_facing;
            set_object_place(object, place.x, place.z, place.y);
        }
    }
}

//  After a step: the border, what starts by itself, triggers, warps.
bool World::after_step(){
    int header = header_at(m_place.x, m_place.z);
    if (header >= 0 && header != m_map){
        cross_border(header);
    }
    m_journal.tiles++;
    m_footsteps.emplace_back(Footstep{m_map, m_place.x, m_place.z});
    if (map().encounters >= 0 && Tiles::has_encounters(behaviour(m_place.x, m_place.z))){
        m_journal.wild_tiles[m_map]++;
    }
    if (m_puzzle == Puzzle::Canalave && parts_step(m_place)){
        m_footsteps.emplace_back(Footstep{m_map, m_place.x, m_place.z});
        happened(Happening::Push).count = 1;
    }
    if (m_puzzle == Puzzle::Distortion && distortion_arrive()){
        settle();
        return true;
    }
    if (settle()){
        return true;
    }
    for (const CoordEvent& event : m_events.triggers){
        if (
            m_place.x >= event.x && m_place.x < event.x + event.width &&
            m_place.z >= event.z && m_place.z < event.z + event.length && var(event.var) == event.value
        ){
            int script = event.script;
            if (m_trace != nullptr){
                *m_trace << "  trigger " << script << " at " << where() << "\n";
            }
            happened(Happening::Trigger, script);
            run_script(script);
            settle();
            return true;
        }
    }
    int warp = warp_at(m_place.x, m_place.z);
    if (warp >= 0 && Tiles::warps_on_step(behaviour(m_place.x, m_place.z))){
        int tile = behaviour(m_place.x, m_place.z);
        Dir dir = m_facing;
        if (tile == 0x64 || tile == 0x6E){
            dir = Dir::North;
        }else if (tile == Tiles::ESCALATOR_FLIP){
            dir = opposite(m_facing);
        }
        happened(Happening::Warp, 0, 0, warp);
        follow_warp(static_cast<size_t>(warp), dir);
        settle();
        return true;
    }
    return false;
}

bool World::settle(){
    bool ret = false;
    for (int i = 0; !m_hall_of_fame; i++){
        if (i > 100){
            throw WorldError(where() + ": its on-frame scripts never end");
        }
        const InitScripts& init = m_decomp->init_scripts(map().init_scripts);
        int script = -1;
        for (const FrameScript& frame : init.on_frame){
            if (var(frame.var) == value(frame.value)){
                script = frame.script;
                break;
            }
        }
        if (script >= 0){
            happened(Happening::Scene, script);
            run_script(script);
            ret = true;
            continue;
        }
        if (trainer_attacks()){
            ret = true;
            continue;
        }
        return ret;
    }
    return ret;
}


World::Moved World::press(Dir dir){
    if (m_watch){
        m_watch(*this);
    }
    m_facing = dir;
    const int dx = DIR_DX[static_cast<int>(dir)];
    const int dz = DIR_DZ[static_cast<int>(dir)];

    Moved moved = Moved::Blocked;
    if (m_puzzle == Puzzle::Distortion && distortion_press(dir, moved)){
        return moved;
    }

    //  Doors, mats and stairs: against the wall.
    if (blocked_tile(m_place.x + dx, m_place.z + dz)){
        int warp = warp_at(m_place.x + dx, m_place.z + dz);
        if (warp < 0 || behaviour(m_place.x + dx, m_place.z + dz) != Tiles::DOOR){
            warp = warp_at(m_place.x, m_place.z);
            if (warp >= 0 && !Tiles::warps_towards(behaviour(m_place.x, m_place.z), dir)){
                warp = -1;
            }
        }
        if (warp >= 0){
            happened(Happening::Warp, 0, 1, warp);
            follow_warp(static_cast<size_t>(warp), dir);
            settle();
            return Moved::Warped;
        }
    }

    //  A boulder that Strength can move.
    if (m_strength && !m_place.surf){
        for (Object& object : m_objects){
            if (
                object.event.gfx == GFX_BOULDER && object.x == m_place.x + dx && object.z == m_place.z + dz &&
                same_floor(object.y, m_place.y)
            ){
                Place at;
                at.x = object.x;
                at.z = object.z;
                at.y = object.y;
                if (path_free(at, dir, &object)){
                    set_object_place(object, object.x + dx, object.z + dz, object.y);
                    happened(Happening::Push);
                    return Moved::Walked;
                }
                if (m_puzzle == Puzzle::Distortion && distortion_pit(at.x + dx, at.z + dz) != nullptr){
                    object.x += dx;
                    object.z += dz;
                    happened(Happening::Push);
                    distortion_drop(object.event.id, dir);
                    return Moved::Walked;
                }
                return Moved::Blocked;
            }
        }
    }

    Plan plan;
    plan.live = true;
    prepare_plan(plan, Goal());
    Step step = next_step(plan, m_place, dir);
    if (step.kind == Step::None || step.kind == Step::Talk){
        return Moved::Blocked;
    }
    if (step.kind == Step::Push && step.length > 1){
        //  Rides along with a part of the puzzle.
        m_place = step.to;
        happened(Happening::Push);
        m_journal.tiles++;
        return Moved::Walked;
    }
    if (step.kind == Step::Walk && step.length > 1){
        //  Ice, or down a waterfall: tile by tile.
        Place end = step.to;
        if (m_puzzle == Puzzle::Snow){
            Place first = m_place;
            first.x += dx;
            first.z += dz;
            height(first.x, first.z, first.y, first.y);
            slide_on_snow(snow_slide(plan, first, dir));
            return Moved::Walked;
        }
        const size_t slide = m_happenings.size();
        happened(Happening::Walk, 0, 0, 1);
        while (m_place.x != end.x || m_place.z != end.z){
            followers_to(m_place);
            m_place.x += dx;
            m_place.z += dz;
            height(m_place.x, m_place.z, m_place.y, m_place.y);
            m_happenings[slide].count++;
            m_happenings[slide].x = m_place.x;
            m_happenings[slide].z = m_place.z;
            m_happenings[slide].place = m_place;
            int map = m_map;
            if (after_step()){
                return map == m_map ? Moved::Event : Moved::Warped;
            }
        }
        m_place = end;
        m_happenings[slide].place = m_place;
        return Moved::Walked;
    }
    followers_to(m_place);
    const int tiles = std::abs(step.to.x - m_place.x) + std::abs(step.to.z - m_place.z);
    m_place = step.to;
    //  On the DS a push that counts a tile is the platform that takes him along.
    happened(step.kind == Step::Push ? Happening::Push : Happening::Walk, 0, step.kind == Step::Push && on_ds() ? 0 : tiles);
    int matrix = m_matrix;
    if (after_step()){
        return matrix == m_matrix ? Moved::Event : Moved::Warped;
    }
    return Moved::Walked;
}


int World::interact(){
    if (m_watch){
        m_watch(*this);
    }
    if (m_puzzle == Puzzle::Distortion && m_place.parts != 0){
        return distortion_interact();
    }
    const int d = static_cast<int>(m_facing);
    int x = m_place.x + DIR_DX[d];
    int z = m_place.z + DIR_DZ[d];
    int object_x = x;
    int object_z = z;
    if (behaviour(x, z) == Tiles::TABLE){
        object_x += DIR_DX[d];
        object_z += DIR_DZ[d];
    }
    m_journal.talks++;
    for (const Object& object : m_objects){
        if (object.x != object_x || object.z != object_z || !same_floor(object.y, m_place.y)){
            continue;
        }
        int script = object.event.trainer_type == 9 ? 0 : object.event.script;
        happened(Happening::Press, script, 0, object.event.id);
        run_script(script, object.event.id);
        settle();
        return script;
    }
    for (const BgEvent& event : m_events.signs){
        if (event.x != x || event.z != z){
            continue;
        }
        if (event.kind == BG_HIDDEN_ITEM){
            if (flag(HIDDEN_ITEM_FLAGS + event.script - 8000)){
                continue;
            }
        }else{
            //  0 north, 1 east, 2 west, 3 south, 4 all, 5 west and east, 6 north and south.
            bool right = event.facing == 4;
            switch (m_facing){
            case Dir::North: right = right || event.facing == 0 || event.facing == 6; break;
            case Dir::South: right = right || event.facing == 3 || event.facing == 6; break;
            case Dir::West:  right = right || event.facing == 2 || event.facing == 5; break;
            case Dir::East:  right = right || event.facing == 1 || event.facing == 5; break;
            }
            if (!right){
                continue;
            }
        }
        happened(Happening::Press, event.script);
        run_script(event.script);
        settle();
        return event.script;
    }
    int tile = behaviour(x, z);
    int script = -1;
    if (tile == Tiles::WATERFALL && m_place.surf){
        script = SCRIPT_WATERFALL;
    }else if (Tiles::is_rock_climb(tile, m_facing)){
        script = SCRIPT_ROCK_CLIMB;
    }else if (Tiles::is_surfable(tile) && !m_place.surf && !m_place.elevated && badge(on_ds() ? m_decomp->facts()->surf_badge() : 3)){
        script = SCRIPT_SURF;
    }else if (tile == Tiles::PC && m_facing == Dir::North){
        script = 2018;
    }
    if (script >= 0){
        happened(Happening::Press, script);
        run_script(script);
        settle();
    }
    return script;
}


bool World::walk(const Goal& goal, bool replan){
    const int matrix = m_matrix;
    for (int tries = 0; tries < 300; tries++){
        if (goal.here(m_place)){
            return true;
        }
        std::vector<PathStep> path;
        if (!make_path(goal, path, nullptr) && !make_boulder_path(goal, path, nullptr)){
            throw WorldError(where() + ": no way to " + goal.text);
        }
        bool again = false;
        for (const PathStep& step : path){
            if (step.kind == Step::Talk){
                face(step.dir);
                Place before = m_place;
                if (interact() < 0){
                    throw WorldError(where() + ": nothing there on the way to " + goal.text);
                }
                if (before.x == m_place.x && before.z == m_place.z && before.surf == m_place.surf){
                    //  The tree or the rock is gone: on.
                    if (object_at(step.to.x, step.to.z, step.to.y, nullptr)){
                        throw WorldError(where() + ": still in the way to " + goal.text);
                    }
                }
                again = true;
                break;
            }
            if (step.kind == Step::Boulder && !m_strength){
                face(step.dir);
                interact();
                if (!m_strength){
                    throw WorldError(where() + ": the boulder does not give way");
                }
            }
            Moved moved = press(step.dir);
            if (moved == Moved::Walked && m_place.parts == step.to.parts && m_place.x == step.to.x && m_place.z == step.to.z){
                continue;
            }
            if (moved == Moved::Blocked){
                throw WorldError(where() + ": blocked on the way to " + goal.text);
            }
            again = true;
            break;
        }
        if (m_matrix != matrix){
            return false;
        }
        if (again && !replan){
            return goal.here(m_place);
        }
    }
    throw WorldError(where() + ": never gets to " + goal.text);
}

void World::walk_to(int x, int z){
    Goal goal;
    goal.text = "tile (" + std::to_string(x) + ", " + std::to_string(z) + ")";
    goal.here = [=](const Place& place){ return place.x == x && place.z == z; };
    if (!walk(goal)){
        throw WorldError(where() + ": led away from " + goal.text);
    }
}

void World::walk_to_map(int map){
    if (m_map == map){
        return;
    }
    Goal goal;
    goal.text = m_decomp->map(map).name;
    if (m_decomp->map(map).matrix != m_matrix || !m_decomp->matrix(m_matrix).has_headers){
        throw WorldError(where() + ": " + goal.text + " does not join this map");
    }
    goal.here = [=, this](const Place& place){ return header_at(place.x, place.z) == map; };
    if (!walk(goal)){
        throw WorldError(where() + ": led away from " + goal.text);
    }
}

void World::talk_to(int local_id, bool press){
    for (int tries = 0; tries < 20; tries++){
        const Object* target = find_object(local_id);
        if (target == nullptr){
            throw WorldError(where() + ": nobody with number " + std::to_string(local_id));
        }
        const int x = target->x;
        const int z = target->z;
        const int32_t y = target->y;
        //  The places next to it, over a table if there is one.
        auto direction = [=, this](const Place& place, Dir& dir){
            if (side(m_map, place) != DistortionWorld::Ground){
                return distortion_looks_at(place, Place{x, z, y}, dir);
            }
            for (int d = 0; d < 4; d++){
                int tx = place.x + DIR_DX[d];
                int tz = place.z + DIR_DZ[d];
                if (behaviour(tx, tz) == Tiles::TABLE){
                    tx += DIR_DX[d];
                    tz += DIR_DZ[d];
                }
                if (tx == x && tz == z && same_floor(place.y, y)){
                    dir = static_cast<Dir>(d);
                    return true;
                }
            }
            return false;
        };
        Goal goal;
        goal.text = "object " + std::to_string(local_id) + " at (" + std::to_string(x) + ", " + std::to_string(z) + ")";
        goal.here = [=](const Place& place){
            Dir dir;
            return direction(place, dir);
        };
        if (!walk(goal)){
            throw WorldError(where() + ": led away from " + goal.text);
        }
        target = find_object(local_id);
        if (target == nullptr){
            throw WorldError(where() + ": " + goal.text + " left");
        }
        if (target->x != x || target->z != z){
            continue;
        }
        if (!press){
            return;
        }
        Dir dir = Dir::North;
        direction(m_place, dir);
        face(dir);
        interact();
        return;
    }
    throw WorldError(where() + ": never gets to object " + std::to_string(local_id));
}

void World::talk_to_tile(int x, int z){
    int facing = 4;
    bool found = false;
    for (const BgEvent& event : m_events.signs){
        if (event.x == x && event.z == z && !found){
            facing = event.kind == BG_HIDDEN_ITEM ? 4 : event.facing;
            found = true;
        }
    }
    auto direction = [=](const Place& place, Dir& dir){
        static const char* SIDES[] = {"N", "E", "W", "S", "NSWE", "WE", "NS"};
        std::string sides = facing >= 0 && facing <= 6 ? SIDES[facing] : "NSWE";
        for (int d = 0; d < 4; d++){
            if (sides.find("NSWE"[d]) == std::string::npos){
                continue;
            }
            if (place.x + DIR_DX[d] == x && place.z + DIR_DZ[d] == z){
                dir = static_cast<Dir>(d);
                return true;
            }
        }
        return false;
    };
    Goal goal;
    goal.text = "the thing at (" + std::to_string(x) + ", " + std::to_string(z) + ")";
    goal.here = [=](const Place& place){
        Dir dir;
        return direction(place, dir);
    };
    if (!walk(goal)){
        throw WorldError(where() + ": led away from " + goal.text);
    }
    Dir dir = Dir::North;
    direction(m_place, dir);
    face(dir);
    if (interact() < 0){
        throw WorldError(where() + ": nothing happens at " + goal.text);
    }
}

void World::step_on_trigger(int script){
    std::vector<CoordEvent> tiles;
    for (const CoordEvent& event : m_events.triggers){
        if (event.script == script && var(event.var) == event.value){
            tiles.emplace_back(event);
        }
    }
    if (tiles.empty()){
        throw WorldError(where() + ": trigger " + std::to_string(script) + " does not wait here now");
    }
    Goal goal;
    goal.text = "trigger " + std::to_string(script);
    goal.trigger = script;
    goal.here = [=](const Place& place){
        for (const CoordEvent& event : tiles){
            if (
                place.x >= event.x && place.x < event.x + event.width && place.z >= event.z && place.z < event.z + event.length
            ){
                return true;
            }
        }
        return false;
    };
    if (goal.here(m_place)){
        throw WorldError(where() + ": already on " + goal.text + "; step off it first");
    }
    const int key = m_map * 0x10000 + script;
    m_scripts_run.erase(key);
    for (int tries = 0; tries < 50; tries++){
        walk(goal, false);
        if (m_scripts_run.count(key) != 0){
            return;
        }
    }
    throw WorldError(where() + ": " + goal.text + " did not start");
}

void World::enter_warp(size_t index){
    if (index >= m_events.warps.size()){
        throw WorldError(where() + ": no warp " + std::to_string(index));
    }
    const WarpEvent warp = m_events.warps[index];
    const int warps = m_warps_taken;
    const int map = m_map;
    const int tile = behaviour(warp.x, warp.z);
    Goal goal;
    goal.text = "warp " + std::to_string(index);
    goal.warp = static_cast<int>(index);
    Dir push = Dir::North;
    bool pushes = true;
    if (tile == Tiles::DOOR){
        goal.here = [=](const Place& place){ return place.x == warp.x && place.z == warp.z + 1; };
    }else{
        goal.here = [=](const Place& place){ return place.x == warp.x && place.z == warp.z; };
        if (Tiles::warps_on_step(tile)){
            pushes = false;
        }else if (Tiles::warps_towards(tile, Dir::South)){
            push = Dir::South;
        }else if (Tiles::warps_towards(tile, Dir::West)){
            push = Dir::West;
        }else if (Tiles::warps_towards(tile, Dir::East)){
            push = Dir::East;
        }else{
            throw WorldError(where() + ": warp " + std::to_string(index) + " has a tile that does not warp (" + std::to_string(tile) + ")");
        }
    }
    if (!pushes && goal.here(m_place)){
        //  Came out of it: a step off and on again.
        for (int d = 0; d < 4 && goal.here(m_place); d++){
            press(static_cast<Dir>(d));
        }
    }
    for (int tries = 0; tries < 50; tries++){
        const size_t maps = m_journal.maps.size();
        bool there = walk(goal, false);
        if (m_warps_taken != warps){
            return;
        }
        if (m_map != map || m_journal.maps.size() != maps){
            if (m_matrix == m_decomp->map(map).matrix && m_map == map){
                continue;
            }
            return;
        }
        if (there && pushes){
            if (press(push) == Moved::Warped){
                return;
            }
        }
    }
    throw WorldError(where() + ": " + goal.text + " did not work");
}

void World::enter(int map){
    if (m_puzzle == Puzzle::Distortion){
        distortion_enter(map, WayDown());
        return;
    }
    int best = -1;
    size_t index = 0;
    for (int boulders = 0; boulders < 2 && best < 0; boulders++)
    for (size_t i = 0; i < m_events.warps.size(); i++){
        const WarpEvent& warp = m_events.warps[i];
        bool back = warp.map == 0x0FFF && m_special.map == map;
        if (warp.map != map && !back){
            continue;
        }
        const int z = behaviour(warp.x, warp.z) == Tiles::DOOR ? warp.z + 1 : warp.z;
        Goal goal;
        goal.warp = static_cast<int>(i);
        goal.here = [=](const Place& place){ return place.x == warp.x && place.z == z; };
        std::vector<PathStep> path;
        int cost = -1;
        if (!(boulders == 0 ? make_path(goal, path, &cost) : make_boulder_path(goal, path, &cost))){
            continue;
        }
        if (cost >= 0 && (best < 0 || cost < best)){
            best = cost;
            index = i;
        }
    }
    if (best < 0){
        throw WorldError(where() + ": no way into " + m_decomp->map(map).name);
    }
    enter_warp(index);
    if (m_map != map && !m_hall_of_fame){
        throw WorldError(where() + ": not in " + m_decomp->map(map).name);
    }
}


}
}
