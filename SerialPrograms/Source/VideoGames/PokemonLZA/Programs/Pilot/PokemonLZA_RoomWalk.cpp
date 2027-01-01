/*  PokemonLZA - Walk through a building
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 */

#include <algorithm>
#include <cmath>
#include <deque>
#include <format>
#include <utility>
#include "CommonTools/ScreenEvents/ScreenEventTypes.h"
#include "VideoGames/PokemonLZA/Programs/AutoStory/Actions/PokemonLZA_AutoStoryWalks.h"
#include "VideoGames/PokemonLZA/Programs/AutoStory/PokemonLZA_AutoStoryScreenPredicates.h"
#include "PokemonLZA_RoomWalk.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{

using namespace std::chrono_literals;
using Pokemon::StoryFailure;
using Pokemon::StoryPace;


namespace{

constexpr Milliseconds ROOM_LIMIT = 5min;
constexpr Milliseconds BUILDING_LIMIT = 15min;
constexpr Milliseconds ROOM_SLICE = 660ms;
//  After a prompt: time to get away from it.
constexpr Milliseconds LEAVE_PROMPT = 5s;
//  Of a circle, so that no way is taken twice soon.
constexpr double NEXT_WAY = 137.5;
//  Something stands before the marker: past it on one side, then farther on the
//  other, and after so many times a walk through the room without the marker.
constexpr size_t BLOCKED_BEFORE_WANDER = 5;
constexpr size_t PUSHES_PAST_IT = 2;
constexpr size_t PUSHES_OF_WANDER = 10;

//  Of the way around it: a turn, and straight on.
struct Leg{
    double turn;
    size_t pushes;
};

void camera_behind(PlzaBackend& backend){
    backend.press(BUTTON_L, /*hold=*/160ms, /*release=*/340ms);
}

} // namespace


RoomWalk::RoomWalk(MinimapLook minimap, MarkerLook marker)
    : m_minimap(std::move(minimap))
    , m_marker(std::move(marker))
{}

void RoomWalk::start_over(){
    m_turns = 0;
    m_pushes = 0;
    m_way = 0;
    another_room();
    m_walked_before = Milliseconds(0);
    m_no_prompt_until.reset();
    m_prompt_taken = false;
    m_prompts = 0;
}

void RoomWalk::another_room(){
    m_last_marker.reset();
    m_marker_missed = 0;
    m_marker_at.reset();
    m_looks_at_it = 0;
    m_blocked = 0;
    m_wander = 0;
    m_walked_before += std::exchange(m_walked, Milliseconds(0));
}

std::optional<double> RoomWalk::marker_of(const ScreenObservation& look){
    //  Without this a marker that does not read every time hides a desk.
    constexpr size_t MOST_MISSED = 3;
    if (const std::optional<double> marker = m_marker(look)){
        m_last_marker = marker;
        m_marker_missed = 0;
    }else if (++m_marker_missed > MOST_MISSED){
        m_last_marker.reset();
    }
    return m_last_marker;
}

bool RoomWalk::take_prompt(PlzaBackend& backend, const ScreenObservation& look){
    if (!look.events.has(ScreenEvent::INTERACT_PROMPT) || (m_no_prompt_until && look.when < *m_no_prompt_until)){
        return false;
    }
    m_prompts++;
    backend.log_detail(std::format("[Pilot] Inside: A at a prompt ({}).", m_prompts));
    press_through_prompt(backend);
    m_prompt_taken = true;
    return PROMPT_TAKEN.matches(backend.observe());
}

bool RoomWalk::runs_in_vain(const std::optional<double>& marker){
    //  A player who runs against a desk keeps running, and the picture does not
    //  stand still: on a Switch that took 5 minutes. Straight ahead the marker
    //  stays where it is on a free way too, but no room is that long.
    constexpr double SAME_SIDE = 2;
    constexpr double AHEAD = 20;
    constexpr size_t LOOKS_TO_THE_SIDE = 8;
    constexpr size_t LOOKS_AHEAD = 20;
    constexpr size_t LOOKS_AFTER_THAT = 5;
    if (!marker || !m_marker_at || std::abs(std::remainder(*marker - *m_marker_at, 360)) > SAME_SIDE){
        m_marker_at = marker;
        m_looks_at_it = 0;
        return false;
    }
    return ++m_looks_at_it >= (m_blocked > 0 ? LOOKS_AFTER_THAT : std::abs(*marker) > AHEAD ? LOOKS_TO_THE_SIDE : LOOKS_AHEAD);
}

