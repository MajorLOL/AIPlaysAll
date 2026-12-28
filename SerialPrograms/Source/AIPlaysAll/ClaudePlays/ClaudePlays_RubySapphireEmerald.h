/*  AIPlaysAll AI Plays: what the program does for the AI in Ruby, Sapphire and Emerald
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_ClaudePlays_RubySapphireEmerald_H
#define PokemonAutomation_AIPlaysAll_ClaudePlays_RubySapphireEmerald_H

#include <memory>
#include <string>
#include <vector>
#include "ClaudePlays_Expert.h"

namespace PokemonAutomation{

class ImageViewRGB32;
class UnitTestDatabase;

namespace AIPlaysAll{
namespace ClaudePlays{


std::unique_ptr<GameExpert> make_ruby_sapphire_emerald_expert();


namespace RubySapphireEmerald{

//  A cannot say yes to anything that matters on this screen, for
//  game_asks_nothing(). False: it can, or nobody knows.
bool asks_nothing(const ImageViewRGB32& frame);

//  What the program recognizes on the screen, for game_sees().
std::vector<std::string> sees(const ImageViewRGB32& frame);

//  The START menu is open, for game_shows_main_menu().
bool shows_main_menu(const ImageViewRGB32& frame);

}


void add_tests_RubySapphireEmerald(UnitTestDatabase& database);


}
}
}
#endif
