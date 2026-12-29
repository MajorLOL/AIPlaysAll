/*  AIPlaysAll Pokemon Colosseum and Pokemon XD: tests of the way through a room
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  All the rooms are made up here: nothing of the games is in AIPlaysAll.
 *
 */

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <string>
#include <tuple>
#include <utility>
#include <vector>
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "AIPlaysAll_PokemonOrreRoute.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


namespace{

using Move = OrreRoute::Move;

constexpr float WALL = 30;

//  Builds a room out of rectangles.
class RoomBuilder{
public:
    RoomBuilder(std::string name, float camera_turn){
        room.name = std::move(name);
        room.parts.emplace_back();
        room.cameras.emplace_back(OrreCamera{{0, 0, 0}, 60, 40, camera_turn});
    }

    //  A floor, and with another height at the other end of x or of z a slope.
    void floor(float x0, float z0, float x1, float z1, float y = 0){
        slope({x0, y, z0}, {x0, y, z1}, {x1, y, z1}, {x1, y, z0});
    }
    void slope(OrrePoint a, OrrePoint b, OrrePoint c, OrrePoint d){
        add(room.parts[0].floor, {a, b, c}, {0, 1, 0}, 0);
        add(room.parts[0].floor, {a, c, d}, {0, 1, 0}, 0);
    }
    //  A wall from here to there. Its front is on the side of this point.
    void wall(float x0, float z0, float x1, float z1, OrrePoint front, float y0 = 0, float y1 = WALL){
        upright(room.parts[0].walls, x0, z0, x1, z1, front, y0, y1, 0);
    }
    //  Walls around a rectangle, their fronts inside or outside.
    void box(float x0, float z0, float x1, float z1, bool inside, float y0 = 0, float y1 = WALL){
        const OrrePoint middle{(x0 + x1) / 2, 0, (z0 + z1) / 2};
        const float out = inside ? 0.0f : 10000.0f;
        wall(x0, z0, x1, z0, inside ? middle : OrrePoint{middle.x, 0, -out}, y0, y1);
        wall(x0, z1, x1, z1, inside ? middle : OrrePoint{middle.x, 0, out}, y0, y1);
        wall(x0, z0, x0, z1, inside ? middle : OrrePoint{-out, 0, middle.z}, y0, y1);
        wall(x1, z0, x1, z1, inside ? middle : OrrePoint{out, 0, middle.z}, y0, y1);
    }
    //  He walks through it, towards the side away from "front".
    void passage(float x0, float z0, float x1, float z1, OrrePoint front, uint16_t id, std::string to, float y0 = 0){
        upright(room.parts[0].passages, x0, z0, x1, z1, front, y0, y0 + 25, id);
        OrreEvent event;
        event.id = id;
        event.to = std::move(to);
        event.entry = 0;
        room.events.emplace_back(event);
    }
    void thing(float x0, float z0, float x1, float z1, OrrePoint front, uint16_t id){
        upright(room.parts[0].things, x0, z0, x1, z1, front, 0, 20, id);
        OrreEvent event;
        event.id = id;
        event.kind = OrreEvent::Kind::THING;
        room.events.emplace_back(event);
    }
    //  A doorway in a wall along x at this z, 12 deep, the way out in it. The
    //  room is on the side of +z.
    void doorway(float x0, float x1, float z, uint16_t id, std::string to){
        const OrrePoint middle{(x0 + x1) / 2, 0, z - 6};
        floor(x0, z - 12, x1, z);
        wall(x0, z - 12, x0, z, middle);
        wall(x1, z - 12, x1, z, middle);
        wall(x0, z - 12, x1, z - 12, middle);
        passage(x0, z - 5, x1, z - 5, {middle.x, 0, z + 100}, id, std::move(to));
    }
    void person(int index, float x, float z, float y = 0){
        OrrePerson added;
        added.index = index;
        added.at = {x, y, z};
        room.people.emplace_back(added);
    }

