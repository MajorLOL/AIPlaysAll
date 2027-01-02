/*  AIPlaysAll Auto Story of the DS games: ways over a map
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  A path of the story file, cut into single presses ("legs"), and a search for
 *  a way over the map that the game has loaded: for a player whom a scene, a
 *  trainer or a person in the way has brought beside his path. It presses
 *  nothing itself: DsStory_Runner does. Qt-free.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_DsStory_Walker_H
#define PokemonAutomation_AIPlaysAll_DsStory_Walker_H

#include <stddef.h>
#include <stdint.h>
#include <functional>
#include <optional>
#include <set>
#include <tuple>
#include <utility>
#include <vector>
#include "DsStory_Memory.h"
#include "DsStory_StoryFile.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace DsStory{


//
//  Legs
//

//  One thing that the player does, and what comes of it.
struct Leg{
    enum class Kind : uint8_t{
        STEP,
        JUMP,
        SLIDE,
        PUSH,
        PRESS_A,
        WARP,
        HOP,                //  the two of the Distortion World, one press each
        CASCADE,
        BICYCLE,
    };
    Kind kind = Kind::STEP;
    Facing direction = Facing::UP;
    WorldSide side = WorldSide::FLOOR;  //  that the player's feet are on before it
    StorySpot from;
    StorySpot to;                       //  right after the press
    StorySpot after;                    //  after all that comes of it
    PathEntry what;                     //  PRESS_A, WARP, BICYCLE, SLIDE: the entry of the story file
    std::vector<PathEntry> events;      //  what comes of it
    size_t entry = 0;                   //  where "what" stands in its path

    //  Nothing comes of it that has to be waited for.
    bool quiet = true;
    //  Something has to come of it: a script, a battle, another place.
    bool must = false;
    //  Can't be left out by a shorter way.
    bool gate = false;

    bool walks() const{ return kind == Kind::STEP || kind == Kind::JUMP; }
    bool moves_on() const{ return !(after == to); }
};
std::vector<Leg> legs_of(const StoryPath& path, const StorySpot& from, WorldSide side = WorldSide::FLOOR, size_t first_entry = 0);


//
//  Tiles
//

namespace TileKind{
    bool is_grass(uint8_t behaviour);
    bool has_encounters(uint8_t behaviour);
    bool is_water(uint8_t behaviour);
    bool is_counter(uint8_t behaviour);
    //  Of the bicycle: mud that only a fast one gets up.
    bool is_slope(uint8_t behaviour);
    //  Above something else. The start of it isn't one.
    bool is_bridge(uint8_t behaviour);
    //  The player can't come from this tile, or to it, that way.
    bool blocks(uint8_t behaviour, Facing direction);
    //  How far a jump over this tile goes that way. 0: no ledge.
    int jump_length(uint8_t behaviour, Facing direction);
    bool is_ice(uint8_t behaviour);
    //  Leads to another map, or moves the player about.
    bool is_moving(uint8_t behaviour);
}
Facing opposite(Facing direction);
//  One tile on.
Place next_to(const Place& place, Facing direction, int tiles = 1);


//
//  Search
//

struct WayGoal{
    int x = 0;
    int z = 0;
    //  How long the way is from there on, in tiles.
    int rest = 0;
    size_t index = 0;           //  for whoever asked
};
struct WaySearch{
    Place from;
    double height = 0;
    bool surfing = false;
    std::vector<WayGoal> goals;
    //  Tiles that must not be stepped on, unless they are a goal: where scenes
    //  start and warps are.
    std::set<std::pair<int, int>> avoid;
    //  Where the floor isn't what it looks like: the tiles that the story walks
    //  on. Any other costs more. Empty: everywhere else.
    std::set<std::pair<int, int>> known;
    //  Presses that did nothing: x, z, direction.
    std::set<std::tuple<int, int, Facing>> no_use;
    //  Trainers who are beaten already look for nobody.
    std::function<bool(uint16_t trainer)> beaten;
    bool through_people = false;    //  as if nobody stood there
};
struct Way{
    std::vector<Leg> legs;
    size_t goal = 0;            //  the index of the one that it leads to
};
//  The shortest way with the rest of it counted, over what is loaded. Nothing:
//  there is none.
std::optional<Way> find_way(const GameMemory& memory, const WaySearch& search);

//  The way to the tile next to a goal that is further away than the map is
//  loaded, or behind something: as near as it gets. Nothing: he is there.
std::optional<Way> find_way_towards(const GameMemory& memory, const WaySearch& search);


}
}
}
#endif
