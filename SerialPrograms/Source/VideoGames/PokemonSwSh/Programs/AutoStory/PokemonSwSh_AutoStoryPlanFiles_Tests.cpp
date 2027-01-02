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
#include "Common/Cpp/Json/JsonArray.h"
#include "Common/Cpp/Json/JsonObject.h"
#include "Common/Cpp/Json/JsonValue.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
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


}   //  namespace


void add_tests_AutoStoryPlanFiles(UnitTestDatabase& database){
    database.add<Test>("files of the plans", check_plan_files);
    database.add<Test>("a battle at the end of a scene", check_skip_if_battled);
}



}
}
}
