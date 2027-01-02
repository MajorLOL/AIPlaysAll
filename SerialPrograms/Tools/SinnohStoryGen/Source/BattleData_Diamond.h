/*  Sinnoh Story Generator: the facts of battles in Diamond and Pearl
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  Nearly all is as in Platinum (BattleData.h), so this writes only what is
 *  not: a move, the moves that some Pokemon learn, and the items that came with
 *  Platinum (DsStory_BattleData_Diamond.h). It compares row by row, and throws
 *  when something else differs, so nothing is left out in silence.
 *
 */

#ifndef PokemonAutomation_SinnohStoryGen_BattleData_Diamond_H
#define PokemonAutomation_SinnohStoryGen_BattleData_Diamond_H

#include <string>

namespace PokemonAutomation{
namespace SinnohStoryGen{

class Decomp;


//  The text of the file, for both versions. `decomp` is Diamond or Pearl on the DS.
std::string diamond_battle_data_tables(const Decomp& decomp, const std::string& platinum);


}
}
#endif
