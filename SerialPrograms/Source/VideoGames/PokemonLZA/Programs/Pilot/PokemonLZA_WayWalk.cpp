/*  PokemonLZA - Ways that are no streets
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 */

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <format>
#include <limits>
#include <numbers>
#include <optional>
#include <utility>
#include <variant>
#include "CommonTools/ScreenEvents/ScreenEventTypes.h"
#include "NintendoSwitch/Controllers/NintendoSwitch_ControllerButtons.h"
#include "VideoGames/PokemonLZA/Programs/AutoStory/Actions/PokemonLZA_AutoStoryWalks.h"
#include "VideoGames/PokemonLZA/Programs/AutoStory/PokemonLZA_AutoStoryScreenPredicates.h"
#include "PokemonLZA_LumioseMap.h"
#include "PokemonLZA_WayWalk.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{

using namespace std::chrono_literals;
using Pokemon::StoryFailure;
using Pokemon::StoryPace;
using Kind = PlanStep::Kind;


namespace{

//  From this far beside its line the player is still on the way.
constexpr double BESIDE_WAY = 4;
//  At the top of a ladder the player stands so far from its foot.
constexpr double LADDER_DEPTH = 3;
//  From here the moves reach what is to break. It also stops the player.
constexpr double STRIKES_FROM = 3.5;

double turn_between(double from, double to){
    return std::remainder(to - from, 360.0);
}

double distance_to_line(const CityPoint& place, const CityPoint& from, const CityPoint& to){
    const double east = to.east - from.east;
    const double south = to.south - from.south;
    const double length = east * east + south * south;
    const double part = length == 0 ? 0 : std::clamp(
        ((place.east - from.east) * east + (place.south - from.south) * south) / length, 0.0, 1.0
    );
    return distance(place, {from.east + east * part, from.south + south * part});
}

CityPoint end_of(const PlanStep& step){
    return step.kind == Kind::CLIMB ? moved(step.place, step.degrees, LADDER_DEPTH) : step.place;
}

bool arrived(const WalkOutcome& outcome){
    const WalkEnd* const end = std::get_if<WalkEnd>(&outcome);
    return end && *end == WalkEnd::ARRIVED;
}

bool blocked(const WalkOutcome& outcome){
    const StoryFailure* const failure = std::get_if<StoryFailure>(&outcome);
    return failure && failure->code == "way_blocked";
}

bool leads_up(Kind kind){
    return kind == Kind::CLIMB || kind == Kind::LIFT || kind == Kind::ROOF;
}

bool street_at(const LumioseMap& city, const CityPoint& place){
    const MinimapGround ground = city.ground((int)std::lround(place.east), (int)std::lround(place.south));
    return ground == MinimapGround::STREET || ground == MinimapGround::GRASS || ground == MinimapGround::ZONE;
}

bool roof_at(const LumioseMap& city, const CityPoint& place){
    const int east = (int)std::lround(place.east);
    const int south = (int)std::lround(place.south);
    return city.ground(east, south) == MinimapGround::BUILDING && !city.passage(east, south);
}

//  Roofs all the way from one place to the other.
bool one_roof(const LumioseMap& city, const CityPoint& from, const CityPoint& to){
    constexpr size_t WIDEST_GAP = 2;
    size_t gap = 0;
    for (double metres = 1; metres < distance(from, to); metres++){
        gap = roof_at(city, moved(from, bearing(from, to), metres)) ? 0 : gap + 1;
        if (gap > WIDEST_GAP){
            return false;
        }
    }
    return true;
}

} // namespace


std::vector<PlanWay> ways_over_roofs(const LumioseMap& city, const CityPoint& goal, size_t most){
    constexpr double REACH = 70;
    struct Up{
        PlanStep step;
        double metres;
    };
    std::vector<Up> ups;
    if (!roof_at(city, goal)){
        return {};
    }
    const auto add = [&](const PlanStep& step){
        const CityPoint top = end_of(step);
        const double metres = distance(top, goal);
        if (metres <= REACH && one_roof(city, top, goal)){
            ups.push_back({step, metres});
        }
    };
    for (const LumioseMap::Ladder& ladder : city.ladders()){
        if (ladder.degrees){
            add(PlanStep{.kind = Kind::CLIMB, .place = ladder.place, .degrees = *ladder.degrees});
        }
    }
    for (const CityPoint& holovator : city.holovators()){
        add(PlanStep{.kind = Kind::LIFT, .place = holovator});
    }
    std::sort(ups.begin(), ups.end(), [](const Up& a, const Up& b){
        return a.metres < b.metres;
    });
    std::vector<PlanWay> ways;
    for (size_t c = 0; c < std::min(most, ups.size()); c++){
        ways.push_back({ups[c].step, PlanStep{.kind = Kind::ROOF, .place = goal}});
    }
    return ways;
}


