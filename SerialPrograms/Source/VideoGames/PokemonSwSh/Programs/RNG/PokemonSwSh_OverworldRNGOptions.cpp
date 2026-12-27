/*  Overworld RNG Options
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <limits>
#include "PokemonSwSh_OverworldRNGOptions.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{


const EnumDropdownDatabase<FixedSpawnType>& FixedSpawnType_Database(){
    static const EnumDropdownDatabase<FixedSpawnType> DATABASE({
        {FixedSpawnType::ORDINARY,      "ordinary",     "None of the ones below (almost all of them)"},
        {FixedSpawnType::COBALION,      "cobalion",     "Cobalion"},
        {FixedSpawnType::CONKELDURR,    "conkeldurr",   "Conkeldurr (Motostoke Riverbank)"},
        {FixedSpawnType::CRAWDAUNT,     "crawdaunt",    "Crawdaunt (Turffield)"},
        {FixedSpawnType::DITTO,         "ditto",        "Ditto (Workout Sea)"},
        {FixedSpawnType::DREDNAW,       "drednaw",      "Drednaw (Route 2)"},
        {FixedSpawnType::GASTRODON,     "gastrodon",    "Gastrodon (Galar Mine No. 2)"},
        {FixedSpawnType::GLALIE,        "glalie",       "Glalie (Route 9)"},
        {FixedSpawnType::GOLDUCK,       "golduck",      "Golduck (Challenge Beach)"},
        {FixedSpawnType::GRIMMSNARL,    "grimmsnarl",   "Grimmsnarl (Stony Wilderness)"},
        {FixedSpawnType::HATTERENE,     "hatterene",    "Hatterene (Lake of Outrage)"},
        {FixedSpawnType::HAXORUS,       "haxorus",      "Haxorus (Axew's Eye)"},
        {FixedSpawnType::KOMMO_O,       "kommo-o",      "Kommo-o (Dusty Bowl)"},
        {FixedSpawnType::LAPRAS,        "lapras",       "Lapras (Route 2)"},
        {FixedSpawnType::MACHAMP,       "machamp",      "Machamp (Giant's Mirror)"},
        {FixedSpawnType::MILOTIC,       "milotic",      "Milotic (level 60)"},
        {FixedSpawnType::ROTOM,         "rotom",        "Rotom in its normal form (Workout Sea)"},
        {FixedSpawnType::SALAZZLE,      "salazzle",     "Salazzle (Challenge Road)"},
        {FixedSpawnType::SPIRITOMB,     "spiritomb",    "Spiritomb"},
        {FixedSpawnType::STUNFISK,      "stunfisk",     "Stunfisk (Galar Mine No. 2)"},
        {FixedSpawnType::TERRAKION,     "terrakion",    "Terrakion"},
        {FixedSpawnType::VIRIZION,      "virizion",     "Virizion"},
    });
    return DATABASE;
}
FixedSpawn to_fixed_spawn(FixedSpawnType type){
    switch (type){
    case FixedSpawnType::ORDINARY:
        return {false, false, 0};
    case FixedSpawnType::COBALION:
    case FixedSpawnType::SPIRITOMB:
    case FixedSpawnType::TERRAKION:
    case FixedSpawnType::VIRIZION:
        return {false, true, 3};
    case FixedSpawnType::CONKELDURR:
    case FixedSpawnType::GOLDUCK:
    case FixedSpawnType::HAXORUS:
    case FixedSpawnType::KOMMO_O:
    case FixedSpawnType::MACHAMP:
    case FixedSpawnType::STUNFISK:
        return {false, true, 0};
    case FixedSpawnType::CRAWDAUNT:
    case FixedSpawnType::DITTO:
    case FixedSpawnType::DREDNAW:
    case FixedSpawnType::GASTRODON:
    case FixedSpawnType::GLALIE:
    case FixedSpawnType::LAPRAS:
    case FixedSpawnType::ROTOM:
        return {false, false, 3};
    case FixedSpawnType::GRIMMSNARL:
    case FixedSpawnType::HATTERENE:
    case FixedSpawnType::SALAZZLE:
        return {true, false, 0};
    case FixedSpawnType::MILOTIC:
        return {true, true, 0};
    }
    return {false, false, 0};
}


std::optional<std::vector<uint16_t>> parse_shiny_values(const std::string& text){
    std::vector<uint16_t> ret;
    std::optional<uint32_t> number;
    for (size_t c = 0; c <= text.size(); c++){
        char ch = c < text.size() ? text[c] : ',';
        if ('0' <= ch && ch <= '9'){
            number = number.value_or(0) * 10 + (uint32_t)(ch - '0');
            if (number.value() > std::numeric_limits<uint16_t>::max()){
                return std::nullopt;
            }
            continue;
        }
        if (ch != ',' && ch != ' '){
            return std::nullopt;
        }
        if (number.has_value()){
            ret.emplace_back((uint16_t)number.value());
            number.reset();
        }
    }
    return ret;
}
std::string shiny_values_to_string(const std::vector<uint16_t>& values){
    std::string ret;
    for (uint16_t value : values){
        if (!ret.empty()){
            ret += ", ";
        }
        ret += std::to_string(value);
    }
    return ret;
}


namespace{

std::optional<uint8_t> parse_iv(const std::string& text){
    if (text.empty() || text.size() > 2 || text.find_first_not_of("0123456789") != std::string::npos){
        return std::nullopt;
    }
    int iv = std::stoi(text);
    return iv <= 31 ? std::optional<uint8_t>((uint8_t)iv) : std::nullopt;
}

}
std::optional<std::array<std::optional<ObservedShiny::Range>, 6>> parse_ivs(const std::string& text){
    std::array<std::optional<ObservedShiny::Range>, 6> ret;
    size_t start = 0;
    for (size_t c = 0; c < ret.size(); c++){
        size_t end = text.find('/', start);
        if ((end == std::string::npos) != (c + 1 == ret.size())){
            return std::nullopt;
        }
        std::string part = text.substr(start, end == std::string::npos ? end : end - start);
        std::erase(part, ' ');
        start = end + 1;

        if (part == "x" || part == "X"){
            continue;
        }
        size_t dash = part.find('-');
        std::optional<uint8_t> min = parse_iv(part.substr(0, dash));
        std::optional<uint8_t> max = dash == std::string::npos ? min : parse_iv(part.substr(dash + 1));
        if (!min.has_value() || !max.has_value() || min.value() > max.value()){
            return std::nullopt;
        }
        ret[c] = ObservedShiny::Range{min.value(), max.value()};
    }
    return ret;
}


std::optional<uint16_t> shiny_value_from_ids(uint32_t trainer_id, uint32_t secret_id){
    if (trainer_id > 999999){
        return std::nullopt;
    }
    uint64_t both = (uint64_t)secret_id * 1000000 + trainer_id;
    if (both > std::numeric_limits<uint32_t>::max()){
        return std::nullopt;
    }
    return (uint16_t)((both >> 16) ^ (both & 0xffff));
}


}
}
}
