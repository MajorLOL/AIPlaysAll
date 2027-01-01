/*  PokemonSwSh AutoStory: walks without a route
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  A place that nobody has a route for: the plan only gives the way in words, as
 *  a guide does ("north to the dead end, then west"). The program finds the way
 *  itself, remembers where it stood against something, and keeps what it learned
 *  for the next try.
 *
 */

#ifndef PokemonAutomation_PokemonSwSh_AutoStoryExplore_H
#define PokemonAutomation_PokemonSwSh_AutoStoryExplore_H

#include <stddef.h>
#include <functional>
#include <optional>
#include <string>
#include <vector>
#include "Common/Cpp/Json/JsonArray.h"
#include "Common/Cpp/Json/JsonObject.h"
#include "PokemonSwSh_AutoStoryBackend.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{


//  A piece of the way, as a guide tells it.
struct StoryHint{
    enum class Until{
        //  About "time" further.
        TIME,
        //  Until something is in the way there, also a little to the left and
        //  the right of it.
        WALL,
        //  To a ladder, and up or down it.
        LADDER,
    };
    //  Clockwise from up on the screen.
    double degrees = 0;
    Until until = Until::TIME;
    //  In walking (or riding, on the bike) with the stick held. A guess: nobody
    //  measured it. 0 for WALL and LADDER: not known at all.
    Milliseconds time = Milliseconds(0);
    //  Where it led to is where a player who falls through the floor comes back
    //  to, from here on.
    bool platform = false;
};

struct StoryExplore{
    enum class End{
        //  A text or a scene that starts by itself and is no battle.
        SCENE,
        //  A battle with a trainer, after the battle.
        BATTLE,
        //  A door, or the edge of an area.
        FADE_BLACK,
        FADE_WHITE,
        //  The banner of the area "area" shows.
        AREA,
        //  All hints were followed.
        HINTS,
    };

    //  What is learned is kept under this name.
    std::string id = {};
    std::vector<StoryHint> hints = {};
    End end = End::SCENE;
    //  As many scenes or battles as this. All of them are cleared, so the player
    //  can walk again at the end.
    size_t count = 1;
    //  The English name on the banner.
    std::string area = {};
    //  The camera turns along with the player (only the Wild Area).
    bool free_camera = false;
    //  Run from wild battles first. Trainers cannot be run from.
    bool flee = true;
    //  The floor has holes that cannot be seen: a fade is a fall, not an end.
    bool holes = false;
    //  Who stands in the way is the one to talk to: that text counts as a scene
    //  too, and gets A, which says yes. Else it is left with B.
    bool talk = false;
    //  Who talks on the way back, against the first hint, asks whether the player
    //  wants to leave: B, which says no. Else only right at the start.
    bool no_going_back = false;
    //  Not from the plan. Asked after each text, battle and door: whether the
    //  player came to where the search was meant to lead. Then it is over.
    std::function<bool()> arrived = {};
    //  Of searching. Texts and battles are not a part of it, up to three times as
    //  much.
    Milliseconds limit = std::chrono::minutes(10);
};

//  The hints of a search. Throws ParseException if they are wrong.
std::vector<StoryHint> read_story_hints(const JsonArray& hints);
//  The args of a step "explore". Throws ParseException if they are wrong.
StoryExplore read_story_explore(const JsonObject& args);

//  Finds the way: the way that worked the last time first, then the hints, and
//  then all around the place where they ended. "way_not_found" tells how far it
//  came. What it learned is kept in both cases, so the next try starts with it.
StoryResult explore_story(SwShStoryBackend& backend, const StoryExplore& explore);

//  The door that the last search of this checkpoint ended at led somewhere else: a
//  step after it says so. The next search goes on past it, and when that one finds no
//  other door, this one counts again. When none of the ladders of a search was right,
//  the ladder before it gets the blame. Returns whether that is new.
bool remember_wrong_story_door(SwShStoryBackend& backend);



}
}
}
#endif
