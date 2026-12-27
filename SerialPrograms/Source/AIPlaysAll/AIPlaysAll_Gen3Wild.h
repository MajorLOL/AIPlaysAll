/*  AIPlaysAll Gen 3 Wild Pokemon
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The wild Pokemon of the battle that is on, from the memory of the game, for
 *  FireRed, LeafGreen, Ruby, Sapphire and Emerald on mGBA: its species, nature,
 *  IVs and shiny value. A console shows none of that in a wild battle, so there
 *  is nothing to read there.
 *
 *  Only read, nothing in the game changes. The addresses are facts of the
 *  games (gEnemyParty in the symbols of pret's decompilations).
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_Gen3Wild_H
#define PokemonAutomation_AIPlaysAll_Gen3Wild_H

#include <stdint.h>
#include <array>
#include <optional>
#include <string>
#include "AIPlaysAll_FrlgMemory.h"

namespace PokemonAutomation{
class Logger;
class UnitTestDatabase;
namespace NintendoSwitch{
    class ProController;
}
namespace AIPlaysAll{


//  0 to 65535. Below 8 the Pokemon is shiny.
uint32_t gen3_shiny_value(const FrlgMemory::PartyMon& mon);
//  HP, Attack, Defense, Sp. Atk, Sp. Def, Speed.
std::array<int, 6> gen3_ivs(const FrlgMemory::PartyMon& mon);
//  "Adamant".
const char* gen3_nature(const FrlgMemory::PartyMon& mon);
//  "Adamant, IVs 31/12/4/0/25/9 (HP/Atk/Def/SpA/SpD/Spe), shiny value 1,234".
std::string gen3_details(const FrlgMemory::PartyMon& mon);


//  The first Pokemon of the other side, for the game whose code is at
//  0x080000AC. After a battle the last one stays there: ask during a battle.
//  Nothing: another game, or none there. Throws what "read" throws.
std::optional<FrlgMemory::PartyMon> read_gen3_opponent(const FrlgMemory::ReadMemory& read);

//  Whether read_gen3_opponent() knows the game that is on.
bool gen3_memory_is_known(const FrlgMemory::ReadMemory& read);

//  Whether the controller of a program plays on mGBA, which can read memory.
bool can_read_gen3_memory(NintendoSwitch::ProController& controller);
//  And whether the game there is known. Never throws for a mGBA that is silent.
bool gen3_memory_is_known(Logger& logger, NintendoSwitch::ProController& controller);

//  The same for a program: nothing on a console, or when mGBA does not answer
//  (then the log says why).
std::optional<FrlgMemory::PartyMon> read_gen3_opponent(Logger& logger, NintendoSwitch::ProController& controller);


void add_tests_Gen3Wild(UnitTestDatabase& database);


}
}
#endif
