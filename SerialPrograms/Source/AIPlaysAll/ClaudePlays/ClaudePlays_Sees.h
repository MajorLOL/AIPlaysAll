/*  AIPlaysAll AI Plays: what the program's own readers see
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The other programs of a game have picture readers (detectors) that know
 *  what a screen of that game shows: a dialog box, a menu. AI Plays runs
 *  the readers of the games that have measured ones on every picture it takes
 *  of the screen, and puts what they found at the end of a result:
 *
 *      Screen: still now. The program sees: the main menu.
 *
 *  This is a hint beside the picture, never instead of it. The readers say
 *  only what they recognize: a result without this part does not say that
 *  the screen shows nothing of the kind, and a reader can be wrong.
 *
 *  Games with readers so far: Sword and Shield, Brilliant Diamond and Shining
 *  Pearl, Legends: Arceus, Scarlet and Violet, and Legends: Z-A. A reader is
 *  used here only when it was held to stored pictures of its game: the ones it
 *  has to recognize, and every other picture of that game in the test
 *  repository, on which it has to stay silent (ClaudePlays_Sees_Tests.cpp).
 *  Ruby, Sapphire and Emerald have readers too, but those were held to drawn
 *  screens only: there are too few stored pictures of these games.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_ClaudePlays_Sees_H
#define PokemonAutomation_AIPlaysAll_ClaudePlays_Sees_H

#include <string>
#include <vector>
#include "ClaudePlays_Games.h"

namespace PokemonAutomation{

class ImageViewRGB32;

namespace AIPlaysAll{
namespace ClaudePlays{


//  The game has readers whose findings go into the results (game_sees()).
bool game_has_readers(GameId game);

//  What the game's readers recognize in "frame", as the end of a sentence
//  that begins "The program sees": "the main menu", "a white dialog box and
//  a blue message box". Empty: nothing they know, or the game has no readers.
std::string game_sees(GameId game, const ImageViewRGB32& frame);

//  The game's readers see a screen on which A cannot say yes to anything that
//  matters: the player walks around, picks a move, looks at the map. False: it
//  can, or nobody knows.
bool game_asks_nothing(GameId game, const ImageViewRGB32& frame);
//  They see the main menu. (Not said in game_sees() where the reader also
//  answers on other lists.)
bool game_shows_main_menu(GameId game, const ImageViewRGB32& frame);

//  {"the X menu", "a dialog box"} -> "the X menu and a dialog box".
std::string seen_words(const std::vector<std::string>& found);


//  Pokemon Legends Z-A: what its readers found in one picture.
struct LegendsZaFindings{
    //  The main menu (Boxes, Satchel, Pokedex... on the left).
    bool main_menu = false;
    //  The white dialog box at the bottom: somebody speaks, or the game says
    //  something.
    bool white_dialog = false;
    //  The transparent dialog box of a battle: a trainer speaks before or
    //  after it.
    bool battle_dialog = false;
    //  The blue message box: an item is received, or a notice.
    bool blue_dialog = false;
};
LegendsZaFindings legends_za_findings(const ImageViewRGB32& frame);
//  In the words of game_sees(): empty when nothing was found.
std::string legends_za_words(const LegendsZaFindings& findings);


}
}
}
#endif
