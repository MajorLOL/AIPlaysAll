/*  Sinnoh Story Generator: Platinum's Distortion World
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  Nearly nothing there is a script: lifts that go to the next floor, platforms
 *  that carry the player over a gap, hops onto floors that stand upright or
 *  hang upside down, water that falls two floors, and boulders that drop down
 *  holes. What belongs where comes from the tables of the game
 *  (DistortionWorld.h); here is how it works.
 *
 *  The player's tile has a height there, Place::y, and Place::parts says what
 *  he stands on: 0 for the usual floor, otherwise one more than the number of
 *  the platform.
 *
 */

#include "World.h"
#include "Decomp_Platinum.h"
#include "DistortionWorld.h"
#include "ScriptTable.h"
#include "Tiles.h"

#include <algorithm>
#include <compare>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <functional>
#include <initializer_list>
#include <iterator>
#include <map>
#include <queue>
#include <string>
#include <utility>
#include <vector>

namespace PokemonAutomation{
namespace SinnohStoryGen{


enum : int32_t{
    LEVEL = 16 * 4096,              //  One tile up
    PIT_FALL = 2 * LEVEL,
};
enum : int{
    COST_HOP = 3,
    COST_SHOW = 40,
    COST_SCENE = 2000,
    COST_PUSH = 3,
    BOULDERS = 3,
    LIFTS_IN_A_ROW = 4,
    SCRIPT_SURFS = 10004,
};

using Dw = DistortionWorld;

static int level_of(const Place& place){
    return place.y / LEVEL;
}

const Dw& World::distortion() const{
    return m_decomp->platinum()->distortion();
}
const Dw::FloorMap& World::distortion_floor() const{
    const Dw::FloorMap* ret = distortion().floor(m_map);
    if (ret == nullptr){
        throw WorldError(where() + ": no floor of the Distortion World");
    }
    return *ret;
}

World::Origin World::origin_of(int map) const{
    Origin ret;
    if (is_platinum()){
        if (const Dw::FloorMap* floor = distortion().floor(map)){
            ret.x = floor->x;
            ret.z = floor->z;
            ret.y = floor->y * LEVEL;
            ret.start_y = ret.y + LEVEL;
        }
    }
    return ret;
}

int World::side(int map, const Place& place) const{
    const Dw::FloorMap* floor = is_platinum() ? distortion().floor(map) : nullptr;
    if (floor == nullptr || place.parts == 0){
        return Dw::Ground;
    }
    return floor->platforms.at(place.parts - 1).face;
}


//  The state that a script asks for when the player arrives by a warp.
void World::distortion_start(){
    m_puzzle = Puzzle::Distortion;
    m_place.parts = 0;
    m_lift_flags.clear();
    m_boulder_flags.clear();
    const Dw& world = distortion();
    auto lifts = [&](std::initializer_list<const char*> names){
        for (const char* name : names){
            m_lift_flags.insert(world.constant(std::string("DIST_WORLD_PLATFORM_FLAG_") + name));
        }
    };
    lifts({"B4F_1", "B5F_1"});
    if (map().name == "DISTORTION_WORLD_B7F"){
        //  From below everything has been used.
        lifts({"B1F_1", "B2F_1", "B3F_1", "B4F_2", "B6F_1", "B7F_1"});
    }
    const bool solved = flag(world.constant("FLAG_DISTORTION_WORLD_PUZZLE_FINISHED"));
    for (const char* name : {"MESPRIT", "AZELF", "UXIE"}){
        const std::string flag_name = std::string("DIST_WORLD_PUZZLE_FLAG_") + name;
        if (solved){
            m_boulder_flags.insert(world.constant(flag_name + "_TUTO_SEEN"));
            m_boulder_flags.insert(world.constant(flag_name + "_BOULDER_IN_B6F_PIT"));
        }else{
            m_boulder_flags.insert(world.constant(flag_name + "_BOULDER_IN_B5F"));
        }
    }
}

bool World::distortion_waits(int when, int value) const{
    const int progress = var(distortion().constant("VAR_DISTORTION_WORLD_PROGRESS"));
    switch (static_cast<Dw::When>(when)){
    case Dw::When::Always:          return true;
    case Dw::When::PuzzleNot:       return m_boulder_flags.count(value) == 0;
    case Dw::When::Puzzle:          return m_boulder_flags.count(value) != 0;
    case Dw::When::ProgressIs:      return progress == value;
    case Dw::When::ProgressUpTo:    return progress <= value;
    case Dw::When::ProgressFrom:    return progress >= value;
    case Dw::When::OnlyByScript:    return false;
    case Dw::When::ShadowNotSeen:   return !flag(distortion().constant("FLAG_DISTORTION_WORLD_GIRATINA_SHADOW_1") + value);
    case Dw::When::CyrusIs:         return var(distortion().constant("VAR_DISTORTION_WORLD_CYRUS_APPEARANCE")) == value;
    }
    return false;
}

//  The people and boulders of a floor, that are not there yet. only: one of them, by a script.
void World::distortion_things(int map, int only){
    const Dw::FloorMap* floor = distortion().floor(map);
    if (floor == nullptr){
        return;
    }
    for (const Dw::Thing& thing : floor->things){
        if (only >= 0 ? thing.event.id != only : !distortion_waits(static_cast<int>(thing.when), thing.value)){
            continue;
        }
        if (only >= 0 && thing.when != Dw::When::OnlyByScript && !distortion_waits(static_cast<int>(thing.when), thing.value)){
            continue;
        }
        if (thing.event.flag != 0 && flag(thing.event.flag)){
            continue;
        }
        const bool known = std::any_of(m_objects.begin(), m_objects.end(), [&](const Object& object){
            return object.map == map && object.event.id == thing.event.id;
        });
        if (known){
            continue;
        }
        Object add;
        add.event = thing.event;
        add.map = map;
        add.x = thing.event.x;
        add.z = thing.event.z;
        add.y = thing.event.y;
        add.facing = static_cast<Dir>(thing.event.facing & 3);
        add.movement = thing.event.movement;
        m_objects.emplace_back(add);
    }
}
//  After a warp: this floor, and the next one below it, which can be seen.
void World::distortion_create(){
    distortion_things(m_map, -1);
    distortion_things(distortion_floor().below, -1);
}


//  What the player stands on after native code has put him down somewhere.
static uint32_t platform_at(const Dw::FloorMap& floor, int x, int y, int z){
    for (size_t i = 0; i < floor.platforms.size(); i++){
        if (floor.platforms[i].box.has(x, y, z)){
            return static_cast<uint32_t>(i + 1);
        }
    }
    return 0;
}

static const Dw::Hop* hop_at(const Dw::FloorMap& floor, const Place& from, Dir dir){
    for (const Dw::Hop& hop : floor.hops){
        if (hop.dir == dir && hop.box.has(from.x, level_of(from), from.z)){
            return &hop;
        }
    }
    return nullptr;
}


//  One press of the D-pad. False: the usual floor, with the usual rules.
bool World::distortion_step(const Plan& plan, const Place& from, Dir dir, Step& ret) const{
    const Dw::FloorMap& floor = distortion_floor();
    ret = Step();
    ret.to = from;
    if (const Dw::Hop* hop = hop_at(floor, from, dir)){
        ret.to.x += hop->dx;
        ret.to.z += hop->dz;
        ret.to.y += hop->dy * LEVEL;
        ret.to.parts = static_cast<uint32_t>(hop->platform + 1);
        ret.kind = Step::Jump;
        ret.cost = COST_HOP;
        return true;
    }
    if (from.parts == 0){
        return false;
    }
    size_t index = from.parts - 1;
    const Dw::Face face = floor.platforms.at(index).face;
    int x = from.x;
    int y = level_of(from);
    int z = from.z;
    Dw::step(face, dir, x, y, z);
    if (face == Dw::Floor && !floor.platforms[index].box.has(x, y, z)){
        //  Onto the next one that lies there.
        for (size_t i = 0; i < floor.platforms.size(); i++){
            if (floor.platforms[i].face == face && floor.platforms[i].box.has(x, y, z)){
                index = i;
                break;
            }
        }
    }
    const int tile = floor.platforms[index].tile(x, y, z);
    if ((tile & 0x8000) != 0){
        return true;
    }
    const int kind = tile & 0xff;
    if (face == Dw::Floor && Tiles::jump_length(kind, dir) == 3){
        x = from.x + 3 * DIR_DX[static_cast<int>(dir)];
        z = from.z + 3 * DIR_DZ[static_cast<int>(dir)];
        index = platform_at(floor, x, y, z) - 1;
        if (index >= floor.platforms.size() || (floor.platforms[index].tile(x, y, z) & 0x8000) != 0){
            return true;
        }
        ret.kind = Step::Jump;
        ret.cost = COST_HOP;
        ret.length = 3;
    }else if (Tiles::jump_length(kind, dir) != 0 || Tiles::blocks(kind, opposite(dir))){
        return true;
    }
    const auto here = plan.objects.equal_range({x, z});
    for (auto iter = here.first; iter != here.second; ++iter){
        if (std::abs(iter->second.y - y * LEVEL) < LEVEL){
            ret.kind = Step::None;
            return true;
        }
    }
    ret.to.x = x;
    ret.to.z = z;
    ret.to.y = y * LEVEL;
    ret.to.parts = static_cast<uint32_t>(index + 1);
    if (ret.kind == Step::Jump){
        return true;
    }
    const bool water = Tiles::is_surfable(kind);
    if (water && !from.surf){
        if (can_use(FieldMove::Surf)){
            ret.kind = Step::Talk;
            ret.cost = COST_HOP;
            ret.to.surf = true;
        }
        return true;
    }
    ret.to.surf = water;
    ret.kind = Step::Walk;
    if (!plan.live && distortion_ride(ret.to)){
        ret.cost = COST_HOP;
    }
    return true;
}

//  A platform that carries the player on as soon as he steps on this tile, and
//  the jump at its end. It comes back by itself.
bool World::distortion_ride(Place& place) const{
    const Dw::FloorMap& floor = distortion_floor();
    for (const Dw::Event& event : floor.events){
        if (event.x != place.x || event.z != place.z || event.y != level_of(place)){
            continue;
        }
        if (!distortion_waits(static_cast<int>(event.when), event.value)){
            continue;
        }
        bool rides = false;
        int y = event.y;
        for (const Dw::Command& command : event.commands){
            if (command.kind == Dw::Command::Jump){
                place.x += 3 * DIR_DX[static_cast<int>(command.dir)];
                place.z += 3 * DIR_DZ[static_cast<int>(command.dir)];
                rides = true;
            }else if (command.kind == Dw::Command::Ride && command.carries){
                place.x += command.dx;
                place.z += command.dz;
                y += command.dy;
                rides = true;
            }
        }
        if (!rides){
            return false;
        }
        place.y = y * LEVEL;
        place.parts = platform_at(floor, place.x, y, place.z);
        if (place.parts == 0 && !height(place.x, place.z, place.y, place.y, 0)){
            throw WorldError(where() + ": a platform leads to where no floor is");
        }
        return true;
    }
    return false;
}

//  What a way has to keep clear of: lifts, and tiles where something starts.
void World::distortion_plan(Plan& plan, const Goal& goal) const{
    const Dw::FloorMap& floor = distortion_floor();
    for (const Dw::Lift& lift : floor.lifts){
        if (lift.flag < 0 || m_lift_flags.count(lift.flag) != 0){
            plan.warps.emplace(lift.x, lift.z);
        }
    }
    for (const Dw::Event& event : floor.events){
        if (!distortion_waits(static_cast<int>(event.when), event.value)){
            continue;
        }
        int script = -1;
        bool rides = false;
        for (const Dw::Command& command : event.commands){
            script = command.kind == Dw::Command::StartScript ? command.value : script;
            rides = rides || command.kind == Dw::Command::Ride;
        }
        if (!rides && (script < 0 || script != goal.trigger)){
            plan.cost[{event.x, event.z}] += script < 0 ? COST_SHOW : COST_SCENE;
        }
    }
}

//  The scenes of the native code, for who looks for them as triggers.
void World::distortion_triggers(){
    for (const Dw::Event& event : distortion_floor().events){
        for (const Dw::Command& command : event.commands){
            if (command.kind != Dw::Command::StartScript || event.when != Dw::When::ProgressIs){
                continue;
            }
            CoordEvent add;
            add.script = command.value;
            add.x = event.x;
            add.z = event.z;
            add.width = 1;
            add.length = 1;
            add.y = event.y;
            add.var = distortion().constant("VAR_DISTORTION_WORLD_PROGRESS");
            add.value = event.value;
            m_events.triggers.emplace_back(add);
        }
    }
}


//  Two places lead to a scene when the player walks up to them in one direction.
int World::distortion_teleport(Dir dir) const{
    const Dw& world = distortion();
    auto is_at = [&](const std::string& name){
        return
            m_place.x == world.constant(name + "_TILE_X") && m_place.z == world.constant(name + "_TILE_Z") &&
            level_of(m_place) == world.constant(name + "_TILE_Y");
    };
    const int progress = var(world.constant("VAR_DISTORTION_WORLD_PROGRESS"));
    if (map().name == "DISTORTION_WORLD_B7F"){
        if (dir == Dir::North && progress >= world.constant("DIST_WORLD_PROGRESS_WON_CYRUS_BATTLE") && is_at("B7F_TELEPORT")){
            return world.constant("B7F_TELEPORT_SCRIPT_ID");
        }
    }else if (map().name == "DISTORTION_WORLD_GIRATINA_ROOM"){
        if (dir == Dir::South && is_at("GIRATINA_ROOM_TELEPORT")){
            return world.constant("GIRATINA_ROOM_TELEPORT_SCRIPT_ID");
        }
    }
    return -1;
}
//  And the tiles behind them are walls.
bool World::distortion_wall(int x, int z) const{
    const Dw& world = distortion();
    if (map().name == "DISTORTION_WORLD_B7F"){
        return x == world.constant("B7F_TELEPORT_TILE_X") && z == world.constant("B7F_TELEPORT_TILE_Z") - 1;
    }
    if (map().name == "DISTORTION_WORLD_GIRATINA_ROOM"){
        return x == world.constant("GIRATINA_ROOM_TELEPORT_TILE_X") && z == world.constant("GIRATINA_ROOM_TELEPORT_TILE_Z") + 1;
    }
    return false;
}

//  The water that falls, where the player can go down or up it.
const Dw::Command* World::distortion_cascade(const Place& place) const{
    const Dw& world = distortion();
    for (const char* floor : {"B4F", "B5F"}){
        const std::string name = std::string("WATERFALL_") + floor + "_";
        if (
            map().name == std::string("DISTORTION_WORLD_") + floor && place.x == world.constant(name + "X") &&
            level_of(place) == world.constant(name + "Y") && place.z >= world.constant(name + "START_Z") &&
            place.z <= world.constant(name + "END_Z")
        ){
            return floor[1] == '4' ? &world.cascade_down() : &world.cascade_up();
        }
    }
    return nullptr;
}


//  What comes in front of the usual rules for a press of the D-pad.
bool World::distortion_press(Dir dir, Moved& moved){
    const int script = distortion_teleport(dir);
    const int map = m_map;
    if (script >= 0){
        happened(Happening::Trigger, script);
        run_script(script);
        settle();
        moved = map == m_map ? Moved::Event : Moved::Warped;
        return true;
    }
    if (dir == Dir::East){
        if (const Dw::Command* cascade = distortion_cascade(m_place)){
            distortion_fall(*cascade);
            moved = Moved::Warped;
            return true;
        }
    }
    Plan plan;
    plan.live = true;
    prepare_plan(plan, Goal());
    Step step;
    if (!distortion_step(plan, m_place, dir, step)){
        return false;
    }
    if (step.kind == Step::None || step.kind == Step::Talk){
        moved = Moved::Blocked;
        return true;
    }
    const Dw::Hop* hop = hop_at(distortion_floor(), m_place, dir);
    m_place = step.to;
    if (hop != nullptr){
        happened(Happening::Hop);
        m_facing = hop->facing;
        m_happenings.back().dir = dir;
    }else{
        happened(Happening::Walk, 0, step.length);
    }
    moved = after_step() ? (map == m_map ? Moved::Event : Moved::Warped) : Moved::Walked;
    return true;
}

//  Down the water, two floors, or up it: the player stays on it.
void World::distortion_fall(const Dw::Command& cascade){
    const bool down = cascade.dy < 0;
    const int level = level_of(m_place) + cascade.dy;
    m_place.x += cascade.dx;
    m_place.z += cascade.dz;
    distortion_change(down ? distortion_floor().below : distortion_floor().above, down);
    if (down){
        m_lift_flags.insert(distortion().constant("DIST_WORLD_PLATFORM_FLAG_B5F_1"));
    }
    m_place.y = level * LEVEL;
    //  It ends with two steps away from the water.
    m_facing = Dir::West;
    m_place.parts = platform_at(distortion_floor(), m_place.x, level, m_place.z);
    if (!down){
        throw WorldError(where() + ": the way up the water is not modelled");
    }
    for (int i = 0; i < 2; i++){
        m_place.x--;
        height(m_place.x, m_place.z, m_place.y, m_place.y);
    }
    happened(Happening::Cascade);
    settle();
}


//  Another floor, without a warp: the scripts hear of it only by their frames.
void World::distortion_change(int map, bool down){
    const int old = m_map;
    m_previous_map = m_map;
    m_map = map;
    m_matrix = m_decomp->map(map).matrix;
    m_origin = origin_of(map);
    m_journal.maps.emplace_back(map);
    m_visited.insert(map);
    if (m_trace != nullptr){
        *m_trace << "  floor " << this->map().name << "\n";
    }
    for (int i = 1; i <= 64; i++){
        m_flags.erase(i);
    }
    for (int i = 0; i < 32; i++){
        m_vars.erase(0x4000 + i);
    }
    m_strength = false;
    load_events(map);
    distortion_triggers();
    //  The floor below the player is there too, as he left it.
    for (auto iter = m_objects.begin(); iter != m_objects.end();){
        const bool stays = iter->map == map || (!down && iter->map == old);
        iter = stays ? std::next(iter) : m_objects.erase(iter);
    }
    distortion_things(map, -1);
    if (down){
        distortion_things(distortion_floor().below, -1);
    }
}

static const Dw::Thing* thing_of(const Dw::FloorMap* floor, int local_id){
    for (const Dw::Thing& thing : floor->things){
        if (thing.event.id == local_id){
            return &thing;
        }
    }
    return nullptr;
}

void World::distortion_lift(const Dw::Lift& lift){
    const Dw& world = distortion();
    auto lift_flag = [&](const char* name){ return world.constant(std::string("DIST_WORLD_PLATFORM_FLAG_") + name); };
    //  Going up, the game keeps the lifts of two ways apart.
    if (!lift.down && lift.path == 13){
        m_lift_flags.insert(lift_flag("B4F_1"));
        m_lift_flags.erase(lift_flag("B4F_2"));
    }else if (!lift.down && lift.path == 10){
        m_lift_flags.erase(lift_flag("B5F_3"));
    }else if (!lift.down && lift.path == 11){
        m_lift_flags.insert(lift_flag("B3F_2"));
        m_lift_flags.erase(lift_flag("B4F_1"));
        m_lift_flags.erase(lift_flag("B5F_3"));
    }
    //  Cynthia comes along twice.
    const int progress = var(world.constant("VAR_DISTORTION_WORLD_PROGRESS"));
    int passenger = -1;
    int known_as = -1;
    if (lift.down && map().name == "DISTORTION_WORLD_1F" && progress == world.constant("DIST_WORLD_PROGRESS_JUMPED_ON_1F_ELEVATOR")){
        passenger = world.constant("DIST_WORLD_MAP_OBJECT_1F_CYNTHIA_ELEVATOR");
        known_as = world.constant("DIST_WORLD_MAP_OBJECT_B1F_CYNTHIA_ELEVATOR");
    }else if (lift.down && map().name == "DISTORTION_WORLD_B6F" && progress == world.constant("DIST_WORLD_PROGRESS_FINISHED_BOULDER_PUZZLE")){
        passenger = world.constant("DIST_WORLD_MAP_OBJECT_B6F_CYNTHIA");
        known_as = world.constant("DIST_WORLD_MAP_OBJECT_B7F_CYNTHIA");
    }
    const bool down = lift.down;
    int path = lift.path;
    for (int i = 0; path >= 0; i++){
        const Dw::Path& way = world.path(path);
        const int next = down ? distortion_floor().below : distortion_floor().above;
        if (i >= LIFTS_IN_A_ROW || distortion().floor(next) == nullptr){
            throw WorldError(where() + ": a lift to nowhere");
        }
        if (way.next < 0){
            if (way.set >= 0){
                m_lift_flags.insert(way.set);
            }
            if (way.clear >= 0){
                m_lift_flags.erase(way.clear);
            }
        }
        if (Object* who = passenger < 0 ? nullptr : object(passenger)){
            who->event.id = known_as;
            who->map = next;
            who->x += way.dx;
            who->z += way.dz;
            who->y += way.dy * LEVEL;
            if (const Dw::Thing* thing = thing_of(distortion().floor(next), known_as)){
                who->event.script = thing->event.script;
            }
        }
        m_place.x += way.dx;
        m_place.z += way.dz;
        m_place.y += way.dy * LEVEL;
        m_place.parts = 0;
        distortion_change(next, down);
        if (down && way.next < 0 && path == 9){
            m_lift_flags.insert(lift_flag("B5F_1"));
        }
        path = way.next;
    }
    height(m_place.x, m_place.z, m_place.y, m_place.y, 0);
    happened(Happening::Elevator, 0, down ? 1 : 0);
    //  Cyrus walks off when the player comes down next to him.
    const int cyrus = world.constant("VAR_DISTORTION_WORLD_CYRUS_APPEARANCE");
    if (down && map().name == "DISTORTION_WORLD_B4F" && var(cyrus) == 0){
        for (const Dw::Lift& here : distortion_floor().lifts){
            if (here.index == 1 && here.x == m_place.x && here.z == m_place.z){
                distortion_remove(world.constant("DIST_WORLD_MAP_OBJECT_B4F_CYRUS"));
                set_var(cyrus, 1);
                happened(Happening::Show);
            }
        }
    }
}

void World::distortion_remove(int local_id){
    for (auto iter = m_objects.begin(); iter != m_objects.end(); ++iter){
        if (iter->event.id == local_id && iter->map == m_map){
            m_objects.erase(iter);
            return;
        }
    }
}


//  After each step: lifts, platforms and scenes.
bool World::distortion_arrive(){
    const Dw::FloorMap& floor = distortion_floor();
    const int level = level_of(m_place);
    for (const Dw::Lift& lift : floor.lifts){
        if (lift.x == m_place.x && lift.z == m_place.z && lift.y == level && (lift.flag < 0 || m_lift_flags.count(lift.flag) != 0)){
            distortion_lift(lift);
            return true;
        }
    }
    for (const Dw::Event& event : floor.events){
        if (event.x != m_place.x || event.z != m_place.z || event.y != level || !distortion_waits(static_cast<int>(event.when), event.value)){
            continue;
        }
        Place carried = m_place;
        if (distortion_ride(carried)){
            m_place = carried;
            happened(Happening::Ride);
            return true;
        }
        distortion_event(event);
        return true;
    }
    const int script = distortion_teleport(m_facing);
    if (script >= 0){
        happened(Happening::Trigger, script);
        run_script(script);
        return true;
    }
    return false;
}

void World::distortion_event(const Dw::Event& event){
    const Dw& world = distortion();
    //  A copy: a script can lead to another map.
    const std::vector<Dw::Command> commands = event.commands;
    bool scene = false;
    for (const Dw::Command& command : commands){
        switch (command.kind){
        case Dw::Command::Show:
            break;
        case Dw::Command::StartScript:
            scene = true;
            happened(Happening::Trigger, command.value);
            run_script(command.value);
            break;
        case Dw::Command::SetProgress:
            set_var(world.constant("VAR_DISTORTION_WORLD_PROGRESS"), command.value);
            break;
        case Dw::Command::AddObject:
            distortion_things(command.map, command.value);
            break;
        case Dw::Command::RemoveObject:
            distortion_remove(command.value);
            break;
        case Dw::Command::SetPuzzle:
            m_boulder_flags.insert(command.value);
            distortion_things(distortion_floor().below, -1);
            break;
        case Dw::Command::ClearPuzzle:
            m_boulder_flags.erase(command.value);
            break;
        case Dw::Command::SetShadow:
            set_flag(world.constant("FLAG_DISTORTION_WORLD_GIRATINA_SHADOW_1") + command.value, true);
            break;
        case Dw::Command::Ride:
        case Dw::Command::Jump:
        case Dw::Command::Cascade:
            throw WorldError(where() + ": something moves in the middle of a scene; that is not modelled");
        }
    }
    if (!scene){
        happened(Happening::Show);
    }
}


//  Scenes move people over walls and ceilings with steps of their own.
//  who: nullptr: the player.
bool World::distortion_movement(Object* who, const MovementStep& step){
    struct Steps{
        int first;
        Dw::Face face;
    };
    static const Steps STEPS[] = {
        {105, Dw::WestWall}, {109, Dw::EastWall}, {113, Dw::Ceiling},
        {121, Dw::WestWall}, {125, Dw::EastWall}, {129, Dw::Ceiling},
    };
    for (const Steps& steps : STEPS){
        if (step.action < steps.first || step.action >= steps.first + 4){
            continue;
        }
        if (distortion().floor(m_map) == nullptr){
            return false;
        }
        const Dir dir = static_cast<Dir>(step.action - steps.first);
        int x = who == nullptr ? m_place.x : who->x;
        int y = (who == nullptr ? m_place.y : who->y) / LEVEL;
        int z = who == nullptr ? m_place.z : who->z;
        for (int i = std::max(step.count, 1); i > 0; i--){
            Dw::step(steps.face, dir, x, y, z);
            if (who != nullptr){
                continue;
            }
            m_facing = dir;
            m_place.x = x;
            m_place.y = y * LEVEL;
            m_place.z = z;
            m_journal.tiles++;
            m_footsteps.emplace_back(Footstep{m_map, x, z});
            happened(Happening::Carried, 0, 1);
        }
        if (who != nullptr){
            who->x = x;
            who->y = y * LEVEL;
            who->z = z;
            who->facing = dir;
        }
        return true;
    }
    return false;
}

//  Which press of the D-pad makes who stands there look at the target.
bool World::distortion_looks_at(const Place& place, const Place& target, Dir& dir) const{
    for (int d = 0; d < 4; d++){
        int x = place.x;
        int y = level_of(place);
        int z = place.z;
        Dw::step(static_cast<Dw::Face>(side(m_map, place)), static_cast<Dir>(d), x, y, z);
        if (x == target.x && y == level_of(target) && z == target.z){
            dir = static_cast<Dir>(d);
            return true;
        }
    }
    return false;
}

//  Button A for who does not stand on the usual floor.
int World::distortion_interact(){
    int x = m_place.x;
    int y = level_of(m_place);
    int z = m_place.z;
    const Dw::Platform& platform = distortion_floor().platforms.at(m_place.parts - 1);
    Dw::step(platform.face, m_facing, x, y, z);
    m_journal.talks++;
    for (const Object& object : m_objects){
        if (object.x == x && object.z == z && std::abs(object.y - y * LEVEL) < LEVEL){
            const int script = object.event.script;
            happened(Happening::Press, script, 0, object.event.id);
            run_script(script, object.event.id);
            settle();
            return script;
        }
    }
    const int tile = platform.tile(x, y, z);
    if ((tile & 0x8000) != 0 || !Tiles::is_surfable(tile & 0xff) || m_place.surf || !badge(3)){
        return -1;
    }
    happened(Happening::Press, SCRIPT_SURFS);
    run_script(SCRIPT_SURFS);
    settle();
    return SCRIPT_SURFS;
}
//  Onto the water there.
void World::distortion_surf(){
    int x = m_place.x;
    int y = level_of(m_place);
    int z = m_place.z;
    Dw::step(static_cast<Dw::Face>(side()), m_facing, x, y, z);
    m_place.x = x;
    m_place.y = y * LEVEL;
    m_place.z = z;
    m_place.surf = true;
    m_journal.tiles++;
    m_footsteps.emplace_back(Footstep{m_map, x, z});
    happened(Happening::Carried, 0, 1);
}


//  To the next floor by the nearest lift, or down the water.
void World::down_the_water(){
    if (m_puzzle != Puzzle::Distortion){
        throw WorldError(where() + ": no water falls here");
    }
    WayDown way;
    way.water = true;
    distortion_enter(distortion_floor().below, way);
}
void World::take_lift(int x, int z){
    if (m_puzzle == Puzzle::Distortion){
        for (const Dw::Lift& lift : distortion_floor().lifts){
            if (lift.x == x && lift.z == z){
                WayDown way;
                way.one_lift = true;
                way.x = x;
                way.z = z;
                distortion_enter(distortion_leads_to(lift), way);
                return;
            }
        }
    }
    throw WorldError(where() + ": no lift at (" + std::to_string(x) + ", " + std::to_string(z) + ")");
}
int World::distortion_leads_to(const Dw::Lift& lift) const{
    const Dw& world = distortion();
    const Dw::FloorMap* at = &distortion_floor();
    for (int path = lift.path; path >= 0 && at != nullptr; path = world.path(path).next){
        at = world.floor(lift.down ? at->below : at->above);
    }
    return at == nullptr ? -1 : at->map;
}
void World::distortion_enter(int map, const WayDown& wanted){
    const Dw::FloorMap& floor = distortion_floor();
    Goal best;
    int cost = -1;
    bool water = false;
    auto consider = [&](const Goal& goal, bool cascade){
        const int way = distance(goal);
        if (way >= 0 && (cost < 0 || way < cost)){
            best = goal;
            cost = way;
            water = cascade;
        }
    };
    for (const Dw::Lift& lift : floor.lifts){
        if (wanted.water || (wanted.one_lift && (lift.x != wanted.x || lift.z != wanted.z))){
            continue;
        }
        if (distortion_leads_to(lift) != map || (lift.flag >= 0 && m_lift_flags.count(lift.flag) == 0)){
            continue;
        }
        Goal goal;
        goal.text = "the lift at (" + std::to_string(lift.x) + ", " + std::to_string(lift.z) + ")";
        goal.here = [=](const Place& place){ return place.x == lift.x && place.z == lift.z && level_of(place) == lift.y; };
        if (goal.here(m_place)){
            //  Came with it: a step off and on again.
            for (int d = 0; d < 4 && goal.here(m_place); d++){
                press(static_cast<Dir>(d));
            }
            if (m_map != floor.map){
                throw WorldError(where() + ": led away from a lift");
            }
        }
        consider(goal, false);
    }
    if (wanted.water){
        Goal goal;
        goal.text = "the falling water";
        goal.here = [this](const Place& place){
            const Dw::Command* cascade = distortion_cascade(place);
            return cascade != nullptr && cascade->dy < 0;
        };
        consider(goal, true);
    }
    if (cost < 0){
        throw WorldError(where() + ": no way into " + m_decomp->map(map).name);
    }
    for (int tries = 0; tries < 50 && m_map == floor.map; tries++){
        if (best.here(m_place)){
            if (!water){
                break;
            }
            press(Dir::East);
        }else{
            walk(best, false);
        }
    }
    if (m_map != map){
        throw WorldError(where() + ": not in " + m_decomp->map(map).name);
    }
}


//  The boulders.

const Dw::Pit* World::distortion_pit(int x, int z) const{
    for (const Dw::Pit& pit : distortion().pits()){
        if (pit.map == m_map && pit.x == x && pit.z == z){
            return &pit;
        }
    }
    return nullptr;
}

//  The boulder that was just pushed (by its local number) is over a hole.
void World::distortion_drop(int local_id, Dir dir){
    Object* boulder = object(local_id);
    const Dw::Pit* pit = boulder == nullptr ? nullptr : distortion_pit(boulder->x, boulder->z);
    if (pit == nullptr){
        return;
    }
    const Dw& world = distortion();
    static const char* const NAMES[BOULDERS] = {"MESPRIT", "AZELF", "UXIE"};
    static const int SCRIPTS[BOULDERS] = {5, 7, 6};
    int number = -1;
    for (int i = 0; i < BOULDERS; i++){
        if (local_id == world.constant(std::string("DIST_WORLD_MAP_OBJECT_B5F_") + NAMES[i] + "_BOULDER")){
            number = i;
        }
    }
    if (number < 0){
        throw WorldError(where() + ": an unknown boulder falls");
    }
    const std::string name = std::string("DIST_WORLD_PUZZLE_FLAG_") + NAMES[number];
    const int above = world.constant(name + "_BOULDER_IN_B5F");
    const int beside = world.constant(name + "_BOULDER_IN_B6F_OUTSIDE");
    if (pit->flag == Dw::NO_PIT){
        //  Down to the next floor.
        boulder->map = distortion_floor().below;
        const Dw::Thing* lower = thing_of(world.floor(boulder->map), local_id);
        if (lower == nullptr){
            throw WorldError(where() + ": a boulder falls to where none belongs");
        }
        boulder->y = lower->event.y;
        m_boulder_flags.erase(above);
        m_boulder_flags.insert(beside);
        happened(Happening::Drop, 0, 0, local_id);
        return;
    }
    m_boulder_flags.erase(beside);
    if (pit->flag == Dw::WRONG_PIT || m_boulder_flags.count(pit->flag) != 0){
        //  It comes out where it was at first.
        m_boulder_flags.insert(above);
        distortion_remove(local_id);
        happened(Happening::Drop, 0, 0, local_id);
        return;
    }
    //  In the right one the Pokemon of the lakes that waits there speaks up.
    int which = -1;
    for (int i = 0; i < BOULDERS; i++){
        if (pit->flag == world.constant(std::string("DIST_WORLD_PUZZLE_FLAG_") + NAMES[i] + "_BOULDER_IN_B6F_PIT")){
            which = i;
        }
    }
    if (which < 0){
        throw WorldError(where() + ": an unknown hole");
    }
    boulder->event.id = world.constant(std::string("DIST_WORLD_MAP_OBJECT_B6F_") + NAMES[number] + "_BOULDER_IN_PIT");
    boulder->x += DIR_DX[static_cast<int>(dir)];
    boulder->z += DIR_DZ[static_cast<int>(dir)];
    boulder->y -= PIT_FALL;
    m_boulder_flags.insert(pit->flag);
    m_boulder_flags.erase(world.constant(std::string("DIST_WORLD_PUZZLE_FLAG_") + NAMES[which] + "_IN_B6F"));
    happened(Happening::Drop, 1, 0, local_id);
    happened(Happening::Scene, SCRIPTS[which]);
    run_script(SCRIPTS[which]);
    int solved = 0;
    for (const char* each : NAMES){
        solved += m_boulder_flags.count(world.constant(std::string("DIST_WORLD_PUZZLE_FLAG_") + each + "_BOULDER_IN_B6F_PIT")) != 0 ? 1 : 0;
    }
    if (solved == BOULDERS){
        set_flag(world.constant("FLAG_DISTORTION_WORLD_PUZZLE_FINISHED"), true);
    }
    settle();
}


//  Pushes one boulder onto a tile, alone, in as few steps as possible.
void World::push_boulder(int local_id, int x, int z){
    for (int tries = 0; tries < 50; tries++){
        const Object* boulder = object(local_id);
        if (boulder == nullptr || (boulder->x == x && boulder->z == z)){
            throw WorldError(where() + ": no boulder " + std::to_string(local_id) + " to push to (" + std::to_string(x) + ", " + std::to_string(z) + ")");
        }
        Goal goal;
        Plan plan;
        prepare_plan(plan, goal);
        const int32_t level = boulder->y;
        for (auto iter = plan.objects.begin(); iter != plan.objects.end();){
            const bool it = iter->second.index >= 0 && &m_objects[static_cast<size_t>(iter->second.index)] == boulder;
            iter = it ? plan.objects.erase(iter) : std::next(iter);
        }
        //  The player's tile, his height, and the boulder's tile.
        struct Key{
            int x, z;
            int32_t y;
            bool surf;
            int stone_x, stone_z;
            auto operator<=>(const Key&) const = default;
        };
        struct Node{
            Place place;
            int cost = 0;
            const Key* before = nullptr;
            PathStep step;
            bool closed = false;
            size_t number = 0;
        };
        auto key_of = [](const Place& place, int stone_x, int stone_z){
            return Key{place.x, place.z, place.y, place.surf, stone_x, stone_z};
        };
        std::map<Key, Node> nodes;
        using Entry = std::pair<std::pair<int, size_t>, const Key*>;
        std::priority_queue<Entry, std::vector<Entry>, std::greater<Entry>> open;
        const auto start = nodes.emplace(key_of(m_place, boulder->x, boulder->z), Node()).first;
        start->second.place = m_place;
        open.emplace(std::make_pair(0, size_t(0)), &start->first);
        std::vector<PathStep> path;
        bool found = false;
        while (!open.empty() && !found){
            const Key& key = *open.top().second;
            open.pop();
            Node& node = nodes.find(key)->second;
            if (node.closed){
                continue;
            }
            node.closed = true;
            if (key.stone_x == x && key.stone_z == z){
                for (const Key* at = &key; at != &start->first;){
                    const Node& back = nodes.find(*at)->second;
                    path.emplace_back(back.step);
                    at = back.before;
                }
                std::reverse(path.begin(), path.end());
                found = true;
                break;
            }
            const Place place = node.place;
            const int cost = node.cost;
            if (&key != &start->first && plan.warps.count({place.x, place.z}) != 0){
                continue;
            }
            for (int d = 0; d < 4; d++){
                const Dir dir = static_cast<Dir>(d);
                const Step step = next_step(plan, place, dir);
                if (step.kind == Step::None){
                    continue;
                }
                PathStep made;
                made.dir = dir;
                made.kind = step.kind;
                made.to = step.to;
                int more = step.cost;
                const auto extra = plan.cost.find({step.to.x, step.to.z});
                more += extra == plan.cost.end() ? 0 : extra->second;
                Key next = key_of(step.to, key.stone_x, key.stone_z);
                Place to = step.to;
                if (step.to.x == key.stone_x && step.to.z == key.stone_z && std::abs(step.to.y - level) < LEVEL){
                    if (step.kind != Step::Walk || step.length != 1 || place.surf){
                        continue;
                    }
                    Place at;
                    at.x = key.stone_x;
                    at.z = key.stone_z;
                    at.y = level;
                    const int next_x = at.x + DIR_DX[d];
                    const int next_z = at.z + DIR_DZ[d];
                    const Dw::Pit* pit = m_puzzle == Puzzle::Distortion ? distortion_pit(next_x, next_z) : nullptr;
                    const auto there = plan.objects.equal_range({next_x, next_z});
                    bool taken = false;
                    for (auto iter = there.first; iter != there.second; ++iter){
                        taken = taken || std::abs(iter->second.y - level) < LEVEL;
                    }
                    if (pit != nullptr ? next_x != x || next_z != z : taken || !path_free(at, dir, boulder)){
                        continue;
                    }
                    next = key_of(place, next_x, next_z);
                    to = place;
                    made.kind = Step::Boulder;
                    made.to = place;
                    more = COST_PUSH;
                }
                const auto added = nodes.emplace(next, Node());
                Node& other = added.first->second;
                if (added.second){
                    other.number = nodes.size();
                }
                if (other.closed || (other.before != nullptr && other.cost <= cost + more) || &added.first->first == &start->first){
                    continue;
                }
                other.place = to;
                other.cost = cost + more;
                other.before = &key;
                other.step = made;
                open.emplace(std::make_pair(other.cost, other.number), &added.first->first);
            }
        }
        if (!found){
            throw WorldError(where() + ": no way to push boulder " + std::to_string(local_id) + " to (" + std::to_string(x) + ", " + std::to_string(z) + ")");
        }
        bool as_planned = true;
        for (size_t i = 0; i < path.size() && as_planned; i++){
            const PathStep& step = path[i];
            if (step.kind == Step::Talk || (step.kind == Step::Boulder && !m_strength)){
                face(step.dir);
                interact();
                if (step.kind == Step::Talk){
                    as_planned = false;
                    continue;
                }
                if (!m_strength){
                    throw WorldError(where() + ": the boulder does not give way");
                }
            }
            const Moved moved = press(step.dir);
            as_planned = moved == Moved::Walked && m_place.x == step.to.x && m_place.z == step.to.z;
            if (step.kind == Step::Boulder && i + 1 == path.size()){
                return;
            }
        }
        if (as_planned){
            return;
        }
    }
    throw WorldError(where() + ": the boulder never gets there");
}


//  The commands of these scripts. False: not one of them.
bool World::command_distortion(const Instruction& instruction){
    const Dw& world = distortion();
    const std::vector<int64_t>& args = instruction.args;
    switch (instruction.opcode){
    case PtOp::InitPersistedMapFeaturesForDistortionWorld:
        distortion_start();
        distortion_triggers();
        return true;
    //  Only shows: the way there, the camera, a shadow, and a form that no battle of the story needs.
    case PtOp::DoDWWarp: case PtOp::SetPartyGiratinaForm: case PtOp::ResetDistortionWorldPersistedCameraAngles:
    case PtOp::StartDistortionWorldGiratinaShadowEvent: case PtOp::FinishDistortionWorldGiratinaShadowEvent:
        return true;
    case PtOp::GetPlayer3DPos:
        set_var(static_cast<int>(args[0]), m_place.x);
        set_var(static_cast<int>(args[1]), level_of(m_place));
        set_var(static_cast<int>(args[2]), m_place.z);
        return true;
    case PtOp::AddDistortionWorldMapObject:
        distortion_things(m_map, value(args[0]));
        return true;
    case PtOp::DeleteDistortionWorldMapObject:
        distortion_remove(value(args[0]));
        return true;
    case PtOp::StartGiratinaOriginBattle:
        wild_battle("legendary", value(args[0]), value(args[1]));
        return true;
    default:
        static_cast<void>(world);
        return false;
    }
}


}
}
