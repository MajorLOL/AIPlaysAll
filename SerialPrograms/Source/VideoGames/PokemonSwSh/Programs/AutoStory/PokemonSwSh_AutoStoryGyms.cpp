/*  PokemonSwSh AutoStory: Gyms
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <cmath>
#include <format>
#include "PokemonSwSh_AutoStoryGyms.h"
#include "PokemonSwSh_AutoStoryImage.h"
#include "PokemonSwSh_AutoStoryMenus.h"
#include "PokemonSwSh_AutoStoryWalks.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{

using namespace std::chrono_literals;
using namespace StoryImage;
using Pokemon::StoryFailure;
using Pokemon::StoryPace;


namespace{


//
//  Hulbury
//

constexpr double NORTH = 0;
constexpr double SOUTH = 180;
constexpr double HALF_TURN = 180;
constexpr double FULL_TURN = 360;

//  The player stops walking after a step.
constexpr Milliseconds STEP_RELEASE = 300ms;
//  A press only counts while the player touches the plate of the switch, and a
//  step to the side slides them off its round base.
constexpr Milliseconds TO_PLATE = 500ms;
//  A miss can leave the player against the side of the pillar, or the edge
//  behind it, where they cannot step to the side.
constexpr Milliseconds OFF_PLATE = 300ms;
//  Until the camera is on its way to the waterfall.
constexpr Milliseconds CAMERA_STARTS = 1000ms;
constexpr Milliseconds CAMERA_TIMEOUT = 15s;

constexpr Milliseconds DOOR_OPENS = 10s;
constexpr Milliseconds DOOR_TIMEOUT = 5min;


//
//  Stow-on-Side
//

constexpr size_t STICK_POSITIONS = 12;
constexpr Milliseconds STICK_POSITION = 60ms;

//  To the right of the middle of the screen. The camera follows the cup, so in
//  the right lane this is the purple wall outside the arena, and everywhere
//  else the blue floor.
const Box RIGHT_OF_CUP{1382, 324, 346, 378};
//  The wall has more red than green, for its blue: 0.42 and more in the colors of
//  each of 13 capture cards. Of the floor only darker parts come above 0.28, and
//  those are not as purple all over: 0.38 of their pixels at most, and at least
//  0.55 of those of the wall.
constexpr double MIN_PURPLE = 0.35;
constexpr double PURPLE_PIXEL = 0.4;
constexpr double PURPLE_PIXEL_BLUE = 45;
constexpr double MIN_PURPLE_PIXELS = 0.46;


//
//  Leaders
//

constexpr Milliseconds ONTO_THE_PITCH = 6000ms;


//  From where the player stood first: a step to that side, one to the other
//  side, two steps to that side, and so on.
void step_aside(SwShStoryBackend& backend, const StorySwitch& target, size_t tries_before){
    backend.stick(SOUTH, OFF_PLATE, STEP_RELEASE, StoryPace::WALK);
    const double degrees = tries_before % 2 == 1
        ? target.heading
        : std::fmod(target.heading + HALF_TURN, FULL_TURN);
    //  Past the place of the try before it.
    backend.stick(degrees, target.step * (int64_t)tries_before, STEP_RELEASE, StoryPace::WALK);
}

}   //  namespace


StoryResult press_story_switch(SwShStoryBackend& backend, const StorySwitch& target){
    for (size_t tries = 0;;){
        if (tries > 0){
            step_aside(backend, target, tries);
        }
        backend.stick(NORTH, TO_PLATE, STEP_RELEASE, StoryPace::WALK);
        backend.tap(BUTTON_A, CAMERA_STARTS);

        //  X does nothing while the camera is away.
        StoryResult failure;
        if (!story_control_is_free(backend, failure)){
            if (failure){
                return failure;
            }
            //  Not A, which would press the switch again.
            return mash_story(backend, StoryMash{.with_b = true, .timeout = CAMERA_TIMEOUT});
        }

        tries++;
        if (tries >= target.tries){
            return StoryFailure{
                .code = "switch_not_pressed",
                .detail = std::format("the camera did not go to a waterfall in {} tries", tries)
            };
        }
        backend.log(std::format("Switch: not pressed. Tries left: {}.", target.tries - tries));
    }
}

StoryResult open_story_door(SwShStoryBackend& backend){
    return talk_story(backend, StoryTalk{.start_timeout = DOOR_OPENS, .mash = {.timeout = DOOR_TIMEOUT}});
}


StoryResult spin_story_cup(SwShStoryBackend& backend, const StorySpin& spin, Milliseconds settle){
    if (spin.rounds == 0){
        return StoryFailure{.code = "bad_args", .detail = "a cup needs a full turn of the stick", .repeats = true};
    }
    backend.log_detail(std::format(
        "Cup: {} full turns {}, then {} ms.",
        spin.rounds, spin.clockwise ? "clockwise" : "the other way", settle.count()
    ));
    //  The cup does not roll when the stick is held one way, or let go on the
    //  way around.
    const size_t positions = spin.rounds * STICK_POSITIONS;
    for (size_t c = 0; c < positions; c++){
        const size_t position = c % STICK_POSITIONS;
        const double degrees = (double)position * FULL_TURN / (double)STICK_POSITIONS;
        backend.stick(
            spin.clockwise || position == 0 ? degrees : FULL_TURN - degrees,
            STICK_POSITION, 0ms, StoryPace::WALK
        );
    }
    backend.wait(settle);
    return std::nullopt;
}

StoryResult ride_story_cup(
    SwShStoryBackend& backend, const StoryCupRide& ride, const std::function<bool()>& in_right_lane
){
    if (ride.pattern.empty()){
        return StoryFailure{.code = "bad_args", .detail = "a ride needs a spin", .repeats = true};
    }
    const WallClock deadline = backend.now() + ride.timeout;
    //  Of the pattern. It goes on where it was after the right lane.
    size_t next = 0;
    for (size_t spins = 0; backend.now() < deadline;){
        const bool in_lane = ride.right_lane && in_right_lane();
        const StorySpin& spin = in_lane ? *ride.right_lane : ride.pattern[next];
        if (!in_lane){
            next = (next + 1) % ride.pattern.size();
        }
        if (StoryResult failure = spin_story_cup(backend, spin, ride.settle)){
            return failure;
        }
        spins++;

        //  X does nothing in the cup.
        StoryResult failure;
        if (story_control_is_free(backend, failure)){
            backend.log(std::format("Cup: at the exit after {} spins.", spins));
            return std::nullopt;
        }
        if (failure){
            return failure;
        }
    }
    return StoryFailure{
        .code = "cup_ride_timeout",
        .detail = std::format("the cup was not at the exit after {} s", ride.timeout.count() / 1000)
    };
}

bool cup_in_right_lane(const ImageViewRGB32& frame){
    const FloatPixel color = stats(frame, RIGHT_OF_CUP).average;
    if (color.r - color.g < MIN_PURPLE * color.b){
        return false;
    }
    return share(frame, RIGHT_OF_CUP, [](Color pixel){
        const double blue = pixel.blue();
        return blue >= PURPLE_PIXEL_BLUE && (double)pixel.red() - (double)pixel.green() >= PURPLE_PIXEL * blue;
    }) >= MIN_PURPLE_PIXELS;
}


StoryResult confirm_story_victory(SwShStoryBackend& backend, const StoryGoal& goal_before, const char* what){
    const StoryGoal goal = look_at_story_goal(backend);
    if (goal.shows() && goal_before.shows() && !same_story_goal(goal, goal_before)){
        backend.log(std::format("{}: won. The game gives the next goal.", what));
        return std::nullopt;
    }
    switch (backend.battle_end){
    case StoryBattleEnd::LOST:
        return StoryFailure{.code = "battle_lost", .detail = std::format("{}: the battle was lost", what)};
    case StoryBattleEnd::WON:
        backend.log(std::format("{}: won, as far as the end of the battle shows.", what));
        return std::nullopt;
    default:
        break;
    }
    if (goal.shows() && goal_before.shows()){
        return StoryFailure{
            .code = "battle_not_won",
            .detail = std::format("{}: the menu still gives the goal from before the battle, so it was not won", what)
        };
    }
    backend.log(std::format("{}: nothing on the screen said who won. Going on as if it was won.", what));
    return std::nullopt;
}

StoryResult beat_gym_leader(SwShStoryBackend& backend, Milliseconds timeout){
    const StoryGoal goal_before = look_at_story_goal(backend);
    const StoryResult stopped = walk_story(backend, StoryWalk{.legs = {{NORTH, ONTO_THE_PITCH}}, .stall_check = false});
    //  The scene takes over during the walk. It can be at a text or a fade at
    //  the end of it, which is as good.
    if (stopped && stopped->code != "walk_early_end"){
        return stopped;
    }
    //  First up to the battle: a player who can walk before it did not get to
    //  the leader, and after it is done.
    const WallClock deadline = backend.now() + timeout;
    if (StoryResult failure = mash_story(backend, StoryMash{.until_battle = true, .timeout = timeout})){
        return failure;
    }
    const StoryResult failure = mash_story(backend, StoryMash{
        .may_lose = true,
        .timeout = std::chrono::duration_cast<Milliseconds>(deadline - backend.now())
    });
    return failure ? failure : confirm_story_victory(backend, goal_before, "Gym Leader");
}



}
}
}
