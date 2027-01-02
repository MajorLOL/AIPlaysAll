/*  AIPlaysAll Pokemon Ultra Sun and Ultra Moon: the tests of the walker
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  In made-up rooms and on a made-up road, with what a real 3DS does: the camera stands
 *  askew or turns, the buttons come 40 ms late, the player turns before it walks, readings
 *  take their time, and a press can be lost.
 *
 */

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <queue>
#include <random>
#include <set>
#include "Common/Cpp/Color.h"
#include "Common/Cpp/Json/JsonObject.h"
#include "Common/Cpp/Json/JsonValue.h"
#include "Common/Cpp/Logging/AbstractLogger.h"
#include "UsumStory_PretendGame.h"
#include "UsumStory_Walker.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace UsumStory{


namespace{

using End = Walker::End;

const char* name_of(End end){
    return end == End::THERE ? "there" : end == End::OTHER_ZONE ? "another zone" : end == End::EVENT ? "event" : "no way";
}
std::string rounded(double value){
    char text[40];
    snprintf(text, sizeof(text), "%.1f", value);
    return text;
}

uint32_t roll(std::mt19937& random){
    return (uint32_t)random();
}
double between(std::mt19937& random, double from, double to){
    return from + (to - from) * (roll(random) % 1000) / 1000;
}

//  Everything here is in steps: what the player walks in a quarter of a second.
struct Box{
    double x0;
    double z0;
    double x1;
    double z1;
    bool has(double x, double z) const{ return x >= x0 && x <= x1 && z >= z0 && z <= z1; }
};
struct Ground{
    //  Where the player can be (the middle of it), and what stands there.
    std::vector<Box> floor;
    std::vector<Box> things;
    //  Round ones: the middle, and how near the player can come.
    struct Round{ double x; double z; double radius; };
    std::vector<Round> trees;
    struct DoorTo{
        Box where;
        uint32_t zone;
        double x;
        double z;
        //  Not 0: a door that the player has to walk against for so long, to this side.
        double push_ms = 0;
        double push_x = 0;
        double push_z = 0;
    };
    std::vector<DoorTo> doors;

    bool free(double x, double z) const{
        return
            std::any_of(floor.begin(), floor.end(), [&](const Box& box){ return box.has(x, z); }) &&
            std::none_of(things.begin(), things.end(), [&](const Box& box){ return box.has(x, z); }) &&
            std::none_of(trees.begin(), trees.end(), [&](const Round& tree){ return std::hypot(x - tree.x, z - tree.z) < tree.radius; });
    }
};

class RealGame : public MadeUpWorld{
public:
    //  "fast": 1 is 600 a second.
    explicit RealGame(double fast = 0.5, uint32_t seed = 1)
        : step(150 * fast)
        , m_fast(fast)
        , m_random(seed)
    {
        person(0, -90000, -90000);
        person(1, -90000, -90000);
        can_stand = [this](double x, double z){
            return
                !frozen && now() >= m_turns_until && m_grounds[m_zone].free(x / step, z / step) &&
                !(somebody && std::hypot(x / step - somebody->first, z / step - somebody->second) < 1);
        };
    }

    //  A zone, and where the player stands in it.
    void ground(uint32_t zone, Ground what){ m_grounds[zone] = std::move(what); }
    void begin(uint32_t zone, double x, double z){ field(zone, x * step, z * step); }

    Place spot(double x, double z) const{ return {(float)(x * step), 290.5f, (float)(z * step), 0}; }
    double x() const{ return m_x / step; }
    double z() const{ return m_z / step; }
    uint32_t zone() const{ return m_zone; }
    void talk(){
        frozen = true;
        state(0x11);
        event(0x64be80);
    }
    void stand_somewhere(double x, double z){
        somebody = {x, z};
        person(0, (float)(x * step), (float)(z * step));
    }

    virtual void press(const UsumRng::Press& what, int hold_ms) override{
        presses++;
        if (pressed_now){
            pressed_now(what, hold_ms);
        }
        if (!(lost && lost(presses))){
            at_ms(now() + LATE_MS, what.pad_x, what.pad_y);
            at_ms(now() + LATE_MS + hold_ms, 0, 0);
        }
        play(hold_ms);
    }
    virtual void wait(double ms) override{ play(std::max(ms, 0.)); }
    virtual bool read(uint32_t address, size_t size, std::vector<uint8_t>& bytes, double& ms) override{
        play((double)(roll(m_random) % 16));
        return MadeUpWorld::read(address, size, bytes, ms);
    }
    virtual void log(const std::string& text, Say how) override{
        MadeUpWorld::log(text, how);
        if (logger != nullptr){
            logger->log(rounded(now() / 1000) + "  " + text);
        }
    }

