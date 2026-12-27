/*  Roamer Logic
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  What the hunt for the roaming Latias or Latios knows, apart from the
 *  buttons: the walks, the question on the TV, the names, and the place in the
 *  game's memory.
 *
 *  Where it roams (pret/pokeemerald and pret/pokeruby, src/roamer.c, the same
 *  in all three games): on one of 20 routes (110, 111, 117 to 134). When the
 *  player goes through a door, flies or loads the game, it goes to any other of
 *  the 20. When the player walks over the border of a map it goes to a route
 *  beside its own, but never to the map where the player was two maps ago: so
 *  walking to and fro between two maps never meets it.
 *
 *  So the search uses a door that is next to grass on such a route: the
 *  southern gate of the Seaside Cycling Road on Route 110, 8 tiles from the
 *  grass, 40 from where the player lands after flying to Slateport City. Each
 *  time in and out it is on the route 1 time in 20.
 *
 *  Turning in place in that grass (a wild Pokemon at 1 turn in 9, and then 1 in
 *  4 it is the roaming one if it is there) finds it 7 times in 10 within 8
 *  seconds. In a simulation of these rules the search takes 28 visits and 8
 *  minutes on average, 6 minutes with ILLUMINATE (or, in Emerald only, ARENA
 *  TRAP) in front.
 *
 *  Experimental: tested with made-up pictures and data, not on a console yet.
 *
 */

#ifndef PokemonAutomation_PokemonRSE_RoamerLogic_H
#define PokemonAutomation_PokemonRSE_RoamerLogic_H

#include <optional>
#include <string>
#include "AIPlaysAll/AIPlaysAll_FrlgMemory.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryScript.h"

namespace PokemonAutomation{
    class ImageViewRGB32;
    class Logger;
    class UnitTestDatabase;
namespace NintendoSwitch{
    class ProController;
namespace PokemonRSE{


namespace RoamerRoute{

enum Map{ BOYS_HOUSE, GIRLS_HOUSE, LAB, SLATEPORT, ROUTE_110 };
enum Leg{
    //  Out of the house after the scene in Emerald: Mom stands beside the player.
    LEAVE_BOYS_HOUSE,
    LEAVE_GIRLS_HOUSE,
    //  The same from the TV in Ruby and Sapphire.
    LEAVE_BOYS_HOUSE_RS,
    LEAVE_GIRLS_HOUSE_RS,
    LEAVE_LAB,
    SLATEPORT_TO_GRASS,
    GRASS_TO_GATE,
    GATE_TO_GRASS,
};
const PokemonFRLG::StoryScript& script();

}


//  "What color did they say it was?" with RED and BLUE beside it. The row that
//  the cursor is on: 0 (RED, Latias) or 1 (BLUE, Latios). -1: not on the screen,
//  or no cursor.
int tv_question_cursor(const ImageViewRGB32& frame);


//  From "Wild LATIAS appeared!".
enum class RoamerWild{ UNREAD, ROAMER, OTHER };
RoamerWild read_roamer_wild(const std::string& text);


//  The one that roams now, from the memory of the game: PID and IVs are chosen
//  when it starts to roam, and stay. Only these and "species", "national",
//  "level" and "ot_id" (the player's) are set. Nothing: none roams, or a game
//  not known here (Japanese ones, Ruby and Sapphire in other languages than
//  English). Throws what "read" throws.
std::optional<AIPlaysAll::FrlgMemory::PartyMon> read_roamer(const AIPlaysAll::FrlgMemory::ReadMemory& read);
//  The same for a program: nothing on a console.
std::optional<AIPlaysAll::FrlgMemory::PartyMon> read_roamer(Logger& logger, ProController& controller);


void add_tests_RoamerReset(UnitTestDatabase& database);


}
}
}
#endif