std::vector<Lane> lanes_of(const StoryPlan& plan, const LumioseMap& city){
    std::vector<Lane> lanes;
    const auto add = [&](const Lane& lane){
        if (lane.size() < 2 || std::find(lanes.begin(), lanes.end(), lane) != lanes.end()){
            return;
        }
        const std::optional<LumioseMap::Yard> yard = city.yard(lane.back());
        if (yard ? !yard->has(lane.front()) : roof_at(city, lane.back())){
            lanes.push_back(lane);
        }
    };
    for (const PlanPart& part : plan.parts()){
        for (const PlanWay& way : part.ways){
            Lane lane;
            for (const PlanStep& step : way){
                if (step.kind == Kind::WALK){
                    add(lane);
                    lane = {step.place};
                }else if (step.kind == Kind::LINE || step.kind == Kind::HIT){
                    lane.push_back(step.place);
                }else{
                    break;
                }
            }
            add(lane);
        }
    }
    return lanes;
}


WayWalk::WayWalk(MissionWalk& walk, WayHooks hooks, std::vector<Lane> lanes)
    : m_walk(walk)
    , m_hooks(std::move(hooks))
    , m_lanes(std::move(lanes))
{}

bool WayWalk::on_roof() const{
    return m_walk.m_map.building_around(1) == 1 || (m_up && m_walk.m_map.building_around(2) > 0);
}

bool WayWalk::prompt_shows(PlzaBackend& backend){
    return backend.observe().events.has(ScreenEvent::INTERACT_PROMPT);
}


std::optional<size_t> WayWalk::step_after(const PlanWay& way, const Left& left) const{
    //  A battle moves the player some steps.
    constexpr double SAME_PLACE = 8;
    const CityPoint& here = m_walk.m_map.player();
    if (left.way != &way || (m_up && !on_roof())){
        return std::nullopt;
    }
    if (left.step == way.size() || left.step == 0){
        return distance(here, left.place) <= SAME_PLACE ? std::optional<size_t>(left.step) : std::nullopt;
    }
    const PlanStep& now = way[left.step];
    const CityPoint from = end_of(way[left.step - 1]);
    if (distance(here, left.place) > SAME_PLACE && distance_to_line(here, from, now.place) > BESIDE_WAY){
        return std::nullopt;
    }
    if (now.kind == Kind::CLIMB){
        const double metres = distance(here, now.place);
        const bool at_top = metres * std::cos(turn_between(now.degrees, bearing(now.place, here)) * std::numbers::pi / 180) >= LADDER_DEPTH - 1;
        return at_top ? left.step + 1 : left.step;
    }
    if (now.kind == Kind::GLIDE && distance(here, now.place) < distance(from, now.place) / 2){
        return left.step + 1;
    }
    return left.step;
}

