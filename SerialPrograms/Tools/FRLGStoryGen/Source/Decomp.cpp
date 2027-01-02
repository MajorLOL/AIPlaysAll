/*  FRLG Story Generator: the map data of the decompilation
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <filesystem>
#include <regex>
#include <sstream>
#include "Decomp.h"

namespace PokemonAutomation{
namespace FRLGStoryGen{


const int DX[4] = {0, 0, -1, 1};
const int DY[4] = {-1, 1, 0, 0};

const char* dir_name(int d){
    switch (d){
    case UP:    return "up";
    case DOWN:  return "down";
    case LEFT:  return "left";
    case RIGHT: return "right";
    }
    return "";
}
int dir_from_name(const std::string& name){
    if (name == "up")    return UP;
    if (name == "down")  return DOWN;
    if (name == "left")  return LEFT;
    if (name == "right") return RIGHT;
    return NO_DIR;
}

std::string join_path(const std::string& a, const std::string& b){
    if (a.empty()){
        return b;
    }
    if (a.back() == '/' || a.back() == '\\'){
        return a + b;
    }
    return a + "/" + b;
}
bool file_exists(const std::string& path){
    std::error_code ec;
    return std::filesystem::exists(std::filesystem::path(path), ec);
}
std::vector<std::string> list_dir(const std::string& path){
    std::vector<std::string> out;
    for (const auto& e : std::filesystem::directory_iterator(std::filesystem::path(path))){
        out.push_back(e.path().filename().string());
    }
    std::sort(out.begin(), out.end());
    return out;
}

std::string script_text(const Decomp& decomp, const std::string& path){
    return script_text(decomp, path, decomp.sapphire());
}
std::string script_text(const Decomp& decomp, const std::string& path, bool sapphire){
    std::string text = read_file(path);
    return decomp.ruby() ? ruby_script_text(text, sapphire) : text;
}
std::string ruby_script_text(const std::string& text, bool sapphire){
    std::string out;
    //  Of each .ifdef that is open: whether its lines are there.
    std::vector<bool> open;
    std::istringstream lines(text);
    for (std::string line; std::getline(lines, line);){
        bool quoted = false;
        for (size_t c = 0; c < line.size(); c++){
            if (line[c] == '\\' && quoted){
                c++;                    //  \" in a text
            }else if (line[c] == '"'){
                quoted = !quoted;
            }else if (line[c] == '@' && !quoted){
                line.erase(c);
                break;
            }
        }
        while (!line.empty() && (line.back() == ' ' || line.back() == '\t' || line.back() == '\r')){
            line.pop_back();
        }
        const size_t first = line.find_first_not_of(" \t");
        const std::string word = first == std::string::npos ? "" : line.substr(first, line.find_first_of(" \t", first) - first);
        if (word == ".ifdef" || word == ".ifndef"){
            const std::string name = line.substr(line.find_last_of(" \t") + 1);
            const bool defined = name == (sapphire ? "SAPPHIRE" : "RUBY") || name == "ENGLISH";
            open.push_back(defined == (word == ".ifdef"));
            continue;
        }
        if (word == ".else" && !open.empty()){
            open.back() = !open.back();
            continue;
        }
        if ((word == ".endif" || word == ".endc") && !open.empty()){
            open.pop_back();
            continue;
        }
        if (std::find(open.begin(), open.end(), false) == open.end()){
            out += line;
            out += '\n';
        }
    }
    return out;
}
std::map<std::string, std::string> ruby_tileset_folders(const std::string& root, const std::string& part){
    const std::string dir = join_path(root, "data/tilesets");
    //  gTilesetTiles_X:: @ 82166E0
    //      .incbin "data/tilesets/secondary/x/tiles.4bpp.lz"
    std::map<std::string, std::string> paths;
    for (const char* file : {"graphics.inc", "metatiles.inc"}){
        const std::string text = read_file(join_path(dir, file));
        static const std::regex re(R"re((\w+)::[^\n]*\n\s*\.incbin "([^"]+)/[^"/]+")re");
        for (auto it = std::sregex_iterator(text.begin(), text.end(), re); it != std::sregex_iterator(); ++it){
            paths[(*it)[1].str()] = (*it)[2].str();
        }
    }
    std::map<std::string, std::string> out;
    std::string symbol;
    std::istringstream lines(read_file(join_path(dir, "headers.inc")));
    for (std::string line; std::getline(lines, line);){
        static const std::regex label(R"((gTileset_\w+)::)");
        static const std::regex pointer(R"(\s*\.4byte\s+(\w+))");
        std::smatch mm;
        if (std::regex_search(line, mm, label, std::regex_constants::match_continuous)){
            symbol = mm[1].str();
        }else if (std::regex_search(line, mm, pointer, std::regex_constants::match_continuous)){
            const auto it = paths.find(mm[1].str());
            if (!symbol.empty() && mm[1].str().compare(0, part.size(), part) == 0 && it != paths.end()){
                out[symbol] = it->second;
            }
        }
    }
    return out;
}

namespace{

bool is_word(char c){
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_';
}
std::vector<std::string> lines_of(const std::string& text){
    std::vector<std::string> out;
    std::string line;
    std::istringstream ss(text);
    while (std::getline(ss, line)){
        if (!line.empty() && line.back() == '\r'){
            line.pop_back();
        }
        out.push_back(line);
    }
    return out;
}
//  "#define NAME VALUE" (one space each, as frlg_data.Behaviors reads it):
//  VALUE is 0x... or decimal digits.
bool parse_define(const std::string& line, const std::string& prefix, bool any_space, std::string& name, int& value){
    size_t p = 0;
    if (line.compare(0, 7, "#define") != 0){
        return false;
    }
    p = 7;
    size_t s = p;
    while (p < line.size() && (line[p] == ' ' || line[p] == '\t') && (any_space || p == s)){
        p++;
    }
    if (p == s){
        return false;
    }
    if (line.compare(p, prefix.size(), prefix) != 0){
        return false;
    }
    size_t n0 = p;
    while (p < line.size() && is_word(line[p])){
        p++;
    }
    name = line.substr(n0, p - n0);
    s = p;
    while (p < line.size() && (line[p] == ' ' || line[p] == '\t') && (any_space || p == s)){
        p++;
    }
    if (p == s){
        return false;
    }
    size_t v0 = p;
    if (line.compare(p, 2, "0x") == 0 && p + 2 < line.size() && std::isxdigit((unsigned char)line[p + 2])){
        p += 2;
        while (p < line.size() && std::isxdigit((unsigned char)line[p])){
            p++;
        }
        value = (int)std::stol(line.substr(v0 + 2, p - v0 - 2), nullptr, 16);
        return true;
    }
    if (p < line.size() && std::isdigit((unsigned char)line[p])){
        while (p < line.size() && std::isdigit((unsigned char)line[p])){
            p++;
        }
        value = (int)std::stol(line.substr(v0, p - v0));
        return true;
    }
    return false;
}

std::string json_str(const Json& obj, const char* key, const std::string& fallback = ""){
    const Json* v = obj.get(key);
    if (v == nullptr || v->is_null()){
        return fallback;
    }
    return v->as_string();
}
bool json_truthy(const Json& obj, const char* key){
    const Json* v = obj.get(key);
    return v != nullptr && v->truthy();
}

}


//  ------------------------------------------------------------------ behaviors
Behaviors::Behaviors(const std::string& root, Game game)
    : m_missing_is_none(game != Game::FRLG)
{
    std::string text = read_file(join_path(root, "include/constants/metatile_behaviors.h"));
    for (const std::string& line : lines_of(text)){
        std::string name;
        int value;
        if (parse_define(line, "MB_", false, name, value)){
            m_by_name[name] = value;
            m_by_id.emplace(value, name);
        }
    }
    if (game == Game::FRLG){
        return;
    }
    if (game == Game::RUBY){
        //  The same numbers in both games, but these have another name there.
        for (const auto& same : {
            std::pair<const char*, const char*>("MB_DEEP_SOUTH_WARP", "MB_UNUSED_DEEP_SOUTH_WARP"),
            {"MB_DEEP_WATER", "MB_UNUSED_DEEP_WATER"},
            {"MB_INTERIOR_DEEP_WATER", "MB_SEMI_DEEP_WATER"},
            {"MB_EASTWARD_CURRENT", "MB_UNUSED_EASTWARD_CURRENT"},
            {"MB_EAST_ARROW_WARP", "MB_UNUSED_EAST_ARROW_WARP"},
        }){
            m_by_name.emplace(same.first, m_by_name.at(same.second));
        }
    }
    //  Emerald writes them as an enum, not as #defines:
    //  \s*(MB_\w+)\s*(?:=\s*(0x[0-9A-Fa-f]+|\d+))?\s*,
    if (m_by_name.empty()){
        int value = 0;
        static const std::regex re(R"(\s*(MB_\w+)\s*(?:=\s*(0x[0-9A-Fa-f]+|\d+))?\s*,)");
        for (const std::string& line : lines_of(text)){
            std::smatch mm;
            if (!std::regex_search(line, mm, re, std::regex_constants::match_continuous)){
                continue;
            }
            if (mm[2].matched){
                std::string v = mm[2].str();
                value = v.compare(0, 2, "0x") == 0 ? (int)std::stol(v.substr(2), nullptr, 16) : (int)std::stol(v);
            }
            m_by_name[mm[1].str()] = value;
            m_by_id.emplace(value, mm[1].str());
            value++;
        }
    }
    //  Emerald's names for the doors the FRLG engine knows: the outdoor door
    //  the player walks up into, and the step-on door left with one step
    //  south (src/field_control_avatar.c, src/field_fadetransition.c).
    m_by_name.emplace("MB_WARP_DOOR", (*this)("MB_ANIMATED_DOOR"));
    m_by_name.emplace("MB_CAVE_DOOR", (*this)("MB_NON_ANIMATED_DOOR"));
}
int Behaviors::operator()(const std::string& name) const{
    auto it = m_by_name.find(name);
    if (it == m_by_name.end()){
        if (m_missing_is_none && name.compare(0, 3, "MB_") == 0){
            return -1;
        }
        throw std::runtime_error("No metatile behavior " + name);
    }
    return it->second;
}
int Behaviors::get(const std::string& name, int fallback) const{
    auto it = m_by_name.find(name);
    return it == m_by_name.end() ? fallback : it->second;
}
bool Behaviors::has(const std::string& name) const{
    return m_by_name.find(name) != m_by_name.end();
}
std::string Behaviors::name(int value) const{
    auto it = m_by_id.find(value);
    if (it != m_by_id.end()){
        return it->second;
    }
    char buf[16];
    std::snprintf(buf, sizeof(buf), "MB_0x%02X", value);
    return buf;
}


//  ------------------------------------------------------------------ maps
const Tile& MapData::tile(int x, int y) const{
    if (m_tiles.empty()){
        m_tiles.resize((size_t)width * height);
        for (int ty = 0; ty < height; ty++){
            for (int tx = 0; tx < width; tx++){
                uint16_t block = layout->blocks[(size_t)ty * layout->width + tx];
                Tile& t = m_tiles[(size_t)ty * width + tx];
                t.metatile = block & 0x3FF;
                t.collision = (block >> 10) & 0x3;
                t.elevation = (block >> 12) & 0xF;
                uint32_t attrs = m_decomp->metatile_attributes(*layout, t.metatile);
                if (m_decomp->emerald()){
                    t.behavior = attrs & 0xFF;
                    t.encounter = m_decomp->encounter_type(t.behavior);
                }else{
                    t.behavior = attrs & 0x1FF;
                    t.encounter = (attrs >> 24) & 0x7;
                }
            }
        }
    }
    return m_tiles[(size_t)y * width + x];
}
int MapData::terrain(int x, int y) const{
    if (m_decomp->emerald()){
        //  FRLG's terrain (0 normal, 1 grass, 2 water) from the behavior.
        int behavior = tile(x, y).behavior;
        if (m_decomp->surfable(behavior)){
            return 2;
        }
        const Behaviors& b = m_decomp->behaviors();
        return behavior == b("MB_TALL_GRASS") || behavior == b("MB_LONG_GRASS") ? 1 : 0;
    }
    uint16_t block = layout->blocks[(size_t)y * layout->width + x];
    return (m_decomp->metatile_attributes(*layout, block & 0x3FF) >> 9) & 0x1F;
}
int MapData::warp_at(int x, int y) const{
    if (!in_bounds(x, y)){
        for (size_t i = 0; i < warps.size(); i++){
            if (warps[i].x == x && warps[i].y == y){
                return (int)i;
            }
        }
        return -1;
    }
    return m_warp_index[(size_t)y * width + x];
}


//  ------------------------------------------------------------------ decomp
Decomp::Decomp(const std::string& root, Game game, bool sapphire)
    : m_root(root)
    , m_game(game)
    , m_sapphire(sapphire)
    , m_behaviors(root, game)
{
    if (game == Game::RUBY){
        //  src/metatile_behavior.c: TILE_ATTRIBUTES(unused, surfable, wildEncounter),  // MB_NAME
        std::string text = read_file(join_path(root, "src/metatile_behavior.c"));
        static const std::regex re(R"(TILE_ATTRIBUTES\(\w+, *(\w+), *(\w+)\),? *// *(MB_\w+))");
        for (auto it = std::sregex_iterator(text.begin(), text.end(), re); it != std::sregex_iterator(); ++it){
            const int value = m_behaviors.get((*it)[3].str(), -1);
            if (value >= 0){
                m_tile_flags[value] = ((*it)[2].str() == "TRUE" ? 1 : 0) | ((*it)[1].str() == "TRUE" ? 2 : 0);
            }
        }
        if (m_tile_flags.empty()){
            throw std::runtime_error("No tile attributes in src/metatile_behavior.c");
        }
    }
    if (game == Game::EMERALD){
        //  behavior -> TILE_FLAG_* bits (src/metatile_behavior.c):
        //  \[(MB_\w+)\]\s*=\s*([^,\n]+),
        std::string text = read_file(join_path(root, "src/metatile_behavior.c"));
        static const std::regex re(R"(\[(MB_\w+)\]\s*=\s*([^,\n]+),)");
        for (auto it = std::sregex_iterator(text.begin(), text.end(), re); it != std::sregex_iterator(); ++it){
            int value = m_behaviors.get((*it)[1].str(), -1);
            if (value < 0 && !m_behaviors.has((*it)[1].str())){
                continue;
            }
            std::string bits = (*it)[2].str();
            m_tile_flags[value] = (bits.find("HAS_ENCOUNTERS") != std::string::npos ? 1 : 0)
                | (bits.find("SURFABLE") != std::string::npos ? 2 : 0);
        }
    }
    Json layouts = Json::parse(read_file(join_path(root, "data/layouts/layouts.json")));
    for (const Json& info : layouts.get("layouts")->items()){
        if (info.get("id") == nullptr || info.get("blockdata_filepath") == nullptr){
            continue;
        }
        auto l = std::make_unique<Layout>();
        l->id = info.get("id")->as_string();
        l->name = info.get("name")->as_string();
        l->width = (int)info.get("width")->as_int();
        l->height = (int)info.get("height")->as_int();
        l->primary = info.get("primary_tileset")->as_string();
        l->secondary = info.get("secondary_tileset")->as_string();
        std::string raw = read_file(join_path(root, info.get("blockdata_filepath")->as_string()));
        l->blocks.resize(raw.size() / 2);
        for (size_t i = 0; i < l->blocks.size(); i++){
            l->blocks[i] = (uint16_t)((uint8_t)raw[2 * i] | ((uint8_t)raw[2 * i + 1] << 8));
        }
        std::string id = l->id;
        m_layouts[id] = std::move(l);
    }

    //  gTileset_X -> folder, through headers.h and metatiles.h.
    if (game == Game::RUBY){
        m_tileset_folders = ruby_tileset_folders(root, "gMetatileAttributes_");
    }else{
        std::string headers = read_file(join_path(root, "src/data/tilesets/headers.h"));
        std::string metatiles = read_file(join_path(root, "src/data/tilesets/metatiles.h"));
        std::map<std::string, std::string> attr_paths;
        std::regex re_attr(game == Game::EMERALD
            ? R"(const u16 (gMetatileAttributes_\w+)\[\] = INCBIN_U16\("([^"]+)/metatile_attributes\.bin"\))"
            : R"(const u32 (gMetatileAttributes_\w+)\[\] = INCBIN_U32\("([^"]+)/metatile_attributes\.bin"\))");
        for (auto it = std::sregex_iterator(metatiles.begin(), metatiles.end(), re_attr); it != std::sregex_iterator(); ++it){
            attr_paths[(*it)[1].str()] = (*it)[2].str();
        }
        //  const struct Tileset (gTileset_\w+) =\s*\{.*?\.metatileAttributes = (gMetatileAttributes_\w+)
        const std::string head = "const struct Tileset ";
        const std::string field = ".metatileAttributes = ";
        size_t p = 0;
        while ((p = headers.find(head, p)) != std::string::npos){
            size_t q = p + head.size();
            if (headers.compare(q, 9, "gTileset_") != 0){
                p = q;
                continue;
            }
            size_t n0 = q;
            while (q < headers.size() && is_word(headers[q])){
                q++;
            }
            std::string symbol = headers.substr(n0, q - n0);
            if (headers.compare(q, 2, " =") != 0){
                p = q;
                continue;
            }
            q += 2;
            while (q < headers.size() && std::isspace((unsigned char)headers[q])){
                q++;
            }
            if (q >= headers.size() || headers[q] != '{'){
                p = q;
                continue;
            }
            size_t f = q + 1;
            bool found = false;
            while ((f = headers.find(field, f)) != std::string::npos){
                size_t a = f + field.size();
                if (headers.compare(a, 20, "gMetatileAttributes_") == 0){
                    size_t a1 = a;
                    while (a1 < headers.size() && is_word(headers[a1])){
                        a1++;
                    }
                    std::string attr_symbol = headers.substr(a, a1 - a);
                    auto it = attr_paths.find(attr_symbol);
                    if (it != attr_paths.end()){
                        m_tileset_folders[symbol] = it->second;
                    }
                    p = a1;
                    found = true;
                    break;
                }
                f++;
            }
            if (!found){
                break;
            }
        }
    }

    //  mapsec -> FOREST / CAVE (sMapPreviewScreenData). Emerald has none.
    if (game == Game::FRLG){
        std::string text = read_file(join_path(root, "src/map_preview_screen.c"));
        std::regex re(R"(\.mapsec = (MAPSEC_\w+),\s*\.type = MPS_TYPE_(FOREST|CAVE))");
        for (auto it = std::sregex_iterator(text.begin(), text.end(), re); it != std::sregex_iterator(); ++it){
            m_previews[(*it)[1].str()] = (*it)[2].str();
        }
    }

    std::string maps_dir = join_path(root, "data/maps");
    for (const std::string& folder : list_dir(maps_dir)){
        std::string path = join_path(join_path(maps_dir, folder), "map.json");
        if (!file_exists(path)){
            continue;
        }
        Json info = Json::parse(read_file(path));
        std::string layout_id = json_str(info, "layout");
        auto lt = m_layouts.find(layout_id);
        if (lt == m_layouts.end()){
            continue;
        }
        auto m = std::make_unique<MapData>();
        m->m_decomp = this;
        m->folder = folder;
        m->id = info.get("id")->as_string();
        m->name = info.get("name")->as_string();
        m->layout = lt->second.get();
        m->width = m->layout->width;
        m->height = m->layout->height;
        m->weather = json_str(info, "weather");
        const Json* conns = info.get("connections");
        if (conns != nullptr && conns->is_array()){
            for (const Json& c : conns->items()){
                Connection cc;
                cc.direction = dir_from_name(json_str(c, "direction"));
                cc.map = json_str(c, "map");
                cc.offset = (int)c.get("offset")->as_int();
                m->connections.push_back(cc);
            }
        }
        auto list = [&](const char* key){
            const Json* v = info.get(key);
            return (v != nullptr && v->is_array()) ? *v : Json::array();
        };
        m->objects = list("object_events");
        Json warps = list("warp_events");
        for (const Json& w : warps.items()){
            Warp ww;
            ww.x = (int)w.get("x")->as_int();
            ww.y = (int)w.get("y")->as_int();
            ww.dest_map = json_str(w, "dest_map");
            const Json* id = w.get("dest_warp_id");
            ww.dest_warp_id = id == nullptr ? "" : id->is_string() ? id->as_string() : id->dump();
            m->warps.push_back(ww);
        }
        m->coord_events = list("coord_events");
        m->bg_events = list("bg_events");
        m->map_type = json_str(info, "map_type");
        m->mapsec = json_str(info, "region_map_section");
        m->show_map_name = json_truthy(info, "show_map_name");
        //  (Ruby and Sapphire have no such line: src/bike.c, IsRunningDisallowed().)
        m->allow_running = game == Game::RUBY ? m->map_type != "MAP_TYPE_INDOOR" : json_truthy(info, "allow_running");
        m->allow_escaping = json_truthy(info, "allow_escaping");
        m->requires_flash = json_truthy(info, "requires_flash");
        m->m_warp_index.assign((size_t)m->width * m->height, -1);
        for (size_t i = m->warps.size(); i-- > 0;){
            const Warp& w = m->warps[i];
            if (m->in_bounds(w.x, w.y)){
                m->m_warp_index[(size_t)w.y * m->width + w.x] = (int16_t)i;
            }
        }
        m->index = (int)m_maps.size();
        //  (A second folder with the same map id replaces the first, as in
        //  the Python dict.)
        auto old = m_by_id.find(m->id);
        if (old != m_by_id.end()){
            throw std::runtime_error("Two maps with the id " + m->id);
        }
        m_by_id[m->id] = m.get();
        m_maps.push_back(std::move(m));
    }
}

