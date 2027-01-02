/*  AIPlaysAll Pokemon Ultra Sun and Ultra Moon: finds its way where the walls are not known
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  How it goes: the ground is cut into small squares (an eighth of a second of walking).
 *  Each press of the circle pad takes a third of a second; then the place is read (two
 *  readings), and what came of the press is written in the squares: those that it went
 *  through are open, and a side that it pushed against without getting on is a wall. What
 *  is not known counts as open. So the shortest way to a place goes around the walls that
 *  are known, and runs into the others once.
 *
 *  Exploring is the same with a goal that is very far away to the wanted side: the way
 *  there goes through the nearest hole in the walls that are known. Along a wall it walks
 *  slantwise against it, so that the player slides into a door that is there. When the
 *  walls are closed all around, it looks at the middle of the room, and then it pushes
 *  straight against each piece of the walls.
 *
 */

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <map>
#include <queue>
#include <unordered_map>
#include <vector>
#include "Common/Cpp/Json/JsonArray.h"
#include "Common/Cpp/Json/JsonObject.h"
#include "Common/Cpp/Json/JsonValue.h"
#include "UsumStory_Walker.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace UsumStory{


namespace{

using Say = UsumRng::Console::Say;
using End = Walker::End;

constexpr double PI = 3.14159265358979;

//  A square is what the player walks in this time.
constexpr double SQUARE_MS = 125;
//  One press. Shorter ones cost more of the time between two presses, in longer ones it
//  walks against something for too long.
constexpr double PRESS_MS = 350;
constexpr double LAST_PRESS_MS = 70;
//  Is something really in the way, or was only the press lost?
constexpr double AGAIN_MS = 250;
//  Straight against a wall or a door, which may open then.
constexpr double PUSH_MS = 800;
//  So much against the wall when it walks along one (degrees). More than 45, so that the
//  player looks at the wall and not along it.
constexpr double LEAN = 50;
//  Less costs less time: when it goes to a place, when the wall leads to the wanted side, and
//  after so many presses along the same wall, which is none of a room then.
constexpr double LEAN_ON_THE_WAY = 20;
constexpr int LONG_WALL = 14;
//  The player does not walk at once.
constexpr double FIRST_MS = 90;
constexpr double NEXT_MS = 20;

//  What the squares cost, in squares.
constexpr double UNKNOWN_COST = 1;
constexpr double UNKNOWN_COST_GOING = 2;
constexpr double CORNER_COST = 0.6;
constexpr double WALL_COST = 300;
constexpr double WALL_COST_EXPLORING = 1000;
constexpr double SOMEBODY_COST = 30;
constexpr double AVOIDED_COST = 3;
//  Where the door is that the player came in by, of the radius that is to be avoided.
constexpr double DOOR_BEHIND = 0.6;
//  A door that was found before.
constexpr double DOOR_BONUS = 30;
//  How much the wanted side counts when it explores: what is near comes first, so that it
//  does not walk to and fro in a room.
constexpr double SIDE_COUNTS = 0.5;
//  So often it tries a wall before it believes it.
constexpr int SURE_WALL = 3;
constexpr int SURE_SOMEBODY = 8;
//  On the way to a place, so many walls. (When it explores, all.)
constexpr int MOST_PUSHES = 8;
//  So often in the same square without anything new: it goes to and fro.
constexpr int MOST_VISITS = 6;
//  How long a place is closed where somebody stands.
constexpr double SOMEBODY_MS = 4000;
constexpr double PEOPLE_EVERY_MS = 4000;

//  How far on the way it looks for a place that it can go straight to (squares), and over how
//  many squares more that are not known.
constexpr size_t FARTHEST = 30;
constexpr int MORE_NEW = 3;

//  Around what is known, in squares.
constexpr int MARGIN = 8;
constexpr int MOST_AWAY = 450;
//  Two floors, in squares.
constexpr double FLOOR = 4;
//  This near something is seen (squares).
constexpr int SEEN = 4;

constexpr double LOOK_EVERY_MS = 4000;
constexpr double LOADING_MS = 30000;

//  The sides of a square: south, east, north, west.
constexpr int SIDE_X[4] = {0, 1, 0, -1};
constexpr int SIDE_Z[4] = {1, 0, -1, 0};
constexpr int opposite(int side){ return (side + 2) % 4; }

constexpr const char* FORMAT = "aiplaysall-usum-ground/1";
struct Broken{};

//  The same places as in UsumStory_World.cpp, where the classes are checked. Here they are
//  only for a short look between two presses.
constexpr uint32_t ROOT_GAME = 0x6a59c4;
constexpr uint32_t GAME_PARTS = 0x1c;
constexpr uint32_t PLACE_NOW = 0x88;
constexpr uint32_t NOW_PLAYER = 0x18;
constexpr uint32_t MODEL_POSITION = 0x3b0;
constexpr uint32_t MODEL_DIRECTION = 0x424;


double normal(double degrees){
    const double ret = std::fmod(degrees, 360);
    return ret > 180 ? ret - 360 : ret <= -180 ? ret + 360 : ret;
}
double turn_between(double a, double b){
    return std::abs(normal(a - b));
}
double east_of(double yaw){ return std::sin(yaw * PI / 180); }
double south_of(double yaw){ return std::cos(yaw * PI / 180); }
double yaw_of(double east, double south){
    return std::atan2(east, south) * 180 / PI;
}
std::string number(double value, int places = 0){
    char text[40];
    snprintf(text, sizeof(text), "%.*f", places, value);
    const std::string ret = text;
    return ret.find_first_not_of("-0.") == std::string::npos ? "0" : ret;
}
std::string place_text(const Place& place){
    return number(place.x) + ", " + number(place.y) + ", " + number(place.z);
}
std::string side_name(double yaw){
    static constexpr const char* SIDES[8] = {"south", "southeast", "east", "northeast", "north", "northwest", "west", "southwest"};
    const double angle = normal(yaw);
    return SIDES[(size_t)std::lround((angle < 0 ? angle + 360 : angle) / 45) % 8];
}
std::string zone_text(int zone){
    const std::string name = zone_name(zone);
    return "zone " + std::to_string(zone) + (name.empty() ? "" : " (" + name + ")");
}
uint32_t u32_at(const std::vector<uint8_t>& bytes, size_t at){
    return at + 4 > bytes.size() ? 0 :
        (uint32_t)bytes[at] | ((uint32_t)bytes[at + 1] << 8) | ((uint32_t)bytes[at + 2] << 16) | ((uint32_t)bytes[at + 3] << 24);
}
float float_at(const std::vector<uint8_t>& bytes, size_t at){
    const uint32_t bits = u32_at(bytes, at);
    float ret;
    std::memcpy(&ret, &bits, sizeof(ret));
    return ret;
}


//  ---- What is known of a zone

struct Square{
    //  Where in it the player was.
    float x = 0;
    float y = 0;
    float z = 0;
    //  The sides that the player went out or came in by (a bit each), and those of them
    //  where only a part is open: there it has to be at "gate" (x or z).
    uint8_t open = 0;
    uint8_t narrow = 0;
    std::array<float, 4> gate{};
    //  How often the player did not get out by a side.
    std::array<uint8_t, 4> walls{};
    //  Not 0: it was somebody who stood there, or the side was open before. They can go
    //  away: until then it is closed, and after that it is tried again.
    std::array<double, 4> taken{};
};
struct Door{
    Place place;
    int to = -1;
    //  Not one to go through when it explores.
    bool left_alone = false;
    int failed = 0;
};
struct Zone{
    //  How large a square is. 0: not known yet.
    double square = 0;
    //  Where the camera stands: the yaw that the circle pad "down" gives.
    double turn = 0;
    bool turn_known = false;
    std::unordered_map<uint64_t, std::vector<Square>> squares;
    std::vector<Door> doors;
    int x0 = 0;
    int x1 = -1;
    int z0 = 0;
    int z1 = -1;

    static uint64_t key(int x, int z){
        return (uint64_t)(uint32_t)x << 32 | (uint32_t)z;
    }
    int at(double value) const{
        return (int)std::floor(value / square);
    }
    //  The same for a player who was in "before": a wall can be right between two squares.
    int at(double value, int before, double more = 0.12) const{
        const double part = value / square - before;
        return part > -more && part < 1 + more ? before : at(value);
    }
    double middle(int c) const{
        return (c + 0.5) * square;
    }
    const Square* find(int x, int z, double y) const{
        const auto iter = squares.find(key(x, z));
        if (iter == squares.end()){
            return nullptr;
        }
        const Square* ret = nullptr;
        for (const Square& one : iter->second){
            const double apart = std::abs(one.y - y);
            if (apart <= FLOOR * square && (ret == nullptr || apart < std::abs(ret->y - y))){
                ret = &one;
            }
        }
        return ret;
    }
    Square* find(int x, int z, double y){
        return const_cast<Square*>(std::as_const(*this).find(x, z, y));
    }
    Square& stand(int x, int z, double px, double py, double pz){
        Square* ret = find(x, z, py);
        if (ret == nullptr){
            ret = &squares[key(x, z)].emplace_back();
            if (x1 < x0){
                x0 = x1 = x;
                z0 = z1 = z;
            }
            x0 = std::min(x0, x);
            x1 = std::max(x1, x);
            z0 = std::min(z0, z);
            z1 = std::max(z1, z);
        }
        ret->x = (float)px;
        ret->y = (float)py;
        ret->z = (float)pz;
        return *ret;
    }
    size_t count() const{
        size_t ret = 0;
        for (const auto& [where, floors] : squares){
            ret += floors.size();
        }
        return ret;
    }
    size_t walls() const{
        size_t ret = 0;
        for (const auto& [where, floors] : squares){
            for (const Square& one : floors){
                for (int side = 0; side < 4; side++){
                    ret += (one.open >> side & 1) == 0 && one.walls[(size_t)side] > 0 && one.taken[(size_t)side] <= 0;
                }
            }
        }
        return ret;
    }
};
struct Avoided{
    //  The zone that the player was in when it was said. -1: the next one.
    int zone = -1;
    Place place;
    double radius = 0;
};

struct Aim{
    bool exploring = false;
    //  The place, or the side.
    Place target;
    double within = 0;
    double direction = 0;
};

struct Way{
    struct Point{
        int x = 0;
        int z = 0;
        double y = 0;
        //  The side by which it goes through something that was a wall, to get here. -1: none.
        int wall = -1;
        //  And through somebody who stood there.
        bool taken = false;
    };
    //  The first is where the player is.
    std::vector<Point> points;
    //  The wall on it that was tried most often.
    int walls = 0;
    //  It ends at this door. -1: at none.
    int door = -1;
    bool looks_inside = false;
};


}   //  namespace



