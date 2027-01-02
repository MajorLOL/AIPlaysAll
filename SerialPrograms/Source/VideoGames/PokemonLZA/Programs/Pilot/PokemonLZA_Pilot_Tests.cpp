/*  PokemonLZA - Story pilot Tests
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 *  The pilot plays in made-up cities (PokemonLZA_PilotCity), with things in
 *  the way that the minimap does not show.
 *
 */

#include <chrono>
#include <cmath>
#include <cstdint>
#include <format>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <variant>
#include <vector>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "PokemonLZA_MenuMemory.h"
#include "PokemonLZA_MissionWalk.h"
#include "PokemonLZA_PilotCity.h"
#include "PokemonLZA_Pilot_Tests.h"
#include "PokemonLZA_StoryPilot.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{

using namespace std::chrono_literals;


namespace{

class PilotTest : public UnitTest{
public:
    using Check = UnitTestResult (*)(CancellableScope& scope);
    PilotTest(const std::string& name, Check check)
        : UnitTest("PokemonLZA::Pilot - " + name)
        , m_check(check)
    {}
    virtual UnitTestResult run(Logger&, CancellableScope& scope) const override{
        return m_check(scope);
    }
private:
    Check m_check;
};


std::string end_of(const WalkOutcome& outcome){
    if (const Pokemon::StoryFailure* failure = std::get_if<Pokemon::StoryFailure>(&outcome)){
        return failure->code + ": " + failure->detail;
    }
    return std::format("end {}", (int)std::get<WalkEnd>(outcome));
}

UnitTestResult walk_to_mission(PilotCityOptions options, CancellableScope& scope){
    PilotCityGame game(options, scope);
    MissionWalk walk([&](const ScreenObservation&){ return game.minimap(); });
    const CityPoint start = game.player();
    //  A gate's fade ends a walk, and so does a talk at one that was no mission.
    for (int c = 0; c < 60; c++){
        const WalkOutcome outcome = walk.walk(game);
        if (game.missions_done() == 1){
            const CityPoint& here = walk.map().player();
            const double off = distance({start.east + here.east, start.south + here.south}, game.player());
            if (walk.map_number() == 0 && off > 5){
                return std::format("at the mission, but {:.0f} m from where the player should be on the map", off);
            }
            return true;
        }
        const WalkEnd* end = std::get_if<WalkEnd>(&outcome);
        if (end == nullptr || (*end != WalkEnd::BUSY && *end != WalkEnd::TALKED)){
            return std::format("{}, {:.0f} m from the mission", end_of(outcome), distance(game.player(), game.mission()));
        }
        game.wait(300ms);
    }
    return "not there after 60 walks";
}

UnitTestResult walk_in_open_streets(CancellableScope& scope){
    return walk_to_mission({.seed = 3, .clutter = 0, .far = 150}, scope);
}
UnitTestResult walk_around_things(CancellableScope& scope){
    return walk_to_mission({.seed = 5, .clutter = 0.6, .far = 200, .camera_reads = 0.9}, scope);
}
UnitTestResult walk_slowly(CancellableScope& scope){
    return walk_to_mission({.seed = 8, .clutter = 0.4, .far = 150, .camera_reads = 0.7, .speed = 5}, scope);
}
UnitTestResult walk_through_gates(CancellableScope& scope){
    return walk_to_mission({.seed = 13, .clutter = 0.4, .zones = 3, .far = 150, .camera_reads = 0.9}, scope);
}
UnitTestResult walk_around_a_building(CancellableScope& scope){
    return walk_to_mission({.seed = 18, .clutter = 0.4, .zones = 3, .far = 150, .camera_reads = 0.9}, scope);
}

//  Farther than the search looks at every metre, with the mission next to a
//  border whose gates are a long way off.
UnitTestResult walk_far(CancellableScope& scope){
    for (const uint32_t seed : {108u, 121u, 280u}){
        const UnitTestResult result = walk_to_mission({
            .seed = seed, .clutter = 0.2, .zones = 5, .far = 250, .camera_reads = 0.9, .edges_off = 0.4, .border_missed = 0.1, .strange_looks = 0.01,
        }, scope);
        if (result.result != UnitTestResult::PASSED){
            return std::format("seed {}: {}", seed, result.message);
        }
    }
    return true;
}

MinimapView view_of(const std::function<MinimapGround(int east, int south)>& city, int east, int south){
    MinimapView view;
    for (int down = -MinimapView::RADIUS; down <= MinimapView::RADIUS; down++){
        for (int right = -MinimapView::RADIUS; right <= MinimapView::RADIUS; right++){
            if (std::hypot(right, down) <= MinimapView::RADIUS){
                view.ground[(size_t)(down + MinimapView::RADIUS) * MinimapView::SIDE + (size_t)(right + MinimapView::RADIUS)] =
                    city(east + right, south + down);
            }
        }
    }
    return view;
}

//  A border of one metre with a gate straight ahead, on a way of any length.
UnitTestResult gate_ahead(CancellableScope&){
    for (int border = 3; border <= 6; border++){
        for (const int far : {100, 250, 500, 900}){
            CityMap map;
            MinimapView view = view_of([&](int, int south){
                return south == -border ? MinimapGround::FENCE : MinimapGround::STREET;
            }, 0, 0);
            view.gates.push_back({0, -(double)border});
            (void)map.add(view);
            const CityRoute route = map.route_to({0, -(double)far});
            if (!map.gate_on(route, 6) || route.through_walls > 0){
                return std::format("the gate {} m ahead was not found on the way to a mission {} m away", border, far);
            }
        }
    }
    return true;
}

//  At a gate the border has an opening that reads as street. When it does not
//  open, that is no way through either, also from right before it.
UnitTestResult gate_with_opening(CancellableScope&){
    constexpr int BORDER = -8;
    CityMap map;
    const auto look = [&](int south){
        MinimapView view = view_of([&](int east, int metre){
            return metre == BORDER && std::abs(east) > 1 ? MinimapGround::FENCE : MinimapGround::STREET;
        }, 0, south);
        view.gates.push_back({0, (double)(BORDER - south)});
        return view;
    };
    (void)map.add(look(0));
    const CityPoint goal{0, -30};
    const auto goes_through = [&]{
        const CityRoute route = map.route_to(goal);
        return route.through_walls == 0 && route.length < 40;
    };
    if (!goes_through() || !map.gate_on(map.route_to(goal), 12)){
        return "the gate is not on the way";
    }
    map.close_gate({0, BORDER});
    for (int south = 0; south > BORDER; south--){
        if (south < 0 && !map.add(look(south), {0, -1})){
            return "lost on the way to the gate";
        }
        if (goes_through()){
            return std::format("the way goes through the closed gate from {} m before it", south - BORDER);
        }
    }
    map.open_gates();
    if (!goes_through()){
        return "the gate stays closed";
    }
    return true;
}

//  The search looks at every second metre of a long way. A lane of a few metres
//  must not come and go with where the player stands.
UnitTestResult steady_way(CancellableScope&){
    const auto city = [](int east, int south){
        const bool lane = std::abs(east + 9) <= 1 || std::abs(east - 35) <= 3;
        return south < -30 && south > -45 && !lane ? MinimapGround::BUILDING : MinimapGround::STREET;
    };
    CityMap map;
    (void)map.add(view_of(city, 0, 0));
    const CityPoint goal{10, -200};
    std::optional<double> before;
    for (int c = 0; c < 8; c++){
        const double length = map.route_to(goal).length;
        if (before && std::abs(length - *before) > 4){
            return std::format("a way of {:.0f} m, and a metre farther on one of {:.0f} m", *before, length);
        }
        before = length;
        if (!map.add(view_of(city, -c - 1, 0), {-1, 0})){
            return "lost on the way";
        }
    }
    return true;
}

//  A border that runs aslant has cells that touch at their corners only.
UnitTestResult no_way_through_a_border(CancellableScope&){
    CityMap map;
    MinimapView view = view_of([&](int east, int south){
        return east + south == 8 ? MinimapGround::FENCE : MinimapGround::STREET;
    }, 0, 0);
    view.gates.push_back({30, -22});
    (void)map.add(view);
    const CityRoute route = map.route_to({14, 14});
    if (route.through_walls > 0){
        return "the way goes through the border";
    }
    if (!map.gate_on(route, 1000)){
        return std::format("the way of {:.0f} m does not go through the gate", route.length);
    }
    return true;
}

//  The only way across is farther off than the search looks at first.
UnitTestResult long_way_round(CancellableScope&){
    const auto city = [](int east, int south){
        if (south > 30 || east < -15 || east > 45){
            return MinimapGround::OUTSIDE;
        }
        const bool river = east >= 10 && east <= 20 && south > -200;
        return river ? MinimapGround::WATER : MinimapGround::STREET;
    };
    CityMap map;
    for (int south = 0; south >= -210; south -= 5){
        if (!map.add(view_of(city, 0, south), {0, -5})){
            return "lost on the way there";
        }
    }
    for (int south = -210; south <= 0; south += 5){
        if (!map.add(view_of(city, 0, south), {0, 5})){
            return "lost on the way back";
        }
    }
    const CityRoute route = map.route_to({30, 0});
    if (route.through_walls > 0 || route.length < 300){
        return std::format("a way of {:.0f} m, {:.0f} m of them through water", route.length, route.through_walls);
    }
    return true;
}

UnitTestResult mission_on_a_roof(CancellableScope& scope){
    PilotCityGame game({.seed = 4, .clutter = 0.2, .far = 80, .out_of_reach = true}, scope);
    MissionWalk walk([&](const ScreenObservation&){ return game.minimap(); });
    const WalkOutcome outcome = walk.walk(game);
    const Pokemon::StoryFailure* failure = std::get_if<Pokemon::StoryFailure>(&outcome);
    if (failure == nullptr || failure->code != "nothing_at_mission"){
        return end_of(outcome) + " instead of nothing_at_mission";
    }
    return true;
}


struct Played{
    PilotProgress progress;
    Pokemon::StoryFailure end;
    size_t places = 0;
    size_t lost = 0;
    size_t flights = 0;
    size_t bought = 0;
    size_t guest_talks = 0;
    Milliseconds time = Milliseconds(0);
    Milliseconds longest_room = Milliseconds(0);
};

Played play(const PilotCityOptions& options, CancellableScope& scope, const PilotStory& story = {}){
    Played played;
    PilotCityGame game(options, scope);
    StoryPilot pilot(PilotHooks{
        .minimap = [&](const ScreenObservation&){ return game.minimap(); },
        .marker = [&](const ScreenObservation&){ return game.marker(); },
        .attack = [&]{ return game.attack(); },
        .turn_on_guidance = [&]{
            if (game.missions_done() == options.missions){
                return Guidance::NO_MISSION;
            }
            const bool on = game.guided();
            game.turn_on_guidance();
            return on ? Guidance::IS_ON : Guidance::TURNED_ON;
        },
        .fly_to_center = [&](bool){ return game.fly_to_center(); },
        .fly_to_battle_zone = [&]{
            played.flights++;
            return game.fly_to_battle_zone();
        },
    }, story);
    played.end = pilot.play(game);
    played.progress = pilot.progress();
    played.places = game.missions_done();
    played.lost = game.battles_lost();
    played.bought = game.bought();
    played.guest_talks = game.guest_talks();
    played.time = game.time();
    played.longest_room = game.longest_room();
    return played;
}

UnitTestResult check_story(const Played& played, size_t places, size_t missions){
    if (played.end.code != "no_mission_left"){
        return std::format("{}: {}, at place {} of {}", played.end.code, played.end.detail, played.places, places);
    }
    if (played.places != places || played.progress.missions != missions){
        return std::format(
            "{} places and {} missions, not {} and {}", played.places, played.progress.missions, places, missions
        );
    }
    return true;
}

using Scene = PilotScene;

UnitTestResult story_with_talks(CancellableScope& scope){
    const Played played = play({
        .seed = 2, .clutter = 0.3, .missions = 3,
        .scenes = {
            {{Scene::TEXT, 3}, {Scene::MENU, 2, 0}, {Scene::TEXT, 2}, {Scene::FADE, 10}, {Scene::COMPLETE, 1}, {Scene::TEXT, 2}},
            {{Scene::TEXT, 2}, {Scene::MENU, 3, 1}, {Scene::TEXT, 2}, {Scene::FILM, 40}, {Scene::CARD, 3}, {Scene::COMPLETE, 1}},
            {{Scene::TEXT, 1}, {Scene::COMPLETE, 1}},
        },
        .far = 80,
    }, scope);
    return check_story(played, 3, 3);
}

UnitTestResult story_with_battles(CancellableScope& scope){
    const Played played = play({
        .seed = 6, .clutter = 0.3, .missions = 2,
        .scenes = {
            {{Scene::TEXT, 2}, {Scene::BATTLE, 8}, {Scene::TEXT, 2}, {Scene::COMPLETE, 1}},
            {{Scene::FILM, 12}, {Scene::BATTLE, 40, 30}, {Scene::FADE, 10}, {Scene::TEXT, 4}, {Scene::COMPLETE, 1}},
        },
        .wild = 0.01, .far = 80,
    }, scope);
    if (played.lost == 0){
        return "no battle was lost: the test tells nothing about the menu after it";
    }
    return check_story(played, 2, 2);
}

UnitTestResult story_inside(CancellableScope& scope){
    const std::vector<std::vector<Scene>> scenes{
        {{Scene::FADE, 12}, {Scene::ROOM, 9}, {Scene::TEXT, 4}, {Scene::FADE, 12}, {Scene::COMPLETE, 1}, {Scene::LOSE_GUIDE}},
    };
    for (double marker : {1.0, 0.0}){
        const Played played = play({
            .seed = 9, .clutter = 0.3, .missions = 2, .scenes = scenes, .far = 80, .room_marker = marker,
        }, scope);
        if (UnitTestResult result = check_story(played, 2, 2); result.result != UnitTestResult::PASSED){
            return std::format("{} the marker: {}", marker > 0 ? "with" : "without", result.message);
        }
    }
    return true;
}

UnitTestResult story_around_a_desk(CancellableScope& scope){
    for (const double marker : {1.0, 0.75}){
        const Played played = play({
            .seed = 2, .clutter = 0.1, .missions = 6,
            .scenes = {
                {{Scene::FADE, 12}, {Scene::ROOM, 9}, {Scene::TEXT, 4}, {Scene::FADE, 12}, {Scene::COMPLETE, 1}},
                {{Scene::FADE, 12}, {Scene::ROOM, 14}, {Scene::TEXT, 4}, {Scene::FADE, 12}, {Scene::COMPLETE, 1}},
            },
            .far = 30, .room_marker = marker, .desk = true,
        }, scope);
        if (played.longest_room > 60s){
            return std::format("{} seconds in a room, with the marker in {:.0f}% of the looks", played.longest_room / 1s, 100 * marker);
        }
        if (UnitTestResult result = check_story(played, 6, 6); result.result != UnitTestResult::PASSED){
            return std::format("the marker in {:.0f}% of the looks: {}", 100 * marker, result.message);
        }
    }
    return true;
}

//  Longer inside than it may look for the way through one room.
UnitTestResult story_through_many_rooms(CancellableScope& scope){
    std::vector<Scene> building;
    for (int room = 0; room < 16; room++){
        building.push_back({Scene::FADE, 12});
        building.push_back({Scene::ROOM, 14});
        building.push_back({Scene::TEXT, 2});
    }
    building.push_back({Scene::COMPLETE, 1});
    const Played played = play({
        .seed = 5, .clutter = 0.1, .missions = 1, .scenes = {building}, .far = 30, .room_marker = 0,
    }, scope, PilotStory{.loads_save = true});
    if (played.progress.recoveries > 0){
        return "it gave up on the way through the building";
    }
    return check_story(played, 1, 1);
}

UnitTestResult story_past_other_guests(CancellableScope& scope){
    size_t talks = 0;
    for (uint32_t seed : {3, 9, 12}){
        const Played played = play({
            .seed = seed, .clutter = 0.3, .missions = 2,
            .scenes = {{{Scene::FADE, 12}, {Scene::ROOM, 12}, {Scene::TEXT, 4}, {Scene::FADE, 12}, {Scene::COMPLETE, 1}}},
            .far = 80, .seller = true,
        }, scope);
        if (UnitTestResult result = check_story(played, 2, 2); result.result != UnitTestResult::PASSED){
            return std::format("seed {}: {}", seed, result.message);
        }
        if (played.guest_talks > 12){
            return std::format("seed {}: {} talks with somebody in the way", seed, played.guest_talks);
        }
        talks += played.guest_talks;
    }
    return talks > 0 ? UnitTestResult(true) : UnitTestResult("nobody was in the way: the test tells nothing");
}

UnitTestResult story_with_royale(CancellableScope& scope){
    const Played played = play({
        .seed = 4, .clutter = 0.3, .missions = 2,
        .scenes = {
            {{Scene::TEXT, 2}, {Scene::TICKET, 4}},
            {{Scene::TEXT, 1}, {Scene::COMPLETE, 1}},
        },
        .far = 80,
    }, scope);
    if (played.progress.royale_battles < 4 || played.flights == 0){
        return std::format("{} battles of the Royale after {} flights", played.progress.royale_battles, played.flights);
    }
    return check_story(played, 2, 1);
}


//  A nurse's menu comes back until B, and behind one of its rows is a shop.
UnitTestResult story_with_a_seller(CancellableScope& scope){
    for (uint32_t seed : {2, 7}){
        const Played played = play({
            .seed = seed, .clutter = 0.3, .missions = 3,
            .scenes = {{{Scene::TEXT, 2}, {Scene::MENU, 2, 0}, {Scene::SHOP}, {Scene::TEXT, 1}, {Scene::COMPLETE, 1}}},
            .far = 60, .seller = true,
        }, scope);
        if (played.bought > 0){
            return std::format("seed {}: {} things bought", seed, played.bought);
        }
        if (UnitTestResult result = check_story(played, 3, 3); result.result != UnitTestResult::PASSED){
            return std::format("seed {}: {}", seed, result.message);
        }
    }
    return true;
}

UnitTestResult story_given_up(const PilotCityOptions& options, const std::string& code, Milliseconds most, CancellableScope& scope){
    const Played played = play(options, scope);
    if (played.end.code != code || played.time > most){
        return std::format("{} after {} minutes: {}", played.end.code, played.time / 1min, played.end.detail);
    }
    return true;
}

//  The latest save is loaded after the first failure: that comes before all that
//  takes long, and after it everything else is tried.
UnitTestResult story_to_load_again(const PilotCityOptions& options, const std::string& code, CancellableScope& scope){
    const Played first = play(options, scope, PilotStory{.loads_save = true});
    if (first.end.code != code || first.end.repeats || first.flights > 0 || first.time > 30min){
        return std::format(
            "{} after {} minutes and {} flights to a Battle Zone{}",
            first.end.code, first.time / 1min, first.flights, first.end.repeats ? ", which a load does not help" : ""
        );
    }
    const Played second = play(options, scope, PilotStory{.loads_save = true, .loaded = true});
    if (second.end.code != code || second.time < first.time + 10min){
        return std::format("{} minutes, and {} after only {} minutes after the load", first.time / 1min, second.end.code, second.time / 1min);
    }
    return true;
}

UnitTestResult story_loaded_on_a_roof(CancellableScope& scope){
    return story_to_load_again({.seed = 4, .clutter = 0.2, .far = 80, .out_of_reach = true}, "nothing_at_mission", scope);
}

UnitTestResult story_loaded_without_marker(CancellableScope& scope){
    return story_to_load_again({
        .seed = 4, .clutter = 0.2, .missions = 2, .scenes = {{{Scene::TICKET, 4}}}, .far = 80, .always_day = true,
    }, "no_mission_marker", scope);
}

UnitTestResult story_on_a_roof(CancellableScope& scope){
    return story_given_up({.seed = 4, .clutter = 0.2, .far = 80, .out_of_reach = true}, "nothing_at_mission", 90min, scope);
}

UnitTestResult story_without_night(CancellableScope& scope){
    return story_given_up({
        .seed = 4, .clutter = 0.2, .missions = 2, .scenes = {{{Scene::TICKET, 4}}}, .far = 80, .always_day = true,
    }, "no_mission_marker", 90min, scope);
}


UnitTestResult menu_first_row_first(CancellableScope&){
    MenuMemory menus;
    const WallClock start{};
    const PilotMenu yes_no{.rows = 2, .picture = {}};
    //  The same question straight back: the first press may have been lost,
    //  then B, then the other row.
    const int first = menus.choose(yes_no, start, false);
    const int second = menus.choose(yes_no, start + 2s, false);
    const int third = menus.choose(yes_no, start + 4s, false);
    const int fourth = menus.choose(yes_no, start + 6s, false);
    if (first != 0 || second != 0 || third != MenuMemory::LEAVE || fourth != 1){
        return std::format("rows {}, {}, {}, {}, not 0, 0, B, 1", first, second, third, fourth);
    }
    return true;
}

UnitTestResult menu_that_comes_back(CancellableScope&){
    MenuMemory menus;
    const WallClock start{};
    const PilotMenu nurse{.rows = 3, .picture = {}};
    const int first = menus.choose(nurse, start, false);
    menus.went_on();
    const int second = menus.choose(nurse, start + 9s, false);
    menus.something_happened();
    const int later = menus.choose(nurse, start + 20s, false);
    const int goods = menus.choose({.rows = 8, .picture = {}}, start + 40s, false);
    if (first != 0 || second != MenuMemory::LEAVE || later != 0 || goods != MenuMemory::LEAVE){
        return std::format("rows {}, {}, {} and {}, not 0, B, 0 and B", first, second, later, goods);
    }
    return true;
}

//  "1F / 2F / Never mind", the same on every floor: the mission is on the third.
UnitTestResult menu_of_an_elevator(CancellableScope&){
    MenuMemory menus;
    const WallClock start{};
    const PilotMenu floors{.rows = 3, .picture = {}};
    std::string rows;
    for (int ride = 0; ride < 6; ride++){
        const int row = menus.choose(floors, start + ride * 2min, false);
        menus.went_on();
        menus.something_happened();
        rows += std::format("{} ", row);
    }
    if (rows != "0 0 1 1 0 0 "){
        return "rows " + rows;
    }
    //  The rows of "Try again?" stay what they are, however many battles are lost.
    menus.clear();
    for (int battle = 0; battle < 6; battle++){
        const int row = menus.choose(floors, start + 1h + battle * 2min, false);
        menus.went_on();
        menus.battle_happened();
        if (row != 0){
            return std::format("row {} after {} lost battles", row, battle);
        }
    }
    return true;
}

UnitTestResult menu_after_lost_battle(CancellableScope&){
    MenuMemory menus;
    const WallClock start{};
    //  "Restart battle / Continue with previous progress / Give up".
    if (const int row = menus.choose({.rows = 3, .picture = {}}, start, true); row != 1){
        return std::format("row {} of 3, not 1", row);
    }
    //  "Restart battle / Give up".
    if (const int row = menus.choose({.rows = 2, .picture = {}}, start + 1min, true); row != 0){
        return std::format("row {} of 2, not 0", row);
    }
    return true;
}


//  The lines of sight from two sides cross at the mission.
UnitTestResult goal_from_directions(CancellableScope&){
    MissionGoal goal;
    const CityPoint mission{300, -200};
    for (int step = 0; step <= 40; step++){
        const CityPoint player{0, -4.0 * step};
        const double degrees = bearing(player, mission);
        const CityPoint rim = moved({0, 0}, degrees, 60);
        goal.see(player, MinimapMission{.east = rim.east, .south = rim.south, .on_map = false});
    }
    if (!goal.place() || distance(*goal.place(), mission) > 15){
        return goal.place()
            ? std::format("({:.0f}, {:.0f}), not (300, -200)", goal.place()->east, goal.place()->south)
            : std::string("no place");
    }
    return true;
}

} // namespace


