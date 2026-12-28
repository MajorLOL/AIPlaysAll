/*  AIPlaysAll AI Plays: tests of the tools for Scarlet and Violet, and of the
 *  presses that a game's rules refuse
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Without the game: what the tools take and refuse, and what happens to a
 *  press when the screen says something that is not allowed. (The routines
 *  themselves need the game.)
 *
 */

#include <algorithm>
#include <cmath>
#include <iterator>
#include <string>
#include <vector>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "Pokemon/Resources/Pokemon_PokeballNames.h"
#include "ClaudePlays_GameRules.h"
#include "ClaudePlays_ScarletViolet.h"
#include "ClaudePlays_ToolTests.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace ClaudePlays{


namespace{

const GameId SV = GameId::SCARLET_VIOLET;


class Test_RefusedPresses : public UnitTest{
public:
    Test_RefusedPresses()
        : UnitTest("AIPlaysAll::ClaudePlays GameRules - a press that is not allowed is not made")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        const GameRules all = GameRules::all(SV);
        const std::string talk = "Hello there!";
        const std::string trade = "Would you like to trade with me?\nYes\nNo";
        {
            //  In the middle of a row: what came before it was pressed, what
            //  comes after it is not.
            TextConsole console(SV);
            console.rules = all;
            console.texts = {talk, trade, talk};
            const PlayResult result = call_tool(console, SV, "press", R"({"buttons":["A","A","A"]})");
            if (!result.is_error || console.count("A") != 1 ||
                result.text.find("Not pressed: A, because trades") != 0 ||
                result.text.find("Pressed before it: A.") == std::string::npos
            ){
                return "three presses: " + result.text;
            }
            const PlayResult back = call_tool(console, SV, "press", R"({"buttons":["DOWN","B"]})");
            if (back.is_error || console.count("B") != 1 || console.count("DOWN") != 1){
                return "the way out: " + back.text;
            }
        }
        {
            TextConsole console(SV);
            console.rules = all;
            console.texts = {trade};
            const PlayResult result = call_tool(console, SV, "hold", R"({"buttons":["A"],"ms":500})");
            if (!result.is_error || !console.pressed.empty() || result.text.find("Nothing was pressed.") == std::string::npos){
                return "a hold: " + result.text;
            }
        }
        {
            //  Again and again: only as far as the question.
            TextConsole console(SV);
            console.rules = all;
            console.texts = {talk, talk, talk, trade, talk};
            const PlayResult result = call_tool(console, SV, "mash", R"({"button":"A","seconds":5})");
            if (!result.is_error || console.count("A") != 3 || console.mashes != 0 ||
                result.text.find("Pressed A 3 times before that.") == std::string::npos
            ){
                return "a mash: " + result.text;
            }
            const PlayResult back = call_tool(console, SV, "mash", R"({"button":"B","seconds":2})");
            if (back.is_error || console.mashes != 1){
                return "a mash of B: " + back.text;
            }
        }
        {
            //  Without rules nothing is asked, and nothing refused.
            TextConsole console(SV);
            console.texts = {trade, trade};
            const PlayResult press = call_tool(console, SV, "press", R"({"buttons":["A","A"]})");
            const PlayResult mash = call_tool(console, SV, "mash", R"({"button":"A","seconds":2})");
            if (press.is_error || mash.is_error || console.count("A") != 2 || console.mashes != 1){
                return "without rules";
            }
        }
        return true;
    }
};


class Test_ScarletVioletTools : public UnitTest{
public:
    Test_ScarletVioletTools()
        : UnitTest("AIPlaysAll::ClaudePlays Scarlet and Violet - what the tools take")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        using namespace ScarletViolet;
        //  Looking east, the north is on the left; looking south, it is below.
        const double PI_ = std::acos(-1.0);
        if (direction_index("north") != 0 || direction_index("east") != 2 || direction_index("north-west") != 7 ||
            direction_index("up") != -1 || direction_index("") != -1
        ){
            return "the directions";
        }
        if (std::fabs(north_on_minimap(0)) > 1e-9 || std::fabs(north_on_minimap(90) - 1.5 * PI_) > 1e-9 ||
            std::fabs(north_on_minimap(180) - PI_) > 1e-9
        ){
            return "the north on the minimap";
        }
        if (std::fabs(turned_away(0.05, 2 * PI_ - 0.05) - 0.1) > 1e-9 || std::fabs(turned_away(PI_, 0) - PI_) > 1e-9 ||
            turned_away(1.5 * PI_, 1.5 * PI_) > 1e-9
        ){
            return "how far two directions are apart";
        }
        const std::vector<std::string>& known = Pokemon::POKEBALL_SLUGS();
        for (const std::string& ball : balls()){
            if (ball == "master-ball" || std::find(known.begin(), known.end(), ball) == known.end()){
                return "the ball " + ball;
            }
        }

        const ToolCase cases[] = {
            {"fight", R"({"moves":[1],"trainer":true})", true},
            {"fight", R"({"moves":[4,2,1],"trainer":false,"terastallize":true,"send_next":false})", true},
            {"fight", R"({"moves":[5],"trainer":false})", false},
            {"fight", R"({"moves":[0],"trainer":false})", false},
            {"fight", R"({"moves":[],"trainer":false})", false},
            {"fight", R"({"trainer":false})", false},
            {"run_away", "{}", true},
            {"catch_pokemon", R"({"ball":"quick-ball","max_balls":3})", true},
            {"catch_pokemon", R"({"ball":"master-ball"})", false},
            {"catch_pokemon", R"({"ball":"Master Ball"})", false},
            {"catch_pokemon", "{}", false},
            {"next_text", "{}", true},
            {"close_menus", "{}", true},
            {"fly_to_pokemon_center", "{}", true},
            {"heal_with_items", R"({"slot":9})", true},
            {"ride", R"({"on":false})", true},
            {"walk", R"({"direction":"north-east","seconds":20})", true},
            {"walk", R"({"direction":"ahead"})", true},
            {"walk", R"({"direction":"left"})", false},
            {"go_to_marker", R"({"seconds":100000})", true},
        };
        const std::string failure = tool_cases_failure(SV, std::vector<ToolCase>(std::begin(cases), std::end(cases)));
        if (!failure.empty()){
            return failure;
        }
        return true;
    }
};


}   //  namespace


void add_tests_ScarletViolet(UnitTestDatabase& database){
    database.add<Test_RefusedPresses>();
    database.add<Test_ScarletVioletTools>();
}


}
}
}
