/*  PokemonLZA - Walk to the mission
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 */

#include <algorithm>
#include <cmath>
#include <format>
#include <iterator>
#include <numbers>
#include <utility>
#include "CommonTools/ScreenEvents/ScreenEventTypes.h"
#include "NintendoSwitch/Controllers/NintendoSwitch_ControllerButtons.h"
#include "VideoGames/PokemonLZA/Programs/AutoStory/Actions/PokemonLZA_AutoStoryWalks.h"
#include "VideoGames/PokemonLZA/Programs/AutoStory/PokemonLZA_AutoStoryScreenPredicates.h"
#include "PokemonLZA_MissionWalk.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{

using namespace std::chrono_literals;
using Pokemon::StoryFailure;
using Pokemon::StoryPace;


namespace{

//  In (-180, 180].
double turn_between(double from, double to){
    return std::remainder(to - from, 360.0);
}


//  The rim of the minimap is this far away; what is on it is farther.
constexpr double RIM_METRES = 60;
//  Farther than any two places in the city.
constexpr double FARTHEST = 1100;
//  As long as only one direction is known.
constexpr double FIRST_GUESS = 140;

} // namespace


void MissionGoal::clear(){
    m_place.reset();
    m_exact = false;
    m_sightings.clear();
    m_strange_looks = 0;
}

//  Where the lines of sight cross: the place with the least distance to all.
CityPoint MissionGoal::guess(const CityPoint& player, double degrees) const{
    double metres = FIRST_GUESS;
    if (m_sightings.size() >= 3){
        double xx = 0, xy = 0, yy = 0, bx = 0, by = 0;
        for (const Sighting& sighting : m_sightings){
            const CityPoint ahead = moved({0, 0}, sighting.degrees, 1);
            const double a = 1 - ahead.east * ahead.east;
            const double b = -ahead.east * ahead.south;
            const double c = 1 - ahead.south * ahead.south;
            xx += a;
            xy += b;
            yy += c;
            bx += a * sighting.from.east + b * sighting.from.south;
            by += b * sighting.from.east + c * sighting.from.south;
        }
        const double count = (double)m_sightings.size();
        const double middle = (xx + yy) / 2;
        const double least = middle - std::sqrt((xx - yy) * (xx - yy) / 4 + xy * xy);
        const double determinant = xx * yy - xy * xy;
        //  Lines that are within some 3 degrees of each other cross anywhere.
        if (least / count > 0.0025 && determinant > 1e-9){
            const CityPoint cross{(yy * bx - xy * by) / determinant, (xx * by - xy * bx) / determinant};
            const CityPoint ahead = moved({0, 0}, degrees, 1);
            metres = (cross.east - player.east) * ahead.east + (cross.south - player.south) * ahead.south;
        }
    }
    return moved(player, degrees, std::clamp(metres, RIM_METRES + 5, FARTHEST));
}

bool MissionGoal::see(const CityPoint& player, const MinimapMission& mission){
    //  Looks in a row that do not fit the place known: a marker that reads
    //  wrong once is not another mission.
    constexpr size_t STRANGE_LOOKS = 3;

    if (mission.on_map){
        const CityPoint place{player.east + mission.east, player.south + mission.south};
        const bool fits = !m_place || (m_exact
            ? distance(place, *m_place) <= 12
            : std::abs(turn_between(bearing(player, place), bearing(player, *m_place))) <= 40
        );
        if (!fits && ++m_strange_looks < STRANGE_LOOKS){
            return false;
        }
        const bool other = !fits || !m_place;
        m_strange_looks = 0;
        m_sightings.clear();
        m_place = place;
        m_exact = true;
        return other;
    }

    const double degrees = mission.bearing();
    const bool first = !m_place;
    const bool fits = first || (
        std::abs(turn_between(degrees, bearing(player, *m_place))) <= (m_exact ? 15 : 30) &&
        (!m_exact || distance(player, *m_place) >= RIM_METRES - 8)
    );
    if (!fits && ++m_strange_looks < STRANGE_LOOKS){
        return false;
    }
    m_strange_looks = 0;
    if (fits && m_exact){
        return false;   //  Still there, only farther away than before.
    }
    if (!fits){
        m_sightings.clear();
        m_exact = false;
    }
    constexpr double APART = 3;
    constexpr size_t MOST = 60;
    if (m_sightings.empty() || distance(m_sightings.back().from, player) >= APART){
        m_sightings.emplace_back(player, degrees);
        if (m_sightings.size() > MOST){
            m_sightings.erase(m_sightings.begin());
        }
    }
    m_place = guess(player, degrees);
    return first || !fits;
}


