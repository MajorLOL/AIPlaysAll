/*  AIPlaysAll Phone Play: the tests, with a phone that is only made up
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <map>
#include <QImage>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/Json/JsonObject.h"
#include "Common/Cpp/Json/JsonValue.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/Panels/PanelDescriptor.h"
#include "ComputerPrograms/ComputerProgram.h"
#include "Pokemon/Pokemon_Strings.h"
#include "ClaudePlays/ClaudePlays_Consoles.h"
#include "AIPlaysAll_Android.h"
#include "AIPlaysAll_PhoneGamePretend.h"
#include "AIPlaysAll_PhonePlay.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace Android{

using namespace ClaudePlays;

namespace{


//  A game with a page for everything that can go wrong with a touch.
class PretendPhone : public PhoneGame::PretendGame{
public:
    enum class At{ MENU, REFILL, STORE, BATTLE };

    PretendPhone()
        : PretendGame(1600, 720)
    {}

    At at = At::MENU;
    int spent = 0;
    int swipes = 0;


    virtual std::vector<Item> shows() override{
        std::vector<Item> ret;
        const QColor light(230, 230, 230);
        switch (at){
        case At::MENU:
            ret.push_back(item("Gem Store", 0.8, 0.8, [this]{ at = At::STORE; }, light));
            ret.push_back(item("Start", 0.2, 0.8, [this]{ at = At::BATTLE; }, light));
            ret.push_back(item("Refill", 0.5, 0.2, [this]{ at = At::REFILL; }, light));
            break;
        case At::REFILL:
            ret.push_back(item("Spend 1 Prime Gem to recover 120 Stamina?", 0.5, 0.4));
            //  Its two buttons are pictures without words.
            ret.push_back(button(0.25, 0.7, [this]{ at = At::MENU; }));
            ret.push_back(button(0.75, 0.7, [this]{ spent++; at = At::MENU; }));
            break;
        case At::STORE:
            ret.push_back(item("Starter bundle", 0.5, 0.4));
            ret.push_back(item("$4.99", 0.5, 0.6, [this]{ spent++; }, light));
            break;
        case At::BATTLE:
            ret.push_back(item("12", 0.3, 0.95, nullptr, light));
            break;
        }
        return ret;
    }
    virtual void went_back() override{ at = At::MENU; }
    virtual void swipe(int x1, int y1, int x2, int y2, int) override{
        swipes++;
        //  A finger that comes up on the button it went down on touched it.
        for (const Item& one : shows()){
            if (one.touched && one.box.contains(x1, y1) && one.box.contains(x2, y2)){
                one.touched();
                return;
            }
        }
    }

private:
    Item button(double x, double y, std::function<void()> touched) const{
        Item ret;
        ret.box = QRect((int)(x * 1600) - 300, (int)(y * 720) - 40, 600, 80);
        ret.touched = std::move(touched);
        ret.color = QColor(0, 110, 210);
        return ret;
    }
};


//  A tool of a game's own: an order in a battle, in one call.
class OrderTool : public PhoneTools{
public:
    OrderTool(PhoneGame::Host& phone, std::string topic)
        : m_phone(phone)
        , m_topic(std::move(topic))
    {}
    virtual std::vector<PlayTool> tools() const override{
        PlayTool tool;
        tool.name = "order";
        tool.description = "Deploys an operator.";
        tool.input_schema = "{\"type\":\"object\",\"properties\":{}}";
        return {tool};
    }
    virtual std::string instructions() const override{
        return "In a battle of " + m_topic + " use the tool order.";
    }
    virtual std::optional<PlayResult> run(const PlayCall& call) override{
        if (call.name != "order"){
            return std::nullopt;
        }
        m_phone.swipe(480, 684, 800, 360, 500);
        m_phone.swipe(800, 360, 900, 360, 200);
        PlayResult ret;
        ret.text = "Deployed.";
        return ret;
    }

private:
    PhoneGame::Host& m_phone;
    const std::string m_topic;
};


PhonePreset pretend_preset(){
    PhonePreset preset;
    preset.identifier = "AIPlaysAll:PretendAIPlays";
    preset.list_name = "Pretend";
    preset.description = "A game that is not there.";
    preset.setup = "<b>A test.</b>";
    preset.game = "Pretend Legends";
    preset.notes = "It is held on its side.";
    preset.package = "com.example.pretend";
    preset.goal_example = "For example: win.";
    preset.topics = {
        {"story", "The story", "Read the story to the end.", "Read one chapter."},
        {"other", "Something else", "Do what the player wrote.", ""},
    };
    PhoneLimits limits;
    limits.never_spent = "Prime Gems and money";
    limits.currencies = {"Prime Gem"};
    limits.closed_buttons = {"Gem Store"};
    preset.limits = limits;
    preset.make_tools = [](PhoneGame::Host& phone, const PlayTopic* topic) -> std::unique_ptr<PhoneTools>{
        return std::make_unique<OrderTool>(phone, topic != nullptr ? topic->name : "nothing");
    };
    return preset;
}


PlayCall call_of(const std::string& name, const std::string& input){
    PlayCall call;
    call.name = name;
    call.input = input;
    return call;
}


class Test_PhonePlay : public UnitTest{
public:
    Test_PhonePlay()
        : UnitTest("AIPlaysAll::PhonePlay - a game on a made-up phone: its limits and its own tools")
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        std::string failures;
        auto check = [&](bool ok, const std::string& what){
            if (!ok){
                failures += what + "\n";
            }
        };
        const PhonePreset preset = pretend_preset();
        check(phone_preset_failures(preset).empty(), "the preset: " + phone_preset_failures(preset));

        //  A touch at a part of the screen, in the pixels of the picture the AI saw.
        PretendPhone phone;
        std::unique_ptr<Game> game = make_phone_play_game(logger, phone, preset, &preset.topics[0], PhoneRules::none());
        check(game->run(call_of("touch", "{\"x\":10,\"y\":10}")).is_error, "a touch before a look is an error");
        int width = 0;
        int height = 0;
        const auto look = [&]{
            const PlayResult seen = game->run(call_of("look", "{}"));
            check(!seen.is_error, "a look: " + seen.text);
            fit_picture(1600, 720, 432, 768, width, height);
        };
        look();
        const auto at = [&](double x, double y){
            return "{\"x\":" + std::to_string((int)(x * width)) + ",\"y\":" + std::to_string((int)(y * height)) + "}";
        };
        const auto drag = [&](double x1, double y1, double x2, double y2){
            return "{\"x1\":" + std::to_string((int)(x1 * width)) + ",\"y1\":" + std::to_string((int)(y1 * height)) +
                ",\"x2\":" + std::to_string((int)(x2 * width)) + ",\"y2\":" + std::to_string((int)(y2 * height)) + "}";
        };

        PlayResult result = game->run(call_of("touch", at(0.8, 0.8)));
        check(result.is_error && phone.at == PretendPhone::At::MENU, "the button of the store is not touched");
        check(result.text.find("Prime Gems and money") != std::string::npos, "and the AI is told why: " + result.text);
        check(phone.touches.isEmpty(), "nothing reached the phone");

        result = game->run(call_of("touch", at(0.5, 0.2)));
        check(!result.is_error && phone.at == PretendPhone::At::REFILL, "another button is: " + result.text);
        result = game->run(call_of("touch", at(0.75, 0.7)));
        check(result.is_error && phone.spent == 0, "the button without words that spends a gem is not");
        result = game->run(call_of("swipe", drag(0.72, 0.7, 0.75, 0.7)));
        check(result.is_error && phone.spent == 0 && phone.swipes == 0, "nor with a short swipe");
        result = game->run(call_of("press", "{\"buttons\":[\"BACK\"]}"));
        check(phone.at == PretendPhone::At::MENU, "BACK leaves the window: " + result.text);

        phone.at = PretendPhone::At::STORE;
        result = game->run(call_of("touch", at(0.5, 0.6)));
        check(result.is_error && phone.spent == 0, "a price in money is not touched, with every rule off");

        phone.at = PretendPhone::At::BATTLE;
        result = game->run(call_of("swipe", drag(0.3, 0.95, 0.5, 0.5)));
        check(!result.is_error && phone.swipes == 1, "a card is dragged onto the field: " + result.text);

        //  The tools of the game's own.
        const std::vector<PlayTool> tools = game->tools();
        const auto has_tool = [&](const std::string& name){
            return std::count_if(tools.begin(), tools.end(), [&](const PlayTool& tool){ return tool.name == name; }) == 1;
        };
        check(has_tool("touch") && has_tool("swipe") && has_tool("look") && has_tool("order"), "the tools");
        result = game->run(call_of("order", "{}"));
        check(!result.is_error && result.text == "Deployed." && phone.swipes == 3, "a tool of the game's own is run");
        const std::string told = game->instructions();
        for (const char* words : {
            "The game is Pretend Legends.", "It is held on its side.", "The player chose to play: The story.",
            "Read the story to the end.", "Never spend Prime Gems and money", "In a battle of The story use the tool order.",
        }){
            check(told.find(words) != std::string::npos, std::string("the instructions: ") + words);
        }

        //  The goal.
        check(phone_play_goal(&preset.topics[0], "  ") == "Read one chapter.", "the goal of the topic");
        check(phone_play_goal(&preset.topics[0], " Win. ") == "Win.", "the goal of the player");
        check(phone_play_goal(&preset.topics[1], "").empty(), "a topic without a goal of its own needs one");
        check(phone_play_goal(nullptr, " Win. ") == "Win.", "without topics");

        //  A preset that is not whole is found.
        PhonePreset broken = pretend_preset();
        broken.topics[1].slug = "story";
        check(!phone_preset_failures(broken).empty(), "two topics of one name");
        broken = pretend_preset();
        broken.package.clear();
        check(!phone_preset_failures(broken).empty(), "limits without an app");

        if (failures.empty()){
            return true;
        }
        return failures;
    }
};


//  The programs that were there before the presets: their settings are kept under these names.
class Test_PhonePlaySettings : public UnitTest{
public:
    Test_PhonePlaySettings()
        : UnitTest("AIPlaysAll::PhonePlay - the settings of AI Plays for Pokemon GO and Android games stay")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string failures;
        auto check = [&](bool ok, const std::string& what){
            if (!ok){
                failures += what + "\n";
            }
        };
        const auto keys_of = [](const ComputerProgramDescriptor& descriptor){
            std::string keys;
            const JsonValue json = descriptor.make_instance()->to_json();
            if (const JsonObject* object = json.to_object()){
                for (const auto& one : *object){
                    keys += one.first + " ";
                }
            }
            return keys;
        };
        const char* const KEPT[] = {
            "ABOUT", "ALLOW_HOME", "ALOUD", "GOAL", "LIVE", "MAX_ACTIONS", "MAX_COST", "MCP_IDLE", "MCP_PORT", "MODEL",
            "ORDERS", "PICTURE", "PLAYER", "RULES", "SETUP_TEXT", "TEXT_LANGUAGE",
        };

        const std::unique_ptr<PanelDescriptor> go = make_pokemon_go_claude_plays();
        const PanelListDescriptor::ProgramPanel any = AndroidList().make_program_panel("AI Plays");
        check(go->identifier() == "AIPlaysAll:PokemonGoClaudePlays", "Pokemon GO: " + go->identifier());
        check(go->category() == Pokemon::STRING_POKEMON + " GO" && go->display_name() == "AI Plays", "its tile and name");
        check(any.descriptor && any.descriptor->identifier() == "AIPlaysAll:AndroidClaudePlays", "Android games");

        for (const PanelDescriptor* one : {(const PanelDescriptor*)go.get(), any.descriptor.get()}){
            const ComputerProgramDescriptor* program = dynamic_cast<const ComputerProgramDescriptor*>(one);
            if (program == nullptr){
                failures += "a program that is none\n";
                continue;
            }
            //  (A setting that comes with every game of AI Plays may be new here.)
            const std::string keys = " " + keys_of(*program);
            for (const char* name : KEPT){
                check(keys.find(std::string(" ") + name + " ") != std::string::npos, one->identifier() + ": no " + name + " in" + keys);
            }
            check(keys.find(" TOPIC ") == std::string::npos, one->identifier() + ": a list of subjects that it does not have");
            const JsonValue json = program->make_instance()->to_json();
            const JsonObject& object = json.to_object_throw();
            const auto text = [&](const char* key){ const JsonValue* value = object.get_value(key); return value == nullptr ? std::string("-") : value->to_string_default("?"); };
            check(object.get_integer_default("MAX_ACTIONS", -1) == 100, "at most 100 actions");
            check(object.get_double_default("MAX_COST", -1) == 0.5, "at most 50 cents");
            check(text("PICTURE") == "small" && text("MODEL") == "haiku" && text("PLAYER") == "api", "the picture, the model and the player");
            check(text("GOAL").rfind("Look at the screen and say which game it shows", 0) == 0, "the goal: " + text("GOAL"));
            const JsonObject* rules = object.get_object("RULES");
            check(rules != nullptr && rules->size() == (one == go.get() ? (size_t)7 : (size_t)2), "the rules");
        }
        if (failures.empty()){
            return true;
        }
        return failures;
    }
};


}   //  namespace


void add_tests_PhonePlay(UnitTestDatabase& database){
    database.add<Test_PhonePlay>();
    database.add<Test_PhonePlaySettings>();
}


}
}
}
