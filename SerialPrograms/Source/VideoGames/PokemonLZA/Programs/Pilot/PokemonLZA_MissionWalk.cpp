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
#include "PokemonLZA_LumioseMap.h"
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
    m_expected = false;
    m_crossed = false;
    m_sightings.clear();
    m_strange_looks = 0;
}

void MissionGoal::set(const CityPoint& place){
    clear();
    m_place = place;
    m_exact = true;
}

void MissionGoal::shift(const CityPoint& corner){
    const auto shifted = [&](CityPoint& place){
        place.east += corner.east;
        place.south += corner.south;
    };
    if (m_place){
        shifted(*m_place);
    }
    for (Sighting& sighting : m_sightings){
        shifted(sighting.from);
    }
}

//  Where the lines of sight cross: the place with the least distance to all.
void MissionGoal::guess(const CityPoint& player, double degrees){
    double metres = FIRST_GUESS;
    m_crossed = false;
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
            m_crossed = metres > 0 && metres < FARTHEST;
        }
    }
    m_place = moved(player, degrees, std::clamp(metres, RIM_METRES + 5, FARTHEST));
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
        m_expected = false;
        m_crossed = false;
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
    guess(player, degrees);
    m_expected = false;
    return first || !fits;
}

void MissionGoal::expect(const CityPoint& player, const std::vector<CityPoint>& places){
    if (m_exact || m_sightings.empty()){
        return;
    }
    //  The marker stands within some metres of the place that is known.
    constexpr double BESIDE = 6;
    constexpr double DEGREES_OFF = 3;
    const auto points_to = [](const Sighting& sighting, const CityPoint& place){
        const double metres = std::max(distance(sighting.from, place), 1.0);
        const double off = DEGREES_OFF + std::atan(BESIDE / metres) * 180 / std::numbers::pi;
        return metres >= RIM_METRES - BESIDE - 2 &&
            std::abs(turn_between(sighting.degrees, bearing(sighting.from, place))) <= off;
    };
    for (const CityPoint& place : places){
        if (distance(player, place) >= RIM_METRES - BESIDE - 2 &&
            std::all_of(m_sightings.begin(), m_sightings.end(), [&](const Sighting& sighting){ return points_to(sighting, place); })
        ){
            m_place = place;
            m_expected = true;
            return;
        }
    }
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
//  This near to the player their arrow may lie over the marker.
constexpr double MARKER_HIDES = 4.5;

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


MissionWalk::MissionWalk(MinimapLook minimap, const LumioseMap* city)
    : m_minimap(std::move(minimap))
    , m_city(city)
    , m_map_number(city ? 1 : 0)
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

void MissionWalk::forget_steps(){
    m_runs.clear();
    m_roamed.clear();
    m_roam_aim.reset();
    m_located.clear();
    forget_tries();
}

void MissionWalk::new_goal(){
    m_errand.reset();
    m_goal.clear();
    m_runs.clear();
    m_map.unblock_all();
    m_map.open_gates();
    forget_tries();
}


void MissionWalk::find_in_city(PlzaBackend& backend, const MinimapView& view){
    if (!m_city){
        return;
    }
    if (m_looks_until_locate > 0){
        m_looks_until_locate--;
        return;
    }
    //  A look at the whole city takes some 10 ms.
    constexpr size_t LOOKS_BETWEEN = 6;
    constexpr size_t LOOKS_BETWEEN_IN_CITY = 40;
    const bool in_city = m_map.in_city();
    m_looks_until_locate = in_city ? LOOKS_BETWEEN_IN_CITY : LOOKS_BETWEEN;

    //  A street without a corner in sight looks like others. Then looks from
    //  some metres apart have to name places as far apart.
    constexpr double FAIR = 0.8;
    constexpr double GOOD = 0.86;
    constexpr double MUCH_BETTER = 0.10;
    const std::optional<LumioseMap::Located> located = m_city->locate(view);
    if (!located || located->fit < FAIR){
        return;
    }
    const CityPoint here = m_map.player();
    constexpr double WRONG = 15;
    if (in_city && distance(located->place, here) < WRONG){
        m_located.clear();
        return;
    }
    const int weight = located->fit >= GOOD && located->fit - located->next_fit >= MUCH_BETTER ? 3 : located->certain() ? 2 : 1;
    constexpr double SAME = 6;
    constexpr double APART = 6;
    if (!m_located.empty()){
        const Located& last = m_located.back();
        const CityPoint expected{last.in_city.east + here.east - last.on_map.east, last.in_city.south + here.south - last.on_map.south};
        if (distance(expected, located->place) > SAME){
            m_located.clear();
        }else if (distance(last.on_map, here) < APART && weight <= last.weight){
            return;     //  The same look again: it says nothing new.
        }
    }
    m_located.push_back(Located{here, located->place, weight});
    int sum = 0;
    for (const Located& one : m_located){
        sum += one.weight;
    }
    //  Less sure than before, once the player's place was known already.
    if (sum < (in_city ? 4 : 3)){
        m_looks_until_locate = LOOKS_BETWEEN;
        return;
    }

    const CityPoint place = located->place;
    backend.log_detail(std::format(
        "[Pilot] The player is at ({}, {}) in the city{}.",
        (int)std::lround(place.east), (int)std::lround(place.south), in_city ? ", not where it was thought" : ""
    ));
    if (in_city){
        m_goal.clear();
    }else{
        m_goal.shift({place.east - here.east, place.south - here.south});
    }
    m_map.start_in_city(*m_city, place);
    (void)m_map.add(view);
    if (m_errand){
        m_goal.set(*m_errand);
    }
    forget_steps();
}

bool MissionWalk::find_again(PlzaBackend& backend, const MinimapView& view){
    if (!m_city){
        return false;
    }
    const std::optional<LumioseMap::Located> located = m_city->locate(view);
    if (!located || !located->certain()){
        return false;
    }
    backend.log_detail(std::format(
        "[Pilot] The player is at ({}, {}) in the city now.",
        (int)std::lround(located->place.east), (int)std::lround(located->place.south)
    ));
    if (m_map.in_city()){
        m_map.set_player(located->place);
    }else{
        m_map.start_in_city(*m_city, located->place);
        m_goal.clear();
    }
    (void)m_map.add(view);
    if (m_errand){
        m_goal.set(*m_errand);
    }
    forget_steps();
    return true;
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

void MissionWalk::see_mission(const CityPoint& player, const std::optional<MinimapMission>& mission){
    constexpr size_t GONE = 3;
    if (!mission){
        if (++m_looks_without >= GONE){
            m_seen.clear();
        }
        return;
    }
    m_looks_without = 0;
    (void)m_seen.see(player, *mission);
    m_seen.expect(player, m_expected);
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
    //  Up a ladder is no way through the streets.
    constexpr double AT_LADDER = 3;
    const auto at = [&](const CityPoint& place){ return distance(place, here) < AT_LADDER; };
    if (m_map.in_city() && (
        std::any_of(m_city->ladders().begin(), m_city->ladders().end(), [&](const LumioseMap::Ladder& ladder){ return at(ladder.place); }) ||
        std::any_of(m_city->holovators().begin(), m_city->holovators().end(), at)
    )){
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
    const double radius = m_goal.exact() || m_goal.known() ? CityMap::GOAL_RADIUS : GUESS_RADIUS;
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
        if (!find_again(backend, *look.view)){
            backend.log_detail("[Pilot] Another part of the city: a new map.");
            m_map.clear();
            (void)m_map.add(*look.view);
            m_map_number++;
            m_goal.clear();
            forget_steps();
            m_looks_until_locate = 0;
        }
    }else{
        if (map_was_empty){
            m_runs.clear();
        }
        find_in_city(backend, *look.view);
    }
    m_strange_look = false;
    return std::nullopt;
}


WalkOutcome MissionWalk::walk(PlzaBackend& backend){
    if (m_errand){
        new_goal();     //  The place it went to is not the mission's.
    }
    return go(backend, nullptr, /*talk=*/true, /*reach=*/0);
}

WalkOutcome MissionWalk::walk_to(PlzaBackend& backend, const CityPoint& place, bool talk, double reach){
    if (!m_map.in_city()){
        constexpr Milliseconds LIMIT = 90s;
        const WalkOutcome outcome = roam(backend, MinimapGround::STREET, LIMIT, /*until_in_city=*/true);
        const WalkEnd* const end = std::get_if<WalkEnd>(&outcome);
        if (end && (*end == WalkEnd::TIME_OVER || *end == WalkEnd::NOWHERE)){
            return StoryFailure{.code = "place_unknown", .detail = "the minimap does not tell where in the city the player is"};
        }
        if (!end || *end != WalkEnd::ARRIVED){
            return outcome;
        }
    }
    constexpr double SAME_PLACE = 1;
    if (!m_errand || distance(*m_errand, place) > SAME_PLACE){
        new_goal();
        m_errand = place;
    }
    m_goal.set(place);
    return go(backend, &place, talk, reach);
}

bool MissionWalk::mission_is_at(PlzaBackend& backend, const CityPoint& place){
    //  The marker stands within some metres of the place that is known.
    constexpr double BESIDE = 12;
    constexpr double DEGREES_OFF = 8;
    //  A marker that reads wrong once is not another mission.
    constexpr size_t MOST_LOOKS = 4;
    start_walk();
    Look look;
    for (size_t c = 0; c < MOST_LOOKS; c++){
        if (look_around(backend, look)){
            return true;
        }
        if (!look.view || !look.view->mission || !m_map.in_city()){
            backend.wait(LOOK_AGAIN);
            continue;
        }
        const MinimapMission& mission = *look.view->mission;
        const CityPoint here = m_map.player();
        const double metres = distance(here, place);
        const bool fits = mission.on_map
            ? distance({here.east + mission.east, here.south + mission.south}, place) <= BESIDE
            : metres >= RIM_METRES - BESIDE &&
                std::abs(turn_between(mission.bearing(), bearing(here, place)))
                    <= DEGREES_OFF + std::atan(BESIDE / metres) * 180 / std::numbers::pi;
        if (fits){
            return true;
        }
    }
    return false;
}

WalkOutcome MissionWalk::go(PlzaBackend& backend, const CityPoint* errand, bool talk, double reach){
    //  This near to a place, and it goes no further: that will do.
    constexpr double NEARLY_THERE = 2.5;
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

        if (errand && !m_map.in_city()){
            return WalkEnd::BUSY;   //  Somewhere else suddenly.
        }
        if (errand){
            m_goal.set(*errand);
            see_mission(m_map.player(), view->mission);
        }else if (view->mission){
            without_marker = 0;
            if (m_goal.see(m_map.player(), *view->mission)){
                m_runs.clear();
                m_map.unblock_all();
                m_map.open_gates();     //  By the talk that moved the mission.
                forget_tries();
            }
        }else if (!m_goal.place() || distance(m_map.player(), *m_goal.place()) > MARKER_HIDES){
            if (++without_marker >= LOOKS_WITHOUT_MARKER){
                return WalkEnd::NO_MARKER;
            }
            if (!m_goal.place()){
                backend.wait(LOOK_AGAIN);
                continue;
            }
        }

        if (!errand && m_map.in_city()){
            m_goal.expect(m_map.player(), m_expected);
            if (m_known_way && m_known_way(*m_goal.place(), /*sure=*/m_goal.exact() || m_goal.known())){
                return WalkEnd::KNOWN_WAY;
            }
        }

        if (talk && take_prompt(backend, look.screen)){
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
        if (!talk && distance(here, goal) < (stopped ? NEARLY_THERE : AT_PLACE)){
            m_runs.clear();
            return WalkEnd::ARRIVED;
        }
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
            if (take_gate(backend, look.screen, route)){
                continue;
            }
            if (take_prompt_in_the_way(backend, look.screen)){
                if (talk && distance(here, goal) < reach && PROMPT_TAKEN.matches(backend.observe())){
                    return WalkEnd::TALKED;
                }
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



WalkOutcome MissionWalk::roam(PlzaBackend& backend, MinimapGround ground, Milliseconds limit, bool until_in_city){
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
        if (until_in_city && m_map.in_city()){
            return WalkEnd::ARRIVED;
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