namespace{

constexpr Milliseconds LOOK_AGAIN = 250ms;
//  2 seconds: a door's fade and a loading screen are over by then.
constexpr size_t LOOKS_WITHOUT_MAP = 8;
constexpr size_t LOOKS_WITHOUT_MARKER = 12;

//  Metres per second, for how far a run should have come. Only rough: the
//  minimap tells where the player really is.
constexpr double RUN_SPEED = 7.5;
constexpr double WALK_SPEED = RUN_SPEED / 1.65;

//  A run is a stick hold given in walking time: this one takes 0.4 s.
constexpr Milliseconds RUN_SLICE = 660ms;
constexpr double RUN_SLICE_METRES = RUN_SPEED * 0.4;

//  How far ahead the next point of the route is at most.
constexpr double AHEAD = 14;
//  The player stands at a place.
constexpr double AT_PLACE = 1.6;
//  An A prompt this near to the mission is the mission's.
constexpr double PROMPT_REACH = 7;

//  A prompt with a gate this near ahead on the route is the gate's.
constexpr double GATE_PROMPT_REACH = 6;
constexpr size_t MOST_TIMES_AT_GATE = 5;

//  Around the goal: the marker of a person or a door may point past them.
constexpr double RINGS[] = {2, 3.5, 5.5};
constexpr size_t PLACES_PER_RING = 8;

constexpr Milliseconds WALK_LIMIT = 15min;
constexpr size_t MOST_TIMES_STUCK = 80;
constexpr size_t MOST_STUCK_WITHOUT_WAY = 6;

std::string metres_text(double metres){
    return std::format("{} m", (int)std::lround(metres));
}

} // namespace


MissionWalk::MissionWalk(MinimapLook minimap)
    : m_minimap(std::move(minimap))
{}

void MissionWalk::forget_tries(){
    m_searched.reset();
    m_stuck_at.clear();
    m_walls_forgotten = 0;
    m_stuck_without_way = 0;
    m_place_around.reset();
    m_places_tried = 0;
    m_walls_forgotten_around = false;
    m_stuck_near = 0;
    m_talks.clear();
    m_gates.clear();
}

void MissionWalk::new_goal(){
    m_goal.clear();
    m_runs.clear();
    m_map.unblock_all();
    m_map.open_gates();
    forget_tries();
}


std::optional<double> MissionWalk::camera(PlzaBackend& backend, const MinimapView& view){
    if (view.camera){
        m_last_camera = view.camera;
        return view.camera;
    }
    if (!view.player){
        return m_last_camera;
    }
    //  L puts the camera behind the player: then both look the same way.
    backend.press(BUTTON_L, /*hold=*/100ms, /*release=*/300ms);
    //  Until it is done: the next look would come before the run has begun.
    backend.wait(0ms);
    m_last_camera = view.player;
    return view.player;
}

bool MissionWalk::take_prompt(PlzaBackend& backend, const ScreenObservation& look){
    if (!look.events.has(ScreenEvent::INTERACT_PROMPT) || !m_goal.exact()){
        return false;
    }
    const CityPoint here = m_map.player();
    if (distance(here, *m_goal.place()) > PROMPT_REACH){
        return false;
    }
    //  What was tried here twice without the mission moving on is somebody else.
    constexpr double SAME_PLACE = 1.5;
    auto talk = std::find_if(m_talks.begin(), m_talks.end(), [&](const Talk& tried){
        return distance(tried.place, here) < SAME_PLACE;
    });
    if (talk == m_talks.end()){
        talk = m_talks.insert(m_talks.end(), Talk{here, 0});
    }
    if (talk->times >= 2){
        return false;
    }
    talk->times++;
    backend.log_detail(std::format("[Pilot] An A prompt {} from the mission: A.", metres_text(distance(here, *m_goal.place()))));
    press_through_prompt(backend);
    m_runs.clear();
    return PROMPT_TAKEN.matches(backend.observe());
}

