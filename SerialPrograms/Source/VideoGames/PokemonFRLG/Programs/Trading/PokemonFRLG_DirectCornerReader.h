/*  Pokemon FRLG Direct Corner Reader
 *
 *  AIPlaysAll's own (experimental: not tested on a console yet).
 *
 *  What the screen shows while the lady of the DIRECT CORNER is talked to:
 *  her text box, the menu of the rooms, JOIN GROUP / BECOME LEADER and
 *  YES / NO. Only the boxes and the arrow in them are looked at, no text,
 *  so it is the same in every language of the game.
 *
 */

#ifndef PokemonAutomation_PokemonFRLG_DirectCornerReader_H
#define PokemonAutomation_PokemonFRLG_DirectCornerReader_H

#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "PokemonFRLG_TradePlan.h"

namespace PokemonAutomation{

class ImageViewRGB32;

namespace NintendoSwitch{
namespace PokemonFRLG{


//  The rows of JOIN GROUP / BECOME LEADER / EXIT.
const int CORNER_JOIN_GROUP = 0;
const int CORNER_BECOME_LEADER = 1;

TradePlan::CornerLook read_corner_look(const ImageViewRGB32& screen);

//  The row the arrow is at in JOIN GROUP / BECOME LEADER / EXIT, -1 if that
//  menu is not there. Its place depends on how wide the language's words are:
//  every place is tried.
int read_corner_role_row(const ImageViewRGB32& screen);

//  A fade: the whole picture of the game is black (or white).
bool read_corner_fade(const ImageViewRGB32& screen);


void add_tests_DirectCornerReader(UnitTestDatabase& database);


}
}
}
#endif