    OrreRoom room;

private:
    static void add(std::vector<OrreTriangle>& list, std::array<OrrePoint, 3> corners, OrrePoint normal, uint16_t event){
        OrreTriangle triangle;
        triangle.corners = corners;
        triangle.normal = normal;
        triangle.event = event;
        list.emplace_back(triangle);
    }
    static void upright(
        std::vector<OrreTriangle>& list, float x0, float z0, float x1, float z1,
        OrrePoint front, float y0, float y1, uint16_t event
    ){
        const float length = std::sqrt((x1 - x0) * (x1 - x0) + (z1 - z0) * (z1 - z0));
        OrrePoint normal{(z1 - z0) / length, 0, -(x1 - x0) / length};
        if (normal.x * (front.x - x0) + normal.z * (front.z - z0) < 0){
            normal = {-normal.x, 0, -normal.z};
        }
        add(list, {OrrePoint{x0, y0, z0}, OrrePoint{x1, y0, z1}, OrrePoint{x1, y1, z1}}, normal, event);
        add(list, {OrrePoint{x0, y0, z0}, OrrePoint{x1, y1, z1}, OrrePoint{x0, y1, z0}}, normal, event);
    }
};

OrreEntry at(float x, float z, float facing = 180, float y = 0){
    OrreEntry ret;
    ret.at = {x, y, z};
    ret.facing = facing;
    return ret;
}


//  A hall of 160 by 120 with a door in the north, a sign and a person.
OrreRoom hall(float camera_turn = 0){
    RoomBuilder ret("hall", camera_turn);
    ret.floor(-80, -60, 80, 60);
    const OrrePoint middle{0, 0, 0};
    ret.wall(-80, -60, 20, -60, middle);
    ret.wall(36, -60, 80, -60, middle);
    ret.wall(-80, 60, 80, 60, middle);
    ret.wall(-80, -60, -80, 60, middle);
    ret.wall(80, -60, 80, 60, middle);
    ret.doorway(20, 36, -60, 4, "outside");
    ret.thing(-46, -59, -34, -59, middle, 7);
    ret.person(3, -50, 30);
    return std::move(ret.room);
}

//  A corridor that goes north and then east, 24 wide. The camera turns with it.
OrreRoom corridor(){
    RoomBuilder ret("corridor", 0);
    ret.room.cameras.clear();
    ret.room.cameras.emplace_back(OrreCamera{{0, 0, 80}, 60, 40, 0});
    ret.room.cameras.emplace_back(OrreCamera{{0, 0, -90}, 60, 40, -45});
    ret.room.cameras.emplace_back(OrreCamera{{110, 0, -100}, 60, 40, -90});
    ret.floor(-12, -112, 12, 100);
    ret.floor(12, -112, 140, -88);
    ret.wall(-12, -112, -12, 100, {0, 0, 0});
    ret.wall(-12, 100, 12, 100, {0, 0, 0});
    ret.wall(12, -88, 12, 100, {0, 0, 0});
    ret.wall(-12, -112, 140, -112, {0, 0, 0});
    ret.wall(12, -88, 140, -88, {50, 0, -100});
    ret.wall(140, -112, 140, -88, {0, 0, -100});
    ret.passage(130, -112, 130, -88, {0, 0, -100}, 9, "yard");
    return std::move(ret.room);
}

//  A shop: somebody behind a counter, another customer, a shelf.
OrreRoom shop(){
    RoomBuilder ret("shop", 0);
    ret.floor(-50, -40, 50, 50);
    ret.box(-50, -40, 50, 50, true);
    ret.box(-50, -22, 14, -14, false, 0, 12);
    ret.box(30, 0, 50, 20, false);
    ret.person(0, -10, -29);
    ret.room.people.back().over_a_counter = true;
    ret.person(1, -34, 6);
    return std::move(ret.room);
}

//  A hall with a gallery 40 above it, and a slope up to it along the east wall.
OrreRoom gallery(){
    RoomBuilder ret("gallery", 0);
    ret.floor(-80, -60, 80, 60);
    ret.box(-80, -60, 80, 60, true, 0, 80);
    //  The slope: 24 wide, up from z = 50 to z = -20. (It starts in the floor.)
    ret.slope({50, 40, -20}, {50, 0, 50}, {80, 0, 50}, {80, 40, -20});
    ret.wall(50, 40, 50, -20, {0, 0, 0}, 0, 60);
    ret.wall(50, 50, 50, -20, {70, 0, 0}, 0, 60);
    ret.wall(50, -20, 80, -20, {60, 0, -40}, 0, 36);
    //  Above.
    ret.floor(-80, -60, 80, -20, 40);
    ret.wall(-80, -20, 50, -20, {0, 0, -40}, 40, 70);
    ret.person(5, -50, -40, 40);
    ret.person(6, -50, -40, 0);
    return std::move(ret.room);
}

//  Two doors next to each other in the north wall, 10 wide: the west one is wrong.
OrreRoom two_doors(){
    RoomBuilder ret("two doors", 0);
    ret.floor(-60, -60, 60, 60);
    const OrrePoint middle{0, 0, 0};
    ret.wall(-60, -60, -10, -60, middle);
    ret.wall(0, -60, 6, -60, middle);
    ret.wall(16, -60, 60, -60, middle);
    ret.wall(-60, 60, 60, 60, middle);
    ret.wall(-60, -60, -60, 60, middle);
    ret.wall(60, -60, 60, 60, middle);
    ret.doorway(-10, 0, -60, 1, "cellar");
    ret.doorway(6, 16, -60, 2, "garden");
    return std::move(ret.room);
}

//  A long hall with somebody who walks around in the middle of it.
OrreRoom square(float half_width){
    RoomBuilder ret("square", 0);
    ret.floor(-half_width, -100, half_width, 100);
    ret.box(-half_width, -100, half_width, 100, true);
    ret.passage(-half_width, -90, half_width, -90, {0, 0, 0}, 3, "road");
    ret.person(8, 0, 0);
    ret.room.people.back().wanders = true;
    return std::move(ret.room);
}

//  A town of about 5,000 triangles: blocks of houses with streets between them.
OrreRoom town(){
    RoomBuilder ret("town", 30);
    for (int z = 0; z < 24; z++){
        for (int x = 0; x < 24; x++){
            ret.floor((float)x * 40, (float)z * 40, (float)x * 40 + 40, (float)z * 40 + 40);
        }
    }
    ret.box(0, 0, 960, 960, true);
    for (int z = 0; z < 20; z++){
        for (int x = 0; x < 20; x++){
            const float west = (float)x * 47 + 20;
            const float north = (float)z * 47 + 20;
            const float wide = (x * 7 + z * 3) % 5 == 0 ? 47.0f : 26.0f;
            ret.box(west, north, west + wide, north + 26, false);
        }
    }
    ret.passage(0, 950, 960, 950, {480, 0, 0}, 11, "desert");
    ret.person(2, 700, 500);
    return std::move(ret.room);
}


class Checks{
public:
    void check(bool good, const std::string& what){
        if (!good){
            failures += (failures.empty() ? "" : "; ") + what;
        }
    }
    //  A route that has to be there, this safe, and that never leaves by the
    //  wrong door.
    OrreRoute route(
        const std::string& name, const OrreRoom& room, const OrreEntry& from, const OrreTarget& to, double least,
        const OrreMotionRules& rules = OrreMotionRules::colosseum(), const OrreErrors& errors = OrreErrors()
    ){
        const OrreRouteFinder finder(room, rules, errors);
        OrreRoute ret = finder.find(from, to);
        if (!ret.problem.empty()){
            check(false, name + ": " + ret.problem);
            return ret;
        }
        check(ret.reliability >= least, name + ": only " + std::to_string(ret.reliability) + " of the walks get there");
        check(ret.wrong_exits == 0, name + ": " + std::to_string(ret.wrong_exits) + " of the walks leave by a wrong way");
        for (const Move& move : ret.moves){
            const double tilt = std::sqrt(move.x * move.x + move.y * move.y);
            check(std::abs(tilt - 1) < 0.01 && move.ms > 0 && move.ms <= 25000, name + ": a move that is not one");
        }

        //  Without an error, and with others than those that it was made with.
        const OrreWalked walk = finder.motion().play(from, ret.moves);
        check(!walk.fell, name + ": he falls");
        if (to.kind == OrreTarget::Kind::PERSON && !ret.press_a){
            check(finder.motion().talks_to(walk.end) == to.index, name + ": nobody to talk to at the end");
        }
        OrreErrors others = errors;
        others.seed = 77;
        const OrreRoute again = OrreRouteFinder(room, rules, others).prove(from, to, ret.moves, ret.press_a);
        check(again.reliability >= least - 0.04, name + ": " + std::to_string(again.reliability) + " with other errors");
        check(again.wrong_exits <= 0.005, name + ": a wrong way out with other errors");
        routes.emplace_back(name, ret);
        return ret;
    }