size_t WayWalk::step_to_go_on_with(const PlanWay& way, const CityPoint& goal) const{
    constexpr double AT_THE_END = 12;
    const CityPoint& here = m_walk.m_map.player();
    const bool roof = on_roof();
    //  Before a ladder, a lift or something to break the player stands beside the
    //  line of the step after it as well.
    for (size_t c = way.size(); roof && c-- > 1;){
        const PlanStep& now = way[c];
        const double metres = distance(here, now.place);
        const double beyond = metres * std::cos(turn_between(
            now.kind == Kind::CLIMB ? now.degrees : bearing(end_of(way[c - 1]), now.place), bearing(now.place, here)
        ) * std::numbers::pi / 180);
        if ((now.kind == Kind::CLIMB && metres <= BESIDE_WAY && beyond < LADDER_DEPTH - 1) ||
            (now.kind == Kind::LIFT && metres <= 2) ||
            (now.kind == Kind::HIT && metres <= STRIKES_FROM + 1 && beyond < 0)
        ){
            return c;
        }
    }
    if (roof && distance(here, goal) <= AT_THE_END && roof_at(*m_walk.m_city, goal) && one_roof(*m_walk.m_city, here, goal)){
        return way.size();
    }
    if (!roof){
        const std::optional<LumioseMap::Yard> yard = m_walk.m_city->yard(here);
        if (yard && yard->has(goal)){
            return way.size();
        }
    }
    for (size_t c = way.size(); c-- > 1;){
        const Kind kind = way[c].kind;
        //  In a street only one that the way came down to is another than the first.
        //  What was broken can lie over a street now, like a bridge.
        const bool bridge = m_up && way[c - 1].kind == Kind::HIT;
        const bool possible = roof || bridge ? kind != Kind::WALK : (kind == Kind::WALK || kind == Kind::LINE) &&
            std::any_of(way.begin(), way.begin() + (ptrdiff_t)c, [](const PlanStep& before){
                return before.kind == Kind::DROP || before.kind == Kind::GLIDE;
            });
        if (possible && distance_to_line(here, end_of(way[c - 1]), way[c].place) <= BESIDE_WAY){
            return c;
        }
    }
    //  A glide or a fight ended beside the way: straight back to it.
    constexpr double BACK_TO_WAY = 25;
    for (size_t c = way.size(); roof && c-- > 1;){
        if (way[c].kind == Kind::ROOF && distance(here, way[c].place) <= BACK_TO_WAY && one_roof(*m_walk.m_city, here, way[c].place)){
            return c;
        }
    }
    return 0;
}

std::optional<Lane> WayWalk::lane_here(const CityPoint& to) const{
    constexpr double BESIDE_LANE = 5;
    if (m_lanes.empty() || !m_walk.m_map.in_city()){
        return std::nullopt;
    }
    const CityPoint& here = m_walk.m_map.player();
    if (on_roof()){
        if (m_up){
            return std::nullopt;
        }
        for (const Lane& lane : m_lanes){
            for (size_t c = lane.size(); c-- > 1;){
                const auto beside = [&](const CityPoint& place){
                    return distance_to_line(place, lane[c - 1], lane[c]) <= BESIDE_LANE;
                };
                if (beside(here)){
                    return beside(to)
                        ? std::nullopt
                        : std::optional<Lane>(Lane(lane.begin(), lane.begin() + (ptrdiff_t)c));
                }
            }
        }
        return std::nullopt;
    }
    const std::optional<LumioseMap::Yard> yard = m_walk.m_city->yard(here);
    if (!yard || yard->has(to)){
        return std::nullopt;
    }
    const Lane* nearest = nullptr;
    for (const Lane& lane : m_lanes){
        if (yard->has(lane.back()) && !yard->has(lane.front()) &&
            (!nearest || distance(here, lane.back()) < distance(here, nearest->back()))
        ){
            nearest = &lane;
        }
    }
    return nearest ? std::optional<Lane>(*nearest) : std::nullopt;
}

std::optional<WalkOutcome> WayWalk::leave_lane(PlzaBackend& backend, const CityPoint& to){
    if (!lane_here(to)){
        return std::nullopt;
    }
    //  A flight can have come in between.
    MissionWalk::Look look;
    m_walk.start_walk();
    if (std::optional<WalkOutcome> end = m_walk.look_around(backend, look)){
        return end;
    }
    const std::optional<Lane> lane = lane_here(to);
    if (!lane){
        return std::nullopt;
    }
    backend.log_detail("[Pilot] Out again the way it came in.");
    const bool in_yard = !on_roof();
    for (size_t c = lane->size(); c-- > 0;){
        WalkOutcome outcome = in_yard && c + 1 == lane->size()
            ? m_walk.walk_to(backend, (*lane)[c], /*talk=*/false)
            : run_straight(backend, (*lane)[c], On::ANYTHING, /*reach=*/1.5);
        if (!arrived(outcome)){
            return outcome;
        }
    }
    return std::nullopt;
}


