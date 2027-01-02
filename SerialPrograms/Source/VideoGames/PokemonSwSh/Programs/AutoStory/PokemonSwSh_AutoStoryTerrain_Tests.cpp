/*  PokemonSwSh AutoStory: tests: the map that is learned while walking
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cmath>
#include <format>
#include <string>
#include <utility>
#include <vector>
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "PokemonSwSh_AutoStoryLearnedWays.h"
#include "PokemonSwSh_AutoStoryTerrain.h"
#include "PokemonSwSh_AutoStory_MadeUpGame.h"
#include "PokemonSwSh_AutoStory_Tests.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{

using namespace StoryTests;


namespace{


//
//  How far the player got
//

//  What the ground does for so long.
struct Stretch{
    double ms;
    GroundMotion motion;
};
constexpr GroundMotion going(double degrees){
    return GroundMotion{.response = 0.9, .speed = 0.2, .heading = degrees};
}
constexpr GroundMotion STANDING{.response = 0.9, .speed = 0.005};
constexpr GroundMotion NOT_CLEAR{.response = 0.1, .speed = 0.4, .heading = 77};

UnitTestResult check_odometer(CancellableScope&){
    struct Case{
        const char* name;
        double degrees;
        std::vector<Stretch> stretches;
        double x;
        double y;
        bool stalled = false;
        bool free_camera = false;
    };
    const std::vector<Case> cases{
        {"straight on", 0, {{2000, going(0)}}, 0, 2000},
        {"to the right", 90, {{2000, going(90)}}, 2000, 0},
        {"the way of the ground jitters", 90, {{1000, going(97)}, {1000, going(81)}}, 2000, 0},
        {"a moment that cannot be read", 0, {{1000, going(0)}, {200, NOT_CLEAR}, {800, going(0)}}, 0, 2000},
        {"to a wall", 0, {{1000, going(0)}, {600, STANDING}}, 0, 1000, true},
        {"to a wall in the middle of a frame", 0, {{1000, going(0)}, {40, {.response = 0.9, .speed = 0.05, .heading = 0}}, {600, STANDING}}, 0, 1010, true},
        {"at a wall from the start", 0, {{600, STANDING}}, 0, 0, true},
        {"a late start", 0, {{180, STANDING}, {1000, going(0)}}, 0, 1150},
        {"along a wall", 45, {{2000, going(90)}}, 1410, 0},
        {"a push that is too short to see", 180, {{100, STANDING}}, 0, -100},
        {"a free camera sees the ground go elsewhere", 0, {{2000, going(120)}}, 0, 2000, false, true},
    };
    std::string wrong;
    for (const Case& test : cases){
        StoryOdometer odometer(test.degrees, test.free_camera);
        double now = 5000;
        double end = now;
        for (const Stretch& stretch : test.stretches){
            end += stretch.ms;
            for (; now < end; now += 40){
                odometer.add(now, stretch.motion);
            }
        }
        odometer.finish(end - 5000);
        const StoryPlace walked = odometer.walked();
        if (std::hypot(walked.x - test.x, walked.y - test.y) > 110 || odometer.stalled() != test.stalled){
            wrong += std::format("{}: at {:.0f}, {:.0f}{}\n", test.name, walked.x, walked.y, odometer.stalled() ? " (stands)" : "");
        }
    }

    //  A frame comes 80 ms late, and the player started 100 ms late.
    StoryOdometer late(0, false, 80);
    for (int now = 0; now <= 1000; now += 40){
        late.add(now, now < 180 ? STANDING : going(0));
    }
    late.finish(1000);
    if (std::abs(late.walked().y - 900) > 30 || late.delay_ms() != 200){
        wrong += std::format("a late start that is known: {:.0f}\n", late.walked().y);
    }
    return wrong.empty() ? UnitTestResult(true) : UnitTestResult(wrong);
}


//
//  The map
//

StoryWayGoal goal_at(const StoryPlace& place){
    const StoryCell target = StoryTerrain::cell_at(place);
    return StoryWayGoal{
        .cost = [=](const StoryCell& cell){
            return cell == target ? std::optional<double>(0) : std::nullopt;
        },
        //  The ground without an end is not searched.
        .closed = [](const StoryCell& cell){
            return std::abs(cell.x) > 30 || std::abs(cell.y) > 30;
        },
    };
}
//  "0:3000 90:600": its pieces. "+" is a link.
std::string text_of(const std::optional<std::vector<StoryPiece>>& way){
    if (!way){
        return "none";
    }
    std::string ret;
    for (const StoryPiece& piece : *way){
        ret += std::format("{}{:.0f}:{:.0f}{}", ret.empty() ? "" : " ", piece.degrees, piece.ms, piece.link ? "+" : "");
    }
    return ret;
}

UnitTestResult check_map(CancellableScope&){
    std::string wrong;
    const auto expect = [&](const char* what, const std::string& got, const std::string& expected){
        if (got != expected){
            wrong += std::format("{}: {} instead of {}\n", what, got, expected);
        }
    };
    const StoryPlace start;
    const StoryPlace north{.x = 0, .y = 3000};

    StoryTerrain map;
    expect("over ground nobody knows", text_of(map.find_way(start, goal_at(north))), "0:3000");

    //  A wall half way, which the player stood against.
    const StoryPlace at_wall{.x = 0, .y = 1500};
    map.walk(start, at_wall);
    map.block(at_wall, 0, 3);
    const std::optional<std::vector<StoryPiece>> around = map.find_way(start, goal_at(north));
    if (!around || around->size() < 3){
        wrong += "no way around the wall: " + text_of(around) + "\n";
    }
    //  A person stood there, and is gone.
    map.walk(at_wall, north);
    expect("where a wall was once", text_of(map.find_way(start, goal_at(north))), "0:3000");

    expect("already there", text_of(map.find_way(start, goal_at({.x = 100, .y = -100}))), "");

    //  Of two ways that are as long, the one that is known.
    for (const double side : {-900., 900.}){
        StoryTerrain sides;
        sides.block({.x = 0, .y = 900}, 0, 1);
        sides.walk(start, {.x = side, .y = 900});
        sides.walk({.x = side, .y = 900}, {.x = side, .y = 1500});
        const std::optional<std::vector<StoryPiece>> way = sides.find_way(start, goal_at(north));
        if (!way || std::none_of(way->begin(), way->end(), [=](const StoryPiece& piece){ return piece.to.x * side > 0; })){
            wrong += "it does not go where it was before: " + text_of(way) + "\n";
        }
    }

    //  A closed room: only guesses keep the player in, and then nothing does.
    StoryTerrain room;
    for (const double degrees : {0., 90., 180., 270.}){
        room.block(start, degrees, 1);
    }
    expect("in a closed room", text_of(room.find_way(start, goal_at(north))), "none");
    if (room.release(false) != 4 || room.ground({0, 0, 1}) != StoryGround::BLOCKED){
        wrong += "the guesses did not go first\n";
    }
    expect("through a corner", text_of(room.find_way(start, goal_at(north))), "none");
    room.release(true);
    expect("without the walls", text_of(room.find_way(start, goal_at(north))), "0:3000");

    //  A hole stays, also when the player stood next to it. And the way keeps away from it.
    StoryTerrain floor;
    floor.fall(start, 0, 1500);
    floor.release(true);
    if (floor.ground({0, 0, 5}) != StoryGround::HOLE || floor.ground({0, 0, 3}) != StoryGround::WALKED){
        wrong += "the hole is not where the player fell\n";
    }
    floor.walk({.x = -600, .y = 1500}, {.x = 0, .y = 1500});
    floor.fall({.x = 0, .y = 900}, 90, 50);
    if (floor.ground({0, 0, 5}) != StoryGround::HOLE || floor.ground({0, 1, 3}) != StoryGround::HOLE){
        wrong += "a hole next to where the player was is gone\n";
    }
    for (const StoryPiece& piece : floor.find_way(start, goal_at(north)).value_or(std::vector<StoryPiece>())){
        if (floor.ground(StoryTerrain::cell_at(piece.to)) == StoryGround::HOLE){
            wrong += "the way ends in a hole\n";
        }
    }

    //  Up a ladder and on.
    StoryTerrain ladder;
    ladder.walk(start, {.x = 900, .y = 0});
    ladder.add_link({.from = {.x = 900, .y = 0}, .degrees = 0, .press = true, .to = {.level = ladder.new_level(), .x = 900, .y = 0}});
    expect(
        "up a ladder",
        text_of(ladder.find_way(start, goal_at({.level = 1, .x = 900, .y = 1200}))), "90:900 0:0+ 0:1200"
    );
    expect(
        "and down again",
        text_of(ladder.find_way({.level = 1, .x = 900, .y = 0}, goal_at(start))), "180:0+ 270:900"
    );

    //  The same wall again tells where the player is.
    StoryTerrain contacts;
    contacts.add_contact({.x = 0, .y = 1500}, 0);
    if (!contacts.contact_near({.x = 100, .y = 1300}, 0, 300) ||
        contacts.contact_near({.x = 100, .y = 1300}, 90, 300) ||
        contacts.contact_near({.x = 100, .y = 1300}, 0, 100) ||
        contacts.contact_near({.x = 600, .y = 1500}, 0, 300)
    ){
        wrong += "a wall is taken for another one\n";
    }
    return wrong.empty() ? UnitTestResult(true) : UnitTestResult(wrong);
}


//
//  The way that worked
//

UnitTestResult check_trail(CancellableScope&){
    std::string wrong;
    const auto expect = [&](const char* what, const StoryTrail& trail, const std::string& expected){
        std::string got;
        for (const StoryWayLeg& leg : trail.way()){
            got += std::format(
                "{}{:.0f}:{:.0f}{}{}", got.empty() ? "" : " ",
                leg.degrees, leg.ms, leg.wall ? "|" : "", leg.link ? (leg.press ? "A" : "+") : ""
            );
        }
        if (got != expected){
            wrong += std::format("{}: {} instead of {}\n", what, got, expected);
        }
    };
    //  A walk, a list of places one after the other.
    const auto walk = [](StoryTrail& trail, const std::vector<StoryPlace>& places, double uncertainty = 50){
        for (size_t c = 1; c < places.size(); c++){
            trail.add_error(uncertainty);
            trail.add(places[c - 1], places[c], uncertainty, false);
        }
    };
    const StoryPlace a;
    const StoryPlace b{.x = 0, .y = 2000};
    const StoryPlace dead_end{.x = 1500, .y = 2000};
    const StoryPlace c{.x = 0, .y = 4000};
    const StoryPlace d{.x = 900, .y = 4000};

    expect("nowhere", StoryTrail(), "");
    StoryTrail straight;
    walk(straight, {a, b, c, d});
    expect("without a detour", straight, "0:4000 90:900");
    StoryTrail detour;
    walk(detour, {a, b, dead_end, {.x = 60, .y = 2050}, c, d});
    expect("without the dead end", detour, "0:4000 90:900");

    //  Something happened in there, so it has to be done again.
    StoryTrail event;
    walk(event, {a, b, dead_end});
    event.add_event();
    walk(event, {dead_end, b, c});
    expect("to a trainer first", event, "0:2000 90:1500 270:1500 0:2000");

    //  Whether it is the same place is not known well enough.
    StoryTrail unsure;
    walk(unsure, {a, b, dead_end, b, c}, 700);
    expect("not sure", unsure, "0:2000 90:1500 270:1500 0:2000");
    StoryTrail other_map;
    walk(other_map, {a, b, dead_end});
    other_map.start_new_map();
    walk(other_map, {dead_end, b, c});
    expect("on another map", other_map, "0:2000 90:1500 270:1500 0:2000");

    //  A wall that was known tells that the player was somewhere else. What they
    //  walked stays.
    StoryTrail corrected;
    corrected.add(a, b, 100, true);
    corrected.correct({.x = 0, .y = 1700}, 60);
    walk(corrected, {{.x = 0, .y = 1700}, {.x = 1500, .y = 1700}});
    expect("corrected", corrected, "0:2000| 90:1500");

    //  Up a ladder, down again, and up again in the end.
    StoryTrail ladder;
    walk(ladder, {a, b});
    ladder.add_link(0, true, {.level = 1, .x = 0, .y = 2000});
    walk(ladder, {{.level = 1, .x = 0, .y = 2000}, {.level = 1, .x = 900, .y = 2000}});
    expect("up a ladder", ladder, "0:2000A 90:900");
    ladder.add_link(180, true, b);
    walk(ladder, {b, {.x = 900, .y = 2600}, b});
    ladder.add_link(0, true, {.level = 1, .x = 0, .y = 2000});
    walk(ladder, {{.level = 1, .x = 0, .y = 2000}, {.level = 1, .x = -900, .y = 2000}});
    expect("up the ladder twice", ladder, "0:2000A 270:900");
    return wrong.empty() ? UnitTestResult(true) : UnitTestResult(wrong);
}


//
//  In a file
//

StoryLearnedWay some_way(){
    StoryLearnedWay ret;
    ret.hints = "0 3000; ";
    ret.terrain.walk({}, {.x = 0, .y = 3000});
    ret.terrain.block({.x = 0, .y = 3000}, 0, 2);
    ret.terrain.fall({.x = 0, .y = 1500}, 270, 1500);
    ret.terrain.add_contact({.x = 12, .y = 3000}, 0);
    ret.terrain.add_link({.from = {.x = 0, .y = 3000}, .degrees = 90, .press = true, .to = {.level = 1, .x = 0, .y = 3000}});
    ret.reached = {StoryPlace{.x = 0, .y = 3000}, std::nullopt};
    ret.landings = {std::nullopt, StoryPlace{.level = 2, .x = 0, .y = 1500}, std::nullopt};
    ret.way = {
        {.degrees = 0, .ms = 3000, .to = {.x = 0, .y = 3000}, .wall = true},
        {.degrees = 90, .ms = 0, .to = {.level = 1, .x = 0, .y = 3000}, .link = true, .press = true},
        {.degrees = 270, .ms = 700, .to = {.level = 2, .x = 0, .y = 3000}, .link = true},
        {.degrees = 45, .ms = 1200, .to = {.level = 2, .x = 848, .y = 3848}},
        {.degrees = 359.6, .ms = 500, .to = {.level = 2, .x = 845, .y = 4348}},
    };
    return ret;
}

UnitTestResult check_file(CancellableScope&){
    std::string wrong;
    const StoryLearnedWay way = some_way();
    std::string text = write_learned_way("", "a", way);
    text = write_learned_way(text, "b", StoryLearnedWay{.hints = "90 100; ", .terrain = {}, .reached = {}, .landings = {}, .way = {}});
    const std::optional<StoryLearnedWay> again = read_learned_way(text, "a", way.hints);
    if (!again){
        return "the way did not come back from its file:\n" + text;
    }
    if (again->way != way.way || again->reached != way.reached || again->landings != way.landings ||
        again->terrain.links() != way.terrain.links() ||
        again->terrain.contacts() != way.terrain.contacts() ||
        again->terrain.to_json().dump() != way.terrain.to_json().dump() ||
        again->terrain.learned() != 0
    ){
        wrong += "the way changed in its file:\n" + text;
    }
    const std::string legs = legs_of(way.way);
    if (legs != "[[0, 3000]], then A at a ladder or a door at 90 degrees, then [[270, 700]], then a door or a fall at 270 degrees, then [[45, 1200], [0, 500]]"){
        wrong += "the legs are told as " + legs + "\n";
    }

    //  What cannot be used is left out, and does not stop anything.
    std::string old = text;
    old.replace(old.find("\"version\": 1"), 12, "\"version\": 0");
    std::string letters = text;
    letters.replace(letters.find("o."), 1, "?");
    for (const std::string& broken : {
        std::string(), std::string("no file"), std::string("[1, 2]"), std::string("{\"version\": 1}"),
        std::string("{\"version\": 1, \"ways\": {\"a\": 3}}"), old, letters, text.substr(0, text.size() / 2)
    }){
        if (read_learned_way(broken, "a", way.hints)){
            wrong += "a way from a broken file: " + broken.substr(0, 50) + "\n";
        }
        if (!read_learned_way(write_learned_way(broken, "a", way), "a", way.hints)){
            wrong += "a broken file is not replaced: " + broken.substr(0, 50) + "\n";
        }
    }
    if (read_learned_way(text, "a", "0 4000; ") || read_learned_way(text, "c", way.hints)){
        wrong += "a way of other hints is used\n";
    }
    if (!read_learned_way(text, "b", "90 100; ")){
        wrong += "the other way in the file is gone\n";
    }
    return wrong.empty() ? UnitTestResult(true) : UnitTestResult(wrong);
}


}   //  namespace


void add_tests_AutoStoryTerrain(UnitTestDatabase& database){
    database.add<Test>("search: how far the player got", check_odometer);
    database.add<Test>("search: the map and the ways over it", check_map);
    database.add<Test>("search: the way that worked, without the detours", check_trail);
    database.add<Test>("search: what was learned, in a file", check_file);
}



}
}
}
