/*  AIPlaysAll AI Plays: what the program does for the AI in Legends: Z-A
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_ClaudePlays_LegendsZA_H
#define PokemonAutomation_AIPlaysAll_ClaudePlays_LegendsZA_H

#include <memory>
#include <string>
#include <vector>
#include "ClaudePlays_Expert.h"

namespace PokemonAutomation{

class ImageViewRGB32;
class UnitTestDatabase;

namespace AIPlaysAll{
namespace ClaudePlays{


std::unique_ptr<GameExpert> make_legends_za_expert();


namespace LegendsZA{

//  A cannot say yes to anything that matters on this screen, for
//  game_asks_nothing(). False: it can, or nobody knows.
bool asks_nothing(const ImageViewRGB32& frame);

}


void add_tests_LegendsZA(UnitTestDatabase& database);


}
}
}
#endif