WalkOutcome WayWalk::walk(PlzaBackend& backend, const PlanWay& way, const CityPoint& goal, bool talk){
    MissionWalk::Look look;
    m_walk.start_walk();
    if (std::optional<WalkOutcome> end = m_walk.look_around(backend, look)){
        return std::move(*end);
    }

    const std::optional<Left> left = std::exchange(m_left, std::nullopt);
    const auto interrupted_at = [&](size_t at, WalkOutcome outcome){
        const WalkEnd* const end = std::get_if<WalkEnd>(&outcome);
        if (end && (*end == WalkEnd::BATTLE || *end == WalkEnd::BUSY) && m_walk.m_map.in_city()){
            m_left = Left{&way, at, m_walk.m_map.player()};
        }
        return outcome;
    };
    size_t step = 0;
    if (m_walk.m_map.in_city()){
        //  A lost battle ends at a Pokemon Center.
        constexpr double SOMEWHERE_ELSE = 60;
        if (left && distance(m_walk.m_map.player(), left->place) > SOMEWHERE_ELSE){
            m_up = false;
        }
        const std::optional<size_t> on_with = left ? step_after(way, *left) : std::nullopt;
        step = on_with ? *on_with : step_to_go_on_with(way, goal);
        if (step == 0){
            m_up = m_up && on_roof();
            if (std::optional<WalkOutcome> between = leave_lane(backend, goal)){
                return std::move(*between);
            }
        }
        if (step == 0 && on_roof()){
            WalkOutcome down = leave_roof(backend);
            if (!arrived(down)){
                return down;
            }
        }
    }
    bool up = m_walk.m_map.in_city() && on_roof();
    for (; step < way.size(); step++){
        const PlanStep& now = way[step];
        backend.log_detail(std::format("[Pilot] Step {} of {} of the way.", step + 1, way.size()));
        WalkOutcome outcome = WalkEnd::ARRIVED;
        switch (now.kind){
        case Kind::WALK:
            outcome = m_walk.walk_to(backend, now.place, /*talk=*/false);
            break;
        case Kind::LINE:
            if (step == 0){
                outcome = m_walk.walk_to(backend, now.place, /*talk=*/false);
            }else{
                outcome = run_straight(backend, now.place, On::ANYTHING, /*reach=*/1.5);
            }
            break;
        case Kind::ROOF:
            outcome = run_straight(backend, now.place, On::ROOF, /*reach=*/1.5);
            break;
        case Kind::DROP:
            outcome = run_straight(backend, now.place, On::ANYTHING, /*reach=*/2.5);
            break;
        case Kind::CLIMB:
            outcome = climb(backend, now);
            break;
        case Kind::LIFT:
            outcome = ride_lift(backend, now);
            break;
        case Kind::GLIDE:
            outcome = glide(backend, now);
            break;
        case Kind::HIT:
            outcome = strike(backend, now);
            break;
        case Kind::PRESS:
            outcome = press_at(backend, now.place);
            break;
        }
        if (!arrived(outcome)){
            return interrupted_at(step, std::move(outcome));
        }
        //  By the way and not by the map: the end of a way may be at the edge.
        m_up = leads_up(now.kind) || ((now.kind == Kind::DROP || now.kind == Kind::GLIDE) && roof_at(*m_walk.m_city, now.place)) ||
            (m_up && now.kind != Kind::WALK && on_roof());
        up = m_up || on_roof();
    }
    return interrupted_at(way.size(),
        !up ? m_walk.walk_to(backend, goal, talk) :
        talk ? talk_at(backend, goal, m_up) :
        run_straight(backend, goal, On::ROOF, /*reach=*/3)
    );
}


WalkOutcome WayWalk::leave_roof(PlzaBackend& backend){
    const LumioseMap& city = *m_walk.m_city;
    const CityPoint here = m_walk.m_map.player();
    constexpr int REACH = 45;
    std::optional<CityPoint> street;
    for (int down = -REACH; down <= REACH; down++){
        for (int right = -REACH; right <= REACH; right++){
            const CityPoint place{here.east + right, here.south + down};
            if (street_at(city, place) && (!street || distance(here, place) < distance(here, *street))){
                street = place;
            }
        }
    }
    if (!street){
        return StoryFailure{.code = "way_blocked", .detail = "no street near this roof"};
    }
    m_up = false;
    backend.log_detail("[Pilot] On a roof beside the way: down to the street.");
    return run_straight(backend, moved(*street, bearing(here, *street), 2), On::ANYTHING, /*reach=*/2);
}


