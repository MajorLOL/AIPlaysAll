/*  PokemonSwSh AutoStory: wild Pokemon to catch, beat or lose to
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Ported from GamePilot (https://github.com/dayfine/GamePilot, MIT,
 *  Copyright (c) 2026 dayfine), with its timings.
 *
 */

#ifndef PokemonAutomation_PokemonSwSh_AutoStoryWild_H
#define PokemonAutomation_PokemonSwSh_AutoStoryWild_H

#include <functional>
#include <optional>
#include <vector>
#include "PokemonSwSh_AutoStoryBackend.h"
#include "PokemonSwSh_AutoStoryWalks.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{


//  From the start of a wild battle until the player can walk again, with the
//  Pokemon caught.
StoryResult catch_story_pokemon(SwShStoryBackend& backend);

//  Walks around in grass until a wild battle starts.
struct StoryGrass{
    //  Into the grass.
    StoryWalkLeg enter = {};
    //  The directions to go on in, one second each, over and over.
    std::vector<double> sweep = {0, 180};
    size_t battles = 1;
    //  Of the sweep, for each battle.
    size_t max_legs = 10;
    //  Balls first, and only then fight.
    bool catch_them = false;
};
//  Where the player is from the place that "enter" leads to, in milliseconds of
//  walking.
struct StoryGrassPlace{
    double east = 0;
    double north = 0;
    //  "enter" is done.
    bool entered = false;
};
//  With "place" each leg is the one that leads nearest to that place, so that the
//  player stays in the grass over many battles, also from call to call. Without it
//  each battle starts with the first direction of the sweep.
StoryResult battle_in_grass(SwShStoryBackend& backend, const StoryGrass& grass, StoryGrassPlace* place = nullptr);


//  Where the Onix of the Wild Area is, as part of the width of the frame to the
//  right of its middle (negative: to the left). None: it is not in view.
std::optional<double> find_story_onix(const ImageViewRGB32& frame);

//  Turns the camera to it and walks at it, until its battle menu shows.
StoryResult walk_at_onix(
    SwShStoryBackend& backend, const std::function<std::optional<double>()>& onix_offset
);



}
}
}
#endif
