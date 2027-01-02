/*  Sinnoh Story Generator: Diamond, played on paper
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  The state of the game, the maps and who stands on them. The walking is in
 *  World_Walk.cpp, the scripts are in World_Script.cpp.
 *
 */

#include "World.h"
#include "GameFacts.h"
#include "Tiles.h"

#include <algorithm>
#include <cstdlib>
#include <functional>
#include <utility>

namespace PokemonAutomation{
namespace SinnohStoryGen{


enum : int{
    MATRIX_OVERWORLD = 0,
    WARP_DYNAMIC = 0x0FFF,
    MAP_LOCAL_FLAGS = 64,
    MAP_LOCAL_VARS = 32,
    VARS = 0x4000,
    VAR_OBJECT_GFX = 0x4020,
    LOCAL_VARS = 0x8000,

    SCRIPT_NEW_GAME = 9600,
    MOVEMENT_PLAYER = 1,

    HM01 = 420,
};


World::World(const Decomp& decomp, bool girl)
    : m_decomp(&decomp)
    , m_girl(girl)
{}

void World::new_game(){
    m_flags.clear();
    m_vars.clear();
    m_visited.clear();
    if (is_platinum()){
        check_platinum_numbers();
    }
    //  Where Diamond puts a new player: his bedroom, looking at the TV.
    const MapHeader& bedroom = m_decomp->map("TWINLEAF_TOWN_PLAYER_HOUSE_2F");
    m_map = bedroom.id;
    m_matrix = bedroom.matrix;
    run_script(SCRIPT_NEW_GAME);
    m_map = -1;
    change_map(bedroom.id, 4, 6, Dir::North, true);
    settle();
}

void World::note(const std::string& text){
    m_journal.notes.emplace_back(where() + ": " + text);
    if (m_trace != nullptr){
        *m_trace << "    note: " << text << "\n";
    }
}

std::string World::where() const{
    if (m_map < 0){
        return "nowhere";
    }
    return map().name + " (" + std::to_string(m_place.x) + ", " + std::to_string(m_place.z) + ")";
}


void World::set_flag(int id, bool on){
    if (on){
        m_flags.insert(id);
    }else{
        m_flags.erase(id);
    }
}
int World::var(int id) const{
    auto iter = m_vars.find(id);
    return iter == m_vars.end() ? 0 : iter->second;
}
void World::set_var(int id, int value){
    if (id < VARS){
        throw WorldError(where() + ": " + std::to_string(id) + " is no variable");
    }
    m_vars[id] = value & 0xffff;
}
int World::item_count(int item) const{
    auto iter = m_items.find(item);
    return iter == m_items.end() ? 0 : iter->second;
}

bool World::can_use(FieldMove move) const{
    if (on_ds()){
        switch (move){
        case FieldMove::Cut:       return badge(1) && has_move(15);
        case FieldMove::Surf:      return badge(m_decomp->facts()->surf_badge()) && has_move(57) && !m_partner;
        case FieldMove::Strength:  return badge(5) && has_move(70);
        case FieldMove::Defog:     return badge(m_decomp->facts()->defog_badge()) && has_move(432);
        case FieldMove::RockSmash: return badge(0) && has_move(249);
        case FieldMove::Waterfall: return badge(7) && has_move(127) && !m_partner;
        case FieldMove::RockClimb: return badge(6) && has_move(431) && !m_partner;
        case FieldMove::Flash:     return false;
        }
        return false;
    }
    //  HM01 Cut, 02 Fly, 03 Surf, 04 Strength, 05 Defog, 06 Rock Smash,
    //  07 Waterfall, 08 Rock Climb. The badges as the scripts ask for them.
    switch (move){
    case FieldMove::Cut:       return item_count(HM01 + 0) > 0 && badge(1);
    case FieldMove::Surf:      return item_count(HM01 + 2) > 0 && badge(3);
    case FieldMove::Strength:  return item_count(HM01 + 3) > 0 && badge(5);
    case FieldMove::Defog:     return item_count(HM01 + 4) > 0 && badge(4);
    case FieldMove::RockSmash: return item_count(HM01 + 5) > 0 && badge(0);
    case FieldMove::Waterfall: return item_count(HM01 + 6) > 0 && badge(7);
    case FieldMove::RockClimb: return item_count(HM01 + 7) > 0 && badge(6);
    case FieldMove::Flash:     return false;
    }
    return false;
}


//  The tiles.

int World::header_at(int x, int z) const{
    x -= m_origin.x;
    z -= m_origin.z;
    const Matrix& matrix = m_decomp->matrix(m_matrix);
    if (x < 0 || z < 0 || x >= matrix.width * CELL_TILES || z >= matrix.height * CELL_TILES){
        return -1;
    }
    if (!matrix.has_headers){
        return m_map;
    }
    return matrix.header_at(x / CELL_TILES, z / CELL_TILES);
}

int World::behaviour(int x, int z) const{
    x -= m_origin.x;
    z -= m_origin.z;
    const Matrix& matrix = m_decomp->matrix(m_matrix);
    int land = x < 0 || z < 0 ? -1 : matrix.land_at(x / CELL_TILES, z / CELL_TILES);
    if (land < 0){
        return 0xff;
    }
    return m_decomp->land(land).tiles[static_cast<size_t>((z % CELL_TILES) * CELL_TILES + x % CELL_TILES)] & 0xff;
}

bool World::blocked_tile(int x, int z) const{
    x -= m_origin.x;
    z -= m_origin.z;
    const Matrix& matrix = m_decomp->matrix(m_matrix);
    int land = x < 0 || z < 0 ? -1 : matrix.land_at(x / CELL_TILES, z / CELL_TILES);
    if (land < 0){
        return true;
    }
    if (m_measured){
        auto found = m_measured->find({m_matrix, x, z});
        if (found != m_measured->end()){
            return found->second;
        }
    }
    return (m_decomp->land(land).tiles[static_cast<size_t>((z % CELL_TILES) * CELL_TILES + x % CELL_TILES)] & 0x8000) != 0;
}

bool World::height(int x, int z, int32_t near_y, int32_t& out, uint32_t parts) const{
    if (m_puzzle == Puzzle::Canalave){
        //  Its floors are flat, and only the lifts change them.
        out = near_y;
        return true;
    }
    x -= m_origin.x;
    z -= m_origin.z;
    near_y -= m_origin.y;
    const Matrix& matrix = m_decomp->matrix(m_matrix);
    int land = x < 0 || z < 0 ? -1 : matrix.land_at(x / CELL_TILES, z / CELL_TILES);
    if (land < 0){
        return false;
    }
    //  From the middle of the 32x32 tiles to the middle of the tile.
    int32_t px = ((x % CELL_TILES) * 16 + 8 - 256) * 4096;
    int32_t pz = ((z % CELL_TILES) * 16 + 8 - 256) * 4096;
    int32_t ground;
    bool found = m_decomp->land(land).height_at(near_y, px, pz, ground);
    //  The moving floor counts when it is above the ground and nearer.
    int32_t floor;
    if (m_puzzle != Puzzle::None && parts_height(x, z, parts, floor)){
        if (!found || (floor > ground && std::abs(ground - near_y) > std::abs(floor - near_y))){
            out = floor;
            return true;
        }
    }
    if (found){
        out = ground + m_origin.y;
    }
    return found;
}


//  The people and the things.

const Object* World::find_object(int local_id) const{
    if (local_id == LOCAL_FOLLOWER){
        for (const Object& object : m_objects){
            if (object.movement == 48){
                return &object;
            }
        }
        return nullptr;
    }
    const Object* old = nullptr;
    for (const Object& object : m_objects){
        if (object.event.id == local_id){
            if (object.map == m_map){
                return &object;
            }
            old = &object;
        }
    }
    return old;
}
Object* World::object(int local_id){
    return const_cast<Object*>(find_object(local_id));
}

void World::set_object_place(Object& object, int x, int z, int32_t y){
    object.x = x;
    object.z = z;
    if (!height(x, z, y, object.y)){
        object.y = y;
    }
}

Object* World::add_object(int local_id){
    for (const ObjectEvent& event : m_events.objects){
        if (event.id != local_id){
            continue;
        }
        Object* known = object(local_id);
        if (known != nullptr && known->map == m_map){
            return known;
        }
        Object add;
        add.event = event;
        add.map = m_map;
        add.facing = static_cast<Dir>(event.facing & 3);
        add.movement = event.movement;
        set_object_place(add, event.x, event.z, event.y);
        m_objects.emplace_back(add);
        return &m_objects.back();
    }
    return nullptr;
}

void World::create_objects(){
    for (const ObjectEvent& event : m_events.objects){
        //  Script 0xFFFF: a copy of someone on the next map, for the view.
        if (event.script == 0xffff || (event.flag != 0 && flag(event.flag))){
            continue;
        }
        add_object(event.id);
    }
}

int World::trainer_of(const Object& object) const{
    int script = object.event.script;
    if (script >= 5000 && script < 7000){
        return script - 5000 + 1;
    }
    if (script >= 3000 && script < 5000){
        return script - 3000 + 1;
    }
    return 0;
}


//  From map to map.

void World::load_events(int map){
    m_events = m_decomp->events(m_decomp->map(map).events);
}

Happening& World::happened(Happening::Kind kind, int value, int count, int who){
    Happening add;
    add.kind = kind;
    add.map = m_map;
    add.x = m_place.x;
    add.z = m_place.z;
    add.dir = m_facing;
    add.who = who;
    add.value = value;
    add.count = count;
    add.place = m_place;
    return m_happenings.emplace_back(add);
}

void World::run_init(int script){
    if (script >= 0 && script != 0xffff){
        run_script(script);
    }
}

void World::change_map(int map, int x, int z, Dir dir, bool by_warp){
    m_previous_map = m_map;
    m_map = map;
    m_puzzle = Puzzle::None;
    m_place.parts = 0;
    m_matrix = m_decomp->map(map).matrix;
    m_origin = origin_of(map);
    m_facing = dir;
    m_place = Place();
    m_place.x = x;
    m_place.z = z;
    m_place.y = m_origin.start_y;
    height(x, z, m_place.y, m_place.y);
    m_journal.maps.emplace_back(map);
    happened(Happening::MapChange);
    m_visited.insert(map);
    if (m_trace != nullptr){
        *m_trace << "  map " << where() << "\n";
    }

    for (int i = 1; i <= MAP_LOCAL_FLAGS; i++){
        m_flags.erase(i);
    }
    for (int i = 0; i < MAP_LOCAL_VARS; i++){
        m_vars.erase(VARS + i);
    }
    m_strength = false;
    if (by_warp && !m_decomp->map(map).bike){
        m_bike = false;
    }
    if (by_warp && on_ds()){
        m_forced_bike = false;
        m_flags.erase(m_decomp->facts()->constant("FLAG_FORCE_BIKING_IN_GATE"));
        m_flags.erase(m_decomp->facts()->constant("FLAG_ON_CYCLING_ROAD"));
    }
    if (is_platinum()){
        platinum_room();
    }
    load_events(map);
    m_objects.clear();
    const InitScripts& init = m_decomp->init_scripts(m_decomp->map(map).init_scripts);
    run_init(init.on_transition);
    create_objects();
    run_init(init.on_load);
    if (m_puzzle == Puzzle::Distortion){
        distortion_create();
    }
    run_init(init.on_resume);
}

void World::cross_border(int map){
    m_previous_map = m_map;
    m_map = map;
    m_journal.maps.emplace_back(map);
    happened(Happening::MapChange, 0, 1);
    m_visited.insert(map);
    if (m_trace != nullptr){
        *m_trace << "  over the border: " << where() << "\n";
    }
    for (int i = 1; i <= MAP_LOCAL_FLAGS; i++){
        m_flags.erase(i);
    }
    for (int i = 0; i < MAP_LOCAL_VARS; i++){
        m_vars.erase(VARS + i);
    }
    m_strength = false;
    load_events(map);
    std::deque<Object> stay;
    for (const Object& object : m_objects){
        if (object.persistent){
            stay.emplace_back(object);
        }
    }
    m_objects = std::move(stay);
    run_init(m_decomp->init_scripts(m_decomp->map(map).init_scripts).on_transition);
    create_objects();
}

void World::refresh_after_battle(){
    const InitScripts& init = m_decomp->init_scripts(m_decomp->map(m_map).init_scripts);
    run_init(init.on_load);
    if (m_puzzle == Puzzle::Distortion){
        distortion_create();
    }
    run_init(init.on_resume);
}

void World::warp_to(int map, int x, int z, Dir dir){
    change_map(map, x, z, dir, true);
}

//  The place where Fly lands (UNK_020F2224 in arm9/asm/unk_02034E84.s of pokediamond).
//  The two places of the Pokemon League are opened by scripts, not by being there: left out.
struct FlyPlace{
    int map;
    int x;
    int z;
};
static const FlyPlace FLY_PLACES[] = {
    {0x019B, 0x0074, 0x0376}, {0x01A2, 0x00B1, 0x034B}, {0x01AA, 0x00B0, 0x029B},
    {0x01B1, 0x0236, 0x0291}, {0x01BA, 0x01D8, 0x021B}, {0x0003, 0x00B4, 0x0309},
    {0x0021, 0x003A, 0x02D3}, {0x002D, 0x012F, 0x02F5}, {0x0041, 0x0131, 0x0213},
    {0x0056, 0x01D1, 0x02BA}, {0x0078, 0x0258, 0x0330}, {0x0084, 0x02CD, 0x0264},
    {0x0096, 0x035C, 0x0311}, {0x00A5, 0x017B, 0x00EA}, {0x00BC, 0x0287, 0x01B0},
    {0x01C2, 0x0291, 0x0153}, {0x01C9, 0x0327, 0x01CA},
};

void World::fly(int map){
    if (m_watch){
        m_watch(*this);
    }
    if (item_count(HM01 + 1) == 0 || !badge(2)){
        throw WorldError(where() + ": cannot Fly yet");
    }
    if (!this->map().fly){
        throw WorldError(where() + ": cannot Fly from here");
    }
    if (m_partner){
        throw WorldError(where() + ": cannot Fly with a partner");
    }
    for (const FlyPlace& place : FLY_PLACES){
        if (place.map != map){
            continue;
        }
        if (m_visited.count(map) == 0){
            throw WorldError(where() + ": cannot Fly to " + m_decomp->map(map).name + ", the player has not been there");
        }
        happened(Happening::Fly, map);
        warp_to(map, place.x, place.z, Dir::South);
        settle();
        return;
    }
    throw WorldError(where() + ": " + m_decomp->map(map).name + " is no place for Fly");
}

int World::warp_at(int x, int z) const{
    for (size_t i = 0; i < m_events.warps.size(); i++){
        if (m_events.warps[i].x == x && m_events.warps[i].z == z){
            return static_cast<int>(i);
        }
    }
    return -1;
}

void World::follow_warp(size_t index, Dir dir){
    if (m_puzzle == Puzzle::Doors && dir == Dir::North){
        if (m_right_door != static_cast<int>(index)){
            throw WorldError(where() + ": the game draws which of these doors is the right one");
        }
        m_right_door = -1;
    }
    m_warps_taken++;
    WarpEvent warp = m_events.warps[index];
    Location from;
    from.map = m_map;
    from.warp = static_cast<int>(index);
    from.x = m_place.x;
    from.z = m_place.z;
    from.dir = m_facing;
    Location to;
    if (warp.map == WARP_DYNAMIC || warp.warp == 0x100){
        if (m_special.map < 0){
            throw WorldError(where() + ": a warp back to a place that was never set");
        }
        to = m_special;
    }else{
        to.map = warp.map;
        to.warp = warp.warp;
    }
    m_entrance = from;
    int x = to.x;
    int z = to.z;
    if (to.warp >= 0){
        const ZoneEvents& events = m_decomp->events(m_decomp->map(to.map).events);
        if (static_cast<size_t>(to.warp) >= events.warps.size()){
            throw WorldError(where() + ": a warp to a warp that does not exist");
        }
        const WarpEvent& arrive_at = events.warps[static_cast<size_t>(to.warp)];
        x = arrive_at.x;
        z = arrive_at.z;
        if (arrive_at.map == WARP_DYNAMIC){
            m_special = m_entrance;
        }
    }
    change_map(to.map, x, z, dir, true);
    //  Out of a door: one step down, off its tile.
    if (behaviour(m_place.x, m_place.z) == Tiles::DOOR){
        m_facing = Dir::South;
        m_place.z++;
        height(m_place.x, m_place.z, m_place.y, m_place.y);
        happened(Happening::Carried, 0, 1);
    }
}


void World::describe(std::ostream& out, bool all) const{
    const Names& names = m_decomp->names();
    out << where() << " y " << m_place.y / 4096 << (m_place.surf ? " on the water" : "") << ", looks " << dir_name(m_facing) << ", script file "
        << map().scripts << "\n";
    auto way = [&](const std::function<bool(const Place&)>& here, int trigger, int warp){
        Goal goal;
        goal.here = here;
        goal.trigger = trigger;
        goal.warp = warp;
        int cost = distance(goal);
        return cost < 0 ? std::string("NO WAY") : std::to_string(cost);
    };
    for (const Object& object : m_objects){
        const std::string gfx = names.gfx_name(object.event.gfx);
        if (object.map != m_map && is_platinum()){
            continue;       //  A floor lower, in the Distortion World
        }
        if (!all && (gfx.find("SIGN") != std::string::npos || gfx == "VENT" || gfx == "BERRY_SOIL" || gfx == "ROCK_SMASH" || gfx == "CUT_TREE")){
            continue;
        }
        std::string cost = way([&](const Place& place){
            for (int d = 0; d < 4; d++){
                int tx = place.x + DIR_DX[d];
                int tz = place.z + DIR_DZ[d];
                if (behaviour(tx, tz) == Tiles::TABLE){
                    tx += DIR_DX[d];
                    tz += DIR_DZ[d];
                }
                if (tx == object.x && tz == object.z){
                    return true;
                }
            }
            return false;
        }, -1, -1);
        int trainer = trainer_of(object);
        if (!all && cost == "NO WAY"){
            continue;
        }
        out << "  object " << object.event.id << " (" << object.x << ", " << object.z << ") " << gfx << " "
            << names.movement(object.movement) << " script " << object.event.script << " way " << cost;
        if (trainer != 0){
            out << " TRAINER " << trainer << " " << name_of(trainer) << (trainer_beaten(trainer) ? " (beaten)" : "") << " sees "
                << object.event.data0;
        }
        out << "\n";
    }
    for (const CoordEvent& event : m_events.triggers){
        if (!all && var(event.var) != event.value){
            continue;
        }
        out << "  trigger " << event.script << " (" << event.x << ", " << event.z << ") " << event.width << "x" << event.length << " "
            << names.var(event.var) << " == " << event.value;
        if (var(event.var) == event.value){
            out << " ON, way " << way([&](const Place& place){
                return
                    place.x >= event.x && place.x < event.x + event.width && place.z >= event.z && place.z < event.z + event.length;
            }, event.script, -1);
        }
        out << "\n";
    }
    for (const FrameScript& frame : m_decomp->init_scripts(map().init_scripts).on_frame){
        if (!all){
            break;
        }
        out << "  on frame " << names.var(frame.var) << " == " << frame.value << " -> " << frame.script << "\n";
    }
    for (size_t i = 0; i < m_events.warps.size(); i++){
        const WarpEvent& warp = m_events.warps[i];
        int z = behaviour(warp.x, warp.z) == Tiles::DOOR ? warp.z + 1 : warp.z;
        std::string cost = way([&](const Place& place){ return place.x == warp.x && place.z == z; }, -1, static_cast<int>(i));
        if (!all && cost == "NO WAY"){
            continue;
        }
        out << "  warp " << i << " (" << warp.x << ", " << warp.z << ") -> "
            << (static_cast<size_t>(warp.map) < m_decomp->maps().size() ? m_decomp->map(warp.map).name : "back") << " way " << cost << "\n";
    }
    for (const BgEvent& event : m_events.signs){
        if (!all && event.kind == 2){
            continue;
        }
        out << "  sign (" << event.x << ", " << event.z << ") kind " << event.kind << " script " << event.script << "\n";
    }
}


std::string World::name_of(int trainer) const{
    const std::vector<Trainer>& trainers = m_decomp->trainers();
    if (trainer <= 0 || static_cast<size_t>(trainer) >= trainers.size()){
        return "trainer " + std::to_string(trainer);
    }
    const Trainer& data = trainers[static_cast<size_t>(trainer)];
    return data.trainer_class + " " + data.name;
}
std::string World::team_of(int trainer) const{
    const std::vector<Trainer>& trainers = m_decomp->trainers();
    std::string ret;
    if (trainer <= 0 || static_cast<size_t>(trainer) >= trainers.size()){
        return ret;
    }
    for (const TrainerMon& mon : trainers[static_cast<size_t>(trainer)].party){
        ret += (ret.empty() ? "" : ", ") + mon.species + " " + std::to_string(mon.level);
    }
    return ret;
}


}
}
