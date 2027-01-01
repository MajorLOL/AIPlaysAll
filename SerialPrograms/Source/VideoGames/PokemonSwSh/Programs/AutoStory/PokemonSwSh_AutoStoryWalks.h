/*  PokemonSwSh AutoStory: walks
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  A walk is a list of directions, each held for a time, from a place that is
 *  always the same (the end of a scene, a door). It watches the ground move:
 *  a player who stands still steps around what is in the way, and a wild
 *  battle on the way is cleared.
 *
 *  Ported from GamePilot (https://github.com/dayfine/GamePilot, MIT,
 *  Copyright (c) 2026 dayfine), with its timings.
 *
 */

#ifndef PokemonAutomation_PokemonSwSh_AutoStoryWalks_H
#define PokemonAutomation_PokemonSwSh_AutoStoryWalks_H

#include <string>
#include <vector>
#include "PokemonSwSh_AutoStoryBackend.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{


enum class StoryWalkEnd{
    //  All of it has been walked.
    DONE,
    //  The player stands against something.
    WALL,
    //  What takes over from the player.
    DIALOG,
    FADE_BLACK,
    FADE_WHITE,
    //  The banner of the walk's area shows.
    AREA,
};

struct StoryWalkLeg{
    //  Clockwise from up on the screen.
    double degrees = 0;
    Milliseconds duration = Milliseconds(0);

    bool operator==(const StoryWalkLeg&) const = default;
};

struct StoryWalk{
    std::vector<StoryWalkLeg> legs = {};
    StoryWalkEnd end = StoryWalkEnd::DONE;
    //  Whether standing still is seen as standing against something.
    bool stall_check = true;
    //  Battles, trainers and texts on the way are cleared, and the walk goes
    //  on. Otherwise they fail it.
    bool clear_battles = false;
    //  The Wild Area and other places where the camera turns along with the
    //  player. A battle there leaves the camera behind the player, so it is
    //  turned back before the walk goes on.
    bool free_camera = false;
    //  A leg is over when its time is up, also when the player stood against
    //  something for a part of it. Else a walk that no end confirms fails there.
    bool by_clock = false;
    //  Before the walk starts.
    Milliseconds wait_first = Milliseconds(0);
    //  How far into the last leg its end can be. A text before that is part of
    //  the scenery, and a wall is something to walk around.
    Milliseconds earliest_end = Milliseconds(0);
    //  The English name of the area that the walk leads into (or through), one
    //  of the known ones of PokemonSwSh_AutoStoryAreaBanner.h. "": any.
    std::string area = {};
};

StoryResult walk_story(SwShStoryBackend& backend, StoryWalk walk);

//  Turns a free camera, to the right if "degrees" is more than 0. A battle that
//  starts meanwhile is cleared, and the camera turned again.
StoryResult turn_story_camera(SwShStoryBackend& backend, double degrees);

//  On or off the Rotom Bike.
StoryResult toggle_story_bike(SwShStoryBackend& backend);



}
}
}
#endif
