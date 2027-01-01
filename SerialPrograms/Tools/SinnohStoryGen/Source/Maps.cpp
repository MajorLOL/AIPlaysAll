/*  Sinnoh Story Generator: the maps for the program
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include "Maps.h"
#include "Tiles.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <exception>
#include <fstream>
#include <iterator>
#include <map>
#include <ostream>
#include <set>
#include <sstream>
#include <utility>

namespace PokemonAutomation{
namespace SinnohStoryGen{

using FRLGStoryGen::Json;
using FRLGStoryGen::arr;
using FRLGStoryGen::obj;


//  The day the decompilation was read.
static const char* READ_ON = "2026-12-29";

//  The maps the program had before this generator, with their rectangles (from
//  its map builder in Python): they are not always whole cells.
struct KnownMap{
    const char* map;
    MapBox box;
};
static const KnownMap KNOWN_MAPS[] = {
    {"ROUTE_201", {"Route201", 96, 839, 64, 25}},
    {"ROUTE_202", {"Route202", 159, 800, 36, 32}},
    {"ROUTE_203", {"Route203", 191, 740, 61, 24}},
    {"ROUTE_204_NORTH", {"Route204North", 160, 672, 32, 32}},
    {"ROUTE_204_SOUTH", {"Route204South", 160, 704, 32, 32}},
    {"SANDGEM_TOWN", {"SandgemTown", 160, 832, 34, 32}},
    {"JUBILIFE_CITY", {"JubilifeCity", 128, 736, 64, 64}},
    {"OREBURGH_CITY", {"OreburghCity", 256, 736, 64, 64}},
    {"OREBURGH_GATE_1F", {"OreburghGate", 0, 0, 32, 32}},
    {"OREBURGH_CITY_GYM", {"OreburghGym", 0, 0, 32, 32}},
    {"OREBURGH_MINE_B2F", {"OreburghMine", 0, 0, 32, 32}},
    {"OREBURGH_MINE_B1F", {"OreburghMineB1F", 0, 0, 32, 32}},
    {"RAVAGED_PATH", {"RavagedPath", 0, 0, 32, 54}},
    {"FLOAROMA_TOWN", {"FloaromaTown", 160, 640, 32, 32}},
    {"TWINLEAF_TOWN", {"TwinleafTown", 96, 864, 32, 32}},
    {"VERITY_LAKEFRONT", {"VerityLakefront", 64, 832, 32, 32}},
    {"LAKE_VERITY_LOW_WATER", {"LakeVerity", 32, 32, 32, 32}},
    {"TWINLEAF_TOWN_PLAYER_HOUSE_1F", {"PlayerHouse1F", 0, 0, 13, 12}},
    {"TWINLEAF_TOWN_PLAYER_HOUSE_2F", {"PlayerHouse2F", 0, 0, 12, 12}},
    {"TWINLEAF_TOWN_RIVAL_HOUSE_1F", {"RivalHouse1F", 0, 0, 13, 12}},
    {"TWINLEAF_TOWN_RIVAL_HOUSE_2F", {"RivalHouse2F", 0, 0, 12, 12}},
    {"SANDGEM_TOWN_POKEMON_RESEARCH_LAB", {"RowansLab", 0, 0, 22, 18}},
};

//  "ROUTE_205_SOUTH" -> "Route205South", "GALACTIC_HQ_B1F" -> "GalacticHqB1F"
static std::string camel_case(const std::string& name){
    std::string ret;
    bool upper = true;
    for (char ch : name){
        if (ch == '_'){
            upper = true;
            continue;
        }
        bool digit = ch >= '0' && ch <= '9';
        ret += static_cast<char>(upper || digit ? ch : std::tolower(static_cast<unsigned char>(ch)));
        //  "B1F": the letter after a number stays large.
        upper = digit;
    }
    return ret;
}

//  A tile of the matrix; -1: nothing there.
static int tile_at(const Decomp& decomp, const Matrix& matrix, int x, int z){
    if (x < 0 || z < 0){
        return -1;
    }
    int land = matrix.land_at(x / CELL_TILES, z / CELL_TILES);
    if (land < 0){
        return -1;
    }
    return decomp.land(land).tiles[static_cast<size_t>((z % CELL_TILES) * CELL_TILES + x % CELL_TILES)];
}

bool known_map(const Decomp& decomp, int id){
    const std::string& name = decomp.map(id).name;
    return std::any_of(std::begin(KNOWN_MAPS), std::end(KNOWN_MAPS), [&](const KnownMap& known){ return name == known.map; });
}

std::vector<int> known_maps(const Decomp& decomp){
    std::vector<int> ret;
    for (const KnownMap& known : KNOWN_MAPS){
        ret.emplace_back(decomp.map(known.map).id);
    }
    return ret;
}

MapBox map_box(const Decomp& decomp, int id){
    const MapHeader& map = decomp.map(id);
    for (const KnownMap& known : KNOWN_MAPS){
        if (map.name == known.map){
            return known.box;
        }
    }
    const Matrix& matrix = decomp.matrix(map.matrix);
    int left = matrix.width;
    int top = matrix.height;
    int right = -1;
    int bottom = -1;
    for (int z = 0; z < matrix.height; z++){
        for (int x = 0; x < matrix.width; x++){
            if (matrix.land_at(x, z) < 0 || (matrix.has_headers && matrix.header_at(x, z) != id)){
                continue;
            }
            left = std::min(left, x);
            top = std::min(top, z);
            right = std::max(right, x);
            bottom = std::max(bottom, z);
        }
    }
    if (right < 0){
        throw DecompError(map.name + " has no land");
    }
    MapBox ret;
    //  The lake of the first visit has the name already.
    ret.name = map.name == "LAKE_VERITY" ? "LakeVerityLater" : camel_case(map.name);
    ret.x = left * CELL_TILES;
    ret.z = top * CELL_TILES;
    ret.width = (right - left + 1) * CELL_TILES;
    ret.length = (bottom - top + 1) * CELL_TILES;
    if (!matrix.has_headers){
        //  Indoors the last rows and columns are walls or nothing: one is enough.
        int last_x = 0;
        int last_z = 0;
        for (int z = 0; z < ret.length; z++){
            for (int x = 0; x < ret.width; x++){
                int tile = tile_at(decomp, matrix, ret.x + x, ret.z + z);
                if (tile >= 0 && (tile & 0x8000) == 0 && (tile & 0xff) != 0xff){
                    last_x = std::max(last_x, x);
                    last_z = std::max(last_z, z);
                }
            }
        }
        for (const WarpEvent& warp : decomp.events(map.events).warps){
            last_x = std::max(last_x, warp.x - ret.x);
            last_z = std::max(last_z, warp.z - ret.z);
        }
        ret.width = std::min(ret.width, last_x + 2);
        ret.length = std::min(ret.length, last_z + 2);
    }
    return ret;
}

std::string place_name(const Decomp& decomp, int id){
    const std::vector<std::string>& sections = decomp.names().sections;
    const std::string& section = decomp.map(id).section;
    auto found = std::find(sections.begin(), sections.end(), section);
    const std::vector<std::string>& names = decomp.messages(382);
    const size_t index = static_cast<size_t>(found - sections.begin());
    return found == sections.end() || index >= names.size() ? section : names[index];
}


static char glyph(int tile){
    if (tile < 0){
        return '#';
    }
    const int behaviour = tile & 0xff;
    for (int d = 0; d < 4; d++){
        if (Tiles::jump_length(behaviour, static_cast<Dir>(d)) != 0){
            return "^v<>"[d];
        }
    }
    if (behaviour == Tiles::DOOR || (behaviour >= 0x62 && behaviour <= 0x65)){
        return 'D';
    }
    //  Mats and stairs: the program walks onto them.
    if ((behaviour >= 0x6C && behaviour <= 0x6F) || behaviour == Tiles::STAIRS_EAST || behaviour == Tiles::STAIRS_WEST){
        return '.';
    }
    if (behaviour == 0x10 || behaviour == 0x13 || behaviour == 0x15 || Tiles::is_surfable(behaviour)){
        return 'w';
    }
    if ((tile & 0x8000) != 0){
        return '#';
    }
    if (behaviour == Tiles::TALL_GRASS || behaviour == Tiles::VERY_TALL_GRASS){
        return '~';
    }
    return '.';
}

static std::string small(const std::string& text){
    std::string ret = text;
    std::transform(ret.begin(), ret.end(), ret.begin(), [](unsigned char ch){ return static_cast<char>(std::tolower(ch)); });
    return ret;
}
static Json pair(int x, int z){
    return Json{x, z};
}
static std::string number4(int number){
    char text[16];
    std::snprintf(text, sizeof(text), "%04d", number);
    return text;
}


Json runtime_map(const Decomp& decomp, int id){
    const MapHeader& map = decomp.map(id);
    const Matrix& matrix = decomp.matrix(map.matrix);
    const ZoneEvents& events = decomp.events(map.events);
    const Names& names = decomp.names();
    const MapBox box = map_box(decomp, id);
    auto inside = [&](int x, int z){
        return x >= box.x && z >= box.z && x < box.x + box.width && z < box.z + box.length;
    };

    std::vector<std::string> rows;
    std::set<int> lands;
    Json climbs = arr();
    Json waterfalls = arr();
    for (int z = 0; z < box.length; z++){
        std::string row;
        for (int x = 0; x < box.width; x++){
            int tile = tile_at(decomp, matrix, box.x + x, box.z + z);
            int land = matrix.land_at((box.x + x) / CELL_TILES, (box.z + z) / CELL_TILES);
            if (land >= 0){
                lands.insert(land);
            }
            const int behaviour = tile < 0 ? 0 : tile & 0xff;
            if (behaviour == Tiles::ROCK_CLIMB_NS || behaviour == Tiles::ROCK_CLIMB_EW){
                climbs.push_back(pair(x, z));
            }
            if (behaviour == Tiles::WATERFALL){
                waterfalls.push_back(pair(x, z));
            }
            row += glyph(tile);
        }
        rows.emplace_back(row);
    }
    auto at = [&](int x, int z) -> char&{ return rows[static_cast<size_t>(z - box.z)][static_cast<size_t>(x - box.x)]; };
    //  A mat with a warp on it is walked into like a door.
    for (const WarpEvent& warp : events.warps){
        if (inside(warp.x, warp.z)){
            const int tile = tile_at(decomp, matrix, warp.x, warp.z);
            if (tile >= 0 && (tile & 0xff) >= 0x6C && (tile & 0xff) <= 0x6F){
                at(warp.x, warp.z) = 'D';
            }
        }
    }
    for (const BgEvent& sign : events.signs){
        if (sign.kind != 2 && inside(sign.x, sign.z) && at(sign.x, sign.z) == '#'){
            at(sign.x, sign.z) = 'S';
        }
    }

    Json npcs = arr();
    Json items = arr();
    std::map<std::string, Json> obstacles;
    for (size_t i = 0; i < events.objects.size(); i++){
        const ObjectEvent& object = events.objects[i];
        if (!inside(object.x, object.z)){
            continue;
        }
        const std::string gfx = names.gfx_name(object.gfx);
        const std::string movement = names.movement(object.movement);
        const int x = object.x - box.x;
        const int z = object.z - box.z;
        if (gfx == "CUT_TREE" || gfx == "ROCK_SMASH" || gfx == "STRENGTH_BOULDER" || gfx == "BERRY_SOIL" || gfx == "VENT"){
            at(object.x, object.z) = '#';
            auto found = obstacles.emplace(small(gfx) + "s", arr()).first;
            found->second.push_back(pair(x, z));
            continue;
        }
        if (gfx == "POKEBALL"){
            Json item = obj({{"name", "item_" + std::to_string(i)}, {"coord", pair(x, z)}, {"source_event", static_cast<int>(i)}});
            if (object.flag != 0){
                item["hide_flag"] = "flag " + std::to_string(object.flag);
            }
            items.push_back(item);
            continue;
        }
        //  Who comes or goes with the story is not on the map.
        if (object.flag != 0){
            continue;
        }
        if (gfx.find("SIGN") != std::string::npos || gfx == "MAILBOX"){
            at(object.x, object.z) = 'S';
            continue;
        }
        Json npc = obj({{"name", small(gfx) + "_" + std::to_string(i)}, {"coord", pair(x, z)}});
        static const std::pair<const char*, const char*> LOOKS[] = {
            {"LOOK_NORTH", "north"}, {"LOOK_SOUTH", "south"}, {"LOOK_WEST", "west"}, {"LOOK_EAST", "east"},
        };
        for (const auto& look : LOOKS){
            if (movement == look.first){
                npc["facing"] = look.second;
            }
        }
        if (movement.compare(0, 6, "WANDER") == 0 || movement.compare(0, 4, "WALK") == 0){
            npc["wander"] = obj({
                {"min", pair(std::max(0, x - object.range_x), std::max(0, z - object.range_z))},
                {"max", pair(std::min(box.width - 1, x + object.range_x), std::min(box.length - 1, z + object.range_z))},
            });
        }
        npcs.push_back(npc);
    }

    Json ret = obj({{"format", "pokesim-runtime-map/2"}, {"name", box.name}});
    std::string files;
    for (int land : lands){
        files += (files.empty() ? "" : ", ") + std::string("files/fielddata/land_data/land_data_release/narc_") + number4(land) + ".bin";
    }
    ret["source"] = obj({
        {"decomp_file", "pret/pokediamond: " + files + "; zone_event narc_" + number4(map.events) + "; decomp only, not checked on the console"},
        {"revision", decomp.revision()},
        {"date", READ_ON},
    });
    Json tiles = arr();
    for (const std::string& row : rows){
        tiles.push_back(row);
    }
    ret["tiles"] = tiles;

    //  Every warp of the map, by its number: the story file speaks of them so.
    Json points = Json::object();
    for (size_t i = 0; i < events.warps.size(); i++){
        const WarpEvent& warp = events.warps[i];
        if (inside(warp.x, warp.z)){
            points["warp_" + std::to_string(i)] = pair(warp.x - box.x, warp.z - box.z);
        }
    }
    if (points.size() != 0){
        ret["points"] = points;
    }
    Json regions = Json::object();
    for (const auto& kind : obstacles){
        regions[kind.first] = kind.second;
    }
    if (climbs.size() != 0){
        regions["rock_climb"] = climbs;
    }
    if (waterfalls.size() != 0){
        regions["waterfall"] = waterfalls;
    }
    if (regions.size() != 0){
        ret["regions"] = regions;
    }

    Json triggers = arr();
    for (size_t i = 0; i < events.triggers.size(); i++){
        const CoordEvent& event = events.triggers[i];
        const int left = std::max(event.x, box.x);
        const int top = std::max(event.z, box.z);
        const int right = std::min(event.x + event.width, box.x + box.width);
        const int bottom = std::min(event.z + event.length, box.z + box.length);
        if (left >= right || top >= bottom){
            continue;
        }
        triggers.push_back(obj({
            {"name", "coord_event_" + std::to_string(i)},
            {"coord", pair(left - box.x, top - box.z)},
            {"width", right - left},
            {"length", bottom - top},
            {"var", names.var(event.var)},
            {"value", event.value},
            {"source", "pret/pokediamond files/fielddata/eventdata/zone_event_release/narc_" + number4(map.events) + ".bin coord_events["
                + std::to_string(i) + "] (" + std::to_string(event.x) + ", " + std::to_string(event.z) + "), script " + std::to_string(event.script)},
        }));
    }
    if (triggers.size() != 0){
        ret["coord_events"] = triggers;
    }
    if (npcs.size() != 0){
        ret["npcs"] = npcs;
    }
    if (items.size() != 0){
        ret["items"] = items;
    }
    return ret;
}


//  ", " and ": " between the things of a line, as the 22 files have it.
static std::string line_of(const Json& value){
    std::string ret;
    switch (value.type()){
    case Json::Type::ARRAY:
        ret = "[";
        for (size_t i = 0; i < value.items().size(); i++){
            ret += (i == 0 ? "" : ", ") + line_of(value.items()[i]);
        }
        return ret + "]";
    case Json::Type::OBJECT:
        ret = "{";
        for (size_t i = 0; i < value.members().size(); i++){
            ret += (i == 0 ? "" : ", ") + Json(value.members()[i].first).dump_ordered() + ": " + line_of(value.members()[i].second);
        }
        return ret + "}";
    default:
        return value.dump_ordered();
    }
}

std::string runtime_map_text(const Json& map){
    std::string ret = "{\n";
    const auto& members = map.members();
    for (size_t i = 0; i < members.size(); i++){
        const std::string& key = members[i].first;
        const Json& value = members[i].second;
        ret += "    " + Json(key).dump_ordered() + ": ";
        if (value.is_array()){
            ret += "[\n";
            for (size_t c = 0; c < value.items().size(); c++){
                ret += "        " + line_of(value.items()[c]) + (c + 1 < value.items().size() ? ",\n" : "\n");
            }
            ret += "    ]";
        }else if (value.is_object()){
            ret += "{\n";
            for (size_t c = 0; c < value.members().size(); c++){
                ret += "        " + Json(value.members()[c].first).dump_ordered() + ": " + line_of(value.members()[c].second)
                    + (c + 1 < value.members().size() ? ",\n" : "\n");
            }
            ret += "    }";
        }else{
            ret += line_of(value);
        }
        ret += i + 1 < members.size() ? ",\n" : "\n";
    }
    return ret + "}\n";
}


int check_maps(std::ostream& out, const Decomp& decomp, const std::string& folder){
    int unread = 0;
    for (const KnownMap& known : KNOWN_MAPS){
        const std::string name = known.box.name;
        std::ifstream file(folder + "/" + name + ".json", std::ios::binary);
        std::stringstream text;
        text << file.rdbuf();
        Json theirs;
        try{
            theirs = Json::parse(text.str());
        }catch (const std::exception& e){
            out << name << ": not read (" << e.what() << ")\n";
            unread++;
            continue;
        }
        const MapHeader& header = decomp.map(known.map);
        const Json ours = runtime_map(decomp, header.id);
        const Json* a = ours.get("tiles");
        const Json* b = theirs.get("tiles");
        if (a == nullptr || b == nullptr || a->size() != b->size()){
            out << name << ": another size\n";
            unread++;
            continue;
        }
        //  What was measured on the console is written down with the tile.
        std::set<std::pair<int64_t, int64_t>> measured;
        if (const Json* patches = theirs.get("patches")){
            for (const Json& patch : patches->items()){
                const Json* coord = patch.get("coord");
                if (coord != nullptr && coord->size() == 2){
                    measured.emplace(coord->items()[0].as_int(), coord->items()[1].as_int());
                }
            }
        }
        int differ = 0;
        int known_differ = 0;
        std::string list;
        for (size_t z = 0; z < a->size(); z++){
            const std::string& mine = a->items()[z].as_string();
            const std::string& other = b->items()[z].as_string();
            for (size_t x = 0; x < std::max(mine.size(), other.size()); x++){
                char left = x < mine.size() ? mine[x] : ' ';
                char right = x < other.size() ? other[x] : ' ';
                if (left == right){
                    continue;
                }
                if (measured.count({static_cast<int64_t>(x), static_cast<int64_t>(z)}) != 0){
                    known_differ++;
                    continue;
                }
                differ++;
                if (differ <= 12){
                    char behaviour[16];
                    std::snprintf(behaviour, sizeof(behaviour), "%04X", static_cast<unsigned>(tile_at(
                        decomp, decomp.matrix(header.matrix), known.box.x + static_cast<int>(x), known.box.z + static_cast<int>(z)
                    )) & 0xffff);
                    list += " (" + std::to_string(x) + ", " + std::to_string(z) + ") " + left + " there " + right + " [" + behaviour + "];";
                }
            }
        }
        out << name << ": " << (differ == 0 ? "the same tiles" : std::to_string(differ) + " tiles differ:" + list + (differ > 12 ? " ..." : ""));
        if (known_differ != 0){
            out << " (and " << known_differ << " measured on the console)";
        }
        auto count = [](const Json& map, const char* key){
            const Json* list_of = map.get(key);
            return list_of == nullptr ? static_cast<size_t>(0) : list_of->size();
        };
        for (const char* key : {"npcs", "items", "coord_events"}){
            if (count(ours, key) != count(theirs, key)){
                out << ", " << key << " " << count(ours, key) << " there " << count(theirs, key);
            }
        }
        out << "\n";
    }
    return unread;
}


}
}