WalkOutcome RoomWalk::walk(PlzaBackend& backend){
    bool pushed = false;
    size_t stopped = 0;
    std::deque<Leg> around;
    std::optional<WallClock> last;
    while (true){
        backend.scope().throw_if_cancelled();
        const ScreenObservation look = backend.observe();
        if (look.events.has(ScreenEvent::SWITCH_HOME_MENU)){
            return Pokemon::game_not_running_failure();
        }
        if (look.events.has(ScreenEvent::BATTLE_STARTED)){
            return WalkEnd::BATTLE;
        }
        if (SCENE_BUSY.matches(look) || look.events.has(ScreenEvent::CHOICE_BOX)){
            return WalkEnd::BUSY;
        }
        if (m_minimap(look)){
            start_over();
            return WalkEnd::NO_MARKER;
        }
        if (m_prompt_taken){
            m_prompt_taken = false;
            m_no_prompt_until = look.when + LEAVE_PROMPT;
        }
        if (last){
            m_walked += std::chrono::duration_cast<Milliseconds>(look.when - *last);
        }
        last = look.when;
        if (const Milliseconds walked = m_walked_before + m_walked; m_walked > ROOM_LIMIT || walked > BUILDING_LIMIT){
            const size_t prompts = m_prompts;
            start_over();
            return StoryFailure{.code = "lost_inside", .detail = std::format(
                "{} minutes of walking inside a building, with {} prompts tried", walked / 1min, prompts
            )};
        }
        if (take_prompt(backend, look)){
            return WalkEnd::TALKED;
        }

        std::optional<double> marker = marker_of(look);
        if (m_wander > 0){
            m_wander--;
            marker.reset();
        }
        stopped = pushed && look.events.has(ScreenEvent::SCREEN_STILL) ? stopped + 1 : 0;
        if (!around.empty()){
            Leg& leg = around.front();
            backend.stick(leg.turn, ROOM_SLICE, /*release=*/0ms, StoryPace::RUN);
            if (leg.turn != 0){
                camera_behind(backend);
                leg.turn = 0;
            }
            if (--leg.pushes == 0 || stopped >= 2){
                around.pop_front();
                stopped = 0;
            }
            pushed = true;
            continue;
        }
        const bool blocked = runs_in_vain(marker) || stopped >= 2;
        if (marker && blocked){
            stopped = 0;
            m_marker_at.reset();
            const size_t times = ++m_blocked % BLOCKED_BEFORE_WANDER;
            if (times != 0){
                //  The player faces what is in the way, and so does the camera then.
                camera_behind(backend);
                const double side = m_blocked % 2 == 0 ? 90 : -90;
                around = {Leg{side, 2 * times}, Leg{-side, PUSHES_PAST_IT}};
                continue;
            }
            backend.log("[Pilot] Inside: something stands before the mission. Around the room first.");
            m_wander = PUSHES_OF_WANDER * std::min<size_t>(m_blocked / BLOCKED_BEFORE_WANDER, 4);
            marker.reset();
        }
        //  Without a marker also turn in the middle of the room, each time
        //  after another length: from wall to wall the way ends in a circle
        //  along the walls.
        const bool long_enough = !marker && ++m_pushes >= 2 + m_turns * 5 % 7;
        if (blocked || long_enough){
            stopped = 0;
            m_marker_at.reset();
            m_pushes = 0;
            m_turns++;
            m_way = std::fmod((double)m_turns * NEXT_WAY, 360);
        }
        if (marker){
            backend.stick(*marker, ROOM_SLICE, /*release=*/0ms, StoryPace::RUN);
        }else{
            //  The camera swings behind the player, so each push is a little
            //  more of the turn: the way is told once, then straight on.
            backend.stick(m_way, ROOM_SLICE, /*release=*/0ms, StoryPace::RUN);
        }
        pushed = true;
    }
}



} // namespace PokemonLZA
} // namespace NintendoSwitch
} // namespace PokemonAutomation