WalkOutcome WayWalk::run_straight(PlzaBackend& backend, const CityPoint& place, On on, double reach){
    constexpr size_t MOST_TIMES_STUCK = 5;
    constexpr size_t LOOKS_OFF_ROOF = 2;
    constexpr Milliseconds LIMIT = 90s;
    m_walk.start_walk();
    std::optional<CityPoint> from;
    size_t times_stuck = 0;
    size_t looks_off_roof = 0;
    bool was_on_roof = false;
    MissionWalk::Look look;
    while (true){
        if (std::optional<WalkOutcome> end = m_walk.look_around(backend, look)){
            return std::move(*end);
        }
        if (!look.view){
            continue;
        }
        if (!m_walk.m_map.in_city()){
            return WalkEnd::BUSY;
        }
        const CityPoint here = m_walk.m_map.player();
        from = from.value_or(here);
        if (distance(here, place) <= reach){
            m_walk.m_runs.clear();
            return WalkEnd::ARRIVED;
        }
        if (on == On::ROOF){
            was_on_roof = was_on_roof || on_roof();
            //  A plank over a street is a part of the way.
            const bool off = was_on_roof && m_walk.m_map.building_around(2) == 0 && distance_to_line(here, *from, place) > BESIDE_WAY;
            looks_off_roof = off ? looks_off_roof + 1 : 0;
            if (looks_off_roof >= LOOKS_OFF_ROOF){
                m_up = false;
                return StoryFailure{.code = "fell_off", .detail = "the player fell off the roof"};
            }
        }
        const std::optional<double> looks = m_walk.camera(backend, *look.view);
        if (!looks){
            backend.wait(250ms);
            continue;
        }
        const double degrees = bearing(here, place);
        if (m_walk.stuck()){
            times_stuck++;
            if (times_stuck > MOST_TIMES_STUCK){
                m_up = m_walk.m_map.building_around(1) == 1;
                return StoryFailure{.code = "way_blocked", .detail = std::format(
                    "something stands in the way on the roof or in the lane, {} m before the next place", (int)std::lround(distance(here, place))
                )};
            }
            //  Around it, a little farther each time.
            m_walk.m_runs.clear();
            const double aside = times_stuck % 2 == 1 ? 80 : -80;
            m_walk.run(backend, *looks, degrees + aside, 1.0 + 0.5 * (double)times_stuck);
            m_walk.m_runs.clear();
            continue;
        }
        if (m_walk.m_now - *m_walk.m_start > LIMIT){
            return StoryFailure{.code = "way_blocked", .detail = "the next place of the way does not come nearer"};
        }
        m_walk.run(backend, *looks, degrees, distance(here, place));
    }
}

void WayWalk::face(PlzaBackend& backend, double degrees){
    MissionWalk::Look look;
    m_walk.start_walk();
    std::optional<double> looks;
    if (!m_walk.look_around(backend, look) && look.view){
        looks = m_walk.camera(backend, *look.view);
    }
    if (looks || m_walk.m_last_camera){
        backend.stick(turn_between(looks.value_or(m_walk.m_last_camera.value_or(0)), degrees), /*duration=*/250ms, /*release=*/250ms, StoryPace::WALK);
    }
}


WalkOutcome WayWalk::climb(PlzaBackend& backend, const PlanStep& step){
    WalkOutcome outcome = m_walk.m_map.in_city() && on_roof()
        ? run_straight(backend, step.place, On::ROOF, /*reach=*/1.2)
        : m_walk.walk_to(backend, step.place, /*talk=*/false);
    if (!arrived(outcome)){
        return outcome;
    }
    //  A scaffold has a ladder from each platform to the next.
    constexpr size_t MOST_LADDERS = 5;
    CityPoint foot = step.place;
    for (size_t ladder = 0; ladder < MOST_LADDERS; ladder++){
        bool prompt = false;
        outcome = find_ladder(backend, foot, step.degrees, prompt);
        if (!arrived(outcome)){
            return outcome;
        }
        if (!prompt){
            if (ladder > 0){
                return WalkEnd::ARRIVED;
            }
            return StoryFailure{.code = "ladder_not_found", .detail = "no prompt to climb along the wall"};
        }
        bool railing = false;
        outcome = climb_up(backend, foot, step.degrees, railing);
        if (!arrived(outcome) || !railing){
            return outcome;
        }
        foot = m_walk.m_map.player();
    }
    return WalkEnd::ARRIVED;
}