    const double step;
    bool frozen = false;
    int presses = 0;
    std::optional<std::pair<double, double>> somebody;
    //  Degrees that the camera turned, there (in steps).
    std::function<double(double x, double z)> camera;
    std::function<bool(int press)> lost;
    //  Each 16 ms.
    std::function<void()> meanwhile;
    Logger* logger = nullptr;

private:
    static constexpr double LATE_MS = 40;

    void at_ms(double ms, double x, double y){
        at(ms, [=, this]{
            if (std::hypot(x, y) > 0.2){
                const double side = std::atan2(x, -y);
                const double turned = std::abs(std::remainder(side - m_side, 2 * 3.14159265358979));
                if (turned > 1 || now() > m_walked_ms + 100){
                    m_turns_until = now() + 50;
                }
                m_side = side;
            }
            m_real_x = x;
            m_real_y = y;
        });
    }
    void play(double ms){
        const double until = now() + ms;
        do{
            //  (The made-up world has its camera at 30 degrees already.)
            const double turn = ((camera ? camera(x(), z()) : 0) + 30) * 3.14159265358979 / 180;
            const double side = std::atan2(m_real_x, -m_real_y) + turn;
            const double size = std::hypot(m_real_x, m_real_y) * m_fast;
            m_pad_x = size > 0 ? std::sin(side) * size : 0;
            m_pad_y = size > 0 ? -std::cos(side) * size : 0;
            if (size > 0){
                m_walked_ms = now();
            }
            run_to(std::min(until, now() + 16));
            look_at_the_doors();
            if (meanwhile){
                meanwhile();
            }
        }while (now() < until);
    }
    void look_at_the_doors(){
        if (frozen){
            return;
        }
        for (const Ground::DoorTo& door : m_grounds[m_zone].doors){
            if (!door.where.has(x(), z())){
                continue;
            }
            if (door.push_ms > 0){
                const double side = m_yaw;
                const bool pushes = std::hypot(m_pad_x, m_pad_y) > 0 && std::sin(side) * door.push_x + std::cos(side) * door.push_z > 0.75;
                m_pushed_ms = pushes ? m_pushed_ms + 16 : 0;
                if (m_pushed_ms < door.push_ms){
                    return;
                }
            }
            m_pushed_ms = 0;
            frozen = true;
            loading();
            event(0x64bec8);
            const Ground::DoorTo to = door;
            at(now() + 1500, [this, to]{
                //  (The number of the zone is 0 for a moment.)
                begin(to.zone, to.x, to.z);
                word(NOW + 0x1c, 0);
            });
            at(now() + 1600, [this, to]{
                word(NOW + 0x1c, to.zone);
                event(0);
                frozen = false;
            });
            return;
        }
        m_pushed_ms = 0;
    }

