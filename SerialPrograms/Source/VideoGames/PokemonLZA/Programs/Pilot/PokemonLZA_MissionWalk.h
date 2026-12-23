/*  PokemonLZA - Walk to the mission
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 *  Runs through the city to where the followed mission is, by the minimap
 *  alone: no route is known beforehand. What stands in the way without being on
 *  the minimap is found by running into it, and gone around.
 *
 */

#ifndef PokemonAutomation_PokemonLZA_MissionWalk_H
#define PokemonAutomation_PokemonLZA_MissionWalk_H

#include <cstddef>
#include <deque>
#include <functional>
#include <optional>
#include <string>
#include <variant>
#include <vector>
#include "Common/Cpp/Time.h"
#include "CommonTools/ScreenMachine/ScreenObservation.h"
#include "Pokemon/AutoStory/Pokemon_StoryFailure.h"
#include "VideoGames/PokemonLZA/Inference/Map/PokemonLZA_MinimapReader.h"
#include "VideoGames/PokemonLZA/Programs/AutoStory/PokemonLZA_AutoStoryTypes.h"
#include "PokemonLZA_CityMap.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{


//  Where the mission is, as far as the minimap has told.
class MissionGoal{
public:
    void clear();

    //  The player sees the mission from `player`. True when it is another place
    //  than before: the story went on.
    bool see(const CityPoint& player, const MinimapMission& mission);

    //  None before the first see().
    const std::optional<CityPoint>& place() const{
        return m_place;
    }
    //  The mission is on the minimap: its place is known to the metre. Before,
    //  only the direction is, and the place is a guess along it.
    bool exact() const{
        return m_exact;
    }

private:
    struct Sighting{
        CityPoint from;
        double degrees;
    };

    CityPoint guess(const CityPoint& player, double degrees) const;

    std::optional<CityPoint> m_place;
    bool m_exact = false;
    std::vector<Sighting> m_sightings;
    size_t m_strange_looks = 0;
};


//  Reads the minimap of a look; none when it does not show.
using MinimapLook = std::function<std::optional<MinimapView>(const ScreenObservation& look)>;

enum class WalkEnd{
    BUSY,       //  A talk, a film, a menu or a fade: the game took over.
    BATTLE,
    TALKED,     //  A at the mission's place was taken.
    NO_MAP,     //  Free to move, but without a minimap: inside a building.
    NO_MARKER,  //  The minimap shows no mission.
    NOWHERE,    //  roam(): no such ground in reach.
    TIME_OVER,  //  roam(): the time is over.
};

using WalkOutcome = std::variant<WalkEnd, Pokemon::StoryFailure>;


class MissionWalk{
public:
    explicit MissionWalk(MinimapLook minimap);

    //  Walks until something happens. Fails as "game_not_running",
    //  "no_way_to_mission", "nothing_at_mission" or "walk_too_long".
    WalkOutcome walk(PlzaBackend& backend);

    //  Runs from one place on `ground` to the next until something happens, for
    //  at most `limit`.
    WalkOutcome roam(PlzaBackend& backend, MinimapGround ground, Milliseconds limit);

    //  The story went on: what was tried at the last goal says nothing now.
    void new_goal();

    const CityMap& map() const{
        return m_map;
    }
    const MissionGoal& goal() const{
        return m_goal;
    }
    //  Places on two maps cannot be compared: this goes up with each new one.
    size_t map_number() const{
        return m_map_number;
    }
    //  The minimap showed in the last walk() or roam().
    bool saw_map() const{
        return m_saw_map;
    }

private:
    struct Run{
        double degrees;
        double metres;      //  What it would be without anything in the way.
        CityPoint from;
    };
    struct Talk{
        CityPoint place;
        size_t times;
    };
    struct GateTried{
        CityPoint gate;
        size_t times;
        //  Where the player stood.
        CityPoint from;
    };

    struct Look{
        ScreenObservation screen;
        std::optional<MinimapView> view;
    };

    void start_walk();
    //  Looks, and adds what the minimap shows to the map. An outcome when the
    //  walk is over; no view when the next look must tell more.
    std::optional<WalkOutcome> look_around(PlzaBackend& backend, Look& look);
    void forget_tries();

    //  Degrees, 0 = north; none when neither the view nor the arrow reads.
    std::optional<double> camera(PlzaBackend& backend, const MinimapView& view);
    //  Presses A at a prompt near the goal. True when something came of it.
    bool take_prompt(PlzaBackend& backend, const ScreenObservation& look);
    //  Presses A at any prompt where the player is stuck: it may be a gate that
    //  the minimap did not show. Once at each place.
    bool take_prompt_in_the_way(PlzaBackend& backend, const ScreenObservation& look);
    //  Opens the gate of a zone that `route` goes through, when the player
    //  stands at it.
    bool take_gate(PlzaBackend& backend, const ScreenObservation& look, const CityRoute& route);
    //  Where to try now that the player stands at the goal and nothing happened.
    std::optional<CityPoint> next_place_around_goal();
    void run(PlzaBackend& backend, double camera_degrees, double degrees, double metres);
    //  True when the last runs did not move the player.
    bool stuck() const;
    //  To `aim`, the goal or a place at it. `anew`: something was closed on the
    //  map since the last time.
    CityRoute way_to(const CityPoint& aim, bool anew = false);
    double wall_at_goal() const;
    //  Closes what stopped the player on the map and steps back from it.
    void step_back(PlzaBackend& backend, double camera_degrees);

    MinimapLook m_minimap;
    CityMap m_map;
    MissionGoal m_goal;

    std::optional<WallClock> m_start;
    WallClock m_now;
    size_t m_looks_without_map = 0;
    //  The last look did not fit the map.
    bool m_strange_look = false;
    bool m_saw_map = false;
    size_t m_map_number = 0;

    //  A search that found no open way near the player, or none at all, is not
    //  made again at every look.
    struct Searched{
        CityPoint aim;
        WallClock when;
        RouteSearch next;
    };
    std::optional<Searched> m_searched;

    std::deque<Run> m_runs;
    std::vector<CityPoint> m_stuck_at;
    size_t m_walls_forgotten = 0;
    size_t m_stuck_without_way = 0;
    std::optional<CityPoint> m_place_around;
    size_t m_places_tried = 0;
    bool m_walls_forgotten_around = false;
    size_t m_stuck_near = 0;
    std::vector<Talk> m_talks;
    std::vector<GateTried> m_gates;
    //  Places that roam() has been to, the last at the end.
    std::vector<CityPoint> m_roamed;
    //  Where it goes now. A gate and a battle end a roam(); the next one goes on
    //  to the same place, or a gate is passed to and fro.
    struct RoamAim{
        CityPoint place;
        WallClock since;
    };
    std::optional<RoamAim> m_roam_aim;
    std::optional<double> m_last_camera;
};



} // namespace PokemonLZA
} // namespace NintendoSwitch
} // namespace PokemonAutomation
#endif