bool MissionWalk::take_prompt_in_the_way(PlzaBackend& backend, const ScreenObservation& look){
    if (!look.events.has(ScreenEvent::INTERACT_PROMPT)){
        return false;
    }
    const CityPoint here = m_map.player();
    if (std::any_of(m_talks.begin(), m_talks.end(), [&](const Talk& tried){ return distance(tried.place, here) < 3; })){
        return false;
    }
    m_talks.push_back(Talk{here, 1});
    backend.log_detail("[Pilot] Stuck at an A prompt: A.");
    press_through_prompt(backend);
    m_runs.clear();
    return true;
}

bool MissionWalk::take_gate(PlzaBackend& backend, const ScreenObservation& look, const CityRoute& route){
    if (!look.events.has(ScreenEvent::INTERACT_PROMPT)){
        return false;
    }
    const std::optional<CityPoint> gate = m_map.gate_on(route, GATE_PROMPT_REACH);
    if (!gate){
        return false;
    }
    const CityPoint here = m_map.player();
    auto tried = std::find_if(m_gates.begin(), m_gates.end(), [&](const GateTried& other){
        return distance(other.gate, *gate) < 5;
    });
    if (tried == m_gates.end()){
        tried = m_gates.insert(m_gates.end(), GateTried{*gate, 0, here});
    }
    //  From the other side now: it did open.
    if (m_map.across_gate(*gate, tried->from, here)){
        tried->times = 0;
    }
    tried->from = here;
    if (++tried->times > MOST_TIMES_AT_GATE){
        backend.log_detail("[Pilot] This gate does not open: another way.");
        m_map.close_gate(*gate);
        return false;
    }
    backend.log_detail("[Pilot] Through the gate of a zone: A.");
    press_through_prompt(backend);
    m_runs.clear();
    return true;
}

std::optional<CityPoint> MissionWalk::next_place_around_goal(){
    const CityPoint& goal = *m_goal.place();
    while (m_places_tried < std::size(RINGS) * PLACES_PER_RING){
        const size_t place = m_places_tried++;
        //  135 degrees on each time: all sides early.
        const double degrees = (double)(place % PLACES_PER_RING) * 135;
        const CityPoint point = moved(goal, degrees, RINGS[place / PLACES_PER_RING]);
        const MinimapGround ground = m_map.ground(point);
        if (ground == MinimapGround::BUILDING || ground == MinimapGround::OUTSIDE || ground == MinimapGround::WATER || m_map.blocked(point)){
            continue;
        }
        return point;
    }
    return std::nullopt;
}

void MissionWalk::run(PlzaBackend& backend, double camera_degrees, double degrees, double metres){
    const double stick = turn_between(camera_degrees, degrees);
    double run_metres = RUN_SLICE_METRES;
    if (metres > RUN_SLICE_METRES * 1.5){
        backend.stick(stick, RUN_SLICE, /*release=*/0ms, StoryPace::RUN);
    }else{
        //  The last metres at a walk, or the player runs past it.
        run_metres = std::clamp(metres, 0.7, 2.5);
        backend.stick(stick, Milliseconds((int64_t)(run_metres / WALK_SPEED * 1000)), /*release=*/100ms, StoryPace::WALK);
    }
    m_runs.push_back(Run{degrees, run_metres, m_map.player()});
    constexpr size_t MOST = 20;
    if (m_runs.size() > MOST){
        m_runs.pop_front();
    }
}

