/*  AIPlaysAll AI Plays: what the program does for the AI in Scarlet and Violet
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  In FireRed and LeafGreen the AI has tools that fight a battle, walk to a
 *  place, heal, read a dialog on. Here it had nothing but the buttons, while
 *  Pokemon Automation's programs for Scarlet and Violet do all of that by the
 *  picture. This makes tools of those routines, and tells the AI how the game
 *  goes: the menus, battles, healing, and the order of the story.
 *
 *  There is no memory to read on a console, so there is no map and no tool that
 *  finds a way: "go_to_marker" walks straight at the destination that was set
 *  on the map.
 *
 *  Experimental: the routines are used by other programs on a console, but the
 *  AI's use of them was only tried with made-up screens.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_ClaudePlays_ScarletViolet_H
#define PokemonAutomation_AIPlaysAll_ClaudePlays_ScarletViolet_H

#include <stdint.h>
#include <memory>
#include <string>
#include <vector>
#include "ClaudePlays_Expert.h"

namespace PokemonAutomation{

class UnitTestDatabase;

namespace AIPlaysAll{
namespace ClaudePlays{


std::unique_ptr<GameExpert> make_scarlet_violet_expert();


namespace ScarletViolet{

//  The eight directions of "walk", clockwise from the north. -1: none of them.
int direction_index(const std::string& name);

//  Where the N of the minimap is when the camera looks into a direction (0:
//  north, 90: east), in radians clockwise from the top. Looking east, the
//  north is on the left.
double north_on_minimap(double heading_degrees);

//  How far two such directions are apart, the short way around.
double turned_away(double radians, double from);

//  The balls of "catch_pokemon": all but the Master Ball, of which there is
//  only one.
const std::vector<std::string>& balls();

//  "1. ...", "2. ...": the texts that "next_text" went past.
std::string numbered(const std::vector<std::string>& texts);

}


void add_tests_ScarletViolet(UnitTestDatabase& database);


}
}
}
#endif
