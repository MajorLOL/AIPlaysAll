/*  AIPlaysAll Legends: Arceus: Spawn Search and PermuteMMO Files
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Two programs that need no controller:
 *
 *  - Spawn Search: what comes next at a spot whose group seed is known, with
 *    filters for the size, shiny, alpha and the IVs (AIPlaysAll_LASpawns.h).
 *  - PermuteMMO Files: writes the outbreaks of a modded Switch to the files
 *    that PermuteMMO reads (https://github.com/kwsch/PermuteMMO, a separate
 *    program, GPL-3.0).
 *
 *  Experimental: the arithmetic is tested, reading a Switch is not.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_LASpawnSearch_H
#define PokemonAutomation_AIPlaysAll_LASpawnSearch_H

#include <memory>
#include <string>
#include <vector>
#include "AIPlaysAll_LAMemory.h"
#include "AIPlaysAll_LASpawns.h"

namespace PokemonAutomation{
    class PanelDescriptor;
    class UnitTestDatabase;
namespace AIPlaysAll{
namespace LegendsArceus{


enum class SpotKind{
    OUTBREAK,
    MASSIVE_OUTBREAK,
    SINGLE,
};
//  What appears in a spot of this kind. "table" is what the user typed;
//  empty is the usual one of the kind. False when it cannot be read.
bool rules_of(SpotKind kind, const std::string& table, size_t total, SpawnRules& rules);

//  "remove 2, 1 -> number 2 of the new ones: shiny, alpha, size 255 (XXXL)...".
std::string find_text(const SpawnFind& find);


struct OutputFile{
    std::string name;           //  may have a folder in front ("spawners/1-...")
    std::string bytes;
};
//  The files for PermuteMMO of what was read from the Switch.
std::vector<OutputFile> permute_mmo_files(const OutbreakBlocks& blocks);


std::unique_ptr<PanelDescriptor> make_SpawnSearch();
std::unique_ptr<PanelDescriptor> make_PermuteMMOFiles();

void add_tests_LASpawnSearch(UnitTestDatabase& database);



}
}
}
#endif
