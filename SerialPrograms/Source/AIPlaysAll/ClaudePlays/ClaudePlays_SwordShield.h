/*  AIPlaysAll AI Plays: what the program does for the AI in Sword and Shield
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Nobody can read the memory of a game on a Switch. What the program has are
 *  the readers and routines of its Story, Battle Tower and catching programs:
 *  this expert offers them to the AI as tools, and tells it what the game is
 *  about.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_ClaudePlays_SwordShield_H
#define PokemonAutomation_AIPlaysAll_ClaudePlays_SwordShield_H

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


std::unique_ptr<GameExpert> make_sword_shield_expert();


//
//  Its parts, for the tests.
//

namespace SwordShield{

enum class Shows{
    //  An animation, a scene, or a screen that no reader knows.
    OTHER,
    //  The Y-Comm icon: the player can walk. (It is not there in a Gym mission.)
    WALKS,
    MAIN_MENU,
    FADE,
    TEXT,
    //  A text with a list of answers.
    QUESTION,
    //  A list of answers without a text.
    LIST,
    BATTLE_MENU,
    MOVES,
    //  The list of the team.
    PARTY,
};
Shows what_shows(const ImageViewRGB32& frame);

//  A cannot say yes to anything that matters on this screen, for
//  game_asks_nothing(). False: it can, or nobody knows.
bool asks_nothing(const ImageViewRGB32& frame);

//  Clockwise from up on the screen. None: not one of the eight names.
std::optional<double> degrees_of(const std::string& direction);

//  The balls that catch_pokemon throws. The Master Ball is not among them.
const std::vector<std::string>& balls();

//  What the game asks in the middle of a battle.
enum class BattleQuestion{
    //  Whether to change the Pokemon, before the other trainer's next one.
    CHANGE,
    //  Whether to use the next one after a faint.
    NEXT,
    OTHER,
};
BattleQuestion battle_question(const std::string& text);
//  The nurse of a Pokemon Center asks whether to heal the team.
bool asks_to_heal(const std::string& text);
//  "There's no running from a Trainer battle!"
bool says_no_running(const std::string& text);

}


void add_tests_SwordShield(UnitTestDatabase& database);


}
}
}
#endif
