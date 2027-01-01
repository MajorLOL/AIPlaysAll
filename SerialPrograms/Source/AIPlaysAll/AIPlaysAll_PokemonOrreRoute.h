/*  AIPlaysAll Pokemon Colosseum and Pokemon XD: the way through a room
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The Auto Story has a controller and the picture, and nothing tells it where
 *  the player stands. So the way to a door or a person is worked out beforehand
 *  from the walls and the floor of the room (OrreRoom), and is then walked
 *  blind: hold the stick this way for so long.
 *
 *  OrreMotion moves the player as the game does. OrreRouteFinder looks for a
 *  short list of long moves. It does that with a handful of players at once, who
 *  do not start in quite the same place and are not quite as fast: a way that
 *  all of them survive is what we want, and that is mostly one that walks
 *  against a wall or into a corner now and then, because that takes the error
 *  away. Then the route is proven: it is walked many times with small errors in
 *  everything, and the share that arrives is its reliability.
 *
 *  None of this has a controller or a video, so a test can use it
 *  (add_tests_PokemonOrreRoute()).
 *
 *  How the player moves is in the documentation of the engine
 *  (snatcherLeo/orre-engine-docs) and in the decompilations of both games: see
 *  CREDITS.md.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_PokemonOrreRoute_H
#define PokemonAutomation_AIPlaysAll_PokemonOrreRoute_H

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "Common/Cpp/Time.h"
#include "AIPlaysAll_PokemonOrreWorld.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


//  The numbers of the player's walk. The units are those of the room, the angles
//  are degrees.
struct OrreMotionRules{
    //  How thick the player is.
    double radius = 4;
    //  Walls are felt with a ball of that size, so high above his feet.
    double ball_height = 8.5;
    //  He and the others are cylinders of this height.
    double body_height = 17;
    //  Units per second with the stick all the way, and with half of it.
    //  Colosseum: a guess. Measure it with a walk from one wall to another.
    double run_speed = 36;
    double walk_speed = 17;
    //  How often the game moves him. What he walks in a second stays the same.
    unsigned updates_per_second = 30;
    //  A person hears him from this far, and both their sizes.
    double talk_reach = 12;
    //  Left and right of where he looks.
    double talk_angle = 40;
    //  A ball on the ground is taken from its front, this far left and right.
    double item_angle = 60;
    //  What the console makes of a stick that is pushed all the way (the game
    //  counts 10 to 66 of it, on each axis for itself).
    double stick_range = 100;
    //  The camera of a room that has no points of its own for it.
    double camera_turn = 0;
    //  XD: he is slower on a slope, and keeps to his own level.
    bool xd = false;

    static OrreMotionRules colosseum();
    static OrreMotionRules pokemon_xd();
};


struct OrreRoute{
    //  y = +1: the stick up, away from the camera. x = +1: to the right.
    struct Move{
        double x = 0;
        double y = 0;
        uint32_t ms = 0;
    };
    std::vector<Move> moves;
    //  Press A during the last move too, every 130 ms: he talks to the person as
    //  soon as he is close enough. Only when that is safer than to stop first and
    //  then press it.
    bool press_a = false;

    //  Not empty: there is no route, and this is why.
    std::string problem;
    //  The share of the walks with small errors that got there: 0 to 1.
    double reliability = 0;
    //  And that left the room by the wrong way, or fell off the floor.
    double wrong_exits = 0;
    double falls = 0;
    //  For the log, in plain English.
    std::vector<std::string> remarks;

    //  Where the player is without any error, and how far from that the others
    //  that arrived are (19 of 20 of them). The next route from there starts
    //  with that error (OrreErrors::start).
    OrreEntry end;
    double end_error = 0;
    //  The way that he walked, and where in that list each of the moves starts:
    //  for a plan.
    std::vector<OrrePoint> path;
    std::vector<size_t> move_starts;

    uint32_t milliseconds() const;
};


//  Where to.
struct OrreTarget{
    enum class Kind{ EVENT, WAY_OUT, PERSON, PLACE };

    //  A way out or a door: until he is through. A thing: in front of it.
    static OrreTarget event(uint16_t event_id);
    //  Any way out to this room (and to this entry of it).
    static OrreTarget way_out(std::string to_room, int to_entry = -1);
    //  Close enough to talk to him, looking at him. (OrrePerson::index)
    static OrreTarget person(int person_index);
    static OrreTarget place(const OrrePoint& middle, double around);

    //  "the way out to M1_out".
    std::string name() const;

    Kind kind = Kind::PLACE;
    uint16_t id = 0;
    std::string room;
    int entry = -1;
    int index = 0;
    OrrePoint at;
    double radius = 0;
};


//  What goes wrong when a route is walked. Each is the most, both ways.
struct OrreErrors{
    //  Where he stands at the start, on each axis.
    double start = 2;
    //  How fast he is, all the way: a part of it.
    double speed = 0.03;
    //  The direction of the stick and how far it goes, for each move.
    double stick_angle = 2;
    double stick_range = 0.1;
    //  How long a move takes.
    uint32_t move_ms = 60;
    //  So many walks.
    size_t walks = 200;
    uint64_t seed = 1;
};


//  How a list of moves ended.
struct OrreWalked{
    struct Event{
        uint16_t id = 0;
        uint32_t ms = 0;
        OrrePoint at;
        //  It leads out of the room: the walk is over.
        bool leaves = false;
    };
    //  In the order in which he walked through them.
    std::vector<Event> events;
    bool left_the_room = false;
    //  There was no floor, or it was suddenly at another height.
    bool fell = false;
    OrreEntry end;
    //  He could not go on when the last move ended.
    bool against_a_wall = false;
    std::vector<OrrePoint> path;
    std::vector<size_t> move_starts;
};


class OrreMotion{
public:
    //  Keeps what it needs of the room.
    explicit OrreMotion(const OrreRoom& room, const OrreMotionRules& rules = OrreMotionRules());
    ~OrreMotion();
    OrreMotion(OrreMotion&&) noexcept;
    OrreMotion& operator=(OrreMotion&&) noexcept;

    //  Walks without an error, and lets go of the stick at the end.
    OrreWalked play(const OrreEntry& from, const std::vector<OrreRoute::Move>& moves) const;

    //  How the camera is turned when the player stands here.
    double camera_turn(const OrrePoint& at) const;
    //  The stick that sends him this way with the camera like that. (The game
    //  bends the directions between the four main ones: half way between up and
    //  right walks 28 degrees to the right, not 45.)
    OrreRoute::Move stick(double direction, double camera_turn) const;

    //  Pressing A here talks to this person. -1: to nobody.
    int talks_to(const OrreEntry& at) const;
    //  Pressing A here looks at these things (when it talks to nobody).
    std::vector<uint16_t> looks_at(const OrreEntry& at) const;

private:
    friend class OrreRouteFinder;
    struct Scene;
    std::unique_ptr<const Scene> m_scene;
};


class OrrePatience;

class OrreRouteFinder{
public:
    //  People who are not there at this point of the story have to be out of the
    //  room, and so have doors that are open. "check" is called all the time while
    //  it works, and can throw, when somebody pressed Stop. After "limit" there is
    //  no route.
    explicit OrreRouteFinder(
        const OrreRoom& room,
        const OrreMotionRules& rules = OrreMotionRules(), const OrreErrors& errors = OrreErrors(),
        std::function<void()> check = {}, WallClock::duration limit = std::chrono::seconds(30)
    );

    OrreRoute find(const OrreEntry& from, const OrreTarget& to) const;
    //  The same for moves from elsewhere: fills in the rest of the route.
    OrreRoute prove(
        const OrreEntry& from, const OrreTarget& to,
        const std::vector<OrreRoute::Move>& moves, bool press_a = false
    ) const;

    const OrreMotion& motion() const{ return m_motion; }

private:
    OrreRoute search(const OrreEntry& from, const OrreTarget& to, OrrePatience& patience) const;
    OrreRoute walk_it(
        const OrreEntry& from, const OrreTarget& to,
        const std::vector<OrreRoute::Move>& moves, bool press_a, OrrePatience& patience
    ) const;

    OrreMotion m_motion;
    OrreErrors m_errors;
    std::function<void()> m_check;
    WallClock::duration m_limit;
};


//  The room from above in letters, north up: # a wall, . the floor, E a way out,
//  ? a thing, P a person, S the start, 1 2 3 the moves (each of them from its
//  number on), X the end.
std::vector<std::string> orre_plan(const OrreRoom& room, const OrreRoute& route, size_t columns = 72);


void add_tests_PokemonOrreRoute(UnitTestDatabase& database);



}
}
#endif
