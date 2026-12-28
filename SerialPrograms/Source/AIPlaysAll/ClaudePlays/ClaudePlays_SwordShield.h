/*  AIPlaysAll AI Plays: what the program does for the AI in Sword and Shield
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_ClaudePlays_SwordShield_H
#define PokemonAutomation_AIPlaysAll_ClaudePlays_SwordShield_H

#include <memory>
#include <string>
#include <vector>
#include "ClaudePlays_Expert.h"

namespace PokemonAutomation{

class ImageViewRGB32;
class UnitTestDatabase;

namespace AIPlaysAll{
namespace ClaudePlays{


std::unique_ptr<GameExpert> make_sword_shield_expert();


namespace SwordShield{

//  A cannot say yes to anything that matters on this screen, for
//  game_asks_nothing(). False: it can, or nobody knows.
bool asks_nothing(const ImageViewRGB32& frame);

}


void add_tests_SwordShield(UnitTestDatabase& database);


}
}
}
#endif
