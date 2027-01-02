/*  Sinnoh Story Generator: the facts of battles in Diamond and Pearl
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include "BattleData.h"
#include "BattleData_Diamond.h"
#include "Decomp.h"
#include "GameFacts.h"
#include "../../FRLGStoryGen/Source/Json.h"

#include <cstddef>
#include <map>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace PokemonAutomation{
namespace SinnohStoryGen{

namespace{


using FRLGStoryGen::Json;

enum : size_t{
    SPECIES = 493,              //  The Eggs and the forms follow after them
    LAST_MOVE = 467,
};

const Json& member(const Json& object, const char* key){
    const Json* found = object.get(key);
    if (found == nullptr){
        throw DecompError(std::string("no \"") + key + "\" in a table of pokediamond");
    }
    return *found;
}
int number(const Json& object, const char* key){
    return static_cast<int>(member(object, key).as_int());
}
std::string list(const std::vector<int>& numbers){
    std::string ret;
    for (int x : numbers){
        ret += (ret.empty() ? "" : ",") + std::to_string(x);
    }
    return ret;
}


//  The rows of one of Platinum's tables, as they stand in the file.
std::vector<std::string> rows(const std::string& tables, const std::string& name){
    const std::string start = " " + name + "[] = {\r\n";
    size_t at = tables.find(start);
    if (at == std::string::npos){
        throw DecompError("no table " + name);
    }
    at += start.size();
    std::vector<std::string> ret;
    while (tables.compare(at, 2, "};") != 0){
        const size_t end = tables.find("\r\n", at);
        ret.emplace_back(tables.substr(at, end - at));
        at = end + 2;
    }
    return ret;
}
//  {"Hypnosis",14,...}, in two: the name with its quotes, and what follows it.
std::pair<std::string, std::string> name_and_rest(const std::string& row){
    const size_t quote = row.find('"', 2);
    return {row.substr(1, quote), row.substr(quote + 2, row.size() - quote - 4)};
}


class DiamondTables{
public:
    DiamondTables(const Decomp& decomp, const std::string& platinum)
        : m_decomp(decomp)
        , m_facts(*decomp.facts())
        , m_platinum(battle_data_tables(platinum))
    {
        for (const char* file : {"pokemon.h", "battle.h", "items.h", "abilities.h"}){
            read_defines(file);
        }
    }

    std::string run(){
        const std::string changed_moves = moves();
        species();
        const std::string missing_items = items();
        return
            "/*  AIPlaysAll Auto Story of the DS games: the facts of battles in Diamond and Pearl\n"
            " *\n"
            " *  Part of AIPlaysAll, which is based on Pokemon Automation\n"
            " *  (https://github.com/PokemonAutomation/).\n"
            " *\n"
            " *  Written by SerialPrograms/Tools/SinnohStoryGen (battle-data) from the\n"
            " *  decompilations of Pokemon Diamond and Platinum: don't change it by hand.\n"
            " *  Only what is not as in DsStory_BattleData_Tables.h, and the same for both\n"
            " *  versions. The types, stats, abilities, growth and evolutions of all\n"
            " *  Pokemon, the machines, and what the items do are as there.\n"
            " *\n"
            " *  The numbers of the held effects (Hold) are Platinum's here too: Diamond has\n"
            " *  no Griseous Orb, so its own are one less from the Adamant Orb on. The forms\n"
            " *  of Rotom, Giratina and Shaymin are not in Diamond.\n"
            " *\n"
            " */\n"
            "\n"
            "#ifndef PokemonAutomation_AIPlaysAll_DsStory_BattleData_Diamond_H\n"
            "#define PokemonAutomation_AIPlaysAll_DsStory_BattleData_Diamond_H\n"
            "\n"
            "#include <stdint.h>\n"
            "#include \"DsStory_BattleData.h\"\n"
            "\n"
            "namespace PokemonAutomation{\n"
            "namespace AIPlaysAll{\n"
            "namespace DsStory{\n"
            "namespace Tables{\n"
            "namespace Diamond{\n"
            "\n"
            "\n"
            "//  Instead of the row of that number in MOVES.\n"
            "struct ChangedMove{\n"
            "    uint16_t move;\n"
            "    MoveFacts facts;\n"
            "};\n"
            "inline constexpr ChangedMove MOVES[] = {\n"
            + changed_moves +
            "};\n"
            "\n"
            "//  Instead of the first_move of that species: a place in the table below. In the\n"
            "//  order of the numbers.\n"
            "struct ChangedLevelMoves{\n"
            "    uint16_t species;\n"
            "    uint16_t first_move;\n"
            "};\n"
            "inline constexpr ChangedLevelMoves SPECIES[] = {\n"
            + m_changed_species +
            "};\n"
            "\n"
            "//  Level * 512 + move, to 0.\n"
            "inline constexpr uint16_t LEVEL_MOVES[] = {\n"
            + m_level_moves +
            "};\n"
            "\n"
            "//  These numbers are no items here.\n"
            "inline constexpr uint16_t MISSING_ITEMS[] = {" + missing_items + "};\n"
            "\n"
            "\n"
            "}\n"
            "}\n"
            "}\n"
            "}\n"
            "}\n"
            "#endif\n";
    }

