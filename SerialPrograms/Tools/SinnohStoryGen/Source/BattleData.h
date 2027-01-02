/*  Sinnoh Story Generator: the facts of battles
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  Reads the moves, the Pokemon and the items of pret/pokeplatinum and writes
 *  them as the tables that the program's Auto Story of the DS games computes
 *  damage with (DsStory_BattleData_Tables.h). Numbers and English names only.
 *
 */

#ifndef PokemonAutomation_SinnohStoryGen_BattleData_H
#define PokemonAutomation_SinnohStoryGen_BattleData_H

#include <string>

namespace PokemonAutomation{
namespace SinnohStoryGen{


//  The text of the file. Throws when the decompilation doesn't look as expected.
std::string battle_data_tables(const std::string& platinum);

//  Writes it. Returns false when the file already had this text.
bool write_battle_data(const std::string& platinum, const std::string& output);


}
}
#endif
