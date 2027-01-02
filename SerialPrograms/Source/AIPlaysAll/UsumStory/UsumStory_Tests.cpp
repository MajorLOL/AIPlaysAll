/*  AIPlaysAll Pokemon Ultra Sun and Ultra Moon: the tests of the story's reader and recorder
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Against a made-up game: a memory with the same objects at the same places as in the
 *  game, a flat world that the circle pad walks in (the camera stands askew), a door, a
 *  conversation, a menu and a battle.
 *
 */

#include <algorithm>
#include <cmath>
#include <cstring>
#include <functional>
#include <map>
#include "Common/Cpp/Json/JsonArray.h"
#include "Common/Cpp/Json/JsonObject.h"
#include "Common/Cpp/Json/JsonValue.h"
#include "UsumStory_Beginning.h"
#include "UsumStory_FieldMenus.h"
#include "UsumStory_FirstScreens.h"
#include "UsumStory_PretendGame.h"
#include "UsumStory_Recorder.h"
#include "UsumStory_Tests.h"
#include "UsumStory_Walker.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace UsumStory{


namespace{


class Test_World : public UnitTest{
public:
    Test_World()
        : UnitTest("AIPlaysAll::UsumStory - reads the place, the flag, the story and a battle")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Checks check;
        MadeUpWorld game;
        World world(game);
        check(world.version() == "Ultra Sun 1.2", "the version: " + world.version());
        const std::vector<World::Check> checks = world.check();
        check(checks.size() == 8, "how many objects it looks at: " + std::to_string(checks.size()));
        for (const World::Check& one : checks){
            check(one.ok(), one.what + " is not as expected");
        }
        check(zone_name(7) == "Route 2" && zone_name(379) != "" && zone_name(380) == "" && zone_name(-1) == "", "the names of the zones");
        for (int zone = 0; zone < 380; zone++){
            check(!zone_name(zone).empty(), "zone " + std::to_string(zone) + " has no name");
        }

        Moment now = world.look();
        check(now.doing == Doing::WALKING && now.zone == 7 && now.scene == "FieldRo" && now.event == 0, "walking on Route 2");
        check(now.place && near_to(now.place->x, 100) && near_to(now.place->z, 1200) && near_to(now.place->yaw, 0), "where the player is");
        const int before = game.readings;
        now = world.look();
        check(game.readings - before <= 11, "a second look takes " + std::to_string(game.readings - before) + " readings");

        const std::optional<Goal> goal = world.goal();
        check(goal && goal->map == 0 && near_to(goal->x, 1100) && near_to(goal->z, 1700), "the flag");
        game.goal(false, 1100, 1700);
        check(!world.goal(), "no flag");
        const std::vector<Place> people = world.people(now.place.value_or(Place()));
        check(people.size() == 2 && near_to(people[0].x, 130) && near_to(people[1].x, 900), "the people near the player");

        const std::optional<Story> story = world.story();
        check(story && story->counter() == 310 && story->flag(4073) && !story->flag(4074), "the story");

        game.state(0x11);
        game.event(0x64be80);
        now = world.look();
        check(now.doing == Doing::EVENT && now.event == 0x64be80 && now.place, "a conversation");
        game.state(4);
        game.event(0);
        check(world.look().doing == Doing::MENU, "a menu");
        game.loading();
        now = world.look();
        check(now.doing == Doing::LOADING && !now.place && now.zone == -1, "between two places");
        game.battle(725, 12, 734, 10);
        now = world.look();
        check(now.doing == Doing::BATTLE && now.zone == -1, "a battle");
        const std::optional<Battle> battle = world.battle();
        check(
            battle && battle->mine.size() == 1 && battle->others.size() == 1 && battle->mine[0].species == 725 && battle->mine[0].level == 12 &&
            battle->mine[0].hp == 24 && battle->mine[0].most_hp == 36 && battle->others[0].species == 734 && battle->others[0].level == 10,
            "who fights"
        );
        game.event(0x64be5c);
        check(world.look().lost, "a lost battle");
        game.event(0);
        game.field(79, 2175, 2522);
        now = world.look();
        check(now.doing == Doing::WALKING && now.zone == 79 && now.place && near_to(now.place->x, 2175), "in the Pokemon Center after it");
        check(!world.battle(), "no battle any more");

        game.hold(0, 0.5, -1, 1 << 0 | 1 << 7);
        game.wait(20);
        std::optional<Held> held = world.held();
        check(held && near_to(held->x, 0.5, 0.01) && near_to(held->y, -1, 0.01) && held->touch_x < 0, "the circle pad");
        check(held && pressed(1 << 7, held->buttons) == std::vector<std::string>{"A"}, "the buttons");
        game.hold(0, 0, 0, 0, 160, 88);
        game.wait(50);
        held = world.held();
        check(held && held->buttons == 0 && held->touch_x == 160 && held->touch_y == 88, "the touch");

        double ms = 0;
        check(!world.find_list(ms) && ms > 1000, "there is no list of answers");
        const std::string numbers = world.numbers_of(MadeUpWorld::GAME + 0x18, 16);
        check(numbers == "0 p p p", "the numbers of an object: " + numbers);

