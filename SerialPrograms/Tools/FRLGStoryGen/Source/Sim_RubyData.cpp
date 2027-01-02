/*  FRLG Story Generator: the battle data of Pokemon Ruby and Sapphire
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  pret/pokeruby has the same tables as pret/pokefirered and pret/pokeemerald
 *  under other names: ".type1 = TYPE_FIRE" for ".types = {TYPE_FIRE, ...}",
 *  "gTrainerParty_Roxanne" for "sParty_Roxanne1", "jump" for "goto" in the
 *  scripts of the AI. read_decomp() gives the file the others have, with
 *  pokeruby's data in it, so that Sim.cpp, Sim_RseBattle.cpp and Sim_RseAI.cpp
 *  read all of them with the same code.
 *
 */

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>
#include "Json.h"
#include "Sim.h"

namespace PokemonAutomation{
namespace FRLGStoryGen{
namespace Sim{

namespace{

using Words = std::map<std::string, std::string>;

bool word_char(char c){
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_';
}
//  Every whole word of "text" that is in "words" by what it is called there.
std::string rename(const std::string& text, const Words& words){
    std::string out;
    out.reserve(text.size() + text.size() / 8);
    for (size_t p = 0; p < text.size();){
        if (!word_char(text[p])){
            out += text[p++];
            continue;
        }
        size_t e = p;
        while (e < text.size() && word_char(text[e])) e++;
        const std::string word = text.substr(p, e - p);
        auto it = words.find(word);
        out += it == words.end() ? word : it->second;
        p = e;
    }
    return out;
}
std::string replace_all(std::string text, const std::string& from, const std::string& to){
    std::string out;
    size_t p = 0;
    for (size_t at = text.find(from); at != std::string::npos; at = text.find(from, p)){
        out.append(text, p, at - p);
        out += to;
        p = at + from.size();
    }
    out.append(text, p, std::string::npos);
    return out;
}
std::string trim(const std::string& s){
    const size_t a = s.find_first_not_of(" \t\r"), z = s.find_last_not_of(" \t\r");
    return a == std::string::npos ? "" : s.substr(a, z - a + 1);
}
std::vector<std::string> lines_of(const std::string& text){
    std::vector<std::string> out;
    for (size_t p = 0; p < text.size();){
        const size_t e = std::min(text.find('\n', p), text.size());
        out.push_back(text.substr(p, e - p));
        if (!out.back().empty() && out.back().back() == '\r') out.back().pop_back();
        p = e + 1;
    }
    return out;
}
//  ".level = 14," with name ".level": "14". "": another line.
std::string value_after(const std::string& line, const std::string& name){
    const std::string s = trim(line);
    if (s.compare(0, name.size(), name) != 0 || s.size() <= name.size() || word_char(s[name.size()])) return "";
    const size_t eq = s.find('=');
    if (eq == std::string::npos) return "";
    std::string value = trim(s.substr(eq + 1));
    if (!value.empty() && value.back() == ',') value.pop_back();
    return trim(value);
}

//  The effects with another name here (the scripts of battle_scripts_1.s that
//  belong to them do the same).
const Words EFFECTS{
    {"EFFECT_SOLARBEAM", "EFFECT_SOLAR_BEAM"},
    {"EFFECT_FLY", "EFFECT_SEMI_INVULNERABLE"},
    {"EFFECT_FLINCH_HIT_2", "EFFECT_FLINCH_MINIMIZE_HIT"},
};

//  src/data/pokemon/base_stats.h
std::string species_info(const std::string& text){
    static const char* const PAIRS[2][3] = {{".type1", ".type2", ".types"}, {".ability1", ".ability2", ".abilities"}};
    std::string out, first[2];
    for (const std::string& line : lines_of(text)){
        bool done = false;
        for (size_t i = 0; i < 2; i++){
            const std::string a = value_after(line, PAIRS[i][0]), b = value_after(line, PAIRS[i][1]);
            if (!a.empty()) first[i] = a;
            if (!b.empty()) out += "        " + std::string(PAIRS[i][2]) + " = {" + first[i] + ", " + b + "},\n";
            done = done || !a.empty() || !b.empty();
        }
        if (!done) out += line + "\n";
    }
    return out;
}

//  data/type_effectiveness.inc: ".byte TYPE_FIRE, TYPE_WATER, 5"
std::string type_chart(const std::string& text){
    std::string out = "gTypeEffectiveness[] =\n{\n";
    for (const std::string& line : lines_of(text)){
        const std::string s = trim(line);
        if (s.compare(0, 5, ".byte") != 0) continue;
        const size_t a = s.find(','), b = a == std::string::npos ? a : s.find(',', a + 1);
        if (b == std::string::npos) throw std::runtime_error("type_effectiveness.inc: " + s);
        const std::string attack = trim(s.substr(5, a - 5)), defend = trim(s.substr(a + 1, b - a - 1));
        if (attack.compare(0, 5, "TYPE_") != 0) continue;       //  0xFE (FORESIGHT), 0xFF: the end
        const int value = std::atoi(trim(s.substr(b + 1)).c_str());
        out += "    " + attack + ", " + defend + ", "
            + (value == 20 ? "TYPE_MUL_SUPER_EFFECTIVE" : value == 5 ? "TYPE_MUL_NOT_EFFECTIVE" : "TYPE_MUL_NO_EFFECT") + ",\n";
    }
    return out + "};\n";
}

//  "#define SPECIES_TREECKO 277" (include/constants/species.h): 277 to the name.
std::map<int, std::string> numbered(const std::string& text, const std::string& prefix){
    std::map<int, std::string> out;
    const std::string head = "#define " + prefix;
    for (const std::string& line : lines_of(text)){
        if (line.compare(0, head.size(), head) != 0) continue;
        const size_t e = line.find(' ', head.size());
        const size_t n = line.find_first_not_of(' ', e);
        if (n == std::string::npos || line[n] < '0' || line[n] > '9') continue;
        out.emplace(std::atoi(line.c_str() + n), line.substr(8, e - 8));
    }
    return out;
}
//  src/data/pokemon/level_up_learnset_pointers.h: one after the other, by the
//  species' numbers.
std::string learnset_pointers(const std::string& text, const std::string& constants){
    const std::map<int, std::string> species = numbered(constants, "SPECIES_");
    std::string out;
    int number = 0;
    for (const std::string& line : lines_of(text)){
        std::string s = trim(line);
        if (s.empty() || s[0] != 'g' || s.find('[') != std::string::npos) continue;
        if (s.back() == ',') s.pop_back();
        auto it = species.find(number++);
        if (it != species.end()) out += "    [" + it->second + "] = " + s + ",\n";
    }
    return out;
}

//  src/data/pokedex_entries_en.h: only the weights, by the National Dex.
std::string pokedex_entries(const std::string& text, const std::string& constants){
    const std::map<int, std::string> species = numbered(constants, "NATIONAL_DEX_");
    std::string out;
    int number = 0;
    for (const std::string& line : lines_of(text)){
        const std::string weight = value_after(line, ".weight");
        if (weight.empty()) continue;
        auto it = species.find(number++);
        if (it != species.end()) out += "    [" + it->second + "] = {\n        .weight = " + weight + ",\n    },\n";
    }
    return out;
}

//  src/data/trainer_parties.h
std::string trainer_parties(const std::string& text){
    std::string out;
    for (std::string line : lines_of(text)){
        if (line.compare(0, 13, "const struct ") == 0) line = "static " + line;
        const std::string moves = value_after(line, ".moves");
        if (!moves.empty() && moves[0] != '{') line = "        .moves = {" + moves + "},";
        out += line + "\n";
    }
    static const Words WORDS{{"level", "lvl"}};
    return replace_all(rename(out, WORDS), "gTrainerParty_", "sParty_");
}

//  The scripts of the AI by their bit in .aiFlags: BattleAIs, the table at the
//  head of data/battle_ai_scripts.s. (Bits 1 and 2 are the other way round in
//  Emerald.) nullptr: no script.
const char* ai_script(int bit){
    static const char* const NAMES[] = {
        "AI_SCRIPT_CHECK_BAD_MOVE", "AI_SCRIPT_CHECK_VIABILITY", "AI_SCRIPT_TRY_TO_FAINT", "AI_SCRIPT_SETUP_FIRST_TURN",
        "AI_SCRIPT_RISKY", "AI_SCRIPT_PREFER_POWER_EXTREMES", "AI_SCRIPT_PREFER_BATON_PASS",
    };
    return bit < (int)(sizeof(NAMES) / sizeof(NAMES[0])) ? NAMES[bit] : nullptr;
}

//  src/data/trainers_en.h
std::string trainers(const std::string& text){
    std::string out;
    for (const std::string& line : lines_of(text)){
        const std::string flags = value_after(line, ".aiFlags");
        if (flags.empty()){
            out += line + "\n";
            continue;
        }
        const long bits = std::strtol(flags.c_str(), nullptr, 0);
        std::string names;
        for (int bit = 0; bit < 31; bit++){
            if (!(bits & (1L << bit))) continue;
            if (ai_script(bit) == nullptr) throw std::runtime_error("trainers_en.h: .aiFlags = " + flags);
            names += (names.empty() ? "" : " | ") + std::string(ai_script(bit));
        }
        out += "        .aiFlags = " + (names.empty() ? "0" : names) + ",\n";
    }
    return replace_all(out, "gTrainerParty_", "sParty_");
}

//  src/data/pokemon/tmhm_learnsets.h: "TMHM(TM08_BULK_UP)"
std::string machines(const std::string& text){
    static const Words WORDS{{"SOLARBEAM", "SOLAR_BEAM"}};      //  MOVE_SOLAR_BEAM
    std::string out;
    for (const std::string& line : lines_of(text)){
        const size_t species = line.find("[SPECIES_"), end = line.find(']');
        if (species != std::string::npos && end != std::string::npos) out += line.substr(species, end + 1 - species) + "\n";
        for (size_t p = line.find("TMHM("); p != std::string::npos; p = line.find("TMHM(", p + 1)){
            const size_t from = line.find('_', p), to = line.find(')', p);
            if (from == std::string::npos || to == std::string::npos || from > to) continue;
            out += "    ." + rename(line.substr(from + 1, to - from - 1), WORDS) + " = TRUE,\n";
        }
    }
    return out;
}

//  data/battle_ai_scripts.s. The commands are the same ones by their numbers
//  (sBattleAICmdTable in src/battle_ai_script_commands.c); the macros of
//  include/macros/battle_ai_script.inc call them otherwise.
std::string ai_scripts(const std::string& text){
    static const Words COMMANDS{
        {"jump", "goto"}, {"if_in_words", "if_in_hwords"}, {"if_not_in_words", "if_not_in_hwords"},
        {"if_user_cant_damage", "if_user_has_no_attacking_moves"},
        {"is_most_powerful_move", "get_how_powerful_move_is"},
        {"get_move", "get_last_used_bank_move"}, {"if_arg_equal", "if_equal_"},
        {"count_alive_pokemon", "count_usable_party_mons"}, {"get_effect", "get_considered_move_effect"},
        {"if_damage_bonus", "if_type_effectiveness"}, {"if_status4", "if_side_affecting"},
        {"is_first_turn", "is_first_turn_for"}, {"get_item", "get_used_held_item"},
        {"if_target_higher_level", "if_level_cond 1,"}, {"if_not_taunted", "if_target_not_taunted"},
        {"if_random_100", "if_random_safari_flee"}, {"if_move_effect", "if_has_move_with_effect"},
        {"if_not_move_effect", "if_doesnt_have_move_with_effect"},
    };
    static const Words WORDS{
        {"USER", "AI_USER"}, {"TARGET", "AI_TARGET"},
        {"ATTACK", "STAT_ATK"}, {"DEFENSE", "STAT_DEF"}, {"SPEED", "STAT_SPEED"}, {"SP_ATTACK", "STAT_SPATK"},
        {"SP_DEFENSE", "STAT_SPDEF"}, {"ACCURACY", "STAT_ACC"}, {"EVASION", "STAT_EVASION"},
        {"SLP", "STATUS1_SLEEP"}, {"PSN", "STATUS1_POISON"}, {"BRN", "STATUS1_BURN"}, {"FRZ", "STATUS1_FREEZE"},
        {"PAR", "STATUS1_PARALYSIS"}, {"TOX", "STATUS1_TOXIC_POISON"},
        {"S_CONFUSED", "STATUS2_CONFUSION"}, {"S_INFATUATED", "STATUS2_INFATUATION"}, {"S_TEMP_TRAP", "STATUS2_WRAPPED"},
        {"S_FOCUS_ENERGY", "STATUS2_FOCUS_ENERGY"}, {"S_FORESIGHT", "STATUS2_FORESIGHT"},
        {"S_LEECH_SEED", "STATUS3_LEECHSEED"}, {"S_YAWN", "STATUS3_YAWN"},
        {"S_WATER_SPORT", "STATUS3_WATERSPORT"}, {"S_MUD_SPORT", "STATUS3_MUDSPORT"},
        {"S_REFLECT", "SIDE_STATUS_REFLECT"}, {"S_LIGHT_SCREEN", "SIDE_STATUS_LIGHTSCREEN"},
        {"S_SAFEGUARD", "SIDE_STATUS_SAFEGUARD"}, {"S_MIST", "SIDE_STATUS_MIST"},
        {"BATTLE_WEATHER_SUN", "AI_WEATHER_SUN"}, {"BATTLE_WEATHER_RAIN", "AI_WEATHER_RAIN"},
        {"BATTLE_WEATHER_SANDSTORM", "AI_WEATHER_SANDSTORM"}, {"BATTLE_WEATHER_HAIL", "AI_WEATHER_HAIL"},
    };
    //  get_type: by the numbers of constants/misc_constants.inc and what
    //  BattleAICmd_get_type() does with them, not by the names.
    static const Words TYPES{
        {"ENEMY_TYPE1", "get_target_type1"},        //  0
        {"ENEMY_TYPE2", "get_user_type1"},          //  1
        {"PLAYER_TYPE1", "get_target_type2"},       //  2
        {"PLAYER_TYPE2", "get_user_type2"},         //  3
        {"CURRENT_MOVE", "get_curr_move_type"},     //  4
    };
    std::string out;
    std::string asked;                  //  the command the next "if_equal" is about
    int entry = 0;                      //  in the table of the scripts
    for (const std::string& line : lines_of(text)){
        const std::string code = trim(line.substr(0, line.find('@')));
        if (line.empty() || (line[0] != ' ' && line[0] != '\t')){
            out += (line.empty() || line[0] == '#' ? line : code) + "\n";
            continue;
        }
        if (code.empty()) continue;
        const size_t gap = code.find_first_of(" \t");
        const std::string word = code.substr(0, gap);
        std::string rest = gap == std::string::npos ? "" : trim(code.substr(gap));
        if (word == ".4byte"){
            const char* name = ai_script(entry++);
            out += "\t.4byte " + rest + (name == nullptr ? "" : std::string("    @ ") + name) + "\n";
            continue;
        }
        if (word == ".byte" || word == ".2byte"){
            out += "\t" + word + " " + rename(rest, EFFECTS) + "\n";
            continue;
        }
        if (word[0] == '.') continue;
        std::string command = word;
        if (word == "get_type"){
            command = TYPES.at(rest);
            rest.clear();
        }else if (word == "if_would_go_first"){
            //  Its byte is what GetWhoStrikesFirst() must say: 1 (USER), the
            //  target moves first.
            command = rest.compare(0, 5, "USER,") == 0 ? "if_target_faster" : "if_user_faster";
            rest = trim(rest.substr(rest.find(',') + 1));
        }else if (word == "if_last_move_did_damage"){
            //  "TARGET, 0": it has a disabled move; "TARGET, 1": an encored one.
            const size_t a = rest.find(','), b = rest.find(',', a + 1);
            const bool encored = trim(rest.substr(a + 1, b - a - 1)) == "1";
            command = encored ? "if_any_move_encored" : "if_any_move_disabled";
            rest = rest.substr(0, a) + rest.substr(b);
        }else if (word == "if_move_effect" && rest.compare(0, 7, "TARGET,") == 0){
            //  BattleAICmd_if_move_effect(): the jump is taken whatever moves
            //  of the target the AI has seen.
            command = "goto";
            rest = trim(rest.substr(rest.rfind(',') + 1));
        }else if (word == "if_not_move_effect" && rest.compare(0, 7, "TARGET,") == 0){
            //  And here never.
            continue;
        }else{
            auto it = COMMANDS.find(word);
            if (it != COMMANDS.end()) command = it->second;
        }
        const size_t comma = rest.find(',');
        if (word == "if_equal" || word == "if_not_equal"){
            static const char* const POWER[] = {"MOVE_POWER_OTHER", "MOVE_NOT_MOST_POWERFUL", "MOVE_MOST_POWERFUL"};
            const std::string value = rest.substr(0, comma);
            if (asked == "is_most_powerful_move" && value.size() == 1 && value[0] >= '0' && value[0] <= '2'){
                rest = POWER[value[0] - '0'] + rest.substr(comma);
            }
            if (asked == "get_gender" && value == "254") rest = "MON_FEMALE" + rest.substr(comma);
            if (asked == "get_gender" && value == "0") rest = "MON_MALE" + rest.substr(comma);
        }else if (word.compare(0, 4, "get_") == 0 || word.compare(0, 3, "is_") == 0 || word.compare(0, 6, "count_") == 0){
            asked = word;
        }
        out += "\t" + command + (rest.empty() ? "" : " " + rename(rename(rest, WORDS), EFFECTS)) + "\n";
    }
    return out;
}

std::string from_pokeruby(const std::string& base, const std::string& path){
    auto read = [&](const char* name){ return read_file(base + name); };
    if (path == "src/data/pokemon/species_info.h") return species_info(read("src/data/pokemon/base_stats.h"));
    if (path == "src/data/battle_moves.h"){
        Words words = EFFECTS;
        words["F_MAKES_CONTACT"] = "FLAG_MAKES_CONTACT";
        words["F_AFFECTED_BY_PROTECT"] = "FLAG_PROTECT_AFFECTED";
        return rename(read("src/data/battle_moves.c"), words);
    }
    if (path == "src/battle_main.c") return type_chart(read("data/type_effectiveness.inc"));
    if (path == "src/data/pokemon/level_up_learnsets.h"){
        return replace_all(read("src/data/pokemon/level_up_learnsets.h"), "const u16 g", "static const u16 g");
    }
    if (path == "src/data/pokemon/level_up_learnset_pointers.h"){
        return learnset_pointers(read("src/data/pokemon/level_up_learnset_pointers.h"), read("include/constants/species.h"));
    }
    if (path == "src/data/trainer_parties.h") return trainer_parties(read("src/data/trainer_parties.h"));
    if (path == "src/data/trainers.h") return trainers(read("src/data/trainers_en.h"));
    if (path == "src/data/text/species_names.h") return read("src/data/text/species_names_en.h");
    if (path == "src/data/pokemon/pokedex_entries.h") {
        return pokedex_entries(read("src/data/pokedex_entries_en.h"), read("include/constants/species.h"));
    }
    if (path == "src/data/pokemon/tmhm_learnsets.h") return machines(read("src/data/pokemon/tmhm_learnsets.h"));
    if (path == "data/battle_ai_scripts.s") return ai_scripts(read("data/battle_ai_scripts.s"));
    return read_file(base + path);
}

}


bool is_pokeruby(const std::string& root){
    return std::filesystem::exists(std::filesystem::path(root) / "src/data/pokemon/base_stats.h");
}
std::map<std::string, std::string> version_names(const std::string& root, bool sapphire){
    std::map<std::string, std::string> out;
    if (!is_pokeruby(root)) return out;
    //      .ifdef SAPPHIRE
    //      .set TRAINER_514, TRAINER_HECTOR_1
    //      .else
    //      ...
    //      .endif                              (or .endc)
    bool here = true;
    for (const std::string& raw : lines_of(read_file((std::filesystem::path(root) / "constants/version.inc").string()))){
        const std::string line = trim(raw);
        const size_t comma = line.find(',');
        if (line.compare(0, 6, ".ifdef") == 0) here = (trim(line.substr(6)) == "SAPPHIRE") == sapphire;
        else if (line.compare(0, 5, ".else") == 0) here = !here;
        else if (line.compare(0, 4, ".end") == 0) here = true;
        else if (here && line.compare(0, 5, ".set ") == 0 && comma != std::string::npos) out[trim(line.substr(5, comma - 5))] = trim(line.substr(comma + 1));
    }
    return out;
}
std::string read_decomp(const std::string& root, const std::string& path){
    const std::string base = root.empty() || root.back() == '/' || root.back() == '\\' ? root : root + "/";
    return is_pokeruby(root) ? from_pokeruby(base, path) : read_file(base + path);
}


}
}
}