    std::string failures;
    std::vector<std::pair<std::string, OrreRoute>> routes;
};

//  How the player moves, without a route.
void test_motion(Checks& checks){
    const OrreMotion motion(hall());
    const double whole = OrreMotionRules().run_speed;
    auto play = [&](const OrreEntry& from, std::vector<Move> moves){ return motion.play(from, moves); };

    //  The stick relative to the camera.
    const OrreWalked north = play(at(0, 0), {{0, 1, 1000}});
    checks.check(std::abs(north.end.at.x) < 0.01 && std::abs(north.end.at.z + whole) < 3, "a second north");
    checks.check(std::abs(std::abs(north.end.facing) - 180) < 0.1, "he looks north");
    const OrreWalked east = play(at(0, 0), {{1, 0, 1000}});
    checks.check(std::abs(east.end.at.z) < 0.01 && std::abs(east.end.at.x - whole) < 3, "a second east");
    checks.check(std::abs(east.end.facing - 90) < 0.1, "he looks east");
    const OrreWalked both = play(at(0, 0), {{0.7071, 0.7071, 1000}});
    checks.check(
        std::abs(std::atan2(both.end.at.x, -both.end.at.z) * 57.2958 - 27.8) < 1.5,
        "half way between up and right is not half way for the game"
    );
    const OrreWalked half = play(at(0, 0), {{0, 0.38, 1000}});
    checks.check(half.end.at.z < -10 && half.end.at.z > -25, "half the tilt walks");
    checks.check(std::abs(play(at(0, 0), {{0, 0.09, 1000}}).end.at.z) < 0.01, "a stick that hardly moves does nothing");

    //  Any direction, with any camera.
    bool all = true;
    for (int camera = -90; camera <= 180; camera += 45){
        const OrreMotion turned(hall((float)camera));
        for (int direction = 0; direction < 360; direction += 15){
            Move move = turned.stick(direction, turned.camera_turn({}));
            move.ms = 600;
            const OrrePoint end = turned.play(at(0, 0, (float)direction), {move}).end.at;
            const double went = std::atan2(end.x, end.z) * 57.2958;
            //  (The game counts the tilt in whole numbers.)
            all &= std::abs(std::remainder(went - direction, 360.0)) < 3;
        }
    }
    checks.check(all, "the stick for a direction");

    //  Walls: he stops 4 before them, slides along them, and ends in the corner.
    const OrreWalked wall = play(at(-20, 0), {{0, 1, 4000}});
    checks.check(std::abs(wall.end.at.z + 56) < 0.01 && wall.against_a_wall, "he stops at the wall");
    const OrreWalked slide = play(at(-20, 0), {{-0.7071, 0.7071, 9000}});
    checks.check(std::abs(slide.end.at.z + 56) < 0.01 && std::abs(slide.end.at.x + 76) < 0.01, "he slides into the corner");
    checks.check(!play(at(-20, 0), {{0, 1, 500}}).against_a_wall, "nothing in his way");

    //  Out through the door, and what is on the way.
    const OrreWalked out = play(at(28, 0), {{0, 1, 4000}});
    checks.check(out.left_the_room && out.events.size() == 1 && out.events[0].id == 4, "out through the door");
    checks.check(out.events.size() == 1 && out.events[0].ms > 1400 && out.events[0].ms < 2300, "and when");

    //  A person: he stops at him, and walks around him.
    const OrreWalked into = play(at(-50, 0), {{0, -1, 700}});
    checks.check(std::abs(into.end.at.z - 22) < 0.1 && motion.talks_to(into.end) == 3, "he stops at a person and can talk");
    checks.check(motion.talks_to(at(-50, 22, 180)) == -1 && motion.talks_to(at(-50, 8, 0)) == -1, "not with his back to him, not from there");

    //  A sign.
    checks.check(motion.looks_at(at(-40, -55, 180)) == std::vector<uint16_t>{7}, "he looks at the sign");
    checks.check(motion.looks_at(at(-40, -55, 0)).empty() && motion.looks_at(at(-20, -55, 180)).empty(), "and not from elsewhere");

    //  Colosseum and XD do not have the same player.
    const OrreMotion other(hall(), OrreMotionRules::pokemon_xd());
    checks.check(std::abs(other.play(at(-20, 0), {{0, 1, 4000}}).end.at.z + 56.5) < 0.01, "XD: 3.5 from the wall");
}

//  Floors, and walls with one side.
void test_heights(Checks& checks){
    const OrreMotion motion(gallery());
    const OrreWalked up = motion.play(at(65, 55, 180), {{0, 1, 2700}});
    checks.check(!up.fell && std::abs(up.end.at.y - 40) < 0.01, "up the slope");
    checks.check(std::abs(motion.play(at(0, 0, 180), {{0, 1, 1500}}).end.at.y) < 0.01, "under the gallery");
    checks.check(motion.talks_to(at(-50, -30, 180, 40)) == 5 && motion.talks_to(at(-50, -30, 180)) == 6, "the one on this floor");

    const OrreMotion slower(gallery(), OrreMotionRules::pokemon_xd());
    const double plain = slower.play(at(0, 55, 180), {{0, 1, 1500}}).end.at.z;
    const double steep = slower.play(at(65, 55, 180), {{0, 1, 1500}}).end.at.z;
    checks.check(steep > plain + 4, "XD: a slope takes longer");

    RoomBuilder ledge("ledge", 0);
    ledge.floor(-50, -50, 50, 50);
    ledge.wall(-50, 0, 50, 0, {0, 0, 40});
    const OrreMotion one_side(ledge.room);
    checks.check(std::abs(one_side.play(at(0, 30), {{0, 1, 3000}}).end.at.z - 4) < 0.01, "the front of the wall");
    checks.check(one_side.play(at(0, -30), {{0, -1, 1800}}).end.at.z > 20, "through the back of it");
    const OrreWalked edge = one_side.play(at(0, 30), {{1, 0, 3000}});
    checks.check(edge.fell && edge.end.at.x > 49, "over the edge of the floor");
}

void test_routes(Checks& checks){
    checks.route("the door of the hall", hall(), at(-40, 40), OrreTarget::way_out("outside"), 0.97);
    checks.route("the same with a turned camera", hall(35), at(-40, 40), OrreTarget::event(4), 0.95);
    checks.route("the person in the hall", hall(), at(28, -40, 0), OrreTarget::person(3), 0.95);
    checks.route("the sign in the hall", hall(), at(50, 40), OrreTarget::event(7), 0.95);
    checks.route("a place in the hall", hall(), at(-40, 40), OrreTarget::place({70, 0, 50}, 8), 0.95);
    checks.route("the corridor", corridor(), at(0, 80), OrreTarget::way_out("yard", 0), 0.95);
    checks.route("the clerk", shop(), at(20, 38), OrreTarget::person(0), 0.95);
    checks.route("the customer", shop(), at(20, 38), OrreTarget::person(1), 0.95);
    checks.route("the garden, not the cellar", two_doors(), at(-5, 38), OrreTarget::way_out("garden"), 0.95);
    checks.route("the cellar, not the garden", two_doors(), at(11, 38), OrreTarget::way_out("cellar"), 0.95);

    const OrreRoute above = checks.route("up to the gallery", gallery(), at(-60, 40), OrreTarget::person(5), 0.9);
    checks.check(std::abs(above.end.at.y - 40) < 0.01, "up to the gallery: he is below");
    const OrreRoute below = checks.route("under the gallery", gallery(), at(-60, 40), OrreTarget::person(6), 0.95);
    checks.check(std::abs(below.end.at.y) < 0.01, "under the gallery: he is above");

    //  Around somebody who walks around, and past him when there is no room.
    auto says = [](const OrreRoute& route, const std::string& words){
        return std::any_of(route.remarks.begin(), route.remarks.end(), [&](const std::string& remark){
            return remark.find(words) != std::string::npos;
        });
    };
    const OrreRoute around = checks.route("around the wanderer", square(60), at(0, 80), OrreTarget::way_out("road"), 0.95);
    checks.check(!says(around, "can be in the way"), "around the wanderer: through his circle");
    for (const OrrePoint& point : around.path){
        if (std::sqrt(point.x * point.x + point.z * point.z) < 23){
            checks.check(false, "around the wanderer: too close");
            break;
        }
    }
    const OrreRoute past = OrreRouteFinder(square(16)).find(at(0, 80), OrreTarget::way_out("road"));
    checks.check(past.problem.empty() && says(past, "can be in the way"), "past the wanderer: he is not told");

    const OrreMotionRules xd = OrreMotionRules::pokemon_xd();
    checks.route("XD: the door of the hall", hall(), at(-40, 40), OrreTarget::way_out("outside"), 0.97, xd);
    checks.route("XD: the person in the hall", hall(), at(28, -40, 0), OrreTarget::person(3), 0.85, xd);
    checks.route("XD: the garden, not the cellar", two_doors(), at(-5, 38), OrreTarget::way_out("garden"), 0.95, xd);

    checks.route("through the town", town(), at(8, 8, 0), OrreTarget::way_out("desert"), 0.9);
}

//  What cannot be done has to be said, whatever the room looks like.
void test_problems(Checks& checks){
    auto problem = [](const OrreRoom& room, const OrreEntry& from, const OrreTarget& to){
        return OrreRouteFinder(room).find(from, to).problem;
    };
    const std::string NO_FLOOR = "floor";
    checks.check(problem(OrreRoom(), at(0, 0), OrreTarget::event(1)).find(NO_FLOOR) != std::string::npos, "an empty room");
    checks.check(problem(hall(), at(500, 0), OrreTarget::event(4)).find(NO_FLOOR) != std::string::npos, "a start outside");
    checks.check(!problem(hall(), at(0, 0), OrreTarget::event(99)).empty(), "an event that is not there");
    checks.check(!problem(hall(), at(0, 0), OrreTarget::person(99)).empty(), "a person who is not there");
    checks.check(!problem(hall(), at(0, 0), OrreTarget::way_out("cellar")).empty(), "a way out that is not there");
    checks.check(!problem(hall(), at(0, 0), OrreTarget::place({500, 0, 0}, 5)).empty(), "a place outside");

    //  Somebody presses Stop, and a room that takes too long.
    struct Stopped{};
    size_t asked = 0;
    bool stopped = false;
    try{
        const OrreRoute route = OrreRouteFinder(town(), OrreMotionRules(), OrreErrors(), [&]{
            if (++asked >= 3){
                throw Stopped{};
            }
        }).find(at(8, 8, 0), OrreTarget::way_out("desert"));
        checks.check(false, "it does not stop: " + route.problem);
    }catch (const Stopped&){
        stopped = true;
    }
    checks.check(stopped && asked == 3, "nobody asks if it has to stop");
    checks.check(
        OrreRouteFinder(town(), OrreMotionRules(), OrreErrors(), {}, WallClock::duration::zero())
            .find(at(8, 8, 0), OrreTarget::way_out("desert")).problem.find("too long") != std::string::npos,
        "it does not say that it takes too long"
    );

    RoomBuilder closed("closed", 0);
    closed.floor(-60, -60, 60, 60);
    closed.box(-60, -60, 60, 60, true);
    closed.box(20, 20, 50, 50, false);
    closed.box(20, 20, 50, 50, true);
    closed.person(1, 35, 35);
    checks.check(problem(closed.room, at(-30, -30), OrreTarget::person(1)).find("no way") != std::string::npos, "a person in a closed room");

    //  Rubbish in the file of the room.
    const float no_number = std::numeric_limits<float>::quiet_NaN();
    const float endless = std::numeric_limits<float>::infinity();
    OrreRoom odd = hall();
    for (std::vector<OrreTriangle>* list : {
        &odd.parts[0].floor, &odd.parts[0].walls, &odd.parts[0].passages, &odd.parts[0].things
    }){
        OrreTriangle triangle;
        list->emplace_back(triangle);
        triangle.corners = {OrrePoint{no_number, 0, 0}, OrrePoint{1, no_number, 0}, OrrePoint{0, 0, endless}};
        triangle.normal = {no_number, no_number, no_number};
        list->emplace_back(triangle);
        triangle.corners = {OrrePoint{1e30f, 0, 0}, OrrePoint{0, 0, -1e30f}, OrrePoint{0, 1e30f, 0}};
        list->emplace_back(triangle);
    }
    odd.people.emplace_back();
    odd.people.back().index = 50;
    odd.people.back().at = {no_number, 0, endless};
    odd.people.back().radius = no_number;
    odd.cameras.emplace_back(OrreCamera{{no_number, 0, 0}, 0, 0, no_number});
    checks.route("a room with rubbish in it", odd, at(-40, 40), OrreTarget::way_out("outside"), 0.97);
    checks.check(!problem(odd, at(no_number, endless), OrreTarget::event(4)).empty(), "a start that is no number");
    checks.check(!problem(odd, at(0, 0), OrreTarget::place({no_number, 0, 0}, no_number)).empty(), "a place that is no number");
    checks.check(!problem(odd, at(0, 0), OrreTarget::person(50)).empty(), "a person who is nowhere");
    OrreMotion(odd).play(at(no_number, 0), {{no_number, 1, 100}});
    OrreMotion(odd).play(at(0, 0), {{no_number, 1, 100}, {0, endless, 100}, {0, 0, 0}});

    //  A floor that only looks down: nobody stands on it.
    OrreRoom upside_down = hall();
    for (OrreTriangle& triangle : upside_down.parts[0].floor){
        std::swap(triangle.corners[0], triangle.corners[1]);
    }
    checks.check(problem(upside_down, at(0, 0), OrreTarget::event(4)).find("upside down") != std::string::npos, "a floor from below");
}

void test_same_again(Checks& checks){
    for (const auto& [room, from, to] : std::vector<std::tuple<OrreRoom, OrreEntry, OrreTarget>>{
        {hall(35), at(-40, 40), OrreTarget::event(4)},
        {corridor(), at(0, 80), OrreTarget::way_out("yard")},
        {square(60), at(0, 80), OrreTarget::way_out("road")},
    }){
        const OrreRoute first = OrreRouteFinder(room).find(from, to);
        const OrreRoute second = OrreRouteFinder(room).find(from, to);
        bool same = first.moves.size() == second.moves.size() && first.reliability == second.reliability && first.remarks == second.remarks;
        for (size_t c = 0; same && c < first.moves.size(); c++){
            same = first.moves[c].x == second.moves[c].x && first.moves[c].y == second.moves[c].y && first.moves[c].ms == second.moves[c].ms;
        }
        checks.check(same && !first.moves.empty(), room.name + ": another route the second time");
    }

    //  The plan.
    const OrreRoom room = hall();
    const OrreRoute route = OrreRouteFinder(room).find(at(-40, 40), OrreTarget::event(4));
    const std::vector<std::string> plan = orre_plan(room, route, 60);
    std::string letters;
    bool wide = !plan.empty();
    for (const std::string& line : plan){
        letters += line;
        wide &= line.size() <= 60;
    }
    checks.check(wide && plan.size() < 40, "the size of the plan");
    for (char letter : std::string("#.EPSX1?")){
        checks.check(letters.find(letter) != std::string::npos, std::string("the plan has no ") + letter);
    }
    checks.check(orre_plan(OrreRoom(), route).empty(), "a plan of nothing");
}

std::string run_route_tests(Checks& checks){
    test_motion(checks);
    test_heights(checks);
    test_routes(checks);
    test_problems(checks);
    test_same_again(checks);
    return checks.failures;
}


class Test_PokemonOrre_Route : public UnitTest{
public:
    Test_PokemonOrre_Route() : UnitTest("AIPlaysAll::PokemonOrre_Route"){}
    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        Checks checks;
        const std::string failures = run_route_tests(checks);
        for (const auto& [what, found] : checks.routes){
            logger.log(what + ": " + (found.remarks.empty() ? "" : found.remarks[0]));
        }
        if (failures.empty()){
            return true;
        }
        return failures;
    }
};

}   //  namespace


void add_tests_PokemonOrreRoute(UnitTestDatabase& database){
    database.add<Test_PokemonOrre_Route>();
}



}
}
