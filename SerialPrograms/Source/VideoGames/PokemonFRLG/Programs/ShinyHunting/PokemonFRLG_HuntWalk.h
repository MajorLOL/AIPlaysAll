/*  Hunt Walk
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Short walks for a shiny hunt, a tile at a time. Before each step the
 *  picture tells on which tile the player stands (AutoStoryPlace), so a press
 *  that the game missed, or a step too many, never adds up. A piece of the map
 *  is drawn in letters, and the way over it is worked out from there.
 *
 *  A step or a turn ends when the screen stands still again, or when a battle
 *  or a text comes up. What to do then is for the hunt: a battle always goes
 *  through handle_encounter(), so that no shiny is passed by.
 *
 *  The maps are drawn from pret's pokefirered. The first half of this file has
 *  no console in it, so that a test can play it.
 *
 */

#ifndef PokemonAutomation_PokemonFRLG_HuntWalk_H
#define PokemonAutomation_PokemonFRLG_HuntWalk_H

#include <atomic>
#include <functional>
#include <optional>
#include <set>
#include <string>
#include <vector>
#include "Common/Cpp/Time.h"
#include "NintendoSwitch/Controllers/NintendoSwitch_ControllerButtons.h"

namespace PokemonAutomation{

template <typename Type> class ControllerContext;

namespace NintendoSwitch{

class ConsoleHandle;
class ProController;
using ProControllerContext = ControllerContext<ProController>;

namespace PokemonFRLG{

class WildHunt;


//  A tile, counted from the top left corner of its map.
struct HuntTile{
    int x = 0;
    int y = 0;

    bool operator==(const HuntTile& tile) const{ return x == tile.x && y == tile.y; }
    bool operator<(const HuntTile& tile) const{ return y != tile.y ? y < tile.y : x < tile.x; }
    HuntTile next(DpadPosition direction) const;
    std::string words() const{ return "(" + std::to_string(x) + ", " + std::to_string(y) + ")"; }
};

const char* hunt_direction_name(DpadPosition direction);
DpadPosition hunt_opposite(DpadPosition direction);


//  A piece of a map.
struct HuntMap{
    std::string map;                    //  Its name in PokemonFRLG_AutoStoryMapsData.h.
    //  The tile of the first letter, and the rows below each other:
    //  '.' floor, 'E' the exit (one), 'o' a rock, '#' anything else.
    int left = 0;
    int top = 0;
    std::vector<std::string> rows;
    //  How the exit works. DPAD_NONE: stepping onto it (a ladder, a cave's
    //  door). Else: pressing this way while standing on it.
    DpadPosition push = DPAD_NONE;

    //  '#' outside of the piece.
    char at(HuntTile tile) const;
    bool free(HuntTile tile) const;     //  Floor or the exit.
    HuntTile exit() const;
    std::set<HuntTile> rocks() const;
    HuntTile middle() const;
};

//  The shortest way from "from" to the first tile that "there" wants, without
//  the tiles in "blocked". No value: there is none. Empty: "from" is one.
std::optional<std::vector<DpadPosition>> hunt_path(
    const HuntMap& map, HuntTile from, const std::set<HuntTile>& blocked,
    const std::function<bool(HuntTile tile)>& there
);


//  What came of a move.
enum class HuntMove{
    DONE,       //  The screen stands still again (or the time is over).
    BATTLE,     //  The screen turned black.
    TEXT,       //  A text box.
};

//  The buttons, and then a look until the screen stands still.
HuntMove hunt_watch(
    ConsoleHandle& console, ProControllerContext& context,
    std::function<void(ProControllerContext& context)> buttons
);
//  One step from a standstill, whichever way the player faces.
HuntMove hunt_step(ConsoleHandle& console, ProControllerContext& context, DpadPosition direction);
//  Turns that way without a step. (If the player faces that way already, this
//  is a step, unless something is in the way.)
HuntMove hunt_turn(ConsoleHandle& console, ProControllerContext& context, DpadPosition direction);

//  On which tile the player stands, from the picture alone, "reach" tiles
//  around the expected one. No value: the picture does not tell.
std::optional<HuntTile> hunt_look(
    ConsoleHandle& console, ProControllerContext& context,
    const std::string& map, HuntTile expected, int reach = 4, int tries = 5
);


//  What came of a battle, or of what looked like the start of one.
enum class HuntBattle{
    NONE,       //  There is no battle: the player stands on the map.
    OVER,       //  Not shiny (or not one to stop for), and run from.
    SHINY,      //  The shiny to stop for is on the screen.
};

//  The counters of the program.
struct HuntCounters{
    std::atomic<uint64_t>& encounters;
    std::atomic<uint64_t>& shinies;
    std::atomic<uint64_t>& errors;
};

//  A battle starts (the screen turned black): look, count, and run from what is
//  not shiny.
HuntBattle hunt_battle(
    ConsoleHandle& console, ProControllerContext& context, WildHunt& hunt, const HuntCounters& counters
);

//  The second half of that: whether it is shiny is known.
HuntBattle hunt_count_and_run(
    ConsoleHandle& console, ProControllerContext& context, WildHunt& hunt, const HuntCounters& counters, bool shiny
);

//  hunt_look() did not find the player: a battle whose start was not seen, or a
//  text (closed with B)? A battle that is already at its menu, where the shiny
//  sound is over and the colors do not tell, stops the program and is left as
//  it is.
HuntBattle hunt_unclear(
    ConsoleHandle& console, ProControllerContext& context, WildHunt& hunt, const HuntCounters& counters
);



}
}
}
#endif
