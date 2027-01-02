/*  PokemonSwSh AutoStory: onto the Rotom Bike
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <format>
#include <optional>
#include <vector>
#include "PokemonSwSh_AutoStoryBike.h"
#include "PokemonSwSh_AutoStoryMenus.h"
#include "PokemonSwSh_AutoStoryWalks.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{

using namespace std::chrono_literals;


namespace{


//  Back is shorter than there, so that also the bike stays on ground that the
//  player has just come over.
constexpr Milliseconds THERE = 1800ms;
constexpr Milliseconds BACK = 1100ms;
//  The start of a stretch, in which the player still gets up to speed.
constexpr double GETS_UP_TO_SPEED_MS = 500;
constexpr size_t MIN_LOOKS = 4;
//  As the WalkMonitor has it: a fainter picture says nothing, and a slower
//  player stands against something.
constexpr double MIN_RESPONSE = 0.25;
constexpr double MIN_SPEED = 0.02;
//  How much faster the bike has to be to tell.
constexpr double FASTER = 1.2;


struct Stretch{
    //  Parts of the screen per second. None: the player did not get away, or the
    //  ground could not be followed.
    std::optional<double> speed = std::nullopt;
    //  A battle, a text or a fade came between.
    bool stopped = false;
};

Stretch go(SwShStoryBackend& backend, double degrees, Milliseconds duration){
    std::optional<double> first;
    std::vector<double> speeds;
    Stretch ret;
    backend.hold_stick(degrees, duration, [&](const StoryWalkFrame& frame){
        if (!first){
            first = frame.at_ms;
        }
        if (frame.left_overworld){
            ret.stopped = true;
            return true;
        }
        if (frame.at_ms - *first >= GETS_UP_TO_SPEED_MS && frame.motion && frame.motion->response >= MIN_RESPONSE){
            speeds.push_back(frame.motion->speed);
        }
        return false;
    });
    backend.wait(300ms);
    if (ret.stopped || speeds.size() < MIN_LOOKS){
        return ret;
    }
    const auto middle = speeds.begin() + (std::ptrdiff_t)(speeds.size() / 2);
    std::nth_element(speeds.begin(), middle, speeds.end());
    if (*middle >= MIN_SPEED){
        ret.speed = *middle;
    }
    return ret;
}

StoryResult back_to_player(SwShStoryBackend& backend){
    return confirm_story_control(backend)
        ? mash_story(backend, StoryMash{.flee = true})
        : StoryResult();
}

}   //  namespace


StoryResult get_on_story_bike(SwShStoryBackend& backend, double degrees){
    //  There can be a wall on any side.
    constexpr double TURNS[] = {0, 180, 90, 270, 0, 180};
    for (const double turn : TURNS){
        const double there = std::fmod(degrees + turn, 360);
        const double back = std::fmod(there + 180, 360);
        if (StoryResult failure = back_to_player(backend)){
            return failure;
        }
        const Stretch before = go(backend, there, THERE);
        if (!before.speed){
            backend.log_detail(std::format("Bike: nothing to see of the ground at {:.0f} degrees.", there));
            continue;
        }

        if (StoryResult failure = toggle_story_bike(backend)){
            return failure;
        }
        const Stretch after = go(backend, back, BACK);
        if (StoryResult failure = back_to_player(backend)){
            return failure;
        }
        const double faster = after.speed ? *after.speed / *before.speed : 1;
        backend.log_detail(std::format(
            "Bike: the ground went at {:.2f} before + and at {:.2f} after it.", *before.speed, after.speed.value_or(0)
        ));
        if (faster >= FASTER){
            backend.log("Bike: on it.");
            return std::nullopt;
        }
        //  Slower: + got them off. And when it cannot be told, the next try
        //  starts as this one did.
        if (StoryResult failure = toggle_story_bike(backend)){
            return failure;
        }
        if (faster <= 1 / FASTER){
            backend.log("Bike: the player was on it already.");
            return std::nullopt;
        }
    }
    const bool press = backend.bike_guesses++ % 2 == 0;
    backend.log(std::format(
        "Bike: the ground does not say whether the player is on it. Guessing: {}.", press ? "not yet" : "already"
    ));
    if (StoryResult failure = back_to_player(backend)){
        return failure;
    }
    return press ? toggle_story_bike(backend) : std::nullopt;
}



}
}
}