    const double m_fast;
    std::mt19937 m_random;
    std::map<uint32_t, Ground> m_grounds;
    double m_real_x = 0;
    double m_real_y = 0;
    double m_side = 0;
    double m_turns_until = 0;
    double m_walked_ms = -1e9;
    double m_pushed_ms = 0;
};


//  One walk, for the log of the test.
struct Timer{
    RealGame& game;
    Logger& logger;
    double began = game.now();
    double operator()(const std::string& what, End end){
        const double ret = (game.now() - began) / 1000;
        logger.log("TIME " + what + ": " + name_of(end) + " after " + rounded(ret) + " seconds");
        began = game.now();
        return ret;
    }
};


//  A bedroom of 10 x 8 steps with a bed and a table.
Ground bedroom(){
    Ground ret;
    ret.floor = {{0, 0, 10, 8}, {10, 5.4, 11, 6.5}};
    ret.things = {{0, 0, 3, 4}, {5.5, 3, 7.5, 5}};
    ret.doors = {{{10.5, 5.4, 11, 6.5}, 36, 6, 0.5}};
    return ret;
}
//  A house with a living room, a kitchen and a small room: 20 x 14 steps.
Ground house(){
    Ground ret;
    //  Living room, kitchen, hall with the door outside, small room.
    ret.floor = {
        {0, 0, 11, 8}, {12, 0, 20, 7}, {0, 9, 20, 14}, {11, 3, 12, 4.3}, {4, 8, 5.3, 9}, {15, 7, 16.2, 9}, {9, 14, 10.5, 15},
    };
    ret.things = {{2, 3, 6, 5}, {14, 2, 17, 4}, {12, 10, 15, 12}};
    ret.doors = {{{9, 14.5, 10.5, 15}, 0, 50, 50}, {{5.2, -1, 6.8, 0.1}, 35, 9.5, 6, 200, 0, -1}};
    return ret;
}
//  200 steps: 100 to the north and 100 to the west, 7 wide, with trees.
Ground road(){
    Ground ret;
    ret.floor = {{0, 0, 7, 100}, {-100, 0, 7, 7}};
    std::mt19937 random(5);
    for (int c = 0; c < 16; c++){
        ret.trees.push_back({between(random, 0, 7), 94 - 5.5 * c, between(random, 0.8, 1.6)});
        ret.trees.push_back({-3 - 5.5 * c, between(random, 0, 7), between(random, 0.8, 1.6)});
    }
    ret.doors = {{{-100, 0, -99, 7}, 13, 10, 10}};
    return ret;
}


class Test_Room : public UnitTest{
public:
    Test_Room()
        : UnitTest("AIPlaysAll::UsumStory - the walker finds the door of a room, and knows it the next time")
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        Checks check;
        std::string learned;
        double first = 0;
        for (const double direction : {90., 180., 0., -90.}){
            RealGame game;
            game.logger = &logger;
            game.ground(35, bedroom());
            game.ground(36, house());
            game.begin(35, 3.5, 2);
            World world(game);
            Walker walker(game, world);
            Timer timer{game, logger};
            const End end = walker.explore(direction, 120000);
            const double took = timer("the door of a room, looked for at " + rounded(direction), end);
            check(end == End::OTHER_ZONE && game.zone() == 36, std::string("the room: ") + name_of(end) + "\n" + game.said);
            check(took < (direction == 90 ? 10 : 40), "the room took " + rounded(took));
            check(walker.door(35, 36).has_value() && !walker.door(36, 35), "the door is known");
            first = took;
            learned = walker.learned();
        }

        //  From the same place, with what was learned.
        logger.log("LEARNED " + std::to_string(learned.size()) + " " + learned);
        check(learned.size() < 4000, "how much is learned of a room: " + std::to_string(learned.size()));
        RealGame game(0.5, 2);
        game.logger = &logger;
        game.ground(35, bedroom());
        game.ground(36, house());
        game.begin(35, 3.5, 2);
        World world(game);
        Walker walker(game, world);
        check(walker.learn(learned), "what was learned can be read");
        check(walker.learned() == learned, "and is the same again");
        check(!walker.learn("{\"format\":\"something\"}") && !walker.learn("") && walker.learned() == learned, "something else is not learned");
        Timer timer{game, logger};
        End end = walker.explore(-90, 120000);
        const double again = timer("the same the second time", end);
        check(end == End::OTHER_ZONE && again < first / 2 && again < 8, "the second time: " + rounded(first) + " and " + rounded(again) + "\n" + game.said);

        //  Back, and straight through the door that is known.
        game.begin(35, 1, 7);
        const std::optional<Place> door = walker.door(35, 36);
        if (door){
            timer.began = game.now();
            end = walker.through(*door, 30000);
            check(end == End::OTHER_ZONE && timer("through the door that is known", end) < 8, std::string("through the door: ") + name_of(end) + "\n" + game.said);
        }
        return check.result();
    }
};


