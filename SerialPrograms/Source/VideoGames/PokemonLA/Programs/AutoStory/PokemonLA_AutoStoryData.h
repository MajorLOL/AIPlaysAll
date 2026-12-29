/*  Pokemon Legends: Arceus - AutoStory, what the story is
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The 18 missions up to the credits, in segments that end with a save, like
 *  the scripts of the FireRed/LeafGreen AutoStory. Those have a route for each
 *  step, made from the map data of the decompiled game. There is no such thing
 *  for this game, so a step here says what to do and where on the map that is;
 *  the route is made while playing, from the map that the game draws
 *  (PokemonLA_RegionMapReader).
 *
 *  Every step also says what the game itself calls it, as far as that is known:
 *  the map shows the mission and what to do for it, so the program can find its
 *  place in the story again.
 *
 */

#ifndef PokemonAutomation_PokemonLA_AutoStoryData_H
#define PokemonAutomation_PokemonLA_AutoStoryData_H

#include <stddef.h>
#include <string>
#include <string_view>
#include <vector>
#include "VideoGames/PokemonLA/Inference/Map/PokemonLA_RegionMapReader.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLA{
namespace AutoStoryData{


enum class Area{
    VILLAGE,
    FIELDLANDS,
    MIRELANDS,
    COASTLANDS,
    HIGHLANDS,
    ICELANDS,
    //  Not on the map of a region: caves, the temple, the Ancient Retreat.
    ELSEWHERE,
};
const char* area_name(Area area);

struct Place{
    const char* id;
    const char* name;
    Area area;
    //  On the map of the region (see MapPoint).
    MapPoint at;
    //  There is a fast travel point (a camp, a settlement, an arena): the slug
    //  of it in TravelLocations. nullptr: none.
    const char* travel;
};
const std::vector<Place>& all_places();
//  Throws for one that is not there.
const Place& place_of(std::string_view id);


enum class StepType{
    //  To the mark of the mission, and through what is said and fought there,
    //  until the game says something else is next. "number": how many times that
    //  is, at the most.
    FOLLOW,
    //  "text": the starter is chosen.
    STARTER,
    //  "text": the Pokemon, "number": how many. Empty: any.
    CATCH,
    //  Catches and battles until the first Pokemon of the team has the level.
    TRAIN,
    //  Research for Professor Laventon until the Survey Corps gives this many
    //  stars.
    RANK,
    //  Has at least this many balls to throw.
    BALLS,
    //  To a place, by the map.
    TRAVEL,
    WALK,
    //  In the tent of the camp: heals the team. "text": until which time.
    REST,
    SAVE,
    //  A battle with a noble: balms, and dodging. "text": who.
    NOBLE,
    //  Something that is only once in the story. "text": what.
    SPECIAL,
};

struct Step{
    StepType type;
    const char* label;
    //  Of all_places(). "": where the player is.
    const char* place;
    const char* text;
    int number;
    //  Words of what the game says is next, when this step is: "catch+starly",
    //  more of them with a "|" between, and "!cyllene" for a word that is not
    //  there. "": not known.
    const char* when;
};

struct Segment{
    const char* id;
    const char* title;
    //  The number of the mission, as the map shows it, from 1.
    int mission;
    std::vector<Step> steps;
};

struct Mission{
    int number;
    const char* title;
};
const std::vector<Mission>& all_missions();
const std::vector<Segment>& all_segments();


//  "read": what the screen says. Every word of one of the choices is in it, also
//  with a letter or two read wrong.
bool says_words(const std::string& read, const char* when);

//  The number of the mission with this title. 0: none of the story's (a request,
//  or nothing that can be read).
int mission_of(const std::string& title);

//  The first segment of a mission.
size_t segment_of_mission(int mission);

//  What the words of the game say about where the story is, looking from a place
//  in it. "sure": the mission or the step was found.
struct Position{
    size_t segment = 0;
    size_t step = 0;
    bool sure = false;
};
Position find_position(const Position& from, const std::string& title, const std::string& objective);


}
}
}
}
#endif
