/*  PokemonSwSh AutoStory: tests: places, Pokemon Centers, taxis and the credits
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cmath>
#include <format>
#include <numbers>
#include <string>
#include <utility>
#include <vector>
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Json/JsonObject.h"
#include "Common/Cpp/Json/JsonValue.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "Tests/TestUtils.h"
#include "VideoGames/PokemonSwSh/Programs/Battles/PokemonSwSh_BattleScreens.h"
#include "PokemonSwSh_AutoStoryMenus.h"
#include "PokemonSwSh_AutoStoryPlaceNames.h"
#include "PokemonSwSh_AutoStoryPlaces.h"
#include "PokemonSwSh_AutoStoryPlan.h"
#include "PokemonSwSh_AutoStoryScreens.h"
#include "PokemonSwSh_AutoStory_MadeUpGame.h"
#include "PokemonSwSh_AutoStory_Tests.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{

using namespace std::chrono_literals;
using namespace StoryTests;


namespace{


bool any_line_has(const MadeUpGame& game, const std::string& text){
    return std::any_of(game.lines.begin(), game.lines.end(), [&](const std::string& line){
        return line.find(text) != std::string::npos;
    });
}


//
//  The names of places
//

UnitTestResult check_place_names(CancellableScope&){
    struct Case{
        const char* read;
        const char* place;
        StoryPlaceMatch match;
    };
    for (const Case& test : {
        Case{"Postwick", "Postwick", StoryPlaceMatch::SAME},
        Case{"postwick", "Postwick", StoryPlaceMatch::SAME},
        Case{" Post wick ", "Postwick", StoryPlaceMatch::SAME},
        Case{"Poslwick", "Postwick", StoryPlaceMatch::SAME},
        Case{"Route 6", "Route 6", StoryPlaceMatch::SAME},
        Case{"Route6", "Route 6", StoryPlaceMatch::SAME},
        Case{"Raute 6", "Route 6", StoryPlaceMatch::SAME},
        Case{"Route 8", "Route 6", StoryPlaceMatch::OTHER},
        Case{"Route 9", "Route 6", StoryPlaceMatch::OTHER},
        Case{"Route 10", "Route 1", StoryPlaceMatch::OTHER},
        Case{"Route 1O", "Route 10", StoryPlaceMatch::SAME},
        Case{"Route l", "Route 1", StoryPlaceMatch::UNCLEAR},
        Case{"Route", "Route 1", StoryPlaceMatch::UNCLEAR},
        Case{"Galar Mine", "Galar Mine No. 2", StoryPlaceMatch::OTHER},
        Case{"Galar Mine No.2", "Galar Mine No. 2", StoryPlaceMatch::SAME},
        Case{"Galar Mine No.2", "Galar Mine", StoryPlaceMatch::OTHER},
        Case{"Hammerlocke", "Hammerlocke Stadium", StoryPlaceMatch::OTHER},
        Case{"Stow on Side", "Stow-on-Side", StoryPlaceMatch::SAME},
        Case{"Steamdrift Way", "Route 8", StoryPlaceMatch::SAME},
        Case{"Route 8", "Steamdrift Way", StoryPlaceMatch::SAME},
        Case{"Route 8 Steamdrift Way", "Route 8", StoryPlaceMatch::SAME},
        Case{"Circhester Bay", "Outer Spikemuth", StoryPlaceMatch::OTHER},
        Case{"Circhester Bay", "Circhester", StoryPlaceMatch::OTHER},
        Case{"Pok\xc3\xa9mon League HQ", "Wyndon Stadium", StoryPlaceMatch::SAME},
        Case{"Bridge Field", "Wild Area", StoryPlaceMatch::SAME},
        Case{"", "Postwick", StoryPlaceMatch::UNCLEAR},
        Case{"xx", "Postwick", StoryPlaceMatch::UNCLEAR},
        Case{"Postxyzk", "Postwick", StoryPlaceMatch::UNCLEAR},
        Case{"Somewhere else entirely", "Postwick", StoryPlaceMatch::OTHER},
    }){
        const StoryPlaceMatch match = match_story_place(test.read, test.place);
        if (match != test.match){
            return std::format("\"{}\" and {}: {}", test.read, test.place, (int)match);
        }
        if (!is_story_place(test.place)){
            return std::format("{} is no place", test.place);
        }
    }
    if (is_story_place("route 6") || is_story_place("Kanto") || is_story_place("")){
        return "a place that the game does not have";
    }
    return true;
}


//
//  A look at the save screen
//

class SaveScreenGame : public MadeUpGame{
public:
    SaveScreenGame(CancellableScope& scope)
        : MadeUpGame(scope)
    {}

    bool r_works = true;
    //  Presses of B on the question that do nothing.
    size_t lost_b = 0;
    //  What the save screen reads first, before the name is right.
    std::vector<std::string> first_reads;
    size_t looks = 0;

    virtual void press(Button button, Milliseconds hold, Milliseconds release) override{
        const bool asks = showing == Showing::SAVE_PROMPT;
        if ((button == BUTTON_R && !r_works) || (asks && button == BUTTON_B && lost_b > 0)){
            lost_b -= asks;
            wait(hold + release);
            return;
        }
        if (asks && button == BUTTON_A && m_on_no){
            showing = Showing::WORLD;
            wait(hold + release);
            return;
        }
        looks += showing == Showing::X_MENU && button == BUTTON_R;
        m_on_no = false;
        MadeUpGame::press(button, hold, release);
    }
    virtual void dpad(DpadPosition direction, Milliseconds hold, Milliseconds release) override{
        m_on_no = showing == Showing::SAVE_PROMPT && direction == DPAD_DOWN;
        MadeUpGame::dpad(direction, hold, release);
    }
    virtual StoryScreen read_screen() override{
        StoryScreen ret = MadeUpGame::read_screen();
        if (ret.save == StorySaveScreen::PROMPT && m_on_no){
            ret.save = StorySaveScreen::SAVING_OR_DONE;
        }
        return ret;
    }
    virtual std::string read_save_place() override{
        if (showing == Showing::SAVE_PROMPT && !first_reads.empty()){
            std::string ret = first_reads.front();
            first_reads.erase(first_reads.begin());
            return ret;
        }
        return MadeUpGame::read_save_place();
    }
    virtual bool is_english() const override{
        return english;
    }
    bool english = true;

private:
    //  The cursor is on the second answer.
    bool m_on_no = false;
};

UnitTestResult check_expect_place(CancellableScope& scope){
    struct Case{
        const char* name;
        const char* there;
        const char* wanted;
        const char* result;
        //  How often the save screen opens.
        size_t looks;
        bool english = true;
        bool r_works = true;
        size_t lost_b = 0;
        std::vector<std::string> first_reads = {};
    };
    const std::vector<Case> cases{
        {.name = "the right place", .there = "Route 6", .wanted = "Route 6", .result = "done", .looks = 1},
        {.name = "another place", .there = "Route 8", .wanted = "Route 6", .result = "wrong_place", .looks = 2},
        {.name = "a part of the place", .there = "Steamdrift Way", .wanted = "Route 8", .result = "done", .looks = 1},
        {.name = "not readable", .there = "", .wanted = "Route 6", .result = "done", .looks = 2},
        {.name = "another language", .there = "Route 8", .wanted = "Route 6", .result = "done", .looks = 0, .english = false},
        {.name = "R is dead", .there = "Route 8", .wanted = "Route 6", .result = "done", .looks = 0, .r_works = false},
        {.name = "a slow save screen", .there = "Route 6", .wanted = "Route 6", .result = "done", .looks = 1, .first_reads = {"", "Route 9"}},
        {.name = "a lost B", .there = "Route 6", .wanted = "Route 6", .result = "done", .looks = 1, .lost_b = 1},
        {.name = "B is dead", .there = "Route 6", .wanted = "Route 6", .result = "done", .looks = 1, .lost_b = 3},
    };
    for (const Case& test : cases){
        SaveScreenGame game(scope);
        game.place = test.there;
        game.english = test.english;
        game.r_works = test.r_works;
        game.lost_b = test.lost_b;
        game.first_reads = test.first_reads;
        game.last_door.id = "a";
        const StoryResult result = expect_story_place(game, test.wanted);
        if (code_of(result) != test.result || game.looks != test.looks){
            return std::format("{}: {}, {} looks", test.name, text_of(result), game.looks);
        }
        if (game.showing != Showing::WORLD || game.saves != 0){
            return std::format("{}: screen {}, {} saves", test.name, (int)game.showing, game.saves);
        }
        if (result && (text_of(result).find(test.there) == std::string::npos || text_of(result).find(test.wanted) == std::string::npos)){
            return std::format("{}: the failure does not name both: {}", test.name, text_of(result));
        }
        //  The door that led there was the right one.
        if (game.last_door.id.empty() != (!result && test.looks == 1)){
            return std::format("{}: the last door is \"{}\"", test.name, game.last_door.id);
        }
        if (!result && test.looks != 1 && game.lines.empty()){
            return std::format("{}: passed without a line in the log", test.name);
        }
    }

    //  And what a look returns.
    SaveScreenGame game(scope);
    game.place = "Hulbury";
    game.start_text(1);
    if (const std::string place = look_at_story_place(game); !place.empty()){
        return "a look at the place through a text: " + place;
    }
    game.showing = Showing::X_MENU;
    if (const std::string place = look_at_story_place(game); place != "Hulbury" || game.showing != Showing::WORLD){
        return "a look at the place from the open menu: " + place;
    }
    //  Only the English names are known.
    game.english = false;
    game.looks = 0;
    if (const std::string place = look_at_story_place(game); !place.empty() || game.looks != 0){
        return "a look at the place in another language: " + place;
    }
    return true;
}


//
//  Pokemon Centers
//

//  The counter is in the north, with a nurse at x = 0 who starts to talk again
//  with every A.
class CenterGame : public MadeUpGame{
public:
    CenterGame(CancellableScope& scope)
        : MadeUpGame(scope)
    {
        walls = {{-9000, COUNTER, 9000, 9000}};
        talk = [this]{
            const bool looks_north = facing < 45 || facing > 315;
            if (nurse && looks_north && std::abs(x) <= 150 && y > COUNTER - 100){
                talks++;
                m_phase = Phase::GREETS;
                start_text(2);
            }
        };
    }
    static constexpr double COUNTER = 1800;

    bool nurse = true;
    //  Whether her question can be told from her other texts.
    bool shows_question = true;
    //  Without a text before her question.
    Milliseconds thinks = 0ms;
    //  How often she still does not heal after Yes.
    size_t fails = 0;
    size_t talks = 0;
    size_t heals = 0;

    virtual void press(Button button, Milliseconds hold, Milliseconds release) override{
        if (m_phase == Phase::ASKS && (button == BUTTON_A || button == BUTTON_B)){
            if (button == BUTTON_A){
                m_phase = Phase::HEALS;
                m_heals_until = time() + 4s;
                showing = Showing::UNKNOWN;
            }else{
                m_phase = Phase::SAYS_BYE;
                start_text(1);
            }
            wait(hold + release);
            return;
        }
        MadeUpGame::press(button, hold, release);
    }
    //  Her last text still shows for a moment when the player can walk again.
    virtual StoryScreen read_screen() override{
        return showing == Showing::WORLD && time() < m_free_since + 900ms
            ? StoryScreen{.dialog = StoryDialog::WHITE}
            : MadeUpGame::read_screen();
    }
    virtual BattleView read_battle() override{
        BattleView ret = MadeUpGame::read_battle();
        if (m_phase == Phase::ASKS && shows_question){
            ret.scene = BattleScene::QUESTION;
        }
        return ret;
    }

protected:
    virtual void pass(Milliseconds duration) override{
        MadeUpGame::pass(duration);
        if (m_phase == Phase::GREETS && showing == Showing::WORLD){
            m_phase = Phase::THINKS;
            m_asks_at = time() + thinks;
            showing = Showing::UNKNOWN;
        }
        if (m_phase == Phase::THINKS && time() >= m_asks_at){
            m_phase = Phase::ASKS;
            start_text(1);
        }else if (m_phase == Phase::HEALS && time() >= m_heals_until){
            if (fails > 0){
                fails--;
            }else{
                heals++;
                lead_hp = 1;
            }
            m_phase = Phase::SAYS_BYE;
            start_text(3);
        }else if (m_phase == Phase::SAYS_BYE && showing == Showing::WORLD){
            m_phase = Phase::NOTHING;
            m_free_since = time();
        }
    }

private:
    enum class Phase{
        NOTHING,
        GREETS,
        THINKS,
        ASKS,
        HEALS,
        SAYS_BYE,
    };
    Phase m_phase = Phase::NOTHING;
    Milliseconds m_asks_at = 0ms;
    Milliseconds m_heals_until = 0ms;
    Milliseconds m_free_since = -10s;
};

UnitTestResult check_center(CancellableScope& scope){
    struct Case{
        const char* name;
        double x;
        double y;
        bool nurse;
        bool shows_question;
        const char* result;
        const char* line;
    };
    for (const Case& test : {
        Case{"from the door", 0, 0, true, true, "done", "healed"},
        Case{"at the counter already", 0, CenterGame::COUNTER - 1, true, true, "done", "healed"},
        Case{"a little to the left", -300, 0, true, true, "done", "healed"},
        Case{"a little to the right", 350, 0, true, true, "done", "healed"},
        Case{"the question is not seen", 0, 0, true, false, "done", "not seen"},
        Case{"nobody there", 0, 0, false, true, "no_nurse", nullptr},
    }){
        for (const bool like_a_console : {false, true}){
            CenterGame game(scope);
            game.x = test.x;
            game.y = test.y;
            game.nurse = test.nurse;
            game.shows_question = test.shows_question;
            if (like_a_console){
                game.like_a_console();
            }
            const StoryResult result = heal_at_story_center(game);
            const size_t times = test.nurse ? 1 : 0;
            if (code_of(result) != test.result || game.talks != times || game.heals != times || game.showing != Showing::WORLD){
                return std::format(
                    "{}: {}, {} talks, {} times healed, screen {}, at {:.0f} {:.0f}",
                    test.name, text_of(result), game.talks, game.heals, (int)game.showing, game.x, game.y
                );
            }
            if (test.line != nullptr && !any_line_has(game, test.line)){
                return std::format("{}: the log does not say \"{}\"", test.name, test.line);
            }
        }
    }

    //  The first Pokemon is hurt, and what the nurse does is not as it should be.
    struct Trouble{
        const char* name;
        Milliseconds thinks;
        bool shows_question;
        size_t fails;
        double hp;
        const char* result;
        size_t talks;
        bool new_door = false;
    };
    for (const Trouble& test : {
        Trouble{"she thinks for a moment", 1500ms, true, 0, 0.3, "done", 1},
        Trouble{"B says No to her question", 3000ms, false, 0, 0.3, "not_healed", 2},
        Trouble{"she heals with the second talk", 0ms, false, 1, 0.3, "done", 2},
        Trouble{"the HP cannot be read", 3000ms, false, 0, -1, "done", 1},
        //  Behind a door that a search came to, it can also be a house.
        Trouble{"behind a new door", 0ms, true, 0, 1, "done", 1, true},
        Trouble{"behind a new door, and the question is not seen", 0ms, false, 0, 0.3, "done", 1, true},
        Trouble{"behind a new door, and nobody heals", 0ms, false, 2, 0.3, "not_healed", 2, true},
        Trouble{"behind a new door, and no HP is missing", 0ms, false, 0, 1, "no_nurse", 2, true},
        Trouble{"behind a new door, and the HP cannot be read", 0ms, false, 0, -1, "no_nurse", 2, true},
    }){
        CenterGame game(scope);
        game.last_door.id = test.new_door ? "a door" : "";
        game.thinks = test.thinks;
        game.shows_question = test.shows_question;
        game.fails = test.fails;
        game.lead_hp = test.hp;
        const StoryResult result = heal_at_story_center(game);
        if (code_of(result) != test.result || game.talks != test.talks || game.showing != Showing::WORLD){
            return std::format("{}: {}, {} talks, {} times healed", test.name, text_of(result), game.talks, game.heals);
        }
    }
    return true;
}


//
//  The Flying Taxi
//

//  A Town Map: R and L go through a list of points, and A calls a taxi to the
//  point under the cursor.
class TaxiGame : public MadeUpGame{
public:
    struct Point{
        std::string place;
        double x;
        double y;
        bool in_list = true;
        bool taxi = true;
    };

    TaxiGame(CancellableScope& scope)
        : MadeUpGame(scope)
    {
        place = "Route 5";
        size_t c = 0;
        for (const char* town : {
            "Postwick", "Wedgehurst", "Motostoke", "Turffield", "Hulbury", "Hammerlocke",
            "Stow-on-Side", "Ballonlea", "Circhester", "Spikemuth", "Wyndon",
        }){
            points.push_back({.place = town, .x = 200.0 + 400.0 * (double)(c % 4), .y = 1000.0 - 80.0 * (double)c});
            c++;
        }
    }
    //  At the end of the list, so the indexes of the towns stay.
    void add_stop(const std::string& town, double right, double down){
        const Point& base = point_of(town);
        points.push_back({.place = town, .x = base.x + right, .y = base.y + down, .in_list = false});
    }
    Point& point_of(const std::string& town){
        return *std::find_if(points.begin(), points.end(), [&](const Point& point){ return point.place == town; });
    }

    std::vector<Point> points;
    //  The flag of the goal is on it.
    std::string flag = "Hulbury";
    bool english = true;
    bool r_works = true;
    bool y_works = true;
    bool plus_works = true;
    bool outdoors = true;
    bool shows_question = true;
    //  The map says this name, or that of the town under the cursor.
    std::string fixed_label;
    bool shows_label = false;

    size_t flights = 0;
    //  Which of the points the player is at.
    size_t landed = 0;

    virtual void press(Button button, Milliseconds hold, Milliseconds release) override{
        if (showing == Showing::X_MENU && ((button == BUTTON_A && tile == X_MENU_TOWN_MAP) || (button == BUTTON_PLUS && plus_works))){
            showing = Showing::PAGE;
            m_index = -1;
            m_asks = false;
            m_x = 1700;
            m_y = 100;
            if (button == BUTTON_PLUS){
                to(point_of(flag));
            }
            wait(hold + release);
            return;
        }
        if (showing != Showing::PAGE){
            MadeUpGame::press(button, hold, release);
            return;
        }
        if (m_asks){
            if (button == BUTTON_A){
                flights++;
                place = points[m_wanted].place;
                landed = m_wanted;
                start({.x0 = 0, .y0 = 0, .x1 = 0, .y1 = 0, .what = Showing::FADE});
            }
            m_asks = m_asks && button != BUTTON_B;
        }else if ((button == BUTTON_R || button == BUTTON_L) && r_works){
            const int64_t step = button == BUTTON_R ? 1 : -1;
            const int64_t count = (int64_t)points.size();
            do{
                m_index = (m_index + step + count) % count;
            }while (!points[(size_t)m_index].in_list);
            to(points[(size_t)m_index]);
        }else if (button == BUTTON_Y && y_works){
            to(point_of(flag));
        }else if (button == BUTTON_B){
            showing = Showing::X_MENU;
        }else if (button == BUTTON_A && outdoors){
            for (size_t c = 0; c < points.size(); c++){
                if (points[c].taxi && std::hypot(points[c].x - m_x, points[c].y - m_y) < 45){
                    m_wanted = c;
                    m_asks = true;
                    break;
                }
            }
        }
        wait(hold + release);
    }
    virtual void stick(double degrees, Milliseconds duration, Milliseconds release, Pokemon::StoryPace pace) override{
        if (showing != Showing::PAGE){
            MadeUpGame::stick(degrees, duration, release, pace);
            return;
        }
        const double radians = degrees * std::numbers::pi / 180;
        m_x += std::sin(radians) * 1.6 * (double)duration.count();
        m_y -= std::cos(radians) * 1.6 * (double)duration.count();
        wait(duration + release);
    }
    virtual BattleView read_battle() override{
        BattleView ret = MadeUpGame::read_battle();
        if (showing == Showing::PAGE && m_asks && shows_question){
            ret.scene = BattleScene::QUESTION;
        }
        return ret;
    }
    virtual std::vector<std::string> read_map_places() override{
        if (showing != Showing::PAGE || (!shows_label && fixed_label.empty())){
            return {};
        }
        if (!fixed_label.empty()){
            return {fixed_label};
        }
        for (const Point& point : points){
            if (point.x == m_x && point.y == m_y){
                return {"Route 5", point.place};
            }
        }
        return {};
    }
    virtual bool is_english() const override{
        return english;
    }

    void later(Milliseconds duration){
        wait(duration);
    }

private:
    void to(const Point& point){
        m_x = point.x;
        m_y = point.y;
    }

    int64_t m_index = -1;
    double m_x = 0;
    double m_y = 0;
    bool m_asks = false;
    size_t m_wanted = 0;
};

UnitTestResult check_taxi_to_towns(CancellableScope& scope){
    struct Case{
        const char* name;
        const char* town;
        std::function<void(TaxiGame& game)> change;
        const char* result;
        const char* lands;
        //  Of the first ride, and of a second one to the same town.
        size_t flights;
        size_t later_flights = 1;
    };
    auto extra_point = [](TaxiGame& game){
        game.points.insert(game.points.begin() + 2, {.place = "Route 2", .x = 700, .y = 900});
    };
    auto no_postwick = [](TaxiGame& game){ game.point_of("Postwick").in_list = false; };
    const std::vector<Case> cases{
        {"at once", "Turffield", [](TaxiGame&){}, "done", "Turffield", 1},
        {"the first one", "Postwick", [](TaxiGame&){}, "done", "Postwick", 1},
        {"the last one", "Wyndon", [](TaxiGame&){}, "done", "Wyndon", 1},
        {"one more point in the list", "Hulbury", extra_point, "done", "Hulbury", 2},
        {"one point less", "Turffield", no_postwick, "done", "Turffield", 2},
        {"a road instead of the town", "Motostoke", extra_point, "done", "Motostoke", 2},
        {
            "the map says the name", "Hulbury",
            [&](TaxiGame& game){ extra_point(game); game.shows_label = true; }, "done", "Hulbury", 1
        },
        {
            "the map always says the same name", "Hulbury",
            [](TaxiGame& game){ game.fixed_label = "Postwick"; }, "done", "Hulbury", 1
        },
        {
            "the question is not seen", "Hulbury",
            [&](TaxiGame& game){ extra_point(game); game.shows_question = false; }, "done", "Hulbury", 2
        },
        {
            "another language", "Hulbury",
            [](TaxiGame& game){ game.english = false; }, "done", "Hulbury", 1
        },
        {
            "L and R are dead, and the cursor is on a road", "Hulbury",
            [](TaxiGame& game){
                game.r_works = false;
                game.points.push_back({.place = "Route 5", .x = 1700, .y = 100, .in_list = false});
            }, "wrong_place", "Route 5", 2
        },
        {
            "L and R are dead", "Hulbury",
            [](TaxiGame& game){ game.r_works = false; }, "no_taxi", "Route 5", 0
        },
        {
            "never there", "Hulbury",
            [](TaxiGame& game){
                for (TaxiGame::Point& point : game.points){
                    point.taxi = false;
                }
            }, "no_taxi", "Route 5", 0
        },
        {
            "never there, but at the towns beside it", "Hulbury",
            [](TaxiGame& game){ game.point_of("Hulbury").taxi = false; }, "no_taxi", "Hammerlocke", 1
        },
        {
            "indoors", "Hulbury",
            [](TaxiGame& game){ game.outdoors = false; }, "no_taxi", "Route 5", 0
        },
    };
    for (const Case& test : cases){
        TaxiGame game(scope);
        test.change(game);
        game.last_door.id = "a";
        const StoryResult result = fly_story_taxi_to(game, test.town, 1);
        if (!game.last_door.id.empty()){
            return std::format("{}: the door before the flight can still get the blame", test.name);
        }
        if (code_of(result) != test.result || game.place != test.lands || game.flights != test.flights || game.showing != Showing::WORLD){
            return std::format(
                "{}: {}, in {} after {} flights, screen {}",
                test.name, text_of(result), game.place, game.flights, (int)game.showing
            );
        }
        if (result && text_of(result).find(test.town) == std::string::npos){
            return std::format("{}: the failure does not name the town: {}", test.name, text_of(result));
        }
        if (result){
            continue;
        }
        game.flights = 0;
        if (const StoryResult again = fly_story_taxi_to(game, test.town, 1); again || game.place != test.town || game.flights != test.later_flights){
            return std::format("{}, again: {}, in {} after {} flights", test.name, text_of(again), game.place, game.flights);
        }
    }
    return true;
}

UnitTestResult check_taxi_stops(CancellableScope& scope){
    TaxiGame game(scope);
    const size_t west = game.points.size();
    game.add_stop("Hammerlocke", -165, 10);
    const size_t east = game.points.size();
    game.add_stop("Hammerlocke", 210, -60);
    struct Ride{
        const char* name;
        size_t stop;
        size_t landed;
    };
    for (const Ride& ride : {
        Ride{"in the west", 2, west},
        Ride{"in the east", 3, east},
        Ride{"the town's own", 1, 5},
        Ride{"in the west again", 2, west},
    }){
        game.flights = 0;
        const StoryResult result = fly_story_taxi_to(game, "Hammerlocke", ride.stop);
        if (result || game.landed != ride.landed || game.flights != 1){
            return std::format("{}: {}, at point {} after {} flights", ride.name, text_of(result), game.landed, game.flights);
        }
    }

    //  The same again at once is a new try, which takes the next point.
    TaxiGame two(scope);
    two.add_stop("Wyndon", 60, -60);
    const size_t wrong = two.points.size() - 1;
    two.add_stop("Wyndon", 125, -125);
    for (const Milliseconds pause : {1min, 1min, 120min}){
        const StoryResult result = fly_story_taxi_to(two, "Wyndon", 2);
        const bool first = two.flights == 1;
        if (result || (two.landed == wrong) != first){
            return std::format("two points: {}, at point {} with flight {}", text_of(result), two.landed, two.flights);
        }
        two.later(pause);
    }

    //  But not in the next checkpoint: the one before it passed. Unless that place was
    //  not good.
    struct Flight{
        const char* checkpoint;
        size_t stop;
        bool bad = false;
    };
    for (const std::vector<Flight>& flights : std::vector<std::vector<Flight>>{
        {{"13.50", 0}, {"13.51", 0}, {"13.51", 1}, {"13.52", 1}},
        {{"13.50", 0, true}, {"13.51", 1}, {"13.52", 1}},
    }){
        TaxiGame camp(scope);
        const size_t first_spot = camp.points.size();
        for (const double down : {100.0, 280.0}){
            camp.add_stop("Wyndon", 0, down);
            camp.points.back().place = "Route 10";
        }
        const SwShStoryHooks hooks{.backend = &camp};
        std::vector<Pokemon::StoryCheckpoint> checkpoints = load_swsh_story(hooks);
        for (const Flight& flight : flights){
            std::vector<Pokemon::StoryStep>& steps = std::find_if(
                checkpoints.begin(), checkpoints.end(),
                [&](const Pokemon::StoryCheckpoint& checkpoint){ return checkpoint.id == flight.checkpoint; }
            )->steps;
            Pokemon::RunState state;
            steps.front().run(camp, state);
            const StoryResult result = std::find_if(
                steps.begin(), steps.end(), [](const Pokemon::StoryStep& step){ return step.action == "fly_to"; }
            )->run(camp, state);
            if (result || camp.landed != first_spot + flight.stop){
                return std::format("the camp in {}: {}, at point {}", flight.checkpoint, text_of(result), camp.landed);
            }
            camp.last_taxi_bad = flight.bad;
            camp.later(20min);
        }
    }

    TaxiGame none(scope);
    if (const StoryResult result = fly_story_taxi_to(none, "Motostoke", 2); code_of(result) != "no_taxi" || none.showing != Showing::WORLD){
        return std::format("a stop that is not there: {}, screen {}", text_of(result), (int)none.showing);
    }
    if (const StoryResult result = fly_story_taxi_to(none, "Postwick", 2); code_of(result) != "taxi_unknown"){
        return std::format("a stop that nobody knows: {}", text_of(result));
    }
    return true;
}

UnitTestResult check_taxi_to_goal(CancellableScope& scope){
    struct Case{
        const char* name;
        bool y_works;
        bool plus_works;
        bool outdoors;
        const char* result;
        size_t flights;
    };
    for (const Case& test : {
        Case{"with Y", true, false, true, "done", 1},
        Case{"with +", false, true, true, "done", 1},
        Case{"indoors", true, true, false, "no_taxi", 0},
        Case{"neither", false, false, true, "map_not_open", 0},
    }){
        TaxiGame game(scope);
        game.y_works = test.y_works;
        game.plus_works = test.plus_works;
        game.outdoors = test.outdoors;
        const StoryResult result = fly_story_taxi_to(game, "goal", 1);
        if (code_of(result) != test.result || game.flights != test.flights || (test.flights > 0) != (game.place == game.flag)){
            return std::format("{}: {}, in {} after {} flights", test.name, text_of(result), game.place, game.flights);
        }
    }
    return true;
}


//
//  The credits
//

class CreditsGame : public MadeUpGame{
public:
    struct Part{
        Showing what;
        Milliseconds time;
    };

    CreditsGame(CancellableScope& scope)
        : MadeUpGame(scope)
    {}
    virtual StoryNewGameScreen read_new_game_screen() override{
        StoryNewGameScreen ret;
        if (offers_new_game && showing == Showing::UNKNOWN && m_part >= parts.size()){
            ret.language = 0;
        }
        return ret;
    }
    //  One picture of the credits looks like the X menu.
    virtual StoryScreen read_screen() override{
        StoryScreen ret = MadeUpGame::read_screen();
        if (showing == Showing::UNKNOWN){
            m_looks++;
            ret.main_menu = m_looks == 20 || m_looks == 21;
        }
        return ret;
    }
    virtual bool is_english() const override{
        return english;
    }

    //  What shows without any press, one after the other. The last one stays.
    std::vector<Part> parts;
    bool offers_new_game = false;
    bool english = true;

    void begin(){
        showing = parts[0].what;
        m_until = parts[0].time;
    }

protected:
    virtual void pass(Milliseconds duration) override{
        MadeUpGame::pass(duration);
        if (m_part < parts.size() && time() >= m_until){
            m_part++;
            if (m_part < parts.size()){
                showing = parts[m_part].what;
                m_until = time() + parts[m_part].time;
            }
        }
    }

private:
    size_t m_part = 0;
    Milliseconds m_until = 0ms;
    size_t m_looks = 0;
};

UnitTestResult check_credits(CancellableScope& scope){
    constexpr Showing PICTURES = Showing::UNKNOWN;
    struct Case{
        const char* name;
        std::vector<CreditsGame::Part> parts;
        const char* place;
        const char* result;
        bool offers_new_game = false;
        bool english = true;
    };
    const std::vector<Case> cases{
        {"the credits", {{Showing::WHITE_FADE, 1s}, {PICTURES, 12min}, {Showing::TITLE, 0s}}, "Postwick", "done"},
        {"long credits", {{PICTURES, 20min}, {Showing::TITLE, 0s}}, "Postwick", "done"},
        {"another language", {{PICTURES, 12min}, {Showing::TITLE, 0s}}, "", "done", false, false},
        {"skipped credits", {{PICTURES, 30s}, {Showing::TITLE, 0s}}, "Postwick", "done"},
        {"no credits", {{Showing::TEXT, 30s}, {Showing::WORLD, 0s}}, "Wyndon Stadium", "no_credits"},
        {"the player can walk at once", {{Showing::WORLD, 0s}}, "Wyndon Stadium", "no_credits"},
        {"a battle", {{PICTURES, 30s}, {Showing::BATTLE, 0s}}, "Wyndon Stadium", "battle_on_screen"},
        {"a new game", {{PICTURES, 5min}}, "", "no_save", true},
        {"no end", {{PICTURES, 60min}}, "", "credits_timeout"},
    };
    for (const Case& test : cases){
        CreditsGame game(scope);
        game.parts = test.parts;
        game.place = test.place;
        game.offers_new_game = test.offers_new_game;
        game.english = test.english;
        game.boxes = 100;
        game.turns = 100;
        game.begin();
        const StoryResult result = watch_story_credits(game);
        const bool in_world = code_of(result) == "done" || code_of(result) == "no_credits";
        if (code_of(result) != test.result || (game.showing == Showing::WORLD) != in_world || game.saves != 0){
            return std::format("{}: {}, screen {}, {} saves", test.name, text_of(result), (int)game.showing, game.saves);
        }
        if (game.now() - WallClock::min() > 27min){
            return std::format("{}: too long", test.name);
        }
    }
    return true;
}


//
//  The steps of a plan
//

UnitTestResult check_args(CancellableScope&){
    const SwShStoryHooks hooks;
    Pokemon::StoryActions actions = swsh_story_actions(hooks);
    struct Case{ const char* action; const char* args; bool good; };
    for (const Case& test : {
        Case{"expect_place", R"({"place": "Route 6"})", true},
        Case{"expect_place", R"({"place": "Bridge Field"})", true},
        Case{"expect_place", R"({"place": "route 6"})", false},
        Case{"expect_place", R"({"place": "Hammerlocke Vault"})", false},
        Case{"expect_place", R"({})", false},
        Case{"fly_to", R"({"place": "goal"})", true},
        Case{"fly_to", R"({"place": "goal", "stop": 2})", false},
        Case{"fly_to", R"({"place": "Hammerlocke"})", true},
        Case{"fly_to", R"({"place": "Hammerlocke", "stop": 3})", true},
        Case{"fly_to", R"({"place": "Hammerlocke", "stop": 4})", false},
        Case{"fly_to", R"({"place": "Circhester", "stop": 2})", false},
        Case{"fly_to", R"({"place": "Route 6"})", false},
    }){
        bool taken = true;
        try{
            actions.at(test.action)(parse_json(test.args).to_object_throw());
        }catch (const ParseException&){
            taken = false;
        }
        if (taken != test.good){
            return std::format("{} {}: taken {}", test.action, test.args, taken);
        }
    }
    return true;
}


//
//  Frames
//

UnitTestResult check_place_frames(CancellableScope& scope){
    const std::optional<std::string> menus = frames_folder("menus");
    const std::optional<std::string> maps = frames_folder("y_comm");
    if (!menus || !maps){
        return UnitTestResult(UnitTestResult::SKIPPED, "the frames are not in CommandLineTests");
    }
    std::string wrong;
    for (const std::string& name : files_in(*menus)){
        scope.throw_if_cancelled();
        const std::string place = read_story_save_place(load_test_image(*menus + name));
        const std::string wanted = name == "save-prompt.jpg" ? "Postwick" : "";
        if (place != wanted){
            wrong += std::format("{}: \"{}\" instead of \"{}\"\n", name, place, wanted);
        }
    }
    const ImageRGB32 map = load_test_image(*maps + "not-town-map.jpg");
    //  Its goal names a town, which is not where the cursor is.
    for (const std::string& name : read_story_map_places(map)){
        wrong += std::format("the Town Map says {}\n", name);
    }
    //  It asks nothing, and the player cannot walk on it.
    DummyVideoOverlay overlay;
    const BattleScene scene = read_battle_view(overlay, map).scene;
    const StoryScreen screen = read_story_screen(map);
    if (scene == BattleScene::QUESTION || scene == BattleScene::CHOICE || screen.dialog_or_fade() || screen.main_menu || screen.y_comm){
        wrong += std::format("the Town Map is taken for something else: scene {}\n", (int)scene);
    }
    return wrong.empty() ? UnitTestResult(true) : UnitTestResult(wrong);
}


}   //  namespace


void add_tests_AutoStoryPlaces(UnitTestDatabase& database){
    database.add<Test>("places: names", check_place_names);
    database.add<Test>("places: the save screen", check_expect_place);
    database.add<Test>("places: a Pokemon Center", check_center);
    database.add<Test>("places: a taxi to a town", check_taxi_to_towns);
    database.add<Test>("places: the taxi places of a town", check_taxi_stops);
    database.add<Test>("places: a taxi to the goal", check_taxi_to_goal);
    database.add<Test>("places: the credits", check_credits);
    database.add<Test>("places: args", check_args);
    database.add<Test>("places: frames", check_place_frames);
}



}
}
}
