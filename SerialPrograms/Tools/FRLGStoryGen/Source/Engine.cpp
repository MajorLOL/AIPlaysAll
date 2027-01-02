/*  FRLG Story Generator: route engine
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <limits>
#include <queue>
#include <regex>
#include <sstream>
#include "Engine.h"

namespace PokemonAutomation{
namespace FRLGStoryGen{


namespace{

//  Emerald: the double-battle scripts of the last GameData made (rse_engine.py
//  patches WorldState.objects the same way, for the whole run).
const std::set<std::string>* g_double_scripts = nullptr;

bool is_word(char c){
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_';
}
bool is_space(char c){
    return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f' || c == '\v';
}
std::string strip(const std::string& s){
    size_t b = 0;
    size_t e = s.size();
    while (b < e && is_space(s[b])){
        b++;
    }
    while (e > b && is_space(s[e - 1])){
        e--;
    }
    return s.substr(b, e - b);
}
std::string rstrip(const std::string& s){
    size_t e = s.size();
    while (e > 0 && is_space(s[e - 1])){
        e--;
    }
    return s.substr(0, e);
}
std::string before_at(const std::string& s){
    size_t p = s.find('@');
    return p == std::string::npos ? s : s.substr(0, p);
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
bool contains(const std::string& s, const char* part){
    return s.find(part) != std::string::npos;
}
bool ends_with(const std::string& s, const std::string& end){
    return s.size() >= end.size() && s.compare(s.size() - end.size(), end.size(), end) == 0;
}
bool starts_with(const std::string& s, const std::string& start){
    return s.compare(0, start.size(), start) == 0;
}
std::string json_str(const Json& obj, const char* key, const std::string& fallback){
    const Json* v = obj.get(key);
    if (v == nullptr){
        return fallback;
    }
    if (v->is_string()){
        return v->as_string();
    }
    if (v->is_null()){
        return "None";
    }
    return v->dump();
}
bool in_vec(const std::vector<int>& v, int x){
    return std::find(v.begin(), v.end(), x) != v.end();
}

}


//  ----------------------------------------------------------------- game data
GameData::GameData(const Decomp& decomp)
    : d(decomp)
{
    const std::string& root = decomp.root();
    g_double_scripts = nullptr;
    if (decomp.emerald()){
        //  The object scripts that start a double battle (trainerbattle_double):
        //  part 1 (one Pokemon) walks past them (src/trainer_see.c,
        //  CheckTrainer(): GetMonsStateToDoubles_2()). In Ruby and Sapphire
        //  CheckTrainer() does not ask that, but there all of them have a
        //  sight of 0 in map.json: they only fight when they are talked to.
        for (const auto& mp : decomp.maps()){
            std::string p = join_path(join_path(join_path(root, "data/maps"), mp->folder), "scripts.inc");
            if (!file_exists(p)){
                continue;
            }
            std::string label;
            for (const std::string& raw : lines_of(script_text(decomp, p))){
                std::string t = rstrip(before_at(raw));
                if (ends_with(t, "::")){
                    label = t.substr(0, t.size() - 2);
                    continue;
                }
                if (!label.empty() && starts_with(strip(t), "trainerbattle_double")){
                    double_scripts.insert(label);
                }
            }
        }
        g_double_scripts = &double_scripts;
    }

    if (decomp.emerald()){
        load_emerald_wild();
    }else{
        //  Maps with wild encounters.
        Json wild = Json::parse(read_file(join_path(root, "src/data/wild_encounters.json")));
        std::vector<int> slot_share, water_slots, rock_slots, fish_slots;
        std::vector<std::vector<int>> rod_slots;
        auto ints = [](const Json& list){
            std::vector<int> out;
            for (const Json& x : list.items()){
                out.push_back((int)x.as_int());
            }
            return out;
        };
        auto sum = [](const std::vector<int>& v){
            int t = 0;
            for (int x : v){
                t += x;
            }
            return t;
        };
        for (const Json& g : wild.get("wild_encounter_groups")->items()){
            const Json* fields = g.get("fields");
            if (fields == nullptr){
                continue;
            }
            for (const Json& field : fields->items()){
                const std::string& type = field.get("type")->as_string();
                if (type == "land_mons"){
                    slot_share = ints(*field.get("encounter_rates"));
                }else if (type == "water_mons"){
                    water_slots = ints(*field.get("encounter_rates"));
                }else if (type == "rock_smash_mons"){
                    rock_slots = ints(*field.get("encounter_rates"));
                }else if (type == "fishing_mons"){
                    fish_slots = ints(*field.get("encounter_rates"));
                    rod_slots.clear();
                    for (const char* rod : {"old_rod", "good_rod", "super_rod"}){
                        rod_slots.push_back(ints(*field.get("groups")->get(rod)));
                    }
                }
            }
        }
        if (slot_share.empty() || sum(slot_share) != 100){
            throw EngineError("wild_encounters.json: no land_mons encounter_rates that add up to 100");
        }
        if (water_slots.empty() || sum(water_slots) != 100){
            throw EngineError("wild_encounters.json: no water_mons encounter_rates that add up to 100");
        }
        if (rock_slots.empty() || sum(rock_slots) != 100){
            throw EngineError("wild_encounters.json: no rock_smash_mons encounter_rates that add up to 100");
        }
        for (const std::vector<int>& slots : rod_slots){
            int t = 0;
            for (int i : slots){
                t += fish_slots[(size_t)i];
            }
            if (t != 100){
                throw EngineError("wild_encounters.json: the fishing_mons encounter_rates of a rod do not add up to 100");
            }
        }
        if (rod_slots.empty()){
            throw EngineError("wild_encounters.json: the fishing_mons encounter_rates of a rod do not add up to 100");
        }
        auto slug_of = [](const std::string& species){
            std::string s = species.substr(8);
            for (char& c : s){
                if (c == '_'){
                    c = '-';
                }else if (c >= 'A' && c <= 'Z'){
                    c = (char)(c - 'A' + 'a');
                }
            }
            return s;
        };
        for (const Json& g : wild.get("wild_encounter_groups")->items()){
            for (const Json& e : g.get("encounters")->items()){
                std::string map = e.get("map")->as_string();
                for (const char* kind : {"land_mons", "water_mons", "rock_smash_mons"}){
                    const Json* k = e.get(kind);
                    if (k == nullptr){
                        continue;
                    }
                    std::map<std::string, int>& rates = kind[0] == 'l' ? land_rate : kind[0] == 'w' ? water_rate : rock_rate;
                    int r = (int)k->get("encounter_rate")->as_int();
                    auto it = rates.find(map);
                    rates[map] = it == rates.end() ? r : std::max(it->second, r);
                }
                std::string label = json_str(e, "base_label", "");
                int game = contains(label, "FireRed") ? 0 : contains(label, "LeafGreen") ? 1 : -1;
                if (const Json* land = e.get("land_mons")){
                    land_encounters.insert(map);
                    const auto& mons = land->get("mons")->items();
                    if (game >= 0 && mons.size() != slot_share.size()){
                        throw EngineError("wild_encounters.json: " + label + " has " + std::to_string(mons.size())
                            + " land slots, not " + std::to_string(slot_share.size()));
                    }
                    for (size_t slot = 0; slot < mons.size(); slot++){
                        const Json& mon = mons[slot];
                        std::string slug = slug_of(mon.get("species")->as_string());
                        land_slugs[map].insert(slug);
                        int lv = (int)mon.get("max_level")->as_int();
                        auto it = wild_max_level.find(map);
                        wild_max_level[map] = it == wild_max_level.end() ? std::max(0, lv) : std::max(it->second, lv);
                        if (game >= 0){
                            land_share[map][slug][(size_t)game] += slot_share[slot];
                        }
                    }
                }
                if (e.get("water_mons") != nullptr){
                    water_encounters.insert(map);
                }
                if (game < 0){
                    continue;
                }
                for (int which = 0; which < 2; which++){
                    const char* kind = which == 0 ? "water_mons" : "rock_smash_mons";
                    const std::vector<int>& slots = which == 0 ? water_slots : rock_slots;
                    std::map<std::string, Share>& shares = which == 0 ? water_share : rock_share;
                    const Json* k = e.get(kind);
                    if (k == nullptr){
                        continue;
                    }
                    const auto& mons = k->get("mons")->items();
                    if (mons.size() != slots.size()){
                        throw EngineError("wild_encounters.json: " + label + " has " + std::to_string(mons.size())
                            + " " + kind + " slots, not " + std::to_string(slots.size()));
                    }
                    for (size_t slot = 0; slot < mons.size(); slot++){
                        shares[map][slug_of(mons[slot].get("species")->as_string())][(size_t)game] += slots[slot];
                    }
                }
                if (const Json* fishing = e.get("fishing_mons")){
                    const auto& mons = fishing->get("mons")->items();
                    if (mons.size() != fish_slots.size()){
                        throw EngineError("wild_encounters.json: " + label + " has " + std::to_string(mons.size())
                            + " fishing slots, not " + std::to_string(fish_slots.size()));
                    }
                    for (size_t rod = 0; rod < rod_slots.size(); rod++){
                        for (int slot : rod_slots[rod]){
                            std::string slug = slug_of(mons[(size_t)slot].get("species")->as_string());
                            fish_share[map][(int)rod][slug][(size_t)game] += fish_slots[(size_t)slot];
                        }
                    }
                }
            }
        }
    }

    //  Flags set by EventScript_ResetAllMapFlags (new game).
    {
        std::string text = read_file(join_path(root, decomp.emerald() ? "data/scripts/new_game.inc" : "data/event_scripts.s"));
        const std::string label = "EventScript_ResetAllMapFlags::";
        size_t a = text.find(label);
        if (a != std::string::npos){
            a += label.size();
            size_t b = text.find("\n\tend", a);
            if (b != std::string::npos){
                std::string body = text.substr(a, b - a);
                const std::string cmd = "setflag FLAG_";
                size_t p = 0;
                while ((p = body.find(cmd, p)) != std::string::npos){
                    size_t n0 = p + 8;
                    size_t n1 = n0;
                    while (n1 < body.size() && is_word(body[n1])){
                        n1++;
                    }
                    initial_flags.insert(body.substr(n0, n1 - n0));
                    p = n1;
                }
            }
        }
    }

    //  Coordinate trigger scripts that only set vars/flags and return at once.
    {
        static const std::set<std::string> quiet{
            "lockall", "releaseall", "lock", "release", "setvar", "setflag", "clearflag",
            "addvar", "end", "return", "subvar", "copyvar",
        };
        for (const auto& mp : decomp.maps()){
            std::string p = join_path(join_path(join_path(root, "data/maps"), mp->folder), "scripts.inc");
            if (!file_exists(p)){
                continue;
            }
            std::string label;
            bool has_label = false;
            bool ok = true;
            for (const std::string& raw : lines_of(script_text(decomp, p))){
                std::string line = rstrip(before_at(raw));
                std::string stripped = strip(line);
                if (stripped.empty()){
                    continue;
                }
                if (line[0] != ' ' && line[0] != '\t' && line.back() == ':'){
                    if (has_label && ok){
                        harmless_scripts.insert(label);
                    }
                    size_t e = line.size();
                    while (e > 0 && line[e - 1] == ':'){
                        e--;
                    }
                    label = line.substr(0, e);
                    has_label = true;
                    ok = true;
                    continue;
                }
                size_t c = 0;
                while (c < stripped.size() && !is_space(stripped[c])){
                    c++;
                }
                if (quiet.count(stripped.substr(0, c)) == 0){
                    ok = false;
                }
            }
            if (has_label && ok){
                harmless_scripts.insert(label);
            }
        }
    }

    //  #define METATILE_X 0x...
    for (const std::string& line : lines_of(read_file(join_path(root, "include/constants/metatile_labels.h")))){
        static const std::regex re(R"(#define\s+(METATILE_\w+)\s+(0x[0-9A-Fa-f]+|\d+))");
        std::smatch mm;
        if (std::regex_search(line, mm, re, std::regex_constants::match_continuous)){
            std::string v = mm[2].str();
            metatile_ids[mm[1].str()] = starts_with(v, "0x") ? (int)std::stol(v.substr(2), nullptr, 16) : (int)std::stol(v);
        }
    }
    {
        std::string dir = join_path(root, "data/scripts");
        for (const std::string& fn : list_dir(dir)){
            if (ends_with(fn, ".inc")){
                parse_setmetatile(join_path(dir, fn));
            }
        }
    }
    if (decomp.emerald()){
        //  Emerald (rse_engine.GameData): also the maps' own scripts; no
        //  Silph Co. doors, no Pokemon Mansion switches.
        for (const auto& mp : decomp.maps()){
            std::string p = join_path(join_path(join_path(root, "data/maps"), mp->folder), "scripts.inc");
            if (file_exists(p)){
                parse_setmetatile(p);
            }
        }
    }else{
        parse_silph_doors();
    }

    //  Pokemon Mansion: one switch flag opens/closes barriers on all floors.
    for (const char* floor : {"1F", "2F", "3F", "B1F"}){
        if (decomp.emerald()){
            break;
        }
        std::string mid = std::string("MAP_POKEMON_MANSION_") + floor;
        const MapData* mp = decomp.find(mid);
        if (mp == nullptr || mp->id != mid){
            continue;
        }
        MansionFloor f;
        f.press = metatile_tiles(*mp, std::string("PokemonMansion_EventScript_PressSwitch_") + floor);
        f.reset = metatile_tiles(*mp, std::string("PokemonMansion_EventScript_ResetSwitch_") + floor);
        for (const Json& e : mp->bg_events.items()){
            if (ends_with(json_str(e, "script", ""), "_Statue")){
                f.statues.emplace_back((int)e.get("x")->as_int(), (int)e.get("y")->as_int());
            }
        }
        mansion[mid] = std::move(f);
    }

    //  Maps that are dark without Flash.
    for (const auto& mp : decomp.maps()){
        if (mp->requires_flash){
            dark_maps.insert(mp->id);
        }
    }
}

//  Emerald's src/data/wild_encounters.json (rse_engine.GameData): groups
//  that are not for maps (the Battle Pyramid...) and encounters without a
//  map are left out. Emerald is one game: both shares are Emerald's. (Ruby and
//  Sapphire: both are those of the version of the decomp.)
void GameData::load_emerald_wild(){
    Json wild = Json::parse(read_file(join_path(d.root(), "src/data/wild_encounters.json")));
    auto for_maps = [](const Json& g){
        const Json* f = g.get("for_maps");
        return f == nullptr || f->truthy();
    };
    std::vector<int> slot_share;
    for (const Json& g : wild.get("wild_encounter_groups")->items()){
        if (!for_maps(g)){
            continue;
        }
        const Json* fields = g.get("fields");
        if (fields == nullptr){
            continue;
        }
        for (const Json& field : fields->items()){
            if (field.get("type")->as_string() == "land_mons"){
                slot_share.clear();
                for (const Json& x : field.get("encounter_rates")->items()){
                    slot_share.push_back((int)x.as_int());
                }
            }
        }
    }
    int total = 0;
    for (int x : slot_share){
        total += x;
    }
    if (slot_share.empty() || total != 100){
        throw EngineError("wild_encounters.json: no land_mons encounter_rates that add up to 100");
    }
    for (const Json& g : wild.get("wild_encounter_groups")->items()){
        if (!for_maps(g)){
            continue;
        }
        for (const Json& e : g.get("encounters")->items()){
            if (e.get("map") == nullptr){
                continue;
            }
            //  pret/pokeruby has each map twice: gRoute101_Ruby, gRoute101_Sapphire.
            if (d.ruby() && !ends_with(json_str(e, "base_label", ""), d.sapphire() ? "_Sapphire" : "_Ruby")){
                continue;
            }
            std::string map = e.get("map")->as_string();
            for (const char* kind : {"land_mons", "water_mons", "rock_smash_mons"}){
                const Json* k = e.get(kind);
                if (k == nullptr){
                    continue;
                }
                std::map<std::string, int>& rates = kind[0] == 'l' ? land_rate : kind[0] == 'w' ? water_rate : rock_rate;
                int r = (int)k->get("encounter_rate")->as_int();
                auto it = rates.find(map);
                rates[map] = std::max(it == rates.end() ? 0 : it->second, r);
            }
            if (const Json* land = e.get("land_mons")){
                land_encounters.insert(map);
                const auto& mons = land->get("mons")->items();
                for (size_t slot = 0; slot < mons.size(); slot++){
                    const Json& mon = mons[slot];
                    std::string slug = mon.get("species")->as_string().substr(8);
                    for (char& c : slug){
                        if (c == '_'){
                            c = '-';
                        }else if (c >= 'A' && c <= 'Z'){
                            c = (char)(c - 'A' + 'a');
                        }
                    }
                    land_slugs[map].insert(slug);
                    int lv = (int)mon.get("max_level")->as_int();
                    auto it = wild_max_level.find(map);
                    wild_max_level[map] = std::max(it == wild_max_level.end() ? 0 : it->second, lv);
                    std::array<int, 2>& share = land_share[map][slug];
                    share[0] += slot_share[slot];
                    share[1] += slot_share[slot];
                }
            }
            if (e.get("water_mons") != nullptr){
                water_encounters.insert(map);
            }
        }
    }
}

void GameData::parse_setmetatile(const std::string& path){
    static const std::regex re(R"(setmetatile\s+(\d+),\s*(\d+),\s*(\w+),\s*(\w+))");
    std::string label;
    bool has_label = false;
    for (const std::string& raw : lines_of(script_text(d, path))){
        std::string t = strip(before_at(raw));
        if (ends_with(t, "::")){
            label = t.substr(0, t.size() - 2);
            has_label = true;
            continue;
        }
        std::smatch mm;
        if (has_label && !label.empty() && std::regex_search(t, mm, re, std::regex_constants::match_continuous)){
            std::string imp = mm[4].str();
            setmetatile_labels[label].push_back(SetMetatile{
                std::stoi(mm[1].str()), std::stoi(mm[2].str()), mm[3].str(), imp == "1" || imp == "TRUE"
            });
        }
    }
}

MetatileTiles GameData::metatile_tiles(const MapData& m, const std::string& label) const{
    MetatileTiles out;
    auto it = setmetatile_labels.find(label);
    if (it == setmetatile_labels.end()){
        return out;
    }
    for (const SetMetatile& s : it->second){
        auto id = metatile_ids.find(s.name);
        int64_t number = 0;
        if (id != metatile_ids.end()){
            number = id->second;
        }else if (!d.ruby() || !python_int0(s.name, number)){
            //  (pret/pokeruby has some as a number: 858 on Route 110.)
            throw EngineError("No metatile " + s.name);
        }
        int beh = (int)(d.metatile_attributes(*m.layout, (int)number) & 0x1FF);
        out[XY(s.x, s.y)] = MetatileChange{s.impassable ? 1 : 0, beh};
    }
    return out;
}

void GameData::parse_silph_doors(){
    const std::string& root = d.root();
    std::string text = read_file(join_path(root, "data/scripts/silphco_doors.inc"));
    std::map<std::string, std::pair<int, std::string>> script_door;
    {
        static const std::regex re(R"((SilphCo_\w+_EventScript_Door\d*)::\s*lockall\s*setvar VAR_TEMP_1, (\d+)\s*setvar VAR_0x8004, (FLAG_\w+))");
        for (auto it = std::sregex_iterator(text.begin(), text.end(), re); it != std::sregex_iterator(); ++it){
            script_door[(*it)[1].str()] = std::make_pair(std::stoi((*it)[2].str()), (*it)[3].str());
        }
    }
    std::map<int, std::string> open_label;
    {
        static const std::regex re(R"(call_if_eq VAR_TEMP_1, (\d+), (EventScript_Open\w+))");
        for (auto it = std::sregex_iterator(text.begin(), text.end(), re); it != std::sregex_iterator(); ++it){
            open_label[std::stoi((*it)[1].str())] = (*it)[2].str();
        }
    }
    for (const auto& mp : d.maps()){
        if (!starts_with(mp->folder, "SilphCo_")){
            continue;
        }
        std::string p = join_path(join_path(join_path(root, "data/maps"), mp->folder), "scripts.inc");
        std::map<std::string, std::string> close_for_flag;
        if (file_exists(p)){
            std::string s = read_file(p);
            static const std::regex re(R"(call_if_unset (FLAG_\w+), (EventScript_Close\w+))");
            for (auto it = std::sregex_iterator(s.begin(), s.end(), re); it != std::sregex_iterator(); ++it){
                close_for_flag[(*it)[1].str()] = (*it)[2].str();
            }
        }
        std::vector<SilphDoor> doors;
        for (const Json& ev : mp->bg_events.items()){
            std::string sc = json_str(ev, "script", "");
            auto sd = script_door.find(sc);
            if (sd == script_door.end()){
                continue;
            }
            const std::string& flag = sd->second.second;
            SilphDoor* door = nullptr;
            for (SilphDoor& x : doors){
                if (x.flag == flag){
                    door = &x;
                }
            }
            if (door == nullptr){
                auto ol = open_label.find(sd->second.first);
                auto cl = close_for_flag.find(flag);
                if (ol == open_label.end() || cl == close_for_flag.end()){
                    throw EngineError("Silph Co. door without open/close script: " + sc);
                }
                SilphDoor nd;
                nd.flag = flag;
                nd.open = metatile_tiles(*mp, ol->second);
                nd.close = metatile_tiles(*mp, cl->second);
                doors.push_back(std::move(nd));
                door = &doors.back();
            }
            door->bg.insert(XY((int)ev.get("x")->as_int(), (int)ev.get("y")->as_int()));
        }
        if (!doors.empty()){
            silph_doors[mp->id] = std::move(doors);
        }
    }
}


//  ----------------------------------------------------------------- world state
bool WorldState::ability(const std::string& name) const{
    auto it = abilities.find(name);
    return it != abilities.end() && it->second;
}
bool WorldState::is_defeated(const MapData& m, const std::string& key) const{
    return defeated.count(std::make_pair(m.id, key)) != 0;
}

WorldState WorldState::initial(const GameData& gd){
    WorldState st;
    st.flags = gd.initial_flags;
    for (const char* a : {"cut", "surf", "strength", "rock_smash"}){
        st.abilities[a] = false;
    }
    return st;
}

void WorldState::apply(const Json& change){
    auto list = [&](const char* key) -> const std::vector<Json>&{
        static const std::vector<Json> NONE;
        const Json* v = change.get(key);
        return v == nullptr ? NONE : v->items();
    };
    auto members = [&](const char* key) -> const std::vector<std::pair<std::string, Json>>&{
        static const std::vector<std::pair<std::string, Json>> NONE;
        const Json* v = change.get(key);
        return v == nullptr ? NONE : v->members();
    };
    for (const Json& f : list("flags")){
        flags.insert(f.as_string());
    }
    for (const Json& f : list("clear_flags")){
        flags.erase(f.as_string());
    }
    for (const auto& kv : members("vars")){
        vars[kv.first] = kv.second.as_int();
    }
    for (const Json& t : list("defeated")){
        defeated.emplace(t.items()[0].as_string(), t.items()[1].as_string());
    }
    for (const Json& mid : list("reset_objects")){
        //  The map loaded again: its objects are where the map has them.
        object_overrides.erase(mid.as_string());
    }
    for (const auto& m : members("objects")){
        auto& mo = object_overrides[m.first];
        for (const auto& o : m.second.members()){
            auto it = mo.find(o.first);
            if (it == mo.end()){
                it = mo.emplace(o.first, Json::object()).first;
            }
            for (const auto& kv : o.second.members()){
                it->second[kv.first] = kv.second;
            }
        }
    }
    for (const auto& m : members("tiles")){
        auto& mt = tile_overrides[m.first];
        for (const auto& t : m.second.members()){
            size_t comma = t.first.find(',');
            int x = std::stoi(t.first.substr(0, comma));
            int y = std::stoi(t.first.substr(comma + 1));
            mt[XY(x, y)] = t.second;
        }
    }
    for (const auto& kv : members("abilities")){
        abilities[kv.first] = kv.second.truthy();
    }
    if (const Json* slot = change.get("fly_slot")){
        fly_slot = (int)slot->as_int();
    }
    for (const auto& m : members("blocked")){
        //  Something standing on a tile until we leave the map.
        auto& s = extra_blocked[m.first];
        for (const Json& t : m.second.items()){
            s.emplace((int)t.items()[0].as_int(), (int)t.items()[1].as_int());
        }
    }
    for (const auto& m : members("map_vars")){
        auto& mv = map_vars[m.first];
        for (const auto& kv : m.second.members()){
            mv[kv.first] = kv.second.as_int();
        }
    }
    const Json* clear = change.get("clear_moved_trainers");
    if (clear != nullptr && clear->truthy()){
        extra_blocked.clear();
    }
}

WorldState WorldState::from_json(const Json& j){
    WorldState st;
    for (const Json& f : j.get("flags")->items()){
        st.flags.insert(f.as_string());
    }
    for (const auto& kv : j.get("vars")->members()){
        st.vars[kv.first] = kv.second.as_int();
    }
    for (const Json& t : j.get("defeated")->items()){
        st.defeated.emplace(t.items()[0].as_string(), t.items()[1].as_string());
    }
    for (const auto& m : j.get("object_overrides")->members()){
        auto& mo = st.object_overrides[m.first];
        for (const auto& o : m.second.members()){
            mo[o.first] = o.second;
        }
    }
    for (const auto& m : j.get("tile_overrides")->members()){
        auto& mt = st.tile_overrides[m.first];
        for (const Json& t : m.second.items()){
            mt[XY((int)t.items()[0].as_int(), (int)t.items()[1].as_int())] = t.items()[2];
        }
    }
    for (const auto& kv : j.get("abilities")->members()){
        st.abilities[kv.first] = kv.second.as_bool();
    }
    auto tiles = [](const Json& src, std::map<std::string, std::set<XY>>& dst){
        for (const auto& m : src.members()){
            auto& s = dst[m.first];
            for (const Json& t : m.second.items()){
                s.emplace((int)t.items()[0].as_int(), (int)t.items()[1].as_int());
            }
        }
    };
    tiles(*j.get("extra_blocked"), st.extra_blocked);
    tiles(*j.get("cut_done"), st.cut_done);
    tiles(*j.get("smash_done"), st.smash_done);
    tiles(*j.get("ice_cracked"), st.ice_cracked);
    for (const auto& m : j.get("map_vars")->members()){
        auto& mv = st.map_vars[m.first];
        for (const auto& kv : m.second.members()){
            mv[kv.first] = kv.second.as_int();
        }
    }
    st.repel_left = j.get("repel_left")->as_int();
    return st;
}

std::string object_key(const MapData& m, size_t index){
    //  o.get("local_id") or str(index)
    const Json& o = m.objects.items()[index];
    const Json* lid = o.get("local_id");
    return (lid != nullptr && lid->truthy()) ? json_str(o, "local_id", "")
        : std::to_string(index);
}

std::vector<MapObject> state_objects(const WorldState& st, const MapData& m){
    std::vector<MapObject> out;
    static const Json EMPTY = Json::object();
    const std::map<std::string, Json>* overrides = nullptr;
    auto ot = st.object_overrides.find(m.id);
    if (ot != st.object_overrides.end()){
        overrides = &ot->second;
    }
    const auto& objects = m.objects.items();
    for (size_t i = 0; i < objects.size(); i++){
        const Json& o = objects[i];
        if (o.get("x") == nullptr || o.get("graphics_id") == nullptr){
            continue;
        }
        std::string key = object_key(m, i);
        const Json* ov = &EMPTY;
        if (overrides != nullptr){
            auto it = overrides->find(key);
            if (it != overrides->end()){
                ov = &it->second;
            }
        }
        auto ov_truthy = [&](const char* k){
            const Json* v = ov->get(k);
            return v != nullptr && v->truthy();
        };
        if (ov_truthy("hidden")){
            continue;
        }
        const Json* fj = o.get("flag");
        std::string flag = (fj != nullptr && fj->truthy()) ? json_str(o, "flag", "0") : "0";
        if (flag != "0" && st.flags.count(flag) && !ov_truthy("shown")){
            continue;
        }
        const Json* xj = ov->get("x");
        const Json* yj = ov->get("y");
        int x = (int)(xj != nullptr ? *xj : *o.get("x")).as_int();
        int y = (int)(yj != nullptr ? *yj : *o.get("y")).as_int();
        if (!m.in_bounds(x, y)){
            continue;
        }
        MapObject mo;
        mo.key = key;
        mo.index = (int)i;
        mo.x = x;
        mo.y = y;
        mo.graphics = json_str(o, "graphics_id", "");
        const Json* mvj = ov->get("movement_type");
        mo.movement = mvj != nullptr ? json_str(*ov, "movement_type", "") : json_str(o, "movement_type", "");
        int64_t sight = 0;
        if (!python_int0(json_str(o, "trainer_sight_or_berry_tree_id", "0"), sight)){
            sight = 0;
        }
        mo.sight = (int)sight;
        //  int(ov.get("movement_range_x", o.get("movement_range_x") or 0) or 0)
        auto range = [&](const char* k){
            const Json* v = ov->get(k);
            if (v == nullptr){
                v = o.get(k);
                if (v == nullptr || !v->truthy()){
                    return 0;
                }
            }
            if (!v->truthy()){
                return 0;
            }
            return (int)v->as_int();
        };
        mo.rx = range("movement_range_x");
        mo.ry = range("movement_range_y");
        const Json* tt = o.get("trainer_type");
        std::string ttype = tt == nullptr ? "TRAINER_TYPE_NONE" : tt->is_null() ? "" : json_str(o, "trainer_type", "");
        mo.trainer = !(ttype == "TRAINER_TYPE_NONE" || ttype.empty());
        mo.buried = ttype == "TRAINER_TYPE_BURIED";
        mo.script = json_str(o, "script", "");
        mo.raw = &o;
        //  Emerald (rse_engine.py): with one Pokemon in the party a trainer
        //  of a double battle does not see the player.
        //  With two or more ("two_pokemon") it does.
        if (mo.trainer && g_double_scripts != nullptr && g_double_scripts->count(mo.script) && !st.ability("two_pokemon")){
            mo.trainer = false;
            mo.sight = 0;
        }
        out.push_back(std::move(mo));
    }
    return out;
}


//  ----------------------------------------------------------------- trainers
namespace{

//  FACING_FOR_MOVEMENT
bool facing_for_movement(const std::string& mv, std::vector<int>& out){
    static const std::map<std::string, std::vector<int>> table{
        {"MOVEMENT_TYPE_FACE_UP", {UP}},
        {"MOVEMENT_TYPE_FACE_DOWN", {DOWN}},
        {"MOVEMENT_TYPE_FACE_LEFT", {LEFT}},
        {"MOVEMENT_TYPE_FACE_RIGHT", {RIGHT}},
        {"MOVEMENT_TYPE_FACE_DOWN_AND_UP", {DOWN, UP}},
        {"MOVEMENT_TYPE_FACE_LEFT_AND_RIGHT", {LEFT, RIGHT}},
        {"MOVEMENT_TYPE_FACE_UP_AND_LEFT", {UP, LEFT}},
        {"MOVEMENT_TYPE_FACE_UP_AND_RIGHT", {UP, RIGHT}},
        {"MOVEMENT_TYPE_FACE_DOWN_AND_LEFT", {DOWN, LEFT}},
        {"MOVEMENT_TYPE_FACE_DOWN_AND_RIGHT", {DOWN, RIGHT}},
        {"MOVEMENT_TYPE_FACE_DOWN_UP_AND_LEFT", {DOWN, UP, LEFT}},
        {"MOVEMENT_TYPE_FACE_DOWN_UP_AND_RIGHT", {DOWN, UP, RIGHT}},
        {"MOVEMENT_TYPE_FACE_UP_LEFT_AND_RIGHT", {UP, LEFT, RIGHT}},
        {"MOVEMENT_TYPE_FACE_DOWN_LEFT_AND_RIGHT", {DOWN, LEFT, RIGHT}},
    };
    auto it = table.find(mv);
    if (it == table.end()){
        return false;
    }
    out = it->second;
    return true;
}
int fixed_facing(const std::string& mv){
    std::vector<int> dirs;
    if (facing_for_movement(mv, dirs) && dirs.size() == 1){
        return dirs[0];
    }
    return NO_DIR;
}
std::vector<int> trainer_directions(const std::string& mv){
    std::vector<int> dirs;
    if (facing_for_movement(mv, dirs)){
        return dirs;
    }
    return {UP, DOWN, LEFT, RIGHT};
}

//  Where a trainer that walks around can be, and which ways it faces there.
//  false for one that stays put (engine.trainer_walk_area()).
template <typename Walkable>
bool trainer_walk_area(const MapData& m, const MapObject& o, Walkable walkable, std::map<XY, std::set<int>>& area){
    const std::string& mv = o.movement;
    int x0 = o.x, y0 = o.y, rx = o.rx, ry = o.ry;
    auto inside = [&](int x, int y){
        return (rx == 0 || std::abs(x - x0) <= rx) && (ry == 0 || std::abs(y - y0) <= ry) && m.in_bounds(x, y);
    };
    area.clear();
    size_t ws = mv.find("WALK_SEQUENCE_");
    if (ws != std::string::npos){
        //  mv.split("WALK_SEQUENCE_")[1].split("_"): up to the next
        //  WALK_SEQUENCE_ if there were two.
        std::string rest = mv.substr(ws + 14);
        size_t again = rest.find("WALK_SEQUENCE_");
        if (again != std::string::npos){
            rest = rest.substr(0, again);
        }
        std::vector<int> seq;
        size_t p = 0;
        while (true){
            size_t q = rest.find('_', p);
            std::string part = rest.substr(p, q == std::string::npos ? std::string::npos : q - p);
            std::string lower;
            for (char c : part){
                lower += (char)std::tolower((unsigned char)c);
            }
            seq.push_back(dir_from_name(lower));
            if (q == std::string::npos){
                break;
            }
            p = q + 1;
        }
        if (seq.size() != 4 || std::find(seq.begin(), seq.end(), (int)NO_DIR) != seq.end()){
            return false;
        }
        int k = seq[1] == opposite(seq[0]) ? 1 : 2;
        int x = x0, y = y0, idx = 0;
        area[XY(x, y)].insert(seq[0]);
        for (int step = 0; step < 400; step++){
            if (idx == k && (((seq[k] == UP || seq[k] == DOWN) && y == y0) || ((seq[k] == LEFT || seq[k] == RIGHT) && x == x0))){
                idx = k + 1;
            }
            if (idx == 3 && x == x0 && y == y0){
                idx = 0;
            }
            int d = seq[idx];
            if (!inside(x + DX[d], y + DY[d])){
                idx = (idx + 1) % 4;
                d = seq[idx];
            }
            area[XY(x, y)].insert(d);
            if (inside(x + DX[d], y + DY[d]) && walkable(x + DX[d], y + DY[d])){
                x += DX[d];
                y += DY[d];
            }
            area[XY(x, y)].insert(d);
        }
        return true;
    }
    if (contains(mv, "WANDER") || contains(mv, "WALK_")){
        std::vector<int> dirs;
        if (contains(mv, "UP_AND_DOWN") || contains(mv, "DOWN_AND_UP")){
            dirs = {UP, DOWN};
        }else if (contains(mv, "LEFT_AND_RIGHT") || contains(mv, "RIGHT_AND_LEFT")){
            dirs = {LEFT, RIGHT};
        }else if (contains(mv, "WANDER_AROUND")){
            dirs = {UP, DOWN, LEFT, RIGHT};
        }else{
            return false;
        }
        std::vector<XY> todo{XY(x0, y0)};
        area[XY(x0, y0)] = std::set<int>(dirs.begin(), dirs.end());
        while (!todo.empty()){
            XY c = todo.back();
            todo.pop_back();
            for (int d : dirs){
                XY n(c.first + DX[d], c.second + DY[d]);
                if (area.find(n) == area.end() && inside(n.first, n.second) && walkable(n.first, n.second)){
                    area[n] = std::set<int>(dirs.begin(), dirs.end());
                    todo.push_back(n);
                }
            }
        }
        return true;
    }
    return false;
}

}


//  ----------------------------------------------------------------- map view
MapView::MapView(const Engine& engine, const MapData& map)
    : m(map)
    , B(engine.B)
{
    const WorldState& st = *engine.state;
    size_t n = (size_t)m.width * m.height;
    m_blocked.assign(n, 0);
    m_cut_trees.assign(n, 0);
    m_smash_rocks.assign(n, 0);
    m_boulders.assign(n, 0);
    m_soft.assign(n, 0);

    static const std::set<XY> NONE;
    auto set_of = [&](const std::map<std::string, std::set<XY>>& src) -> const std::set<XY>&{
        auto it = src.find(m.id);
        return it == src.end() ? NONE : it->second;
    };
    static const std::map<XY, Json> NO_TILES;
    const std::map<XY, Json>& state_tiles = [&]() -> const std::map<XY, Json>&{
        auto it = st.tile_overrides.find(m.id);
        return it == st.tile_overrides.end() ? NO_TILES : it->second;
    }();
    auto walkable = [&](int x, int y){
        return m.tile(x, y).collision == 0 || state_tiles.count(XY(x, y)) != 0;
    };

    objs = state_objects(st, m);
    const bool ruby = m.decomp().ruby();
    //  Ruby, Sapphire: whose eyes to look through, once everything is in place.
    std::vector<std::pair<const MapObject*, std::map<XY, std::set<int>>>> looking;
    for (const MapObject& o : objs){
        const std::string& g = o.graphics;
        XY xy(o.x, o.y);
        if (ends_with(g, "CUT_TREE") || ends_with(g, "CUTTABLE_TREE")){
            if (set_of(st.cut_done).count(xy) == 0){
                set(m_cut_trees, o.x, o.y);
            }
            continue;
        }
        if (ends_with(g, "ROCK_SMASH_ROCK") || ends_with(g, "BREAKABLE_ROCK")){
            if (set_of(st.smash_done).count(xy) == 0){
                set(m_smash_rocks, o.x, o.y);
            }
            continue;
        }
        if (ends_with(g, "PUSHABLE_BOULDER")){
            set(m_boulders, o.x, o.y);
            continue;
        }
        if (ends_with(g, "ITEM_BALL")){
            const Json* f = o.raw->get("flag");
            std::string flag = f == nullptr ? "0" : f->is_null() ? "" : json_str(*o.raw, "flag", "0");
            if (!(flag == "0" || flag.empty())){
                m_items[xy] = flag;
                continue;
            }
        }
        set(m_blocked, o.x, o.y);
        const std::string& mv = o.movement;
        if (contains(mv, "WANDER") || contains(mv, "WALK_")){
            bool horiz = contains(mv, "AROUND") || contains(mv, "LEFT_AND_RIGHT") || contains(mv, "RIGHT_AND_LEFT")
                || contains(mv, "LEFT_RIGHT") || contains(mv, "RIGHT_LEFT");
            bool vert = contains(mv, "AROUND") || contains(mv, "UP_AND_DOWN") || contains(mv, "DOWN_AND_UP")
                || contains(mv, "UP_DOWN") || contains(mv, "DOWN_UP");
            std::vector<int> xs, ys;
            if (horiz){
                for (int tx = o.x - o.rx; tx < o.x + o.rx + 1; tx++){
                    xs.push_back(tx);
                }
            }else{
                xs.push_back(o.x);
            }
            if (vert){
                for (int ty = o.y - o.ry; ty < o.y + o.ry + 1; ty++){
                    ys.push_back(ty);
                }
            }else{
                ys.push_back(o.y);
            }
            bool back_and_forth = !contains(mv, "AROUND") && (horiz != vert);
            bool walks_on = back_and_forth && !contains(mv, "WANDER") && !(o.trainer && o.sight > 0);
            for (int tx : xs){
                for (int ty : ys){
                    if (tx == o.x && ty == o.y){
                        continue;
                    }
                    bool end = (horiz && std::abs(tx - o.x) == o.rx) || (vert && std::abs(ty - o.y) == o.ry);
                    double cost = (end || !back_and_forth) ? COST_NPC_RANGE : 2 * COST_NPC_RANGE;
                    if (walks_on){
                        cost = COST_WALK_LOOP;
                    }
                    add_soft(tx, ty, cost);
                }
            }
        }
        std::map<XY, std::set<int>> walk_area;
        bool has_area = false;
        if (o.trainer && o.sight > 0){
            has_area = trainer_walk_area(m, o, walkable, walk_area);
        }else if (contains(mv, "WALK_SEQUENCE_")){
            std::map<XY, std::set<int>> loop;
            if (trainer_walk_area(m, o, walkable, loop)){
                for (const auto& kv : loop){
                    if (kv.first != xy){
                        add_soft(kv.first.first, kv.first.second, COST_WALK_LOOP);
                    }
                }
            }
        }
        if (has_area){
            for (const auto& kv : walk_area){
                if (kv.first != xy){
                    add_soft(kv.first.first, kv.first.second, COST_TRAINER_AREA);
                }
            }
            if (!st.is_defeated(m, o.key) && ruby){
                looking.emplace_back(&o, std::move(walk_area));
            }else if (!st.is_defeated(m, o.key)){
                std::set<std::tuple<int, int, int, int>> seen;
                for (const auto& kv : walk_area){
                    for (int d : kv.second){
                        for (int k = 1; k <= o.sight; k++){
                            int tx = kv.first.first + DX[d] * k;
                            int ty = kv.first.second + DY[d] * k;
                            if (!m.in_bounds(tx, ty)){
                                break;
                            }
                            if (m.tile(tx, ty).collision && state_tiles.count(XY(tx, ty)) == 0){
                                break;
                            }
                            if (!seen.emplace(tx, ty, d, k).second){
                                continue;
                            }
                            m_sight[XY(tx, ty)].push_back(SightEntry{o.key, false, d, k});
                        }
                    }
                }
            }
        }else if (o.trainer && o.sight > 0 && !st.is_defeated(m, o.key) && ruby){
            looking.emplace_back(&o, std::map<XY, std::set<int>>{});
        }else if (o.trainer && o.sight > 0 && !st.is_defeated(m, o.key)){
            const bool sure = o.buried || fixed_facing(mv) != NO_DIR;
            for (int d : o.buried ? std::vector<int>{UP, DOWN, LEFT, RIGHT} : trainer_directions(mv)){
                for (int k = 1; k <= o.sight; k++){
                    int tx = o.x + DX[d] * k;
                    int ty = o.y + DY[d] * k;
                    if (!m.in_bounds(tx, ty)){
                        break;
                    }
                    if (m.tile(tx, ty).collision && state_tiles.count(XY(tx, ty)) == 0){
                        break;
                    }
                    m_sight[XY(tx, ty)].push_back(SightEntry{o.key, sure, d, k});
                }
            }
        }
    }
    for (const XY& xy : set_of(st.extra_blocked)){
        set(m_blocked, xy.first, xy.second);
    }
    for (const auto& look : looking){
        const MapObject& o = *look.first;
        if (!look.second.empty()){
            ruby_sight(st, o, look.second, false);
            continue;
        }
        const std::vector<int> dirs = o.buried ? std::vector<int>{UP, DOWN, LEFT, RIGHT} : trainer_directions(o.movement);
        ruby_sight(st, o, {{XY(o.x, o.y), std::set<int>(dirs.begin(), dirs.end())}},
                   o.buried || fixed_facing(o.movement) != NO_DIR);
    }

    //  Coordinate triggers active under the current vars.
    for (const Json& ev : m.coord_events.items()){
        if (json_str(ev, "type", "trigger") != "trigger"){
            continue;
        }
        std::string var = json_str(ev, "var", "");
        int64_t want = 0;
        if (!python_int0(json_str(ev, "var_value", "0"), want)){
            want = 0;
        }
        int64_t have = 0;
        if (starts_with(var, "VAR_TEMP_")){
            auto mv = st.map_vars.find(m.id);
            if (mv != st.map_vars.end()){
                auto it = mv->second.find(var);
                if (it != mv->second.end()){
                    have = it->second;
                }
            }
        }else{
            auto it = st.vars.find(var);
            if (it != st.vars.end()){
                have = it->second;
            }
        }
        std::string script = json_str(ev, "script", "");
        if (have == want && engine.gd.harmless_scripts.count(script) == 0){
            m_triggers[XY((int)ev.get("x")->as_int(), (int)ev.get("y")->as_int())] = script;
        }
    }

    for (const auto& kv : state_tiles){
        TileOverride t;
        const Json& ov = kv.second;
        if (const Json* v = ov.get("collision")){
            t.collision = (int)v->as_int();
        }
        if (const Json* v = ov.get("elevation")){
            t.elevation = (int)v->as_int();
        }
        if (const Json* v = ov.get("behavior")){
            t.behavior = v->is_string() ? B(v->as_string()) : (int)v->as_int();
        }
        if (const Json* v = ov.get("encounter")){
            t.encounter = (int)v->as_int();
        }
        m_tile_ov[kv.first] = t;
    }
    auto mansion = engine.gd.mansion.find(m.id);
    if (mansion != engine.gd.mansion.end()){
        bool on = st.flags.count("FLAG_POKEMON_MANSION_SWITCH_STATE") != 0;
        for (const auto& kv : on ? mansion->second.press : mansion->second.reset){
            TileOverride t;
            t.collision = kv.second.collision;
            t.behavior = kv.second.behavior;
            m_tile_ov[kv.first] = t;
        }
    }
    auto doors = engine.gd.silph_doors.find(m.id);
    if (doors != engine.gd.silph_doors.end()){
        for (const SilphDoor& door : doors->second){
            bool opened = st.flags.count(door.flag) != 0;
            for (const auto& kv : opened ? door.open : door.close){
                TileOverride t;
                t.collision = kv.second.collision;
                t.behavior = kv.second.behavior;
                m_tile_ov[kv.first] = t;
            }
            if (!opened){
                for (const XY& xy : door.bg){
                    m_doors[xy] = &door;
                }
            }
        }
    }
    land_enc = engine.gd.land_encounters.count(m.id) != 0;
    water_enc = engine.gd.water_encounters.count(m.id) != 0;
    dark = engine.gd.dark_maps.count(m.id) != 0;
}

void MapView::add_soft(int x, int y, double cost){
    if (m.in_bounds(x, y)){
        m_soft[(size_t)y * m.width + x] += cost;
    }
}
Tile MapView::tile(int x, int y) const{
    Tile t = m.tile(x, y);
    if (!m_tile_ov.empty()){
        auto it = m_tile_ov.find(XY(x, y));
        if (it != m_tile_ov.end()){
            const TileOverride& ov = it->second;
            if (ov.collision >= 0) t.collision = ov.collision;
            if (ov.elevation >= 0) t.elevation = ov.elevation;
            if (ov.behavior >= 0)  t.behavior = ov.behavior;
            if (ov.encounter >= 0) t.encounter = ov.encounter;
        }
    }
    return t;
}
const std::string* MapView::item(int x, int y) const{
    if (m_items.empty()){
        return nullptr;
    }
    auto it = m_items.find(XY(x, y));
    return it == m_items.end() ? nullptr : &it->second;
}
//  Ruby and Sapphire: where a trainer sees the player from "area" (its tiles,
//  and the ways it looks there). Their src/trainer_see.c has two rules for the
//  way in between, CheckPathBetweenTrainerAndPlayer(). The English games ask
//  only if the trainer's own movement range goes that far (COLLISION_MASK 1):
//  it sees, and walks, through walls and people, and one with a range of 1
//  looks no further than 2 tiles. The European ones (BUGFIX_TRAINERAPPROACH)
//  ask what Emerald asks. Both want the player on the trainer's own height.
//  A battle is sure only where both rules see the player.
void MapView::ruby_sight(const WorldState& st, const MapObject& o, const std::map<XY, std::set<int>>& area, bool sure){
    static const std::map<XY, Json> NO_TILES;
    const auto ot = st.tile_overrides.find(m.id);
    const std::map<XY, Json>& open_tiles = ot == st.tile_overrides.end() ? NO_TILES : ot->second;
    auto wall = [&](int x, int y){
        return m.tile(x, y).collision != 0 && open_tiles.count(XY(x, y)) == 0;
    };
    //  InitObjectEventStateFromTemplate(): one that walks has a range of 1 at least.
    const std::string& mv = o.movement;
    const bool ranged = contains(mv, "WANDER") || contains(mv, "WALK_SEQUENCE_") || contains(mv, "COPY_PLAYER")
        || (contains(mv, "WALK_") && contains(mv, "_AND_"));
    const int rx = o.rx == 0 && ranged ? 1 : o.rx;
    const int ry = o.ry == 0 && ranged ? 1 : o.ry;
    auto in_range = [&](int x, int y){
        return (rx == 0 || std::abs(x - o.x) <= rx) && (ry == 0 || std::abs(y - o.y) <= ry);
    };
    const Json* own = o.raw->get("elevation");
    std::set<std::tuple<int, int, int, int>> seen;
    for (const auto& kv : area){
        int x0 = kv.first.first;
        int y0 = kv.first.second;
        //  ObjectEventUpdateZCoord(): the height of its tile, but not of a bridge.
        int height = m.tile(x0, y0).elevation;
        if (height == 15){
            height = own == nullptr ? 0 : (int)own->as_int();
        }
        for (int d : kv.second){
            bool english = true;
            bool european = true;
            for (int k = 1; k <= o.sight; k++){
                const int tx = x0 + DX[d] * k;
                const int ty = y0 + DY[d] * k;
                if (!m.in_bounds(tx, ty)){
                    break;
                }
                english = english && in_range(tx - DX[d], ty - DY[d]);
                if (wall(tx, ty)){
                    european = false;
                    continue;
                }
                const int h = m.tile(tx, ty).elevation;
                const bool same_height = height == 0 || h == 0 || h == 15 || h == height;
                if (same_height && (english || european) && seen.emplace(tx, ty, d, k).second){
                    m_sight[XY(tx, ty)].push_back(SightEntry{o.key, sure && english && european, d, k, h == 15 ? height : 0});
                }
                //  Nor does the European one look past a height that is not its
                //  own, or past somebody.
                european = european && same_height && !blocked(tx, ty) && !cut_tree(tx, ty) && !smash_rock(tx, ty)
                    && !boulder(tx, ty) && item(tx, ty) == nullptr;
            }
        }
    }
}

double MapView::soft(int x, int y) const{
    return m.in_bounds(x, y) ? m_soft[(size_t)y * m.width + x] : 0;
}
const std::vector<SightEntry>* MapView::sight(int x, int y) const{
    if (m_sight.empty()){
        return nullptr;
    }
    auto it = m_sight.find(XY(x, y));
    return it == m_sight.end() ? nullptr : &it->second;
}
const SilphDoor* MapView::door(int x, int y) const{
    if (m_doors.empty()){
        return nullptr;
    }
    auto it = m_doors.find(XY(x, y));
    return it == m_doors.end() ? nullptr : it->second;
}


//  ----------------------------------------------------------------- engine
const char* edge_kind_name(EdgeKind kind){
    switch (kind){
    case EdgeKind::WALK:        return "walk";
    case EdgeKind::SURF:        return "surf";
    case EdgeKind::JUMP:        return "jump";
    case EdgeKind::SPIN:        return "spin";
    case EdgeKind::WARP:        return "warp";
    case EdgeKind::STEPWARP:    return "stepwarp";
    case EdgeKind::SURF_START:  return "surf_start";
    case EdgeKind::DISMOUNT:    return "dismount";
    case EdgeKind::CUT:         return "cut";
    case EdgeKind::SMASH:       return "smash";
    case EdgeKind::DOOR:        return "door";
    case EdgeKind::ITEM:        return "item";
    case EdgeKind::WATERFALL:
    default:                    return "waterfall";
    }
}

Engine::Engine(const Decomp& decomp, const GameData& gamedata, const WorldState& st)
    : d(decomp)
    , gd(gamedata)
    , B(decomp.behaviors())
    , state(&st)
{
    MB_WARP_DOOR = B("MB_WARP_DOOR");
    MB_CAVE_DOOR = B("MB_CAVE_DOOR");
    MB_STOP_SPINNING = B("MB_STOP_SPINNING");
    MB_WATERFALL = B.get("MB_WATERFALL");
    MB_ICE = B.get("MB_ICE");
    MB_THIN_ICE = B.get("MB_THIN_ICE");
    water_behaviors = {
        B("MB_POND_WATER"), B("MB_FAST_WATER"), B("MB_DEEP_WATER"), B("MB_OCEAN_WATER"),
        B.has("MB_SEMI_DEEP_WATER") ? B("MB_SEMI_DEEP_WATER") : -1,
        B.get("MB_WATERFALL"), B.get("MB_UNUSED_WATER"), B.get("MB_CYCLING_ROAD_WATER"),
    };
    step_on_warps = {
        B("MB_LADDER"), B("MB_UP_ESCALATOR"), B("MB_DOWN_ESCALATOR"), B("MB_CAVE_DOOR"),
        B("MB_FALL_WARP"), B("MB_REGULAR_WARP"), B("MB_LAVARIDGE_1F_WARP"), B("MB_UNION_ROOM_WARP"),
        B.get("MB_WARP_PAD"),
    };
    arrow_warps = {
        {B("MB_SOUTH_ARROW_WARP"), DOWN}, {B("MB_NORTH_ARROW_WARP"), UP},
        {B("MB_WEST_ARROW_WARP"), LEFT}, {B("MB_EAST_ARROW_WARP"), RIGHT},
    };
    stair_warps = {
        {B("MB_UP_LEFT_STAIR_WARP"), LEFT}, {B("MB_DOWN_LEFT_STAIR_WARP"), LEFT},
        {B("MB_UP_RIGHT_STAIR_WARP"), RIGHT}, {B("MB_DOWN_RIGHT_STAIR_WARP"), RIGHT},
    };
    spin = {
        {B("MB_SPIN_RIGHT"), RIGHT}, {B("MB_SPIN_LEFT"), LEFT}, {B("MB_SPIN_UP"), UP}, {B("MB_SPIN_DOWN"), DOWN},
    };
    jump[DOWN] = B("MB_JUMP_SOUTH");
    jump[UP] = B("MB_JUMP_NORTH");
    jump[LEFT] = B("MB_JUMP_WEST");
    jump[RIGHT] = B("MB_JUMP_EAST");
    blocked_dirs[DOWN] = {B("MB_IMPASSABLE_SOUTH"), B("MB_IMPASSABLE_SOUTHEAST"), B("MB_IMPASSABLE_SOUTHWEST")};
    blocked_dirs[UP] = {B("MB_IMPASSABLE_NORTH"), B("MB_IMPASSABLE_NORTHEAST"), B("MB_IMPASSABLE_NORTHWEST")};
    blocked_dirs[LEFT] = {B("MB_IMPASSABLE_WEST"), B("MB_IMPASSABLE_NORTHWEST"), B("MB_IMPASSABLE_SOUTHWEST")};
    blocked_dirs[RIGHT] = {B("MB_IMPASSABLE_EAST"), B("MB_IMPASSABLE_NORTHEAST"), B("MB_IMPASSABLE_SOUTHEAST")};
    if (d.emerald()){
        //  Emerald's own (src/metatile_behavior.c, src/field_control_avatar.c).
        for (const char* name : {
            "MB_INTERIOR_DEEP_WATER", "MB_SOOTOPOLIS_DEEP_WATER", "MB_NO_SURFACING", "MB_SEAWEED",
            "MB_SEAWEED_NO_SURFACING", "MB_WATER_DOOR", "MB_WATER_SOUTH_ARROW_WARP",
        }){
            water_behaviors.push_back(B(name));
        }
        for (const char* name : {
            "MB_WATER_DOOR", "MB_DEEP_SOUTH_WARP", "MB_LAVARIDGE_GYM_B1F_WARP", "MB_LAVARIDGE_GYM_1F_WARP",
            "MB_AQUA_HIDEOUT_WARP", "MB_MT_PYRE_HOLE", "MB_MOSSDEEP_GYM_WARP",
        }){
            step_on_warps.push_back(B(name));
        }
        arrow_warps[B("MB_STAIRS_OUTSIDE_ABANDONED_SHIP")] = UP;
        arrow_warps[B("MB_SHOAL_CAVE_ENTRANCE")] = DOWN;
        arrow_warps[B("MB_WATER_SOUTH_ARROW_WARP")] = DOWN;
        blocked_dirs[DOWN].push_back(B("MB_IMPASSABLE_SOUTH_AND_NORTH"));
        blocked_dirs[UP].push_back(B("MB_IMPASSABLE_SOUTH_AND_NORTH"));
        blocked_dirs[LEFT].push_back(B("MB_IMPASSABLE_WEST_AND_EAST"));
        blocked_dirs[RIGHT].push_back(B("MB_IMPASSABLE_WEST_AND_EAST"));
        //  Not to be walked on without a bike (CheckAcroBikeCollision(); the
        //  mud slides the player back down, the cracked floor breaks), and
        //  the currents, which carry the player off.
        for (const char* name : {
            "MB_BUMPY_SLOPE", "MB_ISOLATED_VERTICAL_RAIL", "MB_ISOLATED_HORIZONTAL_RAIL", "MB_VERTICAL_RAIL",
            "MB_HORIZONTAL_RAIL", "MB_MUDDY_SLOPE", "MB_CRACKED_FLOOR", "MB_CRACKED_FLOOR_HOLE",
            "MB_EASTWARD_CURRENT", "MB_WESTWARD_CURRENT", "MB_NORTHWARD_CURRENT", "MB_SOUTHWARD_CURRENT",
        }){
            no_walking.push_back(B(name));
        }
    }
    m_views.resize(d.maps().size());
}

void Engine::invalidate(){
    for (auto& v : m_views){
        v.reset();
    }
}
const MapView& Engine::view(int map) const{
    auto& v = m_views[(size_t)map];
    if (!v){
        v = std::make_unique<MapView>(*this, *d.maps()[(size_t)map]);
    }
    return *v;
}

bool Engine::is_water(int behavior) const{
    return in_vec(water_behaviors, behavior);
}
bool Engine::is_blocked_dir(int behavior, int dir) const{
    return in_vec(blocked_dirs[dir], behavior);
}

bool Engine::neighbor_tile(const MapData& m, int x, int y, int dir, const MapData*& tm, int& nx, int& ny) const{
    nx = x + DX[dir];
    ny = y + DY[dir];
    if (m.in_bounds(nx, ny)){
        tm = &m;
        return true;
    }
    int ox, oy;
    if (d.connection_target(m, nx, ny, tm, ox, oy)){
        nx = ox;
        ny = oy;
        return true;
    }
    return false;
}

bool Engine::warp_info(const MapData& m, int wx, int wy, WarpInfo& out) const{
    int beh = view(m).tile(wx, wy).behavior;
    if (beh == MB_WARP_DOOR){
        out = WarpInfo{wx, wy + 1, UP, "door"};
        return true;
    }
    auto a = arrow_warps.find(beh);
    if (a != arrow_warps.end()){
        out = WarpInfo{wx, wy, a->second, "arrow"};
        return true;
    }
    auto s = stair_warps.find(beh);
    if (s != stair_warps.end()){
        out = WarpInfo{wx, wy, s->second, "stairs"};
        return true;
    }
    if (in_vec(step_on_warps, beh)){
        out = WarpInfo{wx, wy, NO_DIR, "step"};
        return true;
    }
    return false;
}

bool Engine::warp_arrival(const MapData& m, int wx, int wy, int moving_dir, int& dm, int& ax, int& ay, int& af) const{
    int wi = m.warp_at(wx, wy);
    if (wi < 0){
        return false;
    }
    const Warp& w = m.warps[(size_t)wi];
    const MapData* dest = d.find(w.dest_map);
    if (dest == nullptr || dest->id != w.dest_map){
        return false;
    }
    //  int(w["dest_warp_id"]): base 10, Python indexing (negative from the end).
    int64_t idx;
    {
        std::string s = w.dest_warp_id;
        bool ok = !s.empty();
        size_t b = 0, e = s.size();
        while (b < e && std::isspace((unsigned char)s[b])) b++;
        while (e > b && std::isspace((unsigned char)s[e - 1])) e--;
        s = s.substr(b, e - b);
        size_t i = 0;
        bool neg = false;
        if (i < s.size() && (s[i] == '+' || s[i] == '-')){
            neg = s[i] == '-';
            i++;
        }
        if (i >= s.size()){
            ok = false;
        }
        int64_t v = 0;
        for (; ok && i < s.size(); i++){
            if (s[i] == '_' && i + 1 < s.size() && std::isdigit((unsigned char)s[i + 1]) && i > 0 && std::isdigit((unsigned char)s[i - 1])){
                continue;
            }
            if (!std::isdigit((unsigned char)s[i])){
                ok = false;
                break;
            }
            v = v * 10 + (s[i] - '0');
        }
        if (!ok){
            return false;
        }
        idx = neg ? -v : v;
    }
    int64_t n = (int64_t)dest->warps.size();
    if (idx < 0){
        idx += n;
    }
    if (idx < 0 || idx >= n){
        return false;
    }
    const Warp& dw = dest->warps[(size_t)idx];
    int dx = dw.x, dy = dw.y;
    int beh = view(*dest).tile(dx, dy).behavior;
    dm = dest->index;
    ax = dx;
    ay = dy;
    if (beh == MB_WARP_DOOR || beh == MB_CAVE_DOOR){
        ay = dy + 1;
        af = DOWN;
        return true;
    }
    if (d.emerald()){
        //  A geyser of the Lavaridge Gym throws the player up through the
        //  hole above it, and one tile to the right (src/field_effect.c,
        //  LavaridgeGymB1FWarpExitEffect_PopOut()). The fall the other way
        //  ends on the hole's own tile, facing down.
        if (view(m).tile(wx, wy).behavior == B("MB_LAVARIDGE_GYM_B1F_WARP")){
            ax = dx + 1;
            af = RIGHT;
            return true;
        }
        //  src/overworld.c, GetAdjustedInitialDirection(); after a cave's or
        //  an underwater door the player takes one step
        //  (src/field_screen_effect.c, Task_ExitNonAnimDoor()).
        if (beh == B("MB_DEEP_SOUTH_WARP")){ ay = dy - 1; af = UP; return true; }
        if (beh == B("MB_WATER_DOOR") || beh == B("MB_PETALBURG_GYM_DOOR")){ ay = dy + 1; af = DOWN; return true; }
        auto arrow = arrow_warps.find(beh);
        if (arrow != arrow_warps.end()){ af = opposite(arrow->second); return true; }
        af = beh == B("MB_LADDER") ? moving_dir : DOWN;
        return true;
    }
    if (beh == B("MB_SOUTH_ARROW_WARP")){ af = UP; return true; }
    if (beh == B("MB_NORTH_ARROW_WARP")){ af = DOWN; return true; }
    if (beh == B("MB_WEST_ARROW_WARP")){ af = RIGHT; return true; }
    if (beh == B("MB_EAST_ARROW_WARP")){ af = LEFT; return true; }
    if (beh == B("MB_UP_RIGHT_STAIR_WARP") || beh == B("MB_DOWN_RIGHT_STAIR_WARP")){ af = LEFT; return true; }
    if (beh == B("MB_UP_LEFT_STAIR_WARP") || beh == B("MB_DOWN_LEFT_STAIR_WARP")){ af = RIGHT; return true; }
    af = moving_dir;
    return true;
}

static inline int keep_elev(int elev, int tile_elev){
    return (tile_elev == 0 || tile_elev == 15) ? elev : tile_elev;
}

void Engine::edges(const Node& node, const Goals& goals, std::vector<std::pair<Node, Edge>>& out) const{
    out.clear();
    const MapData& m = *d.maps()[(size_t)node.map];
    int x = node.x, y = node.y, elev = node.elev;
    bool surfing = node.surf;
    const MapView& v = view(m);
    Tile cur = v.tile(x, y);
    int cur_beh = cur.behavior;
    int cur_elev_tile = cur.elevation;

    if (!surfing){
        //  Mats and stairs: standing on the warp tile.
        if (m.warp_at(x, y) >= 0){
            WarpInfo info;
            if (warp_info(m, x, y, info) && (std::string(info.kind) == "arrow" || std::string(info.kind) == "stairs")){
                int dm, ax, ay, af;
                if (warp_arrival(m, x, y, info.push, dm, ax, ay, af) && can_stand(dm, ax, ay, true)){
                    Edge e;
                    e.kind = EdgeKind::WARP;
                    e.dir = info.push;
                    e.cost = COST_WARP;
                    e.has_warp = true;
                    e.warp_map = m.index;
                    e.warp_x = x;
                    e.warp_y = y;
                    e.arrive_facing = af;
                    e.warp_kind = info.kind;
                    out.emplace_back(node_at(dm, ax, ay), e);
                }
            }
        }
        //  Doors: standing below the door, pressing up.
        const MapData* um;
        int ux, uy;
        if (neighbor_tile(m, x, y, UP, um, ux, uy) && um->index == m.index){
            if (m.warp_at(ux, uy) >= 0 && v.tile(ux, uy).behavior == MB_WARP_DOOR){
                int dm, ax, ay, af;
                if (warp_arrival(m, ux, uy, UP, dm, ax, ay, af) && can_stand(dm, ax, ay, true)){
                    Edge e;
                    e.kind = EdgeKind::WARP;
                    e.dir = UP;
                    e.cost = COST_WARP;
                    e.has_warp = true;
                    e.warp_map = m.index;
                    e.warp_x = ux;
                    e.warp_y = uy;
                    e.arrive_facing = af;
                    e.warp_kind = "door";
                    out.emplace_back(node_at(dm, ax, ay), e);
                }
            }
        }
    }

    for (int dir = 0; dir < 4; dir++){
        if (is_blocked_dir(cur_beh, dir)){
            continue;
        }
        const MapData* tm;
        int nx, ny;
        if (!neighbor_tile(m, x, y, dir, tm, nx, ny)){
            continue;
        }
        const MapView& tv = view(*tm);
        Tile tt = tv.tile(nx, ny);
        int col = tt.collision, telev = tt.elevation, tbeh = tt.behavior;
        bool goal = goals.contains(tm->index, nx, ny);

        //  Cut trees.
        if (tv.cut_tree(nx, ny) && !surfing){
            if (state->ability("cut")){
                Edge e;
                e.kind = EdgeKind::CUT;
                e.dir = dir;
                e.cost = COST_CUT + COST_STEP;
                e.has_risk = true;
                e.risk = tile_risk(tv, nx, ny, false);
                out.emplace_back(Node{tm->index, nx, ny, elev, false}, e);
            }
            continue;
        }
        //  Rock Smash rocks.
        if (tv.smash_rock(nx, ny) && !surfing){
            if (state->ability("rock_smash")){
                Edge e;
                e.kind = EdgeKind::SMASH;
                e.dir = dir;
                e.cost = COST_CUT + COST_STEP + 6.0;
                e.has_risk = true;
                e.risk = tile_risk(tv, nx, ny, false);
                out.emplace_back(Node{tm->index, nx, ny, elev, false}, e);
            }
            continue;
        }
        //  Card key doors: interact with the closed door, then walk in.
        if (const SilphDoor* door = tv.door(nx, ny)){
            if (!surfing && state->flags.count("FLAG_HIDE_SILPH_CO_5F_CARD_KEY")){
                auto it = door->open.find(XY(nx, ny));
                int ocol = it == door->open.end() ? 0 : it->second.collision;
                if (!ocol){
                    Edge e;
                    e.kind = EdgeKind::DOOR;
                    e.dir = dir;
                    e.cost = 15.0 + COST_STEP;
                    e.flag = door->flag;
                    e.has_risk = true;
                    out.emplace_back(Node{tm->index, nx, ny, keep_elev(elev, telev), false}, e);
                    continue;
                }
            }
        }
        //  Item balls in the way: pick them up (not from the water).
        if (const std::string* item = tv.item(nx, ny)){
            if (surfing){
                continue;
            }
            Edge e;
            e.kind = EdgeKind::ITEM;
            e.dir = dir;
            e.cost = COST_ITEM + COST_STEP;
            e.flag = *item;
            e.has_risk = true;
            e.risk = tile_risk(tv, nx, ny, false);
            out.emplace_back(Node{tm->index, nx, ny, keep_elev(elev, telev), false}, e);
            continue;
        }
        //  Ledges.
        if (tbeh == jump[dir] && !surfing){
            const MapData* lm;
            int lx, ly;
            if (!neighbor_tile(*tm, nx, ny, dir, lm, lx, ly)){
                continue;
            }
            const MapView& lv = view(*lm);
            Tile lt = lv.tile(lx, ly);
            if (lt.collision || lv.blocked(lx, ly)){
                continue;
            }
            //  The landing counts as a step (src/field_control_avatar.c,
            //  tookStep): a hole or geyser there takes the player along at
            //  once, a scene starts. The way goes past it.
            if ((lm->warp_at(lx, ly) >= 0 && in_vec(step_on_warps, lt.behavior))
                || (lv.trigger(lx, ly) && !goals.contains(lm->index, lx, ly))){
                continue;
            }
            Edge e;
            e.kind = EdgeKind::JUMP;
            e.dir = dir;
            e.cost = 2 * COST_STEP + COST_LEDGE + lv.soft(lx, ly);
            e.has_risk = true;
            e.risk = tile_risk(lv, lx, ly, false);
            out.emplace_back(Node{lm->index, lx, ly, keep_elev(elev, lt.elevation), false}, e);
            continue;
        }
        if (tbeh == jump[0] || tbeh == jump[1] || tbeh == jump[2] || tbeh == jump[3]){
            continue;
        }
        //  Waterfalls.
        if (tbeh == MB_WATERFALL){
            if (surfing && dir == UP && state->ability("waterfall")){
                const MapData* cm = tm;
                int cx = nx, cy = ny, tiles = 1;
                while (true){
                    const MapData* um;
                    int ux, uy;
                    if (!neighbor_tile(*cm, cx, cy, UP, um, ux, uy)){
                        break;
                    }
                    cm = um;
                    cx = ux;
                    cy = uy;
                    if (view(*cm).tile(cx, cy).behavior != MB_WATERFALL){
                        break;
                    }
                    tiles++;
                }
                if (can_stand(cm->index, cx, cy) || is_water(view(*cm).tile(cx, cy).behavior)){
                    Edge e;
                    e.kind = EdgeKind::WATERFALL;
                    e.dir = UP;
                    e.tiles = tiles;
                    e.cost = COST_SURF_START + 2 * COST_STEP * tiles;
                    e.has_risk = true;
                    out.emplace_back(Node{cm->index, cx, cy, 1, true}, e);
                }
            }
            continue;
        }

        if (is_blocked_dir(tbeh, opposite(dir)) || in_vec(no_walking, tbeh)){
            continue;
        }
        if (tv.blocked(nx, ny) || tv.boulder(nx, ny)){
            continue;
        }

        bool water = is_water(tbeh);
        if (surfing){
            if (water && !col){
                if (!(telev == 0 || telev == 15 || telev == 1)){
                    continue;
                }
                out.emplace_back(Node{tm->index, nx, ny, 1, true}, walk_edge(tv, nx, ny, dir, true, goal));
                continue;
            }
            //  Leaving the water.
            if (!col && telev == 3){
                Edge e;
                e.kind = EdgeKind::DISMOUNT;
                e.dir = dir;
                e.cost = COST_STEP + 2;
                e.has_risk = true;
                e.risk = tile_risk(tv, nx, ny, false);
                out.emplace_back(Node{tm->index, nx, ny, 3, false}, e);
            }
            continue;
        }

        if (col){
            continue;
        }
        //  Starting to surf: only from elevation 3.
        if (water && telev == 1 && elev != 1){
            if (elev != 3){
                continue;
            }
            if (state->ability("surf")){
                Edge e;
                e.kind = EdgeKind::SURF_START;
                e.dir = dir;
                e.cost = COST_SURF_START;
                e.has_risk = true;
                e.risk = tile_risk(tv, nx, ny, true);
                out.emplace_back(Node{tm->index, nx, ny, 1, true}, e);
            }
            continue;
        }
        if (elev != 0 && !(telev == 0 || telev == 15) && telev != elev){
            continue;
        }
        if (!goal && tv.trigger(nx, ny)){
            continue;
        }
        if (tm->warp_at(nx, ny) >= 0 && in_vec(step_on_warps, tbeh)){
            int dm, ax, ay, af;
            if (warp_arrival(*tm, nx, ny, dir, dm, ax, ay, af)){
                if (can_stand(dm, ax, ay, true) || goal){
                    Edge e;
                    e.kind = EdgeKind::STEPWARP;
                    e.dir = dir;
                    e.cost = COST_WARP;
                    e.has_warp = true;
                    e.warp_map = tm->index;
                    e.warp_x = nx;
                    e.warp_y = ny;
                    e.arrive_facing = af;
                    out.emplace_back(node_at(dm, ax, ay), e);
                }
            }
            continue;
        }
        //  Ice: slide on until a tile that is not ice, or one in the way.
        if (tbeh == MB_ICE){
            Slide s = ice_slide(tm, nx, ny, dir);
            int se = view(s.map).tile(s.x, s.y).elevation;
            Edge e;
            e.kind = EdgeKind::SPIN;
            e.dir = dir;
            e.slide_dir = s.dir;
            e.slide_tiles = s.tiles;
            e.cost = COST_STEP + COST_SPIN * s.tiles;
            e.has_risk = true;
            e.risk = tile_risk(tv, nx, ny, false);
            out.emplace_back(Node{s.map, s.x, s.y, keep_elev(elev, se), false}, e);
            continue;
        }
        //  Thin ice: cracks when walked on, breaks the second time.
        if (tbeh == MB_THIN_ICE){
            bool cracked = false;
            auto ic = state->ice_cracked.find(tm->id);
            if (ic != state->ice_cracked.end()){
                cracked = ic->second.count(XY(nx, ny)) != 0;
            }
            if (cracked){
                if (tm->id == "MAP_FOUR_ISLAND_ICEFALL_CAVE_1F"){
                    const MapData* below = d.find("MAP_FOUR_ISLAND_ICEFALL_CAVE_B1F");
                    if (below != nullptr && below->id == "MAP_FOUR_ISLAND_ICEFALL_CAVE_B1F" && can_stand(below->index, nx, ny, true)){
                        Edge e;
                        e.kind = EdgeKind::STEPWARP;
                        e.dir = dir;
                        e.cost = COST_WARP + 10.0;
                        e.has_warp = true;
                        e.warp_map = tm->index;
                        e.warp_x = nx;
                        e.warp_y = ny;
                        e.arrive_facing = dir;
                        out.emplace_back(node_at(below->index, nx, ny), e);
                    }
                }
                continue;
            }
            Edge e = walk_edge(tv, nx, ny, dir, false, goal);
            e.cost = COST_STEP * 3;
            out.emplace_back(Node{tm->index, nx, ny, keep_elev(elev, telev), false}, e);
            continue;
        }
        //  Spinners.
        auto sp = spin.find(tbeh);
        if (sp != spin.end()){
            std::optional<Slide> s = slide(tm, nx, ny, sp->second);
            if (!s){
                continue;
            }
            int se = view(s->map).tile(s->x, s->y).elevation;
            Edge e;
            e.kind = EdgeKind::SPIN;
            e.dir = dir;
            e.slide_dir = s->dir;
            e.slide_tiles = s->tiles;
            e.cost = COST_STEP + COST_SPIN * s->tiles;
            e.has_risk = true;
            e.risk = tile_risk(tv, nx, ny, false);
            out.emplace_back(Node{s->map, s->x, s->y, keep_elev(elev, se), false}, e);
            continue;
        }
        int new_elev = (telev == 15 || cur_elev_tile == 15) ? elev : telev;
        Edge e = walk_edge(tv, nx, ny, dir, false, goal, new_elev);
        if (!goal && tm->index == m.index){
            if (const std::vector<SightEntry>* sight = v.sight(x, y)){
                for (const SightEntry& s : *sight){
                    if (!s.predictable && s.sees(elev) && s.dist >= 2 && dir == opposite(s.dir) && !(approached.first == m.index && approached.second == s.key)){
                        e.cost += COST_TOWARD_TRAINER;
                        break;
                    }
                }
            }
        }
        out.emplace_back(Node{tm->index, nx, ny, new_elev, false}, e);
    }
}

Edge Engine::walk_edge(const MapView& tv, int x, int y, int dir, bool surfing, bool, int elevation) const{
    Edge e;
    e.kind = surfing ? EdgeKind::SURF : EdgeKind::WALK;
    e.dir = dir;
    double cost = COST_STEP + tv.soft(x, y);
    uint8_t risk = tile_risk(tv, x, y, surfing, -1, elevation);
    if (risk & RISK_ENCOUNTER){
        cost += surfing ? COST_WATER_ENCOUNTER : COST_LAND_ENCOUNTER;
    }
    if (risk & RISK_TRAINER){
        const std::vector<SightEntry>* sight = approached.first == tv.m.index ? tv.sight(x, y) : nullptr;
        if (sight == nullptr || std::any_of(sight->begin(), sight->end(), [&](const SightEntry& s){ return s.sees(elevation) && s.key != approached.second; })){
            cost += COST_TRAINER_SIGHT;
        }
    }
    e.cost = cost;
    e.has_risk = true;
    e.risk = risk;
    return e;
}

uint8_t Engine::tile_risk(const MapView& tv, int x, int y, bool surfing, int repel, int elevation) const{
    uint8_t risk = 0;
    int enc = tv.tile(x, y).encounter;
    bool on = repel < 0 ? state->repel_left > REPEL_MARGIN : repel != 0;
    if (on){
    }else if (surfing){
        if (enc == 2 && tv.water_enc){
            risk |= RISK_ENCOUNTER;
        }
    }else{
        if (enc == 1 && tv.land_enc){
            risk |= RISK_ENCOUNTER;
        }
    }
    const std::vector<SightEntry>* sight = tv.sight(x, y);
    if (sight != nullptr && std::any_of(sight->begin(), sight->end(), [&](const SightEntry& s){ return s.sees(elevation); })){
        risk |= RISK_TRAINER;
    }
    return risk;
}

Engine::Slide Engine::ice_slide(const MapData* m, int x, int y, int dir) const{
    int tiles = 0;
    while (tiles < 100){
        if (view(*m).tile(x, y).behavior != MB_ICE){
            break;
        }
        const MapData* tm;
        int nx, ny;
        if (!neighbor_tile(*m, x, y, dir, tm, nx, ny)){
            break;
        }
        const MapView& tv = view(*tm);
        Tile t = tv.tile(nx, ny);
        if (t.collision || tv.blocked(nx, ny) || tv.boulder(nx, ny) || is_blocked_dir(t.behavior, opposite(dir))){
            break;
        }
        m = tm;
        x = nx;
        y = ny;
        tiles++;
    }
    return Slide{m->index, x, y, dir, tiles};
}

std::optional<Engine::Slide> Engine::slide(const MapData* m, int x, int y, int dir) const{
    int tiles = 0;
    //  (The key is (x, y, d) without the map, as in engine.py.)
    std::set<std::tuple<int, int, int>> seen;
    while (true){
        if (!seen.emplace(x, y, dir).second || tiles > 200){
            return std::nullopt;
        }
        int beh = view(*m).tile(x, y).behavior;
        if (beh == MB_STOP_SPINNING){
            return Slide{m->index, x, y, dir, tiles};
        }
        auto sp = spin.find(beh);
        if (sp != spin.end()){
            dir = sp->second;
        }
        const MapData* tm;
        int nx, ny;
        if (!neighbor_tile(*m, x, y, dir, tm, nx, ny)){
            return Slide{m->index, x, y, dir, tiles};
        }
        const MapView& tv = view(*tm);
        Tile t = tv.tile(nx, ny);
        if (t.collision || tv.blocked(nx, ny) || is_blocked_dir(t.behavior, opposite(dir))){
            return Slide{m->index, x, y, dir, tiles};
        }
        m = tm;
        x = nx;
        y = ny;
        tiles++;
    }
}

bool Engine::can_stand(int map, int x, int y, bool warp_target) const{
    const MapData& m = *d.maps()[(size_t)map];
    if (!m.in_bounds(x, y)){
        return false;
    }
    const MapView& v = view(m);
    if (warp_target && m.warp_at(x, y) >= 0){
        return !v.blocked(x, y);
    }
    return !v.tile(x, y).collision && !v.blocked(x, y);
}

Node Engine::node_at(int map, int x, int y) const{
    int e = view(map).tile(x, y).elevation;
    if (e == 0 || e == 15){
        e = 3;
    }
    return Node{map, x, y, e, false};
}


//  ----------------------------------------------------------------- search
namespace{

//  (node, facing) packed: map 12 bits, x and y 16 bits each (signed), elev
//  4 bits, surf 1 bit, facing 3 bits.
uint64_t pack(const Node& n, int facing){
    return ((uint64_t)(uint32_t)n.map << 52)
        | ((uint64_t)(uint16_t)(int16_t)n.x << 36)
        | ((uint64_t)(uint16_t)(int16_t)n.y << 20)
        | ((uint64_t)(n.elev & 0xF) << 16)
        | ((uint64_t)(n.surf ? 1 : 0) << 15)
        | (uint64_t)(facing + 1);
}

struct HeapItem{
    double cost;
    uint64_t counter;
    uint64_t key;
    bool operator>(const HeapItem& o) const{
        if (cost != o.cost){
            return cost > o.cost;
        }
        return counter > o.counter;
    }
};

struct Prev{
    uint64_t from;
    Edge edge;
};

}

std::optional<std::vector<RouteStep>> Engine::route(
    const Node& start, const Goals& goals, int start_facing,
    size_t max_nodes, const std::set<int>* allowed_maps
) const{
    struct StateInfo{
        Node node;
        int facing;
    };
    std::unordered_map<uint64_t, double> dist;
    std::unordered_map<uint64_t, Prev> prev;
    std::unordered_map<uint64_t, StateInfo> info;
    uint64_t start_key = pack(start, start_facing);
    dist[start_key] = 0.0;
    info[start_key] = StateInfo{start, start_facing};
    std::priority_queue<HeapItem, std::vector<HeapItem>, std::greater<HeapItem>> heap;
    heap.push(HeapItem{0.0, 0, start_key});
    uint64_t counter = 0;
    bool found = false;
    uint64_t found_key = 0;
    size_t expanded = 0;
    std::vector<std::pair<Node, Edge>> next;
    while (!heap.empty()){
        HeapItem top = heap.top();
        heap.pop();
        auto dt = dist.find(top.key);
        if (top.cost > (dt == dist.end() ? std::numeric_limits<double>::infinity() : dt->second)){
            continue;
        }
        const StateInfo si = info[top.key];
        const Node& node = si.node;
        if (goals.contains(node.map, node.x, node.y)){
            found = true;
            found_key = top.key;
            break;
        }
        expanded++;
        if (expanded > max_nodes){
            break;
        }
        edges(node, goals, next);
        for (auto& ne : next){
            const Node& nxt = ne.first;
            const Edge& edge = ne.second;
            if (allowed_maps != nullptr && allowed_maps->count(nxt.map) == 0){
                continue;
            }
            int dir = edge.dir;
            double turn = (si.facing != NO_DIR && dir != si.facing) ? COST_TURN : 0.0;
            int nf = edge.arrive_facing != NO_DIR ? edge.arrive_facing
                   : edge.slide_dir != NO_DIR ? edge.slide_dir
                   : dir;
            uint64_t ns = pack(nxt, nf);
            double nc = top.cost + edge.cost + turn;
            auto it = dist.find(ns);
            if (it == dist.end() || nc < it->second){
                dist[ns] = nc;
                prev[ns] = Prev{top.key, edge};
                info[ns] = StateInfo{nxt, nf};
                counter++;
                heap.push(HeapItem{nc, counter, ns});
            }
        }
    }
    if (!found){
        return std::nullopt;
    }
    std::vector<RouteStep> out;
    uint64_t s = found_key;
    while (true){
        auto it = prev.find(s);
        if (it == prev.end()){
            break;
        }
        out.push_back(RouteStep{it->second.edge, info[s].node});
        s = it->second.from;
    }
    std::reverse(out.begin(), out.end());
    return out;
}


//  ----------------------------------------------------------------- JSON
std::string node_json(const Decomp& d, const Node& n){
    std::string out = "[";
    python_json_string(out, d.maps()[(size_t)n.map]->id);
    out += ",";
    out += std::to_string(n.x);
    out += ",";
    out += std::to_string(n.y);
    out += ",";
    out += std::to_string(n.elev);
    out += n.surf ? ",true]" : ",false]";
    return out;
}

std::string edge_json(const Decomp& d, const Edge& e){
    //  Keys in sorted order, as json.dumps(sort_keys=True).
    std::string out = "{";
    if (e.arrive_facing != NO_DIR){
        out += "\"arrive_facing\":\"";
        out += dir_name(e.arrive_facing);
        out += "\",";
    }
    out += "\"cost\":";
    out += python_float_repr(e.cost);
    out += ",\"dir\":";
    if (e.dir == NO_DIR){
        out += "null";
    }else{
        out += "\"";
        out += dir_name(e.dir);
        out += "\"";
    }
    if (!e.flag.empty()){
        out += ",\"flag\":";
        python_json_string(out, e.flag);
    }
    out += ",\"kind\":\"";
    out += edge_kind_name(e.kind);
    out += "\"";
    if (e.has_risk){
        out += ",\"risk\":[";
        bool first = true;
        if (e.risk & RISK_ENCOUNTER){
            out += "\"encounter\"";
            first = false;
        }
        if (e.risk & RISK_TRAINER){
            out += first ? "\"trainer\"" : ",\"trainer\"";
        }
        out += "]";
    }
    if (e.slide_dir != NO_DIR){
        out += ",\"slide_dir\":\"";
        out += dir_name(e.slide_dir);
        out += "\"";
    }
    if (e.slide_tiles >= 0){
        out += ",\"slide_tiles\":";
        out += std::to_string(e.slide_tiles);
    }
    if (e.tiles >= 0){
        out += ",\"tiles\":";
        out += std::to_string(e.tiles);
    }
    if (e.has_warp){
        out += ",\"warp\":[";
        python_json_string(out, d.maps()[(size_t)e.warp_map]->id);
        out += ",";
        out += std::to_string(e.warp_x);
        out += ",";
        out += std::to_string(e.warp_y);
        out += "]";
    }
    if (e.warp_kind != nullptr){
        out += ",\"warp_kind\":\"";
        out += e.warp_kind;
        out += "\"";
    }
    out += "}";
    return out;
}


int fixed_facing_of(const std::string& movement){
    return fixed_facing(movement);
}



}
}
