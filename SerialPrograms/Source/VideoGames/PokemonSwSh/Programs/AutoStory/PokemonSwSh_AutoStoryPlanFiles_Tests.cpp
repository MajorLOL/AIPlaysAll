/*  PokemonSwSh AutoStory: tests: the files of the plans
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cstddef>
#include <format>
#include <set>
#include <string>
#include <utility>
#include <vector>
#include "Common/Cpp/Json/JsonArray.h"
#include "Common/Cpp/Json/JsonObject.h"
#include "Common/Cpp/Json/JsonValue.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "PokemonSwSh_AutoStoryLearnedWays.h"
#include "PokemonSwSh_AutoStoryPlan.h"
#include "PokemonSwSh_AutoStory_MadeUpGame.h"
#include "PokemonSwSh_AutoStory_Tests.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{

using namespace StoryTests;


namespace{


//  What the reader of one step cannot know.
UnitTestResult check_plan_files(CancellableScope&){
    std::set<std::string> searches;
    for (const auto& [name, text] : swsh_autostory_checkpoint_json()){
        const JsonValue file = parse_json(text);
        const JsonArray& steps = file.to_object_throw().get_object_throw("checkpoint").get_array_throw("events");
        bool noted = false;
        for (size_t c = 0; c < steps.size(); c++){
            const JsonObject& step = steps[c].to_object_throw();
            const std::string& action = step.get_string_throw("action");
            //  The goal that was noted is forgotten between two checkpoints.
            noted |= action == "note_goal";
            if (action == "expect_new_goal" && !noted){
                return name + ": expects a new goal, but noted no old one";
            }
            const JsonObject* args = step.get_object("args");
            if (args == nullptr){
                continue;
            }
            //  What a search learned is kept under its id.
            const JsonObject* search = action == "explore" ? args : args->get_object("explore");
            if (search != nullptr && !searches.insert(search->get_string_throw("id")).second){
                return std::format("{}: two searches are called {}", name, search->get_string_throw("id"));
            }
            //  To a later step. The taxi goes to a place.
            const std::string* to = action == "fly_taxi" ? nullptr : args->get_string("to");
            if (to != nullptr && std::none_of(steps.begin() + (std::ptrdiff_t)c + 1, steps.end(), [&](const JsonValue& later){
                return later.to_object_throw().get_string_throw("action") == *to;
            })){
                return std::format("{}: no {} comes after {}", name, *to, action);
            }
        }
    }
    return true;
}

//  A scene that can end in a battle, or not.
UnitTestResult check_skip_if_battled(CancellableScope& scope){
    for (const bool battle : {false, true}){
        MadeUpGame game(scope);
        const SwShStoryHooks hooks{.backend = &game};
        Pokemon::StoryActions actions = swsh_story_actions(hooks);
        Pokemon::RunState state;
        if (battle){
            game.start_battle(3);
        }else{
            game.start_text(3);
        }
        actions.at("mash_until_overworld")(JsonObject())(game, state);
        const StoryResult skips = actions.at("skip_if_battled")(parse_json(R"({"to": "talk"})").to_object_throw())(game, state);
        if (skips.has_value() != battle || (skips && skips->resume_at_action != "talk")){
            return std::format("after {}: {}", battle ? "a battle" : "a text", text_of(skips));
        }
    }
    return true;
}


//  A checkpoint of the story in a made-up game.
class PlayedCheckpoint{
public:
    PlayedCheckpoint(SwShStoryBackend& game, const std::string& id)
        : m_game(game)
        , m_hooks{.backend = &game}
    {
        for (Pokemon::StoryCheckpoint& checkpoint : load_swsh_story(m_hooks)){
            if (checkpoint.id == id){
                m_checkpoint = std::move(checkpoint);
            }
        }
    }
    //  All of it, up to the first failure.
    StoryResult play(){
        StoryResult result;
        for (size_t c = 0; c < m_checkpoint.steps.size() && !result; c++){
            result = m_checkpoint.steps[c].run(m_game, m_state);
        }
        return result;
    }
    //  Its first step, and then these ones.
    StoryResult play(const std::vector<std::string>& actions){
        StoryResult result = m_checkpoint.steps.at(0).run(m_game, m_state);
        for (const std::string& action : actions){
            result = std::find_if(m_checkpoint.steps.begin(), m_checkpoint.steps.end(), [&](const Pokemon::StoryStep& step){
                return step.action == action;
            })->run(m_game, m_state);
        }
        return result;
    }

private:
    SwShStoryBackend& m_game;
    const SwShStoryHooks m_hooks;
    Pokemon::StoryCheckpoint m_checkpoint;
    Pokemon::RunState m_state;
};

//  The last match may be lost, and then only the goal says that it was.
UnitTestResult check_lost_last_match(CancellableScope& scope){
    MadeUpGame game(scope);
    game.loses = true;
    game.goal = "a";
    game.place = "Wyndon Stadium";
    PlayedCheckpoint leon(game, "16.05");
    for (size_t lost = 1; lost <= 3; lost++){
        game.x = 0;
        game.y = 0;
        game.triggers = {{-1000, 3000, 1000, 3100, Showing::BATTLE, 1, 4}};
        const StoryResult result = leon.play();
        if (code_of(result) != "same_goal" || result->learned || game.battles_lost["16.05"] != lost ||
            game.battle_plan.dynamax_at_once != (lost == 2)
        ){
            return std::format(
                "match {}: {}, {} counted, Dynamax at once {}",
                lost, text_of(result), game.battles_lost["16.05"], game.battle_plan.dynamax_at_once
            );
        }
    }
    return true;
}

//  Something at the end of the Gym mission that does not end. Only when it was a battle
//  the next try fights in another way.
UnitTestResult check_endless_scenes(CancellableScope& scope){
    for (const Showing what : {Showing::TEXT, Showing::BATTLE}){
        constexpr size_t ENDLESS = 1000000;
        const bool battle = what == Showing::BATTLE;
        MadeUpGame game(scope);
        game.triggers = {{-1000, 500, 1000, 600, what, ENDLESS, ENDLESS}};
        const StoryResult result = PlayedCheckpoint(game, "07.13").play({"mash_until_overworld"});
        const size_t lost = game.battles_lost["07.13"];
        if (code_of(result) != "mash_timeout" || lost != (battle ? 1u : 0u)){
            return std::format("an endless {}: {}, {} counted", battle ? "battle" : "text", text_of(result), lost);
        }
    }
    return true;
}

//  Each step that looks with X whether the player can walk stands for a search that
//  ends at a door, as long as there are some.
class DoorGame : public MadeUpGame{
public:
    using MadeUpGame::MadeUpGame;

    std::vector<std::string> doors;
    //  A battle comes after them.
    bool battle = false;

    virtual void press(Button button, Milliseconds hold, Milliseconds release) override{
        if (button == BUTTON_X && !doors.empty()){
            last_door = {.id = doors.front(), .hints = "h"};
            StoryLearnedWay learned;
            learned.hints = "h";
            learned.way = {StoryWayLeg{.degrees = 0, .ms = 1000, .to = {.y = 1000}}};
            save_learned_ways(write_learned_way(load_learned_ways(), last_door.id, learned));
            doors.erase(doors.begin());
        }
        MadeUpGame::press(button, hold, release);
    }

protected:
    virtual void pass(Milliseconds duration) override{
        MadeUpGame::pass(duration);
        if (showing == Showing::WORLD && doors.empty() && std::exchange(battle, false)){
            start_battle(2);
        }
    }
};

//  Which doors get the blame when a step after them fails.
UnitTestResult check_blamed_doors(CancellableScope& scope){
    const char* const SCENE = "mash_until_overworld";
    struct Case{
        const char* name;
        const char* checkpoint;
        const char* place;
        std::vector<std::string> doors;
        std::vector<std::string> steps;
        const char* result;
        bool blamed;
        bool battle = false;
    };
    for (const Case& test : {
        Case{"nobody to talk to", "11.06", "", {"a"}, {SCENE, "expect_place", "heal_at_center"}, "no_nurse", true},
        Case{"nobody to talk to in the right place", "11.06", "Spikemuth", {"a"}, {SCENE, "expect_place", "heal_at_center"}, "no_nurse", false},
        Case{"another place", "11.06", "Outer Spikemuth", {"a"}, {SCENE, "expect_place"}, "wrong_place", true},
        Case{"the same goal", "10.07", "", {"a"}, {SCENE, "expect_new_goal"}, "same_goal", true},
        Case{"the same goal after a way out", "10.07", "", {"a", "b"}, {SCENE, SCENE, "expect_new_goal"}, "same_goal", false},
        Case{"the same goal after a battle", "10.07", "", {"a"}, {SCENE, "expect_new_goal"}, "same_goal", false, true},
        Case{"no door", "10.07", "", {}, {SCENE, "expect_new_goal"}, "same_goal", false},
    }){
        DoorGame game(scope);
        game.goal = "a";
        game.place = test.place;
        game.doors = test.doors;
        game.battle = test.battle;
        const StoryResult result = PlayedCheckpoint(game, test.checkpoint).play(test.steps);
        const bool kept = game.load_learned_ways().find("\"wrong_doors\": []") == std::string::npos && !test.doors.empty();
        if (code_of(result) != test.result || result->learned != test.blamed || kept != test.blamed){
            return std::format("{}: {}, learned {}, kept {}", test.name, text_of(result), result->learned, kept);
        }
    }
    return true;
}


}   //  namespace


void add_tests_AutoStoryPlanFiles(UnitTestDatabase& database){
    database.add<Test>("files of the plans", check_plan_files);
    database.add<Test>("a battle at the end of a scene", check_skip_if_battled);
    database.add<Test>("a last match that is lost", check_lost_last_match);
    database.add<Test>("scenes that do not end", check_endless_scenes);
    database.add<Test>("doors that get the blame", check_blamed_doors);
}



}
}
}
