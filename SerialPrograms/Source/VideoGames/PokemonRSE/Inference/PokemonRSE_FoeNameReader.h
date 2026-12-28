/*  Foe Name Reader
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Which Pokemon a battle of Ruby, Sapphire or Emerald is with, from the name in
 *  the box at the top left. The box is in the same place in all three games.
 *
 *  Its letters are seven pixels high, and the text recognition takes many of
 *  them for another: ZUBAT with "V" for "Z" was a VOLBEAT to the reader that
 *  fits the other games. Here the letters are made softer first, and the name
 *  that comes out is compared with those of the first 386 Pokemon, where the
 *  letters that look alike in this font count for little.
 *
 */

#ifndef PokemonAutomation_PokemonRSE_FoeNameReader_H
#define PokemonAutomation_PokemonRSE_FoeNameReader_H

#include <string>
#include "CommonFramework/Language.h"

namespace PokemonAutomation{
class ImageViewRGB32;
class LanguageSet;
class UnitTestDatabase;
namespace NintendoSwitch{
namespace PokemonRSE{


//  The languages whose names it knows: those of the games with this font.
const LanguageSet& foe_name_languages();

//  The slug of the Pokemon in the box of a battle. Empty: no box, or not sure.
std::string read_foe_species(Language language, const ImageViewRGB32& screen);

//  The slug of the name that "read" stands for: "HUDEIF" is "mudkip". Empty: no
//  name is near enough, or two are (NIDORAN, whose sign is not read).
std::string closest_foe_species(Language language, const std::string& read);


void add_tests_FoeNameReader(UnitTestDatabase& database);


}
}
}
#endif