class Test_House : public UnitTest{
public:
    Test_House()
        : UnitTest("AIPlaysAll::UsumStory - the walker gets out of a house with three rooms")
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        Checks check;
        for (const double fast : {1., 0.3}){
            RealGame game(fast, 3);
            game.logger = &logger;
            game.ground(35, bedroom());
            game.ground(36, house());
            game.begin(36, 6, 0.5);
            World world(game);
            Walker walker(game, world);
            walker.avoid(game.spot(6, 0), 1.6 * game.step);
            Timer timer{game, logger};
            End end = walker.explore(0, 120000);
            double took = timer("out of a house with three rooms", end);
            check(end == End::OTHER_ZONE && game.zone() == 0, std::string("the house: ") + name_of(end) + "\n" + game.said);
            check(took < 40, "the house took " + rounded(took));

            //  And from the kitchen, to all sides, until nothing but the door behind is left.
            game.begin(36, 19, 1);
            timer.began = game.now();
            end = walker.explore(0, 120000);
            took = timer("out of the kitchen, with what is known", end);
            check(end == End::OTHER_ZONE && game.zone() == 0 && took < 25, std::string("from the kitchen: ") + name_of(end) + "\n" + game.said);
            game.begin(36, 19, 13);
            walker.forget_avoided();
            walker.avoid(game.spot(9.75, 14), 2.5 * game.step);
            timer.began = game.now();
            end = walker.explore(180, 120000);
            took = timer("back to the bedroom, whose door has to be pushed", end);
            check(end == End::OTHER_ZONE && game.zone() == 35, std::string("to the bedroom: ") + name_of(end) + "\n" + game.said);
        }
        {
            //  As the guides describe the first house: out of the bedroom by a gap in the south
            //  side, in the corner at the left, and by the mat at the bottom of the living room.
            RealGame game(0.5, 6);
            game.logger = &logger;
            Ground upper;
            upper.floor = {{0, 0, 10, 8}, {0.5, 8, 1.7, 9}};
            upper.things = {{7, 1, 10, 5}, {0, 0, 4, 1.5}, {5.5, 2, 6.3, 3}, {2.2, 6.5, 3.6, 8}};
            upper.doors = {{{0.5, 8.5, 1.7, 9}, 36, 13, 1.2}};
            Ground lower;
            lower.floor = {{0, 0, 14, 10}, {6.2, 10, 7.7, 10.6}, {12.4, -1, 13.6, 0}};
            lower.things = {{0, 0, 5, 3}, {5, 4.5, 9, 6.5}};
            lower.doors = {{{6.2, 10.4, 7.7, 10.6}, 0, 50, 50}, {{12.4, -1, 13.6, -0.4}, 35, 1.1, 7.5}};
            game.ground(35, upper);
            game.ground(36, lower);
            game.begin(35, 6, 4);
            World world(game);
            Walker walker(game, world);
            Timer timer{game, logger};
            End end = walker.explore(0, 120000);
            double took = timer("out of the bedroom of the guides", end);
            check(end == End::OTHER_ZONE && game.zone() == 36 && took < 30, std::string("the bedroom: ") + name_of(end) + " " + rounded(took) + "\n" + game.said);
            //  (The door that it came through, one step behind the player.)
            walker.avoid(*world.look().place, 1.6 * game.step);
            end = walker.explore(0, 120000);
            took = timer("out of the living room of the guides", end);
            check(end == End::OTHER_ZONE && game.zone() == 0 && took < 30, std::string("the living room: ") + name_of(end) + " " + rounded(took) + "\n" + game.said);
            check(walker.door(35, 36).has_value() && walker.door(36, 0).has_value(), "both doors are known");
        }
        return check.result();
    }
};


class Test_Road : public UnitTest{
public:
    Test_Road()
        : UnitTest("AIPlaysAll::UsumStory - the walker follows a road with trees while the camera turns")
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        Checks check;
        RealGame game(0.5, 4);
        game.logger = &logger;
        game.ground(0, road());
        game.begin(0, 3, 99);
        //  Askew at first, and with the road to the west in the corner.
        game.camera = [](double x, double z){
            return z > 20 ? 25. : x > 0 ? 25 + 90 * (20 - z) / 20 : 115.;
        };
        game.lost = [](int press){ return press % 23 == 11; };
        World world(game);
        Walker walker(game, world);
        Timer timer{game, logger};
        const int readings = game.readings;
        End end = walker.explore(180, 300000);
        double took = timer("200 steps of road with trees", end);
        logger.log("READINGS " + rounded((game.readings - readings) / took) + " a second, " + rounded(game.presses / took) + " presses a second");
        check(end == End::OTHER_ZONE && game.zone() == 13, std::string("the road: ") + name_of(end) + "\n" + game.said);
        check(took < 130, "the road took " + rounded(took));
        const std::string learned = walker.learned();
        logger.log("LEARNED " + std::to_string(learned.size()));
        check(learned.size() < 16000, "how much is learned of a road: " + std::to_string(learned.size()));