struct Walker::Map{
    Map(UsumRng::Console& console_, World& world_)
        : console(console_)
        , world(world_)
    {}

    UsumRng::Console& console;
    World& world;

    //  ---- What was learned

    std::map<int, Zone> zones;
    std::vector<Avoided> avoided;
    //  How far the player goes in a millisecond: walking, and running.
    std::array<double, 2> speeds{};
    bool running = false;
    double& speed(){ return speeds[running ? 1 : 0]; }

    //  ---- The walk that goes on

    int zone_now = -1;
    Zone* zone = nullptr;
    Place place;
    int place_x = 0;
    int place_z = 0;
    Way way;
    //  The last press.
    double last_yaw = 0;
    double last_end_ms = -1e9;
    bool last_short = false;
    int still = 0;
    //  The sides that it touched something on, a bit each.
    int touches = 0;
    //  Along which wall it walks, and for how many presses.
    int leaned_on = -1;
    int leaned = 0;
    int turn_odd = 0;
    double turn_odd_value = 0;
    std::vector<double> slower;
    std::vector<Place> people;
    double people_ms = -1e9;
    double said_speed = 0;
    std::optional<double> said_turn;
    //  For the log.
    size_t presses = 0;
    size_t against = 0;
    size_t looks = 0;
    double walked = 0;

    //  For a short look.
    uint32_t eyes_player = 0;
    uint32_t eyes_now = 0;
    uint32_t eyes_events = 0;
    bool eyes_work = true;
    bool eyes_odd = false;
    double looked_ms = -1e9;
    //  When the player was last seen at its place, and that it is suddenly somewhere else.
    double placed_ms = -1e9;
    bool jumped = false;
    int sudden_ones = 0;

    void log(const std::string& text, Say how = Say::PLAIN){
        console.log("Walker: " + text, how);
    }

    //  Does it go to and fro? How often it was in each square since it learned something.
    std::unordered_map<uint64_t, int> visits;
    size_t most_known = 0;
    size_t circles = 0;

    End walk(const Aim& aim, double most_ms);
    End through(const Place& door, double most_ms);

    //  ---- Looking
    std::optional<End> look_closer(bool begins);
    void open_eyes(const Moment& now);
    std::optional<Place> glance();
    bool no_jump(const Place& to);
    void come_into(const Moment& now, bool begins);
    void set_square();
    static void remember_door(Zone& left, const Place& from, int x, int z, double yaw, int to);

    //  ---- Walking
    void press(double yaw, double ms);
    std::optional<End> measure(double direction);
    void look_at_what_came(const Place& from, const Place& to, double pad, double ms);
    void learn_turn(const Place& from, const Place& to, double pad, double ms, double went);
    void learn_speed(double went, double ms, bool first);
    void cross(const Place& from, const Place& to, int touched);
    void wall(const Place& at, int side, bool pushed);
    bool somebody(const Place& at, int side);
    struct Step{
        double yaw = 0;
        //  The press. 0: better wait a little.
        double ms = 0;
        int door = -1;
    };
    Step steer(const Aim& aim);
    bool in_circles();
    void close_the_way();
    bool shut_in();

    //  ---- The way
    double avoided_at(int x, int z, const Aim& aim) const;
    static double door_yaw(const Place& door, int failed);
    double side_cost(const Square* square, int side, double now, bool exploring) const;
    Way find_way(const Aim& aim);
    Way look_inside(const Aim& aim) const;
    bool clear(const Place& from, double x, double z, const Aim& aim, int most_new = 1000) const;
    void draw() const;
};


//  ---- Looking

//  From a look that found the player: where the two or three numbers are that change while
//  the player walks.
void Walker::Map::open_eyes(const Moment& now){
    eyes_player = eyes_now = eyes_events = 0;
    if (!eyes_work || !now.place){
        return;
    }
    const auto word = [&](uint32_t address){
        const auto bytes = world.bytes(address, 4);
        return bytes ? u32_at(*bytes, 0) : 0;
    };
    const uint32_t game = word(ROOT_GAME);
    const auto parts = game != 0 ? world.bytes(game + GAME_PARTS, 20) : std::nullopt;
    const uint32_t here = parts ? u32_at(*parts, 16) : 0;
    const uint32_t found = here != 0 ? word(here + PLACE_NOW) : 0;
    const uint32_t player = found != 0 ? word(found + NOW_PLAYER) : 0;
    const auto bytes = player != 0 ? world.bytes(player + MODEL_POSITION, 12) : std::nullopt;
    if (!bytes || std::abs(float_at(*bytes, 0) - now.place->x) > 1 || std::abs(float_at(*bytes, 8) - now.place->z) > 1){
        //  (The player can still have moved a little.)
        const Moment again = world.look();
        if (!bytes || !again.place || std::abs(float_at(*bytes, 0) - again.place->x) > 1 || std::abs(float_at(*bytes, 8) - again.place->z) > 1){
            if (again.doing == Doing::WALKING){
                eyes_work = false;
                log("the short look at the player does not give the same as the long one. It looks the long way each time, which is slower.", Say::BAD);
            }
            return;
        }
    }
    eyes_events = u32_at(*parts, 4);
    eyes_now = found;
    eyes_player = player;
}

//  Two readings: where the player is, and by turns whether something happens and which zone
//  it is. std::nullopt: something is not as it was.
std::optional<Place> Walker::Map::glance(){
    if (eyes_player == 0 || console.now() - looked_ms > LOOK_EVERY_MS){
        looks++;
        const Moment now = world.look();
        looked_ms = console.now();
        return now.doing == Doing::WALKING && now.zone == zone_now && now.place && no_jump(*now.place) ? now.place : std::nullopt;
    }
    const auto same_zone = [&]{
        const auto now = world.bytes(eyes_now + NOW_PLAYER, 8);
        return now && u32_at(*now, 0) == eyes_player && u32_at(*now, 4) == (uint32_t)zone_now;
    };
    eyes_odd = !eyes_odd;
    if (eyes_odd || still > 0){
        const auto event = world.bytes(eyes_events, 4);
        if (!event || u32_at(*event, 0) != 0){
            return std::nullopt;
        }
    }
    if ((!eyes_odd || still > 0) && !same_zone()){
        return std::nullopt;
    }
    const auto bytes = world.bytes(eyes_player + MODEL_POSITION, MODEL_DIRECTION + 16 - MODEL_POSITION);
    if (!bytes){
        return std::nullopt;
    }
    const size_t turn = MODEL_DIRECTION - MODEL_POSITION;
    const Place ret{
        float_at(*bytes, 0), float_at(*bytes, 4), float_at(*bytes, 8),
        (float)normal(2 * std::atan2(float_at(*bytes, turn + 4), float_at(*bytes, turn + 12)) * 180 / PI)
    };
    if (!std::isfinite(ret.x) || !std::isfinite(ret.y) || !std::isfinite(ret.z) || !std::isfinite(ret.yaw)){
        return std::nullopt;
    }
    //  (A door can have opened since the zone was read.)
    if (zone != nullptr && zone->square > 0 && distance(ret, place) > 3 * zone->square && !same_zone()){
        return std::nullopt;
    }
    return no_jump(ret) ? std::optional<Place>(ret) : std::nullopt;
}

//  Can the player have walked there since it was last seen? If not, that was a door, also
//  when the number of the zone is still the old one.
bool Walker::Map::no_jump(const Place& to){
    const double now = console.now();
    const double fastest = std::max(speeds[1], (speeds[1] > 0 ? 1 : 2.5) * speeds[0]);
    jumped = zone != nullptr && zone->square > 0 && fastest > 0 && distance(to, place) > 4 * zone->square + 1.5 * fastest * (now - placed_ms);
    if (!jumped){
        placed_ms = now;
    }
    return !jumped;
}

