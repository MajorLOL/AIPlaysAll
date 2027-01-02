/*  Sinnoh Story Generator: what the decompilation of Diamond holds
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include "Decomp.h"
#include "Decomp_Diamond.h"
#include "Decomp_Platinum.h"
#include "../../FRLGStoryGen/Source/Json.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <sstream>
#include <utility>

namespace PokemonAutomation{
namespace SinnohStoryGen{

using FRLGStoryGen::Json;


Bytes::Bytes(std::string data, std::string name)
    : m_data(std::move(data))
    , m_name(std::move(name))
{}
uint8_t Bytes::u8(size_t at) const{
    if (at >= m_data.size()){
        throw DecompError(m_name + ": read past the end (" + std::to_string(at) + ")");
    }
    return static_cast<uint8_t>(m_data[at]);
}
uint16_t Bytes::u16(size_t at) const{
    return static_cast<uint16_t>(u8(at) | (u8(at + 1) << 8));
}
uint32_t Bytes::u32(size_t at) const{
    return static_cast<uint32_t>(u16(at)) | (static_cast<uint32_t>(u16(at + 2)) << 16);
}
int32_t Bytes::s32(size_t at) const{
    return static_cast<int32_t>(u32(at));
}


const char* dir_name(Dir dir){
    switch (dir){
    case Dir::North: return "north";
    case Dir::South: return "south";
    case Dir::West:  return "west";
    case Dir::East:  return "east";
    }
    return "";
}
Dir opposite(Dir dir){
    switch (dir){
    case Dir::North: return Dir::South;
    case Dir::South: return Dir::North;
    case Dir::West:  return Dir::East;
    case Dir::East:  return Dir::West;
    }
    return Dir::North;
}


int Matrix::header_at(int cell_x, int cell_z) const{
    if (cell_x < 0 || cell_z < 0 || cell_x >= width || cell_z >= height || !has_headers){
        return -1;
    }
    return headers[static_cast<size_t>(cell_z * width + cell_x)];
}
int Matrix::land_at(int cell_x, int cell_z) const{
    if (cell_x < 0 || cell_z < 0 || cell_x >= width || cell_z >= height){
        return -1;
    }
    return lands[static_cast<size_t>(cell_z * width + cell_x)];
}


bool in_triangle(const HeightPlate& plate, int32_t x, int32_t z){
    if (plate.box){
        return
            x >= std::min(plate.x[0], plate.x[1]) && x <= std::max(plate.x[0], plate.x[1]) &&
            z >= std::min(plate.z[0], plate.z[1]) && z <= std::max(plate.z[0], plate.z[1]);
    }
    bool below = false;
    bool above = false;
    for (int i = 0; i < 3; i++){
        int next = (i + 1) % 3;
        int64_t side =
            static_cast<int64_t>(plate.x[next] - plate.x[i]) * (z - plate.z[i]) -
            static_cast<int64_t>(plate.z[next] - plate.z[i]) * (x - plate.x[i]);
        below = below || side < 0;
        above = above || side > 0;
    }
    return !(below && above);
}

//  The triangle whose height is closest, where floors lie above each other.
bool LandData::height_at(int32_t height, int32_t x, int32_t z, int32_t& out) const{
    bool found = false;
    int64_t best = 0;
    for (const HeightPlate& plate : plates){
        if (plate.ny == 0 || !in_triangle(plate, x, z)){
            continue;
        }
        int64_t sum = -(plate.nx * x + plate.nz * z + plate.constant * 4096);
        int64_t y = sum / plate.ny;
        int64_t diff = y > height ? y - height : height - y;
        if (!found || diff < best){
            found = true;
            best = diff;
            out = static_cast<int32_t>(y);
        }
    }
    return found;
}


std::string read_text(const std::string& path, bool must_exist = true){
    std::ifstream file(path, std::ios::binary);
    if (!file){
        if (must_exist){
            throw DecompError("cannot read " + path);
        }
        return "";
    }
    return std::string(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
}

std::vector<std::string> lines_of(const std::string& text){
    std::vector<std::string> ret;
    std::string line;
    std::istringstream stream(text);
    while (std::getline(stream, line)){
        while (!line.empty() && (line.back() == '\r' || line.back() == ' ')){
            line.pop_back();
        }
        ret.emplace_back(line);
    }
    return ret;
}

bool parse_int(const std::string& text, int& out){
    int64_t value;
    if (!FRLGStoryGen::python_int0(text, value)){
        return false;
    }
    out = static_cast<int>(value);
    return true;
}

//  "#define PREFIX_NAME 12" of a header, as names by number.
std::vector<std::string> read_defines(const std::string& path, const std::string& prefix, int limit){
    std::vector<std::string> ret;
    for (const std::string& line : lines_of(read_text(path))){
        std::istringstream stream(line);
        std::string word, name, value;
        stream >> word >> name >> value;
        if (word != "#define" || name.compare(0, prefix.size(), prefix) != 0){
            continue;
        }
        int number;
        if (!parse_int(value, number) || number < 0 || number >= limit){
            continue;
        }
        size_t at = static_cast<size_t>(number);
        if (ret.size() <= at){
            ret.resize(at + 1);
        }
        if (ret[at].empty()){
            ret[at] = name.substr(prefix.size());
        }
    }
    return ret;
}

//  pokeplatinum's generated/*.txt: an enum, one name per line, "= value"
//  where it jumps (a number or an earlier name).
std::vector<std::pair<std::string, int>> read_enum(const std::string& path){
    std::vector<std::pair<std::string, int>> ret;
    std::map<std::string, int> known;
    int next = 0;
    for (const std::string& line : lines_of(read_text(path))){
        if (line.empty()){
            continue;
        }
        size_t equals = line.find(" = ");
        std::string name = line.substr(0, equals);
        if (equals != std::string::npos){
            std::string value = line.substr(equals + 3);
            auto iter = known.find(value);
            int number;
            if (iter != known.end()){
                next = iter->second;
            }else if (parse_int(value, number)){
                next = number;
            }else{
                throw DecompError(path + ": " + line);
            }
        }
        known[name] = next;
        ret.emplace_back(name, next);
        next++;
    }
    return ret;
}

std::vector<std::string> enum_names(const std::string& path, const std::string& prefix, int limit){
    std::vector<std::string> ret;
    for (const auto& item : read_enum(path)){
        if (item.second < 0 || item.second >= limit){
            continue;
        }
        size_t at = static_cast<size_t>(item.second);
        if (ret.size() <= at){
            ret.resize(at + 1);
        }
        if (ret[at].empty()){
            ret[at] = item.first.compare(0, prefix.size(), prefix) == 0 ? item.first.substr(prefix.size()) : item.first;
        }
    }
    return ret;
}

std::string name_or_number(const std::vector<std::string>& names, int id, const char* what){
    if (id >= 0 && static_cast<size_t>(id) < names.size() && !names[static_cast<size_t>(id)].empty()){
        return names[static_cast<size_t>(id)];
    }
    return std::string(what) + "_" + std::to_string(id);
}
std::string Names::item(int id) const{ return name_or_number(items, id, "ITEM"); }
std::string Names::species_name(int id) const{ return name_or_number(species, id, "SPECIES"); }
std::string Names::move(int id) const{ return name_or_number(moves, id, "MOVE"); }
std::string Names::gfx_name(int id) const{ return name_or_number(gfx, id, "GFX"); }
std::string Names::movement(int id) const{ return name_or_number(movements, id, "MOVEMENT"); }
std::string hex(int value){
    char text[16];
    std::snprintf(text, sizeof(text), "0x%X", static_cast<unsigned>(value));
    return text;
}
std::string Names::flag(int id) const{
    auto iter = flags.find(id);
    return iter == flags.end() ? "FLAG_" + hex(id) : iter->second + "(" + hex(id) + ")";
}
std::string Names::var(int id) const{
    auto iter = vars.find(id);
    return iter == vars.end() ? "VAR_" + hex(id) : iter->second + "(" + hex(id) + ")";
}


Decomp::Decomp(std::string diamond, std::string platinum, Edition edition)
    : m_pearl(edition == Edition::Pearl)
    , m_diamond(std::move(diamond))
    , m_platinum(std::move(platinum))
{
    if (m_platinum.empty()){
        throw DecompError("pret/pokeplatinum is needed for the names");
    }
    read_names();
    read_headers();
    if (edition != Edition::Remakes){
        m_diamond_files = std::make_unique<DiamondFiles>(*this, m_pearl);
        m_facts = m_diamond_files.get();
    }
}
Decomp::Decomp(std::string platinum)
    : m_files(std::make_unique<PlatinumFiles>(platinum))
    , m_facts(m_files.get())
    , m_platinum(std::move(platinum))
{
    m_names = m_files->names();
    m_maps = m_files->headers();
    for (const MapHeader& map : m_maps){
        m_map_ids.emplace(map.name, map.id);
    }
}
Decomp::~Decomp() = default;

void Decomp::read_names(){
    const std::string constants = m_diamond + "/include/constants/";
    m_names.species = read_defines(constants + "species.h", "SPECIES_", 600);
    m_names.items = read_defines(constants + "items.h", "ITEM_", 600);
    m_names.moves = read_defines(constants + "moves.h", "MOVE_", 600);
    m_names.trainer_ids = read_defines(constants + "trainers.h", "TRAINER_", 2000);
    m_names.sections = read_defines(constants + "map_sections.h", "MAPSEC_", 1000);
    const std::string generated = m_platinum + "/generated/";
    m_names.gfx = enum_names(generated + "object_events_gfx.txt", "OBJ_EVENT_GFX_", 0x4000);
    m_names.movements = enum_names(generated + "movement_types.txt", "MOVEMENT_TYPE_", 1000);
    for (const auto& item : read_enum(generated + "vars_flags.txt")){
        if (item.first.compare(0, 5, "FLAG_") == 0){
            m_names.flags.emplace(item.second, item.first);
        }else if (item.first.compare(0, 4, "VAR_") == 0){
            m_names.vars[item.second] = item.first;
        }
    }
}


std::string Decomp::revision() const{
    const std::string& folder = m_files ? m_platinum : m_diamond;
    std::string head = read_text(folder + "/.git/HEAD", false);
    if (head.compare(0, 5, "ref: ") == 0){
        std::string name = head.substr(5);
        name.erase(name.find_last_not_of(" \r\n") + 1);
        head = read_text(folder + "/.git/" + name, false);
        if (head.empty()){
            //  A fresh clone keeps its branches in one file.
            for (const std::string& line : lines_of(read_text(folder + "/.git/packed-refs", false))){
                if (line.size() > name.size() + 40 && line.compare(41, name.size(), name) == 0){
                    head = line;
                }
            }
        }
    }
    return head.size() >= 40 ? head.substr(0, 40) : "default branch";
}


enum : int{ SPEAR_PILLAR_OF_DIAMOND = 22 };

//  "NARC_scr_seq_release_narc_0170_bin" -> 170
int narc_number(const std::string& text){
    size_t at = text.find("_narc_");
    if (at == std::string::npos){
        int number;
        if (parse_int(text, number)){
            return number == 0xffff ? -1 : number;
        }
        throw DecompError("no number in " + text);
    }
    return std::stoi(text.substr(at + 6));
}

void Decomp::read_headers(){
    //  The comments of the table spell some names in another way, so the
    //  names come from maps.h, by number.
    std::map<int, std::string> names;
    for (const std::string& line : lines_of(read_text(m_diamond + "/include/constants/maps.h"))){
        std::istringstream stream(line);
        std::string word, name, value;
        stream >> word >> name >> value;
        int number;
        if (word == "#define" && name.compare(0, 4, "MAP_") == 0 && parse_int(value, number)){
            names.emplace(number, name);
        }
    }
    int index = 0;
    for (const std::string& line : lines_of(read_text(m_diamond + "/arm9/src/map_header.c"))){
        size_t comment = line.find("}, // MAP_");
        size_t start = line.find("{ ");
        if (comment == std::string::npos || start == std::string::npos){
            continue;
        }
        std::string body = line.substr(start + 2, comment - start - 2);
        std::vector<std::string> fields;
        int depth = 0;
        std::string field;
        for (char ch : body){
            if (ch == '('){
                depth++;
            }else if (ch == ')'){
                depth--;
            }
            if (ch == ',' && depth == 0){
                fields.emplace_back(field);
                field.clear();
            }else if (ch != ' ' || !field.empty()){
                field += ch;
            }
        }
        while (!field.empty() && field.back() == ' '){
            field.pop_back();
        }
        fields.emplace_back(field);
        if (fields.size() != 19){
            throw DecompError("map header with " + std::to_string(fields.size()) + " fields: " + line);
        }
        MapHeader map;
        std::string name = line.substr(comment + 6);
        map.id = index++;
        auto iter = names.find(map.id);
        if (iter == names.end() || iter->second.compare(0, name.size(), name) != 0){
            throw DecompError("map header out of order: " + name);
        }
        map.name = iter->second.substr(4);
        map.matrix = narc_number(fields[2]);
        if (m_pearl && map.matrix == SPEAR_PILLAR_OF_DIAMOND){
            map.matrix++;       //  MapHeader_GetMatrixId
        }
        map.scripts = narc_number(fields[3]);
        map.init_scripts = narc_number(fields[4]);
        map.messages = narc_number(fields[5]);
        map.music = fields[6];
        std::string encounters = fields[8];
        size_t bracket = encounters.find('(');
        if (bracket != std::string::npos){
            encounters = encounters.substr(bracket + 1, encounters.find(',') - bracket - 1);
        }
        map.encounters = narc_number(encounters);
        map.events = narc_number(fields[9]);
        map.section = fields[10].compare(0, 7, "MAPSEC_") == 0 ? fields[10].substr(7) : fields[10];
        parse_int(fields[13], map.map_type);
        map.bike = fields[15] == "TRUE";
        map.run = fields[16] == "TRUE";
        map.escape_rope = fields[17] == "TRUE";
        map.fly = fields[18] == "TRUE";
        m_map_ids[map.name] = map.id;
        m_maps.emplace_back(std::move(map));
    }
    if (m_maps.empty()){
        throw DecompError("no map headers found");
    }
    //  pret/pokeplatinum has the same maps under the same numbers, with better
    //  names: pokediamond calls Barry's house the player's, and the other way
    //  round.
    m_map_ids.clear();
    for (const auto& item : read_enum(m_platinum + "/generated/map_headers.txt")){
        if (item.second < static_cast<int>(m_maps.size())){
            MapHeader& map = m_maps[static_cast<size_t>(item.second)];
            map.name = item.first.compare(0, 11, "MAP_HEADER_") == 0 ? item.first.substr(11) : item.first;
            m_map_ids.emplace(map.name, map.id);
        }
    }
}

const MapHeader& Decomp::map(int id) const{
    if (id < 0 || static_cast<size_t>(id) >= m_maps.size()){
        throw DecompError("no map " + std::to_string(id));
    }
    return m_maps[static_cast<size_t>(id)];
}
const MapHeader& Decomp::map(const std::string& name) const{
    auto iter = m_map_ids.find(name);
    if (iter == m_map_ids.end()){
        throw DecompError("no map " + name);
    }
    return m_maps[static_cast<size_t>(iter->second)];
}
bool Decomp::has_map(const std::string& name) const{
    return m_map_ids.find(name) != m_map_ids.end();
}


std::string narc_path(const std::string& folder, int id){
    char number[16];
    std::snprintf(number, sizeof(number), "%04d", id);
    return folder + "/narc_" + number + ".bin";
}
Bytes read_bytes(const std::string& path){
    return Bytes(read_text(path), path);
}


const Matrix& Decomp::matrix(int id) const{
    std::unique_ptr<Matrix>& slot = m_matrices[id];
    if (slot){
        return *slot;
    }
    if (m_files){
        slot = std::make_unique<Matrix>(m_files->matrix(id));
        return *slot;
    }
    Bytes data = read_bytes(narc_path(m_diamond + "/files/fielddata/mapmatrix/map_matrix", id));
    auto ret = std::make_unique<Matrix>();
    ret->width = data.u8(0);
    ret->height = data.u8(1);
    ret->has_headers = data.u8(2) != 0;
    bool has_heights = data.u8(3) != 0;
    size_t at = 5 + static_cast<size_t>(data.u8(4));
    size_t cells = static_cast<size_t>(ret->width) * static_cast<size_t>(ret->height);
    if (ret->has_headers){
        for (size_t i = 0; i < cells; i++){
            ret->headers.emplace_back(data.u16(at + i * 2));
        }
        at += cells * 2;
    }
    if (has_heights){
        for (size_t i = 0; i < cells; i++){
            ret->heights.emplace_back(data.u8(at + i));
        }
        at += cells;
    }
    for (size_t i = 0; i < cells; i++){
        int land = data.u16(at + i * 2);
        ret->lands.emplace_back(land == 0xffff ? -1 : land);
    }
    slot = std::move(ret);
    return *slot;
}

const LandData& Decomp::land(int id) const{
    std::unique_ptr<LandData>& slot = m_lands[id];
    if (slot){
        return *slot;
    }
    Bytes data = read_bytes(
        m_files ? m_files->land_path(id) : narc_path(m_diamond + "/files/fielddata/land_data/land_data_release", id)
    );
    auto ret = std::make_unique<LandData>();
    size_t tiles = data.u32(0);
    size_t props = data.u32(4);
    size_t model = data.u32(8);
    size_t heights = data.u32(12);
    if (tiles != 2048){
        throw DecompError(data.name() + ": " + std::to_string(tiles) + " bytes of tiles");
    }
    for (size_t i = 0; i < 1024; i++){
        ret->tiles.emplace_back(data.u16(16 + i * 2));
    }
    if (heights >= 16){
        size_t at = 16 + tiles + props + model;
        if (data.u8(at) != 'B' || data.u8(at + 1) != 'D' || data.u8(at + 2) != 'H' || data.u8(at + 3) != 'C'){
            throw DecompError(data.name() + ": no heights where they should be");
        }
        if (m_files){
            ret->plates = m_files->plates(data, at);
            slot = std::move(ret);
            return *slot;
        }
        //  Pairs of a size and a number: points (x, y, z), normals and
        //  triangles (three points, a normal and the distance).
        size_t points = data.u16(at + 10);
        size_t normals = data.u16(at + 14);
        size_t plates = data.u16(at + 18);
        if (data.u16(at + 8) != 12 || data.u16(at + 12) != 12 || data.u16(at + 16) != 12){
            throw DecompError(data.name() + ": heights of another form");
        }
        size_t points_at = at + 68;
        size_t normals_at = points_at + points * 12;
        size_t plates_at = normals_at + normals * 12;
        for (size_t i = 0; i < plates; i++){
            size_t p = plates_at + i * 12;
            HeightPlate plate;
            for (size_t c = 0; c < 3; c++){
                size_t point = points_at + data.u16(p + c * 2) * size_t(12);
                plate.x[c] = data.s32(point);
                plate.z[c] = data.s32(point + 8);
            }
            size_t normal = normals_at + data.u16(p + 6) * size_t(12);
            plate.nx = data.s32(normal);
            plate.ny = data.s32(normal + 4);
            plate.nz = data.s32(normal + 8);
            plate.constant = data.s32(p + 8);
            ret->plates.emplace_back(plate);
        }
    }
    slot = std::move(ret);
    return *slot;
}

const ZoneEvents& Decomp::events(int id) const{
    std::unique_ptr<ZoneEvents>& slot = m_events[id];
    if (slot){
        return *slot;
    }
    if (m_files){
        slot = std::make_unique<ZoneEvents>(m_files->events(id));
        return *slot;
    }
    Bytes data = read_bytes(narc_path(m_diamond + "/files/fielddata/eventdata/zone_event_release", id));
    auto ret = std::make_unique<ZoneEvents>();
    size_t at = 0;
    uint32_t count = data.u32(at);
    at += 4;
    for (uint32_t i = 0; i < count; i++, at += 20){
        BgEvent event;
        event.script = data.u16(at);
        event.kind = data.u16(at + 2);
        event.x = data.s32(at + 4);
        event.z = data.s32(at + 8);
        event.y = data.s32(at + 12);
        event.facing = data.u16(at + 16);
        ret->signs.emplace_back(event);
    }
    count = data.u32(at);
    at += 4;
    for (uint32_t i = 0; i < count; i++, at += 32){
        ObjectEvent event;
        event.id = data.u16(at);
        event.gfx = data.u16(at + 2);
        event.movement = data.u16(at + 4);
        event.trainer_type = data.u16(at + 6);
        event.flag = data.u16(at + 8);
        event.script = data.u16(at + 10);
        event.facing = data.u16(at + 12);
        event.data0 = data.u16(at + 14);
        event.data1 = data.u16(at + 16);
        event.data2 = data.u16(at + 18);
        event.range_x = data.u16(at + 20);
        event.range_z = data.u16(at + 22);
        event.x = data.u16(at + 24);
        event.z = data.u16(at + 26);
        event.y = data.s32(at + 28);
        if (event.range_x == 0xffff){
            event.range_x = -1;
        }
        if (event.range_z == 0xffff){
            event.range_z = -1;
        }
        ret->objects.emplace_back(event);
    }
    count = data.u32(at);
    at += 4;
    for (uint32_t i = 0; i < count; i++, at += 12){
        WarpEvent event;
        event.x = data.u16(at);
        event.z = data.u16(at + 2);
        event.map = data.u16(at + 4);
        event.warp = data.u16(at + 6);
        ret->warps.emplace_back(event);
    }
    count = data.u32(at);
    at += 4;
    for (uint32_t i = 0; i < count; i++, at += 16){
        CoordEvent event;
        event.script = data.u16(at);
        event.x = data.u16(at + 2);
        event.z = data.u16(at + 4);
        event.width = data.u16(at + 6);
        event.length = data.u16(at + 8);
        event.y = data.u16(at + 10);
        event.value = data.u16(at + 12);
        event.var = data.u16(at + 14);
        ret->triggers.emplace_back(event);
    }
    slot = std::move(ret);
    return *slot;
}

const Bytes& Decomp::script_file(int id) const{
    std::unique_ptr<Bytes>& slot = m_scripts[id];
    if (!slot && m_files){
        slot = std::make_unique<Bytes>(m_files->script_file(id));
    }
    if (!slot){
        slot = std::make_unique<Bytes>(read_bytes(narc_path(m_diamond + "/files/fielddata/script/scr_seq_release", id)));
    }
    return *slot;
}

const InitScripts& Decomp::init_scripts(int id) const{
    std::unique_ptr<InitScripts>& slot = m_inits[id];
    if (slot){
        return *slot;
    }
    const Bytes& data = script_file(id);
    auto ret = std::make_unique<InitScripts>();
    size_t at = 0;
    while (at < data.size() && data.u8(at) != 0){
        int type = data.u8(at);
        if (type == 1){
            uint32_t offset = data.u32(at + 1);
            if (offset != 0){
                size_t table = at + 5 + offset;
                while (table < data.size() && data.u8(table) != 0 && data.u16(table) != 0){
                    FrameScript frame;
                    frame.var = data.u16(table);
                    frame.value = data.u16(table + 2);
                    frame.script = data.u16(table + 4);
                    ret->on_frame.emplace_back(frame);
                    table += 6;
                }
            }
        }else if (type == 2){
            ret->on_transition = data.u16(at + 1);
        }else if (type == 3){
            ret->on_resume = data.u16(at + 1);
        }else if (type == 4){
            ret->on_load = data.u16(at + 1);
        }else{
            throw DecompError(data.name() + ": init script of type " + std::to_string(type));
        }
        at += 5;
    }
    slot = std::move(ret);
    return *slot;
}


std::string xml_text(const std::string& text){
    static const std::pair<const char*, const char*> ENTITIES[] = {
        {"&amp;", "&"}, {"&lt;", "<"}, {"&gt;", ">"}, {"&quot;", "\""}, {"&apos;", "'"},
    };
    std::string ret;
    size_t at = 0;
    while (at < text.size()){
        bool found = false;
        if (text[at] == '&'){
            for (const auto& entity : ENTITIES){
                std::string code = entity.first;
                if (text.compare(at, code.size(), code) == 0){
                    ret += entity.second;
                    at += code.size();
                    found = true;
                    break;
                }
            }
        }
        if (!found){
            ret += text[at];
            at++;
        }
    }
    return ret;
}

const std::vector<std::string>& Decomp::messages(int bank) const{
    std::unique_ptr<std::vector<std::string>>& slot = m_messages[bank];
    if (slot){
        return *slot;
    }
    if (m_files){
        slot = std::make_unique<std::vector<std::string>>(m_files->messages(bank));
        return *slot;
    }
    char number[16];
    std::snprintf(number, sizeof(number), "%04d", bank);
    std::string text = read_text(m_diamond + "/files/msgdata/msg/narc_" + number + ".gmm");
    auto ret = std::make_unique<std::vector<std::string>>();
    size_t at = 0;
    while ((at = text.find("<row ", at)) != std::string::npos){
        size_t end = text.find("</row>", at);
        if (end == std::string::npos){
            end = text.size();
        }
        size_t index_at = text.find("index=\"", at);
        size_t index = static_cast<size_t>(std::stoi(text.substr(index_at + 7)));
        std::string english;
        size_t start = text.find("<language name=\"English\">", at);
        if (start != std::string::npos && start < end){
            start += 25;
            size_t stop = text.find("</language>", start);
            if (stop != std::string::npos && stop < end){
                english = xml_text(text.substr(start, stop - start));
            }
        }
        if (ret->size() <= index){
            ret->resize(index + 1);
        }
        (*ret)[index] = std::move(english);
        at = end;
    }
    slot = std::move(ret);
    return *slot;
}


std::string without(const std::string& text, const std::string& prefix){
    return text.compare(0, prefix.size(), prefix) == 0 ? text.substr(prefix.size()) : text;
}

const std::vector<Trainer>& Decomp::trainers() const{
    if (!m_trainers.empty()){
        return m_trainers;
    }
    if (m_files){
        m_trainers = m_files->trainers();
        return m_trainers;
    }
    Json json = Json::parse(read_text(m_diamond + "/files/poketool/trainer/trdata.json"));
    const Json* list = json.get("trdata");
    if (list == nullptr){
        throw DecompError("trdata.json: no trdata");
    }
    for (const Json& item : list->items()){
        Trainer trainer;
        trainer.id = static_cast<int>(item.get("index")->as_int());
        trainer.name = without(item.get("name")->as_string(), "{TRNAME}");
        trainer.trainer_class = without(item.get("class")->as_string(), "TRAINER_CLASS_");
        trainer.double_battle = item.get("doubleBattle")->as_int() != 0;
        for (const Json& used : item.get("items")->items()){
            trainer.items.emplace_back(without(used.as_string(), "ITEM_"));
        }
        for (const Json& member : item.get("party")->items()){
            TrainerMon mon;
            mon.species = without(member.get("species")->as_string(), "SPECIES_");
            mon.level = static_cast<int>(member.get("level")->as_int());
            mon.difficulty = static_cast<int>(member.get("difficulty")->as_int());
            const Json* held = member.get("item");
            if (held != nullptr && held->is_string()){
                mon.item = without(held->as_string(), "ITEM_");
            }
            const Json* moves = member.get("moves");
            if (moves != nullptr && moves->is_array()){
                for (const Json& move : moves->items()){
                    mon.moves.emplace_back(without(move.as_string(), "MOVE_"));
                }
            }
            trainer.party.emplace_back(std::move(mon));
        }
        if (static_cast<size_t>(trainer.id) != m_trainers.size()){
            throw DecompError("trdata.json: trainers out of order");
        }
        m_trainers.emplace_back(std::move(trainer));
    }
    return m_trainers;
}

const WildEncounters& Decomp::encounters(int id) const{
    std::unique_ptr<WildEncounters>& slot = m_encounters[id];
    if (slot){
        return *slot;
    }
    if (m_files){
        slot = std::make_unique<WildEncounters>(m_files->encounters(id));
        return *slot;
    }
    //  Pearl has a folder of its own, with the same numbers.
    Bytes data = read_bytes(narc_path(m_diamond + "/files/fielddata/encountdata/" + (m_pearl ? "p" : "d") + "_enc_data", id));
    auto ret = std::make_unique<WildEncounters>();
    ret->land_rate = static_cast<int>(data.u32(0));
    for (size_t i = 0; i < 12; i++){
        WildSlot wild;
        wild.min_level = static_cast<int>(data.u32(4 + i * 8));
        wild.max_level = wild.min_level;
        wild.species = m_names.species_name(static_cast<int>(data.u32(8 + i * 8)));
        ret->land.emplace_back(wild);
    }
    for (size_t i = 0; i < 2; i++){
        ret->day.emplace_back(m_names.species_name(static_cast<int>(data.u32(108 + i * 4))));
        ret->night.emplace_back(m_names.species_name(static_cast<int>(data.u32(116 + i * 4))));
    }
    ret->surf_rate = static_cast<int>(data.u32(204));
    for (size_t i = 0; i < 5; i++){
        WildSlot wild;
        wild.max_level = data.u8(208 + i * 8);
        wild.min_level = data.u8(209 + i * 8);
        wild.species = m_names.species_name(static_cast<int>(data.u32(212 + i * 8)));
        ret->surf.emplace_back(wild);
    }
    slot = std::move(ret);
    return *slot;
}


}
}
