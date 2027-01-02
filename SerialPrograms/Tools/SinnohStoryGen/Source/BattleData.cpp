/*  Sinnoh Story Generator: the facts of battles
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <map>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>
#include "../../FRLGStoryGen/Source/Json.h"
#include "BattleData.h"

namespace PokemonAutomation{
namespace SinnohStoryGen{

namespace{


using FRLGStoryGen::Json;

//  The lines of generated/<file>.txt are the values of an enum, from 0 on or
//  with "= number".
class Names{
public:
    Names(const std::string& platinum, const std::string& file)
        : m_file(file)
    {
        std::istringstream lines(FRLGStoryGen::read_file(platinum + "/generated/" + file + ".txt"));
        std::string line;
        int next = 0;
        while (std::getline(lines, line)){
            while (!line.empty() && (line.back() == '\r' || line.back() == ' ')){
                line.pop_back();
            }
            if (line.empty()){
                continue;
            }
            const size_t equals = line.find(" = ");
            if (equals != std::string::npos){
                next = std::atoi(line.c_str() + equals + 3);
                line.resize(equals);
            }
            m_values.emplace(line, next);
            m_names.emplace_back(line);
            next++;
        }
    }

    int operator()(const std::string& name) const{
        const auto iter = m_values.find(name);
        if (iter == m_values.end()){
            throw std::runtime_error(m_file + ": no " + name);
        }
        return iter->second;
    }
    //  In the order of the file.
    const std::vector<std::string>& all() const{ return m_names; }

private:
    std::string m_file;
    std::map<std::string, int> m_values;
    std::vector<std::string> m_names;
};

const Json& member(const Json& object, const char* key){
    const Json* found = object.get(key);
    if (found == nullptr){
        throw std::runtime_error(std::string("No \"") + key + "\" in the decompilation's data.");
    }
    return *found;
}
int number(const Json& object, const char* key){
    return (int)member(object, key).as_int();
}
//  0 when it isn't there: the items only say what they do.
int number_or_0(const Json* object, const char* key){
    const Json* found = object == nullptr || !object->is_object() ? nullptr : object->get(key);
    return found == nullptr || found->is_null() ? 0 : (int)found->as_int();
}

std::string file_name(const std::string& name, const std::string& prefix){
    std::string ret;
    for (size_t c = prefix.size(); c < name.size(); c++){
        const char letter = name[c];
        ret += letter >= 'A' && letter <= 'Z' ? (char)(letter - 'A' + 'a') : letter;
    }
    return ret;
}
void replace_all(std::string& text, const std::string& from, const std::string& to){
    for (size_t at = text.find(from); at != std::string::npos; at = text.find(from, at + to.size())){
        text.replace(at, from.size(), to);
    }
}
std::string ascii(std::string text){
    replace_all(text, "\xc3\xa9", "e");
    replace_all(text, "\xc3\x89", "E");
    replace_all(text, "\xe2\x80\x99", "'");
    replace_all(text, "\xe2\x99\x80", " F");
    replace_all(text, "\xe2\x99\x82", " M");
    for (char letter : text){
        if ((unsigned char)letter >= 0x80){
            throw std::runtime_error("A letter that isn't ASCII in " + text);
        }
    }
    return text;
}
//  "MR. MIME" -> "Mr. Mime".
std::string capitals(const std::string& text){
    std::string ret;
    bool start = true;
    for (char letter : text){
        const bool upper = letter >= 'A' && letter <= 'Z';
        const bool lower = letter >= 'a' && letter <= 'z';
        ret += upper && !start ? (char)(letter - 'A' + 'a') : letter;
        start = !upper && !lower && letter != '\'';
    }
    return ret;
}
std::string quoted(const std::string& text){
    return "\"" + ascii(text) + "\"";
}
std::string list(const std::vector<int>& numbers){
    std::string ret;
    for (int x : numbers){
        ret += (ret.empty() ? "" : ",") + std::to_string(x);
    }
    return ret;
}


class Writer{
public:
    explicit Writer(const std::string& platinum)
        : m_platinum(platinum)
        , m_moves(platinum, "moves")
        , m_species(platinum, "species")
        , m_items(platinum, "items")
        , m_abilities(platinum, "abilities")
        , m_types(platinum, "pokemon_types")
    {}

    std::string run(){
        m_out =
            "/*  AIPlaysAll Auto Story of the DS games: the facts of battles, as tables\n"
            " *\n"
            " *  Part of AIPlaysAll, which is based on Pokemon Automation\n"
            " *  (https://github.com/PokemonAutomation/).\n"
            " *\n"
            " *  Written by SerialPrograms/Tools/SinnohStoryGen (battle_data) from the\n"
            " *  decompilation of Pokemon Platinum: don't change it by hand. What the columns\n"
            " *  are: DsStory_BattleData.h. Only DsStory_BattleData.cpp includes this.\n"
            " *\n"
            " */\n"
            "\n"
            "#ifndef PokemonAutomation_AIPlaysAll_DsStory_BattleData_Tables_H\n"
            "#define PokemonAutomation_AIPlaysAll_DsStory_BattleData_Tables_H\n"
            "\n"
            "#include <stdint.h>\n"
            "#include \"DsStory_BattleData.h\"\n"
            "\n"
            "namespace PokemonAutomation{\n"
            "namespace AIPlaysAll{\n"
            "namespace DsStory{\n"
            "namespace Tables{\n"
            "\n"
            "\n";
        moves();
        species();
        items();
        abilities();
        m_out +=
            "\n"
            "}\n"
            "}\n"
            "}\n"
            "}\n"
            "#endif\n";
        return m_out;
    }

