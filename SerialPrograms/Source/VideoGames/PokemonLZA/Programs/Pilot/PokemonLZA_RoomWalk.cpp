/*  PokemonLZA - Walk through a building
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 */

#include <cmath>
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
constexpr Milliseconds ROOM_SLICE = 660ms;
//  After a prompt: time to get away from it.
constexpr Milliseconds LEAVE_PROMPT = 5s;
//  Of a circle, so that no way is taken twice soon.
constexpr double NEXT_WAY = 137.5;
//  The marker this far to a side: turn first.
constexpr double STRAIGHT_AHEAD = 60;

} // namespace


RoomWalk::RoomWalk(MinimapLook minimap, MarkerLook marker)
    : m_minimap(std::move(minimap))
    , m_marker(std::move(marker))
{}

void RoomWalk::start_over(){
    m_turns = 0;
    m_pushes = 0;
    m_way = 0;
    m_walked = Milliseconds(0);
    m_no_prompt_until.reset();
    m_prompt_taken = false;
    m_prompts = 0;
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

WalkOutcome RoomWalk::walk(PlzaBackend& backend){
    bool pushed = false;
    size_t stopped = 0;
    //  How far aside from the marker, to get around what stands before it.
    double aside = 0;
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
        if (m_walked > ROOM_LIMIT){
            start_over();
            return StoryFailure{.code = "lost_inside", .detail = std::format(
                "5 minutes inside a building, with {} prompts tried", m_prompts
            )};
        }
        if (take_prompt(backend, look)){
            return WalkEnd::TALKED;
        }

        const std::optional<double> marker = m_marker(look);
        stopped = pushed && look.events.has(ScreenEvent::SCREEN_STILL) ? stopped + 1 : 0;
        //  Without a marker also turn in the middle of the room, each time
        //  after another length: from wall to wall the way ends in a circle
        //  along the walls.
        const bool long_enough = !marker && ++m_pushes >= 2 + m_turns * 5 % 7;
        if (stopped >= 2 || long_enough){
            stopped = 0;
            m_pushes = 0;
            m_turns++;
            m_way = std::fmod((double)m_turns * NEXT_WAY, 360);
            aside = m_turns % 2 == 0 ? 75 : -75;
        }
        if (marker){
            if (std::abs(*marker) > STRAIGHT_AHEAD){
                aside = 0;
            }
            backend.stick(*marker + aside, ROOM_SLICE, /*release=*/0ms, StoryPace::RUN);
            aside = std::abs(aside) < 10 ? 0 : aside * 0.7;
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
