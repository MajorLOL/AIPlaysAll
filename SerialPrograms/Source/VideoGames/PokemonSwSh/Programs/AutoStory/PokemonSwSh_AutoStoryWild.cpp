/*  PokemonSwSh AutoStory: wild Pokemon to catch, beat or lose to
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <stddef.h>
#include <stdint.h>
#include <algorithm>
#include <cmath>
#include <format>
#include <numbers>
#include "PokemonSwSh_AutoStoryImage.h"
#include "PokemonSwSh_AutoStoryMenus.h"
#include "PokemonSwSh_AutoStoryWild.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{

using namespace std::chrono_literals;
using Pokemon::StoryFailure;


//
//  Balls
//

namespace{

constexpr size_t STORY_BALLS = 20;
//  A ball that does not hold the Pokemon takes 20 seconds or more.
constexpr Milliseconds CATCH_TIMEOUT = 10min;

constexpr Milliseconds TEXT_RELEASE = 250ms;
constexpr Milliseconds QUIET_WAIT = 300ms;
//  Looks in a row with nothing known on the screen, before something is tried:
//  A to start the battle, or after a ball X to see whether the player can walk.
constexpr size_t QUIET_BEFORE_TRY = 3;
//  And before the battle is taken as one that does not come.
constexpr size_t QUIET_WITHOUT_BATTLE = 12;


//  Throws balls until the Pokemon stays in one, and goes on until the player
//  can walk.
class StoryCatcher{
public:
    StoryCatcher(SwShStoryBackend& backend, size_t max_balls)
        : m_backend(backend)
        , m_max_balls(max_balls)
    {}

    StoryResult run(){
        const WallClock deadline = m_backend.now() + m_backend.fitted_timeout(CATCH_TIMEOUT);
        while (true){
            const StoryScreen screen = m_backend.read_screen();
            if (screen.main_menu && m_balls > 0){
                return done(close_story_menu(m_backend));
            }
            if (m_backend.now() >= deadline){
                return StoryFailure{
                    .code = "catch_timeout",
                    .detail = std::format("the Pokemon was not caught after {} s", CATCH_TIMEOUT.count() / 1000)
                };
            }
            if (screen.battle_slot){
                if (m_balls >= m_max_balls){
                    return StoryFailure{
                        .code = "out_of_balls",
                        .detail = std::format("the Pokemon was not caught with {} balls", m_max_balls)
                    };
                }
                if (StoryResult failure = throw_ball()){
                    return failure;
                }
                m_quiet = 0;
            }else if (screen.dialog_or_fade()){
                //  After a ball B, so that a press which comes as the battle
                //  menu opens does not pick Fight.
                m_backend.tap(m_balls == 0 ? BUTTON_A : BUTTON_B, TEXT_RELEASE);
                m_quiet = 0;
            }else if (m_balls == 0){
                if (StoryResult failure = wait_for_battle()){
                    return failure;
                }
            }else if (m_quiet < QUIET_BEFORE_TRY){
                m_backend.wait(QUIET_WAIT);
                m_quiet++;
            }else{
                StoryResult failure;
                if (can_walk(failure) || failure){
                    return done(failure);
                }
            }
        }
    }

private:
    StoryResult done(const StoryResult& failure){
        if (!failure){
            m_backend.log("Catch: the battle is over.");
        }
        return failure;
    }

    //  X opens the balls from the battle menu.
    StoryResult throw_ball(){
        m_backend.log(std::format("Catch: ball {}.", m_balls + 1));
        m_backend.tap(BUTTON_X, 700ms);
        if (!m_backend.wait_for_screen(1500ms, [](const StoryScreen& screen){ return !screen.battle_slot; })){
            return StoryFailure{.code = "ball_menu_not_open", .detail = "X did not open the balls in the battle (none left?)"};
        }
        m_backend.tap(BUTTON_A, 500ms);
        m_backend.tap(BUTTON_A, 500ms);
        m_balls++;
        return std::nullopt;
    }

    //  Nothing known on the screen, and no ball thrown yet.
    StoryResult wait_for_battle(){
        if (m_quiet >= QUIET_WITHOUT_BATTLE){
            //  A battle that takes its time to start does not let the player
            //  walk either.
            StoryResult failure;
            if (can_walk(failure)){
                return StoryFailure{.code = "no_encounter", .detail = "no wild battle started"};
            }
            return failure;
        }
        if (m_quiet == QUIET_BEFORE_TRY && !m_talked){
            //  To the Pokemon in front of the player.
            m_backend.tap(BUTTON_A, TEXT_RELEASE);
            m_talked = true;
        }else{
            m_backend.wait(QUIET_WAIT);
        }
        m_quiet++;
        return std::nullopt;
    }

    //  Whether X opens the menu. If not, B: closes the balls again, which X
    //  opens when the battle menu came just before it, the list of moves after
    //  an A that did, and the page of the Pokedex after a catch.
    bool can_walk(StoryResult& failure){
        if (story_control_is_free(m_backend, failure)){
            return true;
        }
        if (!failure){
            m_backend.tap(BUTTON_B, TEXT_RELEASE);
            m_quiet = 0;
        }
        return false;
    }

    SwShStoryBackend& m_backend;
    const size_t m_max_balls;

    size_t m_balls = 0;
    //  Looks in a row with nothing known on the screen.
    size_t m_quiet = 0;
    bool m_talked = false;
};

}   //  namespace

StoryResult catch_story_pokemon(SwShStoryBackend& backend){
    return StoryCatcher(backend, STORY_BALLS).run();
}


//
//  Tall grass
//

namespace{

constexpr size_t GRASS_BALLS = 8;
constexpr Milliseconds GRASS_LEG = 1000ms;
constexpr Milliseconds BATTLE_START_TIMEOUT = 60s;
constexpr Milliseconds BATTLE_TIMEOUT = 300s;
//  The X menu that closed just before a leg fades out over its start, and reads
//  as a white fade.
constexpr Milliseconds MENU_FADES_OUT = 600ms;


//  Whether a battle menu comes before the player can walk again. With B: an A
//  that comes as the menu opens picks Fight, before the balls.
bool battle_starts(SwShStoryBackend& backend, StoryResult& failure){
    failure = mash_story(backend, StoryMash{.with_b = true, .until_battle = true, .timeout = BATTLE_START_TIMEOUT});
    if (!failure){
        return true;
    }
    if (failure->code == "battle_not_started"){
        failure.reset();
    }
    return false;
}

StoryGrassPlace moved(StoryGrassPlace place, double degrees, double ms){
    const double radians = degrees * std::numbers::pi / 180;
    place.east += std::sin(radians) * ms;
    place.north += std::cos(radians) * ms;
    return place;
}

//  A leg through the grass. What stops it is not always a battle: a text and
//  another fade give the player back.
bool leg_meets_battle(SwShStoryBackend& backend, const StoryWalkLeg& leg, StoryResult& failure, StoryGrassPlace* place){
    std::optional<double> first;
    //  Since when the player does not walk any more.
    std::optional<double> gone;
    const bool stopped = backend.hold_stick(leg.degrees, leg.duration, [&](const StoryWalkFrame& frame){
        if (!first){
            first = frame.at_ms;
        }
        if (!frame.left_overworld){
            gone.reset();
        }else if (!gone){
            gone = frame.at_ms;
        }
        return frame.left_overworld && frame.at_ms - *first >= (double)MENU_FADES_OUT.count();
    });
    if (place != nullptr){
        *place = moved(*place, leg.degrees, stopped ? *gone - *first : (double)leg.duration.count());
    }
    return stopped && battle_starts(backend, failure);
}

//  The direction that leads nearest to the place to stay at.
double leg_back(const StoryGrassPlace& place, const std::vector<double>& directions){
    const auto distance = [&](double degrees){
        const StoryGrassPlace next = moved(place, degrees, (double)GRASS_LEG.count());
        return std::hypot(next.east, next.north);
    };
    return *std::min_element(directions.begin(), directions.end(), [&](double a, double b){
        return distance(a) + 1 < distance(b);
    });
}

//  From the battle menu until the player can walk again.
StoryResult finish_battle(SwShStoryBackend& backend, bool catch_it){
    if (catch_it){
        StoryResult failure = StoryCatcher(backend, GRASS_BALLS).run();
        if (failure && failure->code != "out_of_balls"){
            return failure;
        }
        if (failure){
            backend.log("Grass: it broke out of all the balls. Fighting it.");
        }
    }
    //  After a catch as well: a scene can follow.
    return mash_story(backend, StoryMash{.timeout = backend.fitted_timeout(BATTLE_TIMEOUT)});
}

}   //  namespace

StoryResult battle_in_grass(SwShStoryBackend& backend, const StoryGrass& grass, StoryGrassPlace* place){
    const std::vector<double> sweep = grass.sweep.empty() ? StoryGrass{}.sweep : grass.sweep;
    std::vector<double> directions = sweep;
    StoryResult failure;
    bool met = false;
    if (grass.enter.duration > 0ms){
        //  A battle can cut the way in short: then it is walked on after it.
        directions.push_back(grass.enter.degrees);
        if (place == nullptr || !place->entered){
            if (place != nullptr){
                *place = moved(*place, grass.enter.degrees, -(double)grass.enter.duration.count());
                place->entered = true;
            }
            met = leg_meets_battle(backend, grass.enter, failure, place);
        }
    }
    for (size_t battle = 1; battle <= grass.battles; battle++){
        for (size_t leg = 0; !met && !failure && leg < grass.max_legs; leg++){
            const double degrees = place != nullptr ? leg_back(*place, directions) : sweep[leg % sweep.size()];
            met = leg_meets_battle(backend, {.degrees = degrees, .duration = GRASS_LEG}, failure, place);
        }
        //  Its flash can have come and gone at the start of a leg, and what
        //  comes after it does not stop one.
        met = met || (!failure && battle_starts(backend, failure));
        if (failure){
            return failure;
        }
        if (!met){
            return StoryFailure{
                .code = "no_battle",
                .detail = std::format("no wild battle in {} legs through the grass", grass.max_legs)
            };
        }
        backend.log(std::format("Grass: battle {} of {}.", battle, grass.battles));
        failure = finish_battle(backend, grass.catch_them);
        if (failure){
            return failure;
        }
        met = false;
    }
    return std::nullopt;
}


//
//  The Onix by the fence of the Meetup Spot
//

namespace{

using StoryImage::Blob;
using StoryImage::Box;

//  From under the hills in the back to the bottom of the ground.
constexpr Box ONIX_BAND{0, 270, 1920, 702};
//  Its rocks by day: the largest thing in this grey, in front of dark trees and
//  green grass. This only holds from where the walk to it starts.
constexpr uint32_t ONIX_DARKEST = 0xff6e6e6e;
constexpr uint32_t ONIX_LIGHTEST = 0xffa0a0a0;
constexpr double ONIX_MIN_PIXELS = 1500;

//  The player wears a grey cardigan, in the middle of the lower part.
bool is_player(const Blob& blob){
    const double x = blob.center_x() / StoryImage::FRAME_WIDTH;
    const double y = blob.center_y() / StoryImage::FRAME_HEIGHT;
    return 0.42 < x && x < 0.58 && y > 0.45;
}

constexpr size_t ONIX_STEPS = 40;
//  Looks to the right in all: about a full turn.
constexpr size_t ONIX_SEARCHES = 12;
constexpr Milliseconds SEARCH_TURN = 300ms;
constexpr Milliseconds TURN_SETTLE = 300ms;
constexpr Milliseconds ONIX_LEG = 700ms;
//  Close enough to the middle to walk at it.
constexpr double ONIX_AHEAD = 0.08;

//  A short turn moves the picture by its own width in about 1.5 seconds.
Milliseconds turn_toward(double offset){
    constexpr double MS_PER_WIDTH = 1500;
    return std::clamp(Milliseconds((int64_t)(std::abs(offset) * MS_PER_WIDTH)), Milliseconds(60), Milliseconds(400));
}

}   //  namespace

std::optional<double> find_story_onix(const ImageViewRGB32& frame){
    std::optional<Blob> onix;
    for (const Blob& blob : StoryImage::find_blobs(frame, ONIX_BAND, ONIX_DARKEST, ONIX_LIGHTEST, ONIX_MIN_PIXELS)){
        if (!is_player(blob) && (!onix || blob.area > onix->area)){
            onix = blob;
        }
    }
    if (!onix){
        return std::nullopt;
    }
    return onix->center_x() / StoryImage::FRAME_WIDTH - 0.5;
}

StoryResult walk_at_onix(
    SwShStoryBackend& backend, const std::function<std::optional<double>()>& onix_offset
){
    size_t searches = 0;
    bool walked_into = false;
    for (size_t steps = 0;; steps++){
        const StoryScreen screen = backend.read_screen();
        if (screen.battle_slot || screen.fade == StoryFade::WHITE || walked_into){
            //  Up to its battle menu: after the white flash the start of a
            //  battle looks like nothing known for a while.
            StoryResult failure;
            if (battle_starts(backend, failure)){
                backend.log("Onix: its battle starts.");
                return std::nullopt;
            }
            if (failure){
                return failure;
            }
            walked_into = false;
            //  The X menu that showed that the player can walk fades out as
            //  white.
            backend.wait(MENU_FADES_OUT);
        }
        if (steps >= ONIX_STEPS){
            return StoryFailure{
                .code = "target_not_reached",
                .detail = std::format("no battle with the Onix after {} steps", ONIX_STEPS)
            };
        }

        const std::optional<double> offset = onix_offset();
        if (!offset){
            if (searches >= ONIX_SEARCHES){
                return StoryFailure{.code = "target_not_seen", .detail = "the Onix is not in view"};
            }
            backend.log_detail("Onix: not in view. Looking to the right.");
            backend.turn_camera(1, SEARCH_TURN, TURN_SETTLE);
            searches++;
        }else if (std::abs(*offset) > ONIX_AHEAD){
            backend.log_detail(std::format("Onix: {:.2f} from the middle. Turning to it.", *offset));
            backend.turn_camera(*offset > 0 ? 1 : -1, turn_toward(*offset), TURN_SETTLE);
        }else{
            backend.log_detail(std::format("Onix: {:.2f} from the middle. Walking at it.", *offset));
            walked_into = backend.hold_stick(0, ONIX_LEG, [](const StoryWalkFrame& frame){ return frame.left_overworld; });
        }
    }
}



}
}
}