        RealGame again(0.5, 5);
        again.logger = &logger;
        again.ground(0, road());
        again.begin(0, 3, 99);
        again.camera = game.camera;
        World second(again);
        Walker other(again, second);
        check(other.learn(learned), "what was learned can be read");
        Timer timer2{again, logger};
        end = other.go_to(again.spot(-98, 3), 1.5 * again.step, 300000);
        took = timer2("the same road the second time", end);
        check((end == End::THERE || end == End::OTHER_ZONE) && took < 85, "the second time: " + rounded(took) + " " + name_of(end) + "\n" + again.said);
        return check.result();
    }
};


class Test_In_The_Way : public UnitTest{
public:
    Test_In_The_Way()
        : UnitTest("AIPlaysAll::UsumStory - the walker and somebody in the way, a dead end, the time, a film")
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        Checks check;
        {
            //  A corridor where nobody can pass the other. Somebody comes, and goes away.
            RealGame game(0.5, 6);
            game.logger = &logger;
            Ground corridor;
            corridor.floor = {{0, 0, 30, 1}, {14, 1, 15, 4}};
            game.ground(40, corridor);
            game.begin(40, 1, 0.5);
            game.meanwhile = [&game]{
                const double t = game.now() / 1000;
                //  Into the way, there for 8 seconds, and into the niche.
                const double x = t < 3 ? 25 : t < 6 ? 25 - 3.5 * (t - 3) : 14.5;
                const double z = t < 14 ? 0.5 : std::min(0.5 + 3 * (t - 14), 4.5);
                game.stand_somewhere(x, z);
            };
            World world(game);
            Walker walker(game, world);
            Timer timer{game, logger};
            const End end = walker.go_to(game.spot(29, 0.5), 0.5 * game.step, 60000);
            const double took = timer("somebody in a corridor until the 14th second", end);
            check(end == End::THERE && took < 24, std::string("somebody in the way: ") + name_of(end) + " " + rounded(took) + "\n" + game.said);
        }
        {
            //  In a room there is a way around them.
            RealGame game(0.5, 7);
            game.logger = &logger;
            Ground room;
            room.floor = {{0, 0, 20, 8}};
            game.ground(40, room);
            game.begin(40, 1, 4);
            game.stand_somewhere(8, 4);
            World world(game);
            Walker walker(game, world);
            Timer timer{game, logger};
            End end = walker.go_to(game.spot(19, 4), 0.3 * game.step, 60000);
            double took = timer("18 steps around somebody", end);
            check(end == End::THERE && took < 9, std::string("around somebody: ") + name_of(end) + " " + rounded(took) + "\n" + game.said);

            //  The time limit, and a place that nobody can get to.
            end = walker.go_to(game.spot(1, 1), 0.3 * game.step, 2000);
            took = timer("18 steps with 2 seconds of time", end);
            check(end == End::NO_WAY && took < 3, "the time limit: " + rounded(took));
            end = walker.go_to(game.spot(10, 12), 0.5 * game.step, 120000);
            took = timer("to a place behind a wall", end);
            check(end == End::NO_WAY && took < 119, std::string("behind a wall: ") + name_of(end) + " " + rounded(took));
        }
        {
            //  A dead end, with a door that is left alone.
            RealGame game(0.5, 8);
            game.logger = &logger;
            Ground dead;
            dead.floor = {{0, 0, 2, 20}, {0, 20, 2, 21}};
            dead.doors = {{{0, 20.5, 2, 21}, 36, 6, 0.5}};
            game.ground(36, house());
            game.ground(40, dead);
            game.begin(40, 1, 19);
            World world(game);
            Walker walker(game, world);
            walker.avoid(game.spot(1, 20.5), 1.6 * game.step);
            Timer timer{game, logger};
            End end = walker.explore(180, 240000);
            double took = timer("a dead end of 20 steps", end);
            check(end == End::NO_WAY && took < 220 && game.said.find("nothing new is left") != std::string::npos, std::string("a dead end: ") + name_of(end) + "\n" + game.said);
            check(game.said.find("|") != std::string::npos, "a drawing of it is in the log");

            //  A door that was learned far from the ground that is known: the drawing goes on.
            std::string learned = walker.learned();
            for (size_t at = 0; (at = learned.find("\"doors\":[", at)) != std::string::npos;){
                at += 9;
                learned.insert(at, learned[at] == ']' ? "[90000.0,0.0,-90000.0,0.0,99,false]" : "[90000.0,0.0,-90000.0,0.0,99,false],");
            }
            game.said.clear();
            Walker other(game, world);
            check(other.learn(learned) && other.door(40, 99), "a door far away is learned");
            check(other.explore(180, 300) == End::NO_WAY, "no time to look around");
            check(game.said.find("what is known of zone " + std::to_string(world.look().zone)) != std::string::npos, "the drawing with a door far away");

            walker.forget_avoided();
            end = walker.explore(180, 60000);
            took = timer("out of it again", end);
            check(end == End::OTHER_ZONE && took < 20, std::string("out of a dead end: ") + name_of(end) + "\n" + game.said);
        }
        {
            //  Somebody starts to talk; then the game is gone.
            RealGame game(0.5, 9);
            game.logger = &logger;
            game.ground(35, bedroom());
            game.begin(35, 3.5, 2);
            game.at(2500, [&]{ game.talk(); });
            World world(game);
            Walker walker(game, world);
            Timer timer{game, logger};
            End end = walker.explore(0, 60000);
            check(end == End::EVENT && near_to(timer("a film after 2.5 seconds", end), 3.2, 0.7), std::string("a film: ") + name_of(end) + "\n" + game.said);
            end = walker.go_to(game.spot(9, 1), 20, 5000);
            check(end == End::EVENT && timer("the film goes on", end) < 1, std::string("the film goes on: ") + name_of(end));
            game.frozen = false;
            game.state(0);
            game.event(0);
            game.at(game.now() + 1500, [&]{ game.gone = true; });
            bool gone = false;
            try{
                end = walker.explore(0, 60000);
            }catch (World::Gone&){
                gone = true;
            }
            check(gone, std::string("the game is gone: ") + name_of(end));
        }
        {
            //  Nothing moves the player.
            RealGame game(0.5, 10);
            game.logger = &logger;
            game.ground(35, bedroom());
            game.begin(35, 3.5, 2);
            game.lost = [](int){ return true; };
            World world(game);
            Walker walker(game, world);
            Timer timer{game, logger};
            const End end = walker.explore(0, 60000);
            check(end == End::NO_WAY && timer("no press arrives", end) < 10 && game.said.find("does not walk") != std::string::npos, "no press arrives\n" + game.said);
        }
        return check.result();
    }
};