//  Until it is clear what goes on. std::nullopt: the player can walk, and "place" is where.
std::optional<End> Walker::Map::look_closer(bool begins){
    const double started = console.now();
    bool loaded = false;
    int other = 0;
    int stands = 0;
    for (;;){
        looks++;
        const Moment now = world.look();
        looked_ms = console.now();
        const bool same = begins || now.zone == zone_now;
        switch (now.doing){
        case Doing::WALKING:
            other = 0;
            stands++;
            //  (The zone can be 0 for a moment after a door, and 0 is a place too.)
            if (now.place && now.zone >= 0 && stands >= (loaded || jumped ? 3 : same ? 1 : 2)){
                const bool door = !same;
                const int before = zone_now;
                come_into(now, begins);
                if (door){
                    log("from " + zone_text(before) + " into " + zone_text(zone_now) + ", at " + place_text(place) + ".", Say::GOOD);
                    return End::OTHER_ZONE;
                }
                return std::nullopt;
            }
            break;
        case Doing::EVENT:
        case Doing::MENU:
        case Doing::BATTLE:
            stands = 0;
            other++;
            //  (A moment of nothing between two texts, or of something at a door.)
            if (other >= 2){
                char event[20];
                snprintf(event, sizeof(event), "%x", (unsigned)now.event);
                const bool door = !begins && loaded && now.place && now.zone > 0 && now.zone != zone_now;
                log(
                    std::string(door ? "a door, and there something begins" : begins ? "the player does not walk now" : "something begins") + ": " + doing_name(now.doing) +
                    ", event " + event + ", scene " + now.scene + (now.place ? ", at " + place_text(*now.place) : "") + ".",
                    Say::STEP
                );
                if (door){
                    come_into(now, begins);
                }
                return door ? End::OTHER_ZONE : End::EVENT;
            }
            break;
        case Doing::LOADING:
        case Doing::UNKNOWN:
            loaded |= now.doing == Doing::LOADING;
            stands = 0;
            other = 0;
            if (console.now() - started > LOADING_MS){
                log("nothing that is known for " + number(LOADING_MS / 1000) + " seconds: " + doing_name(now.doing) + ", scene " + now.scene + ".", Say::BAD);
                return End::EVENT;
            }
            break;
        }
        console.wait(150);
    }
}

void Walker::Map::come_into(const Moment& now, bool begins){
    place = *now.place;
    if (now.zone != zone_now || zone == nullptr){
        zone_now = now.zone;
        zone = &zones[zone_now];
        said_turn.reset();
        people.clear();
        people_ms = -1e9;
    }
    if (begins){
        for (Avoided& one : avoided){
            if (one.zone >= 0){
                continue;
            }
            one.zone = zone_now;
            //  The place where the player came in, and it still stands there: the door is behind.
            if (distance(one.place, place) < one.radius / 4){
                one.place.x -= (float)(DOOR_BEHIND * one.radius * east_of(place.yaw));
                one.place.z -= (float)(DOOR_BEHIND * one.radius * south_of(place.yaw));
            }
        }
    }
    still = 0;
    touches = 0;
    last_short = false;
    last_end_ms = -1e9;
    placed_ms = console.now();
    jumped = false;
    slower.clear();
    set_square();
    open_eyes(now);
}

void Walker::Map::set_square(){
    if (zone->square > 0){
        place_x = zone->at(place.x, place_x);
        place_z = zone->at(place.z, place_z);
    }
}

void Walker::Map::remember_door(Zone& left, const Place& from, int x, int z, double yaw, int to){
    if (left.square <= 0){
        return;
    }
    //  The sides that it went out by are open, whatever was learned about them.
    Square& square = left.stand(x, z, from.x, from.y, from.z);
    for (int side = 0; side < 4; side++){
        if (SIDE_X[side] * east_of(yaw) + SIDE_Z[side] * south_of(yaw) > 0.5){
            square.open = (uint8_t)(square.open | 1 << side);
            square.walls[(size_t)side] = 0;
            square.taken[(size_t)side] = 0;
        }
    }
    Door* door = nullptr;
    for (Door& one : left.doors){
        if (one.to == to && distance(one.place, from) < 10 * left.square){
            door = &one;
        }
    }
    if (door == nullptr){
        door = &left.doors.emplace_back();
    }
    door->place = from;
    door->place.yaw = (float)normal(yaw);
    door->to = to;
    door->failed = 0;
}


//  ---- Walking

//  To that side of the world.
void Walker::Map::press(double yaw, double ms){
    const double pad = yaw - zone->turn;
    UsumRng::Press what;
    what.pad_x = east_of(pad);
    what.pad_y = -south_of(pad);
    if (running){
        what.buttons.emplace_back("B");
    }
    presses++;
    console.press(what, (int)std::lround(ms));
}

void Walker::Map::learn_turn(const Place& from, const Place& to, double pad, double ms, double went){
    const double found = normal(to.yaw - pad);
    const double off = turn_between(found, zone->turn);
    const bool straight = went > 0 && turn_between(yaw_of((double)to.x - from.x, (double)to.z - from.z), to.yaw) < 20;
    const bool as_fast = speed() <= 0 || went > 0.5 * speed() * ms;
    if (straight && as_fast && ms >= 150){
        zone->turn = found;
        zone->turn_known = true;
        turn_odd = 0;
    }else if (off < 25 && zone->turn_known){
        zone->turn = normal(zone->turn + normal(found - zone->turn) / 2);
        turn_odd = 0;
    }else if (turn_odd > 0 && turn_between(found, turn_odd_value) < 15){
        //  (Against a wall the game could show the side that the player slides to.)
        zone->turn = found;
        zone->turn_known = true;
        turn_odd = 0;
    }else{
        turn_odd = 1;
        turn_odd_value = found;
    }
    if (zone->turn_known && (!said_turn || turn_between(*said_turn, zone->turn) > 40)){
        log(
            (said_turn ? "the camera turned: up on the circle pad goes " : "up on the circle pad goes ") + side_name(180 + zone->turn) + " (turn " + number(zone->turn) + ")."
        );
        said_turn = zone->turn;
    }
}

//  From a press that nothing was in the way of.
void Walker::Map::learn_speed(double went, double ms, bool first){
    if (first || ms < 250){
        return;
    }
    const double found = went / ms;
    double& value = speed();
    if (found > 1.05 * value){
        value = (value + found) / 2;
        slower.clear();
    }else if (found > 0.93 * value){
        value += (found - value) / 10;
        slower.clear();
    }else{
        //  Once is a wall. Three times the same is a slope, or another way to walk.
        slower.push_back(found);
        if (slower.size() >= 3){
            const auto [low, high] = std::minmax_element(slower.end() - 3, slower.end());
            if (*high - *low < 0.1 * *high){
                value = *high;
                slower.clear();
            }
        }
    }
    if (said_speed <= 0 || std::abs(value - said_speed) > 0.25 * said_speed){
        said_speed = value;
        log("the player " + std::string(running ? "runs " : "walks ") + number(1000 * value) + " a second; a square is " + number(zone->square, 1) + ".");
    }
}

//  The squares between two places. "touched": the side that it pushed against all the time,
//  -1: none.
void Walker::Map::cross(const Place& from, const Place& to, int touched){
    const double length = distance(from, to) / zone->square;
    const int count = std::max(1, (int)std::ceil(length / 0.1));
    int x = place_x;
    int z = place_z;
    Place first = from;
    Place last = from;
    //  Through a side of the square that it is in now.
    const auto through_side = [&](int side, const Place& now){
        Square* square = zone->find(x, z, now.y);
        if (square == nullptr){
            square = &zone->stand(x, z, now.x, now.y, now.z);
        }
        if (square->walls[(size_t)side] > 0 && square->taken[(size_t)side] <= 0){
            square->narrow = (uint8_t)(square->narrow | 1 << side);
        }
        square->open = (uint8_t)(square->open | 1 << side);
        square->walls[(size_t)side] = 0;
        square->taken[(size_t)side] = 0;
        square->gate[(size_t)side] = SIDE_X[side] != 0 ? now.z : now.x;
    };
    //  Done with a square: the player was in the middle of what it walked there.
    const auto leave = [&](int open){
        Square& square = zone->stand(x, z, (first.x + last.x) / 2, (first.y + last.y) / 2, (first.z + last.z) / 2);
        if (open >= 0){
            through_side(open, last);
        }
        if (touched < 0 || touched == open){
            return;
        }
        uint8_t& tried = square.walls[(size_t)touched];
        if ((square.open >> touched & 1) == 0){
            tried = std::max<uint8_t>(tried, 1);
        }else if (tried + 1 < SURE_WALL){
            square.narrow = (uint8_t)(square.narrow | 1 << touched);
            tried++;
        }else{
            //  (It leaned against it all the time, and did not get through: only a corner of
            //  it can have been open.)
            square.open = (uint8_t)(square.open & ~(1 << touched));
            square.narrow = (uint8_t)(square.narrow & ~(1 << touched));
            tried = 1;
        }
    };
    for (int c = 1; c <= count; c++){
        const float part = (float)c / (float)count;
        const Place now{from.x + (to.x - from.x) * part, from.y + (to.y - from.y) * part, from.z + (to.z - from.z) * part, 0};
        const int next_x = zone->at(now.x, x);
        const int next_z = zone->at(now.z, z);
        if (next_x == x && next_z == z){
            last = now;
            continue;
        }
        int open = -1;
        for (int side = 0; side < 4; side++){
            if (next_x - x == SIDE_X[side] && next_z - z == SIDE_Z[side]){
                open = side;
            }
        }
        leave(open);
        x = next_x;
        z = next_z;
        first = last = now;
        if (open >= 0){
            through_side(opposite(open), now);
        }
    }
    leave(-1);
    place_x = x;
    place_z = z;
}

//  Does somebody stand there? They can go away, so it is no wall.
bool Walker::Map::somebody(const Place& at, int side){
    if (console.now() - people_ms > PEOPLE_EVERY_MS){
        people = world.people(at);
        people_ms = console.now();
    }
    for (const Place& one : people){
        const double east = (double)one.x - at.x;
        const double south = (double)one.z - at.z;
        const double ahead = east * SIDE_X[side] + south * SIDE_Z[side];
        const double beside = std::abs(east * SIDE_Z[side]) + std::abs(south * SIDE_X[side]);
        if (ahead > 0 && ahead < 5 * zone->square && beside < 4 * zone->square && std::abs((double)one.y - at.y) < FLOOR * zone->square){
            return true;
        }
    }
    return false;
}

