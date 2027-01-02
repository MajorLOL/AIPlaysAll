/*  FRLG Story Generator: the overworld of the Hoenn games, its data
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  Maps (data/maps/<Map>/map.json), layouts (data/layouts/), the metatile
 *  behaviors of the tilesets and the small tables of the C code the world
 *  needs. All of it is read when it is needed first. pokeruby has the same
 *  tables, some in another form: read_metatile_files() to read_lists().
 *
 */

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <stdexcept>
#include "EmeraldWorld.h"

namespace PokemonAutomation{
namespace FRLGStoryGen{


namespace{

constexpr int PRIMARY_METATILES = 512;      //  NUM_METATILES_IN_PRIMARY

std::vector<uint16_t> read_halfwords(const std::string& path){
    std::string raw = read_file(path);
    std::vector<uint16_t> out(raw.size() / 2);
    for (size_t i = 0; i < out.size(); i++){
        out[i] = static_cast<uint16_t>(static_cast<uint8_t>(raw[2 * i]) | (static_cast<uint8_t>(raw[2 * i + 1]) << 8));
    }
    return out;
}

//  "const u8 name[...] = { [KEY] = VALUE, ... };" -> its text between the braces.
std::string table_text(const std::string& code, const std::string& name){
    size_t at = code.find(name + "[");
    while (at != std::string::npos){
        size_t open = code.find('{', at);
        size_t semicolon = code.find(';', at);
        if (open != std::string::npos && open < semicolon){
            return code.substr(open + 1, code.find("};", open) - open - 1);
        }
        at = code.find(name + "[", at + 1);
    }
    throw std::runtime_error("The decompilation has no table " + name);
}

//  The whole words of a text ("TILE_ATTRIBUTES(TRUE, FALSE)" -> 3 of them).
std::vector<std::string> words_of(const std::string& text){
    std::vector<std::string> out;
    bool inside = false;
    for (char c : text){
        const bool letter = std::isalnum(static_cast<unsigned char>(c)) != 0 || c == '_';
        if (letter && !inside){
            out.emplace_back();
        }
        if (letter){
            out.back() += c;
        }
        inside = letter;
    }
    return out;
}

//  Its pairs [KEY] = VALUE.
std::vector<std::pair<std::string, std::string>> table_entries(const std::string& text){
    std::vector<std::pair<std::string, std::string>> out;
    for (size_t at = text.find('['); at != std::string::npos; at = text.find('[', at + 1)){
        size_t close = text.find(']', at);
        size_t equal = text.find('=', close);
        size_t end = text.find_first_of(",\n", equal);
        if (close == std::string::npos || equal == std::string::npos){
            break;
        }
        std::string value = text.substr(equal + 1, end == std::string::npos ? end : end - equal - 1);
        value.erase(0, value.find_first_not_of(" \t"));
        value.erase(value.find_last_not_of(" \t\r") + 1);
        out.emplace_back(text.substr(at + 1, close - at - 1), value);
        at = close;
    }
    return out;
}

int json_int(const Json& object, const char* key, int fallback = 0){
    const Json* x = object.get(key);
    if (x == nullptr || x->is_null()){
        return fallback;
    }
    return x->is_string() ? static_cast<int>(std::strtol(x->as_string().c_str(), nullptr, 0)) : static_cast<int>(x->as_int());
}
std::string json_text(const Json& object, const char* key){
    const Json* x = object.get(key);
    return x != nullptr && x->is_string() ? x->as_string() : std::string();
}

}


void EmeraldWorld::read_tables(){
    //  The maps, as tools/mapjson numbers them.
    Json groups = Json::parse(read_file(m_root + "/data/maps/map_groups.json"));
    int group = 0;
    for (const Json& key : groups.get("group_order")->items()){
        int num = 0;
        for (const Json& folder : groups.get(key.as_string())->items()){
            m_folder_of[(group << 8) | num++] = folder.as_string();
        }
        group++;
    }

    m_heal_places.emplace_back();       //  HEAL_LOCATION_NONE
    Json heal = Json::parse(read_file(m_root + "/src/data/heal_locations.json"));
    for (const Json& place : heal.get("heal_locations")->items()){
        m_heal_places.push_back({number(place.get("map")->as_string().c_str()), -1, json_int(place, "x"), json_int(place, "y")});
    }

    read_metatile_files();

    //  src/event_object_movement.c
    std::string movement = read_file(m_root + "/src/event_object_movement.c");
    //  (MOVEMENT_TYPE_INVISIBLE is the last one of pokeruby.)
    m_first_facing.assign(static_cast<size_t>(ruby() ? number("MOVEMENT_TYPE_INVISIBLE") + 1 : number("NUM_MOVEMENT_TYPES")), SOUTH);
    m_has_range.assign(m_first_facing.size(), 0);
    for (const auto& [type, direction] : table_entries(table_text(movement, "gInitialMovementTypeFacingDirections"))){
        m_first_facing.at(static_cast<size_t>(number(type.c_str()))) = number(direction.c_str());
    }
    for (const auto& [type, yes] : table_entries(table_text(movement, ruby() ? "gRangedMovementTypes" : "sMovementTypeHasRange"))){
        m_has_range.at(static_cast<size_t>(number(type.c_str()))) = yes == "TRUE" || yes == "1" ? 1 : 0;
    }
    read_tile_flags();

    //  Maps whose header in gWildMonHeaders has landMonsInfo. In pokeruby a map
    //  has one for Ruby and one for Sapphire (src/data/wild_encounters.json.txt
    //  puts each in its #if).
    const std::string other_version = game() == HoennGame::RUBY ? "_Sapphire" : "_Ruby";
    Json wild = Json::parse(read_file(m_root + "/src/data/wild_encounters.json"));
    for (const Json& encounters : wild.get("wild_encounter_groups")->items()[0].get("encounters")->items()){
        const std::string label = json_text(encounters, "base_label");
        const bool other = ruby() && label.size() >= other_version.size() &&
            label.compare(label.size() - other_version.size(), other_version.size(), other_version) == 0;
        if (encounters.get("land_mons") != nullptr && !other){
            m_wild_maps.emplace(number(encounters.get("map")->as_string().c_str()), json_int(*encounters.get("land_mons"), "encounter_rate"));
        }
    }
    read_lists();

    //  What the movement actions do to a place (gMovementActionFuncs_*): which
    //  way they turn and how far they go.
    m_actions.assign(256, Action());
    struct Kind{
        const char* name;
        int tiles;
        int frames;         //  sStepTimes; DoJumpAnimStep: 16, 32 for JUMP_DISTANCE_FAR
    };
    static const Kind KINDS[] = {
        {"FACE", 0, 1}, {"WALK_SLOW", 1, 32}, {"WALK_NORMAL", 1, 16}, {"JUMP_2", 2, 32}, {"WALK_FAST", 1, 8},
        {"WALK_IN_PLACE_SLOW", 0, 32}, {"WALK_IN_PLACE_NORMAL", 0, 16}, {"WALK_IN_PLACE_FAST", 0, 8}, {"WALK_IN_PLACE_FASTER", 0, 4},
        {"RIDE_WATER_CURRENT", 1, 6}, {"WALK_FASTER", 1, 4}, {"SLIDE", 1, 2}, {"PLAYER_RUN", 1, 8}, {"JUMP_SPECIAL", 1, 32},
        {"JUMP", 1, 16}, {"JUMP_IN_PLACE", 0, 16}, {"ACRO_WHEELIE_FACE", 0, 1}, {"ACRO_POP_WHEELIE", 0, 8}, {"ACRO_END_WHEELIE_FACE", 0, 8},
        {"ACRO_WHEELIE_HOP_FACE", 0, 16}, {"ACRO_WHEELIE_HOP", 1, 16}, {"ACRO_WHEELIE_JUMP", 2, 32}, {"ACRO_WHEELIE_IN_PLACE", 0, 8},
        {"ACRO_POP_WHEELIE_MOVE", 1, 8}, {"ACRO_WHEELIE_MOVE", 1, 8}, {"ACRO_END_WHEELIE_MOVE", 1, 8},
    };
    static const std::pair<const char*, int> DIRECTIONS[] = {{"DOWN", SOUTH}, {"UP", NORTH}, {"LEFT", WEST}, {"RIGHT", EAST}};
    //  pokeruby's names for some of them.
    static const std::map<std::string, std::string> RUBY_NAMES = {
        {"WALK_IN_PLACE_FASTER", "WALK_IN_PLACE_FASTEST"}, {"WALK_FASTER", "WALK_FASTEST"}, {"WALK_DOWN_AFFINE", "WALK_DOWN_AFFINE_1"},
    };
    //  And those that only Emerald has.
    static const std::set<std::string> EMERALD_ONLY = {
        "WALK_LEFT_AFFINE", "WALK_RIGHT_AFFINE", "WALK_NORMAL_DIAGONAL_UP_LEFT", "WALK_NORMAL_DIAGONAL_UP_RIGHT",
        "WALK_NORMAL_DIAGONAL_DOWN_LEFT", "WALK_NORMAL_DIAGONAL_DOWN_RIGHT", "WALK_SLOW_DIAGONAL_UP_LEFT", "WALK_SLOW_DIAGONAL_UP_RIGHT",
        "WALK_SLOW_DIAGONAL_DOWN_LEFT", "WALK_SLOW_DIAGONAL_DOWN_RIGHT",
    };
    auto set = [this](std::string name, Action action){
        if (ruby()){
            if (EMERALD_ONLY.count(name) != 0){
                return;
            }
            const size_t direction = name.rfind('_');
            auto it = RUBY_NAMES.find(name);
            auto in = RUBY_NAMES.find(name.substr(0, direction));
            name = it != RUBY_NAMES.end() ? it->second : in != RUBY_NAMES.end() ? in->second + name.substr(direction) : name;
        }
        m_actions.at(static_cast<size_t>(number(("MOVEMENT_ACTION_" + name).c_str()))) = action;
    };
    for (const Kind& kind : KINDS){
        for (const auto& [name, direction] : DIRECTIONS){
            set(std::string(kind.name) + "_" + name, {direction, dx(direction), dy(direction), kind.tiles, kind.frames});
        }
    }
    //  Turns while it jumps: it ends the other way.
    set("JUMP_IN_PLACE_DOWN_UP", {NORTH, 0, 0, 0, 16});
    set("JUMP_IN_PLACE_UP_DOWN", {SOUTH, 0, 0, 0, 16});
    set("JUMP_IN_PLACE_LEFT_RIGHT", {EAST, 0, 0, 0, 16});
    set("JUMP_IN_PLACE_RIGHT_LEFT", {WEST, 0, 0, 0, 16});
    set("WALK_DOWN_START_AFFINE", {SOUTH, 0, 1, 1, 16});
    set("WALK_DOWN_AFFINE", {SOUTH, 0, 1, 1, 16});
    set("WALK_LEFT_AFFINE", {WEST, -1, 0, 1, 16});
    set("WALK_RIGHT_AFFINE", {EAST, 1, 0, 1, 16});
    for (int frames : {1, 2, 4, 8, 16}){
        set("DELAY_" + std::to_string(frames), {0, 0, 0, 0, frames});
    }
    set("NURSE_JOY_BOW_DOWN", {0, 0, 0, 0, 32});
    set("ROCK_SMASH_BREAK", {0, 0, 0, 0, 64});          //  the picture, then 32 frames
    set("CUT_TREE", {0, 0, 0, 0, 64});
    for (const char* speed : {"WALK_NORMAL_DIAGONAL_", "WALK_SLOW_DIAGONAL_"}){
        int frames = std::string(speed) == "WALK_NORMAL_DIAGONAL_" ? 16 : 32;
        set(std::string(speed) + "UP_LEFT", {WEST, -1, -1, 1, frames});
        set(std::string(speed) + "UP_RIGHT", {EAST, 1, -1, 1, frames});
        set(std::string(speed) + "DOWN_LEFT", {WEST, -1, 1, 1, frames});
        set(std::string(speed) + "DOWN_RIGHT", {EAST, 1, 1, 1, frames});
    }
}


//  gTileset_X -> its metatile_attributes.bin.
void EmeraldWorld::read_metatile_files(){
    std::map<std::string, std::string> files;
    if (ruby()){
        //  data/tilesets/metatiles.inc: "gMetatileAttributes_X::" and then an
        //  .incbin; headers.inc: "gTileset_X::" and ".4byte gMetatileAttributes_X".
        std::string metatiles = read_file(m_root + "/data/tilesets/metatiles.inc");
        for (size_t at = metatiles.find("gMetatileAttributes_"); at != std::string::npos; at = metatiles.find("gMetatileAttributes_", at + 1)){
            size_t open = metatiles.find('"', at);
            size_t close = metatiles.find('"', open + 1);
            files[metatiles.substr(at, metatiles.find(':', at) - at)] = metatiles.substr(open + 1, close - open - 1);
        }
        std::string headers = read_file(m_root + "/data/tilesets/headers.inc");
        for (size_t at = headers.find("\ngTileset_"); at != std::string::npos; at = headers.find("\ngTileset_", at + 1)){
            size_t end = headers.find("\ngTileset_", at + 1);
            size_t attributes = headers.find("gMetatileAttributes_", at);
            if (attributes == std::string::npos || attributes > end){
                continue;
            }
            m_tileset_attributes[headers.substr(at + 1, headers.find(':', at) - at - 1)] =
                files[headers.substr(attributes, headers.find_first_of(" \t\r\n", attributes) - attributes)];
        }
        return;
    }
    std::string metatiles = read_file(m_root + "/src/data/tilesets/metatiles.h");
    for (size_t at = metatiles.find("gMetatileAttributes_"); at != std::string::npos; at = metatiles.find("gMetatileAttributes_", at + 1)){
        size_t open = metatiles.find('"', at);
        size_t close = metatiles.find('"', open + 1);
        files[metatiles.substr(at, metatiles.find('[', at) - at)] = metatiles.substr(open + 1, close - open - 1);
    }
    std::string headers = read_file(m_root + "/src/data/tilesets/headers.h");
    for (size_t at = headers.find("struct Tileset "); at != std::string::npos; at = headers.find("struct Tileset ", at + 1)){
        size_t name = at + 15;
        size_t attributes = headers.find("gMetatileAttributes_", name);
        size_t end = headers.find("};", name);
        if (attributes == std::string::npos || attributes > end){
            continue;
        }
        m_tileset_attributes[headers.substr(name, headers.find(' ', name) - name)] =
            files[headers.substr(attributes, headers.find_first_of(",\n", attributes) - attributes)];
    }
}

//  src/metatile_behavior.c sTileBitAttributes
void EmeraldWorld::read_tile_flags(){
    m_surfable.assign(256, 0);
    m_wild.assign(256, 0);
    const std::string table = table_text(read_file(m_root + "/src/metatile_behavior.c"), "sTileBitAttributes");
    if (ruby()){
        //  By place: "TILE_ATTRIBUTES(unused, surfable, wildEncounter)".
        size_t behavior = 0;
        for (size_t at = table.find("TILE_ATTRIBUTES("); at != std::string::npos; at = table.find("TILE_ATTRIBUTES(", at + 1)){
            const std::vector<std::string> values = words_of(table.substr(at, table.find(')', at) - at));
            m_surfable.at(behavior) = values.at(2) == "TRUE" ? 1 : 0;
            m_wild.at(behavior) = values.at(3) == "TRUE" ? 1 : 0;
            behavior++;
        }
        if (behavior != static_cast<size_t>(number("MB_BLUEPRINT")) + 10){
            throw std::runtime_error("sTileBitAttributes is not one line for each behavior");
        }
        return;
    }
    for (const auto& [behavior, flags] : table_entries(table)){
        if (flags.find("TILE_FLAG_SURFABLE") != std::string::npos){
            m_surfable.at(static_cast<size_t>(number(behavior.c_str()))) = 1;
        }
        if (flags.find("TILE_FLAG_HAS_ENCOUNTERS") != std::string::npos){
            m_wild.at(static_cast<size_t>(number(behavior.c_str()))) = 1;
        }
    }
}

//  How many lines each list has: sMultichoiceLists (src/data/script_menu.h),
//  or pokeruby's gMultichoiceLists (src/script_menu.c), whose lists have no
//  names: {MultichoiceList_14, ARRAY_COUNT(MultichoiceList_14)}, by place.
void EmeraldWorld::read_lists(){
    if (ruby()){
        std::string lists = read_file(m_root + "/src/script_menu.c");
        const std::string table = table_text(lists, "gMultichoiceLists");
        for (size_t at = table.find('{'); at != std::string::npos; at = table.find('{', at + 1)){
            std::string lines = table_text(lists, words_of(table.substr(at, table.find('}', at) - at)).at(0));
            m_list_sizes.push_back(static_cast<int>(std::count(lines.begin(), lines.end(), '{')));
        }
        return;
    }
    std::string lists = read_file(m_root + "/src/data/script_menu.h");
    for (const auto& [id, what] : table_entries(table_text(lists, "sMultichoiceLists"))){
        size_t open = what.find('(');
        std::string lines = table_text(lists, what.substr(open + 1, what.find(')') - open - 1));
        size_t index = static_cast<size_t>(number(id.c_str()));
        m_list_sizes.resize(std::max(m_list_sizes.size(), index + 1), 0);
        m_list_sizes[index] = static_cast<int>(std::count(lines.begin(), lines.end(), '{'));
    }
}


const std::string& EmeraldWorld::map_name(int id){
    auto it = m_folder_of.find(id);
    if (it == m_folder_of.end()){
        throw std::runtime_error("There is no map " + std::to_string(id));
    }
    return it->second;
}

EmeraldWorld::Map& EmeraldWorld::map(int id){
    auto found = m_maps.find(id);
    if (found != m_maps.end()){
        return *found->second;
    }
    auto data = std::make_unique<Map>();
    data->folder = map_name(id);
    Json json = Json::parse(read_file(m_root + "/data/maps/" + data->folder + "/map.json"));
    data->id = json_text(json, "id");
    data->layout = number(json_text(json, "layout").c_str());
    data->type = number(json_text(json, "map_type").c_str());
    auto yes = [&json](const char* key, bool fallback){
        const Json* x = json.get(key);
        return x != nullptr && x->is_bool() ? x->as_bool() : fallback;
    };
    data->dark = yes("requires_flash", false);
    data->running = yes("allow_running", true);

    //  A map can use the events and the scripts of another one.
    std::string scripts = json_text(json, "shared_scripts_map");
    std::string folder = scripts.empty() ? data->folder : scripts;
    data->scripts = m_code.address(folder + "_MapScripts");
    std::string events = json_text(json, "shared_events_map");
    Json other;
    if (!events.empty()){
        other = Json::parse(read_file(m_root + "/data/maps/" + events + "/map.json"));
    }
    const Json& from = events.empty() ? json : other;

    auto list = [&](const char* key) -> std::vector<Json>{
        const Json* x = from.get(key);
        return x != nullptr && x->is_array() ? x->items() : std::vector<Json>();
    };
    int local_id = 0;
    for (const Json& object : list("object_events")){
        Template t;
        t.local_id = ++local_id;
        t.graphics = json_text(object, "graphics_id");
        t.x = json_int(object, "x");
        t.y = json_int(object, "y");
        t.elevation = json_int(object, "elevation");
        t.movement_type = number(json_text(object, "movement_type").c_str());
        t.range_x = json_int(object, "movement_range_x");
        t.range_y = json_int(object, "movement_range_y");
        t.trainer_type = number(json_text(object, "trainer_type").c_str());
        std::string sight = json_text(object, "trainer_sight_or_berry_tree_id");
        t.sight = number(sight.c_str());
        t.script = m_code.address(json_text(object, "script"));
        t.flag = number(json_text(object, "flag").c_str());
        data->templates.push_back(std::move(t));
    }
    for (const Json& warp : list("warp_events")){
        data->warps.push_back({json_int(warp, "x"), json_int(warp, "y"), json_int(warp, "elevation"),
            number(json_text(warp, "dest_map").c_str()), number(json_text(warp, "dest_warp_id").c_str())});
    }
    for (const Json& coord : list("coord_events")){
        if (json_text(coord, "type") != "trigger"){
            continue;           //  weather
        }
        data->coords.push_back({json_int(coord, "x"), json_int(coord, "y"), json_int(coord, "elevation"),
            number(json_text(coord, "var").c_str()), number(json_text(coord, "var_value").c_str()),
            m_code.address(json_text(coord, "script"))});
    }
    for (const Json& sign : list("bg_events")){
        std::string type = json_text(sign, "type");
        BgEvent bg;
        bg.kind = type == "sign" ? BgEvent::Kind::SIGN : type == "hidden_item" ? BgEvent::Kind::HIDDEN_ITEM : BgEvent::Kind::SECRET_BASE;
        bg.x = json_int(sign, "x");
        bg.y = json_int(sign, "y");
        bg.elevation = json_int(sign, "elevation");
        std::string facing = json_text(sign, "player_facing_dir");
        bg.facing = facing == "BG_EVENT_PLAYER_FACING_NORTH" ? NORTH : facing == "BG_EVENT_PLAYER_FACING_SOUTH" ? SOUTH :
            facing == "BG_EVENT_PLAYER_FACING_EAST" ? EAST : facing == "BG_EVENT_PLAYER_FACING_WEST" ? WEST : NO_DIRECTION;
        bg.script = bg.kind == BgEvent::Kind::SIGN ? m_code.address(json_text(sign, "script")) : 0;
        bg.item = bg.kind == BgEvent::Kind::HIDDEN_ITEM ? number(json_text(sign, "item").c_str()) : 0;
        bg.flag = bg.kind == BgEvent::Kind::HIDDEN_ITEM ? number(json_text(sign, "flag").c_str()) : 0;
        data->signs.push_back(bg);
    }
    const Json* links = json.get("connections");
    if (links != nullptr && links->is_array()){
        for (const Json& link : links->items()){
            std::string direction = json_text(link, "direction");
            data->links.push_back({direction == "down" ? SOUTH : direction == "up" ? NORTH : direction == "left" ? WEST :
                direction == "right" ? EAST : NO_DIRECTION, number(json_text(link, "map").c_str()), json_int(link, "offset")});
        }
    }
    return *m_maps.emplace(id, std::move(data)).first->second;
}

EmeraldWorld::MapFiles EmeraldWorld::map_files(const std::string& map_id){
    const int id = number(map_id.c_str());
    const Map& data = map(id);
    const Layout& place = layout(data.layout);
    MapFiles out;
    out.folder = "data/maps/" + data.folder;
    out.width = place.width;
    out.height = place.height;
    out.blocks = place.blocks;
    out.border = read_halfwords(m_root + "/" + m_border_files.at(data.layout));
    auto folder_of = [this](const std::string& tileset){
        auto file = m_tileset_attributes.find(tileset);
        return file == m_tileset_attributes.end() ? std::string() : file->second.substr(0, file->second.rfind('/'));
    };
    out.primary = folder_of(place.primary);
    out.secondary = folder_of(place.secondary);
    for (const Link& link : data.links){
        if (link.direction != NO_DIRECTION){
            out.sides.push_back({static_cast<Direction>(link.direction), map(link.map).id, link.offset});
        }
    }
    out.outdoors = outdoors(data.type);
    out.dark = data.dark;
    auto wild = m_wild_maps.find(id);
    out.wild_rate = wild == m_wild_maps.end() ? 0 : wild->second;
    return out;
}

std::string EmeraldWorld::graphics_of(const Object& object) const{
    static const std::string VARIABLE = "OBJ_EVENT_GFX_VAR_";
    if (object.graphics.compare(0, VARIABLE.size(), VARIABLE) != 0){
        return object.graphics;
    }
    //  (The last ones are letters: VAR_A to VAR_F.)
    const int place = number(object.graphics.c_str()) - number("OBJ_EVENT_GFX_VAR_0");
    return m_code.name_of("OBJ_EVENT_GFX_", var(number("VAR_OBJ_GFX_ID_0") + place));
}

std::string EmeraldWorld::with_names(std::string words) const{
    const bool magma = game() == HoennGame::RUBY;       //  who the evil team is
    const std::pair<const char*, std::string> NAMES[] = {
        {"{PLAYER}", player_name}, {"{RIVAL}", m_female ? "BRENDAN" : "MAY"}, {"{KUN}", ""},
        {"{VERSION}", !ruby() ? "EMERALD" : magma ? "RUBY" : "SAPPHIRE"},
        {"{EVIL_TEAM}", magma ? "MAGMA" : "AQUA"}, {"{GOOD_TEAM}", magma ? "AQUA" : "MAGMA"},
        {"{EVIL_LEADER}", magma ? "MAXIE" : "ARCHIE"}, {"{GOOD_LEADER}", magma ? "ARCHIE" : "MAXIE"},
        {"{EVIL_LEGENDARY}", magma ? "GROUDON" : "KYOGRE"}, {"{GOOD_LEGENDARY}", magma ? "KYOGRE" : "GROUDON"},
        {"{AQUA}", "AQUA"}, {"{MAGMA}", "MAGMA"}, {"{ARCHIE}", "ARCHIE"}, {"{MAXIE}", "MAXIE"},
        {"{KYOGRE}", "KYOGRE"}, {"{GROUDON}", "GROUDON"},
    };
    for (const auto& [key, name] : NAMES){
        const std::string mark = key;
        for (size_t at = words.find(mark); at != std::string::npos; at = words.find(mark, at + name.size())){
            words.replace(at, mark.size(), name);
        }
    }
    return words;
}

const EmeraldWorld::Layout& EmeraldWorld::layout(int id){
    if (m_layouts.empty()){
        Json layouts = Json::parse(read_file(m_root + "/data/layouts/layouts.json"));
        int index = 0;
        for (const Json& item : layouts.get("layouts")->items()){
            index++;
            if (item.get("width") == nullptr){
                continue;       //  an unused place in the list
            }
            auto data = std::make_unique<Layout>();
            data->width = json_int(item, "width");
            data->height = json_int(item, "height");
            data->primary = json_text(item, "primary_tileset");
            data->secondary = json_text(item, "secondary_tileset");
            m_layout_files[index] = json_text(item, "blockdata_filepath");
            m_border_files[index] = json_text(item, "border_filepath");
            m_layouts.emplace(index, std::move(data));
        }
    }
    auto it = m_layouts.find(id);
    if (it == m_layouts.end()){
        throw std::runtime_error("There is no layout " + std::to_string(id));
    }
    Layout& data = *it->second;
    if (data.blocks.empty()){
        data.blocks = read_halfwords(m_root + "/" + m_layout_files[id]);
        data.attributes.assign(1024, 0);
        int first = 0;
        for (const std::string& tileset : {data.primary, data.secondary}){
            auto file = m_tileset_attributes.find(tileset);
            if (file != m_tileset_attributes.end()){
                std::vector<uint16_t> list = read_halfwords(m_root + "/" + file->second);
                for (size_t i = 0; i < list.size() && i < PRIMARY_METATILES; i++){
                    data.attributes[static_cast<size_t>(first) + i] = list[i];
                }
            }
            first += PRIMARY_METATILES;
        }
    }
    return data;
}



}
}
