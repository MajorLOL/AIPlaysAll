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


}
}
}
#endif
