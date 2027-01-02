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
#include "UsumStory_Recorder.h"
#include "UsumStory_Tests.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace UsumStory{


namespace{


class MadeUpWorld : public UsumRng::Console{
public:
    static constexpr uint32_t SCENES = 0x34021048;
    static constexpr uint32_t GAME = 0x33f67fe0;
    static constexpr uint32_t EVENTS = 0x33f60000;
    static constexpr uint32_t DATA = 0x33f00000;
    static constexpr uint32_t HERE = 0x33f10000;
    static constexpr uint32_t NOW = 0x33f11000;
    static constexpr uint32_t SAVE = 0x33011928;
    static constexpr uint32_t MODELS_AT = 0x33f8142c;
    static constexpr uint32_t PLAYER = 0x33f81e20;
    static constexpr uint32_t FIELD = 0x30400000;
    static constexpr uint32_t BATTLE = 0x30900000;
    static constexpr uint32_t MAP_ENTRY = 0x30410000;
    static constexpr uint32_t VIEW = 0x30420000;
    static constexpr uint32_t SHARED = 0x10002000;
    static constexpr uint32_t FIELD_RO = 0x6df000;
    static constexpr uint32_t BATTLE_RO = 0x6df000;
    static constexpr uint32_t FIELD_MENU = 0x7e0000;
    static constexpr uint32_t KEYBOARD = 0x9e0000;

    MadeUpWorld(){
        text(0x3e5884, "fnCAH3KrGIl9dgSd");
        word(0x6a599c, SCENES);
        word(0x6a59c4, GAME);
        word(GAME + 0x1c, SCENES);
        word(GAME + 0x20, EVENTS);
        word(GAME + 0x24, DATA);
        word(GAME + 0x2c, HERE);
        word(DATA + 0x04, SAVE);
        word(DATA + 0x54, 0x33fa0000);
        word(0x33fa0000, 0x64bdd0);
        word(DATA + 0xcc, MODELS_AT);
        word(MODELS_AT, 0x64c628);
        word(MODELS_AT + 0x0c, PLAYER);
        word(PLAYER, 0x64c538);
        word(SAVE, 0x64f4a0);
        word(SAVE + 0x15d8, 0x64c1cc);
        word(SAVE + 0x38e0, 0x64f384);
        word(HERE + 0x88, NOW);
        word(NOW + 0x18, PLAYER);
        word(0x6bb2e4, SHARED);
        for (uint32_t c = 0; c < 3; c++){
            //  Somebody near, somebody farther, and a place that is empty.
            const uint32_t model = 0x33f90000 + 0x1000 * c;
            word(MODELS_AT + 0x10 + 4 * c, model);
            word(model, 0x64c1e8);
            word(model + 0xbc, c == 2 ? 0 : 1);
            word(model + 0xc0, c == 2 ? 0 : 1);
        }
        person(0, 130, 1250);
        person(1, 900, 900);
        work(68, 310);
        flag(4073, true);
        field(7, 100, 1200);
        goal(true, 1100, 1700);
    }

    //  ---- The game