const MapData* Decomp::find(const std::string& map_id) const{
    auto it = m_by_id.find(map_id);
    if (it == m_by_id.end()){
        it = m_by_id.find("MAP_" + map_id);
    }
    return it == m_by_id.end() ? nullptr : it->second;
}
const MapData& Decomp::map(const std::string& map_id) const{
    const MapData* m = find(map_id.compare(0, 4, "MAP_") == 0 ? map_id : "MAP_" + map_id);
    if (m == nullptr){
        throw std::runtime_error("No map " + map_id);
    }
    return *m;
}

const Tileset& Decomp::tileset(const std::string& symbol) const{
    auto it = m_tilesets.find(symbol);
    if (it != m_tilesets.end()){
        return *it->second;
    }
    auto folder = m_tileset_folders.find(symbol);
    if (folder == m_tileset_folders.end()){
        throw std::runtime_error("No tileset " + symbol);
    }
    auto ts = std::make_unique<Tileset>();
    ts->symbol = symbol;
    ts->folder = folder->second;
    std::string tiles_bin = join_path(join_path(m_root, folder->second), "metatiles.bin");
    if (file_exists(tiles_bin)){
        std::string mt = read_file(tiles_bin);
        ts->metatiles.resize(mt.size() / 2);
        for (size_t i = 0; i < ts->metatiles.size(); i++){
            ts->metatiles[i] = (uint16_t)((uint8_t)mt[2 * i] | ((uint8_t)mt[2 * i + 1] << 8));
        }
    }
    std::string raw = read_file(join_path(join_path(m_root, folder->second), "metatile_attributes.bin"));
    if (emerald()){
        ts->attributes.resize(raw.size() / 2);
        for (size_t i = 0; i < ts->attributes.size(); i++){
            ts->attributes[i] = (uint32_t)(uint8_t)raw[2 * i] | ((uint32_t)(uint8_t)raw[2 * i + 1] << 8);
        }
        const Tileset& ref16 = *ts;
        m_tilesets[symbol] = std::move(ts);
        return ref16;
    }
    ts->attributes.resize(raw.size() / 4);
    for (size_t i = 0; i < ts->attributes.size(); i++){
        ts->attributes[i] = (uint32_t)(uint8_t)raw[4 * i]
            | ((uint32_t)(uint8_t)raw[4 * i + 1] << 8)
            | ((uint32_t)(uint8_t)raw[4 * i + 2] << 16)
            | ((uint32_t)(uint8_t)raw[4 * i + 3] << 24);
    }
    const Tileset& ref = *ts;
    m_tilesets[symbol] = std::move(ts);
    return ref;
}

