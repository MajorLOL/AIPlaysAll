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
};

struct StoryWalkLeg{
    //  Clockwise from up.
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
};

StoryResult walk_story(SwShStoryBackend& backend, StoryWalk walk);



}
}
}
#endif