bool MissionWalk::stuck() const{
    if (m_runs.empty()){
        return false;
    }
    const CityPoint here = m_map.player();
    //  From the last run back, until they should have covered some ground.
    constexpr double ENOUGH = 6;
    //  To and fro as well, when that goes on.
    constexpr double ENOUGH_TO_AND_FRO = 36;
    const bool last_went = distance(m_runs.back().from, here) > m_runs.back().metres / 2;
    double asked = 0;
    double farthest = 0;
    for (auto run = m_runs.rbegin(); run != m_runs.rend(); ++run){
        asked += run->metres;
        farthest = std::max(farthest, distance(run->from, here));
        if (!last_went && asked >= ENOUGH && asked - run->metres < ENOUGH && distance(run->from, here) < 1.6){
            return true;
        }
        if (asked >= ENOUGH_TO_AND_FRO){
            return farthest < 5;
        }
    }
    return false;
}

//  The mission may stand on the other side of the building: the more often the
//  player ran into something near it, the longer the way around may be.
double MissionWalk::wall_at_goal() const{
    constexpr double NEAR = 14;
    constexpr double MOST = 90;
    double cost = CityMap::WALL_AT_GOAL;
    for (const CityPoint& place : m_stuck_at){
        if (distance(place, *m_goal.place()) < NEAR){
            cost *= 2;
        }
    }
    return std::min(cost, MOST);
}

CityRoute MissionWalk::way_to(const CityPoint& aim, bool anew){
    //  A guess can lie in the middle of any building.
    constexpr double GUESS_RADIUS = 40;
    const double radius = m_goal.exact() ? CityMap::GOAL_RADIUS : GUESS_RADIUS;
    constexpr Milliseconds AGAIN = 3s;
    if (!anew && m_searched && distance(m_searched->aim, aim) < 5 && m_now - m_searched->when < AGAIN){
        CityRoute route = m_map.route_to(aim, wall_at_goal(), radius, m_searched->next);
        if (m_searched->next == RouteSearch::NARROW || route.through_walls == 0){
            return route;
        }
    }
    CityRoute route = m_map.route_to(aim, wall_at_goal(), radius);
    m_searched.reset();
    if (route.wide || route.through_walls > 0){
        m_searched = Searched{aim, m_now, route.through_walls > 0 ? RouteSearch::NARROW : RouteSearch::WIDE};
    }
    return route;
}

void MissionWalk::step_back(PlzaBackend& backend, double camera_degrees){
    const CityPoint here = m_map.player();
    const double degrees = m_runs.back().degrees;
    //  At the same place again: what stands there is wider than thought.
    size_t before = 0;
    for (const CityPoint& place : m_stuck_at){
        before += distance(place, here) < 4;
    }
    m_stuck_at.push_back(here);
    m_map.block(here, degrees, /*half_width=*/std::min(1.2 + 0.7 * (double)before, 10.0));
    backend.log_detail(std::format(
        "[Pilot] Something stands in the way at {} degrees, {} times now: around it.",
        (int)std::lround(degrees), m_stuck_at.size()
    ));
    backend.stick(turn_between(camera_degrees, degrees + 180), /*duration=*/400ms, /*release=*/100ms, StoryPace::RUN);
    m_runs.clear();
}


void MissionWalk::start_walk(){
    m_runs.clear();
    m_start.reset();
    m_looks_without_map = 0;
    m_strange_look = false;
    m_saw_map = false;
}

std::optional<WalkOutcome> MissionWalk::look_around(PlzaBackend& backend, Look& look){
    backend.scope().throw_if_cancelled();
    look.screen = backend.observe();
    look.view.reset();
    m_now = look.screen.when;
    m_start = m_start.value_or(m_now);
    if (look.screen.events.has(ScreenEvent::SWITCH_HOME_MENU)){
        return Pokemon::game_not_running_failure();
    }
    if (look.screen.events.has(ScreenEvent::BATTLE_STARTED)){
        return WalkEnd::BATTLE;
    }
    if (SCENE_BUSY.matches(look.screen) || look.screen.events.has(ScreenEvent::CHOICE_BOX)){
        return WalkEnd::BUSY;
    }

    look.view = m_minimap(look.screen);
    if (!look.view){
        if (++m_looks_without_map >= LOOKS_WITHOUT_MAP){
            return WalkEnd::NO_MAP;
        }
        backend.wait(LOOK_AGAIN);
        return std::nullopt;
    }
    m_looks_without_map = 0;
    m_saw_map = true;

    const bool map_was_empty = m_map.empty();
    CityPoint run;
    if (!m_runs.empty()){
        run = moved({0, 0}, m_runs.back().degrees, m_runs.back().metres);
    }
    if (!m_map.add(*look.view, run)){
        //  Once can be the first moment of a fade: that is no reason to forget
        //  the city.
        if (!m_strange_look){
            m_strange_look = true;
            look.view.reset();
            backend.wait(LOOK_AGAIN);
            return std::nullopt;
        }
        backend.log_detail("[Pilot] Another part of the city: a new map.");
        m_map.clear();
        (void)m_map.add(*look.view);
        m_map_number++;
        m_goal.clear();
        m_runs.clear();
        m_roamed.clear();
        m_roam_aim.reset();
        forget_tries();
    }else if (map_was_empty){
        m_runs.clear();
    }
    m_strange_look = false;
    return std::nullopt;
}