private:
    Json read(const std::string& path) const{
        return Json::parse(FRLGStoryGen::read_file(m_platinum + "/res/" + path));
    }

    void moves(){
        const Names classes(m_platinum, "move_classes");
        const Names effects(m_platinum, "move_battle_effects");
        const Names ranges(m_platinum, "move_ranges");
        const Names flags(m_platinum, "move_flags");
        m_out += "//  By number of the move.\n";
        m_out += "inline constexpr MoveFacts MOVES[] = {\n";
        for (const std::string& name : m_moves.all()){
            if (name == "MAX_MOVES"){
                break;
            }
            if (name == "MOVE_NONE"){
                m_out += "{\"-\",0,MoveClass::STATUS,0,0,0,0,0,0,MoveRange::ONE,0},\n";
                continue;
            }
            const Json data = read("moves/" + file_name(name, "MOVE_") + "/data.json");
            int bits = 0;
            for (const Json& flag : member(data, "flags").items()){
                bits |= 1 << flags(flag.as_string());
            }
            const Json& effect = member(data, "effect");
            static const char* const CLASSES[] = {"PHYSICAL", "SPECIAL", "STATUS"};
            m_out += "{" + quoted(member(data, "name").as_string())
                + "," + std::to_string(m_types(member(data, "type").as_string()))
                + ",MoveClass::" + CLASSES[classes(member(data, "class").as_string())]
                + "," + list({
                    number(data, "power"), number(data, "accuracy"), number(data, "pp"), number(data, "priority"),
                    effects(member(effect, "type").as_string()), number(effect, "chance"),
                })
                + "," + range(ranges(member(data, "range").as_string()))
                + "," + std::to_string(bits) + "},\n";
        }
        m_out += "};\n\n";
    }
    static std::string range(int number){
        static const char* const RANGES[] = {
            "ONE", "SPECIAL", "RANDOM", "BOTH_FOES", "ALL_OTHERS", "SELF", "OWN_SIDE", "FIELD", "FOE_SIDE", "PARTNER", "SELF_OR_PARTNER", "ONE",
        };
        return std::string("MoveRange::") + (number < 12 ? RANGES[number] : "SPECIAL");
    }

    static std::string pokemon_row(const Json& data, const std::string& name, const Names& types, const Names& abilities, const std::string& rest){
        const Json& base = member(data, "base_stats");
        const std::vector<Json>& type = member(data, "types").items();
        const std::vector<Json>& ability = member(data, "abilities").items();
        return "{" + quoted(name) + ",{" + list({types(type[0].as_string()), types(type[1].as_string())})
            + "},{" + list({
                number(base, "hp"), number(base, "attack"), number(base, "defense"),
                number(base, "speed"), number(base, "special_attack"), number(base, "special_defense"),
            })
            + "},{" + list({abilities(ability[0].as_string()), abilities(ability[1].as_string())}) + "}," + rest + "},\n";
    }
    void species(){
        const Names rates(m_platinum, "exp_rates");
        const Names genders(m_platinum, "gender_ratios");
        std::string learned;
        std::string forms;
        size_t count = 0;
        m_out += "//  By number of the species. Learned moves: from this place in LEVEL_MOVES to 0.\n";
        m_out += "inline constexpr SpeciesFacts SPECIES[] = {\n";
        for (const std::string& name : m_species.all()){
            if (name == "SPECIES_EGG"){
                break;
            }
            if (name == "SPECIES_NONE"){
                m_out += "{\"-\",{0,0},{0,0,0,0,0,0},{0,0},GrowthRate::MEDIUM_FAST,0,0,0,0,0,0,0},\n";
                learned += "0,\n";
                count = 1;
                continue;
            }
            const std::string folder = "pokemon/" + file_name(name, "SPECIES_");
            const Json data = read(folder + "/data.json");

            int into = 0;
            int level = 0;
            for (const Json& evolution : member(data, "evolutions").items()){
                const std::vector<Json>& parts = evolution.items();
                if (parts.size() == 3 && parts[0].as_string() == "EVO_LEVEL"){
                    level = (int)parts[1].as_int();
                    into = m_species(parts[2].as_string());
                    break;
                }
            }

            const size_t place = count;
            std::string line;
            for (const Json& move : member(member(data, "learnset"), "by_level").items()){
                //  A level takes 7 bits, a move 9.
                line += std::to_string(move.items()[0].as_int() * 512 + m_moves(move.items()[1].as_string())) + ",";
                count++;
            }
            learned += line + "0,\n";
            count++;

            //  The game counts in tenths of a kilogram, the file in pounds.
            const Json& dex = member(data, "pokedex_data");
            const int weight = (int)std::lround(member(dex, "weight_pounds").as_double() / 2.2046226 * 10);
            static const char* const RATES[] = {"MEDIUM_FAST", "ERRATIC", "FLUCTUATING", "MEDIUM_SLOW", "FAST", "SLOW"};
            const std::string shown = capitals(ascii(member(member(dex, "en"), "name").as_string()));
            m_out += pokemon_row(
                data, shown, m_types, m_abilities,
                std::string("GrowthRate::") + RATES[rates(member(data, "exp_rate").as_string())] + "," + list({
                    number(data, "catch_rate"), number(data, "base_exp_reward"), genders(member(data, "gender_ratio").as_string()),
                    weight, into, level, (int)place,
                })
            );

            //  The forms that fight in another way. In the order of the game's numbers.
            static const std::map<std::string, std::vector<std::string>> FORMS{
                {"SPECIES_DEOXYS",      {"attack", "defense", "speed"}},
                {"SPECIES_WORMADAM",    {"sandy", "trash"}},
                {"SPECIES_GIRATINA",    {"origin"}},
                {"SPECIES_SHAYMIN",     {"sky"}},
                {"SPECIES_ROTOM",       {"heat", "wash", "frost", "fan", "mow"}},
            };
            const auto iter = FORMS.find(name);
            if (iter != FORMS.end()){
                for (size_t c = 0; c < iter->second.size(); c++){
                    const Json form = read(folder + "/forms/" + iter->second[c] + "/data.json");
                    const Json& base = member(form, "base_stats");
                    const std::vector<Json>& type = member(form, "types").items();
                    forms += "{" + list({
                        m_species(name), (int)c + 1,
                    }) + ",{" + list({m_types(type[0].as_string()), m_types(type[1].as_string())}) + "},{" + list({
                        number(base, "hp"), number(base, "attack"), number(base, "defense"),
                        number(base, "speed"), number(base, "special_attack"), number(base, "special_defense"),
                    }) + "}},\n";
                }
            }
        }
        m_out += "};\n\n";
        m_out += "//  Forms with other types or stats: species, form, types, stats.\n";
        m_out += "inline constexpr FormFacts FORMS[] = {\n" + forms + "};\n\n";
        m_out += "//  Level * 512 + move.\n";
        m_out += "inline constexpr uint16_t LEVEL_MOVES[] = {\n" + learned + "};\n\n";
    }

    void items(){
        const Names holds(m_platinum, "item_hold_effects");
        m_out += "//  By number of the item.\n";
        m_out += "inline constexpr ItemFacts ITEMS[] = {\n";
        std::vector<int> machines;
        int first_machine = 0;
        for (const std::string& name : m_items.all()){
            if (name == "MAX_ITEMS"){
                break;
            }
            if (name == "ITEM_NONE" || name.starts_with("ITEM_UNUSED_")){
                m_out += "{\"-\",0,0,0,0,0,0,0,0},\n";
                continue;
            }
            const Json data = read("items/data/" + file_name(name, "ITEM_") + ".json");
            const Json* use = data.get("itemUseParams");
            const std::string pocket = member(data, "battlePocket").is_string() ? member(data, "battlePocket").as_string() : "";
            int pockets = 0;
            if (pocket == "BATTLE_POCKET_MASK_RECOVER_HP" || pocket == "BATTLE_POCKET_MASK_RECOVER_PP"){
                pockets = 1;
            }else if (pocket == "BATTLE_POCKET_MASK_RECOVER_STATUS"){
                pockets = 2;
            }else if (pocket == "BATTLE_POCKET_MASK_RECOVER_HP_STATUS"){
                pockets = 3;
            }else if (pocket == "BATTLE_POCKET_MASK_POKE_BALLS"){
                pockets = 4;
            }else if (pocket == "BATTLE_POCKET_MASK_BATTLE_ITEMS"){
                pockets = 8;
            }else if (!pocket.empty() && pocket != "BATTLE_POCKET_MASK_NONE"){
                throw std::runtime_error("A pocket that isn't known: " + pocket);
            }
            static const char* const CURES[] = {
                "healSleep", "healPoison", "healBurn", "healFreeze", "healParalysis", "healConfusion", "healAttract", "revive",
            };
            int cures = 0;
            for (int c = 0; c < 8; c++){
                cures |= number_or_0(use, CURES[c]) != 0 ? 1 << c : 0;
            }
            static const char* const BOOSTS[] = {
                "atkStages", "defStages", "speedStages", "spatkStages", "spdefStages", "accStages", "critStages", "guardSpec",
            };
            int boosts = 0;
            for (int c = 0; c < 8; c++){
                boosts |= number_or_0(use, BOOSTS[c]) != 0 ? 1 << c : 0;
            }
            const int pp = number_or_0(use, "ppRestored") + (number_or_0(use, "restorePPAllMoves") != 0 ? 100 : 0);
            const Json* shown = data.get("name");
            m_out += "{" + quoted(shown->as_string()) + "," + list({
                number(data, "price"), holds(member(data, "holdEffect").as_string()), number(data, "effectParam"),
                pockets, number_or_0(use, "hpRestored"), cures, pp, boosts,
            }) + "},\n";
            const Json* teaches = data.get("teachesMove");
            if (teaches != nullptr && teaches->is_string()){
                if (machines.empty()){
                    first_machine = m_items(name);
                }
                machines.emplace_back(m_moves(teaches->as_string()));
            }
        }
        m_out += "};\n\n";
        m_out += "//  TM01 to TM92, HM01 to HM08.\n";
        m_out += "inline constexpr uint16_t FIRST_MACHINE = " + std::to_string(first_machine) + ";\n";
        m_out += "inline constexpr uint16_t MACHINES[] = {" + list(machines) + "};\n\n";
    }

    void abilities(){
        m_out += "inline constexpr const char* ABILITIES[] = {\n";
        for (const std::string& name : m_abilities.all()){
            std::string shown = name.substr(8);
            replace_all(shown, "_", " ");
            m_out += quoted(name == "ABILITY_NONE" ? "-" : capitals(shown)) + ",\n";
        }
        m_out += "};\n";
    }

private:
    std::string m_platinum;
    Names m_moves;
    Names m_species;
    Names m_items;
    Names m_abilities;
    Names m_types;
    std::string m_out;
};


}


std::string battle_data_tables(const std::string& platinum){
    std::string text = Writer(platinum).run();
    std::string ret;
    for (char letter : text){
        if (letter == '\n'){
            ret += '\r';
        }
        ret += letter;
    }
    return ret;
}

bool write_battle_data(const std::string& platinum, const std::string& output){
    const std::string text = battle_data_tables(platinum);
    {
        std::ifstream old(output, std::ios::binary);
        std::stringstream content;
        content << old.rdbuf();
        if (old && content.str() == text){
            return false;
        }
    }
    std::ofstream file(output, std::ios::binary);
    file.write(text.data(), (std::streamsize)text.size());
    file.close();
    if (!file){
        throw std::runtime_error("Unable to write " + output);
    }
    return true;
}


}
}