const Layout* Decomp::layout(const std::string& layout_id) const{
    auto it = m_layouts.find(layout_id);
    return it == m_layouts.end() ? nullptr : it->second.get();
}
uint32_t Decomp::metatile_attributes(const Layout& layout, int metatile) const{
    const int NUM_METATILES_IN_PRIMARY = emerald() ? 512 : 640;
    const Tileset* ts;
    size_t index;
    if (metatile < NUM_METATILES_IN_PRIMARY){
        ts = &tileset(layout.primary);
        index = (size_t)metatile;
    }else{
        ts = &tileset(layout.secondary);
        index = (size_t)(metatile - NUM_METATILES_IN_PRIMARY);
    }
    return index < ts->attributes.size() ? ts->attributes[index] : 0;
}

bool Decomp::surfable(int behavior) const{
    auto it = m_tile_flags.find(behavior);
    return it != m_tile_flags.end() && (it->second & 2) != 0;
}
int Decomp::encounter_type(int behavior) const{
    auto it = m_tile_flags.find(behavior);
    int f = it == m_tile_flags.end() ? 0 : it->second;
    if ((f & 1) == 0){
        return 0;       //  ENCOUNTER_NONE
    }
    return (f & 2) ? 2 : 1;     //  water : land
}

std::string Decomp::warp_preview(const std::string& src_map_id, const std::string& dst_map_id) const{
    if (emerald()){
        return "";
    }
    const MapData& src = map(src_map_id);
    const MapData& dst = map(dst_map_id);
    if (src.mapsec == dst.mapsec){
        return "";
    }
    auto it = m_previews.find(dst.mapsec);
    return it == m_previews.end() ? "" : it->second;
}

bool Decomp::connection_target(const MapData& m, int x, int y, const MapData*& out, int& ox, int& oy) const{
    for (const Connection& c : m.connections){
        if (c.direction == NO_DIR){
            continue;
        }
        auto it = m_by_id.find(c.map);
        if (it == m_by_id.end()){
            continue;
        }
        const MapData* other = it->second;
        int nx, ny;
        if (c.direction == UP && y < 0){
            nx = x - c.offset;
            ny = other->height + y;
        }else if (c.direction == DOWN && y >= m.height){
            nx = x - c.offset;
            ny = y - m.height;
        }else if (c.direction == LEFT && x < 0){
            nx = other->width + x;
            ny = y - c.offset;
        }else if (c.direction == RIGHT && x >= m.width){
            nx = x - m.width;
            ny = y - c.offset;
        }else{
            continue;
        }
        if (other->in_bounds(nx, ny)){
            out = other;
            ox = nx;
            oy = ny;
            return true;
        }
    }
    return false;
}



}
}
