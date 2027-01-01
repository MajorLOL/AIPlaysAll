/*  Sinnoh Story Generator: what the decompilation of Platinum holds
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include "Decomp_Platinum.h"
#include "Script.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <sstream>
#include <utility>

namespace PokemonAutomation{
namespace SinnohStoryGen{

using FRLGStoryGen::Json;


static std::string text_of(const std::string& path){
    std::ifstream file(path, std::ios::binary);
    if (!file){
        throw DecompError("cannot read " + path);
    }
    return std::string(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
}
static bool exists(const std::string& path){
    return std::filesystem::exists(path);
}
static std::string lower(std::string text){
    std::transform(text.begin(), text.end(), text.begin(), [](unsigned char ch){ return static_cast<char>(std::tolower(ch)); });
    return text;
}
static std::string upper(std::string text){
    std::transform(text.begin(), text.end(), text.begin(), [](unsigned char ch){ return static_cast<char>(std::toupper(ch)); });
    return text;
}
static std::string cut(const std::string& text, const std::string& prefix){
    return text.compare(0, prefix.size(), prefix) == 0 ? text.substr(prefix.size()) : text;
}
static std::vector<std::string> words_of(const std::string& text){
    std::vector<std::string> ret;
    std::istringstream stream(text);
    std::string word;
    while (stream >> word){
        ret.emplace_back(word);
    }
    return ret;
}
//  The names of a list in generated/, in order.
static std::vector<std::string> names_of(const std::string& path){
    std::vector<std::string> ret;
    std::istringstream stream(text_of(path));
    std::string line;
    while (std::getline(stream, line)){
        const std::vector<std::string> words = words_of(line);
        if (!words.empty()){
            ret.emplace_back(words[0]);
        }
    }
    return ret;
}
//  "OnTransition.h" -> "OnTransition"
static std::string stem_of(const std::string& path){
    const size_t slash = path.rfind('/');
    const std::string name = slash == std::string::npos ? path : path.substr(slash + 1);
    return name.substr(0, name.rfind('.'));
}


PlatinumFiles::PlatinumFiles(std::string root)
    : m_root(std::move(root))
{
    read_constants();
    read_scripts();
}

int PlatinumFiles::constant(const std::string& name) const{
    return static_cast<int>(m_constants.at(name));
}

Json PlatinumFiles::json(const std::string& path) const{
    return Json::parse(text_of(m_root + "/" + path));
}

void PlatinumFiles::read_constants(){
    //  The lists that are one bit per name; the others count up.
    static const std::set<std::string> BITS = {
        "ai_flags", "move_flags", "move_ranges", "player_transitions",
    };
    std::vector<std::string> lists, headers;
    for (const auto& entry : std::filesystem::directory_iterator(m_root + "/generated")){
        if (entry.path().extension() == ".txt"){
            lists.emplace_back(entry.path().generic_string());
        }
    }
    for (const auto& entry : std::filesystem::recursive_directory_iterator(m_root + "/include/constants")){
        if (entry.path().extension() == ".h"){
            headers.emplace_back(entry.path().generic_string());
        }
    }
    std::sort(lists.begin(), lists.end());
    std::sort(headers.begin(), headers.end());
    for (const std::string& path : headers){
        m_constants.read_header(text_of(path));
    }
    for (const std::string& path : lists){
        m_constants.read_list(text_of(path), BITS.count(stem_of(path)) != 0);
    }
    m_constants.set("FALSE", 0);
    m_constants.set("TRUE", 1);
    //  The numbers of the commands: their order in the table.
    int64_t command = 0;
    std::istringstream table(without_comments(text_of(m_root + "/include/data/scripts/scrcmd.h")));
    std::string line;
    while (std::getline(table, line)){
        const size_t at = line.find("ScriptCommand(");
        const size_t comma = line.find(',');
        if (at == 0 && comma != std::string::npos){
            m_constants.set(line.substr(14, comma - 14), command++);
        }
    }
    //  The sounds: their place in the list, by the name of their file.
    const Json sounds = json("res/sound/pl_sound_data.json");
    std::map<std::string, int> times;
    const std::vector<Json>& sequences = sounds.get("seqInfo")->items();
    for (size_t i = 0; i < sequences.size(); i++){
        const Json* file = sequences[i].get("fileName");
        if (file == nullptr){
            continue;
        }
        std::string name = file->as_string();
        std::replace(name.begin(), name.end(), '.', '_');
        const int before = times[name]++;
        m_constants.set(before == 0 ? name : name + "_" + std::to_string(before), static_cast<int64_t>(i));
    }
}

const std::vector<std::string>& PlatinumFiles::entries(const std::string& path) const{
    std::unique_ptr<std::vector<std::string>>& slot = m_entries[path];
    if (slot){
        return *slot;
    }
    slot = std::make_unique<std::vector<std::string>>();
    std::istringstream stream(without_comments(text_of(path)));
    std::string line;
    while (std::getline(stream, line)){
        const std::vector<std::string> words = words_of(line);
        if (words.empty()){
            continue;
        }
        if (words[0] == "ScriptEntryEnd"){
            break;
        }
        if (words[0] == "ScriptEntry" && words.size() == 2){
            slot->emplace_back(words[1]);
        }
    }
    return *slot;
}

void PlatinumFiles::read_scripts(){
    m_assembler.read_macros(text_of(m_root + "/asm/macros/scrcmd.inc"), "scrcmd.inc");
    m_assembler.read_macros(text_of(m_root + "/asm/macros/movement.inc"), "movement.inc");

    for (const std::string& name : names_of(m_root + "/res/field/scripts.order")){
        m_script_ids.emplace(cut(name, "scripts_"), static_cast<int>(m_script_order.size()));
        m_script_order.emplace_back(cut(name, "scripts_"));
    }
    for (const std::string& name : names_of(m_root + "/generated/text_banks.txt")){
        m_banks.emplace_back(lower(cut(name, "TEXT_BANK_")));
    }
    for (const std::string& name : names_of(m_root + "/generated/map_headers.txt")){
        Map add;
        add.stem = lower(cut(name, "MAP_HEADER_"));
        const std::string folder = m_root + "/res/field/maps/" + add.stem;
        if (!exists(folder + "/header.json")){
            continue;   //  "Invalid" and "dynamic", at the end.
        }
        add.scripts = exists(folder + "/scripts.s");
        add.init = exists(folder + "/init.s");
        add.events = exists(folder + "/events.json");
        if (constant(name) != static_cast<int>(m_maps.size())){
            throw DecompError("map headers out of order: " + name);
        }
        m_stems.emplace(add.stem, static_cast<int>(m_maps.size()));
        m_maps.emplace_back(std::move(add));
    }

    //  "Entry(SCRIPT_ID_OFFSET_COMMON_SCRIPTS, scripts_common, TEXT_BANK_COMMON_STRINGS)"
    const std::string table = without_comments(text_of(m_root + "/include/constants/field/script_ranges.h"));
    for (size_t at = 0; (at = table.find("Entry(SCRIPT_ID_", at)) != std::string::npos; at++){
        std::string row = table.substr(at + 6, table.find(')', at) - at - 6);
        std::replace(row.begin(), row.end(), ',', ' ');
        const std::vector<std::string> words = words_of(row);
        if (words.size() != 3){
            throw DecompError("script_ranges.h: " + row);
        }
        const std::string file = cut(words[1], "scripts_");
        ScriptRange range;
        range.first = constant(words[0]);
        range.file = m_script_ids.at(file);
        range.messages = constant(words[2]);
        m_ranges.emplace_back(range);
    }
    std::sort(m_ranges.begin(), m_ranges.end(), [](const ScriptRange& a, const ScriptRange& b){ return a.first > b.first; });
    if (m_ranges.size() < 20){
        throw DecompError("script_ranges.h: no table");
    }

    //  The numbers of the common scripts. Two ranges share the file of the
    //  battles: only the first counts, as in the game's own build.
    std::set<int> known;
    for (const ScriptRange& range : m_ranges){
        if (!known.insert(range.file).second){
            continue;
        }
        const std::string& file = m_script_order[static_cast<size_t>(range.file)];
        const std::vector<std::string>& labels = entries(m_root + "/res/field/scripts/" + file + ".s");
        for (size_t i = 0; i < labels.size(); i++){
            m_common_labels.emplace(labels[i], range.first + static_cast<int>(i));
        }
    }
    for (const auto& item : m_common_labels){
        m_constants.set(item.first, item.second);
    }

    m_groups = json("res/field/maps/groups.json");
    for (const Json& group : m_groups.items()){
        m_group_ids.emplace(group.get("id")->as_string(), static_cast<int>(m_group_ids.size()));
    }

    //  "[TRAINER_CLASS_YOUNGSTER] = 4,"
    std::istringstream prizes(without_comments(text_of(m_root + "/include/data/trainer_class_prize_mul.h")));
    std::string line;
    while (std::getline(prizes, line)){
        std::replace_if(line.begin(), line.end(), [](char ch){ return ch == '[' || ch == ']' || ch == '=' || ch == ','; }, ' ');
        const std::vector<std::string> words = words_of(line);
        if (words.size() == 2 && words[0].compare(0, 14, "TRAINER_CLASS_") == 0){
            m_prizes.emplace(words[0].substr(14), std::stoi(words[1]));
        }
    }

    //  "{ ITEM_POKE_BALL, 0x1 },"
    const std::string shops = without_comments(text_of(m_root + "/include/data/mart_items.h"));
    size_t row_at = shops.find("PokeMartCommonItems[]");
    const size_t shop_end = shops.find("};", row_at);
    while (row_at != std::string::npos && (row_at = shops.find("{ ITEM_", row_at)) < shop_end){
        std::string row = shops.substr(row_at + 1, shops.find('}', row_at) - row_at - 1);
        std::replace(row.begin(), row.end(), ',', ' ');
        const std::vector<std::string> words = words_of(row);
        m_shop.emplace_back(constant(words.at(0)), std::stoi(words.at(1), nullptr, 0));
        row_at++;
    }
    if (m_shop.empty()){
        throw DecompError("mart_items.h: no shop");
    }
    //  "[MART_SPECIALTIES_ID_JUBILIFE] = JubilifeMartSpecialties," and each of
    //  those is a list of "ITEM_AIR_MAIL,".
    for (size_t at = 0; (at = shops.find("[MART_SPECIALTIES_ID_", at)) != std::string::npos; at++){
        std::string row = shops.substr(at + 1, shops.find_first_of(",}", at) - at - 1);
        std::replace_if(row.begin(), row.end(), [](char ch){ return ch == ']' || ch == '='; }, ' ');
        const std::vector<std::string> words = words_of(row);
        const size_t list = shops.find(words.at(1) + "[]");
        if (list == std::string::npos){
            throw DecompError("mart_items.h: no " + words.at(1));
        }
        const size_t open = shops.find('{', list);
        std::string stock = shops.substr(open + 1, shops.find('}', open) - open - 1);
        std::replace(stock.begin(), stock.end(), ',', ' ');
        std::vector<int>& items = m_special_shops[constant(words.at(0))];
        for (const std::string& item : words_of(stock)){
            if (item != "SHOP_ITEM_END"){
                items.emplace_back(constant(item));
            }
        }
    }

    const int first = constant("HIDDEN_ITEM_FLAGS_START");
    const std::string hidden = text_of(m_root + "/include/data/field/hidden_items.h");
    for (size_t at = 0; (at = hidden.find("\n    HIDDEN_ITEM_ENTRY(ITEM_", at)) != std::string::npos; at++){
        const size_t open = hidden.find('(', at);
        std::string row = hidden.substr(open + 1, hidden.find(')', open) - open - 1);
        std::replace(row.begin(), row.end(), ',', ' ');
        const std::vector<std::string> words = words_of(row);
        if (words.size() != 4){
            throw DecompError("hidden_items.h: " + row);
        }
        HiddenItem add;
        add.item = constant(words[0]);
        add.count = std::stoi(words[1]);
        //  The game takes the first row with the number.
        m_hidden_items.emplace(constant(words[3]) - first, add);
    }
}


const std::vector<int>& PlatinumFiles::special_shop(int number) const{
    const auto found = m_special_shops.find(number);
    if (found == m_special_shops.end()){
        throw DecompError("no shop " + std::to_string(number));
    }
    return found->second;
}
int PlatinumFiles::prize_factor(const std::string& trainer_class) const{
    auto found = m_prizes.find(trainer_class);
    if (found == m_prizes.end()){
        throw DecompError("no prize money for " + trainer_class);
    }
    return found->second;
}
std::vector<int> PlatinumFiles::shop(int badges) const{
    //  As the game's own table counts them (scrcmd_shop.c).
    static const int STAGES[] = {1, 2, 2, 3, 3, 4, 4, 5, 6};
    std::vector<int> ret;
    for (const std::pair<int, int>& item : m_shop){
        if (STAGES[std::clamp(badges, 0, 8)] >= item.second){
            ret.emplace_back(item.first);
        }
    }
    return ret;
}
Json PlatinumFiles::item_data(int item) const{
    for (const std::string& name : names_of(m_root + "/generated/items.txt")){
        if (constant(name) == item){
            return json("res/items/data/" + lower(cut(name, "ITEM_")) + ".json");
        }
    }
    throw DecompError("no item " + std::to_string(item));
}
const DistortionWorld& PlatinumFiles::distortion() const{
    if (!m_distortion){
        m_distortion = std::make_unique<DistortionWorld>(m_root, m_constants);
    }
    return *m_distortion;
}

int PlatinumFiles::price(int item) const{
    return static_cast<int>(item_data(item).get("price")->as_int());
}


const PlatinumFiles::Map& PlatinumFiles::map(int id) const{
    return m_maps.at(static_cast<size_t>(id));
}

std::vector<MapHeader> PlatinumFiles::headers() const{
    std::vector<MapHeader> ret;
    for (const Map& map : m_maps){
        const Json header = json("res/field/maps/" + map.stem + "/header.json");
        auto text = [&](const char* key){ return header.get(key)->as_string(); };
        auto yes = [&](const char* key){ return header.get(key)->as_bool(); };
        MapHeader add;
        add.id = static_cast<int>(ret.size());
        add.name = upper(map.stem);
        add.matrix = m_group_ids.at(text("mapGroup"));
        add.scripts = m_script_ids.at(map.scripts ? map.stem : "everywhere");
        add.init_scripts = m_script_ids.at(map.init ? "init_" + map.stem : "init_everywhere");
        add.messages = constant(text("textBank"));
        const Json* no_wild = header.get("overrideNoEncounters");
        const bool wild = exists(m_root + "/res/field/maps/" + map.stem + "/encounters.json") && !(no_wild != nullptr && no_wild->as_bool());
        add.encounters = wild ? add.id : -1;
        add.events = map.events ? add.id : 0;
        add.section = cut(text("locationName"), "LocationNames_Text_");
        add.music = text("musicDay");
        add.map_type = constant(text("mapType"));
        add.bike = yes("isBikeAllowed");
        add.run = yes("isRunningAllowed");
        add.escape_rope = yes("isEscapeRopeAllowed");
        add.fly = yes("isFlyAllowed");
        add.ranges = &m_ranges;
        ret.emplace_back(std::move(add));
    }
    return ret;
}

Names PlatinumFiles::names() const{
    auto list = [&](const char* file, const std::string& prefix, int64_t limit){
        std::vector<std::string> ret;
        for (const std::string& name : names_of(m_root + "/generated/" + file)){
            const int64_t at = m_constants.at(name);
            if (at < 0 || at >= limit){
                continue;
            }
            if (ret.size() <= static_cast<size_t>(at)){
                ret.resize(static_cast<size_t>(at) + 1);
            }
            if (ret[static_cast<size_t>(at)].empty()){
                ret[static_cast<size_t>(at)] = cut(name, prefix);
            }
        }
        return ret;
    };
    Names ret;
    ret.species = list("species.txt", "SPECIES_", 600);
    ret.items = list("items.txt", "ITEM_", 600);
    ret.moves = list("moves.txt", "MOVE_", 600);
    ret.trainer_ids = list("trainers.txt", "TRAINER_", 2000);
    ret.gfx = list("object_events_gfx.txt", "OBJ_EVENT_GFX_", 0x4000);
    ret.movements = list("movement_types.txt", "MOVEMENT_TYPE_", 1000);
    for (const std::string& name : names_of(m_root + "/generated/vars_flags.txt")){
        const int number = constant(name);
        if (name.compare(0, 5, "FLAG_") == 0){
            ret.flags.emplace(number, name);
        }else if (name.compare(0, 4, "VAR_") == 0){
            ret.vars[number] = name;
        }
    }
    return ret;
}

Matrix PlatinumFiles::matrix(int id) const{
    const Json& group = m_groups.items().at(static_cast<size_t>(id));
    auto grid = [&](const char* key, size_t& width, size_t& height, bool names){
        std::vector<int> ret;
        const Json* rows = group.get(key);
        if (rows == nullptr || !rows->is_array()){
            return ret;
        }
        for (const Json& row : rows->items()){
            if (row.items().empty()){
                continue;
            }
            if (width != 0 && row.items().size() != width){
                throw DecompError("groups.json: a row of another width in group " + std::to_string(id));
            }
            width = row.items().size();
            for (const Json& cell : row.items()){
                if (!names){
                    ret.emplace_back(static_cast<int>(cell.as_int()));
                }else if (cell.as_string() == "MAP_NONE"){
                    ret.emplace_back(-1);
                }else{
                    ret.emplace_back(constant(cell.as_string()));
                }
            }
        }
        if (width != 0 && !ret.empty()){
            height = ret.size() / width;
        }
        return ret;
    };
    Matrix ret;
    size_t width = 0;
    size_t height = 0;
    ret.lands = grid("maps", width, height, true);
    ret.width = static_cast<int>(width);
    ret.height = static_cast<int>(height);
    ret.headers = grid("headers", width, height, true);
    ret.has_headers = !ret.headers.empty();
    ret.heights = grid("altitudes", width, height, false);
    if (ret.lands.empty() || (ret.has_headers && ret.headers.size() != ret.lands.size())){
        throw DecompError("groups.json: group " + std::to_string(id) + " does not fit");
    }
    return ret;
}

std::string PlatinumFiles::land_path(int id) const{
    char number[16];
    std::snprintf(number, sizeof(number), "%03d", id);
    return m_root + "/res/field/mapmodels/data/map_data_" + number + ".bin";
}


std::vector<HeightPlate> PlatinumFiles::plates(const Bytes& data, size_t at) const{
    std::vector<HeightPlate> ret;
    const size_t points = data.u16(at + 4);
    const size_t normals = data.u16(at + 6);
    const size_t constants = data.u16(at + 8);
    const size_t count = data.u16(at + 10);
    const size_t points_at = at + 16;
    const size_t normals_at = points_at + points * 8;
    const size_t constants_at = normals_at + normals * 12;
    const size_t plates_at = constants_at + constants * 4;
    for (size_t i = 0; i < count; i++){
        const size_t row = plates_at + i * 8;
        HeightPlate plate;
        plate.box = true;
        for (size_t c = 0; c < 2; c++){
            const size_t point = points_at + data.u16(row + c * 2) * size_t(8);
            plate.x[c] = data.s32(point);
            plate.z[c] = data.s32(point + 4);
        }
        plate.x[2] = plate.x[1];
        plate.z[2] = plate.z[1];
        const size_t normal = normals_at + data.u16(row + 4) * size_t(12);
        plate.nx = data.s32(normal);
        plate.ny = data.s32(normal + 4);
        plate.nz = data.s32(normal + 8);
        plate.constant = data.s32(constants_at + data.u16(row + 6) * size_t(4));
        ret.emplace_back(plate);
    }
    return ret;
}


int PlatinumFiles::number(const Json& value, const Constants* more) const{
    if (value.is_int()){
        return static_cast<int>(value.as_int());
    }
    const std::string& name = value.as_string();
    if (!name.empty() && (std::isdigit(static_cast<unsigned char>(name[0])) != 0 || name[0] == '-')){
        return std::stoi(name, nullptr, 0);
    }
    int64_t ret;
    if (more != nullptr && more->get(name, ret)){
        return static_cast<int>(ret);
    }
    return constant(name);
}

//  LOCALID_... and WARP_... of a map: their place in its lists.
const Constants& PlatinumFiles::locals(const std::string& stem) const{
    std::unique_ptr<Constants>& slot = m_locals[stem];
    if (slot){
        return *slot;
    }
    slot = std::make_unique<Constants>();
    const Json events = json("res/field/maps/" + stem + "/events.json");
    for (const char* list : {"object_events", "warp_events"}){
        const Json* items = events.get(list);
        if (items == nullptr){
            continue;
        }
        int index = 0;
        for (const Json& item : items->items()){
            const Json* id = item.get("id");
            if (id != nullptr && id->is_string()){
                slot->set(id->as_string(), index);
            }
            index++;
        }
    }
    return *slot;
}

const Constants& PlatinumFiles::text_ids(const std::string& stem) const{
    std::unique_ptr<Constants>& slot = m_text_ids[stem];
    if (slot){
        return *slot;
    }
    slot = std::make_unique<Constants>();
    const Json texts = json("res/text/" + stem + ".json");
    int index = 0;
    for (const Json& item : texts.get("messages")->items()){
        slot->set(item.get("id")->as_string(), index);
        index++;
    }
    return *slot;
}

int PlatinumFiles::label_script(const Map& map, const std::string& label) const{
    if (map.scripts){
        const std::vector<std::string>& own = entries(m_root + "/res/field/maps/" + map.stem + "/scripts.s");
        auto found = std::find(own.begin(), own.end(), label);
        if (found != own.end()){
            return static_cast<int>(found - own.begin()) + 1;
        }
    }
    auto common = m_common_labels.find(label);
    if (common == m_common_labels.end()){
        throw DecompError(map.stem + ": no script " + label);
    }
    return common->second;
}

std::string PlatinumFiles::script_label(int id, int script) const{
    if (!map(id).scripts || script < 1){
        return "";
    }
    const std::vector<std::string>& own = entries(m_root + "/res/field/maps/" + map(id).stem + "/scripts.s");
    return static_cast<size_t>(script) <= own.size() ? own[static_cast<size_t>(script) - 1] : "";
}

std::string PlatinumFiles::object_label(int id, int object) const{
    if (!map(id).events){
        return "";
    }
    const Json events = json("res/field/maps/" + map(id).stem + "/events.json");
    const std::vector<Json>& items = events.get("object_events")->items();
    if (object < 0 || static_cast<size_t>(object) >= items.size()){
        return "";
    }
    const Json* name = items[static_cast<size_t>(object)].get("id");
    return name != nullptr && name->is_string() ? name->as_string() : "";
}

ZoneEvents PlatinumFiles::events(int id) const{
    static const std::map<std::string, int> DIRS = {
        {"DIR_NORTH", 0}, {"DIR_SOUTH", 1}, {"DIR_WEST", 2}, {"DIR_EAST", 3},
    };
    const Map& here = map(id);
    ZoneEvents ret;
    if (!here.events){
        return ret;
    }
    const Json json_events = json("res/field/maps/" + here.stem + "/events.json");
    auto script_of = [&](const Json* value, const Map& of){
        if (value == nullptr || value->is_null()){
            return 0;
        }
        if (value->is_int()){
            return static_cast<int>(value->as_int());
        }
        return label_script(of, value->as_string());
    };
    auto field = [](const Json& item, const char* key) -> const Json&{
        const Json* ret_value = item.get(key);
        if (ret_value == nullptr){
            throw DecompError(std::string("events.json: no ") + key);
        }
        return *ret_value;
    };

    if (const Json* list = json_events.get("bg_events")){
        for (const Json& item : list->items()){
            BgEvent event;
            event.x = number(field(item, "x"));
            event.z = number(field(item, "z"));
            event.y = number(field(item, "y"));
            event.facing = number(field(item, "player_facing_dir"));
            if (const Json* hidden = item.get("hidden_item")){
                event.kind = constant("BG_EVENT_TYPE_HIDDEN_ITEM");
                event.script = constant("SCRIPT_ID_OFFSET_HIDDEN_ITEMS") + number(*hidden) - constant("HIDDEN_ITEM_FLAGS_START");
            }else{
                event.kind = number(field(item, "type"));
                event.script = script_of(item.get("script"), here);
            }
            ret.signs.emplace_back(event);
        }
    }

    if (const Json* list = json_events.get("object_events")){
        int index = 0;
        for (const Json& item : list->items()){
            const Json* clone = item.get("clone");
            ObjectEvent event;
            event.id = index++;
            event.x = number(field(item, "x"));
            event.z = number(field(item, "z"));
            event.y = number(field(item, "y")) * 65536;
            event.gfx = number(field(item, "graphics_id"));
            if (clone != nullptr){
                //  Someone of the next map, for the view only.
                event.script = 0xffff;
                event.flag = number(field(*clone, "map"));
                ret.objects.emplace_back(event);
                continue;
            }
            event.movement = number(field(item, "movement_type"));
            event.trainer_type = number(field(item, "trainer_type"));
            event.flag = number(field(item, "hidden_flag"));
            event.facing = DIRS.at(field(item, "initial_dir").as_string());
            event.range_x = number(field(item, "movement_range_x"));
            event.range_z = number(field(item, "movement_range_z"));
            int data[3] = {0, 0, 0};
            if (const Json* values = item.get("data")){
                for (size_t i = 0; i < values->items().size() && i < 3; i++){
                    data[i] = number(values->items()[i]);
                }
            }
            if (const Json* trainer = item.get("trainer")){
                const bool second = trainer->get("depends_on") != nullptr;
                event.script = number(field(*trainer, "id")) - 1 + constant(second ? "SCRIPT_ID_OFFSET_DOUBLE_BATTLES" : "SCRIPT_ID_OFFSET_SINGLE_BATTLES");
                data[0] = number(field(*trainer, "sight_range"));
                if (const Json* interval = trainer->get("interval_steps")){
                    data[1] = number(*interval);
                }
            }else if (const Json* tree = item.get("berry_tree")){
                event.script = constant("SCRIPT_ID_OFFSET_BERRY_TREE_INTERACTIONS");
                data[0] = tree->is_int() || tree->is_string() ? number(*tree) : 0;
            }else{
                event.script = script_of(item.get("script"), here);
            }
            event.data0 = data[0];
            event.data1 = data[1];
            event.data2 = data[2];
            ret.objects.emplace_back(event);
        }
    }

    if (const Json* list = json_events.get("warp_events")){
        for (const Json& item : list->items()){
            WarpEvent event;
            event.x = number(field(item, "x"));
            event.z = number(field(item, "z"));
            event.map = number(field(item, "dest_header_id"));
            if (event.map == constant("MAP_HEADER_DYNAMIC")){
                //  Back to where the player came from.
                event.warp = 0x100;
                ret.warps.emplace_back(event);
                continue;
            }
            const Json& target = field(item, "dest_warp_id");
            if (target.is_int()){
                event.warp = static_cast<int>(target.as_int());
            }else if (static_cast<size_t>(event.map) < m_maps.size() && map(event.map).events){
                event.warp = number(target, &locals(map(event.map).stem));
            }else{
                event.warp = constant(target.as_string());
            }
            ret.warps.emplace_back(event);
        }
    }

    if (const Json* list = json_events.get("coord_events")){
        for (const Json& item : list->items()){
            CoordEvent event;
            event.script = script_of(item.get("script"), here);
            event.x = number(field(item, "x"));
            event.z = number(field(item, "z"));
            event.width = number(field(item, "width"));
            event.length = number(field(item, "length"));
            event.y = number(field(item, "y"));
            event.value = number(field(item, "value"));
            event.var = number(field(item, "var"));
            ret.triggers.emplace_back(event);
        }
    }
    return ret;
}


//  The constants of the headers that the build makes for one map or text.
Constants PlatinumFiles::includes(const std::string& text, const std::string& name) const{
    Constants ret;
    auto add = [&](const Constants& more){
        for (const auto& item : more.numbers()){
            int64_t before;
            if (ret.get(item.first, before) && before != item.second){
                throw DecompError(name + ": two values for " + item.first);
            }
            ret.set(item.first, item.second);
        }
    };
    std::istringstream stream(text);
    std::string line;
    while (std::getline(stream, line)){
        const std::vector<std::string> words = words_of(line);
        if (words.size() != 2 || words[0] != "#include"){
            continue;
        }
        const std::string path = words[1].substr(1, words[1].size() - 2);
        if (path.compare(0, 14, "res/text/bank/") == 0){
            add(text_ids(stem_of(path)));
        }else if (path.compare(0, 22, "res/field/maps/locals/") == 0){
            add(locals(stem_of(path)));
        }
    }
    return ret;
}

std::string PlatinumFiles::script_path(int id) const{
    const std::string& name = m_script_order.at(static_cast<size_t>(id));
    if (name.compare(0, 5, "init_") == 0 && m_stems.count(name.substr(5)) != 0){
        return m_root + "/res/field/maps/" + name.substr(5) + "/init.s";
    }
    if (m_stems.count(name) != 0){
        return m_root + "/res/field/maps/" + name + "/scripts.s";
    }
    return m_root + "/res/field/scripts/" + name + ".s";
}
bool PlatinumFiles::has_script_file(int id) const{
    return exists(script_path(id));
}

Assembler::Result PlatinumFiles::assemble(int id) const{
    const std::string& name = m_script_order.at(static_cast<size_t>(id));
    const std::string text = text_of(script_path(id));
    const Constants own = includes(text, name);

    std::string body;
    std::istringstream stream(text);
    std::string line;
    while (std::getline(stream, line)){
        const std::vector<std::string> words = words_of(line);
        if (words.size() >= 2 && words[0] == "#include"){
            //  Two tables that the build makes.
            if (words[1] == "\"res/trainers/trainer_scripts.h\""){
                const size_t trainers = static_cast<size_t>(constant("MAX_TRAINERS"));
                for (size_t i = 0; i < trainers; i++){
                    body += "ScriptEntry Battles_Trainer\n";
                }
                body += "ScriptEntry Battles_ApproachingTrainer\nScriptEntryEnd\n";
            }else if (words[1] == "\"res/items/hidden_item_scripts.h\""){
                for (int i = 0; i <= m_hidden_items.rbegin()->first; i++){
                    body += "ScriptEntry HiddenItems_Item\n";
                }
                body += "ScriptEntryEnd\n";
            }else{
                body += "\n";
            }
        }else if (words.size() == 2 && words[0] == "#define" && words[1].compare(0, 13, "POKEPLATINUM_") == 0){
            body += "\n";
        }else{
            body += line + "\n";
        }
    }
    return m_assembler.assemble(body, name, {&own, &m_constants});
}
Bytes PlatinumFiles::script_file(int id) const{
    Bytes ret(assemble(id).data, m_script_order.at(static_cast<size_t>(id)));
    ret.set_platinum();
    return ret;
}
std::set<size_t> PlatinumFiles::command_starts(int id) const{
    return assemble(id).commands;
}


std::vector<std::string> PlatinumFiles::messages(int bank) const{
    std::vector<std::string> ret;
    const Json texts = json("res/text/" + m_banks.at(static_cast<size_t>(bank)) + ".json");
    for (const Json& item : texts.get("messages")->items()){
        std::string text;
        const Json* english = item.get("en_US");
        if (english != nullptr && english->is_string()){
            text = english->as_string();
        }else if (english != nullptr && english->is_array()){
            for (const Json& part : english->items()){
                text += part.as_string();
            }
        }
        //  As in Diamond's files: a backslash and a letter.
        std::string line;
        for (char ch : text){
            line += ch == '\n' ? "\\n" : ch == '\r' ? "\\r" : ch == '\f' ? "\\f" : std::string(1, ch);
        }
        ret.emplace_back(std::move(line));
    }
    return ret;
}

std::vector<Trainer> PlatinumFiles::trainers() const{
    std::vector<Trainer> ret;
    for (const std::string& name : names_of(m_root + "/generated/trainers.txt")){
        if (name == "MAX_TRAINERS"){
            break;
        }
        const Json data = json("res/trainers/data/" + lower(cut(name, "TRAINER_")) + ".json");
        Trainer add;
        add.id = static_cast<int>(ret.size());
        add.name = data.get("name")->as_string();
        add.trainer_class = cut(data.get("class")->as_string(), "TRAINER_CLASS_");
        const Json* twice = data.get("double_battle");
        add.double_battle = twice != nullptr && twice->as_bool();
        if (const Json* items = data.get("items")){
            for (const Json& item : items->items()){
                add.items.emplace_back(cut(item.as_string(), "ITEM_"));
            }
        }
        if (const Json* party = data.get("party")){
            for (const Json& member : party->items()){
                TrainerMon mon;
                mon.species = cut(member.get("species")->as_string(), "SPECIES_");
                mon.level = static_cast<int>(member.get("level")->as_int());
                const Json* scale = member.get("iv_scale");
                mon.difficulty = scale != nullptr && scale->is_int() ? static_cast<int>(scale->as_int()) : 0;
                const Json* held = member.get("item");
                if (held != nullptr && held->is_string()){
                    mon.item = cut(held->as_string(), "ITEM_");
                }
                const Json* moves = member.get("moves");
                if (moves != nullptr && moves->is_array()){
                    for (const Json& move : moves->items()){
                        mon.moves.emplace_back(cut(move.as_string(), "MOVE_"));
                    }
                }
                add.party.emplace_back(std::move(mon));
            }
        }
        ret.emplace_back(std::move(add));
    }
    return ret;
}

WildEncounters PlatinumFiles::encounters(int id) const{
    const Json data = json("res/field/maps/" + map(id).stem + "/encounters.json");
    WildEncounters ret;
    ret.land_rate = static_cast<int>(data.get("land_rate")->as_int());
    for (const Json& item : data.get("land_encounters")->items()){
        WildSlot wild;
        wild.species = cut(item.get("species")->as_string(), "SPECIES_");
        wild.min_level = wild.max_level = static_cast<int>(item.get("level")->as_int());
        ret.land.emplace_back(wild);
    }
    ret.surf_rate = static_cast<int>(data.get("surf_rate")->as_int());
    for (const Json& item : data.get("surf_encounters")->items()){
        WildSlot wild;
        wild.species = cut(item.get("species")->as_string(), "SPECIES_");
        wild.min_level = static_cast<int>(item.get("level_min")->as_int());
        wild.max_level = static_cast<int>(item.get("level_max")->as_int());
        ret.surf.emplace_back(wild);
    }
    return ret;
}


PlatinumFiles::Wild PlatinumFiles::wild(int id, const std::string& species) const{
    static const int CHANCES[] = {20, 20, 10, 10, 10, 10, 5, 5, 4, 4, 1, 1};
    const Json data = json("res/field/maps/" + map(id).stem + "/encounters.json");
    Wild ret;
    const std::vector<Json>& slots = data.get("land_encounters")->items();
    for (size_t i = 0; i < slots.size() && i < 12; i++){
        const std::string wanted = "SPECIES_" + species;
        if (slots[i].get("species")->as_string() != wanted){
            continue;
        }
        if (i == 2 || i == 3){
            //  Others may come by day and by night.
            if (data.get("day")->items().at(i - 2).as_string() != wanted || data.get("night")->items().at(i - 2).as_string() != wanted){
                continue;
            }
        }
        const int level = static_cast<int>(slots[i].get("level")->as_int());
        ret.low = ret.chance == 0 ? level : std::min(ret.low, level);
        ret.high = std::max(ret.high, level);
        ret.chance += CHANCES[i];
    }
    return ret;
}

bool PlatinumFiles::can_learn(const std::string& species, const std::string& machine) const{
    const Json data = json("res/pokemon/" + lower(species) + "/data.json");
    for (const Json& item : data.get("learnset")->get("by_tm")->items()){
        if (item.as_string() == machine){
            return true;
        }
    }
    return false;
}

int PlatinumFiles::move_of(int item) const{
    const Json data = item_data(item);
    const Json* move = data.get("teachesMove");
    if (move == nullptr){
        throw DecompError("item " + std::to_string(item) + " teaches no move");
    }
    return constant(move->as_string());
}

std::string PlatinumFiles::grown(std::string species, int level) const{
    for (;;){
        const Json data = json("res/pokemon/" + lower(species) + "/data.json");
        const Json* ways = data.get("evolutions");
        std::string next;
        for (const Json& way : ways == nullptr ? std::vector<Json>() : ways->items()){
            const std::vector<Json>& parts = way.items();
            if (parts.at(0).as_string() == "EVO_LEVEL" && parts.at(1).as_int() <= level){
                next = cut(parts.at(2).as_string(), "SPECIES_");
            }
        }
        if (next.empty()){
            return species;
        }
        species = next;
    }
}

bool PlatinumFiles::is_used_up(int item) const{
    auto found = m_used_up.find(item);
    if (found == m_used_up.end()){
        const std::string pocket = item_data(item).get("fieldPocket")->as_string();
        found = m_used_up.emplace(item, pocket != "POCKET_KEY_ITEMS" && pocket != "POCKET_TMHMS").first;
    }
    return found->second;
}


size_t check_platinum_scripts(std::ostream& out, const Decomp& decomp){
    const PlatinumFiles& files = *decomp.platinum();
    size_t commands = 0;
    size_t read = 0;
    size_t failed = 0;
    size_t scripts = 0;
    for (int id = 0; id < files.script_files(); id++){
        const std::string& name = files.script_file_name(id);
        if (!files.has_script_file(id)){
            //  Throws below when a map uses it all the same.
            out << name << ": no file, not used\n";
            continue;
        }
        try{
            const Bytes& file = decomp.script_file(id);
            if (name.compare(0, 5, "init_") == 0 && name != "init_new_game"){
                decomp.init_scripts(id);
                continue;
            }
            const std::set<size_t> starts = files.command_starts(id);
            commands += starts.size();
            const std::vector<size_t> entries = script_entries(file);
            scripts += entries.size();
            for (const Instruction& instruction : reachable(file, entries)){
                read++;
                if (starts.count(instruction.at) == 0){
                    throw DecompError(name + ": the reader is out of step at " + std::to_string(instruction.at));
                }
            }
        }catch (const std::exception& e){
            failed++;
            out << e.what() << "\n";
        }
    }
    size_t people = 0;
    for (const MapHeader& map : decomp.maps()){
        try{
            decomp.script_file(map.scripts);
            decomp.init_scripts(map.init_scripts);
            people += decomp.events(map.events).objects.size();
            for (int land : decomp.matrix(map.matrix).lands){
                if (land >= 0){
                    decomp.land(land);
                }
            }
            decomp.messages(map.messages);
            if (map.encounters >= 0){
                decomp.encounters(map.encounters);
            }
        }catch (const std::exception& e){
            failed++;
            out << map.name << ": " << e.what() << "\n";
        }
    }
    out << files.script_files() << " script files with " << scripts << " scripts and " << commands << " commands, " << read
        << " of them can be reached; " << decomp.maps().size() << " maps with " << people << " people and things; "
        << decomp.trainers().size() << " trainers; " << failed << " that do not parse\n";
    if (failed != 0){
        throw DecompError("files that do not parse");
    }
    return commands;
}


}
}
