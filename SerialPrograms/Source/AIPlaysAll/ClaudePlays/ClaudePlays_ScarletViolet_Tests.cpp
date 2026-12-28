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
#include <chrono>
#include <cmath>
#include <functional>
#include <string>
#include <utility>
#include <vector>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "Pokemon/Resources/Pokemon_PokeballNames.h"
#include "ClaudePlays_AnyGame.h"
#include "ClaudePlays_GameRules.h"
#include "ClaudePlays_ScarletViolet.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace ClaudePlays{


namespace{

using std::chrono::milliseconds;


//  A console with one line of text on it, that goes on to the next one with
//  each press of A.
class TextConsole : public PlayConsole{
public:
    std::vector<std::string> texts;
    GameRules rules;
    bool can_run = false;

    //  What reached the game.
    std::vector<std::string> pressed;
    size_t mashes = 0;
    //  The time that each routine was given.
    std::vector<milliseconds> routines;

    virtual const PadLayout& layout() const override{ return pro_controller_layout(); }
    virtual void hold(const PadInput& input, milliseconds) override{
        for (const std::string& button : input.buttons){
            pressed.push_back(button);
            if (button == "A"){
                m_at++;
            }
        }
    }
    virtual void mash(const std::string&, milliseconds) override{ mashes++; }
    virtual void wait(milliseconds) override{}
    virtual bool screen(const std::function<void(const ImageViewRGB32&)>& use) override{
        ImageRGB32 picture(320, 180);
        picture.fill(0xff808080u + (uint32_t)(m_at % 16) * 0x00080808u);
        use(picture);
        return true;
    }
    virtual std::string read_text(const ImageViewRGB32&) override{ return text(); }

    virtual bool checks_button(const std::string& button) const override{
        return rules.any() && rules_check_button(button);
    }
    virtual std::string why_not(const std::string&) override{
        return game_rule_refusal(GameId::SCARLET_VIOLET, rules, text());
    }
    virtual PlayResult run_routine(
        milliseconds limit, const std::function<PlayResult(RoutineTools&)>& routine
    ) override{
        if (!can_run){
            return PlayConsole::run_routine(limit, routine);
        }
        routines.push_back(limit);
        PlayResult result;
        result.text = "It ran.";
        return result;
    }

    size_t count(const std::string& button) const{
        return (size_t)std::count(pressed.begin(), pressed.end(), button);
    }

private:
    std::string text() const{
        return m_at < texts.size() ? texts[m_at] : std::string();
    }
    size_t m_at = 0;
};

PlayResult call_tool(PlayConsole& console, const std::string& name, const std::string& input){
    GameFacts facts;
    AnyGame game(console, facts, AnyGameOptions(), make_scarlet_violet_expert());
    PlayCall call;
    call.name = name;
    call.input = input;
    return game.run(call);
}


class Test_RefusedPresses : public UnitTest{
public:
    Test_RefusedPresses()
        : UnitTest("AIPlaysAll::ClaudePlays GameRules - a press that is not allowed is not made")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        const GameRules all = GameRules::all(GameId::SCARLET_VIOLET);
        const std::string talk = "Hello there!";
        const std::string trade = "Would you like to trade with me?\nYes\nNo";
        {
            //  In the middle of a row: what came before it was pressed, what
            //  comes after it is not.
            TextConsole console;
            console.rules = all;
            console.texts = {talk, trade, talk};
            const PlayResult result = call_tool(console, "press", R"({"buttons":["A","A","A"]})");
            if (!result.is_error || console.count("A") != 1 ||
                result.text.find("Not pressed: A, because trades") != 0 ||
                result.text.find("Pressed before it: A.") == std::string::npos
            ){
                return "three presses: " + result.text;
            }
            const PlayResult back = call_tool(console, "press", R"({"buttons":["DOWN","B"]})");
            if (back.is_error || console.count("B") != 1 || console.count("DOWN") != 1){
                return "the way out: " + back.text;
            }
        }
        {
            TextConsole console;
            console.rules = all;
            console.texts = {trade};
            const PlayResult result = call_tool(console, "hold", R"({"buttons":["A"],"ms":500})");
            if (!result.is_error || !console.pressed.empty() || result.text.find("Nothing was pressed.") == std::string::npos){
                return "a hold: " + result.text;
            }
        }
        {
            //  Again and again: only as far as the question.
            TextConsole console;
            console.rules = all;
            console.texts = {talk, talk, talk, trade, talk};
            const PlayResult result = call_tool(console, "mash", R"({"button":"A","seconds":5})");
            if (!result.is_error || console.count("A") != 3 || console.mashes != 0 ||
                result.text.find("Pressed A 3 times before that.") == std::string::npos
            ){
                return "a mash: " + result.text;
            }
            const PlayResult back = call_tool(console, "mash", R"({"button":"B","seconds":2})");
            if (back.is_error || console.mashes != 1){
                return "a mash of B: " + back.text;
            }
        }
        {
            //  Without rules nothing is asked, and nothing refused.
            TextConsole console;
            console.texts = {trade, trade};
            const PlayResult press = call_tool(console, "press", R"({"buttons":["A","A"]})");
            const PlayResult mash = call_tool(console, "mash", R"({"button":"A","seconds":2})");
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
        if (numbered({"One.", "Two."}) != "\n1. One.\n2. Two."){
            return "the list of texts";
        }
        const std::vector<std::string>& known = Pokemon::POKEBALL_SLUGS();
        for (const std::string& ball : balls()){
            if (ball == "master-ball" || std::find(known.begin(), known.end(), ball) == known.end()){
                return "the ball " + ball;
            }
        }

        struct Case{
            const char* tool;
            const char* input;
            bool runs;
        };
        const Case cases[] = {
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
        for (const Case& item : cases){
            const std::string what = std::string(item.tool) + " " + item.input;
            TextConsole console;
            console.can_run = true;
            const PlayResult result = call_tool(console, item.tool, item.input);
            if (item.runs != (console.routines.size() == 1) || item.runs == result.is_error){
                return what + ": " + result.text;
            }
            if (!item.runs && result.text.find("Nothing was done.") == std::string::npos){
                return what + " does not say that nothing was done: " + result.text;
            }
            if (item.runs && (console.routines[0] < std::chrono::minutes(1) || console.routines[0] > std::chrono::minutes(20))){
                return what + ": the time it gets";
            }
            //  A console that cannot run them says so.
            TextConsole other;
            const PlayResult none = call_tool(other, item.tool, item.input);
            if (!none.is_error || none.text.find("Nothing was done.") == std::string::npos){
                return what + " on another console: " + none.text;
            }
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
