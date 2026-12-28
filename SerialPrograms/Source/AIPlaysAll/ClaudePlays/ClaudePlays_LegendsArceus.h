/*  AIPlaysAll AI Plays: what the program does for the AI in Legends: Arceus
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Knowledge of the game, and tools: battles, balls thrown in the field, the
 *  ride Pokemon, the camp and its tent, the flag of the map, the battles with
 *  the nobles. The routines of Pokemon Automation's programs for this game are
 *  behind them; where those want a whole program around them, or press on
 *  without looking, the same steps are taken here with their readers.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_ClaudePlays_LegendsArceus_H
#define PokemonAutomation_AIPlaysAll_ClaudePlays_LegendsArceus_H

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


std::unique_ptr<GameExpert> make_legends_arceus_expert();


namespace LegendsArceus{

//  A cannot say yes to anything that matters on this screen, for
//  game_asks_nothing(). False: it can, or nobody knows.
bool asks_nothing(const ImageViewRGB32& frame);

//  The main menu is open, for game_shows_main_menu().
bool shows_main_menu(const ImageViewRGB32& frame);


//  The rest is for the tools, and here for their tests.

//  What is on the screen, as far as the game's readers know it.
enum class Screen{
    OTHER,          //  another screen, or a scene or an animation
    BATTLE,         //  the battle menu
    NEXT_POKEMON,   //  the choice of a Pokemon in a battle
    BLACKED_OUT,    //  "Everything went black!"
    QUESTION,       //  a text with a list of answers beside it
    TEXT,           //  a text that waits for a button
    WORLD,          //  the player can walk
    MAP,
};
Screen screen_of(const ImageViewRGB32& frame);

//  The place of the cursor in the list of moves: 0 to 3. -1: it cannot be told.
int selected_move(const ImageViewRGB32& frame);

//  An item is in the hand (lower right), not a Pokemon.
bool item_in_hand(const ImageViewRGB32& frame);

//  Only the letters, small and without accents: an accent on "Poke Balls" does not matter.
std::string letters_of(const std::string& text);
//  "read" is "wanted" as the screen shows it: with an "s" behind it, or one
//  letter read wrong.
bool is_name(const std::string& read, const std::string& wanted);

//  The balls that catch_pokemon throws, by the names it takes.
const std::vector<std::string>& balls();

//  The five regions, by the names go_to_camp takes, in the order of the story.
const std::vector<std::string>& regions();
//  Which of them the title of the map names. -1: none.
int region_of(const std::string& title);

//  The answer that holds "word", from 0. -1: none.
int answer_with(const std::vector<std::string>& answers, const std::string& word);

//  How long the camera is pushed to the side when the flag is at "x" (0 to 1)
//  of the screen, in milliseconds: below 0 to the left, 0 not at all.
int camera_push(double x);

}


void add_tests_LegendsArceus(UnitTestDatabase& database);


}
}
}
#endif