    void field(uint32_t zone, double x, double z){
        modules({{FIELD_RO, "FieldRo"}, {FIELD_MENU, "FieldMenu"}});
        word(SCENES, FIELD);
        word(SCENES + 4, MAP_ENTRY);
        word(SCENES + 8, 0);
        word(FIELD, FIELD_RO + 0xd5f44);
        word(FIELD + 0x3dc, FIELD_RO + 0xd735c);
        word(MAP_ENTRY, FIELD_MENU + 0x183a0);
        word(MAP_ENTRY + 0xd0, VIEW);
        word(VIEW, 0x64786c);
        state(0);
        word(NOW + 0x1c, zone);
        m_zone = zone;
        m_x = x;
        m_z = z;
        show_the_player();
    }
    void state(uint32_t value){ word(FIELD + 0x3e0, value); }
    void event(uint32_t vtable){
        word(EVENTS, vtable == 0 ? 0 : 0x33f61000);
        word(0x33f61000, vtable);
    }
    void loading(){ word(SCENES, 0); }
    void another_version(){ word(SAVE, 0x64f4b0); }
    void battle(int mine, int my_level, int other, int other_level){
        modules({{BATTLE_RO, "Battle"}});
        word(SCENES, BATTLE);
        word(SCENES + 4, 0);
        word(NOW + 0x1c, 0);
        word(BATTLE, BATTLE_RO + 0x10b278);
        word(BATTLE + 0x94, 0x30910000);
        word(0x30910000, BATTLE_RO + 0x10a528);
        word(0x30910000 + 0xd0, 0x30920000);
        fighter(0, mine, my_level);
        fighter(1, other, other_level);
    }
    void fighter(uint32_t side, int species, int level){
        const uint32_t record = 0x30002768 + 0x330 * side;
        word(0x30920004 + 0x1c * side, record);
        word(0x30920004 + 0x1c * side + 0x18, 1);
        word(record + 0x0c, (uint32_t)species | (uint32_t)(3 * level) << 16);
        word(record + 0x10, (uint32_t)(2 * level));
        word(record + 0x18, (uint32_t)level);
    }
    void goal(bool shown, float x, float z){
        word(VIEW + 0x170, 0);
        real(VIEW + 0x19c, x);
        real(VIEW + 0x1a0, z);
        word(VIEW + 0x1a4, shown);
    }
    void work(uint32_t number, uint32_t value){
        const uint32_t at = SAVE + 0x15dc + 2 * number;
        const uint32_t old = word(at & ~3u);
        word(at & ~3u, at % 4 == 0 ? (old & 0xffff0000) | value : (old & 0xffff) | value << 16);
    }
    void flag(uint32_t number, bool on){
        const uint32_t at = SAVE + 0x15dc + 2000 + number / 32 * 4;
        const uint32_t bit = 1u << (number % 32);
        word(at, on ? word(at) | bit : word(at) & ~bit);
    }
    void person(uint32_t which, float x, float z){
        real(0x33f90000 + 0x1000 * which + 0x3b0, x);
        real(0x33f90000 + 0x1000 * which + 0x3b8, z);
    }
    void keyboard(bool open){
        std::vector<std::pair<uint32_t, std::string>> all{{FIELD_RO, "FieldRo"}, {FIELD_MENU, "FieldMenu"}};
        if (open){
            all.emplace_back(KEYBOARD, "StrInput");
        }
        modules(all);
    }
    void modules(const std::vector<std::pair<uint32_t, std::string>>& all){
        for (size_t c = 0; c < all.size(); c++){
            word(all[c].first + 0x80, 0x44584946);
            word(all[c].first + 0x84, all[c].first + 0x100);
            word(all[c].first + 0x88, c + 1 < all.size() ? all[c + 1].first : 0);
            text(all[c].first + 0x100, all[c].second);
        }
    }
    //  What the player does with the real buttons, from "ms" on.
    void hold(double ms, double x, double y, uint32_t buttons = 0, int touch_x = -1, int touch_y = -1){
        m_plan.push_back({ms, [=, this]{
            m_pad_x = x;
            m_pad_y = y;
            m_buttons = buttons;
            m_touch_x = touch_x;
            m_touch_y = touch_y;
        }});
    }
    void at(double ms, std::function<void()> what){
        m_plan.push_back({ms, std::move(what)});
    }

    //  ---- The console

    virtual double now() override{ return m_now; }
    virtual void wait(double ms) override{ run_to(m_now + std::max(ms, 0.0)); }
    virtual void press(const UsumRng::Press& what, int hold_ms) override{
        m_pad_x = what.pad_x;
        m_pad_y = what.up ? 1 : what.pad_y;
        run_to(m_now + hold_ms);
        m_pad_x = m_pad_y = 0;
        show_the_buttons();
    }
    virtual bool find_game() override{ return !gone; }
    virtual bool read(uint32_t address, size_t size, std::vector<uint8_t>& bytes, double& ms) override{
        run_to(m_now + 6);
        readings++;
        if (gone || (address < 0x100000 || address >= 0x34184000)){
            return false;
        }
        bytes = memory(address, size);
        ms = m_now - 3;
        return true;
    }
    virtual bool search(uint32_t address, uint32_t length, const std::vector<uint8_t>& what, uint32_t& found) override{
        run_to(m_now + 100);
        for (auto iter = m_words.lower_bound(address); iter != m_words.end() && iter->first < address + length; ++iter){
            if (memory(iter->first, 4) == what){
                found = iter->first;
                return true;
            }
        }
        return false;
    }
    virtual void log(const std::string& text, Say) override{ said += text + "\n"; }
    virtual void count(Count) override{}

