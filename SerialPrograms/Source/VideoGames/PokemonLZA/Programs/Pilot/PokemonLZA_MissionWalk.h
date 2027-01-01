/*  PokemonLZA - Walk to the mission
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 *  Runs through the city to where the followed mission is, or to a place that
 *  the story is known to go on at. It knows the streets, once the minimap has
 *  told where in the city the player is; until then, and everywhere else, it
 *  goes by what the minimap shows. What stands in the way without being on the
 *  minimap is found by running into it, and gone around.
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

    //  A place that the program goes to by itself: no guess.
    void set(const CityPoint& place);
    //  The map has another corner now: its old one is at `corner`.
    void shift(const CityPoint& corner);

    //  The player sees the mission from `player`. True when it is another place
    //  than before: the story went on.
    bool see(const CityPoint& player, const MinimapMission& mission);
    //  As long as only the direction is known: the first of `places` that all
    //  looks so far point to is taken for the place, instead of a guess.
    void expect(const CityPoint& player, const std::vector<CityPoint>& places);

    //  None before the first see().
    const std::optional<CityPoint>& place() const{
        return m_place;
    }
    //  The mission is on the minimap: its place is known to the metre. Before,
    //  only the direction is, and the place is a guess along it.
    bool exact() const{
        return m_exact;
    }
    //  It is one of expect(), by looks from some places.
    bool known() const{
        return m_expected && m_sightings.size() >= 4;
    }
    //  The guess is where looks from some places cross: some 20 metres off.
    bool crossed() const{
        return m_crossed;
    }

private:
    struct Sighting{
        CityPoint from;
        double degrees;
    };

    void guess(const CityPoint& player, double degrees);

    std::optional<CityPoint> m_place;
    bool m_exact = false;
    bool m_expected = false;
    bool m_crossed = false;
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
    ARRIVED,    //  walk_to(): the player stands there.
    KNOWN_WAY,  //  walk(): the mission is at a place that stop_for() named.
    NOWHERE,    //  roam(): no such ground in reach.
    TIME_OVER,  //  roam(): the time is over.
};

using WalkOutcome = std::variant<WalkEnd, Pokemon::StoryFailure>;


class MissionWalk{
public:
    //  Without `city` it knows no streets. `city` has to outlive this object.
    explicit MissionWalk(MinimapLook minimap, const LumioseMap* city = nullptr);

    //  Where the mission may be, the likeliest place first. In the city only.
    void expect_goals(std::vector<CityPoint> places){
        m_expected = std::move(places);
    }
    //  walk() ends when the mission turns out to be at a place that `known`
    //  says true to: there is a special way to it. When not `sure`, only the
    //  direction is right.
    void stop_for(std::function<bool(const CityPoint& place, bool sure)> known){
        m_known_way = std::move(known);
    }

    //  Walks until something happens. Fails as "game_not_running",
    //  "no_way_to_mission", "nothing_at_mission" or "walk_too_long".
    WalkOutcome walk(PlzaBackend& backend);

    //  Through the streets to `place` in the city, whatever the minimap shows as
    //  the mission. With `talk` it goes on until an A prompt there was taken.
    //  Fails as walk(), or as "place_unknown". Where it goes no further, an A
    //  prompt within `reach` metres is taken for the one there as well.
    WalkOutcome walk_to(PlzaBackend& backend, const CityPoint& place, bool talk, double reach = 0);

    //  What the minimap showed as the mission on the way to other places.
    const MissionGoal& seen() const{
        return m_seen;
    }
    void see_mission(const CityPoint& player, const std::optional<MinimapMission>& mission);
    void forget_seen(){
        m_seen.clear();
        m_looks_without = 0;
    }

    //  Without a step: the minimap still shows the mission at `place`. True as
    //  well when something came in between, so that it could not look.
    bool mission_is_at(PlzaBackend& backend, const CityPoint& place);

    //  Runs from one place on `ground` to the next until something happens, for
    //  at most `limit`.
    WalkOutcome roam(PlzaBackend& backend, MinimapGround ground, Milliseconds limit){
        return roam(backend, ground, limit, /*until_in_city=*/false);
    }

    //  The story went on: what was tried at the last goal says nothing now.
    void new_goal();

    const CityMap& map() const{
        return m_map;
    }
    const MissionGoal& goal() const{
        return m_goal;
    }
    //  Places on two maps cannot be compared: this goes up with each new one.
    //  The city's own is always 0.
    size_t map_number() const{
        return m_map.in_city() ? 0 : m_map_number;
    }
    //  The minimap showed in the last walk() or roam().
    bool saw_map() const{
        return m_saw_map;
    }

private:
    //  Uses the looks and runs below on ways that are no streets.
    friend class WayWalk;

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

    WalkOutcome go(PlzaBackend& backend, const CityPoint* errand, bool talk, double reach);
    WalkOutcome roam(PlzaBackend& backend, MinimapGround ground, Milliseconds limit, bool until_in_city);

    void start_walk();
    //  Looks, and adds what the minimap shows to the map. An outcome when the
    //  walk is over; no view when the next look must tell more.
    std::optional<WalkOutcome> look_around(PlzaBackend& backend, Look& look);
    void forget_tries();
    //  The player's place is another one than thought.
    void forget_steps();

    //  Now and then: compares the minimap with the whole city, until it is
    //  certain where the player is, and then to stay certain.
    void find_in_city(PlzaBackend& backend, const MinimapView& view);
    //  The minimap does not fit the map any more. True when the player is
    //  elsewhere in the city for certain.
    bool find_again(PlzaBackend& backend, const MinimapView& view);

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
    const LumioseMap* m_city;
    CityMap m_map;
    MissionGoal m_goal;
    MissionGoal m_seen;
    size_t m_looks_without = 0;
    std::vector<CityPoint> m_expected;
    std::function<bool(const CityPoint& place, bool sure)> m_known_way;
    //  Of walk_to().
    std::optional<CityPoint> m_errand;

    //  What the city said to some looks: where the player is on it, and where
    //  they were on the map of this walk.
    struct Located{
        CityPoint on_map;
        CityPoint in_city;
        int weight;
    };
    std::vector<Located> m_located;
    size_t m_looks_until_locate = 0;

    std::optional<WallClock> m_start;
    WallClock m_now;
    size_t m_looks_without_map = 0;
    //  The last look did not fit the map.
    bool m_strange_look = false;
    bool m_saw_map = false;
    size_t m_map_number;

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