//  The player did not get on to that side. "pushed": and pushed for long.
void Walker::Map::wall(const Place& at, int side, bool pushed){
    const int x = place_x;
    const int z = place_z;
    Square& square = zone->stand(x, z, at.x, at.y, at.z);
    uint8_t& count = square.walls[(size_t)side];
    double& taken = square.taken[(size_t)side];
    against++;
    if (taken > console.now()){
        return;
    }
    const bool open = (square.open >> side & 1) != 0;
    const bool person = somebody(at, side);
    if (open && !person && (square.narrow >> side & 1) == 0){
        //  Was it at another place where it went through?
        const double away = std::abs((SIDE_X[side] != 0 ? at.z : at.x) - square.gate[(size_t)side]);
        if (away > 0.15 * zone->square){
            square.narrow = (uint8_t)(square.narrow | 1 << side);
            return;
        }
    }
    if (person || (open && (square.narrow >> side & 1) == 0)){
        if (++count < (person ? SURE_SOMEBODY : SURE_WALL)){
            taken = console.now() + SOMEBODY_MS;
            return;
        }
    }
    taken = 0;
    square.open = (uint8_t)(square.open & ~(1 << side));
    square.narrow = (uint8_t)(square.narrow & ~(1 << side));
    count = pushed ? (uint8_t)SURE_WALL : (uint8_t)std::min(count + 1, SURE_WALL);
    if (!pushed){
        return;
    }
    //  A door is wider than a square, so those beside it come last.
    for (const int by : {-1, 1}){
        if (Square* beside = zone->find(x + by * std::abs(SIDE_Z[side]), z + by * std::abs(SIDE_X[side]), at.y)){
            uint8_t& other = beside->walls[(size_t)side];
            if (other > 0){
                other = std::max<uint8_t>(other, (uint8_t)(SURE_WALL - 1));
            }
        }
    }
}

//  What came of a press.
void Walker::Map::look_at_what_came(const Place& from, const Place& to, double pad, double ms){
    const double went = distance(from, to);
    const double before = pad + zone->turn;
    const bool known = zone->turn_known;
    learn_turn(from, to, pad, ms, went);
    //  (A camera that turned meanwhile: in the middle between both.)
    const double after = pad + zone->turn;
    const double yaw = known && turn_between(before, after) < 60 ? before + normal(after - before) / 2 : after;

    const bool first = console.now() - last_end_ms > ms + 200 || turn_between(yaw, last_yaw) > 45;
    const bool same_side = turn_between(yaw, last_yaw) < 25;
    last_end_ms = console.now();
    last_yaw = yaw;
    walked += went;

    const double whole = speed() * std::max(ms - (first ? FIRST_MS : NEXT_MS), ms / 2);
    const double east = (double)to.x - from.x;
    const double south = (double)to.z - from.z;

    if (went < 0.2 * whole){
        still++;
        //  One press can be lost. But when the one before it was short already, it is not.
        if (still >= 2 || (last_short && same_side) || ms >= PUSH_MS){
            still = 0;
            last_short = false;
            for (int side = 0; side < 4; side++){
                if (SIDE_X[side] * east_of(yaw) + SIDE_Z[side] * south_of(yaw) > 0.45){
                    touches |= 1 << side;
                    wall(to, side, ms >= PUSH_MS);
                }
            }
        }
        return;
    }
    still = 0;
    const bool went_on = !first && same_side;

    //  How far it went to each side that it pushed to.
    std::array<int, 2> sides{-1, -1};
    std::array<double, 2> part{};
    std::array<double, 2> got{};
    for (int side = 0; side < 4; side++){
        const double towards = SIDE_X[side] * east_of(yaw) + SIDE_Z[side] * south_of(yaw);
        if (towards > 0.05){
            const size_t c = sides[0] < 0 || towards > part[0] ? 0 : 1;
            if (c == 0){
                sides[1] = sides[0];
                part[1] = part[0];
                got[1] = got[0];
            }
            sides[c] = side;
            part[c] = towards;
            got[c] = SIDE_X[side] * east + SIDE_Z[side] * south;
        }
    }
    double expected = whole;
    bool straight = turn_between(yaw_of(east, south), yaw) < 12;
    bool done = false;
    if (sides[1] >= 0 && part[1] > 0.3){
        //  Slantwise: when it came less far to one of both sides, something was there for a
        //  part of the time. At first, when it touched that side before, or else at the end.
        const size_t held = got[0] / part[0] < got[1] / part[1] ? 0 : 1;
        const size_t other = 1 - held;
        const double loose = std::max(got[held], 0.) / part[held];
        const double along = got[other] / part[other] - loose;
        if (along > 0.15 * whole && along > 0.3 * zone->square){
            const int side = sides[held];
            const int on = sides[other];
            const bool before_that = (touches >> side & 1) != 0;
            const double slid = along * part[other];
            Place middle = to;
            if (before_that){
                middle.x = (float)(from.x + SIDE_X[on] * slid);
                middle.z = (float)(from.z + SIDE_Z[on] * slid);
            }else{
                middle.x = (float)(to.x - SIDE_X[on] * slid);
                middle.z = (float)(to.z - SIDE_Z[on] * slid);
            }
            cross(from, middle, before_that ? side : -1);
            cross(middle, to, before_that ? -1 : side);
            touches = before_that && loose > 0.1 * whole ? 0 : 1 << side;
            expected = whole * (part[other] * along + loose) / std::max(along + loose, 1.);
            straight = false;
            done = true;
        }
    }
    if (!done){
        //  A wall that stands askew pushes the player aside.
        const double aside = (east * south_of(yaw) - south * east_of(yaw)) / whole;
        const bool askew = std::abs(aside) > 0.25 && got[0] < 0.3 * part[0] * whole;
        cross(from, to, askew ? sides[0] : -1);
        touches = askew ? 1 << sides[0] : 0;
        expected = askew ? went : whole;
    }
    last_short = went < (went_on ? 0.85 : 0.65) * expected;
    if (straight){
        learn_speed(went, ms, first);
    }
}

//  The first steps of all: how fast the player goes, and where up is.
std::optional<End> Walker::Map::measure(double direction){
    double best = 0;
    for (const double by : {0., 90., -90., 180., 45., -45., 135., -135., 0., 90., -90., 180.}){
        double before = 0;
        for (int c = 0; c < 4; c++){
            const Place from = place;
            const double pad = direction + by - zone->turn;
            press(direction + by, 300);
            const double turn = zone->turn;
            const std::optional<Place> to = glance();
            if (!to){
                if (const std::optional<End> end = look_closer(false)){
                    return end;
                }
                break;
            }
            const double went = distance(from, *to);
            walked += went;
            learn_turn(from, *to, pad, 300, went);
            place = *to;
            best = std::max(best, went);
            if (turn_between(turn, zone->turn) > 30){
                //  (Now it knows where the camera is, so the next press goes to another side.)
                before = 0;
                continue;
            }
            //  (The first press of two is a little shorter.)
            if (before > 0 && went > 0.85 * before && went > 0.85 * best){
                speed() = went / 300;
                zone->square = zone->square > 0 ? zone->square : speed() * SQUARE_MS;
                set_square();
                learn_speed(went, 300, false);
                return std::nullopt;
            }
            if (went < 1.5 || went < 0.5 * before){
                break;
            }
            before = went;
        }
    }
    if (best < 1.5){
        log("the player does not walk: " + std::to_string(presses) + " presses of the circle pad to all sides, and it stays at " + place_text(place) + ".", Say::BAD);
        return End::NO_WAY;
    }
    speed() = best / 300;
    zone->square = zone->square > 0 ? zone->square : speed() * SQUARE_MS;
    set_square();
    log("there is little room here, so the speed of the player is a guess: " + number(1000 * speed()) + " a second.");
    said_speed = speed();
    return std::nullopt;
}


//  ---- The way

//  How deep a square is in a place that it must not step on, in squares. 0: it is free.
double Walker::Map::avoided_at(int x, int z, const Aim& aim) const{
    double ret = 0;
    for (const Avoided& one : avoided){
        if (one.zone != zone_now){
            continue;
        }
        //  (Who wants to go there means it.)
        if (!aim.exploring && std::hypot((double)one.place.x - aim.target.x, (double)one.place.z - aim.target.z) < one.radius){
            continue;
        }
        ret = std::max(ret, (one.radius - std::hypot(zone->middle(x) - one.place.x, zone->middle(z) - one.place.z)) / zone->square);
    }
    return ret;
}

double Walker::Map::side_cost(const Square* square, int side, double now, bool exploring) const{
    if (square == nullptr){
        return 0;
    }
    if (square->taken[(size_t)side] > 0){
        return square->taken[(size_t)side] > now ? SOMEBODY_COST : 1;
    }
    if ((square->open >> side & 1) != 0){
        return square->narrow >> side & 1;
    }
    return square->walls[(size_t)side] * (exploring ? WALL_COST_EXPLORING : WALL_COST);
}