        game.gone = true;
        bool gone = false;
        try{
            (void)world.look();
        }catch (World::Gone&){
            gone = true;
        }
        check(gone, "the game is gone");
        return check.result();
    }
};


class Test_Report : public UnitTest{
public:
    Test_Report()
        : UnitTest("AIPlaysAll::UsumStory - the report of Connect the 3DS")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Checks check;
        MadeUpWorld game;
        const auto report = [&]{
            std::string ret;
            for (const std::string& line : look_at_the_story(game)){
                ret += line + "\n";
            }
            return ret;
        };
        const std::string walking = report();
        for (const char* text : {
            "the game is Ultra Sun 1.2.", "Objects: 8 of 8 as expected.", "Loaded: FieldRo, FieldMenu.", "Now: walking, scene FieldRo",
            "zone 7 (Route 2) at 100.0, 290.5, 1200.0, and looks south", "1000 to the east and 500 to the south", "Others near the player: 2, this far: 58, 854.",
            "The buttons and the circle pad can be read", "counter 310, stamps 0, rides: Ride Pager.",
        }){
            check(walking.find(text) != std::string::npos, std::string("not in the report: ") + text + "\n" + walking);
        }
        game.state(0x11);
        const std::string talking = report();
        check(talking.find("A list of answers: not found") != std::string::npos, "no list\n" + talking);
        return check.result();
    }
};


class Test_Recorder : public UnitTest{
public:
    Test_Recorder()
        : UnitTest("AIPlaysAll::UsumStory - records a walk, a door, a conversation and battles")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Checks check;
        MadeUpWorld game;
        std::vector<JsonValue> lines;
        std::string all;
        Recorder recorder(game, [&](const std::string& line){
            all += line + "\n";
            lines.emplace_back(parse_json(line));
        });
        check(recorder.begin("AIPlaysAll \"test\""), "begins\n" + game.said);
        recorder.walk_to_all_sides();

        const double from = game.now();
        //  East for 3 seconds, a turn to the south for 2, and a stop.
        game.hold(from + 200, 0.866, 0.5);
        game.hold(from + 3200, 0.5, -0.866);
        game.hold(from + 5200, 0, 0);
        //  Talks to somebody, and answers a question with the second answer.
        game.hold(from + 6800, 0, 0, 1 << 0);
        game.hold(from + 6880, 0, 0);
        game.at(from + 7000, [&]{ game.state(0x11); game.event(0x64be80); });
        game.hold(from + 8000, 0, 0, 1 << 7);
        game.hold(from + 8100, 0, 0);
        game.hold(from + 8500, 0, 0, 1 << 0);
        game.hold(from + 8600, 0, 0);
        //  A name is typed: that is not in the file.
        game.at(from + 9500, [&]{ game.keyboard(true); });
        game.hold(from + 11000, 0, 0, 0, 100, 120);
        game.hold(from + 11150, 0, 0);
        game.at(from + 11800, [&]{ game.keyboard(false); });
        game.hold(from + 13500, 0, 0, 0, 200, 50);
        game.hold(from + 13650, 0, 0);
        game.at(from + 14500, [&]{ game.state(0); game.event(0); game.work(68, 320); game.flag(1201, true); game.goal(true, 12, 34); });
        //  A door, a battle there, and it is lost.
        game.at(from + 18000, [&]{ game.loading(); });
        game.at(from + 19000, [&]{ game.field(79, 2175, 2522); });
        game.at(from + 21000, [&]{ game.battle(725, 12, 734, 10); });
        game.at(from + 24000, [&]{ game.fighter(1, 735, 11); game.event(0x64be5c); });
        game.at(from + 26000, [&]{ game.loading(); game.event(0); });
        game.at(from + 27000, [&]{ game.field(79, 2100, 2400); });
        while (game.now() < from + 30000){
            game.wait(std::max(recorder.step(), 1.0));
        }
        recorder.end();

        //  Each line with "key", in order.
        const auto with = [&](const char* key){
            std::vector<const JsonObject*> ret;
            for (const JsonValue& line : lines){
                const JsonObject& object = line.to_object_throw();
                if (object.get_value(key) != nullptr){
                    ret.push_back(&object);
                }
            }
            return ret;
        };
        const auto number_of = [](const JsonObject& object, const char* key){ return object.get_double_throw(key); };
        const auto text_of = [](const JsonObject& object, const char* key){ return object.get_string_throw(key); };
        const auto in_list = [](const JsonObject& object, const char* key, size_t at){ return object.get_array_throw(key)[at].to_double_throw(); };

        check(!lines.empty() && text_of(lines[0].to_object_throw(), "format") == "aiplaysall-usum-walk/1", "the first line");
        check(with("story").size() == 1 && number_of(*with("story")[0], "counter") == 310, "where the story is");
        const auto tests = with("test");
        check(tests.size() == 4, "the steps to all sides: " + std::to_string(tests.size()));
        if (tests.size() == 4){
            check(text_of(*tests[0], "test") == "up" && near_to(number_of(*tests[0], "yaw"), 150), "up is to the northeast for the camera");
            const double went = std::hypot(in_list(*tests[0], "to", 0) - in_list(*tests[0], "from", 0), in_list(*tests[0], "to", 2) - in_list(*tests[0], "from", 2));
            check(near_to(went, 600, 20), "how far a second goes: " + std::to_string(went));
        }