//  "Climb Up" shows only to who looks at the ladder. With the camera behind the
//  player, up on the stick is up the ladder.
WalkOutcome WayWalk::find_ladder(PlzaBackend& backend, const CityPoint& foot, double degrees, bool& prompt){
    constexpr double ASIDE[] = {0, 1.2, -1.2, 2.4, -2.4};
    for (const double metres : ASIDE){
        if (metres != 0){
            WalkOutcome outcome = run_straight(backend, moved(foot, degrees + 90, metres), On::ANYTHING, /*reach=*/0.9);
            if (!arrived(outcome) && !blocked(outcome)){
                return outcome;
            }
        }
        face(backend, degrees);
        backend.press(BUTTON_L, /*hold=*/100ms, /*release=*/400ms);
        prompt = step_along_until_prompt(backend, /*facing_degrees=*/0).has_value();
        if (prompt){
            break;
        }
    }
    return WalkEnd::ARRIVED;
}

WalkOutcome WayWalk::climb_up(PlzaBackend& backend, const CityPoint& foot, double degrees, bool& railing){
    //  The minimap does not move until the player steps off at the top. The
    //  highest ladders take some 8 seconds.
    constexpr size_t LONGEST_LADDER = 18;
    constexpr size_t MOST_SLICES = 36;
    constexpr size_t PRESS_AGAIN = 10;
    //  The platform of a scaffold is narrower than a roof: a railing or a wall
    //  stops the player on it.
    constexpr double NARROWEST = 1;
    constexpr size_t LOOKS_AT_RAILING = 5;
    backend.log_detail("[Pilot] Up the ladder.");
    press_through_prompt(backend);
    const CityPoint ahead = moved({0, 0}, degrees, 1);
    double last_depth = 0;
    size_t looks_at_railing = 0;
    MissionWalk::Look look;
    m_walk.start_walk();
    for (size_t slice = 1; slice <= MOST_SLICES; slice++){
        backend.stick(/*degrees=*/0, /*duration=*/450ms, /*release=*/0ms, StoryPace::WALK);
        m_walk.m_looks_without_map = 0;     //  It may be hidden on a ladder.
        if (std::optional<WalkOutcome> end = m_walk.look_around(backend, look)){
            return std::move(*end);
        }
        if (!look.view){
            continue;
        }
        const CityPoint& here = m_walk.m_map.player();
        const double depth = (here.east - foot.east) * ahead.east + (here.south - foot.south) * ahead.south;
        //  On the ladder the player already is some 1.5 m past its foot.
        looks_at_railing = slice > LONGEST_LADDER && depth >= NARROWEST && std::abs(depth - last_depth) < 0.3 ? looks_at_railing + 1 : 0;
        last_depth = depth;
        railing = looks_at_railing >= LOOKS_AT_RAILING;
        if (depth >= LADDER_DEPTH - 0.5 || railing){
            backend.wait(300ms);
            return WalkEnd::ARRIVED;
        }
        if (slice % PRESS_AGAIN == 0 && look.screen.events.has(ScreenEvent::INTERACT_PROMPT)){
            press_through_prompt(backend);
        }
    }
    return StoryFailure{.code = "way_blocked", .detail = "the player does not get up the ladder"};
}

WalkOutcome WayWalk::ride_lift(PlzaBackend& backend, const PlanStep& step){
    const bool roof = m_walk.m_map.in_city() && on_roof();
    WalkOutcome outcome = roof
        ? run_straight(backend, step.place, On::ROOF, /*reach=*/1.2)
        : m_walk.walk_to(backend, step.place, /*talk=*/false);
    if (!arrived(outcome)){
        return outcome;
    }
    constexpr double AROUND[] = {1.5, 2.5};
    constexpr double SIDES[] = {0, 90, 180, 270};
    bool prompt = prompt_shows(backend);
    for (const double metres : AROUND){
        for (const double degrees : SIDES){
            if (prompt){
                break;
            }
            outcome = run_straight(backend, moved(step.place, degrees, metres), On::ANYTHING, /*reach=*/1);
            if (!arrived(outcome) && !blocked(outcome)){
                return outcome;
            }
            prompt = prompt_shows(backend);
        }
    }
    if (!prompt){
        return StoryFailure{.code = "lift_not_working", .detail = "no prompt at the Holovator: it may still have to be repaired"};
    }
    backend.log_detail("[Pilot] Up with the Holovator.");
    press_through_prompt(backend);

    constexpr size_t MOST_LOOKS = 40;
    constexpr size_t FREE_LOOKS = 3;
    backend.wait(2500ms);
    size_t free = 0;
    for (size_t c = 0; c < MOST_LOOKS && free < FREE_LOOKS; c++){
        backend.wait(500ms);
        const ScreenObservation look = backend.observe();
        free = CONTROL_SHOWS.matches(look) && m_walk.m_minimap(look) ? free + 1 : 0;
    }
    backend.press(BUTTON_L, /*hold=*/100ms, /*release=*/300ms);
    m_walk.m_runs.clear();
    return WalkEnd::ARRIVED;
}