void add_tests_Pilot(UnitTestDatabase& database){
    database.add<PilotTest>("walk in open streets", walk_in_open_streets);
    database.add<PilotTest>("walk around what the minimap does not show", walk_around_things);
    database.add<PilotTest>("walk slowly, with the camera often unread", walk_slowly);
    database.add<PilotTest>("walk through the gates of zones", walk_through_gates);
    database.add<PilotTest>("walk around a building with the mission behind it", walk_around_a_building);
    database.add<PilotTest>("walk far, with borders that do not read everywhere", walk_far);
    database.add<PilotTest>("a gate ahead is on the way however far that goes", gate_ahead);
    database.add<PilotTest>("a gate with an opening, open and closed", gate_with_opening);
    database.add<PilotTest>("the same way a metre farther on", steady_way);
    database.add<PilotTest>("no way through a border that runs aslant", no_way_through_a_border);
    database.add<PilotTest>("a long way round is found", long_way_round);
    database.add<PilotTest>("a mission on a roof is given up", mission_on_a_roof);
    database.add<PilotTest>("a story of talks and menus", story_with_talks);
    database.add<PilotTest>("a story of battles, one of them lost", story_with_battles);
    database.add<PilotTest>("a story inside a building", story_inside);
    database.add<PilotTest>("a story inside with somebody in the way", story_past_other_guests);
    database.add<PilotTest>("a story inside around a desk", story_around_a_desk);
    database.add<PilotTest>("a story inside through many rooms", story_through_many_rooms);
    database.add<PilotTest>("a story that waits for the Z-A Royale", story_with_royale);
    database.add<PilotTest>("a story with a seller beside each mission", story_with_a_seller);
    database.add<PilotTest>("a story with its mission on a roof loads the save first", story_loaded_on_a_roof);
    database.add<PilotTest>("a story without a marker loads the save first", story_loaded_without_marker);
    database.add<PilotTest>("a story with its mission on a roof stops", story_on_a_roof);
    database.add<PilotTest>("a story that waits for a night that does not come stops", story_without_night);
    database.add<PilotTest>("menu: first row first", menu_first_row_first);
    database.add<PilotTest>("menu: one that comes back is left", menu_that_comes_back);
    database.add<PilotTest>("menu: of an elevator", menu_of_an_elevator);
    database.add<PilotTest>("menu: after a lost battle", menu_after_lost_battle);
    database.add<PilotTest>("where directions from two sides cross", goal_from_directions);
}



} // namespace PokemonLZA
} // namespace NintendoSwitch
} // namespace PokemonAutomation
