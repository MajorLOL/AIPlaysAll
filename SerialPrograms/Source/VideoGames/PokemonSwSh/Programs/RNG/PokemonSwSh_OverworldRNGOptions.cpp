/*  Overworld RNG Options
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <algorithm>
#include <bit>
#include <cmath>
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


ObservedShiny::Range judge_to_range(IvJudgeFilter judge){
    switch (judge){
    case IvJudgeFilter::Anything:
        return {0, 31};
    case IvJudgeFilter::NoGood:
        return {0, 0};
    case IvJudgeFilter::Decent:
        return {1, 15};
    case IvJudgeFilter::PrettyGood:
        return {16, 25};
    case IvJudgeFilter::VeryGood:
        return {26, 29};
    case IvJudgeFilter::Fantastic:
        return {30, 30};
    case IvJudgeFilter::Best:
        return {31, 31};
    }
    return {0, 31};
}


const EnumDropdownDatabase<OverworldMarkFilter>& OverworldMarkFilter_Database(){
    static const EnumDropdownDatabase<OverworldMarkFilter> database({
        {OverworldMarkFilter::ANYTHING,         "anything",     "With or without a mark"},
        {OverworldMarkFilter::ANY_MARK,         "any-mark",     "Any mark"},
        {OverworldMarkFilter::RARE_MARK,        "rare",         "Rare Mark"},
        {OverworldMarkFilter::UNCOMMON_MARK,    "uncommon",     "Uncommon Mark"},
        {OverworldMarkFilter::WEATHER_MARK,     "weather",      "Weather mark (not in clear weather)"},
        {OverworldMarkFilter::TIME_MARK,        "time",         "Time mark (which one depends on the clock)"},
        {OverworldMarkFilter::PERSONALITY_MARK, "personality",  "Personality mark (choose it below)"},
    });
    return database;
}

const IntegerEnumDropdownDatabase& PersonalityMark_Database(){
    //  In the order in which the game draws them: the value is the mark's number (0 to 27).
    static const IntegerEnumDropdownDatabase database({
        {0,  "rowdy",           "Rowdy Mark"},
        {1,  "absent-minded",   "Absent-Minded Mark"},
        {2,  "jittery",         "Jittery Mark"},
        {3,  "excited",         "Excited Mark"},
        {4,  "charismatic",     "Charismatic Mark"},
        {5,  "calmness",        "Calmness Mark"},
        {6,  "intense",         "Intense Mark"},
        {7,  "zoned-out",       "Zoned-Out Mark"},
        {8,  "joyful",          "Joyful Mark"},
        {9,  "angry",           "Angry Mark"},
        {10, "smiley",          "Smiley Mark"},
        {11, "teary",           "Teary Mark"},
        {12, "upbeat",          "Upbeat Mark"},
        {13, "peeved",          "Peeved Mark"},
        {14, "intellectual",    "Intellectual Mark"},
        {15, "ferocious",       "Ferocious Mark"},
        {16, "crafty",          "Crafty Mark"},
        {17, "scowling",        "Scowling Mark"},
        {18, "kindly",          "Kindly Mark"},
        {19, "flustered",       "Flustered Mark"},
        {20, "pumped-up",       "Pumped-Up Mark"},
        {21, "zero-energy",     "Zero Energy Mark"},
        {22, "prideful",        "Prideful Mark"},
        {23, "unsure",          "Unsure Mark"},
        {24, "humble",          "Humble Mark"},
        {25, "thorny",          "Thorny Mark"},
        {26, "vigor",           "Vigor Mark"},
        {27, "slump",           "Slump Mark"},
        {ANY_PERSONALITY_MARK, "any", "Any personality mark"},
    });
    return database;
}


bool target_filter_match(const OverworldTargetFilter& filter, const OverworldPokemon& pokemon){
    if (filter.shiny && !pokemon.shiny){
        return false;
    }
    if ((filter.natures & (1u << pokemon.nature)) == 0){
        return false;
    }
    for (size_t c = 0; c < 6; c++){
        if (pokemon.ivs[c] < filter.ivs[c].min || pokemon.ivs[c] > filter.ivs[c].max){
            return false;
        }
    }
    switch (filter.mark){
    case OverworldMarkFilter::ANYTHING:
        return true;
    case OverworldMarkFilter::ANY_MARK:
        return pokemon.mark != PokemonMark::NONE;
    case OverworldMarkFilter::RARE_MARK:
        return pokemon.mark == PokemonMark::RARE;
    case OverworldMarkFilter::UNCOMMON_MARK:
        return pokemon.mark == PokemonMark::UNCOMMON;
    case OverworldMarkFilter::WEATHER_MARK:
        return pokemon.mark == PokemonMark::WEATHER;
    case OverworldMarkFilter::TIME_MARK:
        return pokemon.mark == PokemonMark::TIME;
    case OverworldMarkFilter::PERSONALITY_MARK:
        return pokemon.mark == PokemonMark::PERSONALITY &&
            (filter.personality >= ANY_PERSONALITY_MARK || pokemon.personality == filter.personality);
    }
    return true;
}


double target_filter_chance(
    const OverworldTargetFilter& filter,
    const FixedSpawn& spawn, const TrainerLuck& luck, OverworldWeather weather
){
    //  IVs: every set of guaranteed stats is as likely, the others are 0 to 31.
    const size_t perfect = std::min<size_t>(spawn.perfect_ivs, 6);
    bool all_31 = true;
    for (const ObservedShiny::Range& range : filter.ivs){
        all_31 &= range.min == 31;
    }
    if (perfect == 0 && all_31){
        //  Counted over all 2^32 seeds: none gives six 31s.
        return 0;
    }
    double ivs = 0;
    size_t sets = 0;
    for (uint8_t stats = 0; stats < 64; stats++){
        if ((size_t)std::popcount(stats) != perfect){
            continue;
        }
        sets++;
        double chance = 1;
        for (size_t c = 0; c < 6; c++){
            const ObservedShiny::Range& range = filter.ivs[c];
            if (stats & (1u << c)){
                chance *= range.max >= 31 ? 1 : 0;
            }else{
                chance *= range.max >= range.min ? (double)(range.max - range.min + 1) / 32 : 0;
            }
        }
        ivs += chance;
    }
    ivs /= (double)sets;

    const double nature = (double)std::popcount(filter.natures & ((1u << 25) - 1)) / 25;

    //  The marks: each roll checks them in this order, the first one ends it.
    const double rare = 1. / 1000;
    const double personality = (1 - rare) / 100;
    const double uncommon = (1 - rare) * (99. / 100) / 50;
    const bool weather_mark = weather != OverworldWeather::CLEAR;
    const double in_weather = weather_mark ? (1 - rare) * (99. / 100) * (49. / 50) / 50 : 0;
    const double in_time = (1 - rare) * (99. / 100) * (49. / 50) * (weather_mark ? 49. / 50 : 1) / 50;
    const double none = 1 - rare - personality - uncommon - in_weather - in_time;
    const size_t rolls = luck.mark_charm ? 3 : 1;
    double reach = 0;   //  The chance to get to a roll, summed over the rolls.
    for (size_t c = 0; c < rolls; c++){
        reach += std::pow(none, (double)c);
    }
    double mark = 1;
    switch (filter.mark){
    case OverworldMarkFilter::ANYTHING:
        mark = 1;
        break;
    case OverworldMarkFilter::ANY_MARK:
        mark = 1 - std::pow(none, (double)rolls);
        break;
    case OverworldMarkFilter::RARE_MARK:
        mark = rare * reach;
        break;
    case OverworldMarkFilter::UNCOMMON_MARK:
        mark = uncommon * reach;
        break;
    case OverworldMarkFilter::WEATHER_MARK:
        mark = in_weather * reach;
        break;
    case OverworldMarkFilter::TIME_MARK:
        mark = in_time * reach;
        break;
    case OverworldMarkFilter::PERSONALITY_MARK:
        mark = personality * reach * (filter.personality >= ANY_PERSONALITY_MARK ? 1 : 1. / 28);
        break;
    }
    return ivs * nature * mark;
}


}
}
}
