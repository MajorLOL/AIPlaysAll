/*  FRLG Story Generator: the overworld of the Hoenn games, played by inputs
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  The map, the player and the people. Function names in the comments are
 *  those of pret/pokeemerald; pokeruby's code is the same there, or what
 *  differs stands under ruby().
 *
 */

#include <algorithm>
#include <cstdlib>
#include <iterator>
#include <stdexcept>
#include "EmeraldWorld.h"

namespace PokemonAutomation{
namespace FRLGStoryGen{


namespace{
//  Block of the map grid (include/global.fieldmap.h).
constexpr int METATILE_BITS = 0x3FF;
constexpr int COLLISION_BITS = 0xC00;
constexpr int COLLISION_SHIFT = 10;
constexpr int ELEVATION_SHIFT = 12;
constexpr int NOTHING_THERE = COLLISION_BITS;   //  a border: metatile 0, no way through
//  TrySpawnObjectEvents: how far from the player people exist.
constexpr int VIEW_LEFT = 9;
constexpr int VIEW_RIGHT = 10;
constexpr int VIEW_UP = 7;
constexpr int VIEW_DOWN = 9;
constexpr int MANY = 2000;
}


int EmeraldWorld::dx(int direction){
    return direction == WEST ? -1 : direction == EAST ? 1 : 0;
}
int EmeraldWorld::dy(int direction){
    return direction == NORTH ? -1 : direction == SOUTH ? 1 : 0;
}
EmeraldWorld::Direction EmeraldWorld::opposite(int direction){
    return direction == NORTH ? SOUTH : direction == SOUTH ? NORTH : direction == WEST ? EAST : direction == EAST ? WEST : NO_DIRECTION;
}
const char* EmeraldWorld::direction_name(int direction){
    return direction == NORTH ? "UP" : direction == SOUTH ? "DOWN" : direction == WEST ? "LEFT" : direction == EAST ? "RIGHT" : "-";
}
EmeraldWorld::Direction EmeraldWorld::direction_from_name(const std::string& name){
    return name == "UP" ? NORTH : name == "DOWN" ? SOUTH : name == "LEFT" ? WEST : name == "RIGHT" ? EAST : NO_DIRECTION;
}


EmeraldWorld::EmeraldWorld(const std::string& root, HoennGame game) : m_code(root, game), m_root(root){
    read_tables();
    new_game();
}

namespace{
//  What this model calls by Emerald's name, and what pokeruby has for it:
//  another name, or a number where its code has only that.
const std::map<std::string, std::string>& ruby_constants(){
    static const std::map<std::string, std::string> LIST = {
        //  include/constants/metatile_behaviors.h
        {"MB_EAST_ARROW_WARP", "MB_UNUSED_EAST_ARROW_WARP"}, {"MB_DEEP_SOUTH_WARP", "MB_UNUSED_DEEP_SOUTH_WARP"},
        {"MB_EASTWARD_CURRENT", "MB_UNUSED_EASTWARD_CURRENT"}, {"MB_DEEP_WATER", "MB_UNUSED_DEEP_WATER"},
        {"MB_INTERIOR_DEEP_WATER", "MB_SEMI_DEEP_WATER"},
        {"MB_PACIFIDLOG_VERTICAL_LOG_TOP", "MB_PACIFIDLOG_VERTICAL_LOG_1"},
        {"MB_PACIFIDLOG_VERTICAL_LOG_BOTTOM", "MB_PACIFIDLOG_VERTICAL_LOG_2"},
        {"MB_PACIFIDLOG_HORIZONTAL_LOG_LEFT", "MB_PACIFIDLOG_HORIZONTAL_LOG_1"},
        {"MB_PACIFIDLOG_HORIZONTAL_LOG_RIGHT", "MB_PACIFIDLOG_HORIZONTAL_LOG_2"},
        //  include/constants/map_types.h, is_map_type_1_2_3_5_or_6 (src/overworld.c)
        {"MAP_TYPE_OCEAN_ROUTE", "MAP_TYPE_6"},
        //  ClearTempFieldEventData: TEMP_FLAGS_SIZE is 4 bytes, TEMP_VARS_SIZE 32
        {"TEMP_FLAGS_START", "0x1"}, {"TEMP_FLAGS_END", "0x1F"}, {"TEMP_VARS_START", "0x4000"}, {"TEMP_VARS_END", "0x400F"},
        {"TRAINER_FLAGS_START", "TRAINER_FLAG_START"},
        //  gUnknown_08376364 (src/field_tasks.c)
        {"STEP_CB_DUMMY", "0"}, {"STEP_CB_ASH", "1"}, {"STEP_CB_TRUCK", "5"}, {"STEP_CB_CRACKED_FLOOR", "7"},
        //  GiveMonToPlayer (src/pokemon_2.c), SendMonToPC
        {"MON_GIVEN_TO_PARTY", "0"}, {"MON_GIVEN_TO_PC", "1"}, {"PARTY_NOTHING_CHOSEN", "0xFF"},
        //  include/constants/items.h
        {"ITEM_TM01", "ITEM_TM01_FOCUS_PUNCH"}, {"ITEM_HM08", "ITEM_HM08_DIVE"},
    };
    return LIST;
}
}

//  A number, or a constant by its name.
int EmeraldWorld::number(const char* constant) const{
    auto it = m_numbers.find(constant);
    if (it != m_numbers.end()){
        return it->second;
    }
    if (ruby()){
        auto other = ruby_constants().find(constant);
        if (other != ruby_constants().end()){
            const int x = number(other->second.c_str());
            m_numbers.emplace(constant, x);
            return x;
        }
    }
    std::string name = constant;
    int64_t x = 0;
    if (!name.empty()){
        char* end = nullptr;
        x = std::strtoll(constant, &end, 0);
        if (*end != '\0'){
            x = m_code.constant(name);
        }
    }
    m_numbers.emplace(name, static_cast<int>(x));
    return static_cast<int>(x);
}


//  The start

void EmeraldWorld::new_game(bool female){
    //  pokeruby's FLAGS_COUNT is the size of gSaveBlock1.flags in bytes.
    m_flags.assign(static_cast<size_t>(number("FLAGS_COUNT")) * (ruby() ? 8 : 1), 0);
    m_vars.assign(static_cast<size_t>(number("VARS_END") - number("VARS_START") + 1), 0);
    m_special_vars.assign(0x20, 0);
    m_bag.clear();
    m_pc_items.clear();
    add_item(number("ITEM_NONE"), 0);
    m_pc_items[number("ITEM_POTION")] = 1;      //  NewGameInitPCItems
    m_party.clear();
    m_saved_party.clear();
    m_female = female;
    m_script = Context();
    m_wait = Wait::NONE;
    m_warping = false;
    m_took_step = false;
    m_sliding = false;
    m_surfing = false;
    m_step_callback = 0;
    m_moving.clear();
    take_frames();
    m_events.clear();
    m_objects.clear();
    m_approaching.clear();
    m_location = m_last_warp = m_dynamic_warp = m_hole_warp = m_escape_warp = WarpTo();
    //  SetDefaultFlagsAndVars and the like: InitPlayerTrainerId, VAR defaults
    //  are 0. EventScript_ResetAllMapFlags runs after WarpToTruck.
    if (ruby()){
        //  NewGameInitData fills gSaveBlock1 with 0 and sets no lastHealLocation.
        m_heal_warp = {0, 0, 0, 0};
    }else{
        m_heal_warp = m_heal_places.at(static_cast<size_t>(number(
            female ? "HEAL_LOCATION_LITTLEROOT_TOWN_MAYS_HOUSE_2F" : "HEAL_LOCATION_LITTLEROOT_TOWN_BRENDANS_HOUSE_2F")));
    }
    run_at_once(m_code.address("EventScript_ResetAllMapFlags"));
    //  WarpToTruck: no warp and no place, so the middle of the map.
    warp_to({number("MAP_INSIDE_OF_TRUCK"), -1, -1, -1}, Exit::STAY);
    //  ExecuteTruckSequence (src/field_special_scene.c): when the ride is over,
    //  the door is open.
    static const std::pair<const char*, int> DOOR[] = {
        {"METATILE_InsideOfTruck_ExitLight_Top", 1}, {"METATILE_InsideOfTruck_ExitLight_Mid", 2},
        {"METATILE_InsideOfTruck_ExitLight_Bottom", 3},
    };
    for (const auto& [name, y] : DOOR){
        set_metatile(4, y, number(name));
    }
    settle();
}


//  The state

bool EmeraldWorld::flag(int id) const{
    return id > 0 && static_cast<size_t>(id) < m_flags.size() && m_flags[static_cast<size_t>(id)] != 0;
}
void EmeraldWorld::set_flag(int id, bool on){
    if (id > 0 && static_cast<size_t>(id) < m_flags.size()){
        m_flags[static_cast<size_t>(id)] = on ? 1 : 0;
    }
}
int EmeraldWorld::var(int id) const{
    //  VarGet: below VARS_START it is the number itself.
    int first = number("VARS_START");
    int special = number("SPECIAL_VARS_START");
    if (id < first){
        return id;
    }
    if (id < special){
        size_t index = static_cast<size_t>(id - first);
        return index < m_vars.size() ? m_vars[index] : 0;
    }
    size_t index = static_cast<size_t>(id - special);
    return index < m_special_vars.size() ? m_special_vars[index] : 0;
}
void EmeraldWorld::set_var(int id, int value){
    int first = number("VARS_START");
    int special = number("SPECIAL_VARS_START");
    if (id >= special){
        size_t index = static_cast<size_t>(id - special);
        if (index < m_special_vars.size()){
            m_special_vars[index] = static_cast<uint16_t>(value);
        }
    }else if (id >= first){
        size_t index = static_cast<size_t>(id - first);
        if (index < m_vars.size()){
            m_vars[index] = static_cast<uint16_t>(value);
        }
    }
}
bool EmeraldWorld::trainer_defeated(int trainer) const{
    return flag(number("TRAINER_FLAGS_START") + trainer);
}
int EmeraldWorld::item_count(int item) const{
    auto it = m_bag.find(item);
    return it == m_bag.end() ? 0 : it->second;
}
void EmeraldWorld::add_item(int item, int count){
    if (item == 0 || count == 0){
        return;
    }
    int left = item_count(item) + count;
    if (left > 0){
        m_bag[item] = left;
    }else{
        m_bag.erase(item);
    }
}

bool EmeraldWorld::can_learn(int species, const std::string& move){
    //  CanMonLearnTMHM: gTMHMLearnsets
    if (m_learnsets.empty()){
        m_learnsets = read_file(m_root + "/src/data/pokemon/tmhm_learnsets.h");
    }
    size_t at = m_learnsets.find("[" + m_code.name_of("SPECIES_", species) + "]");
    if (ruby()){
        //  "TMHM(HM01_CUT)" up to the next species.
        const size_t next = m_learnsets.find("[SPECIES_", at + 1);
        const std::string wanted = "_" + move + ")";
        for (size_t it = m_learnsets.find("TMHM(", at); at != std::string::npos && it < next; it = m_learnsets.find("TMHM(", it + 1)){
            if (m_learnsets.compare(it + 9, wanted.size(), wanted) == 0){
                return true;
            }
        }
        return false;
    }
    size_t found = m_learnsets.find("." + move + " = TRUE", at);
    return at != std::string::npos && found != std::string::npos && found < m_learnsets.find("} }", at);
}

std::vector<int> EmeraldWorld::machines(const std::string& move) const{
    std::vector<int> out;
    if (!ruby()){
        for (const char* machine : {"ITEM_HM_", "ITEM_TM_"}){
            if (m_code.has_constant(machine + move)){
                out.push_back(static_cast<int>(m_code.constant(machine + move)));
            }
        }
        return out;
    }
    //  "ITEM_HM01_CUT"
    for (const auto& [machine, count] : {std::pair<const char*, int>("ITEM_HM", 8), std::pair<const char*, int>("ITEM_TM", 50)}){
        for (int i = 1; i <= count; i++){
            const std::string name = machine + std::string(i < 10 ? "0" : "") + std::to_string(i) + "_" + move;
            if (m_code.has_constant(name)){
                out.push_back(static_cast<int>(m_code.constant(name)));
            }
        }
    }
    return out;
}

std::map<std::string, int> EmeraldWorld::snapshot() const{
    std::map<std::string, int> out;
    int trainers_first = number("TRAINER_FLAGS_START");
    int trainers_last = ruby() ? number("SYSTEM_FLAGS") - 1 : number("TRAINER_FLAGS_END");
    for (int id = number("TEMP_FLAGS_END") + 1; id < static_cast<int>(m_flags.size()); id++){
        if (!flag(id)){
            continue;
        }
        if (id >= trainers_first && id <= trainers_last){
            out[m_code.name_of("TRAINER_", id - trainers_first)] = 1;
        }else{
            out[m_code.name_of("FLAG_", id)] = 1;
        }
    }
    int first = number("VARS_START");
    for (int id = number("TEMP_VARS_END") + 1; id < first + static_cast<int>(m_vars.size()); id++){
        if (var(id) != 0){
            out[m_code.name_of("VAR_", id)] = var(id);
        }
    }
    for (const auto& [item, count] : m_bag){
        out[m_code.name_of("ITEM_", item)] = count;
    }
    return out;
}

EmeraldWorld::Place EmeraldWorld::place() const{
    Place out;
    auto it = m_maps.find(m_map);
    out.map = it == m_maps.end() ? std::string() : it->second->id;
    out.x = m_x;
    out.y = m_y;
    out.facing = static_cast<Direction>(m_facing);
    return out;
}

void EmeraldWorld::event(Event::Kind kind, std::string text, std::string script){
    if (script.empty() && m_script.active){
        script = m_code.label_at(m_script.start);
    }
    m_events.push_back({kind, std::move(text), std::move(script), place()});
}
std::vector<EmeraldWorld::Event> EmeraldWorld::take_events(){
    std::vector<Event> out;
    out.swap(m_events);
    return out;
}

void EmeraldWorld::teleport(const Place& to, bool reload){
    m_script = Context();
    m_wait = Wait::NONE;
    m_warping = false;
    m_approaching.clear();
    m_took_step = false;
    m_sliding = false;
    int id = number(to.map.c_str());
    if (reload || id != m_map){
        warp_to({id, -1, to.x, to.y}, Exit::STAY);
    }
    m_x = to.x;
    m_y = to.y;
    m_facing = to.facing == NO_DIRECTION ? m_facing : to.facing;
    m_elevation = 0;
    m_event_elevation = 0;
    take_elevation();
    m_surfing = m_surfable[static_cast<size_t>(behavior_at(m_x, m_y))] != 0;
    spawn_objects();
}


//  The map (src/fieldmap.c)

int EmeraldWorld::width() const{
    return m_layouts.at(m_layout)->width;
}
int EmeraldWorld::height() const{
    return m_layouts.at(m_layout)->height;
}

//  InitBackupMapLayoutConnections copies a strip of the next maps around the
//  map; what is neither is a border tile, and nobody walks there.
uint16_t EmeraldWorld::block(int x, int y) const{
    const Layout& here = *m_layouts.at(m_layout);
    if (x >= 0 && y >= 0 && x < here.width && y < here.height){
        return m_grid[static_cast<size_t>(y * here.width + x)];
    }
    for (const Link& next : m_maps.at(m_map)->links){
        if (next.direction == NO_DIRECTION){
            continue;
        }
        const Layout& there = *m_layouts.at(m_maps.at(next.map)->layout);
        bool vertical = next.direction == SOUTH || next.direction == NORTH;
        int nx = vertical ? x - next.offset : next.direction == WEST ? x + there.width : x - here.width;
        int ny = !vertical ? y - next.offset : next.direction == NORTH ? y + there.height : y - here.height;
        bool side = next.direction == SOUTH ? y >= here.height : next.direction == NORTH ? y < 0 :
            next.direction == WEST ? x < 0 : x >= here.width;
        if (side && nx >= 0 && ny >= 0 && nx < there.width && ny < there.height){
            return there.blocks[static_cast<size_t>(ny * there.width + nx)];
        }
    }
    return NOTHING_THERE;
}

int EmeraldWorld::metatile_at(int x, int y) const{
    return block(x, y) & METATILE_BITS;
}
int EmeraldWorld::collision_at(int x, int y) const{
    return (block(x, y) & COLLISION_BITS) >> COLLISION_SHIFT;
}
int EmeraldWorld::elevation_at(int x, int y) const{
    return block(x, y) >> ELEVATION_SHIFT;
}
int EmeraldWorld::behavior_at(int x, int y) const{
    //  MapGridGetMetatileBehaviorAt uses the current map's tilesets, for a
    //  tile of the next map too.
    return m_layouts.at(m_layout)->attributes[static_cast<size_t>(metatile_at(x, y))] & 0xFF;
}
std::pair<std::string, std::string> EmeraldWorld::tilesets() const{
    const Layout& here = *m_layouts.at(m_layout);
    return {here.primary, here.secondary};
}

//  MapGridSetMetatileIdAt: metatile and collision, the elevation stays.
void EmeraldWorld::set_metatile(int x, int y, int metatile_and_collision){
    const Layout& here = *m_layouts.at(m_layout);
    if (x < 0 || y < 0 || x >= here.width || y >= here.height){
        return;
    }
    uint16_t& there = m_grid[static_cast<size_t>(y * here.width + x)];
    there = static_cast<uint16_t>((there & 0xF000) | (metatile_and_collision & 0x0FFF));
}

//  GetIncomingConnection: the map a step over this side leads to.
const EmeraldWorld::Link* EmeraldWorld::link(int direction, int x, int y){
    for (const Link& next : map(m_map).links){
        if (next.direction != direction){
            continue;
        }
        const Layout& there = layout(map(next.map).layout);
        bool vertical = direction == SOUTH || direction == NORTH;
        int at = (vertical ? x : y) - next.offset;
        if (at >= 0 && at < (vertical ? there.width : there.height)){
            return &next;
        }
    }
    return nullptr;
}


//  The people (src/event_object_movement.c)

void EmeraldWorld::load_objects(const Map& data){
    m_templates = data.templates;
}

EmeraldWorld::Object* EmeraldWorld::object(int local_id, int on_map){
    int wanted = on_map < 0 ? m_map : on_map;
    for (Object& item : m_objects){
        if (item.local_id == local_id && item.map == wanted){
            return &item;
        }
    }
    return nullptr;
}

//  TrySpawnObjectEvents and RemoveObjectEventsOutsideView: people exist while
//  their first or present place is near the player, and start again from the
//  template when they come back into view.
void EmeraldWorld::spawn_objects(){
    auto in_view = [this](int x, int y){
        return x >= m_x - VIEW_LEFT && x <= m_x + VIEW_RIGHT && y >= m_y - VIEW_UP && y <= m_y + VIEW_DOWN;
    };
    m_objects.erase(std::remove_if(m_objects.begin(), m_objects.end(), [&](const Object& item){
        return !in_view(item.x, item.y) && !in_view(item.home_x, item.home_y);
    }), m_objects.end());
    for (const Template& t : m_templates){
        if (!in_view(t.x, t.y) || flag(t.flag) || object(t.local_id) != nullptr){
            continue;
        }
        make_object(t);
    }
}

//  InitObjectEventStateFromTemplate
void EmeraldWorld::make_object(const Template& t){
    Object item;
    item.local_id = t.local_id;
    item.map = m_map;
    item.graphics = t.graphics;
    item.x = item.home_x = t.x;
    item.y = item.home_y = t.y;
    //  UpdateObjectEventElevationAndPriority: the height of the tile, as soon
    //  as somebody is there, whatever the template says.
    const int there = elevation_at(t.x, t.y);
    item.elevation = there == 15 ? t.elevation : there;
    item.movement_type = t.movement_type;
    item.facing = static_cast<Direction>(m_first_facing.at(static_cast<size_t>(t.movement_type)));
    bool ranged = m_has_range.at(static_cast<size_t>(t.movement_type)) != 0;
    item.range_x = ranged ? std::max(1, t.range_x) : t.range_x;
    item.range_y = ranged ? std::max(1, t.range_y) : t.range_y;
    item.trainer_type = t.trainer_type;
    item.sight = t.sight;
    item.script = t.script;
    m_objects.push_back(std::move(item));
}

//  TrySpawnObjectEvent (addobject): its flag does not matter.
void EmeraldWorld::add_object(int local_id){
    for (const Template& t : m_templates){
        if (t.local_id == local_id && object(local_id) == nullptr){
            make_object(t);
            return;
        }
    }
}

void EmeraldWorld::remove_object(int local_id, int on_map){
    //  RemoveObjectEventByLocalIdAndMap: the flag of the template keeps it away.
    if (object(local_id, on_map) == nullptr){
        return;
    }
    const std::vector<Template>& templates = on_map == m_map ? m_templates : map(on_map).templates;
    for (const Template& t : templates){
        if (t.local_id == local_id){
            set_flag(t.flag, true);
        }
    }
    m_objects.erase(std::remove_if(m_objects.begin(), m_objects.end(), [&](const Object& item){
        return item.local_id == local_id && item.map == on_map;
    }), m_objects.end());
}

//  GetObjectEventIdByPosition / DoesObjectCollideWithObjectAt: the index, -1 =
//  nobody. Elevation 0 meets all.
int EmeraldWorld::object_at(int x, int y, int elevation, bool any_elevation) const{
    for (size_t i = 0; i < m_objects.size(); i++){
        const Object& item = m_objects[i];
        if (item.x == x && item.y == y &&
            (any_elevation || item.elevation == elevation || item.elevation == 0 || elevation == 0)
        ){
            return static_cast<int>(i);
        }
    }
    return -1;
}


bool EmeraldWorld::outdoors(int map_type) const{        //  IsMapTypeOutdoors
    return map_type == number("MAP_TYPE_ROUTE") || map_type == number("MAP_TYPE_TOWN") || map_type == number("MAP_TYPE_UNDERWATER") ||
        map_type == number("MAP_TYPE_CITY") || map_type == number("MAP_TYPE_OCEAN_ROUTE");
}

bool EmeraldWorld::can_run() const{
    static const char* const DISALLOWED[] = {
        "MB_NO_RUNNING", "MB_LONG_GRASS", "MB_HOT_SPRINGS", "MB_PACIFIDLOG_VERTICAL_LOG_TOP", "MB_PACIFIDLOG_VERTICAL_LOG_BOTTOM",
        "MB_PACIFIDLOG_HORIZONTAL_LOG_LEFT", "MB_PACIFIDLOG_HORIZONTAL_LOG_RIGHT",
    };
    const Map& here = *m_maps.at(m_map);
    if (!flag("FLAG_SYS_B_DASH") || m_surfing || (ruby() ? here.type == number("MAP_TYPE_INDOOR") : !here.running)){
        return false;
    }
    const int behavior = behavior_at(m_x, m_y);
    for (const char* name : DISALLOWED){
        if (behavior == number(name)){
            return false;
        }
    }
    return behavior != number("MB_FORTREE_BRIDGE") || (m_event_elevation & 1) != 0;
}

int EmeraldWorld::light_radius() const{
    static const std::vector<int> EMERALD{200, 72, 64, 56, 48, 40, 32, 24, 0};
    static const std::vector<int> RUBY{200, 72, 56, 40, 24};        //  gMaxFlashLevel is 4 there
    const std::vector<int>& radii = ruby() ? RUBY : EMERALD;
    //  SetFlashLevel
    return m_flash_level < 0 || static_cast<size_t>(m_flash_level) >= radii.size() ? radii[0] : radii[static_cast<size_t>(m_flash_level)];
}

bool EmeraldWorld::wild_pokemon_at(int x, int y) const{
    //  StandardWildEncounter: MetatileBehavior_IsLandWildEncounter
    size_t behavior = static_cast<size_t>(behavior_at(x, y));
    return m_wild_maps.count(m_map) != 0 && m_wild[behavior] != 0 && m_surfable[behavior] == 0;
}

//  The tiles of a fixed round, and how the walker looks there:
//  MovementType_WalkSequence*_Step1 and MoveNextDirectionInSequence;
//  MovementType_WalkBackAndForth_Step1 and _Step2 (out to the range, and back).
std::vector<EmeraldWorld::Place> EmeraldWorld::round_of(size_t index){
    std::vector<Place> out;
    const Object walker = m_objects[index];
    std::string name = m_code.name_of("MOVEMENT_TYPE_", walker.movement_type);
    const std::string start = "MOVEMENT_TYPE_WALK_SEQUENCE_";
    for (const char* back_and_forth : {"WALK_UP_AND_DOWN", "WALK_DOWN_AND_UP", "WALK_LEFT_AND_RIGHT", "WALK_RIGHT_AND_LEFT"}){
        if (name == std::string("MOVEMENT_TYPE_") + back_and_forth){
            const int way = m_first_facing.at(static_cast<size_t>(walker.movement_type));
            Place at{"", walker.home_x, walker.home_y, static_cast<Direction>(way)};
            const int range = dx(way) != 0 ? walker.range_x : walker.range_y;
            for (int i = 0; i < range && collision(at.x + dx(way), at.y + dy(way), at.x, at.y, walker.elevation, way,
                static_cast<int>(index)) == Collision::NONE; i++
            ){
                at.x += dx(way);
                at.y += dy(way);
                out.push_back(at);
            }
            for (at.facing = opposite(way); at.x != walker.home_x || at.y != walker.home_y;){
                out.push_back(at);
                at.x += dx(at.facing);
                at.y += dy(at.facing);
            }
            out.push_back(at);
            return out;
        }
    }
    if (name.compare(0, start.size(), start) != 0){
        return out;
    }
    std::vector<int> way;
    name = name.substr(start.size()) + "_";
    for (size_t at = 0; at < name.size(); at = name.find('_', at) + 1){
        way.push_back(direction_from_name(name.substr(at, name.find('_', at) - at)));
    }
    if (way.size() != 4){
        return out;
    }
    //  "UP_DOWN_..." turns at home after the second part, a rectangle after
    //  the third.
    size_t home_part = way[1] == opposite(way[0]) ? 1 : 2;
    int x = walker.home_x;
    int y = walker.home_y;
    size_t part = 0;
    for (int steps = 0; steps < 200; steps++){
        if (part == home_part && (dx(way[part]) != 0 ? x == walker.home_x : y == walker.home_y)){
            part++;
        }
        if (part == 3 && x == walker.home_x && y == walker.home_y){
            break;                          //  once round
        }
        //  IsCoordOutsideObjectEventMovementRange
        int to_x = x + dx(way[part]);
        int to_y = y + dy(way[part]);
        if ((walker.range_x != 0 && std::abs(to_x - walker.home_x) > walker.range_x) ||
            (walker.range_y != 0 && std::abs(to_y - walker.home_y) > walker.range_y)
        ){
            if (++part > 3){
                break;
            }
            to_x = x + dx(way[part]);
            to_y = y + dy(way[part]);
            out.push_back({"", x, y, static_cast<Direction>(way[part])});
        }
        const Collision there = collision(to_x, to_y, x, y, walker.elevation, way[part], static_cast<int>(index));
        const int other = object_at(to_x, to_y, walker.elevation);
        const bool goes_on = there == Collision::OBJECT && other >= 0 && !(to_x == m_x && to_y == m_y) &&
            m_code.name_of("MOVEMENT_TYPE_", m_objects[static_cast<size_t>(other)].movement_type).find("_WALK_") != std::string::npos;
        if (there != Collision::NONE && !goes_on){
            break;                          //  walks on the spot from here on
        }
        x = to_x;
        y = to_y;
        out.push_back({"", x, y, static_cast<Direction>(way[part])});
    }
    return out;
}

void EmeraldWorld::move_object(int local_id, int x, int y){
    if (Object* item = object(local_id)){
        item->x = x;
        item->y = y;
    }
}

bool EmeraldWorld::wait_for_someone(int which){
    const int x = m_x + dx(m_facing);
    const int y = m_y + dy(m_facing);
    int found = -1;
    for (size_t i = 0; i < m_objects.size() && found < 0; i++){
        const std::vector<Place> tiles = round_of(i);
        if (std::any_of(tiles.begin(), tiles.end(), [&](const Place& tile){ return tile.x == x && tile.y == y; }) && which-- == 0){
            found = static_cast<int>(i);
        }
    }
    if (found < 0){
        return false;
    }
    //  Whoever stands there now goes on to where they started.
    for (Object& other : m_objects){
        if (other.x == x && other.y == y){
            other.x = other.home_x;
            other.y = other.home_y;
        }
    }
    m_objects[static_cast<size_t>(found)].x = x;
    m_objects[static_cast<size_t>(found)].y = y;
    return true;
}


//  Collision (GetCollisionAtCoords, CheckForObjectEventCollision)

bool EmeraldWorld::on_border(int x, int y){
    //  GetMapBorderIdAt == CONNECTION_INVALID
    int w = width();
    int h = height();
    if (x >= 0 && y >= 0 && x < w && y < h){
        return false;
    }
    int direction = y < 0 ? NORTH : y >= h ? SOUTH : x < 0 ? WEST : EAST;
    return link(direction, x, y) == nullptr;
}

EmeraldWorld::Collision EmeraldWorld::collision(int x, int y, int from_x, int from_y, int elevation, int direction, int self){
    auto blocks = [this](int behavior, int way){
        //  MetatileBehavior_IsNorthBlocked ...
        auto is = [&](std::initializer_list<const char*> names){
            return std::any_of(names.begin(), names.end(), [&](const char* name){ return number(name) == behavior; });
        };
        switch (way){
        case NORTH:
            return is({"MB_IMPASSABLE_NORTH", "MB_IMPASSABLE_NORTHEAST", "MB_IMPASSABLE_NORTHWEST", "MB_IMPASSABLE_SOUTH_AND_NORTH"});
        case SOUTH:
            return is({"MB_IMPASSABLE_SOUTH", "MB_IMPASSABLE_SOUTHEAST", "MB_IMPASSABLE_SOUTHWEST", "MB_IMPASSABLE_SOUTH_AND_NORTH"});
        case EAST:
            return is({"MB_IMPASSABLE_EAST", "MB_IMPASSABLE_NORTHEAST", "MB_IMPASSABLE_SOUTHEAST", "MB_IMPASSABLE_WEST_AND_EAST",
                "MB_SECRET_BASE_BREAKABLE_DOOR"});
        default:
            return is({"MB_IMPASSABLE_WEST", "MB_IMPASSABLE_NORTHWEST", "MB_IMPASSABLE_SOUTHWEST", "MB_IMPASSABLE_WEST_AND_EAST",
                "MB_SECRET_BASE_BREAKABLE_DOOR"});
        }
    };
    if (collision_at(x, y) != 0 || on_border(x, y) ||
        blocks(behavior_at(from_x, from_y), direction) || blocks(behavior_at(x, y), opposite(direction))
    ){
        return Collision::IMPASSABLE;       //  IsMetatileDirectionallyImpassable
    }
    int there = elevation_at(x, y);
    if (elevation != 0 && there != 0 && there != 15 && there != elevation){
        return Collision::ELEVATION;        //  IsElevationMismatchAt
    }
    int other = object_at(x, y, elevation);
    if (other >= 0 && other != self){
        return Collision::OBJECT;
    }
    if (self >= 0 && x == m_x && y == m_y && (m_elevation == elevation || m_elevation == 0 || elevation == 0)){
        return Collision::OBJECT;           //  the player
    }
    return Collision::NONE;
}

EmeraldWorld::Collision EmeraldWorld::player_collision(int direction){
    int x = m_x + dx(direction);
    int y = m_y + dy(direction);
    Collision out = collision(x, y, m_x, m_y, m_elevation, direction, -1);
    if (out == Collision::ELEVATION && m_surfing && elevation_at(x, y) == 3 && object_at(x, y, 3) < 0){
        return Collision::STOP_SURFING;     //  CanStopSurfing
    }
    int behavior = behavior_at(x, y);
    int ledge = direction == SOUTH ? number("MB_JUMP_SOUTH") : direction == NORTH ? number("MB_JUMP_NORTH") :
        direction == WEST ? number("MB_JUMP_WEST") : number("MB_JUMP_EAST");
    if (behavior == ledge){
        return Collision::LEDGE;            //  GetLedgeJumpDirection
    }
    if (out == Collision::OBJECT && flag("FLAG_SYS_USE_STRENGTH")){
        //  TryPushBoulder
        int index = object_at(x, y, 0, true);
        if (index >= 0 && m_objects[static_cast<size_t>(index)].graphics == "OBJ_EVENT_GFX_PUSHABLE_BOULDER"){
            Object& boulder = m_objects[static_cast<size_t>(index)];
            int to_x = boulder.x + dx(direction);
            int to_y = boulder.y + dy(direction);
            int to = behavior_at(to_x, to_y);
            if (collision(to_x, to_y, boulder.x, boulder.y, boulder.elevation, direction, index) == Collision::NONE &&
                to != number("MB_NON_ANIMATED_DOOR") && to != number("MB_WATER_DOOR") && to != number("MB_DEEP_SOUTH_WARP")
            ){
                boulder.x = to_x;
                boulder.y = to_y;
                return Collision::PUSHED_BOULDER;
            }
        }
    }
    if (out == Collision::NONE){
        //  CheckAcroBikeCollision: only the Acro Bike rides on these.
        if (behavior == number("MB_BUMPY_SLOPE") || behavior == number("MB_ISOLATED_VERTICAL_RAIL") ||
            behavior == number("MB_ISOLATED_HORIZONTAL_RAIL") || behavior == number("MB_VERTICAL_RAIL") ||
            behavior == number("MB_HORIZONTAL_RAIL")
        ){
            return Collision::ROTATING_GATE;
        }
    }
    return out;
}

bool EmeraldWorld::can_walk(int direction){
    Collision found = Collision::IMPASSABLE;
    if (flag("FLAG_SYS_USE_STRENGTH")){
        std::vector<Object> before = m_objects;     //  asking pushes a boulder
        found = player_collision(direction);
        m_objects = std::move(before);
    }else{
        found = player_collision(direction);
    }
    return found == Collision::NONE || found == Collision::LEDGE || found == Collision::STOP_SURFING;
}


//  Moving

//  ObjectEventUpdateElevation at the end of a step.
void EmeraldWorld::take_elevation(){
    int here = elevation_at(m_x, m_y);
    if (here == 15){
        return;
    }
    m_elevation = here;
    if (here != 0){
        m_event_elevation = here;
    }
}

//  One movement of the player, over the edge to the next map too (CameraMove).
//  No event of the tile is looked at here.
void EmeraldWorld::move_player(int direction, int step_x, int step_y){
    int x = m_x + step_x;
    int y = m_y + step_y;
    int side = y < 0 ? NORTH : y >= height() ? SOUTH : x < 0 ? WEST : x >= width() ? EAST : 0;
    const Link* next = side == 0 ? nullptr : link(side, m_x, m_y);
    m_last_direction = direction;
    if (next != nullptr){
        cross(*next, side);
    }else{
        m_x = x;
        m_y = y;
    }
    take_elevation();
    spawn_objects();
}

//  LoadMapFromCameraTransition: the next map without a warp. The people of the
//  old map stay until they are out of view.
void EmeraldWorld::cross(const Link& to, int direction){
    int id = to.map;
    int offset = to.offset;
    int old_width = width();
    int old_height = height();
    const Layout& there = layout(map(id).layout);
    bool vertical = direction == NORTH || direction == SOUTH;
    int shift_x = vertical ? -offset : direction == WEST ? there.width : -old_width;
    int shift_y = !vertical ? -offset : direction == NORTH ? there.height : -old_height;
    std::string from = map(m_map).folder;
    for (Object& item : m_objects){
        item.x += shift_x;
        item.y += shift_y;
        item.home_x += shift_x;
        item.home_y += shift_y;
    }
    m_x += dx(direction) + shift_x;
    m_y += dy(direction) + shift_y;
    load_map({id, -1, m_x, m_y}, true);
    event(Event::Kind::CONNECTION, "from " + from);
}

EmeraldWorld::Walk EmeraldWorld::face(int direction){
    if (!idle()){
        return Walk::BUSY;
    }
    if (m_facing == direction){
        return walk(direction);
    }
    m_facing = direction;
    settle();
    return Walk::BUMPED;
}

//  ProcessPlayerFieldInput and PlayerNotOnBikeMoving with a direction held.
EmeraldWorld::Walk EmeraldWorld::walk(int direction){
    if (!idle() || direction == NO_DIRECTION){
        return Walk::BUSY;
    }
    m_facing = direction;           //  PlayerNotOnBikeTurningInPlace
    if (try_arrow_warp(direction) || try_door(direction)){
        settle();
        return Walk::WARPED;
    }
    Walk out = Walk::MOVED;
    switch (player_collision(direction)){
    case Collision::NONE:
        move_player(direction, dx(direction), dy(direction));
        break;
    case Collision::STOP_SURFING:
        //  CreateStopSurfingTask: jumps onto the land.
        m_surfing = false;
        move_player(direction, dx(direction), dy(direction));
        break;
    case Collision::LEDGE:
        //  PlayerJumpLedge: two tiles, whatever lies there.
        move_player(direction, dx(direction), dy(direction));
        move_player(direction, dx(direction), dy(direction));
        out = Walk::JUMPED;
        break;
    case Collision::PUSHED_BOULDER:
        return Walk::PUSHED;
    default:
        return Walk::BUMPED;
    }
    int warps = m_warps;
    m_took_step = true;
    m_sliding = true;               //  runningState MOVING
    settle();
    return m_warps != warps ? Walk::WARPED : out;
}


//  Warps (src/field_control_avatar.c, src/overworld.c, src/field_screen_effect.c)

int EmeraldWorld::warp_at(int x, int y) const{
    const std::vector<WarpEvent>& warps = m_maps.at(m_map)->warps;
    for (size_t i = 0; i < warps.size(); i++){
        //  GetWarpEventAtPosition
        if (warps[i].x == x && warps[i].y == y && (warps[i].elevation == m_event_elevation || warps[i].elevation == 0)){
            return static_cast<int>(i);
        }
    }
    return -1;
}

bool EmeraldWorld::try_arrow_warp(int direction){
    int behavior = behavior_at(m_x, m_y);
    auto is = [&](std::initializer_list<const char*> names){
        return std::any_of(names.begin(), names.end(), [&](const char* name){ return number(name) == behavior; });
    };
    //  IsArrowWarpMetatileBehavior
    bool arrow = direction == NORTH ? is({"MB_NORTH_ARROW_WARP", "MB_STAIRS_OUTSIDE_ABANDONED_SHIP"}) :
        direction == SOUTH ? is({"MB_SOUTH_ARROW_WARP", "MB_WATER_SOUTH_ARROW_WARP", "MB_SHOAL_CAVE_ENTRANCE"}) :
        direction == WEST ? is({"MB_WEST_ARROW_WARP"}) : is({"MB_EAST_ARROW_WARP"});
    int index = arrow ? warp_at(m_x, m_y) : -1;
    if (index < 0){
        return false;
    }
    warp_event(index);
    warp_to(m_next_warp, Exit::DEFAULT);
    return true;
}

bool EmeraldWorld::try_door(int direction){
    int x = m_x;
    int y = m_y - 1;
    if (direction != NORTH || behavior_at(x, y) != number("MB_ANIMATED_DOOR")){
        return false;
    }
    int index = warp_at(x, y);
    if (index < 0){
        return false;
    }
    warp_event(index);
    warp_to(m_next_warp, Exit::DEFAULT);
    return true;
}

//  SetupWarp
void EmeraldWorld::warp_event(int index){
    const WarpEvent warp = m_maps.at(m_map)->warps.at(static_cast<size_t>(index));
    int dynamic = number("MAP_DYNAMIC");
    if ((warp.map & 0xFF) == (dynamic & 0xFF)){
        m_next_warp = m_dynamic_warp;
        return;
    }
    m_next_warp = {warp.map, warp.warp, -1, -1};
    const std::vector<WarpEvent>& there = map(warp.map).warps;
    size_t to = static_cast<size_t>(warp.warp);
    if (to < there.size() && (there[to].map & 0xFF) == (dynamic & 0xFF)){
        size_t same = static_cast<size_t>(index);       //  the game reads warps[warpEventId] here
        m_dynamic_warp = {m_map, same < there.size() ? there[same].warp : 0, -1, -1};
        m_dynamic_warp.warp = index;
    }
}

//  WarpIntoMap, DoMapLoadLoop and what comes after (FieldCB_DefaultWarpExit).
void EmeraldWorld::warp_to(const WarpTo& to, Exit exit){
    std::string from;
    if (m_map >= 0){
        from = map(m_map).folder + " " + std::to_string(m_x) + "," + std::to_string(m_y);
    }
    m_warping = false;
    m_script = Context();           //  CB2_LoadMap: ScriptContext_Init
    m_wait = Wait::NONE;
    m_approaching.clear();
    m_took_step = false;
    m_sliding = false;
    m_step_callback = 0;
    m_facing_locked = false;
    m_objects.clear();
    m_warps++;
    WarpTo arrival = to;
    if (arrival.map < 0){
        event(Event::Kind::PROBLEM, "a warp to nowhere");
        return;
    }
    pass(exit == Exit::DEFAULT ? WARP_FRAMES : WARP_FRAMES + PAD_FRAMES, true);
    load_map(arrival, false);
    event(Event::Kind::WARP, from);

    //  SetUpWarpExitTask: out of a door one step down, out of a cave one step
    //  ahead.
    int behavior = behavior_at(m_x, m_y);
    if (exit == Exit::DEFAULT){
        if (behavior == number("MB_ANIMATED_DOOR") || behavior == number("MB_PETALBURG_GYM_DOOR")){
            m_facing = SOUTH;
            move_player(SOUTH, 0, 1);
            pass(2 * DOOR_FRAMES + WALK_FRAMES, true);
        }else if (behavior == number("MB_NON_ANIMATED_DOOR") || behavior == number("MB_WATER_DOOR") ||
            behavior == number("MB_DEEP_SOUTH_WARP")
        ){
            move_player(m_facing, dx(m_facing), dy(m_facing));
            pass(WALK_FRAMES, true);
        }
    }else if (exit == Exit::LAVARIDGE_JUMP){
        //  Task_LavaridgeGymB1FWarpExit: MOVEMENT_ACTION_JUMP_RIGHT
        m_facing = EAST;
        move_player(EAST, 1, 0);
    }
}

void EmeraldWorld::load_map(const WarpTo& to, bool keep_place){
    m_text_box = false;
    m_faded = false;
    m_last_warp = m_location;       //  ApplyCurrentWarp
    m_location = to;
    m_hole_warp = WarpTo();
    m_map = to.map;
    Map& here = map(m_map);
    for (const Link& next : here.links){
        if (next.direction != NO_DIRECTION){
            layout(map(next.map).layout);
        }
    }
    m_layout = here.layout;
    if (!keep_place){
        //  SetPlayerCoordsFromWarp
        const Layout& data = layout(m_layout);
        if (to.warp >= 0 && static_cast<size_t>(to.warp) < here.warps.size()){
            m_x = here.warps[static_cast<size_t>(to.warp)].x;
            m_y = here.warps[static_cast<size_t>(to.warp)].y;
        }else if (to.x >= 0 && to.y >= 0){
            m_x = to.x;
            m_y = to.y;
        }else{
            m_x = data.width / 2;
            m_y = data.height / 2;
        }
    }
    load_objects(here);

    //  ClearTempFieldEventData
    for (int id = number("TEMP_FLAGS_START"); id <= number("TEMP_FLAGS_END"); id++){
        set_flag(id, false);
    }
    for (int id = number("TEMP_VARS_START"); id <= number("TEMP_VARS_END"); id++){
        set_var(id, 0);
    }
    for (const char* name : {"FLAG_SYS_ENC_UP_ITEM", "FLAG_SYS_ENC_DOWN_ITEM", "FLAG_SYS_USE_STRENGTH", "FLAG_SYS_CTRL_OBJ_DELETE"}){
        set_flag(number(name), false);
    }
    if (!ruby()){
        set_flag(number("FLAG_NURSE_UNION_ROOM_REMINDER"), false);
    }
    if (!keep_place && outdoors(here.type)){
        set_flag(number("FLAG_SYS_USE_FLASH"), false);
    }
    //  SetDefaultFlashLevel; pokeruby has fewer levels, the last but one of
    //  Emerald's looks like its last (light_radius()).
    m_flash_level = !here.dark ? 0 : flag("FLAG_SYS_USE_FLASH") ? 1 : ruby() ? 4 : 7;

    m_grid = layout(m_layout).blocks;
    run_map_script(number("MAP_SCRIPT_ON_TRANSITION"));
    m_grid = layout(m_layout).blocks;       //  InitMap; setmaplayoutindex was before
    run_map_script(number("MAP_SCRIPT_ON_LOAD"));

    if (!keep_place){
        int behavior = behavior_at(m_x, m_y);
        auto is = [&](std::initializer_list<const char*> names){
            return std::any_of(names.begin(), names.end(), [&](const char* name){ return number(name) == behavior; });
        };
        //  GetAdjustedInitialDirection
        if (is({"MB_DEEP_SOUTH_WARP"})){
            m_facing = NORTH;
        }else if (is({"MB_NON_ANIMATED_DOOR", "MB_WATER_DOOR", "MB_ANIMATED_DOOR", "MB_PETALBURG_GYM_DOOR"})){
            m_facing = SOUTH;
        }else if (is({"MB_SOUTH_ARROW_WARP", "MB_WATER_SOUTH_ARROW_WARP", "MB_SHOAL_CAVE_ENTRANCE"})){
            m_facing = NORTH;
        }else if (is({"MB_NORTH_ARROW_WARP", "MB_STAIRS_OUTSIDE_ABANDONED_SHIP"})){
            m_facing = SOUTH;
        }else if (is({"MB_WEST_ARROW_WARP"})){
            m_facing = EAST;
        }else if (is({"MB_EAST_ARROW_WARP"})){
            m_facing = WEST;
        }else if (is({"MB_UP_ESCALATOR", "MB_DOWN_ESCALATOR"})){
            m_facing = EAST;                //  Task_EscalatorWarpIn
        }else if (!is({"MB_LADDER"})){
            m_facing = SOUTH;
        }
        if (flag("FLAG_SYS_CRUISE_MODE") && here.type == number("MAP_TYPE_OCEAN_ROUTE")){
            m_facing = EAST;                //  the S.S. Tidal's corridor
        }
        m_surfing = m_surfable[static_cast<size_t>(behavior)] != 0;
        m_elevation = 0;
        m_event_elevation = 0;
        take_elevation();
    }
    run_map_script(number("MAP_SCRIPT_ON_RESUME"));
    if (!keep_place){
        spawn_objects();
        uint32_t script = map_script_table(number("MAP_SCRIPT_ON_WARP_INTO_MAP_TABLE"));
        if (script != 0){
            run_at_once(script);
        }
    }
}


//  What happens after a step (ProcessPlayerFieldInput)

void EmeraldWorld::settle(){
    for (int i = 0; i < MANY; i++){
        if (m_script.active){
            const int frames = m_frames;
            const size_t events = m_events.size();
            const bool scene = m_script.at == m_script.start && events > 0 && m_events.back().kind == Event::Kind::SCENE;
            run();
            if (m_wait != Wait::NONE){
                return;
            }
            if (m_warping){
                warp_to(m_next_warp, m_next_exit);
            }else if (scene && m_frames == frames){
                m_events[events - 1].at_once = true;
            }
            continue;
        }
        if (trainers()){
            continue;
        }
        uint32_t frame = map_script_table(number("MAP_SCRIPT_ON_FRAME_TABLE"));
        if (frame != 0){
            start_script(frame);
            event(Event::Kind::SCENE, "of the map (ON_FRAME_TABLE)");
            continue;
        }
        if (forced_step()){
            continue;
        }
        if (m_took_step){
            m_took_step = false;
            if (step_events()){
                continue;
            }
        }
        return;
    }
    event(Event::Kind::PROBLEM, "the map never comes to rest", m_code.label_at(m_script.start));
    m_script = Context();
}

bool EmeraldWorld::step_events(){
    int behavior = behavior_at(m_x, m_y);
    //  TryStartCoordEventScript
    for (const CoordEvent& coord : m_maps.at(m_map)->coords){
        if (coord.x != m_x || coord.y != m_y || (coord.elevation != m_event_elevation && coord.elevation != 0)){
            continue;
        }
        if (coord.script == 0){
            continue;
        }
        if (coord.var == 0){
            run_at_once(coord.script);
            continue;
        }
        if (var(coord.var) == (coord.value & 0xFF)){
            start_script(coord.script);
            event(Event::Kind::SCENE, "a step on a trigger");
            return true;
        }
    }
    //  TryStartWarpEventScript
    auto is = [&](std::initializer_list<const char*> names){
        return std::any_of(names.begin(), names.end(), [&](const char* name){ return number(name) == behavior; });
    };
    if (is({"MB_ANIMATED_DOOR", "MB_LADDER", "MB_UP_ESCALATOR", "MB_DOWN_ESCALATOR", "MB_NON_ANIMATED_DOOR", "MB_WATER_DOOR",
        "MB_DEEP_SOUTH_WARP", "MB_LAVARIDGE_GYM_B1F_WARP", "MB_LAVARIDGE_GYM_1F_WARP", "MB_AQUA_HIDEOUT_WARP", "MB_MT_PYRE_HOLE"}) ||
        (!ruby() && is({"MB_MOSSDEEP_GYM_WARP"}))
    ){
        int index = warp_at(m_x, m_y);
        if (index >= 0){
            warp_event(index);
            if (is({"MB_MT_PYRE_HOLE"})){
                start_script(m_code.address("EventScript_FallDownHoleMtPyre"));
                event(Event::Kind::FLOOR, "falls down a hole");
                return true;
            }
            Exit exit = is({"MB_LAVARIDGE_GYM_B1F_WARP"}) ? Exit::LAVARIDGE_JUMP :
                is({"MB_LAVARIDGE_GYM_1F_WARP", "MB_AQUA_HIDEOUT_WARP", "MB_MOSSDEEP_GYM_WARP", "MB_UP_ESCALATOR", "MB_DOWN_ESCALATOR"}) ?
                Exit::STAY : Exit::DEFAULT;
            warp_to(m_next_warp, exit);
            return true;
        }
    }
    //  TryStartMiscWalkingScripts
    if (is({"MB_CRACKED_FLOOR_HOLE"})){
        start_script(m_code.address("EventScript_FallDownHole"));
        event(Event::Kind::FLOOR, "falls down a hole");
        return true;
    }
    return step_counters();
}

//  TryStartStepCountScript: the calls that come after a number of steps. The
//  random calls of trainers, poison and eggs are not played. In Ruby and
//  Sapphire nobody calls.
bool EmeraldWorld::step_counters(){
    if (ruby()){
        return false;
    }
    struct Call{
        const char* flag;
        const char* counter;
        int steps;
        bool outdoors;
        const char* script;
    };
    static const Call CALLS[] = {
        {"FLAG_ENABLE_FIRST_WALLY_POKENAV_CALL", "VAR_WALLY_CALL_STEP_COUNTER", 250, true, "MauvilleCity_EventScript_RegisterWallyCall"},
        {"FLAG_ENABLE_ROXANNE_FIRST_CALL", "VAR_ROXANNE_CALL_STEP_COUNTER", 250, true, "RustboroCity_Gym_EventScript_RegisterRoxanne"},
    };
    int type = map(m_map).type;
    bool outdoors = type == number("MAP_TYPE_TOWN") || type == number("MAP_TYPE_CITY") || type == number("MAP_TYPE_ROUTE") ||
        type == number("MAP_TYPE_OCEAN_ROUTE");
    for (const Call& call : CALLS){
        if (!flag(number(call.flag)) || (call.outdoors && !outdoors)){
            continue;
        }
        int counter = number(call.counter);
        set_var(counter, var(counter) + 1);
        if (var(counter) >= call.steps){
            start_script(m_code.address(call.script));
            event(Event::Kind::SCENE, "after a number of steps");
            return true;
        }
    }
    return false;
}

//  DoForcedMovement (src/field_player_avatar.c): true when the floor took the
//  player one tile further.
bool EmeraldWorld::forced_step(){
    if (!m_sliding){
        return false;
    }
    int behavior = behavior_at(m_x, m_y);
    auto is = [&](std::initializer_list<const char*> names){
        return std::any_of(names.begin(), names.end(), [&](const char* name){ return number(name) == behavior; });
    };
    //  MetatileBehavior_IsForcedMovementTile: no tookStep there, so no
    //  trigger, no warp.
    bool forced_tile = (behavior >= number("MB_WALK_EAST") && behavior <= number("MB_TRICK_HOUSE_PUZZLE_8_FLOOR")) ||
        (behavior >= number("MB_EASTWARD_CURRENT") && behavior <= number("MB_SOUTHWARD_CURRENT")) ||
        is({"MB_MUDDY_SLOPE", "MB_CRACKED_FLOOR", "MB_WATERFALL", "MB_ICE", "MB_SECRET_BASE_JUMP_MAT", "MB_SECRET_BASE_SPIN_MAT"});
    if (forced_tile){
        m_took_step = false;
    }
    int direction = 0;
    bool keep_facing = false;
    if (is({"MB_ICE", "MB_TRICK_HOUSE_PUZZLE_8_FLOOR"})){
        direction = m_last_direction;
    }else if (is({"MB_WALK_SOUTH", "MB_SOUTHWARD_CURRENT", "MB_WATERFALL"})){
        direction = SOUTH;
    }else if (is({"MB_WALK_NORTH", "MB_NORTHWARD_CURRENT"})){
        direction = NORTH;
    }else if (is({"MB_WALK_WEST", "MB_WESTWARD_CURRENT"})){
        direction = WEST;
    }else if (is({"MB_WALK_EAST", "MB_EASTWARD_CURRENT"})){
        direction = EAST;
    }else if (is({"MB_SLIDE_SOUTH", "MB_MUDDY_SLOPE"})){
        //  ForcedMovement_MuddySlope: only the Mach Bike at full speed goes up.
        direction = SOUTH;
        keep_facing = true;
    }else if (is({"MB_SLIDE_NORTH"})){
        direction = NORTH;
        keep_facing = true;
    }else if (is({"MB_SLIDE_WEST"})){
        direction = WEST;
        keep_facing = true;
    }else if (is({"MB_SLIDE_EAST"})){
        direction = EAST;
        keep_facing = true;
    }else if (is({"MB_CRACKED_FLOOR"}) && m_step_callback == number("STEP_CB_CRACKED_FLOOR")){
        //  CrackedFloorPerStepCallback: too slow without the Mach Bike.
        set_var(number("VAR_ICE_STEP_COUNT"), 0);
        event(Event::Kind::FLOOR, "the cracked floor breaks");
        m_sliding = false;
        return true;
    }else if (is({"MB_SECRET_BASE_JUMP_MAT", "MB_SECRET_BASE_SPIN_MAT"})){
        event(Event::Kind::NOT_MODELLED, "a mat of a secret base");
    }
    if (direction == 0){
        m_sliding = false;
        return false;
    }
    if (!keep_facing){
        m_facing = direction;
    }
    Collision found = player_collision(direction);
    if (found == Collision::LEDGE){
        move_player(direction, dx(direction), dy(direction));
        move_player(direction, dx(direction), dy(direction));
        m_took_step = true;
        return true;
    }
    if (found != Collision::NONE){
        m_sliding = false;          //  DoForcedMovement: it ends here
        return false;
    }
    event(Event::Kind::FLOOR, std::string("the floor moves the player ") + direction_name(direction));
    move_player(direction, dx(direction), dy(direction));
    m_took_step = true;
    return true;
}


//  Trainers (src/trainer_see.c)

//  The directions a movement type looks in, from its name.
std::vector<int> EmeraldWorld::looks(int movement_type) const{
    std::string name = m_code.name_of("MOVEMENT_TYPE_", movement_type);
    static const char* const ALL[] = {"LOOK_AROUND", "WANDER_AROUND", "ROTATE_", "WALK_SEQUENCE", "COPY_PLAYER"};
    for (const char* word : ALL){
        if (name.find(word) != std::string::npos){
            return {SOUTH, NORTH, WEST, EAST};
        }
    }
    std::vector<int> out;
    static const std::pair<const char*, int> WORDS[] = {{"DOWN", SOUTH}, {"UP", NORTH}, {"LEFT", WEST}, {"RIGHT", EAST}};
    for (const auto& [word, direction] : WORDS){
        size_t at = name.find(word);
        if (at != std::string::npos){
            out.push_back(direction);
        }
    }
    if (name.find("_IN_PLACE") != std::string::npos || out.empty()){
        out.assign(1, m_first_facing.at(static_cast<size_t>(movement_type)));
    }
    return out;
}

//  GetTrainerApproachDistance for one direction: 0 = does not see the player.
int EmeraldWorld::trainer_sees(const Object& trainer, size_t index, int facing){
    int distance = 0;
    if (facing == SOUTH || facing == NORTH){
        distance = trainer.x == m_x ? (m_y - trainer.y) * dy(facing) : 0;
    }else{
        distance = trainer.y == m_y ? (m_x - trainer.x) * dx(facing) : 0;
    }
    if (distance <= 0 || distance > trainer.sight){
        return 0;
    }
    //  CheckPathBetweenTrainerAndPlayer: free up to the player, and there it
    //  has to meet the player.
    const int self = static_cast<int>(index);
    int x = trainer.x;
    int y = trainer.y;
    if (ruby() && !european_trainers){
        //  pokeruby's COLLISION_MASK is 1: from the trainer's own tile to the
        //  one before the player, only IsCoordOutsideObjectEventMovementRange
        //  stops the look. Not walls, not people; but nobody sees further than
        //  one tile past where he may walk.
        for (int i = 0; i < distance; i++){
            if ((trainer.range_x != 0 && std::abs(x - trainer.home_x) > trainer.range_x) ||
                (trainer.range_y != 0 && std::abs(y - trainer.home_y) > trainer.range_y)
            ){
                return 0;
            }
            x += dx(facing);
            y += dy(facing);
        }
        return collision(x, y, trainer.x, trainer.y, trainer.elevation, facing, self) == Collision::OBJECT ? distance : 0;
    }
    for (int i = 0; i < distance - 1; i++){
        if (collision(x + dx(facing), y + dy(facing), trainer.x, trainer.y, trainer.elevation, facing, self) != Collision::NONE){
            return 0;
        }
        x += dx(facing);
        y += dy(facing);
    }
    return collision(x + dx(facing), y + dy(facing), trainer.x, trainer.y, trainer.elevation, facing, self) == Collision::OBJECT ?
        distance : 0;
}

//  A trainer who would see the player here by the other of the two rules of
//  Ruby and Sapphire, the English and the European one.
bool EmeraldWorld::seen_by_other_rule(){
    if (!ruby()){
        return false;
    }
    european_trainers = !european_trainers;
    bool seen = false;
    for (size_t index = 0; index < m_objects.size(); index++){
        const Object& trainer = m_objects[index];
        if (trainer.trainer_type != number("TRAINER_TYPE_NORMAL") || trainer.script == 0 ||
            m_code.commands()[m_code.read8(trainer.script)] != "TRAINERBATTLE" || trainer_defeated(m_code.read16(trainer.script + 2))
        ){
            continue;
        }
        for (int facing : looks(trainer.movement_type)){
            seen = seen || trainer_sees(trainer, index, facing) != 0;
        }
    }
    european_trainers = !european_trainers;
    return seen;
}

//  CheckForTrainersWantingBattle: true when one comes. In pokeruby it is
//  CheckTrainers: the first who sees the player comes, never two, and nobody
//  asks whether there are two Pokemon for a double battle.
bool EmeraldWorld::trainers(){
    m_approaching.clear();
    m_approaching_now = 0;
    int normal = number("TRAINER_TYPE_NORMAL");
    int buried = number("TRAINER_TYPE_BURIED");
    bool two_pokemon = party_state() == number("PLAYER_HAS_TWO_USABLE_MONS");
    for (size_t index = 0; index < m_objects.size(); index++){
        Object& trainer = m_objects[index];
        if (trainer.trainer_type != normal && trainer.trainer_type != buried){
            continue;
        }
        if (trainer.script == 0 || m_code.commands()[m_code.read8(trainer.script)] != "TRAINERBATTLE"){
            continue;
        }
        int type = m_code.read8(trainer.script + 1);
        int id = m_code.read16(trainer.script + 2);
        if (trainer_defeated(id)){
            continue;
        }
        int distance = 0;
        int looking = 0;
        //  A buried one sees all around, others where they look.
        std::vector<int> facings = trainer.trainer_type == buried ? std::vector<int>{SOUTH, NORTH, WEST, EAST} : looks(trainer.movement_type);
        if (facings.size() == 1){
            facings[0] = trainer.facing;
        }
        for (int facing : facings){
            int seen = trainer_sees(trainer, index, facing);
            if (seen != 0){
                distance = seen;
                looking = facing;
            }
        }
        Object walking = trainer;
        if (facings.size() > 1 && std::abs(trainer.home_x - m_x) + std::abs(trainer.home_y - m_y) < 40){
            //  Someone who walks a round looks where they go.
            for (const Place& tile : round_of(index)){
                Object there = trainer;
                there.x = tile.x;
                there.y = tile.y;
                int seen = distance != 0 ? 0 : trainer_sees(there, index, tile.facing);
                if (seen != 0){
                    distance = seen;
                    looking = tile.facing;
                    walking = there;
                }
            }
        }
        bool maybe = facings.size() > 1 && trainer.trainer_type != buried && !turning_trainers_see;
        if (distance == 0){
            continue;
        }
        bool is_double = type == number("TRAINER_BATTLE_DOUBLE") || type == number("TRAINER_BATTLE_REMATCH_DOUBLE") ||
            type == number("TRAINER_BATTLE_CONTINUE_SCRIPT_DOUBLE");
        if (is_double && !two_pokemon && !ruby()){
            continue;
        }
        if (maybe){
            event(Event::Kind::MAY_SEE, m_code.name_of("TRAINER_", id), m_code.label_at(trainer.script));
            continue;
        }
        trainer.x = walking.x;
        trainer.y = walking.y;
        m_approaching.push_back({trainer.local_id, distance, looking});
        if (is_double || m_approaching.size() > 1 || !two_pokemon || ruby()){
            break;
        }
    }
    if (m_approaching.empty()){
        return false;
    }
    //  ResetTrainerOpponentIds; ConfigureAndSetUpOneTrainerBattle or
    //  ConfigureTwoTrainersBattle, then EventScript_StartTrainerApproach.
    m_trainer_a = 0;
    m_trainer_b = 0;
    std::string who;
    for (size_t i = 0; i < m_approaching.size(); i++){
        m_approaching_now = static_cast<int>(i);
        const Object* trainer = object(m_approaching[i].local_id);
        if (trainer == nullptr){
            continue;
        }
        m_selected_object = trainer->local_id;
        set_var(number("VAR_LAST_TALKED"), trainer->local_id);
        Context ctx;
        ctx.at = trainer->script + 1;
        who += (who.empty() ? "" : " and ") + m_code.name_of("TRAINER_", m_code.read16(trainer->script + 2));
        configure_trainer_battle(ctx);
    }
    m_approaching_now = 0;
    m_sliding = false;
    const Object* first = object(m_approaching[0].local_id);
    start_script(m_code.address(ruby() ? "EventScript_StartTrainerBattle" : "EventScript_StartTrainerApproach"));
    event(Event::Kind::TRAINER, who, m_code.label_at(first == nullptr ? 0 : first->script));
    return true;
}


//  A (TryStartInteractionScript)

uint32_t EmeraldWorld::script_in_front(){
    int x = m_x + dx(m_facing);
    int y = m_y + dy(m_facing);
    //  GetInFrontOfPlayerPosition
    int elevation = elevation_at(m_x, m_y) != 0 ? m_event_elevation : 0;
    int behavior = behavior_at(x, y);
    int index = object_at(x, y, elevation);
    if (index < 0 && behavior == number("MB_COUNTER")){
        index = object_at(x + dx(m_facing), y + dy(m_facing), elevation);
    }
    set_var(number("VAR_FACING"), m_facing);
    if (index >= 0){
        //  GetInteractedObjectEventScript
        const Object& found = m_objects[static_cast<size_t>(index)];
        m_selected_object = found.local_id;
        set_var(number("VAR_LAST_TALKED"), found.local_id);
        if (found.script != 0){
            return found.script;
        }
    }
    //  GetInteractedBackgroundEventScript
    for (const BgEvent& sign : m_maps.at(m_map)->signs){
        if (sign.x != x || sign.y != y || (sign.elevation != elevation && sign.elevation != 0)){
            continue;
        }
        if (sign.kind == BgEvent::Kind::HIDDEN_ITEM){
            if (flag(sign.flag)){
                break;
            }
            set_var(number("VAR_0x8004"), sign.flag);
            set_var(number("VAR_0x8005"), sign.item);
            return m_code.address(ruby() ? "EventScript_HiddenItem" : "EventScript_HiddenItemScript");
        }
        if (sign.kind == BgEvent::Kind::SECRET_BASE){
            event(Event::Kind::NOT_MODELLED, "a secret base");
            break;
        }
        if (ruby() && sign.script == 0){
            return m_code.address("gUnknown_081C6C02");
        }
        if (sign.facing != NO_DIRECTION && sign.facing != m_facing){
            break;
        }
        return sign.script;
    }
    //  GetInteractedMetatileScript
    struct Tile{
        const char* behavior;
        const char* script;
    };
    static const Tile TILES[] = {
        {"MB_PC", "EventScript_PC"}, {"MB_CLOSED_SOOTOPOLIS_DOOR", "EventScript_ClosedSootopolisDoor"},
        {"MB_SKY_PILLAR_CLOSED_DOOR", "SkyPillar_Outside_EventScript_ClosedDoor"},
        {"MB_CABLE_BOX_RESULTS_1", "EventScript_CableBoxResults"}, {"MB_POKEBLOCK_FEEDER", "EventScript_PokeBlockFeeder"},
        {"MB_TRICK_HOUSE_PUZZLE_DOOR", "Route110_TrickHousePuzzle_EventScript_Door"}, {"MB_REGION_MAP", "EventScript_RegionMap"},
        {"MB_RUNNING_SHOES_INSTRUCTION", "EventScript_RunningShoesManual"}, {"MB_PICTURE_BOOK_SHELF", "EventScript_PictureBookShelf"},
        {"MB_BOOKSHELF", "EventScript_BookShelf"}, {"MB_POKEMON_CENTER_BOOKSHELF", "EventScript_PokemonCenterBookShelf"},
        {"MB_VASE", "EventScript_Vase"}, {"MB_TRASH_CAN", "EventScript_EmptyTrashCan"}, {"MB_SHOP_SHELF", "EventScript_ShopShelf"},
        {"MB_BLUEPRINT", "EventScript_Blueprint"}, {"MB_QUESTIONNAIRE", "EventScript_Questionnaire"},
        {"MB_TRAINER_HILL_TIMER", "EventScript_TrainerHillTimer"},
    };
    //  The same function in pokeruby: no cable box, Sky Pillar door,
    //  questionnaire or Trainer Hill.
    static const Tile RUBY_TILES[] = {
        {"MB_PC", "EventScript_PC"}, {"MB_CLOSED_SOOTOPOLIS_DOOR", "ClosedSootopolisDoorScript"},
        {"MB_LINK_BATTLE_RECORDS", "gUnknown_081A4363"}, {"MB_POKEBLOCK_FEEDER", "gUnknown_081C346A"},
        {"MB_TRICK_HOUSE_PUZZLE_DOOR", "Route110_TrickHousePuzzle_EventScript_Door"}, {"MB_REGION_MAP", "EventScript_RegionMap"},
        {"MB_RUNNING_SHOES_MANUAL", "S_RunningShoesManual"}, {"MB_PICTURE_BOOK_SHELF", "EventScript_PictureBookshelf"},
        {"MB_BOOKSHELF", "EventScript_Bookshelf"}, {"MB_POKEMON_CENTER_BOOKSHELF", "EventScript_PokemonCenterBookshelf"},
        {"MB_VASE", "EventScript_Vase"}, {"MB_TRASH_CAN", "EventScript_EmptyTrashCan"}, {"MB_SHOP_SHELF", "EventScript_ShopShelf"},
        {"MB_BLUEPRINT", "EventScript_Blueprint"},
    };
    if (m_facing == NORTH && behavior == number("MB_TELEVISION")){
        return m_code.address(ruby() ? "Event_TV" : "EventScript_TV");
    }
    const Tile* tiles = ruby() ? RUBY_TILES : TILES;
    const size_t tile_count = ruby() ? std::size(RUBY_TILES) : std::size(TILES);
    for (size_t i = 0; i < tile_count; i++){
        if (m_code.has_constant(tiles[i].behavior) && behavior == number(tiles[i].behavior)){
            return m_code.address(tiles[i].script);
        }
    }
    //  GetInteractedWaterScript, IsPlayerFacingSurfableFishableWater
    bool water = behavior == number("MB_POND_WATER") || behavior == number("MB_OCEAN_WATER") || behavior == number("MB_INTERIOR_DEEP_WATER") ||
        behavior == number("MB_DEEP_WATER") || behavior == number("MB_SOOTOPOLIS_DEEP_WATER") ||
        (behavior >= number("MB_EASTWARD_CURRENT") && behavior <= number("MB_SOUTHWARD_CURRENT"));
    bool surf = false;
    for (const Pokemon& pokemon : m_party){
        surf = surf || (!pokemon.egg && std::count(pokemon.moves.begin(), pokemon.moves.end(), number("MOVE_SURF")) != 0);
    }
    if (water && surf && !m_surfing && flag("FLAG_BADGE05_GET") && elevation_at(m_x, m_y) == 3 &&
        collision(x, y, m_x, m_y, m_elevation, m_facing, -1) == Collision::ELEVATION
    ){
        return m_code.address("EventScript_UseSurf");
    }
    if (behavior == number("MB_WATERFALL")){
        const bool climbs = flag("FLAG_BADGE08_GET") && m_surfing && m_facing == NORTH;
        return m_code.address(ruby() ? climbs ? "S_UseWaterfall" : "S_CannotUseWaterfall" :
            climbs ? "EventScript_UseWaterfall" : "EventScript_CannotUseWaterfall");
    }
    return 0;
}

bool EmeraldWorld::press_a(){
    if (!idle()){
        return false;
    }
    uint32_t script = script_in_front();
    if (script == 0){
        return false;
    }
    start_script(script);
    event(Event::Kind::TALK, "");
    settle();
    return true;
}



}
}
