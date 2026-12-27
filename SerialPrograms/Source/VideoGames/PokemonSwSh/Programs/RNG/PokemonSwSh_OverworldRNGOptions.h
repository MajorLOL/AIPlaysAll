/*  Overworld RNG Options
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  AIPlaysAll: what "Overworld Shiny RNG" and "Shiny Value Finder" both ask.
 */

#ifndef PokemonAutomation_PokemonSwSh_OverworldRNGOptions_H
#define PokemonAutomation_PokemonSwSh_OverworldRNGOptions_H

#include <array>
#include <optional>
#include <string>
#include <vector>
#include "Common/Cpp/Options/EnumDropdownDatabase.h"
#include "Pokemon/Pokemon_IvJudge.h"
#include "PokemonSwSh_OverworldRNG.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{


//  Only these fixed spawns have a fixed gender or ability, or three guaranteed 31s.
enum class FixedSpawnType{
    ORDINARY,
    COBALION,
    CONKELDURR,
    CRAWDAUNT,
    DITTO,
    DREDNAW,
    GASTRODON,
    GLALIE,
    GOLDUCK,
    GRIMMSNARL,
    HATTERENE,
    HAXORUS,
    KOMMO_O,
    LAPRAS,
    MACHAMP,
    MILOTIC,
    ROTOM,
    SALAZZLE,
    SPIRITOMB,
    STUNFISK,
    TERRAKION,
    VIRIZION,
};
const EnumDropdownDatabase<FixedSpawnType>& FixedSpawnType_Database();
FixedSpawn to_fixed_spawn(FixedSpawnType type);


//  "2816, 9376" -> {2816, 9376}. Nothing if there is something else in it than numbers up to 65535.
std::optional<std::vector<uint16_t>> parse_shiny_values(const std::string& text);
std::string shiny_values_to_string(const std::vector<uint16_t>& values);

//  "31/4/20-22/x/6/29" in the order of the game (Speed is the last). "x" is unknown and gives
//  no range. Nothing if it is something else than 6 IVs.
std::optional<std::array<std::optional<ObservedShiny::Range>, 6>> parse_ivs(const std::string& text);

//  Both IDs as the game shows them: the Trainer ID has 6 digits and the Secret ID 4.
//  Nothing if no Trainer has these.
std::optional<uint16_t> shiny_value_from_ids(uint32_t trainer_id, uint32_t secret_id);


//  AIPlaysAll: the IVs that the judge gives a name.
ObservedShiny::Range judge_to_range(IvJudgeFilter judge);


//  AIPlaysAll: the Pokemon that the player wants (Overworld Shiny RNG).
enum class OverworldMarkFilter{
    ANYTHING,
    ANY_MARK,
    RARE_MARK,
    UNCOMMON_MARK,
    WEATHER_MARK,
    TIME_MARK,
    PERSONALITY_MARK,
};
const EnumDropdownDatabase<OverworldMarkFilter>& OverworldMarkFilter_Database();

//  The 28 personality marks in the order of the game (0 to 27), and any of them.
const uint8_t ANY_PERSONALITY_MARK = 28;
const IntegerEnumDropdownDatabase& PersonalityMark_Database();

struct OverworldTargetFilter{
    bool shiny = true;
    uint32_t natures = (1u << 25) - 1;      //  Bit n: nature n (in the order of the game) is wanted.
    std::array<ObservedShiny::Range, 6> ivs = {{{0, 31}, {0, 31}, {0, 31}, {0, 31}, {0, 31}, {0, 31}}};
    OverworldMarkFilter mark = OverworldMarkFilter::ANYTHING;
    uint8_t personality = ANY_PERSONALITY_MARK;     //  For PERSONALITY_MARK.
};
bool target_filter_match(const OverworldTargetFilter& filter, const OverworldPokemon& pokemon);

//  The chance that a Pokemon of this spawn has the wanted IVs, nature and mark (shiny or not).
//  0 if none can: without guaranteed IVs no seed of 32 bits gives six IVs of 31.
double target_filter_chance(
    const OverworldTargetFilter& filter,
    const FixedSpawn& spawn, const TrainerLuck& luck, OverworldWeather weather
);


}
}
}
#endif