//  The cheapest way, where nothing known is in the way, or else through the wall that was
//  tried least.
Way Walker::Map::find_way(const Aim& aim){
    Way ret;
    const double now = console.now();
    const int from_x = place_x;
    const int from_z = place_z;

    //  What is looked at: all that is known, and a little around it.
    int x0 = std::min(from_x, zone->x1 < zone->x0 ? from_x : zone->x0);
    int x1 = std::max(from_x, zone->x1 < zone->x0 ? from_x : zone->x1);
    int z0 = std::min(from_z, zone->x1 < zone->x0 ? from_z : zone->z0);
    int z1 = std::max(from_z, zone->x1 < zone->x0 ? from_z : zone->z1);
    //  The goal, in squares.
    double goal_x = aim.target.x / zone->square;
    double goal_z = aim.target.z / zone->square;
    if (!aim.exploring){
        x0 = std::min(x0, (int)std::floor(goal_x));
        x1 = std::max(x1, (int)std::floor(goal_x));
        z0 = std::min(z0, (int)std::floor(goal_z));
        z1 = std::max(z1, (int)std::floor(goal_z));
    }
    x0 = std::max(x0, from_x - MOST_AWAY) - MARGIN;
    x1 = std::min(x1, from_x + MOST_AWAY) + MARGIN;
    z0 = std::max(z0, from_z - MOST_AWAY) - MARGIN;
    z1 = std::min(z1, from_z + MOST_AWAY) + MARGIN;
    const int width = x1 - x0 + 1;
    const int height = z1 - z0 + 1;
    if (aim.exploring){
        const double away = width + height + 100;
        goal_x = from_x + 0.5 + east_of(aim.direction) * away;
        goal_z = from_z + 0.5 + south_of(aim.direction) * away;
    }
    const double goal_within = aim.exploring ? 0 : std::max(aim.within / zone->square - 0.5, 0.75);

    struct Node{
        float cost = 1e30f;
        float y = 0;
        int from = -1;
        const Square* square = nullptr;
        bool touched = false;
        bool done = false;
        float avoided = 0;
    };
    std::vector<Node> nodes((size_t)width * (size_t)height + 1);
    const int goal = width * height;
    const auto index = [&](int x, int z){ return (z - z0) * width + (x - x0); };
    const auto touch = [&](int x, int z, float y) -> Node&{
        Node& node = nodes[(size_t)index(x, z)];
        if (!node.touched){
            node.touched = true;
            node.square = zone->find(x, z, y);
            node.y = node.square == nullptr ? y : node.square->y;
            node.avoided = (float)avoided_at(x, z, aim);
        }
        return node;
    };

    //  (A door that is known counts as nearer than it is.)
    std::unordered_map<int, size_t> doors;
    if (aim.exploring){
        for (size_t c = 0; c < zone->doors.size(); c++){
            const Door& door = zone->doors[c];
            const int x = zone->at(door.place.x);
            const int z = zone->at(door.place.z);
            if (!door.left_alone && x >= x0 && x <= x1 && z >= z0 && z <= z1 && avoided_at(x, z, aim) <= 0){
                doors[index(x, z)] = c;
            }
        }
    }
    const double unknown = aim.exploring ? UNKNOWN_COST : UNKNOWN_COST_GOING;
    const double bonus = doors.empty() ? 0 : DOOR_BONUS;
    const double counts = aim.exploring ? SIDE_COUNTS : 1;
    const auto away = [&](int x, int z){ return counts * std::hypot(x + 0.5 - goal_x, z + 0.5 - goal_z); };

    using Entry = std::pair<double, int>;
    std::priority_queue<Entry, std::vector<Entry>, std::greater<Entry>> open;
    touch(from_x, from_z, place.y).cost = 0;
    open.emplace(away(from_x, from_z), index(from_x, from_z));
    while (!open.empty()){
        const int at = open.top().second;
        open.pop();
        if (nodes[(size_t)at].done){
            continue;
        }
        nodes[(size_t)at].done = true;
        if (at == goal){
            break;
        }
        const Node node = nodes[(size_t)at];
        const int x = x0 + at % width;
        const int z = z0 + at / width;

        //  The end of it?
        std::optional<double> rest;
        if (!aim.exploring){
            if (away(x, z) <= goal_within){
                rest = 0;
            }
        }else{
            if ((x == x1 && goal_x > x1) || (x == x0 && goal_x < x0) || (z == z1 && goal_z > z1) || (z == z0 && goal_z < z0)){
                rest = away(x, z);
            }
            if (doors.find(at) != doors.end()){
                rest = away(x, z) - bonus;
            }
        }
        if (rest && node.cost + *rest < nodes[(size_t)goal].cost){
            nodes[(size_t)goal].cost = (float)(node.cost + *rest);
            nodes[(size_t)goal].from = at;
            open.emplace(nodes[(size_t)goal].cost, goal);
        }

        const auto reach = [&](int next_x, int next_z, double length, double more){
            Node& next = touch(next_x, next_z, node.y);
            //  (Who stands in a place that is to be avoided may walk out of it.)
            if (next.done || (next.avoided > 0 && next.avoided > node.avoided)){
                return;
            }
            const double cost = node.cost + more + length * (next.square == nullptr ? unknown : 1) * (next.avoided > 0 ? AVOIDED_COST : 1);
            if (cost < next.cost){
                next.cost = (float)cost;
                next.from = at;
                const double left = away(next_x, next_z) - (aim.exploring ? bonus : goal_within);
                open.emplace(cost + std::max(left, aim.exploring ? left : 0), index(next_x, next_z));
            }
        };
        std::array<double, 4> sides;
        std::array<bool, 4> inside;
        for (int side = 0; side < 4; side++){
            const int next_x = x + SIDE_X[side];
            const int next_z = z + SIDE_Z[side];
            inside[(size_t)side] = next_x >= x0 && next_x <= x1 && next_z >= z0 && next_z <= z1;
            sides[(size_t)side] = side_cost(node.square, side, now, aim.exploring);
            if (aim.exploring && sides[(size_t)side] >= WALL_COST_EXPLORING){
                //  A wall with known ground behind it is a cupboard, and no door is in it.
                for (int c = 1; c <= MARGIN; c++){
                    if (zone->find(x + c * SIDE_X[side], z + c * SIDE_Z[side], node.y) != nullptr){
                        sides[(size_t)side] += WALL_COST_EXPLORING / 2;
                        break;
                    }
                }
            }
            if (inside[(size_t)side]){
                reach(next_x, next_z, 1, sides[(size_t)side]);
            }
        }
        for (int side = 0; side < 4; side++){
            const int other = (side + 1) % 4;
            if (!inside[(size_t)side] || !inside[(size_t)other] || node.avoided > 0){
                continue;
            }
            //  Around the corner: one of both ways has to be open.
            const Node& a = touch(x + SIDE_X[side], z + SIDE_Z[side], node.y);
            const double by_a = sides[(size_t)side] + side_cost(a.square, other, now, aim.exploring);
            const Node& b = touch(x + SIDE_X[other], z + SIDE_Z[other], node.y);
            const double by_b = sides[(size_t)other] + side_cost(b.square, side, now, aim.exploring);
            if (std::min(by_a, by_b) > 0){
                continue;
            }
            reach(x + SIDE_X[side] + SIDE_X[other], z + SIDE_Z[side] + SIDE_Z[other], 1.4142, std::max(by_a, by_b) > 0 ? CORNER_COST : 0);
        }
    }
    if (nodes[(size_t)goal].from < 0){
        return ret;
    }

    for (int at = nodes[(size_t)goal].from; at >= 0; at = nodes[(size_t)at].from){
        ret.points.push_back({x0 + at % width, z0 + at / width, nodes[(size_t)at].y, -1, false});
    }
    std::reverse(ret.points.begin(), ret.points.end());
    for (size_t c = 1; c < ret.points.size(); c++){
        Way::Point& point = ret.points[c];
        const Way::Point& before = ret.points[c - 1];
        const Square* square = nodes[(size_t)index(before.x, before.z)].square;
        for (int side = 0; square != nullptr && side < 4; side++){
            if (point.x - before.x == SIDE_X[side] && point.z - before.z == SIDE_Z[side]){
                if (square->taken[(size_t)side] > now){
                    point.taken = true;
                }else if (side_cost(square, side, now, aim.exploring) > 1){
                    point.wall = side;
                    ret.walls = std::max<int>(ret.walls, square->walls[(size_t)side]);
                }
            }
        }
    }
    const auto door = doors.find(nodes[(size_t)goal].from);
    ret.door = door == doors.end() ? -1 : (int)door->second;
    return ret;
}

//  The nearest place inside the walls that it did not come near to yet.
Way Walker::Map::look_inside(const Aim& aim) const{
    Way ret;
    ret.looks_inside = true;
    const double now = console.now();
    struct Node{
        int x;
        int z;
        double y;
        int from;
    };
    std::vector<Node> nodes{{place_x, place_z, place.y, -1}};
    std::unordered_map<uint64_t, bool> seen{{Zone::key(nodes[0].x, nodes[0].z), true}};
    for (size_t c = 0; c < nodes.size() && c < 20000; c++){
        const Node node = nodes[c];
        const Square* square = zone->find(node.x, node.z, node.y);
        if (square == nullptr){
            bool near_one = false;
            for (int z = -SEEN; z <= SEEN && !near_one; z++){
                for (int x = -SEEN; x <= SEEN && !near_one; x++){
                    near_one = zone->find(node.x + x, node.z + z, node.y) != nullptr;
                }
            }
            if (!near_one){
                for (int at = (int)c; at >= 0; at = nodes[(size_t)at].from){
                    const Node& one = nodes[(size_t)at];
                    ret.points.push_back({one.x, one.z, one.y, -1, false});
                }
                std::reverse(ret.points.begin(), ret.points.end());
                return ret;
            }
        }
        for (int side = 0; side < 4; side++){
            const int x = node.x + SIDE_X[side];
            const int z = node.z + SIDE_Z[side];
            if (side_cost(square, side, now, true) > 1 || avoided_at(x, z, aim) > 0 || !seen.emplace(Zone::key(x, z), true).second){
                continue;
            }
            const Square* next = zone->find(x, z, node.y);
            nodes.push_back({x, z, next == nullptr ? node.y : next->y, (int)c});
        }
    }
    return ret;
}