private:
    std::string text(const std::string& path) const{
        return FRLGStoryGen::read_file(m_decomp.diamond() + "/" + path);
    }
    void read_defines(const std::string& file){
        std::istringstream lines(text("include/constants/" + file));
        std::string line;
        while (std::getline(lines, line)){
            std::istringstream words(line);
            std::string word, name, value;
            words >> word >> name >> value;
            if (word == "#define" && !value.empty() && value[0] >= '0' && value[0] <= '9'){
                m_defines[name] = std::stoi(value, nullptr, 0);
            }
        }
    }
    int define(const std::string& name) const{
        const auto found = m_defines.find(name);
        if (found == m_defines.end()){
            throw DecompError("no " + name + " in pokediamond");
        }
        return found->second;
    }
    //  Some tables have the constant, some the number.
    int value(const Json& object, const char* key) const{
        const Json& found = member(object, key);
        return found.is_string() ? define(found.as_string()) : static_cast<int>(found.as_int());
    }
    [[noreturn]] static void fail(const std::string& what, const std::string& diamond, const std::string& platinum){
        throw DecompError(what + " has changed in a way that the table has no place for: " + diamond + " and not " + platinum);
    }

    std::string moves() const{
        static const char* const RANGES[] = {
            "ONE", "SPECIAL", "RANDOM", "BOTH_FOES", "ALL_OTHERS", "SELF", "OWN_SIDE", "FIELD", "FOE_SIDE", "PARTNER", "SELF_OR_PARTNER", "ONE",
        };
        const std::vector<std::string> platinum = rows(m_platinum, "MOVES");
        const Json data = Json::parse(text("files/poketool/waza/waza_tbl.json"));
        const std::vector<Json>& all = member(data, "waza_tbl").items();
        std::string ret;
        for (size_t i = 1; i <= LAST_MOVE; i++){
            const Json& move = all.at(i);
            //  Nothing for one foe, else one bit.
            const int bits = number(move, "unk8");
            size_t range = 0;
            while (bits >> range != 0){
                range++;
            }
            if (range > 11 || (bits & (bits - 1)) != 0){
                throw DecompError("move " + std::to_string(i) + " is for somebody new");
            }
            const std::pair<std::string, std::string> there = name_and_rest(platinum.at(i));
            const std::string here =
                std::to_string(define(member(move, "type").as_string()))
                + ",MoveClass::" + member(move, "class").as_string().substr(std::string("CLASS_").size())
                + "," + list({
                    number(move, "power"), number(move, "accuracy"), number(move, "pp"), number(move, "priority"),
                    value(move, "effect"), number(move, "effectChance"),
                })
                + ",MoveRange::" + RANGES[range] + "," + std::to_string(number(move, "unkB"));
            if (here != there.second){
                ret += "{" + std::to_string(i) + ",{" + there.first + "," + here + "}},\n";
            }
        }
        return ret;
    }

    void species(){
        const std::vector<std::string> platinum = rows(m_platinum, "SPECIES");
        const std::vector<std::string> platinum_moves = rows(m_platinum, "LEVEL_MOVES");
        const Json stats = Json::parse(text("files/poketool/personal/personal.json"));
        const Json other_stats = Json::parse(text("files/poketool/personal_pearl/personal.json"));
        const Json ways = Json::parse(text("files/poketool/personal/evo.json"));
        const Json learned = Json::parse(text("files/poketool/personal/wotbl.json"));
        size_t place = 0;
        for (size_t i = 1; i <= SPECIES; i++){
            const std::string here = species_row(member(stats, "baseStats").items().at(i), member(ways, "evos").items().at(i));
            const std::string pearl = species_row(member(other_stats, "baseStats").items().at(i), member(ways, "evos").items().at(i));
            const std::pair<std::string, std::string> there = name_and_rest(platinum.at(i));
            //  All but the weight, which the battles' files here do not have, and the place of its moves.
            std::string fields = there.second.substr(0, there.second.rfind(','));
            const size_t level_at = fields.rfind(',');
            const size_t into_at = fields.rfind(',', level_at - 1);
            const size_t weight_at = fields.rfind(',', into_at - 1);
            fields.erase(weight_at, into_at - weight_at);
            if (here != fields || pearl != fields){
                fail(there.first, here != fields ? here : pearl, fields);
            }

            std::string line;
            size_t count = 1;
            for (const Json& move : member(member(learned, "wotbl").items().at(i), "moves").items()){
                line += std::to_string(number(move, "level") * 512 + m_facts.constant("MOVE_" + member(move, "move").as_string())) + ",";
                count++;
            }
            line += "0,";
            if (line != platinum_moves.at(i)){
                m_changed_species += "{" + std::to_string(i) + "," + std::to_string(place) + "},\n";
                m_level_moves += line + "\n";
                place += count;
            }
        }
    }
    std::string species_row(const Json& mon, const Json& ways) const{
        const std::vector<Json>& types = member(mon, "types").items();
        const std::vector<Json>& abilities = member(mon, "abilities").items();
        int into = 0;
        int level = 0;
        for (const Json& way : member(ways, "evos").items()){
            if (member(way, "method").as_string() == "EVO_LEVEL"){
                level = number(way, "param");
                into = m_facts.constant("SPECIES_" + member(way, "target").as_string());
                break;
            }
        }
        //  The part of them that is female; 2: neither. The game counts to 254.
        const double female = member(mon, "genderRatio").as_double();
        const int gender = female > 1 ? 255 : static_cast<int>(female * 254.75);
        return "{" + list({define(types[0].as_string()), define(types[1].as_string())})
            + "},{" + list({
                number(mon, "hp"), number(mon, "atk"), number(mon, "def"), number(mon, "speed"), number(mon, "spatk"), number(mon, "spdef"),
            })
            + "},{" + list({define(abilities[0].as_string()), define(abilities[1].as_string())})
            + "},GrowthRate::" + member(mon, "growthRate").as_string()
            + "," + list({number(mon, "catchRate"), number(mon, "expYield"), gender, into, level});
    }

    //  Gives the numbers that only Platinum has.
    std::string items() const{
        const std::vector<std::string> platinum = rows(m_platinum, "ITEMS");
        const Json data = Json::parse(text("files/itemtool/itemdata/item_data.json"));
        std::map<int, const Json*> by_number;
        for (const Json& item : member(data, "item_data").items()){
            by_number.emplace(m_facts.constant(member(item, "name").as_string()), &item);
        }
        std::vector<int> missing;
        for (size_t i = 1; i < platinum.size(); i++){
            const std::pair<std::string, std::string> there = name_and_rest(platinum[i]);
            const auto found = by_number.find(static_cast<int>(i));
            if (found == by_number.end()){
                if (there.first != "\"-\""){
                    missing.emplace_back(static_cast<int>(i));
                }
                continue;
            }
            const std::string here = item_row(*found->second);
            if (here != there.second){
                fail(there.first, here, there.second);
            }
        }
        machines();
        return list(missing);
    }
    std::string item_row(const Json& item) const{
        const int effect = define(member(item, "holdEffect").as_string());
        const int griseous_orb = 2;     //  Platinum put it between the others
        const Json& use = member(item, "partyUseParam");
        auto param = [&](const char* key){ return use.is_object() ? number(use, key) : 0; };
        auto bits = [&](const std::vector<const char*>& keys){
            int ret = 0;
            for (size_t c = 0; c < keys.size(); c++){
                ret |= param(keys[c]) != 0 ? 1 << c : 0;
            }
            return ret;
        };
        static const std::map<int, int> POCKETS{{0, 0}, {1, 4}, {2, 8}, {4, 1}, {8, 2}, {12, 3}, {16, 1}};
        const auto pocket = POCKETS.find(number(item, "unk8_B"));
        if (pocket == POCKETS.end()){
            throw DecompError("a pocket that is not known: " + std::to_string(number(item, "unk8_B")));
        }
        //  The three highest: all, half and a quarter.
        const int hp = param("hp_restore_param");
        const int pp = param("pp_restore_param");
        return list({
            number(item, "price"), effect < griseous_orb ? effect : effect + 1, number(item, "holdEffectParam"),
            pocket->second, hp >= 253 ? hp - 256 : hp,
            bits({"slp_heal", "psn_heal", "brn_heal", "frz_heal", "prz_heal", "cfs_heal", "inf_heal", "revive"}),
            (pp == 127 || pp == 255 ? -1 : pp) + (param("pp_restore_all") != 0 ? 100 : 0),
            bits({
                "atk_stages", "def_stages", "speed_stages", "spatk_stages", "spdef_stages", "accuracy_stages", "critrate_stages", "guard_spec",
            }),
        });
    }
    void machines() const{
        std::vector<int> moves;
        const int first = m_facts.constant("ITEM_TM01");
        for (int i = 0; i < 100; i++){
            moves.emplace_back(m_facts.move_of(first + i));
        }
        const std::string here = "FIRST_MACHINE = " + std::to_string(first) + ";\r\ninline constexpr uint16_t MACHINES[] = {" + list(moves) + "};";
        if (m_platinum.find(here) == std::string::npos){
            fail("A machine", here, "Platinum's");
        }
    }

private:
    const Decomp& m_decomp;
    const GameFacts& m_facts;
    std::string m_platinum;
    std::map<std::string, int> m_defines;
    std::string m_changed_species;
    std::string m_level_moves;
};


}


std::string diamond_battle_data_tables(const Decomp& decomp, const std::string& platinum){
    const std::string text = DiamondTables(decomp, platinum).run();
    std::string ret;
    for (char letter : text){
        if (letter == '\n'){
            ret += '\r';
        }
        ret += letter;
    }
    return ret;
}


}
}
