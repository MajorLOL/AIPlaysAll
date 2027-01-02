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
 *  So a search needs a door, and two places come out best of all the grass and
 *  doors on these routes:
 *   -  Route 118, with the house of the Berry Master on Route 123. Out of the
 *      house it is on any route, and then the border of Route 118 brings it
 *      there: from five routes beside it, more than any other route has. It is
 *      there 1 time in 11. The idea is from pokebot-gen3; the numbers, walks and
 *      code are our own. The grass is on the far side of the water, so this
 *      needs Surf, from Mauville City.
 *   -  Route 110, with the southern gate of the Seaside Cycling Road, 8 tiles
 *      from the grass and 40 from where the player lands after flying to
 *      Slateport City. It is there 1 time in 20. No Surf.
 *
 *  Turning in place in the grass (a wild Pokemon at 1 turn in 9, and then 1 in 4
 *  it is the roaming one if it is there) finds it 7 times in 10 within 8
 *  seconds. In a simulation of these rules, with the Repels and with the times
 *  that the walks take against a made-up Emerald, a search takes about 28 visits
 *  and 9 minutes on Route 110, and 13 visits and 8 minutes on Route 118. A lead
 *  with ILLUMINATE (or, in Emerald only, ARENA TRAP) makes it about 7 minutes on
 *  both.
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

enum Map{ BOYS_HOUSE, GIRLS_HOUSE, LAB, SLATEPORT, ROUTE_110, MAUVILLE, ROUTE_118, ROUTE_123 };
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
    //  Up to the water, and then from the first tile of water.
    MAUVILLE_TO_SHORE,
    SHORE_TO_GRASS,
    //  To the door of the Berry Master's house and back.
    GRASS_TO_HOUSE,
    HOUSE_TO_GRASS,
};
const PokemonFRLG::StoryScript& script();
//  How many steps the walk takes.
int steps(Leg leg);

}


//  "What color did they say it was?" with RED and BLUE beside it. The row that
//  the cursor is on: 0 (RED, Latias) or 1 (BLUE, Latios). -1: not on the screen,
//  or no cursor.
int tv_question_cursor(const ImageViewRGB32& frame);


//  From "Wild LATIAS appeared!".
//  TRAINER: "... would like to battle!"
enum class RoamerWild{ UNREAD, ROAMER, OTHER, TRAINER };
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