//  Can the player get from there to a door?
bool can_get_out(const Ground& ground, double x, double z){
    constexpr double PART = 0.1;
    std::set<std::pair<int, int>> seen;
    std::queue<std::pair<int, int>> open;
    const auto add = [&](int a, int b){
        //  (Nothing in the game is so narrow that the player just fits.)
        bool fits = ground.doors[0].where.has(a * PART, b * PART);
        for (const int by_x : {-4, 0}){
            for (const int by_z : {-4, 0}){
                bool all = true;
                for (const int c : {0, 2, 4}){
                    for (const int d : {0, 2, 4}){
                        all &= ground.free((a + by_x + c) * PART, (b + by_z + d) * PART);
                    }
                }
                fits |= all;
            }
        }
        if (fits && seen.emplace(a, b).second){
            open.emplace(a, b);
        }
    };
    add((int)std::lround(x / PART), (int)std::lround(z / PART));
    while (!open.empty()){
        const auto [a, b] = open.front();
        open.pop();
        if (ground.doors[0].where.has(a * PART, b * PART)){
            return true;
        }
        add(a + 1, b);
        add(a - 1, b);
        add(a, b + 1);
        add(a, b - 1);
    }
    return false;
}

class Test_Random_Rooms : public UnitTest{
public:
    Test_Random_Rooms()
        : UnitTest("AIPlaysAll::UsumStory - the walker gets out of 50 random rooms")
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        Checks check;
        std::mt19937 random(20270102);
        std::vector<double> all;
        for (int room = 0; room < 50;){
            Ground ground;
            const double wide = between(random, 6, 14);
            const double deep = between(random, 5, 11);
            ground.floor = {{0, 0, wide, deep}};
            for (uint32_t c = roll(random) % 6; c > 0; c--){
                const double x = between(random, 0, wide);
                const double z = between(random, 0, deep);
                ground.things.push_back({x, z, x + between(random, 0.5, 4), z + between(random, 0.5, 3)});
            }
            if (roll(random) % 2 == 0){
                //  A wall through it, with a gap.
                const double at = between(random, 2, wide - 3);
                const double gap = between(random, 0, deep - 1.2);
                ground.things.push_back({at, -1, at + 0.7, gap});
                ground.things.push_back({at, gap + between(random, 0.6, 1.2), at + 0.7, deep + 1});
            }
            //  The door: 0.8 to 1.4 steps wide, in one of the walls. Half of them have to be
            //  walked against.
            const uint32_t side = roll(random) % 4;
            const double half = between(random, 0.4, 0.7);
            const double x = side == 1 ? wide : side == 3 ? 0 : between(random, half, wide - half);
            const double z = side == 0 ? deep : side == 2 ? 0 : between(random, half, deep - half);
            const double out_x = side == 1 ? 1 : side == 3 ? -1 : 0;
            const double out_z = side == 0 ? 1 : side == 2 ? -1 : 0;
            if (roll(random) % 2 == 0){
                ground.floor.push_back({
                    x + std::min(0., out_x) - half * std::abs(out_z), z + std::min(0., out_z) - half * std::abs(out_x),
                    x + std::max(0., out_x) + half * std::abs(out_z), z + std::max(0., out_z) + half * std::abs(out_x)
                });
                const double a = x + 0.75 * out_x;
                const double b = z + 0.75 * out_z;
                ground.doors = {{{a - 0.5, b - 0.5, a + 0.5, b + 0.5}, 36, 6, 0.5}};
            }else{
                ground.doors = {{
                    {x - half * std::abs(out_z) - 0.1 * std::abs(out_x), z - half * std::abs(out_x) - 0.1 * std::abs(out_z),
                     x + half * std::abs(out_z) + 0.1 * std::abs(out_x), z + half * std::abs(out_x) + 0.1 * std::abs(out_z)},
                    36, 6, 0.5, 150, out_x, out_z
                }};
            }
            const double from_x = between(random, 0, wide);
            const double from_z = between(random, 0, deep);
            const double direction = 90. * (roll(random) % 4);
            const double askew = between(random, -180, 180);
            const uint32_t seed = roll(random);
            //  (Nobody puts a cupboard in front of a door.)
            bool free = true;
            for (const double along : {-half, 0., half}){
                for (const double in : {0.05, 0.5, 1.}){
                    free &= ground.free(x - in * out_x + along * std::abs(out_z), z - in * out_z + along * std::abs(out_x));
                }
            }
            if (!free || !ground.free(from_x, from_z) || !can_get_out(ground, from_x, from_z) || std::hypot(from_x - x, from_z - z) < 2){
                continue;
            }
            room++;

            RealGame game(between(random, 0.25, 1), seed);
            game.ground(35, ground);
            game.ground(36, house());
            game.begin(35, from_x, from_z);
            game.camera = [=](double, double){ return askew; };
            std::mt19937 luck(seed);
            game.lost = [&luck](int){ return roll(luck) % 40 == 0; };
            World world(game);
            Walker walker(game, world);
            const End end = walker.explore(direction, 240000);
            const double took = game.now() / 1000;
            all.push_back(took);
            logger.log(
                "ROOM " + std::to_string(room) + ": " + rounded(wide) + " x " + rounded(deep) + ", " + std::to_string(ground.things.size()) + " things, " +
                (ground.doors[0].push_ms > 0 ? "a door to push" : "an opening") + ", " + name_of(end) + " after " + rounded(took) + " seconds"
            );
            if (end != End::OTHER_ZONE || took > 60){
                logger.log(game.said);
            }
            check(end == End::OTHER_ZONE, "room " + std::to_string(room) + ": " + name_of(end) + " after " + rounded(took) + "\n" + game.said);
        }
        std::sort(all.begin(), all.end());
        logger.log("TIME 50 rooms: half within " + rounded(all[25]) + ", 45 within " + rounded(all[44]) + ", the slowest " + rounded(all.back()) + " seconds");
        check(all[25] < 30 && all[44] < 60, "how long the rooms took: " + rounded(all[25]) + ", " + rounded(all[44]) + ", " + rounded(all.back()));
        return check.result();
    }
};


}   //  namespace



void add_tests_Walker(UnitTestDatabase& database){
    database.add<Test_Room>();
    database.add<Test_House>();
    database.add<Test_Road>();
    database.add<Test_In_The_Way>();
    database.add<Test_Random_Rooms>();
}


}
}
}
