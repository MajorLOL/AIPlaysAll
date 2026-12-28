/*  AIPlaysAll AI Plays: what the program does for the AI in Ruby, Sapphire and Emerald
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_ClaudePlays_RubySapphireEmerald_H
#define PokemonAutomation_AIPlaysAll_ClaudePlays_RubySapphireEmerald_H

#include <stddef.h>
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


//
//  Open for the tests.
//

//  "phrase" is in "text", as the games' small letters are read: only letters
//  count, and "wrong" of them may be wrong, missing or too many.
bool has_phrase(const std::string& text, const std::string& phrase, size_t wrong);

//  The balls that catch_pokemon throws.
const std::vector<std::string>& balls();
//  Which ball a line of the bag is, as it was read ("POKe BALL"). "": none.
std::string ball_of_line(const std::string& text);

//  The places that walk_to walks to: the maps of Emerald's AutoStory.
const std::vector<std::string>& places();
//  Where the player stands on this picture: "Oldale Town, 6 17". "": not sure.
//  Rooms that look alike in more than one town: "a Pokemon Center, 7 4" and "a
//  house, 4 6". In Ruby and Sapphire only the Pokemon Centers are looked for.
std::string place_seen(const ImageViewRGB32& frame, bool emerald);
//  The way from a tile of one of them to another: "20 steps, Oldale Town, Route
//  101, Littleroot Town". "": none.
std::string way_between(const std::string& from, int x, int y, const std::string& to);

}


void add_tests_RubySapphireEmerald(UnitTestDatabase& database);


}
}
}
#endif