//  Straight to there, without a wall that is known? And over so many squares that are not
//  known.
bool Walker::Map::clear(const Place& from, double to_x, double to_z, const Aim& aim, int most_new) const{
    const double length = std::hypot(to_x - from.x, to_z - from.z) / zone->square;
    const int count = std::max(1, (int)std::ceil(length / 0.15));
    const double now = console.now();
    int x = place_x;
    int z = place_z;
    double y = from.y;
    double avoided_now = avoided_at(x, z, aim);
    for (int c = 1; c <= count; c++){
        const double part = (double)c / count;
        const int next_x = zone->at(from.x + (to_x - from.x) * part, x, 0.2);
        const int next_z = zone->at(from.z + (to_z - from.z) * part, z, 0.2);
        if (next_x == x && next_z == z){
            continue;
        }
        const double avoided_next = avoided_at(next_x, next_z, aim);
        if (avoided_next > 0 && avoided_next > avoided_now){
            return false;
        }
        avoided_now = avoided_next;
        const Square* square = zone->find(x, z, y);
        for (int side = 0; side < 4; side++){
            const bool by_x = SIDE_X[side] != 0 && SIDE_X[side] == next_x - x;
            const bool by_z = SIDE_Z[side] != 0 && SIDE_Z[side] == next_z - z;
            if (!by_x && !by_z){
                continue;
            }
            if (side_cost(square, side, now, true) > 1 || (square != nullptr && (square->narrow >> side & 1) != 0)){
                return false;
            }
        }
        x = next_x;
        z = next_z;
        if (const Square* next = zone->find(x, z, y)){
            y = next->y;
        }else if (--most_new < 0){
            return false;
        }
    }
    return true;
}

//  Which way to push at a door: as it was when it opened, and then straight to both sides.
double Walker::Map::door_yaw(const Place& door, int failed){
    const double side = 90 * std::round(door.yaw / 90.);
    const double off = normal(door.yaw - side);
    return
        failed % 3 == 0 ? door.yaw :
        failed % 3 == 1 ? normal(side) :
        std::abs(off) > 15 ? normal(side + (off > 0 ? 90 : -90)) : door.yaw;
}

//  The next press on the way.
Walker::Map::Step Walker::Map::steer(const Aim& aim){
    const std::vector<Way::Point>& points = way.points;
    if (way.door >= 0){
        const Door& door = zone->doors[(size_t)way.door];
        if (distance(place, door.place) < 0.6 * zone->square){
            return {door_yaw(door.place, door.failed), PUSH_MS, way.door};
        }
    }
    const auto towards = [&](double x, double z){
        const double length = std::hypot(x - place.x, z - place.z);
        const double most = last_short || still > 0 ? AGAIN_MS : PRESS_MS;
        return Step{yaw_of(x - place.x, z - place.z), std::clamp(length / speed(), LAST_PRESS_MS, most), -1};
    };
    const auto point_of = [&](const Way::Point& point){
        const Square* square = zone->find(point.x, point.z, point.y);
        return square == nullptr ? std::pair<double, double>(zone->middle(point.x), zone->middle(point.z)) : std::pair<double, double>(square->x, square->z);
    };
    //  So far nothing is in the way.
    size_t open = 1;
    while (open < points.size() && points[open].wall < 0 && !points[open].taken){
        open++;
    }
    //  Between two squares the player can be in either. When the way goes around to the other
    //  one, it is there already.
    for (size_t c = open - 1; c > 0; c--){
        const Way::Point point = points[c];
        const Square* square = zone->find(point.x, point.z, place.y);
        if (
            square != nullptr && zone->at(place.x, point.x, 0.22) == point.x && zone->at(place.z, point.z, 0.22) == point.z &&
            std::hypot((double)square->x - place.x, (double)square->z - place.z) < zone->square
        ){
            place_x = point.x;
            place_z = point.z;
            way.points.erase(way.points.begin(), way.points.begin() + (ptrdiff_t)c);
            open -= c;
            break;
        }
    }
    if (!aim.exploring && points.size() < 12 && open >= points.size() && clear(place, aim.target.x, aim.target.z, aim)){
        return towards(aim.target.x, aim.target.z);
    }
    if (points.size() < 2){
        if (way.door >= 0){
            const Place& door = zone->doors[(size_t)way.door].place;
            return towards(door.x, door.z);
        }
        return towards(aim.target.x, aim.target.z);
    }
    if (points[1].taken){
        return {};
    }
    if (points[1].wall >= 0){
        return {90. * points[1].wall, PUSH_MS, -1};
    }

    //  Out of a place that it must not step on: straight, so that it does not slide into it.
    if (avoided_at(points[0].x, points[0].z, aim) > 0){
        size_t count = 1;
        while (
            count + 1 < open && count < 3 && points[count + 1].x - points[count].x == points[1].x - points[0].x &&
            points[count + 1].z - points[count].z == points[1].z - points[0].z
        ){
            count++;
        }
        return {yaw_of(points[1].x - points[0].x, points[1].z - points[0].z), (double)count * SQUARE_MS, -1};
    }

    const Square* here = zone->find(points[0].x, points[0].z, place.y);
    //  Through a side that is open only at one place: sideways to that place, and against it.
    for (int side = 0; here != nullptr && side < 4; side++){
        if (points[1].x - points[0].x != SIDE_X[side] || points[1].z - points[0].z != SIDE_Z[side] || (here->narrow >> side & 1) == 0){
            continue;
        }
        const double left = here->gate[(size_t)side] - (SIDE_X[side] != 0 ? place.z : place.x);
        const int along = SIDE_X[side] != 0 ? (left > 0 ? 0 : 2) : (left > 0 ? 1 : 3);
        if (std::abs(left) < 0.1 * zone->square){
            return {normal(90. * side), 1.5 * SQUARE_MS, -1};
        }
        const double lean = side == (along + 1) % 4 ? LEAN : -LEAN;
        return {normal(90. * along + lean), std::clamp(std::abs(left) / speed() / east_of(90 - LEAN) + FIRST_MS, SQUARE_MS, PRESS_MS), -1};
    }

    //  Along a wall, and then to its other side as soon as it ends: against it, all the way.
    for (int side = 0; here != nullptr && side < 4; side++){
        if (side_cost(here, side, console.now(), true) <= 1){
            continue;
        }
        for (const int along : {(side + 1) % 4, (side + 3) % 4}){
            //  (Not so far that it gets into a place that it must not step on.)
            int most = -1;
            while (most < 3 && avoided_at(points[0].x + (most + 2) * SIDE_X[along], points[0].z + (most + 2) * SIDE_Z[along], aim) <= 0){
                most++;
            }
            if (most <= 0){
                continue;
            }
            size_t count = 0;
            while (
                count + 1 < open && count < 4 && points[count + 1].x - points[count].x == SIDE_X[along] &&
                points[count + 1].z - points[count].z == SIDE_Z[along]
            ){
                count++;
            }
            if (count >= 4 || count + 1 >= open){
                continue;
            }
            const int x = points[count + 1].x - points[count].x;
            const int z = points[count + 1].z - points[count].z;
            const bool over = x * SIDE_X[side] + z * SIDE_Z[side] > 0;
            const bool on = x * SIDE_X[along] + z * SIDE_Z[along] > 0;
            if (over && (on || count > 0)){
                leaned = leaned_on == 4 * side + along ? leaned + 1 : 0;
                leaned_on = 4 * side + along;
                const bool on_the_way = !aim.exploring || leaned >= LONG_WALL || turn_between(90. * along, aim.direction) < 30;
                const double lean = on_the_way ? LEAN_ON_THE_WAY : LEAN;
                return {
                    normal(90. * along + (side == (along + 1) % 4 ? lean : -lean)),
                    std::min(last_short || still > 0 ? AGAIN_MS : PRESS_MS, most == 3 ? PRESS_MS : most * SQUARE_MS / east_of(90 - lean)), -1
                };
            }
        }
    }

    //  The farthest place on the way that it can go straight to.
    const size_t last = std::min(open - 1, FARTHEST);
    std::array<int, FARTHEST + 1> not_known{};
    for (size_t c = 1; c <= last; c++){
        not_known[c] = not_known[c - 1] + (zone->find(points[c].x, points[c].z, points[c].y) == nullptr);
    }
    for (size_t c = last; c > 1; c--){
        const auto [x, z] = point_of(points[c]);
        if (clear(place, x, z, aim, aim.exploring ? 1000 : not_known[c] + MORE_NEW)){
            return towards(x, z);
        }
    }
    const auto [x, z] = point_of(points[1]);
    Step ret = towards(x, z);
    //  (Right where the player is.)
    if (ret.ms < 0.6 * SQUARE_MS){
        ret.yaw = yaw_of(points[1].x - points[0].x, points[1].z - points[0].z);
        ret.ms = SQUARE_MS;
    }
    return ret;
}


//  Something is not as it looks: it was in the same square again and again, and nothing is new.
bool Walker::Map::in_circles(){
    const size_t known = zone->count() + zone->walls();
    if (known > most_known){
        most_known = known;
        visits.clear();
        return false;
    }
    return ++visits[Zone::key(place_x, place_z)] >= MOST_VISITS;
}