WalkOutcome MissionWalk::walk(PlzaBackend& backend){
    start_walk();
    size_t without_marker = 0;
    std::string last_line;
    Look look;
    while (true){
        if (std::optional<WalkOutcome> end = look_around(backend, look)){
            return std::move(*end);
        }
        if (m_now - *m_start > WALK_LIMIT){
            return StoryFailure{.code = "walk_too_long", .detail = "not at the mission after 15 minutes"};
        }
        const std::optional<MinimapView>& view = look.view;
        if (!view){
            continue;
        }

        if (view->mission){
            without_marker = 0;
            if (m_goal.see(m_map.player(), *view->mission)){
                m_runs.clear();
                m_map.unblock_all();
                m_map.open_gates();     //  By the talk that moved the mission.
                forget_tries();
            }
        }else if (!m_goal.place() || distance(m_map.player(), *m_goal.place()) > PROMPT_REACH){
            if (++without_marker >= LOOKS_WITHOUT_MARKER){
                return WalkEnd::NO_MARKER;
            }
            if (!m_goal.place()){
                backend.wait(LOOK_AGAIN);
                continue;
            }
        }

        if (take_prompt(backend, look.screen)){
            return WalkEnd::TALKED;
        }

        const CityPoint here = m_map.player();
        const CityPoint goal = *m_goal.place();
        const std::optional<double> looks = camera(backend, *view);
        if (!looks){
            backend.wait(LOOK_AGAIN);
            continue;
        }

        const bool stopped = stuck();
        const CityPoint aim = m_place_around.value_or(goal);
        const bool arrived = m_goal.exact() && distance(here, aim) < AT_PLACE;
        const bool stopped_near = stopped && m_goal.exact() && (m_place_around || distance(here, goal) < 4);
        if (stopped_near){
            step_back(backend, *looks);
            //  Another way to the same place first.
            if (++m_stuck_near < 4 && way_to(aim, /*anew=*/true).through_walls == 0){
                continue;
            }
        }
        if (arrived || stopped_near){
            m_stuck_near = 0;
            m_runs.clear();
            m_place_around = next_place_around_goal();
            if (!m_place_around && !m_walls_forgotten_around){
                //  Once more, without what stood in the way: people walk on.
                m_walls_forgotten_around = true;
                m_map.unblock_all();
                m_stuck_at.clear();
                m_talks.clear();
                m_places_tried = 0;
                m_place_around = next_place_around_goal();
            }
            if (!m_place_around){
                return StoryFailure{.code = "nothing_at_mission", .detail =
                    "the player stands where the mission is on the minimap, and there is nothing to talk to or to enter: it may be above or below"
                };
            }
            continue;
        }

        const CityRoute route = way_to(aim, /*anew=*/stopped);
        if (stopped){
            if (take_gate(backend, look.screen, route) || take_prompt_in_the_way(backend, look.screen)){
                continue;
            }
            if (route.through_walls > 0){
                if (m_walls_forgotten < 2 && !m_stuck_at.empty()){
                    //  What was run into may have been a person who is gone now.
                    m_walls_forgotten++;
                    m_map.unblock_all();
                    m_stuck_at.clear();
                }else if (++m_stuck_without_way > MOST_STUCK_WITHOUT_WAY){
                    return StoryFailure{.code = "no_way_to_mission", .detail = std::format(
                        "the minimap shows no open way to the mission, {} from here", metres_text(distance(here, goal))
                    )};
                }
            }
            if (m_stuck_at.size() > MOST_TIMES_STUCK){
                return StoryFailure{.code = "no_way_to_mission", .detail = std::format(
                    "stuck {} times on the way to the mission, {} from here", m_stuck_at.size(), metres_text(distance(here, goal))
                )};
            }
            step_back(backend, *looks);
            continue;
        }

        if (take_gate(backend, look.screen, route)){
            continue;
        }

        std::string line = std::format(
            "[Pilot] {} to the mission{}", metres_text(std::round(route.length / 10) * 10), m_goal.exact() ? "" : " (a guess)"
        );
        if (line != last_line){
            backend.log_detail(line);
            last_line = std::move(line);
        }
        const CityPoint next = m_map.next_on(route, AHEAD);
        run(backend, *looks, bearing(here, next), distance(here, next));
    }
}



