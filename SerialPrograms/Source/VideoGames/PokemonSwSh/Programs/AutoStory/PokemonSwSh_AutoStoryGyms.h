/*  PokemonSwSh AutoStory: Gyms
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Ported from GamePilot (https://github.com/dayfine/GamePilot, MIT,
 *  Copyright (c) 2026 dayfine), with its timings.
 *
 */

#ifndef PokemonAutomation_PokemonSwSh_AutoStoryGyms_H
#define PokemonAutomation_PokemonSwSh_AutoStoryGyms_H

#include <functional>
#include <optional>
#include <vector>
#include "PokemonSwSh_AutoStoryBackend.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{


//
//  Hulbury: the switches that turn the water off
//

//  The player stands in front of the switch, give or take a step.
struct StorySwitch{
    //  Where the next tries stand: a step to that side, one to the other side,
    //  two steps, and so on.
    double heading = 0;
    Milliseconds step = Milliseconds(0);
    size_t tries = 1;
};
StoryResult press_story_switch(SwShStoryBackend& backend, const StorySwitch& target);

//  The door at the end, which opens slowly.
StoryResult open_story_door(SwShStoryBackend& backend);


//
//  Stow-on-Side: the cups that are steered by turning the stick around
//

struct StorySpin{
    bool clockwise = true;
    //  Full turns of the stick.
    size_t rounds = 1;
};
StoryResult spin_story_cup(SwShStoryBackend& backend, const StorySpin& spin, Milliseconds settle);

//  Until the cup is at the exit and the player can walk.
struct StoryCupRide{
    //  Over and over.
    std::vector<StorySpin> pattern = {};
    //  While the cup is in the right lane.
    std::optional<StorySpin> right_lane = std::nullopt;
    Milliseconds settle = Milliseconds(300);
    Milliseconds timeout = std::chrono::minutes(2);
};
StoryResult ride_story_cup(
    SwShStoryBackend& backend, const StoryCupRide& ride, const std::function<bool()>& in_right_lane
);
bool cup_in_right_lane(const ImageViewRGB32& frame);


//  From the tunnel onto the pitch and through the battle, until the player can
//  walk again. A failure when the battle was lost, or when nothing says that it was
//  won: the save after this step is only good with the badge.
StoryResult confirm_story_victory(SwShStoryBackend& backend, const StoryGoal& goal_before, const char* what);
StoryResult beat_gym_leader(SwShStoryBackend& backend, Milliseconds timeout);



}
}
}
#endif