WalkOutcome WayWalk::glide(PlzaBackend& backend, const PlanStep& step){
    MissionWalk::Look look;
    m_walk.start_walk();
    std::optional<double> looks;
    constexpr size_t MOST_LOOKS = 8;
    for (size_t c = 0; c < MOST_LOOKS && !looks; c++){
        if (std::optional<WalkOutcome> end = m_walk.look_around(backend, look)){
            return std::move(*end);
        }
        if (look.view){
            looks = m_walk.camera(backend, *look.view);
        }
    }
    if (!looks){
        return WalkEnd::BUSY;
    }
    const CityPoint here = m_walk.m_map.player();
    const double degrees = bearing(here, step.place);
    const double metres = distance(here, step.place);
    //  Two and a half seconds for the glides that were timed. Rather too long
    //  than too short: the player runs on a little on the other side.
    constexpr double METRES_PER_SECOND = 6;
    const Milliseconds duration((int64_t)(std::clamp(metres / METRES_PER_SECOND + 0.6, 1.2, 7.0) * 1000));
    backend.log_detail(std::format("[Pilot] A glide of {} m.", (int)std::lround(metres)));
    if (m_hooks.glide){
        m_hooks.glide(turn_between(*looks, degrees), duration);
    }else{
        backend.stick(turn_between(*looks, degrees), duration, /*release=*/0ms, StoryPace::RUN);
    }
    backend.wait(600ms);
    m_walk.m_runs.push_back(MissionWalk::Run{degrees, metres, here});
    return run_straight(backend, step.place, On::ANYTHING, /*reach=*/3);
}

WalkOutcome WayWalk::press_at(PlzaBackend& backend, const CityPoint& place){
    WalkOutcome outcome = m_walk.m_map.in_city() && on_roof()
        ? run_straight(backend, place, On::ROOF, /*reach=*/1.2)
        : m_walk.walk_to(backend, place, /*talk=*/false);
    if (arrived(outcome)){
        backend.log_detail("[Pilot] A here.");
        backend.wait(500ms);
        press_through_prompt(backend);
        backend.wait(1000ms);
    }
    return outcome;
}

WalkOutcome WayWalk::strike(PlzaBackend& backend, const PlanStep& step){
    constexpr double FAR_ENOUGH = 7;
    WalkOutcome outcome = run_straight(backend, step.place, On::ANYTHING, STRIKES_FROM);
    if (!arrived(outcome) && !(blocked(outcome) && distance(m_walk.m_map.player(), step.place) < FAR_ENOUGH)){
        return outcome;
    }
    if (m_hooks.strike){
        face(backend, bearing(m_walk.m_map.player(), step.place));
        backend.press(BUTTON_L, /*hold=*/100ms, /*release=*/400ms);
        backend.log_detail("[Pilot] Moves against what stands in the way.");
        m_hooks.strike();
    }
    return WalkEnd::ARRIVED;
}


WalkOutcome WayWalk::talk_at(PlzaBackend& backend, const CityPoint& goal, bool roof){
    constexpr double RINGS[] = {0, 2, 3.5, 5};
    constexpr size_t PLACES_PER_RING = 8;
    for (const double metres : RINGS){
        for (size_t c = 0; c < (metres == 0 ? 1 : PLACES_PER_RING); c++){
            const CityPoint place = moved(goal, (double)c * 135, metres);
            if (roof && metres != 0 && street_at(*m_walk.m_city, place)){
                continue;
            }
            const WalkOutcome outcome = run_straight(backend, place, On::ROOF, /*reach=*/1.2);
            if (!arrived(outcome) && !blocked(outcome)){
                return outcome;
            }
            if (prompt_shows(backend)){
                backend.log_detail("[Pilot] An A prompt at the end of the way: A.");
                press_through_prompt(backend);
                if (PROMPT_TAKEN.matches(backend.observe())){
                    return WalkEnd::TALKED;
                }
            }
        }
    }
    return StoryFailure{.code = "nothing_at_mission", .detail =
        "the player stands at the end of the way, and there is nothing to talk to"
    };
}



} // namespace PokemonLZA
} // namespace NintendoSwitch
} // namespace PokemonAutomation
