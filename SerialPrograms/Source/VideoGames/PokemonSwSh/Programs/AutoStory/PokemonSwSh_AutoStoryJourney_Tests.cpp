/*  PokemonSwSh AutoStory: tests: ways with scenes that nobody counted
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <format>
#include <set>
#include <string>
#include <vector>
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Json/JsonArray.h"
#include "Common/Cpp/Json/JsonObject.h"
#include "Common/Cpp/Json/JsonValue.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "PokemonSwSh_AutoStoryJourney.h"
#include "PokemonSwSh_AutoStoryPlan.h"
#include "PokemonSwSh_AutoStory_MadeUpGame.h"
#include "PokemonSwSh_AutoStory_Tests.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{

using namespace std::chrono_literals;
using namespace StoryTests;
using Pokemon::StoryFailure;


namespace{


//
//  Straight on
//

//  From the lobby to the pitch: the staff member at the desk does not stand
//  straight ahead, and answers A with a way to another room. There is a door
//  after it, and then a battle that starts by itself.
class MadeUpStadium : public MadeUpGame{
public:
    MadeUpStadium(CancellableScope& scope)
        : MadeUpGame(scope)
    {
        goal = "a";
        walls = {{-3000, 2000, 3000, 2100}, {-300, 11000, 300, 11100}};
        triggers = {
            {-9000, 13000, 9000, 13100, Showing::FADE},
            {-9000, 15000, 9000, 15100, Showing::BATTLE, 1, 4},
        };
        talk = [this]{
            if (y > 1900 && y < 2000 && 300 < x && x < 1500){
                asked++;
                start_text(3);
                x = 0;
                y = 10000;
                goal = hides_goal ? "" : goal;
            }else if (y > 10900 && y < 11000 && -400 < x && x < 400){
                //  Someone who stays there and always says the same.
                chats++;
                start_text(2);
            }
        };
        battle_over = [this](bool){
            y = 50000;
            goal = "b";
        };
    }
    //  As the save screen says it.
    std::string place() const{
        return !readable ? "" : y > 40000 ? "Wyndon" : "Wyndon Stadium";
    }
    StoryGuide guide(){
        return StoryGuide{.explore = {}, .place = [this]{ return place(); }};
    }

    bool readable = true;
    //  The menu does not show it from the first scene to the last one.
    bool hides_goal = false;
    size_t asked = 0;
    size_t chats = 0;
};

UnitTestResult check_go_on(CancellableScope& scope){
    using Until = StoryGoOn::Until;
    struct Case{
        const char* name;
        Until until;
        bool readable;
        bool loses;
        const char* result;
        Showing showing;
        size_t fights;
        bool hides_goal = false;
    };
    for (const Case& test : {
        Case{"to the battle", Until::BATTLE, true, false, "done", Showing::BATTLE, 0},
        Case{"to the first scene", Until::SCENE, true, false, "done", Showing::WORLD, 0},
        Case{"to the hotel", Until::PLACE, true, false, "done", Showing::WORLD, 1},
        Case{"to the hotel, by the goal", Until::PLACE, false, false, "done", Showing::WORLD, 1},
        Case{"to the hotel, by the goal that did not show at first", Until::PLACE, false, false, "done", Showing::WORLD, 1, true},
        Case{"to the hotel, with a loss", Until::PLACE, true, true, "battle_lost", Showing::WORLD, 1},
    }){
        MadeUpStadium game(scope);
        game.readable = test.readable;
        game.hides_goal = test.hides_goal;
        game.loses = test.loses;
        StoryGoOn way{.until = test.until, .limit = 5min};
        if (test.until == Until::PLACE){
            way.places = {"Wyndon"};
        }
        const StoryResult result = go_on_story(game, way, game.guide());
        if (code_of(result) != test.result || game.showing != test.showing || game.asked != 1 ||
            (game.moves_used.empty() ? 0u : 1u) != test.fights
        ){
            return std::format(
                "{}: {}, screen {}, asked {} times, at {:.0f} {:.0f}",
                test.name, text_of(result), (int)game.showing, game.asked, game.x, game.y
            );
        }
        if (test.until != Until::SCENE && (game.chats < 1 || game.chats > 6)){
            return std::format("{}: {} chats with who stands in the way", test.name, game.chats);
        }
    }

    //  Nothing there. Then the checkpoint has another way, or none.
    for (const char* or_skip_to : {"", "walk"}){
        MadeUpGame game(scope);
        game.walls = {{-90000, 2000, 90000, 2100}};
        const StoryResult result = go_on_story(game, StoryGoOn{.limit = 2min, .or_skip_to = or_skip_to}, StoryGuide{});
        if (code_of(result) != (or_skip_to[0] == '\0' ? "way_not_found" : "skipped") || result->resume_at_action.value_or("") != or_skip_to){
            return std::format("nothing there, or skip to \"{}\": {}", or_skip_to, text_of(result));
        }
    }
    //  A lost battle is no reason to take the other way.
    MadeUpStadium game(scope);
    game.loses = true;
    const StoryResult result = go_on_story(
        game, StoryGoOn{.until = Until::PLACE, .places = {"Wyndon"}, .or_skip_to = "walk"}, game.guide()
    );
    return code_of(result) == "battle_lost" && !result->resume_at_action
        ? UnitTestResult(true)
        : UnitTestResult("a lost battle: " + text_of(result));
}


//
//  Searches
//

//  What one search finds in the made-up story, and where the player is after it.
struct Leg{
    //  "": the end that it searched for.
    std::string failure = {};
    //  Boxes of a text that starts then.
    size_t text = 0;
    std::string place = {};
    std::string goal = {};
};

class MadeUpSearch : public MadeUpGame{
public:
    MadeUpSearch(CancellableScope& scope, std::vector<Leg> way, std::string start)
        : MadeUpGame(scope)
        , m_way(std::move(way))
        , m_place(std::move(start))
    {
        goal = "a";
        //  The door behind the player.
        triggers = {{-9000, -2100, 9000, -2000, Showing::FADE}};
    }

    StoryGuide guide(){
        return StoryGuide{
            .explore = [this](const StoryExplore& explore) -> StoryResult{
                const Leg& leg = m_way.at(searches);
                ids += explore.id + "/" + std::to_string((int)explore.hints.front().degrees) + " ";
                searches++;
                wait(10s);
                m_place = leg.place;
                goal = leg.goal;
                hears_of_arrival = !explore.arrived || explore.arrived() == (leg.place == "Wyndon Stadium");
                can_ask = (bool)explore.arrived;
                y = 0;
                triggers[0].used = !has_way_out;
                if (!leg.failure.empty()){
                    return StoryFailure{.code = leg.failure, .detail = "made up"};
                }
                if (leg.text > 0){
                    start_text(leg.text);
                }
                return std::nullopt;
            },
            .place = [this]{ return m_place; },
        };
    }

    std::string ids;
    size_t searches = 0;
    bool has_way_out = true;
    bool can_ask = false;
    bool hears_of_arrival = true;

private:
    const std::vector<Leg> m_way;
    std::string m_place;
};
UnitTestResult check_place_search(CancellableScope& scope){
    using End = StoryExplore::End;
    struct Case{
        const char* name;
        std::vector<Leg> way;
        const char* start;
        End end;
        bool can_be_wrong;
        const char* result;
        const char* searches;
    };
    const char* const HOTEL = "Wyndon";
    const char* const STADIUM = "Wyndon Stadium";
    const Leg into_stadium{.place = STADIUM, .goal = "a"};
    const Leg into_center{.place = HOTEL, .goal = "a"};
    const Leg scene_outside{.text = 3, .place = HOTEL, .goal = "a"};
    for (const Case& test : {
        Case{"the right door", {into_stadium}, HOTEL, End::FADE_BLACK, true, "done", "door/0 "},
        Case{"there already", {}, STADIUM, End::FADE_BLACK, true, "done", ""},
        Case{"the wrong door first", {into_center, into_stadium}, HOTEL, End::FADE_BLACK, true, "done", "door/0 door (2)/90 "},
        Case{"only wrong doors", {into_center, into_center, into_center, into_center, into_stadium},
            HOTEL, End::FADE_BLACK, true, "wrong_place", "door/0 door (2)/90 door (3)/90 door (4)/90 "},
        Case{"a scene behind the door", {{.text = 3, .place = STADIUM, .goal = "a"}}, HOTEL, End::FADE_BLACK, true, "done", "door/0 "},
        Case{"a scene and no door", {scene_outside, into_center, into_stadium},
            HOTEL, End::FADE_BLACK, true, "done", "door/0 door (2)/0 door (3)/90 "},
        Case{"a scene and only wrong doors", {scene_outside, into_center, into_center, into_center, into_center, into_stadium},
            HOTEL, End::FADE_BLACK, true, "wrong_place", "door/0 door (2)/0 door (3)/90 door (4)/90 door (5)/90 "},
        Case{"two scenes on the way", {{.text = 3, .place = HOTEL, .goal = "b"}, into_stadium},
            HOTEL, End::SCENE, false, "done", "door/0 door (2)/0 "},
        Case{"nothing found", {{.failure = "stuck", .place = HOTEL, .goal = "a"}}, HOTEL, End::SCENE, false, "stuck", "door/0 "},
        Case{"nothing found, but there", {{.failure = "stuck", .place = STADIUM, .goal = "a"}}, HOTEL, End::SCENE, false, "done", "door/0 "},
        Case{"a lost battle", {{.failure = "battle_lost", .place = STADIUM, .goal = "a"}}, HOTEL, End::SCENE, false, "battle_lost", "door/0 "},
        Case{"anywhere", {into_center}, HOTEL, End::SCENE, false, "done", "door/0 "},
        Case{"unreadable, behind a door", {{.goal = "a"}}, "", End::FADE_BLACK, true, "done", "door/0 "},
        Case{"unreadable, a scene behind the door", {{.text = 3, .goal = "a"}}, "", End::FADE_BLACK, true, "done", "door/0 "},
        Case{"unreadable, until the goal shows", {{.goal = ""}, {.goal = "b"}}, "", End::SCENE, false, "done", "door/0 door (2)/0 "},
        Case{"unreadable, until the next goal", {{.goal = "a"}, {.goal = "b"}}, "", End::SCENE, false, "done", "door/0 door (2)/0 "},
        Case{"unreadable, nothing found", {{.failure = "stuck", .goal = "b"}}, "", End::SCENE, false, "stuck", "door/0 "},
    }){
        MadeUpSearch game(scope, test.way, test.start);
        StoryPlaceSearch search{
            .explore = {.id = "door", .hints = {StoryHint{}}, .end = test.end},
            .places = {"Pokemon League HQ", STADIUM},
        };
        if (test.name == std::string("anywhere")){
            search.places.clear();
        }
        if (test.can_be_wrong){
            search.from_wrong_door = {StoryHint{.degrees = 90}};
        }
        const StoryResult result = search_story_place(game, search, game.guide());
        if (code_of(result) != test.result || game.ids != test.searches || game.showing != Showing::WORLD){
            return std::format("{}: {} after {}, screen {}", test.name, text_of(result), game.ids, (int)game.showing);
        }
        if (!game.hears_of_arrival || (game.searches > 0 && game.can_ask == search.places.empty())){
            return std::format("{}: the search does not hear whether it arrived", test.name);
        }
    }

    //  The next try goes into the same wrong doors first, and still gets to new ones.
    {
        const std::vector<Leg> wrong_ones(9, into_center);
        std::vector<Leg> way = wrong_ones;
        way.emplace_back(into_stadium);
        MadeUpSearch game(scope, way, HOTEL);
        const StoryPlaceSearch search{
            .explore = {.id = "door", .hints = {StoryHint{}}, .end = End::FADE_BLACK},
            .places = {STADIUM},
            .from_wrong_door = {StoryHint{.degrees = 90}},
        };
        const StoryResult first = search_story_place(game, search, game.guide());
        const size_t searches = game.searches;
        const StoryResult second = search_story_place(game, search, game.guide());
        if (code_of(first) != "wrong_place" || searches != 4 || second || game.searches != 10){
            return std::format("two tries: {} after {}, {} after {}", text_of(first), searches, text_of(second), game.searches);
        }

        //  A wrong one without a way out.
        MadeUpSearch closed(scope, {into_center}, HOTEL);
        closed.has_way_out = false;
        if (const StoryResult result = search_story_place(closed, search, closed.guide()); code_of(result) != "wrong_place"){
            return "no way out: " + text_of(result);
        }
    }

    //  With another way around it.
    for (const char* failure : {"", "stuck", "battle_lost"}){
        MadeUpSearch game(scope, {{.failure = failure, .place = HOTEL, .goal = "a"}}, HOTEL);
        const StoryPlaceSearch search{
            .explore = {.id = "door", .hints = {StoryHint{}}, .end = End::FADE_BLACK}, .places = {STADIUM}, .searches = 1, .or_skip_to = "walk",
        };
        const StoryResult result = search_story_place(game, search, game.guide());
        const bool lost = failure == std::string("battle_lost");
        if (!result || result->resume_at_action.value_or("") != (lost ? "" : "walk")){
            return std::format("or skip after \"{}\": {}", failure, text_of(result));
        }
    }
    return true;
}

//  The names of the other languages are not known, so the first door is the right one.
UnitTestResult check_place_search_in_french(CancellableScope& scope){
    class French : public MadeUpGame{
    public:
        using MadeUpGame::MadeUpGame;
        virtual bool is_english() const override{
            return false;
        }
    };
    French game(scope);
    game.goal = "a";
    game.place = "Stade de Winscor";
    size_t searches = 0;
    StoryGuide guide = story_guide(game);
    guide.explore = [&](const StoryExplore&) -> StoryResult{
        searches++;
        return std::nullopt;
    };
    const StoryPlaceSearch search{
        .explore = {.id = "door", .hints = {StoryHint{}}, .end = StoryExplore::End::FADE_BLACK},
        .places = {"Wyndon Stadium"},
        .from_wrong_door = {StoryHint{.degrees = 90}},
    };
    const StoryResult result = search_story_place(game, search, guide);
    return !result && searches == 1
        ? UnitTestResult(true)
        : UnitTestResult(std::format("{} after {} searches", text_of(result), searches));
}

UnitTestResult check_skips(CancellableScope&){
    std::string wrong;
    struct Case{ const char* place; bool there; bool skips; };
    for (const Case& test : {
        Case{"Wyndon", true, true},          Case{"Wyndon", false, false},
        Case{"Wyndon Stadium", true, false}, Case{"Wyndon Stadium", false, true},
        Case{"", true, false},               Case{"", false, true},
    }){
        const StoryGuide guide{.explore = {}, .place = [&]{ return test.place; }};
        const StoryResult result = skip_by_story_place("Wyndon", test.there, "walk", guide);
        if (result.has_value() != test.skips || (result && result->resume_at_action != "walk")){
            wrong += std::format("in \"{}\", {}: {}\n", test.place, test.there, text_of(result));
        }
    }
    return wrong.empty() ? UnitTestResult(true) : UnitTestResult(wrong);
}

//  Whether explore_story() does what a search needs from it here: someone in the
//  way who asks something gets A when the plan says so, and it stops as soon as
//  the player is there.
class WhoAsks : public MadeUpGame{
public:
    WhoAsks(CancellableScope& scope)
        : MadeUpGame(scope)
    {
        walls = {{-90000, 3000, 90000, 3100}};
        talk = [this]{ start_text(3); };
    }
    virtual void press(Button button, Milliseconds hold, Milliseconds release) override{
        if (showing == Showing::TEXT){
            answers += button == BUTTON_A ? "A" : "B";
        }
        MadeUpGame::press(button, hold, release);
    }
    std::string answers;
};
UnitTestResult check_search_talks(CancellableScope& scope){
    WhoAsks game(scope);
    StoryExplore explore{.id = "talk", .hints = {StoryHint{.until = StoryHint::Until::WALL}}};
    explore.talk = true;
    StoryResult result = explore_story(game, explore);
    if (code_of(result) == "not_built"){
        return UnitTestResult(UnitTestResult::SKIPPED, "there is no search yet");
    }
    if (result || game.answers != "AAA"){
        return std::format("talk: {}, answers {}", text_of(result), game.answers);
    }
    //  A text that is not wanted, but it leads there.
    WhoAsks other(scope);
    explore.talk = false;
    explore.end = StoryExplore::End::BATTLE;
    explore.arrived = [&]{ return !other.answers.empty(); };
    result = explore_story(other, explore);
    return result ? UnitTestResult("arrived: " + text_of(result)) : UnitTestResult(true);
}


//
//  The plans
//

//  What a step skips to has to come after it, and what a search learns is kept
//  under an id of its own.
UnitTestResult check_plan_files(CancellableScope&){
    std::set<std::string> ids;
    std::string wrong;
    for (const auto& [name, text] : swsh_autostory_checkpoint_json()){
        const JsonValue json = parse_json(text);
        const JsonArray& events = json.to_object_throw().get_object_throw("checkpoint").get_array_throw("events");
        for (size_t c = 0; c < events.size(); c++){
            const JsonObject& event = events[c].to_object_throw();
            const std::string& action = event.get_string_throw("action");
            const JsonObject* args = event.get_object("args");
            if (args == nullptr){
                continue;
            }
            const bool skips = action.find("skip") != std::string::npos;
            if (skips || args->get_value("or_skip_to") != nullptr){
                const std::string& to = args->get_string_throw(skips ? "to" : "or_skip_to");
                bool found = false;
                for (size_t later = c + 1; later < events.size(); later++){
                    found = found || events[later].to_object_throw().get_string_throw("action") == to;
                }
                if (!found){
                    wrong += std::format("{}: {} has no {} after it\n", name, event.get_string_throw("id"), to);
                }
            }
            const JsonObject* explore = action == "explore" ? args : args->get_object("explore");
            if (explore != nullptr && !ids.insert(explore->get_string_throw("id")).second){
                wrong += std::format("{}: the id {} is there twice\n", name, explore->get_string_throw("id"));
            }
        }
    }
    return wrong.empty() ? UnitTestResult(true) : UnitTestResult(wrong);
}

UnitTestResult check_journey_args(CancellableScope&){
    const SwShStoryHooks hooks;
    Pokemon::StoryActions actions = swsh_story_actions(hooks);
    const std::string hints = R"("hints": [{"toward": 0, "ms": 100}])";
    const std::string scene = R"("explore": {"id": "a", "end": "scene", "talk": true, )" + hints + "}";
    const std::string door = R"("explore": {"id": "a", "end": "fade_black", )" + hints + "}";
    const std::string twice = R"("explore": {"id": "a", "end": "scene", "count": 2, )" + hints + "}";
    struct Case{ const char* action; std::string args; bool good; };
    std::string wrong;
    for (const Case& test : {
        Case{"go_on", R"({"toward": 0, "until": "battle", "limit_s": 600, "or_skip_to": "walk"})", true},
        Case{"go_on", R"({"toward": 180, "until": "scene"})", true},
        Case{"go_on", R"({"toward": 0, "until": "place", "places": ["Wyndon"]})", true},
        Case{"go_on", R"({"toward": 0, "until": "place"})", false},
        Case{"go_on", R"({"toward": 0, "until": "place", "places": []})", false},
        Case{"go_on", R"({"toward": 0, "until": "battle", "places": ["Wyndon"]})", false},
        Case{"go_on", R"({"toward": 360, "until": "battle"})", false},
        Case{"go_on", R"({"toward": 0, "until": "lunch"})", false},
        Case{"go_on", R"({"toward": 0, "until": "battle", "limit_s": 5})", false},
        Case{"explore_to_place", "{" + scene + R"(, "places": ["Wyndon"]})", true},
        Case{"explore_to_place", "{" + door + R"(, "places": ["Wyndon"], "from_wrong_door": [{"toward": 90, "ms": 100}]})", true},
        Case{"explore_to_place", "{" + scene + R"(, "places": ["Wyndon"], "from_wrong_door": [{"toward": 90, "ms": 100}]})", false},
        Case{"explore_to_place", "{" + door + R"(, "places": ["Wyndon"], "from_wrong_door": []})", false},
        Case{"explore_to_place", "{" + door + R"(, "places": ["Wyndon"], "searches": 1, "or_skip_to": "walk"})", true},
        Case{"explore_to_place", "{" + door + R"(, "places": ["Wyndon"], "searches": 0})", false},
        Case{"explore_to_place", "{" + scene + R"(, "places": []})", false},
        Case{"explore_to_place", "{" + twice + R"(, "places": ["Wyndon"]})", false},
        Case{"explore_to_place", R"({"places": ["Wyndon"]})", false},
        Case{"explore_to_place", "{" + scene + R"(, "or_skip_to": "walk"})", true},
        Case{"skip_if_in",       R"({"place": "Wyndon", "to": "walk"})", true},
        Case{"skip_unless_in",   R"({"place": "Wyndon", "to": "walk"})", true},
        Case{"skip_unless_in",   R"({"place": "Wyndon"})", false},
    }){
        bool good = true;
        try{
            actions.at(test.action)(parse_json(test.args).to_object_throw());
        }catch (const ParseException&){
            good = false;
        }
        if (good != test.good){
            wrong += std::format("{} with {}\n", test.action, test.args);
        }
    }
    return wrong.empty() ? UnitTestResult(true) : UnitTestResult(wrong);
}


}   //  namespace


void add_tests_AutoStoryJourney(UnitTestDatabase& database){
    database.add<Test>("straight on to a battle or a place", check_go_on);
    database.add<Test>("a search for a place", check_place_search);
    database.add<Test>("a search for a place in another language", check_place_search_in_french);
    database.add<Test>("steps that are skipped by the place", check_skips);
    database.add<Test>("a search talks and hears that it arrived", check_search_talks);
    database.add<Test>("skips and searches of the plans", check_plan_files);
    database.add<Test>("args of the journeys", check_journey_args);
}



}
}
}