//  Then what it does not get to counts as closed: for good (until it pushes against it), or
//  for a while when the player was there before.
void Walker::Map::close_the_way(){
    size_t c = 1;
    while (c < way.points.size() && zone->find(way.points[c].x, way.points[c].z, way.points[c].y) != nullptr){
        c++;
    }
    const bool is_new = c < way.points.size();
    if (!is_new){
        c = 1;
    }
    if (c < way.points.size()){
        const auto close = [&](Square* square, int side){
            if (square == nullptr){
                return;
            }
            const size_t to = (size_t)side;
            if (is_new){
                square->open = (uint8_t)(square->open & ~(1 << side));
                square->narrow = (uint8_t)(square->narrow & ~(1 << side));
                square->walls[to] = std::max<uint8_t>(square->walls[to], 1);
                square->taken[to] = 0;
            }else{
                square->taken[to] = console.now() + 2 * SOMEBODY_MS;
            }
        };
        const Way::Point& point = way.points[c];
        const Way::Point& before = way.points[c - 1];
        for (int side = 0; side < 4; side++){
            close(zone->find(point.x + SIDE_X[side], point.z + SIDE_Z[side], point.y), opposite(side));
            //  (And slantwise by a square that is new too.)
            const bool towards = (point.x - before.x) * SIDE_X[side] + (point.z - before.z) * SIDE_Z[side] > 0;
            if (towards && zone->find(before.x + SIDE_X[side], before.z + SIDE_Z[side], before.y) == nullptr){
                close(zone->find(before.x, before.z, before.y), side);
            }
        }
    }
    circles++;
    visits.clear();
    most_known = 0;
}


//  No way on. But does it know squares that it does not get to any more? It came from there, so
//  a wall on the way to them is none.
bool Walker::Map::shut_in(){
    const double now = console.now();
    std::vector<std::array<int, 2>> nodes{{place_x, place_z}};
    std::unordered_map<uint64_t, double> seen{{Zone::key(place_x, place_z), place.y}};
    struct Border{
        Square* square;
        size_t side;
        uint64_t behind;
    };
    std::vector<Border> borders;
    for (size_t c = 0; c < nodes.size(); c++){
        const std::array<int, 2> node = nodes[c];
        const double y = seen[Zone::key(node[0], node[1])];
        Square* square = zone->find(node[0], node[1], y);
        for (int side = 0; square != nullptr && side < 4; side++){
            const int x = node[0] + SIDE_X[side];
            const int z = node[1] + SIDE_Z[side];
            const Square* next = zone->find(x, z, y);
            if (next == nullptr){
                continue;
            }
            if (side_cost(square, side, now, true) > 1){
                borders.push_back({square, (size_t)side, Zone::key(x, z)});
            }else if (seen.emplace(Zone::key(x, z), next->y).second){
                nodes.push_back({x, z});
            }
        }
    }
    bool ret = false;
    for (const Border& one : borders){
        if (seen.find(one.behind) == seen.end()){
            one.square->walls[one.side] = 0;
            one.square->taken[one.side] = 0;
            ret = true;
        }
    }
    return ret;
}


//  ---- All together

End Walker::Map::walk(const Aim& aim, double most_ms){
    const double started = console.now();
    presses = against = looks = circles = most_known = 0;
    visits.clear();
    walked = 0;
    const auto seconds = [&]{ return number((console.now() - started) / 1000, 1) + " seconds"; };
    const auto finish = [&](End end, const std::string& why){
        std::string text =
            (aim.exploring ? "looked around to the " + side_name(aim.direction) : "to " + number(aim.target.x) + ", " + number(aim.target.z)) + ": " + why + ", at " +
            place_text(place) + ". " + seconds() + ", " + number(walked) + " far, " + std::to_string(presses) + " presses, " + std::to_string(against) +
            " against something, " + std::to_string(looks) + " long looks.";
        if (zone != nullptr && zone->square > 0){
            text += " Known in zone " + std::to_string(zone_now) + ": " + std::to_string(zone->count()) + " squares, " + std::to_string(zone->walls()) + " walls.";
        }
        if (circles > 0){
            text += " " + std::to_string(circles) + " times it went to and fro.";
        }
        log(text, end == End::NO_WAY ? Say::BAD : Say::STEP);
        if (end == End::NO_WAY){
            draw();
        }
        return end;
    };

    if (const std::optional<End> end = look_closer(true)){
        return *end;
    }
    if (zone->square <= 0 && speeds[0] > 0){
        zone->square = speeds[0] * SQUARE_MS;
        set_square();
    }
    if (aim.exploring){
        for (Door& door : zone->doors){
            for (const Avoided& one : avoided){
                door.left_alone |= one.zone == zone_now && distance(one.place, door.place) < one.radius + 3 * zone->square;
            }
        }
    }
    const bool sure_of_square = running || zone->count() > 0;
    int close = 0;
    int pushes = 0;
    int again = 0;
    for (;;){
        if (!aim.exploring){
            const double left = distance(place, aim.target);
            close += zone->square > 0 && left < zone->square;
            if (left <= aim.within || close > 6){
                //  (It can still have moved on a little.)
                console.wait(60);
                if (const std::optional<Place> now = glance()){
                    place = *now;
                    if (distance(place, aim.target) <= aim.within || close > 6){
                        return finish(End::THERE, "there");
                    }
                }
            }
        }
        if (console.now() - started >= most_ms){
            return finish(End::NO_WAY, "the time is over");
        }
        if (speed() <= 0 || zone->square <= 0){
            const double side = aim.exploring ? aim.direction : yaw_of((double)aim.target.x - place.x, (double)aim.target.z - place.z);
            if (const std::optional<End> end = measure(side)){
                return finish(*end, *end == End::OTHER_ZONE ? "another zone" : *end == End::EVENT ? "something happens" : "the player does not walk");
            }
            continue;
        }

        const double as_now = speed() * SQUARE_MS;
        if (!sure_of_square && (as_now > 1.4 * zone->square || (zone->count() < 12 && std::abs(as_now - zone->square) > 0.2 * zone->square))){
            //  (The first steps were along something, or this is another way to walk.)
            zone->squares.clear();
            zone->x1 = zone->x0 - 1;
            zone->square = as_now;
            set_square();
        }
        way = find_way(aim);
        if (aim.exploring && (way.points.empty() || way.walls > 0)){
            //  Walls all around.
            Way inside = look_inside(aim);
            if (!inside.points.empty()){
                way = std::move(inside);
            }
        }
        const bool closed = way.points.empty() || way.walls >= SURE_WALL;
        if (closed && again < 2 && shut_in()){
            again++;
            continue;
        }
        if (closed || (!aim.exploring && pushes >= MOST_PUSHES)){
            return finish(End::NO_WAY, aim.exploring ? "nothing new is left" : "there are walls all around");
        }
        if (in_circles()){
            close_the_way();
            continue;
        }
        const Step step = steer(aim);
        const Place from = place;
        const int from_x = place_x;
        const int from_z = place_z;
        const double pad = step.yaw - zone->turn;
        if (step.ms > 0){
            pushes += step.ms >= PUSH_MS;
            press(step.yaw, step.ms);
        }else{
            console.wait(500);
        }
        const std::optional<Place> to = glance();
        if (!to){
            Zone& left = *zone;
            const bool sudden = jumped;
            const std::optional<End> end = look_closer(false);
            if (!end){
                if (sudden && ++sudden_ones >= 3){
                    log("the player goes faster than was measured, so that is measured again.");
                    speeds = {};
                    for (auto& [number_of_zone, one] : zones){
                        one.squares.clear();
                        one.x1 = one.x0 - 1;
                        one.square = 0;
                    }
                    sudden_ones = 0;
                }
                continue;
            }
            if (*end == End::OTHER_ZONE){
                remember_door(left, from, from_x, from_z, step.yaw, zone_now);
            }
            return finish(*end, *end == End::OTHER_ZONE ? "another zone" : "something happens");
        }
        if (step.ms > 0){
            look_at_what_came(from, *to, pad, step.ms);
            if (step.door >= 0){
                Door& door = zone->doors[(size_t)step.door];
                door.left_alone = ++door.failed >= 4;
            }
        }
        place = *to;
        sudden_ones = 0;
    }
}

End Walker::Map::through(const Place& door, double most_ms){
    const double started = console.now();
    Aim aim;
    aim.target = door;
    aim.within = 0.6 * SQUARE_MS * (speeds[0] > 0 ? speeds[0] : 0.1);
    for (int tries = 0; tries < 6; tries++){
        //  (When it pushed beside the door, it can have slid away.)
        if (tries == 0 || distance(place, door) > 2 * aim.within){
            const End there = walk(aim, most_ms - (console.now() - started));
            if (there != End::THERE){
                return there;
            }
        }
        const Place from = place;
        const int from_x = place_x;
        const int from_z = place_z;
        Zone& left = *zone;
        press(door_yaw(door, tries), PUSH_MS);
        const std::optional<Place> to = glance();
        if (to && distance(*to, door) <= 2 * aim.within){
            place = *to;
            set_square();
            continue;
        }
        //  (Far from the door: it slid away, or it went through and the zone comes later.)
        jumped |= to.has_value();
        if (const std::optional<End> end = look_closer(false)){
            if (*end == End::OTHER_ZONE){
                remember_door(left, from, from_x, from_z, door.yaw, zone_now);
            }
            return *end;
        }
    }
    log("the door at " + place_text(door) + " does not open: the player stands at " + place_text(place) + ".", Say::BAD);
    return End::NO_WAY;
}

