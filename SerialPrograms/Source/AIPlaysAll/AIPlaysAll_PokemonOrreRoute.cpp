/*  AIPlaysAll Pokemon Colosseum and Pokemon XD: the way through a room
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <initializer_list>
#include <limits>
#include <map>
#include <queue>
#include "AIPlaysAll_PokemonOrreRoute.h"

//  Clang joins a multiplication and an addition where the processor can (every
//  Mac with an M chip), which gives another last digit than the other compilers.
#ifdef __clang__
#pragma STDC FP_CONTRACT OFF
#endif

namespace PokemonAutomation{
namespace AIPlaysAll{


//  Somebody can press Stop, and a damaged room can be worse than all that were
//  tried.
class OrrePatience{
public:
    struct Gone{};

    OrrePatience(const std::function<void()>& check, WallClock::duration limit)
        : m_check(check)
        , m_end(current_time() + limit)
    {}
    //  So many triangles were looked at.
    void spend(size_t work){
        m_work += work;
        if (m_work < 5000){
            return;
        }
        m_work = 0;
        if (m_check){
            m_check();
        }
        if (current_time() >= m_end){
            throw Gone{};
        }
    }

private:
    const std::function<void()>& m_check;
    const WallClock m_end;
    size_t m_work = 0;
};


namespace{

constexpr double PI = 3.14159265358979323846;

//  The game counts in ticks of 1/60 second, and turns the player so many degrees
//  in one of them for each step of the tilt (0 to 2).
constexpr unsigned TICKS_PER_SECOND = 60;
constexpr double TURN_PER_TICK = 9;
//  The stick: the hole in the middle, the circle around it, and how much of the
//  tilt is walking (the circle is 2).
constexpr int STICK_HOLE = 10;
constexpr int STICK_CIRCLE = 56;
constexpr double STICK_WALK = 28;
//  The game smooths the stick over so many readings.
constexpr int STICK_READINGS = 7;
//  A floor less than this above the middle of the ball is one that he steps on.
constexpr double STEP_UP = 10;
//  More than that at once is a fall (or a jump), not a step.
constexpr double FALL = 10;
//  What the player looks at: a line at this height, so far ahead of him.
constexpr double LOOK_HEIGHT = 5;
constexpr double LOOK_REACH = 10;
//  Somebody who wanders stays this close to his place.
constexpr double WANDER = 15;
//  Something farther away than this is not a place in a room.
constexpr double WORLD = 100000;

//  When he moves less than this part of a step, he does not get on.
constexpr double STUCK = 0.05;
constexpr int STUCK_UPDATES = 4;


struct Vec{
    double x = 0;
    double y = 0;
    double z = 0;
};
Vec operator+(const Vec& a, const Vec& b){ return {a.x + b.x, a.y + b.y, a.z + b.z}; }
Vec operator-(const Vec& a, const Vec& b){ return {a.x - b.x, a.y - b.y, a.z - b.z}; }
Vec operator*(const Vec& a, double by){ return {a.x * by, a.y * by, a.z * by}; }
double dot(const Vec& a, const Vec& b){ return a.x * b.x + a.y * b.y + a.z * b.z; }
Vec cross(const Vec& a, const Vec& b){
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
double length(const Vec& a){ return std::sqrt(dot(a, a)); }
double flat_distance(const Vec& a, const Vec& b){
    return std::sqrt((a.x - b.x) * (a.x - b.x) + (a.z - b.z) * (a.z - b.z));
}
Vec vec(const OrrePoint& point){ return {(double)point.x, (double)point.y, (double)point.z}; }
//  Compilers do not agree on the last digit, and a route has to be the same with
//  all of them: so nothing is kept finer than this.
double snap(double value){ return std::floor(value * 65536 + 0.5) / 65536; }
OrrePoint point(const Vec& a){ return {(float)a.x, (float)a.y, (float)a.z}; }

bool usable(const Vec& a){
    //  (Not true of a NaN either.)
    return std::abs(a.x) < WORLD && std::abs(a.y) < WORLD && std::abs(a.z) < WORLD;
}

double radians(double degrees){ return degrees * (PI / 180); }
//  0 looks to +z, 90 to +x.
double direction_of(const Vec& from, const Vec& to){
    const double x = to.x - from.x;
    const double z = to.z - from.z;
    return x == 0 && z == 0 ? 0 : std::atan2(x, z) * (180 / PI);
}
//  -180 to 180.
double turn_between(double from, double to){
    double ret = to - from;
    if (std::abs(ret) > 720){
        ret = std::fmod(ret, 360.0);
    }
    while (ret > 180){
        ret -= 360;
    }
    while (ret <= -180){
        ret += 360;
    }
    return ret;
}
double upright(double degrees){
    return std::isfinite(degrees) ? turn_between(0, degrees) : 0;
}

//  The output of std::uniform_real_distribution differs between compilers, and a
//  route has to be the same on all of them.
class Dice{
public:
    explicit Dice(uint64_t seed) : m_state(seed) {}
    //  0 to 1, without the 1. (SplitMix64)
    double part(){
        m_state += 0x9E3779B97F4A7C15ull;
        uint64_t x = m_state;
        x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ull;
        x = (x ^ (x >> 27)) * 0x94D049BB133111EBull;
        x ^= x >> 31;
        return (double)(x >> 11) / 9007199254740992.0;
    }
    double both_ways(){ return 2 * part() - 1; }
private:
    uint64_t m_state;
};


struct Triangle{
    std::array<Vec, 3> at;
    Vec normal;
    uint16_t event = 0;
};

//  Where on the triangle it is closest to the point, and if that is on its edge.
Vec closest_on(const Triangle& triangle, const Vec& p, bool& edge){
    const auto& [a, b, c] = triangle.at;
    const Vec ab = b - a;
    const Vec ac = c - a;
    const Vec n = cross(ab, ac);
    const double area = dot(n, n);
    edge = false;
    if (area > 0){
        const Vec ap = p - a;
        const double v = dot(cross(ap, ac), n) / area;
        const double w = dot(cross(ab, ap), n) / area;
        if (v >= 0 && w >= 0 && v + w <= 1){
            return a + ab * v + ac * w;
        }
    }
    edge = true;
    Vec best = a;
    double best_distance = std::numeric_limits<double>::max();
    for (size_t c0 = 0; c0 < 3; c0++){
        const Vec& from = triangle.at[c0];
        const Vec along = triangle.at[(c0 + 1) % 3] - from;
        const double size = dot(along, along);
        const double part = size > 0 ? std::clamp(dot(p - from, along) / size, 0.0, 1.0) : 0.0;
        const Vec candidate = from + along * part;
        const Vec away = p - candidate;
        const double distance = dot(away, away);
        if (distance < best_distance){
            best_distance = distance;
            best = candidate;
        }
    }
    return best;
}

//  The line goes through the front of the triangle.
bool goes_through(const Triangle& triangle, const Vec& from, const Vec& to){
    const Vec along = to - from;
    const double against = dot(triangle.normal, along);
    if (!(against < 0)){
        return false;
    }
    const double part = dot(triangle.normal, triangle.at[0] - from) / against;
    if (!(part >= 0 && part <= 1)){
        return false;
    }
    bool edge = false;
    const Vec crossing = from + along * part;
    const Vec closest = closest_on(triangle, crossing, edge);
    //  (The two halves of a doorway: not between them.)
    return !edge || length(crossing - closest) < 1e-6;
}

//  False: nothing can be done with it.
bool read_triangle(Triangle& out, const OrreTriangle& in){
    for (size_t c = 0; c < 3; c++){
        out.at[c] = vec(in.corners[c]);
        if (!usable(out.at[c])){
            return false;
        }
    }
    const Vec side = cross(out.at[1] - out.at[0], out.at[2] - out.at[0]);
    const double size = length(side);
    if (!(size > 1e-6)){
        return false;
    }
    out.normal = vec(in.normal);
    const double given = usable(out.normal) ? length(out.normal) : 0;
    out.normal = given > 0.5 ? out.normal * (1 / given) : side * (1 / size);
    out.event = in.event;
    return true;
}


//  A person, the way the walk needs him.
struct Human{
    int index = 0;
    Vec at;
    double facing = 0;
    double radius = 0;
    bool wanders = false;
    bool over_a_counter = false;
    bool is_item = false;
    bool silent = false;
};

//  What an event does when he walks into it.
struct EventUse{
    uint16_t id = 0;
    //  When he touches it (a door), or only when he is through.
    bool by_touch = false;
    bool by_passing = true;
    bool leaves = false;
};

struct Hits{
    std::array<uint16_t, 4> ids{};
    size_t count = 0;
    //  How many triangles were looked at: what the step cost.
    size_t work = 0;
    void add(uint16_t id){
        for (size_t c = 0; c < count; c++){
            if (ids[c] == id){
                return;
            }
        }
        if (count < ids.size()){
            ids[count++] = id;
        }
    }
};

//  How this walk differs from one without errors.
struct Slip{
    double speed = 1;
    double range = 1;
    //  Where the people are.
    std::vector<Vec> people;
};


//  The player.
struct Body{
    Vec at;
    //  Where he goes, and where he looks (he turns in a few ticks).
    double heading = 0;
    double facing = 0;
    double camera = 0;

    //  The filter of the stick, as in the game: the last reading, the step to it
    //  and the place on the way.
    std::array<int, 2> stick_last{0, 0};
    std::array<double, 2> stick_step{0, 0};
    std::array<double, 2> stick_at{0, 0};
    int stick_readings = 0;

    //  Of the last update, so that it is not worked out again.
    std::array<int, 2> known_tilt{0, 0};
    double known_camera = 1000;
    double known_heading = 0;
    double amount = 0;
    Vec per_update;

    //  How far it is to the next update, and how often in a row he did not move.
    double clock = 0;
    int stuck = 0;

    enum class State : uint8_t{ WALKING, ARRIVED, WRONG_EXIT, FELL, OTHER_TALK };
    State state = State::WALKING;
    uint16_t event = 0;
};


//  The lists of the triangles that matter in each square of the room.
class Squares{
public:
    //  False: that is too much, take bigger squares. (Never when there is only
    //  one of them.)
    bool add(
        const std::vector<Triangle>& triangles, double around,
        double min_x, double min_z, double size, size_t columns, size_t rows
    ){
        const size_t MOST = 5000000;
        size_t looked = 0;
        m_first.assign(columns * rows + 1, 0);
        m_list.clear();
        for (int pass = 0; pass < 2; pass++){
            std::vector<uint32_t> filled(pass == 0 ? 0 : columns * rows, 0);
            size_t all = 0;
            for (size_t t = 0; t < triangles.size(); t++){
                const Triangle& triangle = triangles[t];
                const auto [x0, x1] = std::minmax({triangle.at[0].x, triangle.at[1].x, triangle.at[2].x});
                const auto [z0, z1] = std::minmax({triangle.at[0].z, triangle.at[1].z, triangle.at[2].z});
                if (x1 + around < min_x || x0 - around > min_x + size * (double)columns ||
                    z1 + around < min_z || z0 - around > min_z + size * (double)rows
                ){
                    continue;
                }
                const size_t c0 = square(x0 - around, min_x, size, columns);
                const size_t c1 = square(x1 + around, min_x, size, columns);
                const size_t r0 = square(z0 - around, min_z, size, rows);
                const size_t r1 = square(z1 + around, min_z, size, rows);
                looked += (c1 - c0 + 1) * (r1 - r0 + 1);
                if (looked > 2 * MOST && columns * rows > 1){
                    return false;
                }
                const bool upright_wall = std::abs(triangle.normal.y) < 0.01;
                for (size_t r = r0; r <= r1; r++){
                    for (size_t c = c0; c <= c1; c++){
                        if (upright_wall){
                            //  A long wall that is not along an axis.
                            const double x = min_x + ((double)c + 0.5) * size - triangle.at[0].x;
                            const double z = min_z + ((double)r + 0.5) * size - triangle.at[0].z;
                            if (std::abs(triangle.normal.x * x + triangle.normal.z * z) > around + size + 2){
                                continue;
                            }
                        }
                        const size_t index = r * columns + c;
                        if (pass == 0){
                            m_first[index + 1]++;
                            all++;
                        }else{
                            m_list[m_first[index] + filled[index]++] = (uint32_t)t;
                        }
                    }
                }
            }
            if (pass == 0){
                for (size_t c = 1; c < m_first.size(); c++){
                    m_first[c] += m_first[c - 1];
                }
                m_list.resize(all);
            }
        }
        return true;
    }

    static size_t square(double at, double min, double size, size_t count){
        const double index = std::floor((at - min) / size);
        return index <= 0 ? 0 : std::min((size_t)index, count - 1);
    }

    size_t count(size_t square_index) const{ return m_first[square_index + 1] - m_first[square_index]; }
    bool empty(size_t square_index) const{ return m_first[square_index] == m_first[square_index + 1]; }
    const uint32_t* begin(size_t square_index) const{ return m_list.data() + m_first[square_index]; }
    const uint32_t* end(size_t square_index) const{ return m_list.data() + m_first[square_index + 1]; }

private:
    std::vector<uint32_t> m_first;
    std::vector<uint32_t> m_list;
};

}   //  namespace


////////////////////////////////////////////////////////////////////////////////
//  How the player moves

OrreMotionRules OrreMotionRules::colosseum(){
    return OrreMotionRules();
}
OrreMotionRules OrreMotionRules::pokemon_xd(){
    OrreMotionRules ret;
    ret.radius = 3.5;
    ret.ball_height = 6;
    ret.talk_reach = 3;
    ret.item_angle = 120;
    ret.xd = true;
    return ret;
}

uint32_t OrreRoute::milliseconds() const{
    uint32_t ret = 0;
    for (const Move& move : moves){
        ret += move.ms;
    }
    return ret;
}


struct OrreMotion::Scene{
    OrreMotionRules rules;
    std::vector<Triangle> walls;
    std::vector<Triangle> floor;
    std::vector<Triangle> passages;
    std::vector<Triangle> things;
    std::vector<Human> people;
    std::vector<Vec> homes;
    std::vector<EventUse> uses;
    std::vector<OrreEvent> events;
    std::vector<OrreCamera> cameras;
    bool moving_parts = false;
    size_t floor_from_below = 0;

    double min_x = 0;
    double min_z = 0;
    double size = 8;
    size_t columns = 0;
    size_t rows = 0;
    Squares wall_squares;
    Squares floor_squares;
    Squares passage_squares;

    //  Which walking angle comes from which angle of the stick, from up (0) to
    //  the right (90), in quarters of a degree.
    std::array<double, 361> bent{};

    double tick_step() const{ return (double)TICKS_PER_SECOND / rules.updates_per_second; }
    double update_ms() const{ return 1000.0 / rules.updates_per_second; }
    double full_step() const{ return rules.run_speed / rules.updates_per_second; }

    Scene(const OrreRoom& room, const OrreMotionRules& p_rules)
        : rules(p_rules)
    {
        rules.updates_per_second = std::clamp(rules.updates_per_second, 10u, 120u);
        auto sane = [](double& value, double low, double high, double otherwise){
            value = std::isfinite(value) ? std::clamp(value, low, high) : otherwise;
        };
        const OrreMotionRules defaults;
        sane(rules.radius, 0.5, 20, defaults.radius);
        sane(rules.ball_height, 0, 50, defaults.ball_height);
        sane(rules.body_height, 1, 100, defaults.body_height);
        sane(rules.run_speed, 1, 500, defaults.run_speed);
        sane(rules.walk_speed, 0.5, rules.run_speed, rules.run_speed / 2);
        sane(rules.talk_reach, 0, 100, defaults.talk_reach);
        sane(rules.talk_angle, 1, 180, defaults.talk_angle);
        sane(rules.item_angle, 1, 180, defaults.item_angle);
        sane(rules.stick_range, 40, 127, defaults.stick_range);
        sane(rules.camera_turn, -720, 720, 0);

        for (const OrreRoomPart& part : room.parts){
            moving_parts |= part.moves;
            read(walls, part.walls);
            read(passages, part.passages);
            read(things, part.things);
            std::vector<Triangle> all;
            read(all, part.floor);
            for (Triangle& triangle : all){
                //  The game stands on one side only, and goes by the corners.
                const Vec up = cross(triangle.at[1] - triangle.at[0], triangle.at[2] - triangle.at[0]);
                if (up.y > 1e-6){
                    triangle.normal = up * (1 / length(up));
                    floor.emplace_back(triangle);
                }else if (up.y < -1e-6){
                    floor_from_below++;
                }
            }
        }
        for (const OrrePerson& person : room.people){
            Human human;
            human.index = person.index;
            human.at = vec(person.at);
            human.facing = upright((double)person.facing);
            human.radius = std::isfinite(person.radius) ? std::clamp((double)person.radius, 0.0, 50.0) : 4.0;
            human.wanders = person.wanders;
            human.over_a_counter = person.over_a_counter;
            human.is_item = person.is_item;
            human.silent = person.silent;
            if (usable(human.at)){
                people.emplace_back(human);
                homes.emplace_back(human.at);
            }
        }
        events = room.events;
        for (const OrreEvent& event : events){
            if (event.kind == OrreEvent::Kind::THING){
                continue;
            }
            auto use = std::find_if(uses.begin(), uses.end(), [&](const EventUse& x){ return x.id == event.id; });
            if (use == uses.end()){
                EventUse added;
                added.id = event.id;
                added.by_passing = false;
                use = uses.insert(uses.end(), added);
            }
            (event.kind == OrreEvent::Kind::DOOR ? use->by_touch : use->by_passing) = true;
            use->leaves |= !event.to.empty();
        }
        for (const OrreCamera& camera : room.cameras){
            if (usable(vec(camera.at)) && std::isfinite(camera.turn) && std::abs(camera.turn) < 3600){
                cameras.emplace_back(camera);
            }
        }

        make_squares();

        for (size_t c = 0; c < bent.size(); c++){
            const double angle = radians((double)c / 4);
            std::array<int, 2> tilt = clamp_stick({
                (int)std::lround(rules.stick_range * std::sin(angle)),
                (int)std::lround(rules.stick_range * std::cos(angle)),
            });
            bent[c] = 180 - stick_angle(tilt);
        }
    }

    static void read(std::vector<Triangle>& out, const std::vector<OrreTriangle>& in){
        for (const OrreTriangle& triangle : in){
            Triangle ret;
            if (read_triangle(ret, triangle)){
                out.emplace_back(ret);
            }
        }
    }

    void make_squares(){
        double max_x = -WORLD;
        double max_z = -WORLD;
        min_x = WORLD;
        min_z = WORLD;
        //  (He never comes to a wall where there is no floor.)
        for (const Triangle& triangle : floor){
            for (const Vec& corner : triangle.at){
                min_x = std::min(min_x, corner.x);
                max_x = std::max(max_x, corner.x);
                min_z = std::min(min_z, corner.z);
                max_z = std::max(max_z, corner.z);
            }
        }
        if (min_x > max_x){
            return;
        }
        const double around = rules.radius + 0.01;
        const double margin = 2 * rules.radius + 10;
        min_x -= margin;
        min_z -= margin;
        max_x += margin;
        max_z += margin;
        for (;; size *= 1.5){
            columns = (size_t)((max_x - min_x) / size) + 1;
            rows = (size_t)((max_z - min_z) / size) + 1;
            if (columns * rows > 65536){
                continue;
            }
            if (wall_squares.add(walls, around, min_x, min_z, size, columns, rows) &&
                floor_squares.add(floor, 0, min_x, min_z, size, columns, rows) &&
                passage_squares.add(passages, around + full_step(), min_x, min_z, size, columns, rows)
            ){
                break;
            }
        }
    }

    static constexpr size_t OUTSIDE = (size_t)-1;
    size_t square_at(double x, double z) const{
        const double column = (x - min_x) / size;
        const double row = (z - min_z) / size;
        if (!(column >= 0 && row >= 0 && column < (double)columns && row < (double)rows)){
            return OUTSIDE;
        }
        return (size_t)row * columns + (size_t)column;
    }
    //  Nothing but floor.
    bool open_at(double x, double z) const{
        const size_t square = square_at(x, z);
        return square == OUTSIDE || (wall_squares.empty(square) && passage_squares.empty(square));
    }

    ////////////////////////////////////////////////////////////////////////////
    //  The stick

    //  The hole in the middle and the circle, in whole numbers like the game.
    static std::array<int, 2> clamp_stick(std::array<int, 2> raw){
        for (int& axis : raw){
            axis = std::abs(axis) < STICK_HOLE ? 0 : axis > 0 ? axis - STICK_HOLE : axis + STICK_HOLE;
        }
        const int square = raw[0] * raw[0] + raw[1] * raw[1];
        if (square > STICK_CIRCLE * STICK_CIRCLE){
            const int distance = (int)std::sqrt((double)square);
            for (int& axis : raw){
                axis = axis * STICK_CIRCLE / distance;
            }
        }
        return raw;
    }
    //  Where a tilt goes when the camera is not turned. The game does not use the
    //  angle of the stick: it bends it.
    static double stick_angle(const std::array<int, 2>& tilt){
        const double x = std::abs(tilt[0]) / STICK_WALK;
        const double y = std::abs(tilt[1]) / STICK_WALK;
        const double part = y < 0.001 ? 90 : 90 * std::sin(std::min(x / y, 5.0) / 3.1830988);
        if (tilt[1] > 0){
            return tilt[0] < 0 ? 180 + part : 180 - part;
        }
        return tilt[0] < 0 ? 360 - part : part;
    }

    //  The place of the stick that the game makes of its readings: it comes
    //  there in three or four of them.
    static std::array<int, 2> smooth_stick(Body& body, const std::array<int, 2>& raw){
        if (std::abs(raw[0] - body.stick_last[0]) > 2 || std::abs(raw[1] - body.stick_last[1]) > 2){
            for (size_t c = 0; c < 2; c++){
                body.stick_step[c] = (raw[c] - body.stick_at[c]) / (STICK_READINGS * 0.25);
            }
            body.stick_readings = 0;
        }
        body.stick_last = raw;
        for (size_t c = 0; c < 2; c++){
            body.stick_at[c] += body.stick_step[c];
        }
        if (++body.stick_readings < STICK_READINGS){
            for (double& by : body.stick_step){
                by *= 0.5;
                if (std::abs(by) < 1){
                    //  The game looks at x for both.
                    by = body.stick_step[0] > 0 ? 1 : -1;
                }
            }
        }else{
            body.stick_readings = STICK_READINGS;
        }
        std::array<int, 2> ret;
        for (size_t c = 0; c < 2; c++){
            body.stick_at[c] = body.stick_step[c] < 0
                ? std::max(body.stick_at[c], (double)raw[c])
                : std::min(body.stick_at[c], (double)raw[c]);
            ret[c] = (int)body.stick_at[c];
        }
        return ret;
    }

    double speed_of(double amount) const{
        const double walk = rules.walk_speed;
        if (amount > 1){
            return walk + (amount - 1) * (rules.run_speed - walk);
        }
        if (rules.xd){
            return amount * walk;
        }
        return amount <= 0.4 ? amount / 0.4 * walk / 2 : walk / 2 + (amount - 0.4) / 0.6 * walk / 2;
    }

    //  What the controller sends for this move.
    std::array<int, 2> raw_stick(const OrreRoute::Move& move, double angle_error, double range) const{
        const double size_of = std::min(1.0, std::sqrt(move.x * move.x + move.y * move.y));
        if (!(size_of > 0)){
            return {0, 0};
        }
        const double angle = std::atan2(move.x, move.y) + radians(angle_error);
        const double reach = std::min(127.0, rules.stick_range * range) * size_of;
        return {(int)std::lround(reach * std::sin(angle)), (int)std::lround(reach * std::cos(angle))};
    }

    //  The angle of the stick for a direction, from the way that the camera
    //  looks: 0 up, 90 right.
    OrreRoute::Move stick_for(double from_up) const{
        from_up = upright(from_up);
        double wanted = std::abs(from_up);
        const bool down = wanted > 90;
        if (down){
            wanted = 180 - wanted;
        }
        //  (Along an axis the hole in the middle takes small errors away: the
        //  middle of that, not its end.)
        size_t best = 0;
        if (wanted > 90 - 0.01){
            best = bent.size() - 1;
        }else if (wanted > 0.01){
            for (size_t c = 1; c < bent.size(); c++){
                if (std::abs(bent[c] - wanted) < std::abs(bent[best] - wanted)){
                    best = c;
                }
            }
            if (bent[best] == bent.front()){
                best = 0;
            }else if (bent[best] == bent.back()){
                best = bent.size() - 1;
            }
        }
        const double angle = radians((double)best / 4);
        auto rounded = [](double value){ return (double)std::lround(value * 1000) / 1000; };
        OrreRoute::Move ret;
        ret.x = best == 0 ? 0 : rounded(from_up < 0 ? -std::sin(angle) : std::sin(angle));
        ret.y = best == bent.size() - 1 ? 0 : rounded(down ? -std::cos(angle) : std::cos(angle));
        return ret;
    }

    ////////////////////////////////////////////////////////////////////////////
    //  The camera

    //  The points of the room, those close to him count most. The game takes the
    //  turn as a plain number, also when it goes over 180 degrees.
    double camera_at(const Vec& at) const{
        if (cameras.empty()){
            return rules.camera_turn;
        }
        if (cameras.size() == 1){
            return (double)cameras[0].turn;
        }
        double sum = 0;
        double weights = 0;
        for (const OrreCamera& camera : cameras){
            const Vec away = vec(camera.at) - at;
            const double distance = dot(away, away);
            if (distance < 1){
                return (double)camera.turn;
            }
            sum += (double)camera.turn / distance;
            weights += 1 / distance;
        }
        return sum / weights;
    }

    ////////////////////////////////////////////////////////////////////////////
    //  Walls, people and the floor

    //  Pushes the ball out of the walls. True: it touched one.
    bool push_out(Vec& ball) const{
        bool ret = false;
        const double radius = rules.radius;
        for (int pass = 0; pass < 12; pass++){
            const size_t square = square_at(ball.x, ball.z);
            if (square == OUTSIDE || wall_squares.empty(square)){
                break;
            }
            bool found = false;
            bool on_edge = false;
            Vec from;
            Vec normal;
            double closest = radius * radius;
            for (const uint32_t* c = wall_squares.begin(square); c != wall_squares.end(square); ++c){
                const Triangle& wall = walls[*c];
                const double above = dot(wall.normal, ball - wall.at[0]);
                //  Only from its front.
                if (above < 0 || above >= radius){
                    continue;
                }
                bool edge = false;
                const Vec touched = closest_on(wall, ball, edge);
                const Vec away = ball - touched;
                const double distance = dot(away, away);
                if (distance >= radius * radius){
                    continue;
                }
                //  The game tries all the faces before it tries an edge. (It has
                //  a mark for the edges that count, which we do not have: here
                //  all of them do.)
                if (!edge){
                    found = true;
                    on_edge = false;
                    from = touched;
                    normal = wall.normal;
                    break;
                }
                if (distance < closest){
                    closest = distance;
                    found = true;
                    on_edge = true;
                    from = touched;
                    normal = wall.normal;
                }
            }
            if (!found){
                break;
            }
            ret = true;
            const Vec away = ball - from;
            const double distance = length(away);
            ball = distance > 1e-9 && (on_edge || distance > 1e-3)
                ? from + away * ((radius + 0.0001) / distance)
                : from + normal * (radius + 0.0001);
        }
        return ret;
    }
    //  Something is in the way of a ball that goes from here to there.
    bool wall_between(const Vec& from, const Vec& to) const{
        const Vec along = to - from;
        const double distance = length(along);
        const int steps = std::clamp((int)std::ceil(distance / rules.radius), 1, 1000);
        for (int c = 1; c <= steps; c++){
            Vec ball = from + along * ((double)c / steps);
            if (push_out(ball)){
                return true;
            }
        }
        return false;
    }

    void push_from_people(Vec& at, const std::vector<Vec>& where) const{
        for (int pass = 0; pass < 10; pass++){
            bool found = false;
            for (size_t c = 0; c < people.size(); c++){
                const Vec& other = where[c];
                const double together = people[c].radius + rules.radius;
                double x = at.x - other.x;
                double z = at.z - other.z;
                const double square = x * x + z * z;
                if (square >= together * together ||
                    other.y >= at.y + rules.body_height || other.y + rules.body_height <= at.y
                ){
                    continue;
                }
                double distance = std::sqrt(square);
                if (distance <= 0){
                    distance = x = 1;
                }
                const double scale = (together + 0.0001) / distance;
                at.x = other.x + x * scale;
                at.z = other.z + z * scale;
                found = true;
                break;
            }
            if (!found){
                break;
            }
        }
    }

    //  The floor that he steps on. False: there is none.
    bool floor_below(double x, double z, double ball_y, double feet_y, double& out) const{
        const size_t square = square_at(x, z);
        if (square == OUTSIDE){
            return false;
        }
        std::array<double, 8> heights;
        size_t count = 0;
        for (const uint32_t* c = floor_squares.begin(square); c != floor_squares.end(square) && count < heights.size(); ++c){
            const Triangle& triangle = floor[*c];
            bool inside = true;
            for (size_t i = 0; i < 3 && inside; i++){
                const Vec& a = triangle.at[i];
                const Vec& b = triangle.at[(i + 1) % 3];
                inside = (b.x - a.x) * (z - a.z) - (b.z - a.z) * (x - a.x) <= 1e-9;
            }
            if (inside){
                const Vec& a = triangle.at[0];
                heights[count++] = a.y - (triangle.normal.x * (x - a.x) + triangle.normal.z * (z - a.z)) / triangle.normal.y;
            }
        }
        if (count == 0){
            return false;
        }
        double highest = heights[0];
        double best = 0;
        bool found = false;
        for (size_t c = 0; c < count; c++){
            highest = std::max(highest, heights[c]);
            if (heights[c] - ball_y < STEP_UP && (!found || heights[c] > best)){
                best = heights[c];
                found = true;
            }
        }
        out = found ? best : highest;
        if (rules.xd && std::abs(out - feet_y) >= FALL){
            for (size_t c = 0; c < count; c++){
                if (std::abs(heights[c] - feet_y) < std::abs(out - feet_y)){
                    out = heights[c];
                }
            }
        }
        return true;
    }

    const EventUse& use_of(uint16_t event) const{
        static const EventUse OTHER;
        for (const EventUse& use : uses){
            if (use.id == event){
                return use;
            }
        }
        return OTHER;
    }

    //  One step, as the game does it: people, walls, what he walks through, and
    //  then the floor. False: he fell.
    bool step(Vec& feet, double x, double z, const std::vector<Vec>& where, Hits& hits) const{
        const Vec from{feet.x, feet.y + rules.ball_height, feet.z};
        const Vec along{x - feet.x, 0, z - feet.z};
        const double distance = length(along);
        const int parts = std::clamp((int)std::ceil(distance / rules.radius), 1, 100);
        Vec to = from;
        bool touched = false;
        for (int c = 1; c <= parts && !touched; c++){
            to = from + along * ((double)c / parts);
            if (!people.empty()){
                push_from_people(to, where);
            }
            touched = push_out(to);
        }

        const size_t square = square_at(to.x, to.z);
        if (square != OUTSIDE){
            hits.work += (touched ? 3 : 1) * wall_squares.count(square) + floor_squares.count(square) + passage_squares.count(square);
        }
        if (square != OUTSIDE && !passage_squares.empty(square)){
            for (const uint32_t* c = passage_squares.begin(square); c != passage_squares.end(square); ++c){
                const Triangle& passage = passages[*c];
                const EventUse& use = use_of(passage.event);
                if (use.by_passing && goes_through(passage, from, to)){
                    hits.add(passage.event);
                    continue;
                }
                if (use.by_touch){
                    const Vec ball{x, from.y, z};
                    const double above = dot(passage.normal, ball - passage.at[0]);
                    bool edge = false;
                    if (above >= 0 && above < rules.radius && length(ball - closest_on(passage, ball, edge)) < rules.radius){
                        hits.add(passage.event);
                    }
                }
            }
        }

        double y = 0;
        const bool stands = floor_below(to.x, to.z, to.y, feet.y, y);
        const bool fell = !stands || std::abs(y - feet.y) >= FALL;
        feet = {snap(to.x), snap(y), snap(to.z)};
        return !fell;
    }

    //  One update of the game with the stick like this.
    void update(Body& body, const std::array<int, 2>& raw, const Slip& slip, Hits& hits) const{
        const std::array<int, 2> tilt = clamp_stick(smooth_stick(body, raw));
        if (tilt[0] == 0 && tilt[1] == 0){
            body.heading = body.facing;
            body.amount = 0;
            body.known_tilt = tilt;
            return;
        }
        const std::array<int, 2> now = clamp_stick(raw);
        const bool turns = std::abs(now[0]) >= 2 || std::abs(now[1]) >= 2;
        if (tilt != body.known_tilt || body.camera != body.known_camera || body.heading != body.known_heading){
            body.known_tilt = tilt;
            body.known_camera = body.camera;
            if (turns){
                body.heading = snap(body.camera + stick_angle(tilt));
            }
            body.known_heading = body.heading;
            const double x = tilt[0] / STICK_WALK;
            const double y = tilt[1] / STICK_WALK;
            body.amount = std::min(2.0, std::sqrt(x * x + y * y));
            const double way = speed_of(body.amount) * slip.speed / rules.updates_per_second;
            const double angle = radians(body.heading);
            body.per_update = {way * std::sin(angle), 0, way * std::cos(angle)};
        }

        Vec along = body.per_update;
        if (rules.xd){
            double y = body.at.y;
            if (floor_below(body.at.x + along.x, body.at.z + along.z, body.at.y + rules.ball_height, body.at.y, y) &&
                std::abs(y - body.at.y) < FALL
            ){
                const double way = length(along);
                along = along * (way / std::sqrt(way * way + (y - body.at.y) * (y - body.at.y)));
            }
        }
        const Vec before = body.at;
        if (!step(body.at, before.x + along.x, before.z + along.z, slip.people, hits)){
            body.state = Body::State::FELL;
        }
        body.stuck = flat_distance(before, body.at) < STUCK * length(along) ? body.stuck + 1 : 0;

        if (body.facing != body.heading){
            const double turn = turn_between(body.facing, body.heading);
            const double most = TURN_PER_TICK * body.amount * tick_step();
            body.facing = std::abs(turn) <= most ? body.heading : body.facing + (turn > 0 ? most : -most);
        }

        if (cameras.size() > 1){
            body.camera = snap(0.25 * body.camera + 0.75 * camera_at(body.at));
        }
    }

    ////////////////////////////////////////////////////////////////////////////
    //  A

    //  The place in "people". -1: nobody.
    int talks_to(const Vec& at, double facing, const std::vector<Vec>& where) const{
        int best = -1;
        double best_area = 10000;
        double best_angle = 0;
        for (size_t c = 0; c < people.size(); c++){
            const Human& human = people[c];
            const Vec& other = where[c];
            const Vec away = other - at;
            if (human.silent || length(away) > rules.talk_reach + rules.radius + human.radius){
                continue;
            }
            const double angle = std::abs(turn_between(facing, direction_of(at, other)));
            if (angle > rules.talk_angle){
                continue;
            }
            if (human.is_item){
                if (std::abs(turn_between(human.facing, direction_of(other, at))) > rules.item_angle){
                    continue;
                }
            }else if (!human.over_a_counter && wall_between(at, other)){
                continue;
            }
            const double area = dot(away, away) * radians(angle) / 2;
            if (area < best_area || (area == best_area && angle > best_angle)){
                best_area = area;
                best_angle = angle;
                best = (int)c;
            }
        }
        return best;
    }
    std::vector<uint16_t> looks_at(const Vec& at, double facing) const{
        std::vector<uint16_t> ret;
        const Vec from{at.x, at.y + LOOK_HEIGHT, at.z};
        const double angle = radians(facing);
        const Vec to = from + Vec{std::sin(angle), 0, std::cos(angle)} * LOOK_REACH;
        for (const Triangle& thing : things){
            if (goes_through(thing, from, to) && std::find(ret.begin(), ret.end(), thing.event) == ret.end()){
                ret.emplace_back(thing.event);
            }
        }
        return ret;
    }

    Body start(const Vec& at, double facing) const{
        Body ret;
        ret.at = at;
        ret.facing = snap(upright(facing));
        ret.heading = ret.facing;
        ret.camera = snap(camera_at(at));
        return ret;
    }
};


OrreMotion::OrreMotion(const OrreRoom& room, const OrreMotionRules& rules)
    : m_scene(std::make_unique<const Scene>(room, rules))
{}
OrreMotion::~OrreMotion() = default;
OrreMotion::OrreMotion(OrreMotion&&) noexcept = default;
OrreMotion& OrreMotion::operator=(OrreMotion&&) noexcept = default;

double OrreMotion::camera_turn(const OrrePoint& at) const{
    return m_scene->camera_at(vec(at));
}
OrreRoute::Move OrreMotion::stick(double direction, double camera_turn) const{
    //  (To the right of him the angles get smaller.)
    return m_scene->stick_for(camera_turn + 180 - direction);
}
int OrreMotion::talks_to(const OrreEntry& at) const{
    const int ret = m_scene->talks_to(vec(at.at), (double)at.facing, m_scene->homes);
    return ret < 0 ? -1 : m_scene->people[(size_t)ret].index;
}
std::vector<uint16_t> OrreMotion::looks_at(const OrreEntry& at) const{
    return m_scene->looks_at(vec(at.at), (double)at.facing);
}

OrreWalked OrreMotion::play(const OrreEntry& from, const std::vector<OrreRoute::Move>& moves) const{
    const Scene& scene = *m_scene;
    OrreWalked ret;
    ret.end = from;
    if (!usable(vec(from.at))){
        ret.fell = true;
        return ret;
    }
    Slip slip;
    slip.people = scene.homes;
    Body body = scene.start(vec(from.at), (double)from.facing);
    ret.path.emplace_back(from.at);
    double time = 0;
    auto walk = [&](const std::array<int, 2>& raw, double ms){
        for (body.clock += ms; body.clock >= scene.update_ms() && !ret.left_the_room && !ret.fell; body.clock -= scene.update_ms()){
            Hits hits;
            scene.update(body, raw, slip, hits);
            time += scene.update_ms();
            ret.path.emplace_back(point(body.at));
            ret.fell = body.state == Body::State::FELL;
            for (size_t c = 0; c < hits.count; c++){
                OrreWalked::Event event;
                event.id = hits.ids[c];
                event.ms = (uint32_t)time;
                event.at = point(body.at);
                event.leaves = scene.use_of(event.id).leaves;
                ret.left_the_room |= event.leaves;
                //  (He stands in it for a while: once.)
                if (ret.events.empty() || ret.events.back().id != event.id || ret.events.back().ms + 200 < event.ms){
                    ret.events.emplace_back(event);
                }else{
                    ret.events.back().ms = event.ms;
                }
            }
        }
    };
    for (const OrreRoute::Move& move : moves){
        if (!std::isfinite(move.x) || !std::isfinite(move.y)){
            continue;
        }
        ret.move_starts.emplace_back(ret.path.size() - 1);
        walk(scene.raw_stick(move, 0, 1), std::min((double)move.ms, 600000.0));
        ret.against_a_wall = body.stuck > 0;
    }
    walk({0, 0}, 8 * scene.update_ms());
    ret.end.at = point(body.at);
    ret.end.facing = (float)upright(body.facing);
    return ret;
}


////////////////////////////////////////////////////////////////////////////////
//  Where to

OrreTarget OrreTarget::event(uint16_t event_id){
    OrreTarget ret;
    ret.kind = Kind::EVENT;
    ret.id = event_id;
    return ret;
}
OrreTarget OrreTarget::way_out(std::string to_room, int to_entry){
    OrreTarget ret;
    ret.kind = Kind::WAY_OUT;
    ret.room = std::move(to_room);
    ret.entry = to_entry;
    return ret;
}
OrreTarget OrreTarget::person(int person_index){
    OrreTarget ret;
    ret.kind = Kind::PERSON;
    ret.index = person_index;
    return ret;
}
OrreTarget OrreTarget::place(const OrrePoint& middle, double around){
    OrreTarget ret;
    ret.kind = Kind::PLACE;
    ret.at = middle;
    ret.radius = around;
    return ret;
}
std::string OrreTarget::name() const{
    switch (kind){
    case Kind::EVENT:
        return "event " + std::to_string(id);
    case Kind::WAY_OUT:
        return "the way out to " + room + (entry < 0 ? "" : " (entry " + std::to_string(entry) + ")");
    case Kind::PERSON:
        return "person #" + std::to_string(index);
    case Kind::PLACE:
        return "the place at " + std::to_string(std::lround(at.x)) + ", " + std::to_string(std::lround(at.z));
    }
    return "";
}


////////////////////////////////////////////////////////////////////////////////
//  The search

namespace{

//  Players at once in the search. The first one makes no errors, two are at the
//  worst end of all of them, the others somewhere between.
constexpr size_t TEAM = 7;
//  start x and z, speed, time, stick.
constexpr std::array<std::array<double, 5>, TEAM> TEAM_ERRORS{{
    { 0,  0,  0,  0,  0},
    { 1,  1,  1,  1,  1},
    {-1, -1, -1, -1, -1},
    { 1, -1,  1,  1, -1},
    {-1,  1, -1, -1,  1},
    { 1,  1, -1,  1, -1},
    {-1, -1,  1, -1,  1},
}};
//  A little more than the errors that the route is proven with.
constexpr double TEAM_MARGIN = 1.1;
//  So many of them have to get there before the route is worth a proof.
constexpr size_t TEAM_ENOUGH = 4;
//  A is pressed so often during the last move.
constexpr double PRESS_A = 130;

//  A move is not longer than this.
constexpr double LONGEST_MOVE = 20000;
//  Held longer than needed.
constexpr double HOLD = 100;
constexpr double HOLD_IN_DOOR = 400;

//  What the search pays, in milliseconds: for one more move, a player who is
//  lost, and a unit between them.
constexpr double COST_MOVE = 350;
constexpr double COST_LOST = 15000;
constexpr double COST_SPREAD = 8;
constexpr double COST_WANDERER = 2;
//  The way that is still to go counts more than it takes: the first route that
//  works is good enough, it does not have to be the very shortest.
constexpr double COST_TO_GO = 2;

//  The search ends after this many updates of a player (about a second on a slow
//  computer), whatever the room looks like. The clock would give another route
//  on another computer.
constexpr size_t MOST_UPDATES = 1600000;
constexpr size_t MOST_NODES = 150000;
//  Of routes that not the whole team gets there with.
constexpr size_t MOST_PROOFS = 24;

//  An update takes longer where there are many triangles: so many of them count as
//  one more. And the most of them for the map.
constexpr size_t WORK_OF_UPDATE = 16;
constexpr size_t MOST_MAP_WORK = 30000000;

constexpr double NOWHERE = 1e9;

size_t cost_of(const Hits& hits){ return 1 + hits.work / WORK_OF_UPDATE; }


//  The target, as the search needs it.
struct OrreGoal{
    OrreTarget::Kind kind = OrreTarget::Kind::PLACE;
    //  Walk through one of these.
    std::vector<uint16_t> passages;
    //  Stand in front of this one.
    bool thing = false;
    uint16_t id = 0;
    //  The place in the list of the people.
    size_t human = 0;
    Vec at;
    double radius = 0;
    //  From which side to look at it.
    std::vector<double> facings;

    bool by_walking() const{ return !passages.empty(); }
    bool has(uint16_t event) const{
        return std::find(passages.begin(), passages.end(), event) != passages.end();
    }
};


//  How far it is to the goal from everywhere in the room, on a grid. The player
//  does not walk along it: it only tells the search which way is a good one.
template <typename Scene>
class OrreRouteMap{
    struct Node{
        Vec at;
        int next_here = -1;
        int next = -1;
        double cost = NOWHERE;
        //  Where he walks through the goal from here.
        bool through = false;
        Vec exit;
        double exit_cost = NOWHERE;
        double weight = 1;
    };
    struct Edge{
        int from;
        int to;
        double way;
    };

public:
    OrreRouteMap(const Scene& scene, const OrreGoal& goal, const Vec& start, OrrePatience& patience)
        : m_scene(scene)
        , m_patience(patience)
    {
        const double wide = (double)scene.columns * scene.size;
        const double deep = (double)scene.rows * scene.size;
        m_size = std::clamp(std::sqrt(wide * deep / 40000), 2.5, 1000.0);
        m_columns = (size_t)(wide / m_size) + 1;
        m_rows = (size_t)(deep / m_size) + 1;
        m_first.assign(m_columns * m_rows, -1);

        //  Those who wander do not block it, their circle costs more.
        m_where = scene.homes;
        for (size_t c = 0; c < m_where.size(); c++){
            if (scene.people[c].wanders){
                m_where[c].y = 10 * WORLD;
            }
        }

        std::vector<Edge> edges;
        node_at(start);
        for (size_t c = 0; c < m_nodes.size(); c++){
            if (m_nodes.size() >= MOST_NODES || m_work >= MOST_MAP_WORK){
                m_too_big = true;
                break;
            }
            look_around((int)c, goal, edges);
        }
        measure(goal, edges);
    }

    bool reaches() const{ return m_reaches; }
    //  It is not all there.
    bool too_big() const{ return m_too_big; }

    //  The closest that he can get to this.
    double closest_to(const Vec& at) const{
        double ret = NOWHERE;
        for (const Node& node : m_nodes){
            ret = std::min(ret, length(node.at - at));
        }
        return ret;
    }

    //  The node of this place. -1: none.
    int find(const Vec& at) const{
        const double x = std::floor((at.x - m_scene.min_x) / m_size);
        const double z = std::floor((at.z - m_scene.min_z) / m_size);
        int ret = -1;
        double best = NOWHERE;
        for (int ring = 0; ring <= 1 && ret < 0; ring++){
            for (int dz = -ring; dz <= ring; dz++){
                for (int dx = -ring; dx <= ring; dx++){
                    if (!(x + dx >= 0 && z + dz >= 0 && x + dx < (double)m_columns && z + dz < (double)m_rows)){
                        continue;
                    }
                    const size_t cell = (size_t)(z + dz) * m_columns + (size_t)(x + dx);
                    for (int node = m_first[cell]; node >= 0; node = m_nodes[(size_t)node].next_here){
                        const Vec& other = m_nodes[(size_t)node].at;
                        if (std::abs(other.y - at.y) >= 8){
                            continue;
                        }
                        const double distance = m_nodes[(size_t)node].cost + 2 * flat_distance(other, at);
                        if (distance < best){
                            best = distance;
                            ret = node;
                        }
                    }
                }
            }
        }
        return ret;
    }
    double to_go(const Vec& at) const{
        const int node = find(at);
        return node < 0 ? NOWHERE : m_nodes[(size_t)node].cost + 0.5 * flat_distance(m_nodes[(size_t)node].at, at);
    }
    //  The places on the way from here, the goal at the end.
    std::vector<Vec> path_from(const Vec& at) const{
        std::vector<Vec> ret;
        for (int node = find(at); node >= 0 && ret.size() < m_nodes.size(); node = m_nodes[(size_t)node].next){
            const Node& here = m_nodes[(size_t)node];
            if (here.cost >= NOWHERE){
                break;
            }
            ret.emplace_back(here.at);
            if (here.next < 0 && here.through){
                ret.emplace_back(here.exit);
            }
        }
        return ret;
    }

    //  Straight from here to there: where that ends, and what he walks through.
    //  False: he falls.
    bool glide(Vec& feet, const Vec& to, Hits& hits) const{
        const double distance = flat_distance(feet, to);
        const int steps = std::clamp((int)std::ceil(distance / 1.5), 1, 2000);
        const Vec along = (to - feet) * (1.0 / steps);
        for (int c = 0; c < steps; c++){
            const size_t before = hits.work;
            const bool stands = m_scene.step(feet, feet.x + along.x, feet.z + along.z, m_where, hits);
            m_patience.spend(4 + hits.work - before);
            if (!stands){
                return false;
            }
        }
        return true;
    }

private:
    size_t cell_of(const Vec& at) const{
        const size_t column = Squares::square(at.x, m_scene.min_x, m_size, m_columns);
        const size_t row = Squares::square(at.z, m_scene.min_z, m_size, m_rows);
        return row * m_columns + column;
    }

    //  Finds the node here, or makes one.
    int node_at(const Vec& at){
        const size_t cell = cell_of(at);
        for (int node = m_first[cell]; node >= 0; node = m_nodes[(size_t)node].next_here){
            if (std::abs(m_nodes[(size_t)node].at.y - at.y) < 6){
                return node;
            }
        }
        Node added;
        added.at = at;
        //  The middle of the square, when he can stand there.
        if (!m_nodes.empty()){
            Vec middle = at;
            Hits hits;
            const Vec wanted = middle_of(cell, at.y);
            if (glide(middle, wanted, hits) && hits.count == 0 && cell_of(middle) == cell){
                added.at = middle;
            }
        }
        added.next_here = m_first[cell];
        m_first[cell] = (int)m_nodes.size();
        for (size_t c = 0; c < m_scene.people.size(); c++){
            if (m_scene.people[c].wanders &&
                flat_distance(added.at, m_scene.homes[c]) < WANDER + m_scene.people[c].radius + m_scene.rules.radius
            ){
                added.weight = 4;
            }
        }
        m_nodes.emplace_back(added);
        return m_first[cell];
    }
    Vec middle_of(size_t cell, double y) const{
        return {
            m_scene.min_x + ((double)(cell % m_columns) + 0.5) * m_size, y,
            m_scene.min_z + ((double)(cell / m_columns) + 0.5) * m_size,
        };
    }

    void look_around(int index, const OrreGoal& goal, std::vector<Edge>& edges){
        const Vec at = m_nodes[(size_t)index].at;
        const size_t cell = cell_of(at);
        const Vec middle = middle_of(cell, at.y);
        for (int dz = -1; dz <= 1; dz++){
            for (int dx = -1; dx <= 1; dx++){
                if (dx == 0 && dz == 0){
                    continue;
                }
                const Vec wanted{middle.x + dx * m_size, at.y, middle.z + dz * m_size};
                Vec feet = at;
                Hits hits;
                bool stands;
                if (clear(at, wanted)){
                    stands = m_scene.step(feet, wanted.x, wanted.z, m_where, hits);
                    m_patience.spend(4 + hits.work);
                }else{
                    stands = glide(feet, wanted, hits);
                }
                m_work += 4 + hits.work;
                const double way = flat_distance(at, feet);
                bool wrong = false;
                bool through = false;
                for (size_t c = 0; c < hits.count; c++){
                    if (goal.has(hits.ids[c])){
                        through = true;
                        break;
                    }
                    if (m_scene.use_of(hits.ids[c]).leaves){
                        wrong = true;
                        break;
                    }
                }
                if (through){
                    Node& node = m_nodes[(size_t)index];
                    node.through = true;
                    const double cost = flat_distance(at, wanted);
                    if (cost < node.exit_cost){
                        node.exit_cost = cost;
                        node.exit = wanted;
                    }
                    continue;
                }
                if (wrong){
                    m_nodes[(size_t)index].weight = std::max(m_nodes[(size_t)index].weight, 3.0);
                    continue;
                }
                if (!stands || cell_of(feet) == cell){
                    continue;
                }
                const int other = node_at(feet);
                if (other != index){
                    edges.emplace_back(Edge{index, other, std::max(way, 0.1)});
                }
            }
        }
    }
    //  Nothing there but floor.
    bool clear(const Vec& from, const Vec& to) const{
        if (!m_scene.open_at(from.x, from.z) || !m_scene.open_at(to.x, to.z) ||
            !m_scene.open_at((from.x + to.x) / 2, (from.z + to.z) / 2) ||
            m_size > m_scene.rules.radius * 1.5
        ){
            return false;
        }
        for (size_t c = 0; c < m_where.size(); c++){
            if (flat_distance(m_where[c], from) < m_scene.people[c].radius + m_scene.rules.radius + 2 * m_size){
                return false;
            }
        }
        return true;
    }

    bool is_goal(const Vec& at, const OrreGoal& goal) const{
        if (goal.by_walking()){
            return false;
        }
        const auto& rules = m_scene.rules;
        if (goal.kind == OrreTarget::Kind::PERSON){
            const Vec& other = m_scene.homes[goal.human];
            const double most = rules.talk_reach + rules.radius + m_scene.people[goal.human].radius;
            if (length(other - at) > most - std::min(1.5, rules.talk_reach / 4)){
                return false;
            }
            return m_scene.talks_to(at, direction_of(at, other), m_scene.homes) == (int)goal.human;
        }
        if (goal.thing){
            for (double facing : goal.facings){
                const std::vector<uint16_t> seen = m_scene.looks_at(at, facing);
                if (std::find(seen.begin(), seen.end(), goal.id) != seen.end() &&
                    m_scene.talks_to(at, facing, m_scene.homes) < 0
                ){
                    return true;
                }
            }
            return false;
        }
        return flat_distance(at, goal.at) <= std::max(goal.radius * 0.6, std::min(goal.radius, m_size * 0.75)) &&
            std::abs(at.y - goal.at.y) < FALL;
    }

    //  From the goal back to everywhere.
    void measure(const OrreGoal& goal, std::vector<Edge>& edges){
        std::vector<size_t> first(m_nodes.size() + 1, 0);
        for (const Edge& edge : edges){
            first[(size_t)edge.to + 1]++;
        }
        for (size_t c = 1; c < first.size(); c++){
            first[c] += first[c - 1];
        }
        std::vector<size_t> filled(m_nodes.size(), 0);
        std::vector<Edge> back(edges.size());
        for (const Edge& edge : edges){
            back[first[(size_t)edge.to] + filled[(size_t)edge.to]++] = edge;
        }

        //  (Whole numbers, and the place in the list when they are the same: so
        //  it does not depend on the last digit.)
        using Item = std::pair<int64_t, int>;
        std::priority_queue<Item, std::vector<Item>, std::greater<Item>> open;
        auto rounded = [](double cost){ return (int64_t)std::llround(cost * 1000); };
        for (size_t c = 0; c < m_nodes.size(); c++){
            Node& node = m_nodes[c];
            if (node.through){
                node.cost = node.exit_cost;
            }else if (is_goal(node.at, goal)){
                node.cost = 0;
            }else{
                continue;
            }
            m_reaches |= c == 0;
            open.emplace(rounded(node.cost), (int)c);
        }
        while (!open.empty()){
            const auto [cost, index] = open.top();
            open.pop();
            if (cost > rounded(m_nodes[(size_t)index].cost)){
                continue;
            }
            for (size_t c = first[(size_t)index]; c < first[(size_t)index + 1]; c++){
                const Edge& edge = back[c];
                Node& from = m_nodes[(size_t)edge.from];
                const double through_here = m_nodes[(size_t)index].cost + edge.way * from.weight;
                if (rounded(through_here) < rounded(from.cost)){
                    from.cost = through_here;
                    from.next = index;
                    open.emplace(rounded(through_here), edge.from);
                }
            }
        }
        m_reaches = !m_nodes.empty() && m_nodes[0].cost < NOWHERE;
    }

private:
    const Scene& m_scene;
    double m_size = 4;
    size_t m_columns = 1;
    size_t m_rows = 1;
    std::vector<int> m_first;
    std::vector<Node> m_nodes;
    std::vector<Vec> m_where;
    OrrePatience& m_patience;
    size_t m_work = 0;
    bool m_too_big = false;
    bool m_reaches = false;
};

}   //  namespace


namespace{

template <typename Scene>
class OrreSearch{
    using State = Body::State;
    using Move = OrreRoute::Move;
    using Team = std::array<Body, TEAM>;

    struct Plan{
        Team team;
        int parent = -1;
        Move move;
        size_t moves = 0;
        double time = 0;
        //  Without what is still to go.
        double cost = 0;
        //  How far they are from each other.
        double spread = 0;
    };

public:
    struct Candidate{
        std::vector<Move> moves;
        double cost = 0;
        //  The whole team gets there.
        bool all = false;
        bool press_a = false;
        //  The plans after each move but the last one.
        std::vector<size_t> plans;
    };

    OrreSearch(
        const Scene& scene, const OrreRouteMap<Scene>& map, const OrreGoal& goal, const OrreErrors& errors,
        OrrePatience& patience
    )
        : m_scene(scene), m_map(map), m_goal(goal), m_errors(errors), m_patience(patience)
    {
        for (size_t c = 0; c < TEAM; c++){
            Slip& slip = m_slips[c];
            slip.speed = 1 + TEAM_MARGIN * TEAM_ERRORS[c][2] * errors.speed;
            slip.range = 1 + TEAM_MARGIN * TEAM_ERRORS[c][2] * errors.stick_range;
            slip.people = scene.homes;
            for (size_t i = 0; c > 0 && i < slip.people.size(); i++){
                if (scene.people[i].wanders){
                    const double angle = radians(60 * (double)c + 25 * (double)i);
                    slip.people[i] = slip.people[i] + Vec{std::sin(angle), 0, std::cos(angle)} * WANDER;
                }
            }
        }
    }

    void start(const OrreEntry& from){
        Plan plan;
        for (size_t c = 0; c < TEAM; c++){
            plan.team[c] = m_scene.start(
                shifted(
                    m_scene, vec(from.at), TEAM_MARGIN * TEAM_ERRORS[c][0] * m_errors.start,
                    TEAM_MARGIN * TEAM_ERRORS[c][1] * m_errors.start, m_slips[c].people
                ),
                (double)from.facing
            );
            //  Not all of them at the same moment of an update.
            plan.team[c].clock = m_scene.update_ms() * (double)c / TEAM;
        }
        add(plan);
    }

    //  Where he stands when he is not quite where he should be: not in a wall.
    static Vec shifted(const Scene& scene, const Vec& at, double x, double z, const std::vector<Vec>& people){
        Vec feet = at;
        Hits hits;
        if ((x != 0 || z != 0) && scene.step(feet, at.x + x, at.z + z, people, hits) && hits.count == 0){
            return feet;
        }
        return at;
    }

    //  The next routes that this team gets there with. False: that was all.
    bool search(std::vector<Candidate>& found){
        found.clear();
        while (!m_open.empty() && m_updates < MOST_UPDATES){
            const size_t index = (size_t)-m_open.top().second;
            m_open.pop();
            if (is_dropped(index)){
                continue;
            }
            expand(index, found);
            if (!found.empty()){
                return true;
            }
        }
        return false;
    }

    size_t spent() const{ return m_updates; }
    //  The proofs take their time too.
    void add_updates(size_t updates){ m_updates += updates; }
    //  Too many walks got lost before they were here: nothing that begins like
    //  this is of any use.
    void drop(size_t plan){ m_dropped[plan] = true; }

private:
    bool is_dropped(size_t index) const{
        for (int plan = (int)index; plan >= 0; plan = m_plans[(size_t)plan].parent){
            if (m_dropped[(size_t)plan]){
                return true;
            }
        }
        return false;
    }
    double ms_of(size_t updates) const{ return (double)updates * m_scene.update_ms(); }

    //  A plan in the list of those to go on with.
    void add(const Plan& plan){
        Vec middle;
        double lost = 0;
        double to_go = 0;
        double walking = 0;
        for (const Body& body : plan.team){
            if (body.state == State::WRONG_EXIT || body.state == State::FELL){
                lost++;
            }else if (body.state == State::WALKING){
                middle = middle + body.at;
                to_go += std::min(m_map.to_go(body.at), 5000.0);
                walking++;
            }
        }
        if (walking == 0){
            return;
        }
        middle = middle * (1 / walking);
        double spread = 0;
        for (const Body& body : plan.team){
            if (body.state == State::WALKING){
                spread += std::pow(flat_distance(body.at, middle), 2);
            }
        }
        spread = std::sqrt(spread / walking);

        const double unit = 1000 / m_scene.rules.run_speed;
        const double cost = plan.cost + lost * COST_LOST +
            (COST_TO_GO * to_go / walking + COST_SPREAD * spread) * unit + (m_goal.by_walking() ? 0 : 300);
        const std::array<int, 4> place{
            (int)std::floor(middle.x / 3), (int)std::floor(middle.z / 3), (int)std::floor(middle.y / 8),
            (int)std::min(spread / 2, 3.0),
        };
        const int64_t rounded = (int64_t)std::llround(cost);
        const auto known = m_known.find(place);
        if (known != m_known.end() && known->second <= rounded){
            return;
        }
        m_known[place] = rounded;
        m_plans.emplace_back(plan);
        m_plans.back().spread = spread;
        m_dropped.emplace_back(false);
        //  (The earlier one of two that cost the same.)
        m_open.emplace(-rounded, -(int64_t)(m_plans.size() - 1));
    }

    //  Walks the whole team one way until nobody gets on, or for so many
    //  updates, and keeps every step.
    void walk(const Plan& plan, const Move& move, size_t most, size_t from, size_t to){
        for (size_t c = from; c < to; c++){
            std::vector<Body>& steps = m_steps[c];
            steps.clear();
            steps.emplace_back(plan.team[c]);
            m_stopped[c] = false;
            if (plan.team[c].state != State::WALKING){
                m_stopped[c] = true;
                continue;
            }
            steps.back().stuck = 0;
            const std::array<int, 2> raw = m_scene.raw_stick(
                move, (plan.moves % 2 == 0 ? 1 : c >= 5 ? -1 : 1) * TEAM_MARGIN * TEAM_ERRORS[c][4] * m_errors.stick_angle, m_slips[c].range
            );
            const size_t limit = c == 0 ? most : std::min(most, m_steps[0].size() + 40);
            while (steps.size() <= limit){
                Body body = steps.back();
                Hits hits;
                m_scene.update(body, raw, m_slips[c], hits);
                m_updates += cost_of(hits);
                m_patience.spend(WORK_OF_UPDATE + hits.work);
                judge(body, hits);
                steps.emplace_back(body);
                if (body.state != State::WALKING || body.stuck >= STUCK_UPDATES){
                    m_stopped[c] = true;
                    break;
                }
            }
        }
    }
    void judge(Body& body, const Hits& hits) const{
        for (size_t c = 0; c < hits.count; c++){
            const bool wanted = m_goal.has(hits.ids[c]);
            if (wanted || m_scene.use_of(hits.ids[c]).leaves){
                body.state = wanted ? State::ARRIVED : State::WRONG_EXIT;
                body.event = hits.ids[c];
                return;
            }
        }
    }

    //  The team after so long on this way.
    void offer(const Plan& plan, size_t index, Move move, double ms, std::vector<Candidate>& found){
        ms = std::ceil(ms / 10) * 10;
        if (ms < 60 || ms > LONGEST_MOVE + 2000){
            return;
        }
        move.ms = (uint32_t)ms;
        Plan next;
        next.parent = (int)index;
        next.move = move;
        next.moves = plan.moves + 1;
        size_t arrived = 0;
        size_t lost = 0;
        double wander = 0;
        for (size_t c = 0; c < TEAM; c++){
            const std::vector<Body>& steps = m_steps[c];
            const double clock = plan.team[c].clock + ms + TEAM_MARGIN * TEAM_ERRORS[c][3] * m_errors.move_ms;
            const size_t updates = (size_t)std::max(0.0, clock / m_scene.update_ms());
            //  (Who stands still or is out stays there.)
            next.team[c] = steps[std::min(updates, steps.size() - 1)];
            next.team[c].clock = std::max(0.0, clock - ms_of(updates));
            arrived += next.team[c].state == State::ARRIVED;
            lost += next.team[c].state == State::WRONG_EXIT || next.team[c].state == State::FELL;
            if (c == 0){
                for (size_t i = 0; i < std::min(updates, steps.size()); i++){
                    wander += in_circle(steps[i].at) ? m_scene.update_ms() : 0;
                }
            }
        }
        if (next.team[0].state == State::WRONG_EXIT || next.team[0].state == State::FELL || lost > 2){
            return;
        }
        next.time = plan.time + ms;
        next.cost = plan.cost + ms + COST_MOVE + COST_WANDERER * wander;

        if (m_goal.by_walking()){
            if (next.team[0].state == State::ARRIVED && arrived >= TEAM_ENOUGH){
                found.emplace_back(candidate(next, arrived));
                if (arrived == TEAM){
                    return;
                }
            }
        }else if (m_map.to_go(next.team[0].at) < 15){
            size_t there = 0;
            size_t called = 0;
            for (size_t c = 0; c < TEAM; c++){
                const bool stands = next.team[c].state == State::WALKING && stands_there(m_scene, m_goal, next.team[c], m_slips[c]);
                there += stands;
                called += stands || calls_out(c, next.team[c]);
                if (c == 0 && called == 0){
                    break;
                }
            }
            if (there >= TEAM_ENOUGH){
                found.emplace_back(candidate(next, there));
            }
            if (there == TEAM){
                return;
            }
            if (called > there && called >= TEAM_ENOUGH){
                found.emplace_back(candidate(next, called, true));
                if (called == TEAM){
                    return;
                }
            }
        }
        //  (Also when most of them are there: one move more may help the others.)
        if (next.moves < 40){
            add(next);
        }
    }
    //  Somebody answers when A is pressed on the way.
    bool calls_out(size_t c, const Body& last) const{
        if (m_goal.kind != OrreTarget::Kind::PERSON && !m_goal.thing){
            return false;
        }
        const size_t every = (size_t)(PRESS_A / m_scene.update_ms());
        for (size_t i = every; i < m_steps[c].size(); i += every){
            const Body& body = m_steps[c][i];
            if (body.clock > last.clock && length(body.at - last.at) < 0.01){
                break;
            }
            if (length(body.at - m_goal.at) < 40){
                const int answer = answers(m_scene, m_goal, body, m_slips[c]);
                if (answer != 0){
                    return answer > 0;
                }
            }
        }
        return false;
    }
    bool in_circle(const Vec& at) const{
        for (size_t c = 0; c < m_scene.people.size(); c++){
            if (m_scene.people[c].wanders && std::abs(at.y - m_scene.homes[c].y) < m_scene.rules.body_height &&
                flat_distance(at, m_scene.homes[c]) < WANDER + m_scene.people[c].radius + m_scene.rules.radius
            ){
                return true;
            }
        }
        return false;
    }
    Candidate candidate(const Plan& last, size_t there, bool press_a = false) const{
        Candidate ret;
        ret.press_a = press_a;
        ret.all = there == TEAM;
        ret.cost = last.cost;
        for (const Plan* plan = &last; plan->parent >= 0; plan = &m_plans[(size_t)plan->parent]){
            ret.moves.emplace_back(plan->move);
            if (plan->parent > 0){
                ret.plans.emplace_back((size_t)plan->parent);
            }
        }
        std::reverse(ret.moves.begin(), ret.moves.end());
        std::reverse(ret.plans.begin(), ret.plans.end());
        return ret;
    }

public:
    //  He lets go of the stick: is he where he should be?
    static bool stands_there(const Scene& scene, const OrreGoal& goal, Body body, const Slip& slip){
        for (int c = 0; c < 8; c++){
            Hits hits;
            scene.update(body, {0, 0}, slip, hits);
            for (size_t i = 0; i < hits.count; i++){
                if (scene.use_of(hits.ids[i]).leaves){
                    return false;
                }
            }
        }
        if (body.state != State::WALKING){
            return false;
        }
        if (goal.kind == OrreTarget::Kind::PERSON || goal.thing){
            return answers(scene, goal, body, slip) > 0;
        }
        return flat_distance(body.at, goal.at) <= goal.radius && std::abs(body.at.y - goal.at.y) < FALL;
    }
    //  What A does here: 1 what we want, 0 nothing, -1 something else.
    static int answers(const Scene& scene, const OrreGoal& goal, const Body& body, const Slip& slip){
        const int person = scene.talks_to(body.at, body.facing, slip.people);
        if (person >= 0){
            return goal.kind == OrreTarget::Kind::PERSON && person == (int)goal.human ? 1 : -1;
        }
        const std::vector<uint16_t> seen = scene.looks_at(body.at, body.facing);
        if (seen.empty()){
            return 0;
        }
        return goal.thing && std::find(seen.begin(), seen.end(), goal.id) != seen.end() ? 1 : -1;
    }

private:
    //  The moves that make sense from here.
    void expand(size_t index, std::vector<Candidate>& found){
        const Plan plan = m_plans[index];
        const Body& first = plan.team[0];
        const double up = first.camera + 180;

        struct Way{
            double direction;
            //  He should stop here at the latest. (Not with a wall behind it.)
            bool has_end;
            Vec end;
        };
        std::vector<Way> ways;
        auto add_way = [&](double direction, const Vec* end){
            for (const Way& way : ways){
                if (std::abs(turn_between(way.direction, direction)) < (end == nullptr ? 5 : 0.5) && (end == nullptr || way.has_end)){
                    return;
                }
            }
            ways.emplace_back(Way{upright(direction), end != nullptr, end == nullptr ? Vec{} : *end});
        };

        //  Straight at the goal's place, to look at it.
        if (m_goal.kind == OrreTarget::Kind::PERSON){
            const Vec& other = m_scene.homes[m_goal.human];
            if (length(other - first.at) < 120){
                add_way(direction_of(first.at, other), &other);
            }
        }else if (m_goal.thing && length(m_goal.at - first.at) < 120){
            for (double facing : m_goal.facings){
                if (std::abs(turn_between(facing, direction_of(first.at, m_goal.at))) < 60){
                    add_way(facing, nullptr);
                }
            }
            add_way(direction_of(first.at, m_goal.at), nullptr);
        }
        //  The farthest place on the way that he can go straight to, and one half
        //  way there.
        const std::vector<Vec> way = m_map.path_from(first.at);
        size_t seen = 0;
        for (size_t step = 1, c = 0; c < way.size(); c += step){
            Vec feet = first.at;
            Hits hits;
            const bool stands = m_map.glide(feet, way[c], hits);
            m_updates += 2 + hits.work / WORK_OF_UPDATE;
            const bool arrives = c + 1 == way.size() && m_goal.by_walking() && hits.count > 0;
            if (stands && (arrives || flat_distance(feet, way[c]) < 1.0)){
                seen = c;
                step = std::max<size_t>(1, c / 4);
            }else if (c > seen + 8){
                break;
            }else{
                step = 1;
            }
        }
        if (!way.empty()){
            for (size_t place : {way.size() - 1, seen, seen / 2}){
                if (place <= seen && (place > 0 || way.size() == 1) && flat_distance(first.at, way[place]) > 1.5){
                    add_way(direction_of(first.at, way[place]), &way[place]);
                }
            }
        }
        //  The four main ways of the stick are exact, whatever the console makes
        //  of it. Those between them press him into corners.
        for (int c = 0; c < 8; c++){
            add_way(up + 45 * c, nullptr);
        }
        //  Most walls are along an axis.
        for (int c = 0; c < 8; c++){
            add_way(45 * c, nullptr);
        }

        for (const Way& go : ways){
            try_way(plan, index, go.direction, go.has_end ? &go.end : nullptr, found);
        }
    }

    void try_way(const Plan& plan, size_t index, double direction, const Vec* end, std::vector<Candidate>& found){
        const Body& first = plan.team[0];
        Move move = m_scene.stick_for(first.camera + 180 - direction);
        const size_t longest = (size_t)(LONGEST_MOVE / m_scene.update_ms());
        if (end != nullptr && m_scene.cameras.size() > 1){
            //  The camera turns on the way, and the way with it: aim beside it.
            double aim = direction;
            for (int c = 0; c < 2; c++){
                const Body last = alone(first, move, *end, longest);
                const double miss = turn_between(direction_of(first.at, last.at), direction_of(first.at, *end));
                if (std::abs(miss) < 1 || std::abs(miss) > 45){
                    break;
                }
                aim += miss;
                move = m_scene.stick_for(first.camera + 180 - aim);
            }
        }
        walk(plan, move, longest, 0, 1);

        //  A way that does not bring him closer is only good for a wall that
        //  brings the team together again.
        const std::vector<Body>& steps = m_steps[0];
        const double from_here = m_map.to_go(first.at);
        double best = NOWHERE;
        for (size_t c = 1; c < steps.size(); c += 2){
            best = std::min(best, m_map.to_go(steps[c].at));
        }
        if (end == nullptr && best > from_here - 3 && steps.back().state == State::WALKING && (
            plan.spread < 2.5 || m_map.to_go(steps.back().at) > from_here + 80
        )){
            return;
        }
        walk(plan, move, longest, 1, TEAM);

        std::array<double, 8> times;
        size_t count = 0;
        auto add_time = [&](double ms){
            for (size_t c = 0; c < count; c++){
                if (std::abs(times[c] - ms) < 60){
                    return;
                }
            }
            if (count < times.size()){
                times[count++] = ms;
            }
        };

        //  Until nobody gets on.
        size_t stops = 0;
        double stopped_at = 0;
        size_t arrived = 0;
        for (size_t c = 0; c < TEAM; c++){
            if (m_stopped[c]){
                stops++;
                const double back = m_steps[c].back().state == State::WALKING ? (double)(STUCK_UPDATES - 1) : 0;
                stopped_at = std::max(stopped_at, ms_of(m_steps[c].size() - 1) - back * m_scene.update_ms());
                arrived += m_steps[c].back().state == State::ARRIVED;
            }
        }
        if (stops >= TEAM - 1 && stopped_at > 0){
            add_time(stopped_at + m_errors.move_ms + (arrived >= TEAM_ENOUGH ? HOLD_IN_DOOR : HOLD));
        }

        //  Where the rest of the way is the shortest: the first time and of all.
        size_t shortest = 0;
        size_t first_shortest = 0;
        size_t still = 0;
        best = NOWHERE;
        for (size_t c = 1; c < steps.size(); c += 2){
            const double cost = m_map.to_go(steps[c].at);
            if (cost < best - 0.5){
                best = cost;
                shortest = c;
                still = c;
            }else if (cost < best + 0.5 && c == still + 2){
                still = c;
            }else if (cost > best + 6 && first_shortest == 0){
                first_shortest = (shortest + still) / 2;
            }
        }
        //  (The middle of the places that are all as good.)
        shortest = (shortest + still) / 2;
        if (best < NOWHERE){
            for (size_t c : {first_shortest, shortest}){
                if (c > 0){
                    add_time(ms_of(c));
                }
            }
        }
        if (end != nullptr){
            size_t closest = 0;
            for (size_t c = 1; c < steps.size(); c++){
                if (flat_distance(steps[c].at, *end) < flat_distance(steps[closest].at, *end) - 0.01){
                    closest = c;
                }
            }
            if (m_goal.kind == OrreTarget::Kind::PERSON){
                //  Not into him: he slides off to the side.
                const double together = m_scene.rules.radius + m_scene.people[m_goal.human].radius;
                for (double gap : {0.8, 0.5, 0.2, 0.0}){
                    for (size_t c = 1; c < steps.size(); c++){
                        if (flat_distance(steps[c].at, *end) <= together + 0.05 + gap * m_scene.rules.talk_reach){
                            add_time(ms_of(c));
                            break;
                        }
                    }
                }
            }else if (closest > 0){
                add_time(ms_of(closest));
            }
        }
        for (size_t c = 0; c < count; c++){
            offer(plan, index, move, times[c], found);
        }
    }

    //  Where the one without errors comes closest to the end.
    Body alone(Body body, const Move& move, const Vec& end, size_t longest){
        const std::array<int, 2> raw = m_scene.raw_stick(move, 0, 1);
        const double whole = flat_distance(body.at, end);
        const size_t most = std::min(longest, (size_t)(whole / m_scene.full_step()) + 2);
        for (size_t c = 0; c < most && body.state == State::WALKING; c++){
            Hits hits;
            m_scene.update(body, raw, m_slips[0], hits);
            m_updates += cost_of(hits);
            if (hits.count > 0){
                break;
            }
        }
        return body;
    }

private:
    const Scene& m_scene;
    const OrreRouteMap<Scene>& m_map;
    const OrreGoal& m_goal;
    const OrreErrors& m_errors;
    OrrePatience& m_patience;
    std::array<Slip, TEAM> m_slips;

    std::vector<Plan> m_plans;
    std::vector<bool> m_dropped;
    std::priority_queue<std::pair<int64_t, int64_t>> m_open;
    std::map<std::array<int, 4>, int64_t> m_known;
    size_t m_updates = 0;

    std::array<std::vector<Body>, TEAM> m_steps;
    std::array<bool, TEAM> m_stopped{};
};


std::string percent(double part){
    return std::to_string((int)std::floor(part * 100 + 0.0001)) + "%";
}

//  Empty: found it.
template <typename Scene>
std::string read_goal(const Scene& scene, const OrreTarget& to, OrreGoal& goal){
    goal.kind = to.kind;
    goal.id = to.id;
    switch (to.kind){
    case OrreTarget::Kind::EVENT:
        for (const Triangle& passage : scene.passages){
            if (passage.event == to.id){
                goal.passages = {to.id};
                return "";
            }
        }
        for (const Triangle& thing : scene.things){
            if (thing.event == to.id){
                const double facing = direction_of(Vec(), Vec() - thing.normal);
                if (std::abs(thing.normal.y) < 0.9 && std::none_of(
                    goal.facings.begin(), goal.facings.end(),
                    [&](double x){ return std::abs(turn_between(x, facing)) < 1; }
                )){
                    goal.facings.emplace_back(facing);
                }
                if (!goal.thing){
                    //  (The middle of its first half is still on it.)
                    Vec low = thing.at[0];
                    Vec high = thing.at[0];
                    for (const Triangle& other : scene.things){
                        for (const Vec& corner : other.at){
                            if (other.event == to.id && dot(other.normal, thing.normal) > 0.99){
                                low = {std::min(low.x, corner.x), std::min(low.y, corner.y), std::min(low.z, corner.z)};
                                high = {std::max(high.x, corner.x), std::max(high.y, corner.y), std::max(high.z, corner.z)};
                            }
                        }
                    }
                    goal.at = (low + high) * 0.5;
                    goal.at.y = low.y;
                }
                goal.thing = true;
            }
        }
        return goal.thing ? "" : "Nothing in this room has event " + std::to_string(to.id) + ".";
    case OrreTarget::Kind::WAY_OUT:
        for (const OrreEvent& event : scene.events){
            if (event.kind == OrreEvent::Kind::THING || event.to != to.room || to.room.empty() ||
                (to.entry >= 0 && event.entry != to.entry)
            ){
                continue;
            }
            for (const Triangle& passage : scene.passages){
                if (passage.event == event.id && !goal.has(event.id)){
                    goal.passages.emplace_back(event.id);
                }
            }
        }
        return goal.passages.empty() ? "No way out of this room leads to " + to.room + "." : "";
    case OrreTarget::Kind::PERSON:
        for (size_t c = 0; c < scene.people.size(); c++){
            if (scene.people[c].index == to.index){
                goal.human = c;
                goal.at = scene.homes[c];
                return scene.people[c].silent
                    ? "Person #" + std::to_string(to.index) + " does not talk."
                    : "";
            }
        }
        return "There is no person #" + std::to_string(to.index) + " in this room.";
    case OrreTarget::Kind::PLACE:
        goal.at = vec(to.at);
        goal.radius = std::isfinite(to.radius) ? std::clamp(to.radius, 0.5, WORLD) : 5;
        return usable(goal.at) ? "" : "That is not a place in a room.";
    }
    return "That is not a target.";
}

//  What became of the walks.
struct Outcome{
    size_t walks = 0;
    size_t arrived = 0;
    size_t fell = 0;
    size_t updates = 0;
    //  In which of the moves they left by a wrong way, or fell.
    std::vector<size_t> lost_in;
    std::vector<std::pair<uint16_t, size_t>> wrong;
    std::vector<Vec> ends;

    double share(size_t part) const{ return walks == 0 ? 0 : (double)part / (double)walks; }
    size_t wrong_exits() const{
        size_t ret = 0;
        for (const auto& [event, count] : wrong){
            ret += count;
        }
        return ret;
    }
    //  A wrong room is much worse than a wall.
    double value(const std::vector<OrreRoute::Move>& moves) const{
        double ms = 0;
        for (const OrreRoute::Move& move : moves){
            ms += move.ms;
        }
        return share(arrived) - 3 * share(wrong_exits()) - share(fell) - 0.000002 * ms - 0.002 * (double)moves.size();
    }
};

template <typename Scene>
Outcome walk_often(
    const Scene& scene, const OrreGoal& goal, const OrreErrors& errors,
    const OrreEntry& from, const std::vector<OrreRoute::Move>& moves, bool press_a, size_t walks, OrrePatience& patience
){
    Outcome ret;
    ret.walks = walks;
    ret.lost_in.assign(moves.size(), 0);
    Dice dice(errors.seed);
    for (size_t walk = 0; walk < walks; walk++){
        Slip slip;
        slip.speed = 1 + errors.speed * dice.both_ways();
        slip.range = 1 + errors.stick_range * dice.both_ways();
        slip.people = scene.homes;
        for (size_t c = 0; c < slip.people.size(); c++){
            if (scene.people[c].wanders){
                const double angle = radians(360 * dice.part());
                slip.people[c] = slip.people[c] +
                    Vec{std::sin(angle), 0, std::cos(angle)} * (WANDER * std::sqrt(dice.part()));
            }
        }
        const double x = errors.start * dice.both_ways();
        const double z = errors.start * dice.both_ways();
        Body body = scene.start(OrreSearch<Scene>::shifted(scene, vec(from.at), x, z, slip.people), (double)from.facing);
        body.clock = scene.update_ms() * dice.part();

        for (size_t index = 0; index < moves.size(); index++){
            const OrreRoute::Move& move = moves[index];
            const double angle = errors.stick_angle * dice.both_ways();
            const double longer = errors.move_ms * dice.both_ways();
            double since_press = PRESS_A * dice.part();
            if (body.state != Body::State::WALKING || !std::isfinite(move.x) || !std::isfinite(move.y)){
                continue;
            }
            const std::array<int, 2> raw = scene.raw_stick(move, angle, slip.range);
            body.clock += std::clamp((double)move.ms + longer, 0.0, 600000.0);
            for (; body.clock >= scene.update_ms() && body.state == Body::State::WALKING; body.clock -= scene.update_ms()){
                Hits hits;
                scene.update(body, raw, slip, hits);
                ret.updates += cost_of(hits);
                patience.spend(WORK_OF_UPDATE + hits.work);
                for (size_t c = 0; c < hits.count; c++){
                    const bool wanted = goal.has(hits.ids[c]);
                    if (wanted || scene.use_of(hits.ids[c]).leaves){
                        body.state = wanted ? Body::State::ARRIVED : Body::State::WRONG_EXIT;
                        body.event = hits.ids[c];
                        break;
                    }
                }
                since_press += scene.update_ms();
                if (press_a && index + 1 == moves.size() && since_press >= PRESS_A && body.state == Body::State::WALKING){
                    since_press -= PRESS_A;
                    const int answer = OrreSearch<Scene>::answers(scene, goal, body, slip);
                    if (answer != 0){
                        body.state = answer > 0 ? Body::State::ARRIVED : Body::State::OTHER_TALK;
                    }
                }
            }
            ret.lost_in[index] += body.state == Body::State::WRONG_EXIT || body.state == Body::State::FELL;
        }
        if (body.state == Body::State::WRONG_EXIT){
            auto known = std::find_if(ret.wrong.begin(), ret.wrong.end(), [&](const auto& c){ return c.first == body.event; });
            if (known == ret.wrong.end()){
                known = ret.wrong.insert(ret.wrong.end(), {body.event, 0});
            }
            known->second++;
            continue;
        }
        if (body.state == Body::State::FELL){
            ret.fell++;
            continue;
        }
        if (body.state == Body::State::ARRIVED ||
            (body.state == Body::State::WALKING && !goal.by_walking() && OrreSearch<Scene>::stands_there(scene, goal, body, slip))
        ){
            ret.arrived++;
            ret.ends.emplace_back(body.at);
        }
    }
    return ret;
}

}   //  namespace


OrreRouteFinder::OrreRouteFinder(
    const OrreRoom& room, const OrreMotionRules& rules, const OrreErrors& errors,
    std::function<void()> check, WallClock::duration limit
)
    : m_motion(room, rules)
    , m_errors(errors)
    , m_check(std::move(check))
    , m_limit(limit)
{
    auto sane = [](double& value, double most, double otherwise){
        value = std::isfinite(value) ? std::clamp(std::abs(value), 0.0, most) : otherwise;
    };
    const OrreErrors defaults;
    sane(m_errors.start, 50, defaults.start);
    sane(m_errors.speed, 0.5, defaults.speed);
    sane(m_errors.stick_angle, 45, defaults.stick_angle);
    sane(m_errors.stick_range, 0.5, defaults.stick_range);
    m_errors.move_ms = std::min<uint32_t>(m_errors.move_ms, 2000);
    m_errors.walks = std::clamp<size_t>(m_errors.walks, 1, 10000);
}


namespace{
const char* const TOO_LONG = "It takes too long to work out a way through this room.";
}

OrreRoute OrreRouteFinder::prove(
    const OrreEntry& from, const OrreTarget& to, const std::vector<OrreRoute::Move>& moves, bool press_a
) const{
    OrrePatience patience(m_check, m_limit);
    try{
        return walk_it(from, to, moves, press_a, patience);
    }catch (const OrrePatience::Gone&){
        OrreRoute ret;
        ret.moves = moves;
        ret.press_a = press_a;
        ret.end = from;
        ret.problem = TOO_LONG;
        return ret;
    }
}
OrreRoute OrreRouteFinder::find(const OrreEntry& from, const OrreTarget& to) const{
    OrrePatience patience(m_check, m_limit);
    try{
        return search(from, to, patience);
    }catch (const OrrePatience::Gone&){
        OrreRoute ret;
        ret.end = from;
        ret.problem = TOO_LONG;
        return ret;
    }
}

OrreRoute OrreRouteFinder::walk_it(
    const OrreEntry& from, const OrreTarget& to,
    const std::vector<OrreRoute::Move>& moves, bool press_a, OrrePatience& patience
) const{
    const OrreMotion::Scene& scene = *m_motion.m_scene;
    OrreRoute ret;
    ret.moves = moves;
    ret.press_a = press_a;
    ret.end = from;
    OrreGoal goal;
    ret.problem = read_goal(scene, to, goal);
    if (ret.problem.empty() && !usable(vec(from.at))){
        ret.problem = "The start is not a place in a room.";
    }
    if (!ret.problem.empty()){
        return ret;
    }

    const Outcome outcome = walk_often(scene, goal, m_errors, from, moves, press_a, m_errors.walks, patience);
    ret.reliability = outcome.share(outcome.arrived);
    ret.wrong_exits = outcome.share(outcome.wrong_exits());
    ret.falls = outcome.share(outcome.fell);

    const OrreWalked walk = m_motion.play(from, moves);
    ret.end = walk.end;
    ret.path = walk.path;
    ret.move_starts = walk.move_starts;
    std::vector<double> away;
    for (const Vec& end : outcome.ends){
        away.emplace_back(flat_distance(end, vec(walk.end.at)));
    }
    std::sort(away.begin(), away.end());
    ret.end_error = away.empty() ? 0 : away[std::min(away.size() - 1, away.size() * 19 / 20)];

    //  What is worth knowing in the log.
    ret.remarks.emplace_back(
        "To " + to.name() + ": " + std::to_string(moves.size()) + (moves.size() == 1 ? " move, " : " moves, ") +
        std::to_string((ret.milliseconds() + 50) / 1000) + "." + std::to_string((ret.milliseconds() + 50) / 100 % 10) + " s. " +
        std::to_string(outcome.arrived) + " of " + std::to_string(outcome.walks) + " walks with small errors get there (" +
        percent(ret.reliability) + ")."
    );
    for (const auto& [event, count] : outcome.wrong){
        std::string leads;
        for (const OrreEvent& known : scene.events){
            if (known.id == event && known.kind != OrreEvent::Kind::THING && !known.to.empty()){
                leads = " to " + known.to;
            }
        }
        ret.remarks.emplace_back(
            std::to_string(count) + " of them leave by the wrong way out: event " + std::to_string(event) + leads + "."
        );
    }
    if (outcome.fell > 0){
        ret.remarks.emplace_back(std::to_string(outcome.fell) + " of them get where there is no floor, or another one.");
    }
    if (press_a){
        ret.remarks.emplace_back("Press A all through the last move, every 130 ms: he does not stop there for sure.");
    }
    if (walk.against_a_wall && !goal.by_walking()){
        ret.remarks.emplace_back("The last move ends against a wall or a person.");
    }
    if (!goal.by_walking() && outcome.arrived > 0){
        ret.remarks.emplace_back("He ends within " + std::to_string((int)std::ceil(ret.end_error)) + " of the place that was worked out.");
    }
    double low = scene.camera_at(vec(from.at));
    double high = low;
    std::vector<bool> crossed(scene.people.size(), false);
    for (const OrrePoint& place : walk.path){
        const double camera = scene.camera_at(vec(place));
        low = std::min(low, camera);
        high = std::max(high, camera);
        for (size_t c = 0; c < crossed.size(); c++){
            crossed[c] = crossed[c] || (
                scene.people[c].wanders && std::abs((double)place.y - scene.homes[c].y) < scene.rules.body_height &&
                flat_distance(vec(place), scene.homes[c]) < WANDER + scene.people[c].radius + scene.rules.radius
            );
        }
    }
    if (high - low >= 10){
        ret.remarks.emplace_back("The camera turns " + std::to_string(std::lround(high - low)) + " degrees on the way.");
    }
    if (scene.cameras.empty()){
        ret.remarks.emplace_back(
            "This room has no points for the camera: it is taken to be turned " +
            std::to_string(std::lround(scene.rules.camera_turn)) + " degrees. Look at the picture first."
        );
    }
    for (size_t c = 0; c < crossed.size(); c++){
        if (goal.kind == OrreTarget::Kind::PERSON && c == goal.human){
            if (scene.people[c].wanders){
                ret.remarks.emplace_back(
                    "Person #" + std::to_string(scene.people[c].index) +
                    " walks around: when nobody answers, look for the person in the picture."
                );
            }
        }else if (crossed[c]){
            ret.remarks.emplace_back(
                "Person #" + std::to_string(scene.people[c].index) + " walks around there, and can be in the way."
            );
        }
    }
    std::vector<uint16_t> said;
    for (const OrreWalked::Event& event : walk.events){
        if (!event.leaves && !goal.has(event.id) && std::find(said.begin(), said.end(), event.id) == said.end()){
            said.emplace_back(event.id);
            ret.remarks.emplace_back(
                "He walks through event " + std::to_string(event.id) + " on the way: a scene can start there, or a door can open."
            );
        }
    }
    if (scene.moving_parts){
        ret.remarks.emplace_back("Parts of this room can move: they are taken to be where the disc has them.");
    }
    return ret;
}


OrreRoute OrreRouteFinder::search(const OrreEntry& from, const OrreTarget& to, OrrePatience& patience) const{
    using Scene = OrreMotion::Scene;
    const Scene& scene = *m_motion.m_scene;
    OrreRoute ret;
    ret.end = from;
    auto no_route = [&](std::string why){
        ret.problem = std::move(why);
        return ret;
    };

    if (scene.floor.empty()){
        return no_route(
            scene.floor_from_below > 0
                ? "The floor of this room is upside down: the corners of its triangles are in the wrong order."
                : "This room has no floor."
        );
    }
    OrreGoal goal;
    const std::string wrong_target = read_goal(scene, to, goal);
    if (!wrong_target.empty()){
        return no_route(wrong_target);
    }

    //  An entry can be a little in the air.
    Vec start = vec(from.at);
    double y = 0;
    if (!usable(start) || !scene.floor_below(start.x, start.z, start.y + scene.rules.ball_height, start.y, y)){
        return no_route("There is no floor where he starts.");
    }
    start.y = y;
    Vec ball{start.x, start.y + scene.rules.ball_height, start.z};
    if (scene.push_out(ball) && scene.floor_below(ball.x, ball.z, ball.y, start.y, y)){
        start = {ball.x, y, ball.z};
    }
    OrreEntry entry;
    entry.at = point(start);
    entry.facing = std::isfinite(from.facing) ? from.facing : 0;

    const OrreRouteMap<Scene> map(scene, goal, start, patience);
    if (!map.reaches()){
        std::string why = map.too_big()
            ? "This room is too big: no way was found from the start to " + to.name() + "."
            : "There is no way from the start to " + to.name() + ".";
        if (!goal.by_walking()){
            why += " The closest place that he can get to is " +
                std::to_string(std::lround(std::min(map.closest_to(goal.at), WORLD))) + " away from it.";
        }
        return no_route(why);
    }

    OrreSearch<Scene> searcher(scene, map, goal, m_errors, patience);
    searcher.start(entry);

    //  The first ones are the shortest. When they are not safe, others may be:
    //  with a wall more on the way, or around a wrong door.
    const size_t quick = std::min<size_t>(m_errors.walks, 60);
    std::vector<OrreRoute::Move> best;
    bool press_a = false;
    double best_value = -NOWHERE;
    size_t best_arrived = 0;
    size_t good_since = 0;
    size_t doubtful = 0;
    //  How often a route began like this: another last move seldom helps.
    std::map<std::vector<std::array<int, 3>>, size_t> begun;
    std::vector<typename OrreSearch<Scene>::Candidate> found;
    while (best_arrived < m_errors.walks){
        //  Nearly safe: a little longer, for a better one.
        if (best_arrived * 50 >= m_errors.walks * 49 && searcher.spent() > good_since + MOST_UPDATES / 5){
            break;
        }
        if (!searcher.search(found)){
            break;
        }
        std::stable_sort(found.begin(), found.end(), [](const auto& a, const auto& b){
            return std::llround(a.cost) < std::llround(b.cost);
        });
        for (const auto& candidate : found){
            std::vector<std::array<int, 3>> beginning;
            for (size_t c = 0; c + 1 < candidate.moves.size(); c++){
                const OrreRoute::Move& move = candidate.moves[c];
                beginning.emplace_back(std::array<int, 3>{
                    (int)std::lround(move.x * 5), (int)std::lround(move.y * 5), (int)(move.ms / 200),
                });
            }
            if (best_arrived == m_errors.walks || (!candidate.all && doubtful >= MOST_PROOFS) || ++begun[beginning] > 3){
                continue;
            }
            doubtful += !candidate.all;
            const Outcome first = walk_often(scene, goal, m_errors, entry, candidate.moves, candidate.press_a, quick, patience);
            searcher.add_updates(first.updates);
            size_t lost = 0;
            for (size_t c = 0; c < candidate.plans.size(); c++){
                lost += first.lost_in[c];
                if (lost * 25 > quick){
                    searcher.drop(candidate.plans[c]);
                    break;
                }
            }
            if (!best.empty() && first.value(candidate.moves) < best_value - 0.05){
                continue;
            }
            const Outcome outcome = walk_often(scene, goal, m_errors, entry, candidate.moves, candidate.press_a, m_errors.walks, patience);
            searcher.add_updates(outcome.updates);
            const double value = outcome.value(candidate.moves);
            if (best.empty() || value > best_value){
                best = candidate.moves;
                press_a = candidate.press_a;
                best_value = value;
                best_arrived = outcome.arrived;
                good_since = searcher.spent();
            }
        }
    }
    if (best.empty()){
        return no_route(
            "There is a way to " + to.name() + ", but none that also works when he is a little off."
        );
    }

    ret = walk_it(entry, to, best, press_a, patience);
    if (ret.reliability < 0.9){
        ret.remarks.emplace_back("This is the safest way that was found, and it is not a safe one: check the picture after it.");
    }
    return ret;
}


////////////////////////////////////////////////////////////////////////////////
//  The plan

std::vector<std::string> orre_plan(const OrreRoom& room, const OrreRoute& route, size_t columns){
    std::vector<Triangle> floor;
    std::vector<Triangle> walls;
    std::vector<Triangle> passages;
    std::vector<Triangle> things;
    auto take = [](std::vector<Triangle>& out, const std::vector<OrreTriangle>& in){
        for (const OrreTriangle& triangle : in){
            Triangle ret;
            if (read_triangle(ret, triangle)){
                out.emplace_back(ret);
            }
        }
    };
    for (const OrreRoomPart& part : room.parts){
        take(floor, part.floor);
        take(walls, part.walls);
        take(passages, part.passages);
        take(things, part.things);
    }
    double min_x = WORLD;
    double min_z = WORLD;
    double max_x = -WORLD;
    double max_z = -WORLD;
    for (const std::vector<Triangle>* list : {&floor, &walls, &passages}){
        for (const Triangle& triangle : *list){
            for (const Vec& corner : triangle.at){
                min_x = std::min(min_x, corner.x);
                max_x = std::max(max_x, corner.x);
                min_z = std::min(min_z, corner.z);
                max_z = std::max(max_z, corner.z);
            }
        }
    }
    if (min_x > max_x){
        return {};
    }

    //  A letter is about twice as high as it is wide.
    columns = std::clamp<size_t>(columns, 10, 300);
    const double wide = std::max({(max_x - min_x) / (double)columns, (max_z - min_z) / 2 / 200, 0.5}) * 1.0001;
    const double high = wide * 2;
    const size_t width = std::min(columns, (size_t)((max_x - min_x) / wide) + 1);
    const size_t height = std::min<size_t>(201, (size_t)((max_z - min_z) / high) + 1);
    std::vector<std::string> ret(height, std::string(width, ' '));
    auto put = [&](const Vec& at, char letter){
        if (usable(at)){
            ret[Squares::square(at.z, min_z, high, height)][Squares::square(at.x, min_x, wide, width)] = letter;
        }
    };
    auto line = [&](const Vec& from, const Vec& to, char letter){
        const int steps = std::clamp((int)std::ceil(flat_distance(from, to) / wide * 1.5), 1, 2000);
        for (int c = 0; c <= steps; c++){
            put(from + (to - from) * ((double)c / steps), letter);
        }
    };

    for (const Triangle& triangle : floor){
        const auto [x0, x1] = std::minmax({triangle.at[0].x, triangle.at[1].x, triangle.at[2].x});
        const auto [z0, z1] = std::minmax({triangle.at[0].z, triangle.at[1].z, triangle.at[2].z});
        const size_t c1 = Squares::square(x1, min_x, wide, width);
        const size_t r1 = Squares::square(z1, min_z, high, height);
        for (size_t r = Squares::square(z0, min_z, high, height); r <= r1; r++){
            for (size_t c = Squares::square(x0, min_x, wide, width); c <= c1; c++){
                const double x = min_x + ((double)c + 0.5) * wide;
                const double z = min_z + ((double)r + 0.5) * high;
                bool left = false;
                bool right = false;
                for (size_t i = 0; i < 3; i++){
                    const Vec& a = triangle.at[i];
                    const Vec& b = triangle.at[(i + 1) % 3];
                    const double side = (b.x - a.x) * (z - a.z) - (b.z - a.z) * (x - a.x);
                    left |= side > 1e-9;
                    right |= side < -1e-9;
                }
                if (!left || !right){
                    ret[r][c] = '.';
                }
            }
        }
    }
    auto outline = [&](const std::vector<Triangle>& list, char letter){
        for (const Triangle& triangle : list){
            for (size_t c = 0; c < 3; c++){
                line(triangle.at[c], triangle.at[(c + 1) % 3], letter);
            }
        }
    };
    outline(walls, '#');
    outline(things, '?');
    outline(passages, 'E');
    for (const OrrePerson& person : room.people){
        put(vec(person.at), 'P');
    }

    const std::string LETTERS = "123456789abcdefghijklmnopqrstuvwxyz";
    size_t move = 0;
    for (size_t c = 0; c + 1 < route.path.size(); c++){
        while (move + 1 < route.move_starts.size() && c >= route.move_starts[move + 1]){
            move++;
        }
        line(vec(route.path[c]), vec(route.path[c + 1]), LETTERS[std::min(move, LETTERS.size() - 1)]);
    }
    if (!route.path.empty()){
        put(vec(route.path.back()), 'X');
        put(vec(route.path.front()), 'S');
    }
    return ret;
}



}
}