    std::vector<uint8_t> memory(uint32_t address, size_t size) const{
        std::vector<uint8_t> ret(size);
        for (size_t c = 0; c < size; c++){
            const uint32_t at = address + (uint32_t)c;
            const auto iter = m_words.find(at & ~3u);
            ret[c] = iter == m_words.end() ? (uint8_t)0 : (uint8_t)(iter->second >> (8 * (at & 3)));
        }
        return ret;
    }

    void run_to(double ms){
        while (m_now < ms){
            const double next = std::min(ms, m_now + 4);
            std::stable_sort(m_plan.begin(), m_plan.end(), [](const auto& a, const auto& b){ return a.first < b.first; });
            while (!m_plan.empty() && m_plan.front().first <= next){
                const std::function<void()> what = std::move(m_plan.front().second);
                m_plan.erase(m_plan.begin());
                what();
            }
            //  600 a second. The camera is turned by 30 degrees: "up" goes to the northeast.
            const double size = std::hypot(m_pad_x, m_pad_y);
            if (size > 0.2){
                const double yaw = std::atan2(m_pad_x, -m_pad_y) - 30 * 3.14159265358979 / 180;
                m_yaw = yaw;
                m_x += std::sin(yaw) * 0.6 * (next - m_now) * std::min(size, 1.0);
                m_z += std::cos(yaw) * 0.6 * (next - m_now) * std::min(size, 1.0);
                show_the_player();
            }
            m_now = next;
            show_the_buttons();
        }
    }

    std::string said;
    int readings = 0;
    bool gone = false;

private:
    uint32_t word(uint32_t address) const{
        const auto iter = m_words.find(address);
        return iter == m_words.end() ? 0 : iter->second;
    }
    void word(uint32_t address, uint32_t value){ m_words[address] = value; }
    void real(uint32_t address, float value){
        uint32_t bits;
        std::memcpy(&bits, &value, sizeof(bits));
        word(address, bits);
    }
    void text(uint32_t address, const std::string& value){
        for (size_t c = 0; c <= value.size(); c += 4){
            uint32_t letters = 0;
            for (size_t i = 0; i < 4 && c + i < value.size(); i++){
                letters |= (uint32_t)(uint8_t)value[c + i] << (8 * i);
            }
            word(address + (uint32_t)c, letters);
        }
    }
    void show_the_player(){
        real(PLAYER + 0x3b0, (float)m_x);
        real(PLAYER + 0x3b4, 290.5f);
        real(PLAYER + 0x3b8, (float)m_z);
        real(PLAYER + 0x428, (float)std::sin(m_yaw / 2));
        real(PLAYER + 0x430, (float)std::cos(m_yaw / 2));
    }
    void show_the_buttons(){
        m_index = (m_index + 1) % 8;
        word(SHARED + 0x10, m_index);
        word(SHARED + 0x28 + 16 * m_index, m_buttons);
        const auto side = [](double value){ return (uint32_t)(uint16_t)(int16_t)std::lround(value * 156); };
        word(SHARED + 0x28 + 16 * m_index + 12, side(m_pad_x) | side(m_pad_y) << 16);
        word(SHARED + 0xb8, m_index);
        word(SHARED + 0xc8 + 8 * m_index, m_touch_x < 0 ? 0 : (uint32_t)m_touch_x | (uint32_t)m_touch_y << 16);
        word(SHARED + 0xcc + 8 * m_index, m_touch_x >= 0);
    }

private:
    std::map<uint32_t, uint32_t> m_words;
    std::vector<std::pair<double, std::function<void()>>> m_plan;
    double m_now = 0;
    uint32_t m_zone = 0;
    double m_x = 0;
    double m_z = 0;
    double m_yaw = 0;
    double m_pad_x = 0;
    double m_pad_y = 0;
    uint32_t m_buttons = 0;
    int m_touch_x = -1;
    int m_touch_y = -1;
    uint32_t m_index = 0;
};


struct Checks{
    std::string failures;
    void operator()(bool ok, const std::string& what){
        if (!ok){
            failures += what + "\n";
        }
    }
    UnitTestResult result() const{
        return failures.empty() ? UnitTestResult(true) : UnitTestResult(failures);
    }
};
bool near_to(double a, double b, double most = 1){
    return std::abs(a - b) <= most;
}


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
}


}
}
}
