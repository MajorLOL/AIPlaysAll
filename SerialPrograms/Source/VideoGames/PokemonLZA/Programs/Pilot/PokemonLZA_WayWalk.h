/*  PokemonLZA - Ways that are no streets
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 *  Takes a way of the plan, step by step: over roofs, up ladders, with a
 *  Holovator, off an edge, in a glide. The minimap shows the city from above, on
 *  a roof too, so it tells where the player is; how high it does not tell. Who
 *  falls off begins again.
 *
 */

#ifndef PokemonAutomation_PokemonLZA_WayWalk_H
#define PokemonAutomation_PokemonLZA_WayWalk_H

#include <cstddef>
#include <functional>
#include <optional>
#include <vector>
#include "Common/Cpp/Time.h"
#include "VideoGames/PokemonLZA/Programs/AutoStory/PokemonLZA_AutoStoryTypes.h"
#include "PokemonLZA_LumioseMap.h"
#include "PokemonLZA_MissionWalk.h"
#include "PokemonLZA_StoryPlan.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{


struct WayHooks{
    //  The stick in the direction `degrees` from the camera's for `duration`,
    //  with the glide on. None: a plain run.
    std::function<void(double degrees, Milliseconds duration)> glide = nullptr;
    //  Attacks what stands before the player, whatever it is. Optional.
    std::function<void()> strike = nullptr;
};


//  Ways to a place on a building when the plan has none: up the ladders and
//  Holovators around it, the nearest first, and then straight over the roofs.
//  None when `goal` is in the street.
std::vector<PlanWay> ways_over_roofs(const LumioseMap& city, const CityPoint& goal, size_t most);


//  A way into a yard or a covered street that the map draws as closed: from the
//  street before it, straight on from place to place.
using Lane = std::vector<CityPoint>;

//  Those in the ways of the plan. It is the same way out again.
std::vector<Lane> lanes_of(const StoryPlan& plan, const LumioseMap& city);


class WayWalk{
public:
    //  Walks with `walk`, which has to know the city and to outlive this object.
    WayWalk(MissionWalk& walk, WayHooks hooks, std::vector<Lane> lanes);

    //  A flight took the player to a street.
    void flew(){
        m_up = false;
        m_left.reset();
    }

    //  Out through a lane, when the player is inside of one and `to` is not.
    //  Tells what came in between; none when the player is out.
    std::optional<WalkOutcome> leave_lane(PlzaBackend& backend, const CityPoint& to);
    //  That has to be done before the player can go to `to`.
    bool closed_in(const CityPoint& to) const{
        return lane_here(to).has_value();
    }

    //  Goes `way` to `goal`, the end of it, and with `talk` tries to begin one
    //  there. After something came in between, it goes on from where the player is.
    //  Fails as MissionWalk::walk_to(), or as "way_blocked", "fell_off",
    //  "ladder_not_found" or "lift_not_working".
    WalkOutcome walk(PlzaBackend& backend, const PlanWay& way, const CityPoint& goal, bool talk);

private:
    enum class On{
        ANYTHING,
        ROOF,
    };

    //  Something came in between at this step of a way; way.size() = at its end.
    struct Left{
        const PlanWay* way;
        size_t step;
        CityPoint place;
    };
    //  The step to go on with after that. None: the player is not there any more.
    std::optional<size_t> step_after(const PlanWay& way, const Left& left) const;
    //  The step to go on with where the player is now.
    size_t step_to_go_on_with(const PlanWay& way, const CityPoint& goal) const;
    //  The lane that the player is inside of, up to the last place of it that the
    //  player has passed. None: in the streets.
    std::optional<Lane> lane_here(const CityPoint& to) const;
    //  Off a roof that no way leads over.
    WalkOutcome leave_roof(PlzaBackend& backend);

    //  Straight to `place`, whatever the map shows in between, until the player
    //  is within `reach`.
    WalkOutcome run_straight(PlzaBackend& backend, const CityPoint& place, On on, double reach);
    WalkOutcome climb(PlzaBackend& backend, const PlanStep& step);
    //  Along the wall that the player looks at in this direction, until a prompt
    //  shows. Arrived without one: no ladder there.
    WalkOutcome find_ladder(PlzaBackend& backend, const CityPoint& foot, double degrees, bool& prompt);
    //  From its prompt. `railing`: the player stands at the top and gets no farther.
    WalkOutcome climb_up(PlzaBackend& backend, const CityPoint& foot, double degrees, bool& railing);
    WalkOutcome ride_lift(PlzaBackend& backend, const PlanStep& step);
    WalkOutcome glide(PlzaBackend& backend, const PlanStep& step);
    WalkOutcome strike(PlzaBackend& backend, const PlanStep& step);
    WalkOutcome press_at(PlzaBackend& backend, const CityPoint& place);
    //  Around `goal`, until an A prompt was taken. With `roof` not at places in
    //  the street beside the building.
    WalkOutcome talk_at(PlzaBackend& backend, const CityPoint& goal, bool roof);

    //  Turns the player that way.
    void face(PlzaBackend& backend, double degrees);
    bool prompt_shows(PlzaBackend& backend);
    //  On a building all around, or up and on one that is narrower than that.
    bool on_roof() const;

    MissionWalk& m_walk;
    const WayHooks m_hooks;
    const std::vector<Lane> m_lanes;
    //  The way led up here: what the map draws as a building is a roof under
    //  the player, and no covered street.
    bool m_up = false;
    std::optional<Left> m_left;
};



} // namespace PokemonLZA
} // namespace NintendoSwitch
} // namespace PokemonAutomation
#endif