//  What is known, for the log.
void Walker::Map::draw() const{
    if (zone == nullptr || zone->square <= 0 || zone->x1 < zone->x0){
        return;
    }
    const int width = zone->x1 - zone->x0 + 3;
    const int height = zone->z1 - zone->z0 + 3;
    const int scale = std::max({1, (width + 69) / 70, (height + 27) / 28});
    std::vector<std::string> lines((size_t)((height + scale - 1) / scale), std::string((size_t)((width + scale - 1) / scale), ' '));
    const auto set = [&](int x, int z, char letter){
        static const std::string ORDER = " #.D@";
        //  (A door can be outside of the ground that is known.)
        const int row = z - zone->z0 + 1;
        const int column = x - zone->x0 + 1;
        if (row < 0 || row >= height || column < 0 || column >= width){
            return;
        }
        char& there = lines[(size_t)(row / scale)][(size_t)(column / scale)];
        if (ORDER.find(letter) > ORDER.find(there)){
            there = letter;
        }
    };
    for (const auto& [where, floors] : zone->squares){
        const int x = (int)(uint32_t)(where >> 32);
        const int z = (int)(uint32_t)where;
        set(x, z, '.');
        for (const Square& one : floors){
            for (int side = 0; side < 4; side++){
                if ((one.open >> side & 1) == 0 && one.walls[(size_t)side] > 0 && one.taken[(size_t)side] <= 0){
                    set(x + SIDE_X[side], z + SIDE_Z[side], '#');
                }
            }
        }
    }
    for (const Door& door : zone->doors){
        set(zone->at(door.place.x), zone->at(door.place.z), 'D');
    }
    if (zone->squares.find(Zone::key(place_x, place_z)) != zone->squares.end()){
        set(place_x, place_z, '@');
    }
    console.log(
        "Walker: what is known of zone " + std::to_string(zone_now) + ", north is up, a letter is " + number(scale * zone->square) +
        " wide (@ the player, . walked, # a wall, D a door):", Say::PLAIN
    );
    for (const std::string& line : lines){
        console.log("Walker: |" + line + "|", Say::PLAIN);
    }
}


//  ---- To keep

Walker::Walker(UsumRng::Console& console, World& world)
    : m_console(console)
    , m_world(world)
    , m_map(std::make_unique<Map>(console, world))
{}
Walker::~Walker() = default;

End Walker::go_to(const Place& target, double within, double most_ms){
    Aim aim;
    aim.target = target;
    aim.within = within;
    return m_map->walk(aim, most_ms);
}
End Walker::explore(double direction, double most_ms){
    Aim aim;
    aim.exploring = true;
    aim.direction = direction;
    return m_map->walk(aim, most_ms);
}
End Walker::through(const Place& door, double most_ms){
    return m_map->through(door, most_ms);
}
std::optional<Place> Walker::door(int from, int to) const{
    const auto iter = m_map->zones.find(from);
    if (iter != m_map->zones.end()){
        for (const Door& one : iter->second.doors){
            if (one.to == to){
                return one.place;
            }
        }
    }
    return std::nullopt;
}
void Walker::avoid(const Place& place, double radius){
    m_map->avoided.push_back({-1, place, radius});
}
void Walker::forget_avoided(){
    m_map->avoided.clear();
}
void Walker::run(bool on){
    m_map->running = on;
}

//  {"format":..., "walk": how far in a second, "run":..., "zones": {"35": {"square":..., "turn":...,
//   "doors": [[x, y, z, yaw, to, left alone]], "ground": [[x, z, height, which, what]]}}}
//  The ground is in pieces of 8 x 8 squares. "which": a bit for each square that the player was
//  in; "what": three letters for each of those: its walls, its open sides (a bit for each side;
//  both: a part of it is open), and where in the square the player was (0 to 8, in rows of three).
std::string Walker::learned() const{
    static constexpr char HEX[] = "0123456789abcdef";
    const auto rounded = [](double value){ return std::round(value * 100) / 100; };
    JsonObject zones;
    for (const auto& [number_of_zone, zone] : m_map->zones){
        if (zone.square <= 0 || zone.squares.empty()){
            continue;
        }
        struct Piece{
            int x;
            int z;
            double y;
            std::array<std::string, 64> squares;
        };
        std::map<std::pair<int, int>, std::vector<Piece>> pieces;
        for (const auto& [where, floors] : zone.squares){
            const int x = (int)(uint32_t)(where >> 32);
            const int z = (int)(uint32_t)where;
            const int piece_x = (int)std::floor(x / 8.);
            const int piece_z = (int)std::floor(z / 8.);
            const size_t at = (size_t)((z - 8 * piece_z) * 8 + x - 8 * piece_x);
            for (const Square& one : floors){
                std::vector<Piece>& all = pieces[{piece_z, piece_x}];
                Piece* piece = nullptr;
                for (Piece& other : all){
                    if (std::abs(other.y - one.y) < FLOOR / 2 * zone.square && other.squares[at].empty()){
                        piece = &other;
                    }
                }
                if (piece == nullptr){
                    piece = &all.emplace_back();
                    piece->x = piece_x;
                    piece->z = piece_z;
                    piece->y = one.y;
                }
                int walls = one.narrow;
                for (size_t side = 0; side < 4; side++){
                    walls |= (one.walls[side] > 0 && one.taken[side] <= 0 && (one.open >> side & 1) == 0) << side;
                }
                const int in_x = std::clamp((int)((one.x / zone.square - x) * 3), 0, 2);
                const int in_z = std::clamp((int)((one.z / zone.square - z) * 3), 0, 2);
                piece->squares[at] = {HEX[walls], HEX[one.open & 15], HEX[3 * in_z + in_x]};
            }
        }
        JsonArray ground;
        for (const auto& [where, all] : pieces){
            for (const Piece& piece : all){
                std::string which;
                std::string what;
                for (size_t c = 0; c < 64; c += 4){
                    int bits = 0;
                    for (size_t i = 0; i < 4; i++){
                        bits |= !piece.squares[c + i].empty() << i;
                        what += piece.squares[c + i];
                    }
                    which += HEX[bits];
                }
                JsonArray row;
                row.push_back(piece.x);
                row.push_back(piece.z);
                row.push_back(rounded(piece.y));
                row.push_back(std::move(which));
                row.push_back(std::move(what));
                ground.push_back(std::move(row));
            }
        }
        JsonArray doors;
        for (const Door& door : zone.doors){
            JsonArray row;
            for (const float value : {door.place.x, door.place.y, door.place.z, door.place.yaw}){
                row.push_back(rounded(value));
            }
            row.push_back(door.to);
            row.push_back(door.left_alone);
            doors.push_back(std::move(row));
        }
        JsonObject object;
        object["square"] = zone.square;
        object["turn"] = rounded(zone.turn);
        object["doors"] = std::move(doors);
        object["ground"] = std::move(ground);
        zones[std::to_string(number_of_zone)] = std::move(object);
    }
    JsonObject ret;
    ret["format"] = FORMAT;
    ret["walk"] = rounded(1000 * m_map->speeds[0]);
    ret["run"] = rounded(1000 * m_map->speeds[1]);
    ret["zones"] = std::move(zones);
    return ret.dump(-1);
}

bool Walker::learn(const std::string& json){
    std::map<int, Zone> zones;
    std::array<double, 2> speeds{};
    try{
        const JsonValue all = parse_json(json);
        const JsonObject& object = all.to_object_throw();
        if (object.get_string_throw("format") != FORMAT){
            return false;
        }
        const auto real = [](const JsonValue& value, double most){
            const double ret = value.to_double_throw();
            if (!std::isfinite(ret) || std::abs(ret) > most){
                throw Broken();
            }
            return ret;
        };
        const auto digit = [](char letter){
            const int ret = letter >= '0' && letter <= '9' ? letter - '0' : letter >= 'a' && letter <= 'f' ? letter - 'a' + 10 : -1;
            if (ret < 0){
                throw Broken();
            }
            return ret;
        };
        speeds = {real(object.get_value_throw("walk"), 1e6) / 1000, real(object.get_value_throw("run"), 1e6) / 1000};
        for (const auto& [name, value] : object.get_object_throw("zones")){
            const JsonObject& from = value.to_object_throw();
            Zone& zone = zones[std::stoi(name)];
            zone.square = real(from.get_value_throw("square"), 1e5);
            zone.turn = real(from.get_value_throw("turn"), 360);
            if (zone.square <= 0.01 || std::max(speeds[0], speeds[1]) <= 0){
                return false;
            }
            for (const JsonValue& one : from.get_array_throw("doors")){
                const JsonArray& row = one.to_array_throw();
                Door& door = zone.doors.emplace_back();
                door.place = {(float)real(row[0], 1e6), (float)real(row[1], 1e6), (float)real(row[2], 1e6), (float)real(row[3], 360)};
                door.to = (int)real(row[4], 1000);
                door.left_alone = row[5].to_boolean_throw();
            }
            for (const JsonValue& one : from.get_array_throw("ground")){
                const JsonArray& row = one.to_array_throw();
                const int piece_x = (int)real(row[0], 1e6);
                const int piece_z = (int)real(row[1], 1e6);
                const double y = real(row[2], 1e6);
                const std::string& which = row[3].to_string_throw();
                const std::string& what = row[4].to_string_throw();
                size_t at = 0;
                for (int c = 0; c < 64; c++){
                    if ((digit(which.at((size_t)c / 4)) >> c % 4 & 1) == 0){
                        continue;
                    }
                    const int walls = digit(what.at(at));
                    const int open = digit(what.at(at + 1));
                    const int in = digit(what.at(at + 2));
                    at += 3;
                    const int x = 8 * piece_x + c % 8;
                    const int z = 8 * piece_z + c / 8;
                    Square& square = zone.stand(x, z, (x + (in % 3 + 0.5) / 3) * zone.square, y, (z + (in / 3 + 0.5) / 3) * zone.square);
                    square.open = (uint8_t)open;
                    square.narrow = (uint8_t)(walls & open);
                    square.gate = {square.x, square.z, square.x, square.z};
                    for (int side = 0; side < 4; side++){
                        square.walls[(size_t)side] = (uint8_t)((walls & ~open) >> side & 1);
                    }
                }
            }
        }
    }catch (Broken&){
        return false;
    }catch (Exception&){
        return false;
    }catch (std::exception&){
        return false;
    }
    m_map->zones = std::move(zones);
    m_map->speeds = speeds;
    m_map->zone = nullptr;
    m_map->zone_now = -1;
    return true;
}


}
}
}
