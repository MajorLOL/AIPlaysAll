/*  FRLG Story Generator: the battle data of the AutoStory (gen_dex.py)
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  Writes PokemonFRLG_AutoStoryDex.h: move, species and type data for the
 *  AutoStory's battle logic, from the pret/pokefirered decompilation
 *    src/data/battle_moves.h          power, type, accuracy, pp, effect
 *    src/data/text/move_names.h       in-game move names
 *    src/data/pokemon/species_info.h  species types and base stats
 *    src/data/text/species_names.h    species names (-> Pokemon Automation slugs)
 *    src/battle_main.c                gTypeEffectiveness
 *  byte for byte as gen_dex.py writes it.
 *
 */

#include <cstdio>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <regex>
#include "Decomp.h"
#include "Dex.h"

namespace PokemonAutomation{
namespace FRLGStoryGen{


namespace{

const char* const TYPES[] = {
    "NORMAL", "FIGHTING", "FLYING", "POISON", "GROUND", "ROCK", "BUG", "GHOST", "STEEL",
    "MYSTERY", "FIRE", "WATER", "GRASS", "ELECTRIC", "PSYCHIC", "ICE", "DRAGON", "DARK",
};

//  How the battle logic values a move (see AutoStoryDex::MoveClass).
const std::map<std::string, std::string>& effect_class(){
    static const std::map<std::string, std::string> table{
        {"EFFECT_LEVEL_DAMAGE", "LEVEL_DAMAGE"}, {"EFFECT_PSYWAVE", "LEVEL_DAMAGE"},
        {"EFFECT_DRAGON_RAGE", "FIXED_40"}, {"EFFECT_SONICBOOM", "FIXED_20"}, {"EFFECT_SUPER_FANG", "FIXED_20"},
        {"EFFECT_OHKO", "AVOID"}, {"EFFECT_EXPLOSION", "AVOID"}, {"EFFECT_DREAM_EATER", "AVOID"},
        {"EFFECT_SNORE", "AVOID"}, {"EFFECT_FOCUS_PUNCH", "AVOID"}, {"EFFECT_SPIT_UP", "AVOID"},
        {"EFFECT_COUNTER", "AVOID"}, {"EFFECT_MIRROR_COAT", "AVOID"}, {"EFFECT_BIDE", "AVOID"},
        {"EFFECT_FUTURE_SIGHT", "AVOID"}, {"EFFECT_FALSE_SWIPE", "WEAK"},
        {"EFFECT_RECHARGE", "HALF"}, {"EFFECT_TWO_TURNS_ATTACK", "HALF"}, {"EFFECT_SOLAR_BEAM", "HALF"},
        {"EFFECT_SKY_ATTACK", "HALF"}, {"EFFECT_SKULL_BASH", "HALF"}, {"EFFECT_RAZOR_WIND", "HALF"},
        {"EFFECT_SEMI_INVULNERABLE", "HALF"},
        {"EFFECT_MULTI_HIT", "TIMES_3"}, {"EFFECT_DOUBLE_HIT", "TIMES_2"}, {"EFFECT_TWINEEDLE", "TIMES_2"},
        {"EFFECT_TRIPLE_KICK", "TIMES_2"}, {"EFFECT_BEAT_UP", "AVOID"},
        {"EFFECT_RECOIL", "RECOIL"}, {"EFFECT_DOUBLE_EDGE", "RECOIL"}, {"EFFECT_RECOIL_IF_MISS", "RECOIL"},
        {"EFFECT_FLAIL", "VARIABLE"}, {"EFFECT_RETURN", "VARIABLE"}, {"EFFECT_FRUSTRATION", "VARIABLE"},
        {"EFFECT_LOW_KICK", "VARIABLE"}, {"EFFECT_PRESENT", "VARIABLE"}, {"EFFECT_MAGNITUDE", "VARIABLE"},
        {"EFFECT_HIDDEN_POWER", "VARIABLE"}, {"EFFECT_ENDEAVOR", "AVOID"}, {"EFFECT_ERUPTION", "VARIABLE"},
        {"EFFECT_WEATHER_BALL", "VARIABLE"}, {"EFFECT_REVENGE", "VARIABLE"}, {"EFFECT_SMELLINGSALT", "VARIABLE"},
        {"EFFECT_FACADE", "VARIABLE"}, {"EFFECT_ROLLOUT", "VARIABLE"}, {"EFFECT_FURY_CUTTER", "VARIABLE"},
        {"EFFECT_PURSUIT", "VARIABLE"},
    };
    return table;
}

bool is_word(char c){
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_';
}
bool is_space(char c){
    return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f' || c == '\v';
}
std::string strip(const std::string& s){
    size_t b = 0, e = s.size();
    while (b < e && is_space(s[b])) b++;
    while (e > b && is_space(s[e - 1])) e--;
    return s.substr(b, e - b);
}
void replace_all(std::string& s, const std::string& a, const std::string& b){
    size_t p = 0;
    while ((p = s.find(a, p)) != std::string::npos){
        s.replace(p, a.size(), b);
        p += b.size();
    }
}

//  \[(PREFIXword)\]\s*=\s*\{ at p: the key and where the body starts.
bool block_head(const std::string& text, size_t p, const std::string& prefix, std::string& key, size_t& body){
    if (text.compare(p, 1 + prefix.size(), "[" + prefix) != 0){
        return false;
    }
    size_t e = p + 1 + prefix.size();
    while (e < text.size() && is_word(text[e])) e++;
    if (e >= text.size() || text[e] != ']'){
        return false;
    }
    key = text.substr(p + 1, e - p - 1);
    e++;
    while (e < text.size() && is_space(text[e])) e++;
    if (e >= text.size() || text[e] != '=') return false;
    e++;
    while (e < text.size() && is_space(text[e])) e++;
    if (e >= text.size() || text[e] != '{') return false;
    body = e + 1;
    return true;
}

//  [PREFIX_X] = { ... \n }, blocks: (key, body) in order, a later block of
//  the same key in the first one's place (a Python dict).
std::vector<std::pair<std::string, std::string>> parse_blocks(const std::string& text, const std::string& prefix){
    std::vector<std::pair<std::string, std::string>> out;
    std::map<std::string, size_t> index;
    size_t p = 0;
    while ((p = text.find("[" + prefix, p)) != std::string::npos){
        std::string key;
        size_t body;
        if (!block_head(text, p, prefix, key, body)){
            p++;
            continue;
        }
        //  The first "}," reached from a newline over whitespace only.
        size_t end = std::string::npos;
        size_t match_end = 0;
        for (size_t q = text.find("},", body); q != std::string::npos; q = text.find("},", q + 1)){
            size_t s = q;
            size_t nl = std::string::npos;
            while (s > body && is_space(text[s - 1])){
                s--;
                if (text[s] == '\n'){
                    nl = s;
                }
            }
            if (nl != std::string::npos){
                end = nl;
                match_end = q + 2;
                break;
            }
        }
        if (end == std::string::npos){
            p++;
            continue;
        }
        std::string b = text.substr(body, end - body);
        auto it = index.find(key);
        if (it == index.end()){
            index[key] = out.size();
            out.emplace_back(key, b);
        }else{
            out[it->second].second = b;
        }
        p = match_end;
    }
    return out;
}

//  \.name\s*=\s*([^,\n]+), stripped; false when there is none.
bool field(const std::string& body, const std::string& name, std::string& out){
    std::regex re("\\." + name + "\\s*=\\s*([^,\\n]+)");
    std::smatch m;
    if (!std::regex_search(body, m, re)){
        return false;
    }
    out = strip(m[1].str());
    return true;
}
int int_field(const std::string& body, const std::string& name){
    std::string v;
    if (!field(body, name, v) || v.empty()){
        return 0;
    }
    return std::stoi(v);
}

std::map<std::string, std::string> names_of(const std::string& text, const std::string& prefix){
    std::regex re("\\[(" + prefix + "\\w+)\\]\\s*=\\s*_\\(\"([^\"]*)\"\\)");
    std::map<std::string, std::string> out;
    for (auto it = std::sregex_iterator(text.begin(), text.end(), re); it != std::sregex_iterator(); ++it){
        out[(*it)[1].str()] = (*it)[2].str();
    }
    return out;
}

std::string slug_of(const std::string& name){
    std::string s;
    for (char c : name){
        s += (c >= 'A' && c <= 'Z') ? (char)(c - 'A' + 'a') : c;
    }
    replace_all(s, "\xE2\x99\x80", "-f");
    replace_all(s, "\xE2\x99\x82", "-m");
    replace_all(s, "{female}", "-f");
    replace_all(s, "{male}", "-m");
    replace_all(s, ". ", "-");
    replace_all(s, ".", "");
    replace_all(s, "'", "");
    replace_all(s, " ", "-");
    if (s == "farfetchd"){
        s = "farfetch-d";
    }
    return s;
}

std::string cstr(const std::string& s){
    std::string out = "\"";
    for (char c : s){
        if (c == '\\' || c == '"'){
            out += '\\';
        }
        out += c;
    }
    return out + "\"";
}

//  name.encode("ascii", "replace"): "?" for each character beyond ASCII.
std::string ascii_replace(const std::string& s){
    std::string out;
    for (size_t i = 0; i < s.size();){
        unsigned char c = (unsigned char)s[i];
        if (c < 0x80){
            out += (char)c;
            i++;
            continue;
        }
        size_t n = c >= 0xF0 ? 4 : c >= 0xE0 ? 3 : c >= 0xC0 ? 2 : 1;
        out += '?';
        i += n;
    }
    return out;
}

}


std::string dex_header(const std::string& root, std::string& summary){
    std::string moves_text = read_file(join_path(root, "src/data/battle_moves.h"));
    std::map<std::string, std::string> move_names = names_of(read_file(join_path(root, "src/data/text/move_names.h")), "MOVE_");
    static const std::set<std::string> HM{
        "MOVE_CUT", "MOVE_FLY", "MOVE_SURF", "MOVE_STRENGTH", "MOVE_FLASH", "MOVE_ROCK_SMASH", "MOVE_WATERFALL", "MOVE_DIVE",
    };
    std::vector<std::string> move_lines;
    for (const auto& kb : parse_blocks(moves_text, "MOVE_")){
        const std::string& key = kb.first;
        const std::string& body = kb.second;
        auto nt = move_names.find(key);
        if (key == "MOVE_NONE" || nt == move_names.end()){
            continue;
        }
        std::string effect;
        bool has_effect = field(body, "effect", effect);
        int power = int_field(body, "power");
        std::string mtype;
        field(body, "type", mtype);
        replace_all(mtype, "TYPE_", "");
        int acc = int_field(body, "accuracy");
        int pp = int_field(body, "pp");
        std::string cls = power > 0 ? "DAMAGE" : "STATUS";
        if (has_effect){
            auto ct = effect_class().find(effect);
            if (ct != effect_class().end()){
                cls = ct->second;
            }
        }
        if (power == 0 && cls == "DAMAGE"){
            cls = "STATUS";
        }
        char buf[512];
        std::snprintf(buf, sizeof(buf), "        {%s, Type::%s, %d, %d, %d, MoveClass::%s, %s},",
            cstr(nt->second).c_str(), mtype.c_str(), power, acc, pp, cls.c_str(), HM.count(key) ? "true" : "false");
        move_lines.push_back(buf);
    }

    std::string species_text = read_file(join_path(root, "src/data/pokemon/species_info.h"));
    std::map<std::string, std::string> sp_names = names_of(read_file(join_path(root, "src/data/text/species_names.h")), "SPECIES_");
    std::vector<std::string> species_lines;
    {
        static const std::regex types(R"(\.types\s*=\s*\{\s*TYPE_(\w+)\s*,\s*TYPE_(\w+)\s*\})");
        size_t p = 0;
        while ((p = species_text.find("[SPECIES_", p)) != std::string::npos){
            std::string key;
            size_t body;
            if (!block_head(species_text, p, "SPECIES_", key, body)){
                p++;
                continue;
            }
            size_t next = species_text.find("[SPECIES_", body);
            std::string region = species_text.substr(body, next == std::string::npos ? std::string::npos : next - body);
            std::smatch m;
            if (!std::regex_search(region, m, types)){
                p++;
                continue;
            }
            std::string before = region.substr(0, (size_t)m.position(0));
            std::string t1 = m[1].str();
            std::string t2 = m[2].str();
            p = body + (size_t)m.position(0) + (size_t)m.length(0);
            auto nt = sp_names.find(key);
            if (nt == sp_names.end() || key == "SPECIES_NONE" || key.compare(0, 18, "SPECIES_OLD_UNOWN") == 0){
                continue;
            }
            const std::string& name = nt->second;
            if (name == "??????????" || name == "?"){
                continue;
            }
            int base[6];
            int i = 0;
            for (const char* stat : {"HP", "Attack", "Defense", "SpAttack", "SpDefense", "Speed"}){
                std::regex re(std::string("\\.base") + stat + "\\s*=\\s*(\\d+)");
                std::smatch mm;
                base[i++] = std::regex_search(before, mm, re) ? std::stoi(mm[1].str()) : 0;
            }
            std::string slug = slug_of(name);
            if (slug == "farfetch-d"){
                species_lines.push_back("        //  (Pokemon Automation's name of it has the dash: what its readers");
                species_lines.push_back("        //  of the summary and of the box give back.)");
            }
            char buf[512];
            std::snprintf(buf, sizeof(buf), "        {%s, %s, Type::%s, Type::%s, %d, %d, %d, %d, %d, %d},",
                cstr(slug).c_str(), cstr(ascii_replace(name)).c_str(), t1.c_str(), t2.c_str(),
                base[0], base[1], base[2], base[3], base[4], base[5]);
            species_lines.push_back(buf);
        }
    }

    std::map<std::pair<std::string, std::string>, int> chart;
    {
        std::string bm = read_file(join_path(root, "src/battle_main.c"));
        size_t a = bm.find("gTypeEffectiveness[");
        size_t open = bm.find('{', a);
        size_t close = bm.find("};", open);
        std::string table = bm.substr(open + 1, close - open - 1);
        static const std::regex re(R"(TYPE_(\w+),\s*TYPE_(\w+),\s*TYPE_MUL_(\w+))");
        static const std::map<std::string, int> vals{{"NO_EFFECT", 0}, {"NOT_EFFECTIVE", 5}, {"SUPER_EFFECTIVE", 20}, {"NORMAL", 10}};
        for (auto it = std::sregex_iterator(table.begin(), table.end(), re); it != std::sregex_iterator(); ++it){
            std::string at = (*it)[1].str();
            if (at == "FORESIGHT" || at == "ENDTABLE"){
                continue;
            }
            chart[std::make_pair(at, (*it)[2].str())] = vals.at((*it)[3].str());
        }
    }

    std::vector<std::string> L{
        "/*  Pokemon FRLG Autostory Dex",
        " *",
        " *  From: https://github.com/PokemonAutomation/",
        " *",
        " *  GENERATED by frlg_storygen gen-dex (SerialPrograms/Tools/FRLGStoryGen) from",
        " *  the pret/pokefirered decomp (battle_moves.h, move_names.h, species_info.h,",
        " *  battle_main.c).",
        " *  Do not edit by hand.",
        " *",
        " */",
        "",
        "#ifndef PokemonAutomation_PokemonFRLG_AutoStoryDex_H",
        "#define PokemonAutomation_PokemonFRLG_AutoStoryDex_H",
        "",
        "#include <stdint.h>",
        "#include <vector>",
        "",
        "namespace PokemonAutomation{",
        "namespace NintendoSwitch{",
        "namespace PokemonFRLG{",
        "namespace AutoStoryDex{",
        "",
        "enum class Type : uint8_t{",
    };
    for (const char* t : TYPES){
        L.push_back(std::string("    ") + t + ",");
    }
    for (const char* line : {"};", "", "//  How a move is valued when choosing one.", "enum class MoveClass : uint8_t{"}){
        L.push_back(line);
    }
    for (const char* c : {"DAMAGE", "STATUS", "LEVEL_DAMAGE", "FIXED_40", "FIXED_20", "AVOID", "WEAK", "HALF",
                          "TIMES_2", "TIMES_3", "RECOIL", "VARIABLE"}){
        L.push_back(std::string("    ") + c + ",");
    }
    for (const char* line : {
        "};", "",
        "struct MoveInfo{",
        "    const char* name;       //  as shown in the game (English)",
        "    Type type;",
        "    uint8_t power;",
        "    uint8_t accuracy;       //  0 = never misses",
        "    uint8_t pp;",
        "    MoveClass move_class;",
        "    bool hm;                //  HM moves cannot be forgotten",
        "};", "",
        "struct SpeciesInfo{",
        "    const char* slug;       //  Pokemon Automation slug",
        "    const char* name;       //  as shown in the game (English)",
        "    Type type1;",
        "    Type type2;",
        "    //  Base stats.",
        "    uint8_t hp = 0;",
        "    uint8_t attack = 0;",
        "    uint8_t defense = 0;",
        "    uint8_t sp_attack = 0;",
        "    uint8_t sp_defense = 0;",
        "    uint8_t speed = 0;",
        "};", "",
        "inline const std::vector<MoveInfo>& moves(){",
        "    static const std::vector<MoveInfo> data{",
    }){
        L.push_back(line);
    }
    L.insert(L.end(), move_lines.begin(), move_lines.end());
    for (const char* line : {
        "    };", "    return data;", "}", "",
        "inline const std::vector<SpeciesInfo>& species(){",
        "    static const std::vector<SpeciesInfo> data{",
    }){
        L.push_back(line);
    }
    L.insert(L.end(), species_lines.begin(), species_lines.end());
    const size_t nt = sizeof(TYPES) / sizeof(TYPES[0]);
    for (const char* line : {
        "    };", "    return data;", "}", "",
        "//  Damage multiplier x10 (0, 5, 10, 20) for one attacking and one",
        "//  defending type (gTypeEffectiveness).",
        "inline uint8_t type_multiplier_x10(Type attack, Type defense){",
    }){
        L.push_back(line);
    }
    L.push_back("    static const uint8_t table[" + std::to_string(nt) + "][" + std::to_string(nt) + "]{");
    for (const char* a : TYPES){
        std::string row;
        for (const char* d : TYPES){
            auto it = chart.find(std::make_pair(std::string(a), std::string(d)));
            char buf[8];
            std::snprintf(buf, sizeof(buf), "%2d", it == chart.end() ? 10 : it->second);
            row += (row.empty() ? "" : ", ") + std::string(buf);
        }
        L.push_back("        {" + row + "},   //  " + a);
    }
    for (const char* line : {
        "    };", "    return table[(size_t)attack][(size_t)defense];", "}", "",
        "}", "}", "}", "}", "#endif",
    }){
        L.push_back(line);
    }
    std::string out;
    for (const std::string& line : L){
        out += line;
        out += "\r\n";
    }
    size_t species_count = 0;
    for (const std::string& s : species_lines){
        if (s.compare(0, 10, "        {\"") == 0){
            species_count++;
        }
    }
    summary = "moves " + std::to_string(move_lines.size()) + ", species " + std::to_string(species_count)
        + ", chart entries " + std::to_string(chart.size());
    return out;
}



}
}