WalkOutcome MissionWalk::roam(PlzaBackend& backend, MinimapGround ground, Milliseconds limit){
    //  Far enough to come past somebody, near enough to know the way.
    constexpr double LEAST = 25;
    constexpr double LEAST_IN_SMALL_PLACE = 8;
    constexpr double APART = 12;
    constexpr size_t REMEMBERED = 12;
    constexpr size_t MOST_TIMES_STUCK_THERE = 3;
    constexpr Milliseconds LONGEST = 5min;

    start_walk();
    size_t stuck_there = 0;
    size_t without_aim = 0;
    const auto next_aim = [&]{
        if (m_roam_aim){
            m_roamed.push_back(m_roam_aim->place);
            if (m_roamed.size() > REMEMBERED){
                m_roamed.erase(m_roamed.begin());
            }
        }
        m_roam_aim.reset();
        stuck_there = 0;
    };

    Look look;
    while (true){
        if (std::optional<WalkOutcome> end = look_around(backend, look)){
            return std::move(*end);
        }
        if (m_now - *m_start > limit){
            return WalkEnd::TIME_OVER;
        }
        if (!look.view){
            continue;
        }
        const CityPoint here = m_map.player();
        const std::optional<double> looks = camera(backend, *look.view);
        if (!looks){
            backend.wait(LOOK_AGAIN);
            continue;
        }

        if (stuck()){
            step_back(backend, *looks);
            if (++stuck_there >= MOST_TIMES_STUCK_THERE){
                next_aim();
            }
            continue;
        }
        if (m_roam_aim && (
            distance(here, m_roam_aim->place) < 4 || m_map.ground(m_roam_aim->place) != ground || m_now - m_roam_aim->since > LONGEST
        )){
            next_aim();
        }
        if (!m_roam_aim){
            //  The one farthest from where it has been; of those alike, the nearest.
            std::vector<CityPoint> places = m_map.places_on(ground, LEAST, APART);
            if (places.empty()){
                places = m_map.places_on(ground, LEAST_IN_SMALL_PLACE, APART / 2);
            }
            double best = -1;
            for (const CityPoint& place : places){
                double away = 60;
                for (const CityPoint& before : m_roamed){
                    away = std::min(away, distance(place, before));
                }
                if (away > best){
                    best = away;
                    m_roam_aim = RoamAim{place, m_now};
                }
            }
            if (!m_roam_aim){
                if (++without_aim >= LOOKS_WITHOUT_MARKER){
                    return WalkEnd::NOWHERE;
                }
                m_map.unblock_all();
                backend.wait(LOOK_AGAIN);
                continue;
            }
            without_aim = 0;
        }

        const CityRoute route = m_map.route_to(m_roam_aim->place);
        if (route.through_walls > 0){
            next_aim();
            continue;
        }
        if (take_gate(backend, look.screen, route)){
            continue;
        }
        const CityPoint next = m_map.next_on(route, AHEAD);
        run(backend, *looks, bearing(here, next), distance(here, next));
    }
}


} // namespace PokemonLZA
} // namespace NintendoSwitch
} // namespace PokemonAutomation
