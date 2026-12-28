/*  AIPlaysAll AI Plays: what the program does for the AI in Brilliant Diamond and Shining Pearl
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  What the AI is told of the game, and tools that do in one call what would
 *  take it many: a fight with the moves it chose, running away, catching, the
 *  texts of people, the nurse, the main menu, and walking by tiles. They are
 *  made with the readers and the routines of Pokemon Automation's programs for
 *  this game (Source/PokemonBDSP).
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_ClaudePlays_BrilliantDiamond_H
#define PokemonAutomation_AIPlaysAll_ClaudePlays_BrilliantDiamond_H

#include <memory>
#include <optional>
#include <string>
#include <vector>
#include "ClaudePlays_Expert.h"

namespace PokemonAutomation{

class ImageViewRGB32;
class UnitTestDatabase;

namespace AIPlaysAll{
namespace ClaudePlays{


std::unique_ptr<GameExpert> make_brilliant_diamond_expert();


//  What the tools go by, for the tests.
namespace BrilliantDiamond{

//  A cannot say yes to anything that matters on this screen, for
//  game_asks_nothing(). False: it can, or nobody knows. (No reader knows the
//  open world of this game, so there it is always false.)
bool asks_nothing(const ImageViewRGB32& frame);

//  The white arrow in the corner of a text box: more follows, so that a press
//  only turns the page. (The last text of somebody has no arrow, and neither
//  has a question.)
bool more_text_follows(const ImageViewRGB32& frame);

//  How much of the picture is not as it was before, 0 to 1. The middle, where
//  the player stands, does not count.
double share_changed(const ImageViewRGB32& before, const ImageViewRGB32& after);
//  How many tiles the player came further in the direction of "dx" and "dy"
//  (one of them 1 or -1, the other 0) between two pictures of standing still.
//  Nothing: it is not clear.
std::optional<int> tiles_walked(const ImageViewRGB32& before, const ImageViewRGB32& after, int dx, int dy);

//  English words of the nurse. False: somebody else, or another language.
bool is_about_healing(const std::string& text);

//  The balls that catch_pokemon takes. The Master Ball is not among them.
const std::vector<std::string>& balls();

}


void add_tests_BrilliantDiamond(UnitTestDatabase& database);


}
}
}
#endif