        const auto walks = with("walk");
        check(walks.size() >= 9 && walks.size() <= 22, "the lines of the walk: " + std::to_string(walks.size()));
        bool pads = false;
        for (const JsonObject* walk : walks){
            pads |= std::abs(in_list(*walk, "pad", 0)) > 0.4;
        }
        check(pads, "the circle pad is in the walk");
        check(near_to(recorder.totals().walked, 3000, 250), "how far it was: " + std::to_string(recorder.totals().walked));

        const auto begins = with("begin");
        const auto ends = with("end");
        check(begins.size() == 2 && ends.size() == 2, "a conversation and a battle: " + std::to_string(begins.size()) + " and " + std::to_string(ends.size()));
        if (begins.size() == 2 && ends.size() == 2){
            check(text_of(*begins[0], "begin") == "event" && text_of(*begins[0], "event") == "64be80" && begins[0]->get_array_throw("near").size() == 2, "who it was");
            check(near_to(number_of(*ends[0], "seconds"), 7.5, 1.3), "how long the conversation took");
            const JsonObject& works = ends[0]->get_object_throw("works");
            check(in_list(works, "68", 0) == 310 && in_list(works, "68", 1) == 320 && in_list(*ends[0], "on", 0) == 1201, "what changed in the story");
            check(text_of(*begins[1], "begin") == "battle" && ends[1]->get_boolean_throw("lost") && number_of(*begins[1], "zone") == 79, "the battle was lost");
            check(ends[1]->get_array_throw("others").size() == 2 && ends[1]->get_array_throw("mine").size() == 1, "who fought");
        }
        const auto presses = with("press");
        check(
            presses.size() == 3 && text_of(*presses[0], "press") == "A" && text_of(*presses[1], "press") == "DOWN" && text_of(*presses[2], "press") == "A",
            "who talked first, and which answer: " + std::to_string(presses.size())
        );
        if (presses.size() == 3 && begins.size() == 2){
            check(number_of(*presses[0], "t") < number_of(*begins[0], "t") && number_of(*begins[0], "t") < number_of(*presses[1], "t"), "the order of the presses");
        }
        const auto touches = with("touch");
        check(touches.size() == 1 && in_list(*touches[0], "touch", 0) == 200, "what was touched, but not on the keyboard: " + std::to_string(touches.size()));
        const auto doors = with("from");
        check(doors.size() == 5 && number_of(*doors[4], "from") == 7 && number_of(*doors[4], "to") == 79 && near_to(in_list(*doors[4], "came", 0), 2175), "the door");
        check(with("flag").size() == 2 && in_list(*with("flag")[1], "flag", 1) == 34, "the flag moved");
        const auto& totals = recorder.totals();
        check(totals.doors == 1 && totals.events == 1 && totals.battles == 1 && totals.lines == lines.size(), "the totals");
        if (!check.failures.empty()){
            check.failures += all;
        }

        //  Started before the save is loaded, and the game is started again with another save.
        MadeUpWorld again;
        again.loading();
        std::vector<std::string> stories;
        Recorder second(again, [&](const std::string& line){
            if (line.find("\"story\"") != std::string::npos || line.find("\"end\"") != std::string::npos){
                stories.push_back(line);
            }
        });
        check(second.begin("test") && again.said.find("does not walk yet") != std::string::npos, "begins before the save is loaded\n" + again.said);
        const auto play = [&](double ms){
            const double until = again.now() + ms;
            while (again.now() < until){
                again.wait(std::max(second.step(), 1.0));
            }
        };
        play(1000);
        check(stories.empty(), "no story before the player can walk");
        again.field(7, 100, 1200);
        play(1000);
        second.was_away();
        again.work(68, 500);
        play(1000);
        again.event(0x64be80);
        play(1000);
        again.event(0);
        again.work(68, 510);
        play(2000);
        check(
            stories.size() == 3 && stories[0].find("\"counter\":310") != std::string::npos && stories[1].find("\"counter\":500") != std::string::npos &&
            stories[2].find("\"68\":[500,510]") != std::string::npos,
            "the story of each save: " + std::to_string(stories.size())
        );

        //  A game that is not as expected.
        MadeUpWorld other;
        other.another_version();
        Recorder none(other, [](const std::string&){});
        check(!none.begin("test") && other.said.find("the save at 33011928") != std::string::npos, "another version\n" + other.said);
        return check.result();
    }
};


}   //  namespace



void add_tests_UsumStory(UnitTestDatabase& database){
    database.add<Test_World>();
    database.add<Test_Report>();
    database.add<Test_Recorder>();
    add_tests_FirstScreens(database);
    add_tests_FieldMenus(database);
    add_tests_Walker(database);
    add_tests_Beginning(database);
}


}
}
}
