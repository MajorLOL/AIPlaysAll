/*  AIPlaysAll AI Plays: tests of the tools for Legends: Z-A
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Without the game: what the tools take and refuse, on which stored pictures A
 *  is harmless, and the tools themselves in the made-up city of the program
 *  "Follow the Story" (PokemonLZA_PilotCity.h) and on a made-up stage. Not
 *  tested here: the presses in a real battle, the throw of a ball and the
 *  flights, which need the game.
 *
 */

#include <algorithm>
#include <iterator>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "Pokemon/AutoStory/Testing/Pokemon_StoryFakeBackend.h"
#include "Pokemon/Resources/Pokemon_PokeballNames.h"
#include "Tests/ImageUnitTest.h"
#include "VideoGames/PokemonLZA/Inference/PokemonLZA_DialogChoiceBox.h"
#include "VideoGames/PokemonLZA/Programs/Pilot/PokemonLZA_PilotCity.h"
#include "ClaudePlays_GameRules.h"
#include "ClaudePlays_LegendsZA.h"
#include "ClaudePlays_ToolTests.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace ClaudePlays{


namespace{

using namespace NintendoSwitch;
using namespace NintendoSwitch::PokemonLZA;
using namespace LegendsZA;
using namespace std::chrono_literals;

const GameId ZA = GameId::LEGENDS_ZA;


bool holds(const std::string& text, const std::string& part){
    return text.find(part) != std::string::npos;
}
//  Empty: the answer is what it should be.
std::string wrong(const std::string& what, const PlayResult& result, bool is_error, const std::string& part){
    if (result.is_error == is_error && holds(result.text, part)){
        return "";
    }
    return what + (result.is_error ? ": refused: " : ": ") + result.text;
}


//
//  What the tools take, and the small parts.
//

class Test_LegendsZATools : public UnitTest{
public:
    Test_LegendsZATools()
        : UnitTest("AIPlaysAll::ClaudePlays Legends Z-A - what the tools take")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        const ToolCase cases[] = {
            {"fight", "{}", true},
            {"fight", R"({"moves":["top","bottom"],"plus":true,"mega":false})", true},
            {"fight", R"({"moves":["Left"]})", true},
            {"fight", R"({"moves":[]})", true},
            {"fight", R"({"moves":["middle"]})", false},
            {"fight", R"({"moves":[1]})", false},
            {"fight", R"({"moves":"top"})", false},
            {"catch_pokemon", "{}", true},
            {"catch_pokemon", R"({"ball":"ultra-ball","max_balls":500,"weaken":false})", true},
            {"catch_pokemon", R"({"ball":"master-ball"})", false},
            {"catch_pokemon", R"({"ball":"Master Ball"})", false},
            {"catch_pokemon", R"({"moves":["up"]})", false},
            {"next_text", R"({"max_texts":3})", true},
            {"close_menus", "{}", true},
            {"go_to_mission", R"({"minutes":100000})", true},
            {"find_battle", "{}", true},
            {"fast_travel", R"({"place":"wild-zone-3"})", true},
            {"fast_travel", R"({"place":"battle-zone-1"})", true},
            {"fast_travel", R"({"place":"hyperspace-entry-point"})", false},
            {"fast_travel", "{}", false},
            {"heal_at_pokemon_center", "{}", true},
            {"heal_at_pokemon_center", R"({"center":"rouge-pokemon-center"})", true},
            {"heal_at_pokemon_center", R"({"fly":false})", true},
            {"heal_at_pokemon_center", R"({"center":"hotel-z"})", false},
            {"rest_on_bench", "{}", true},
        };
        const std::string failure = tool_cases_failure(ZA, std::vector<ToolCase>(std::begin(cases), std::end(cases)));
        if (!failure.empty()){
            return failure;
        }

        const std::unique_ptr<GameExpert> expert = make_legends_za_expert();
        const std::string told = expert->instructions();
        if (told.size() > 6000){
            return "the instructions are too long: " + std::to_string(told.size());
        }
        for (const char c : told){
            if (c != '\n' && (c < ' ' || c > '~')){
                return "a letter in the instructions that is not plain ASCII";
            }
        }
        for (const PlayTool& tool : expert->tools()){
            if (!holds(told, tool.name)){
                return "the instructions do not name " + tool.name;
            }
        }

        const std::vector<std::string>& known = Pokemon::POKEBALL_SLUGS();
        for (const std::string& ball : balls()){
            if (ball == "master-ball" || std::find(known.begin(), known.end(), ball) == known.end()){
                return "the ball " + ball;
            }
        }
        return true;
    }
};


class Test_LegendsZAMoves : public UnitTest{
public:
    Test_LegendsZAMoves()
        : UnitTest("AIPlaysAll::ClaudePlays Legends Z-A - which move is used")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        if (move_index("top") != 0 || move_index("bottom") != 3 || move_index("up") != -1 || move_index("") != -1){
            return "the places of the moves";
        }
        using Symbol = MoveEffectivenessSymbol;
        const Symbol NONE = Symbol::None;
        const Symbol PLAIN = Symbol::Normal;
        const Symbol WEAK = Symbol::NotVeryEffective;
        const Symbol STRONG = Symbol::SuperEffective;
        struct Case{
            const char* name;
            MoveSymbols symbols;
            std::vector<int> allowed;
            int last;
            int expected;
        };
        const std::vector<Case> cases{
            {"the best of all", {WEAK, PLAIN, STRONG, PLAIN}, {}, -1, 2},
            {"the best of all, again", {WEAK, PLAIN, STRONG, PLAIN}, {}, 2, 2},
            {"in turn", {PLAIN, PLAIN, WEAK, PLAIN}, {}, -1, 0},
            {"in turn, the next", {PLAIN, PLAIN, WEAK, PLAIN}, {}, 0, 1},
            {"in turn, over a weak one", {PLAIN, PLAIN, WEAK, PLAIN}, {}, 1, 3},
            {"in turn, round", {PLAIN, PLAIN, WEAK, PLAIN}, {}, 3, 0},
            {"only the ones allowed", {STRONG, PLAIN, WEAK, NONE}, {1, 2}, 0, 1},
            {"one without a symbol, by name", {STRONG, NONE, NONE, NONE}, {3}, -1, 3},
            {"two without a symbol, in turn", {STRONG, NONE, NONE, NONE}, {1, 3}, 1, 3},
            {"nothing to use", {NONE, NONE, NONE, NONE}, {}, 1, -1},
        };
        for (const Case& item : cases){
            const int got = pick_move(item.symbols, item.allowed, item.last);
            if (got != item.expected){
                return std::string(item.name) + ": " + std::to_string(got);
            }
        }
        return true;
    }
};


class Test_LegendsZABallNames : public UnitTest{
public:
    Test_LegendsZABallNames()
        : UnitTest("AIPlaysAll::ClaudePlays Legends Z-A - the ball in the hand")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        struct Case{
            const char* text;
            Language language;
            const char* ball;
        };
        const Case cases[] = {
            {"Pok\xC3\xA9 Ball\n23", Language::English, "poke-ball"},
            {"Lv. 21\nChikorita\n53/60\nUltra Ball\nx 7\nThrow", Language::English, "ultra-ball"},
            {"Lv. 21\nChikorita\nMaster Ball\n1", Language::English, "master-ball"},
            {"MASTER BALL", Language::English, "master-ball"},
            {"Mastor Ball", Language::English, "master-ball"},
            {"Master Ball", Language::French, "master-ball"},
            {"Meisterball", Language::German, "master-ball"},
            {"Hyperball 4", Language::German, "ultra-ball"},
            {"Hyper Ball", Language::French, "ultra-ball"},
            {"Lv. 21\nChikorita\n53/60", Language::English, ""},
            //  With the Master Ball in the hand, and its name not read.
            {
                "WILD ZONE 10\nRecommended Level Lv. 29 or above\nExplore both rooftops and waterways here.\n"
                "Pok\xC3\xA9mon may leap from the water!\nx7",
                Language::English, ""
            },
            {"Pok\xC3\xA9mon", Language::English, ""},
            {"Pok\xC3\xA9mon Center", Language::English, ""},
            {"Chikorita used Shadow Ball!", Language::English, ""},
            {"You got 3 Ultra Balls from the stall!", Language::English, ""},
            {"Net Ball \xC3\x97 12", Language::English, "net-ball"},
            {"Nest Ball x12", Language::English, "nest-ball"},
            {"U1tra Ball", Language::English, "ultra-ball"},
            {"Great Ball\nUltra Ball", Language::English, ""},
            {"", Language::English, ""},
        };
        for (const Case& item : cases){
            const std::string got = ball_in_text(item.text, item.language);
            if (got != item.ball){
                return std::string("\"") + item.text + "\" is read as \"" + got + "\"";
            }
        }
        return true;
    }
};


//
//  Where A is harmless.
//

class Test_LegendsZAAsksNothing : public ImageUnitTest{
public:
    Test_LegendsZAAsksNothing(const std::string& path, bool nothing)
        : ImageUnitTest(
            std::string("AIPlaysAll::ClaudePlays Legends Z-A asks nothing - ") + (nothing ? "" : "not on ") + path,
            {"PokemonLZA/" + path}
        )
        , m_nothing(nothing)
    {}

private:
    virtual UnitTestResult run_on_images(Logger&, CancellableScope&, const std::vector<ImageRGB32>& images) const override{
        if (asks_nothing(images[0]) == m_nothing){
            return true;
        }
        return std::string(m_nothing ? "A is harmless here, but that is not seen." : "A can say yes to something here.");
    }

    const bool m_nothing;
};

const char* const HARMLESS_PICTURES[] = {
    //  Walking, with and without a prompt, a wild Pokemon that attacks, battles.
    "AutoStoryStarts/Spanish_0303_start.png",
    "PartyBarDetector/party5_b.png",
    "OverworldPartySelectionDetector/mac_zone_10_0_5.png",
    "ButtonDetector/mac_fossil_1_ButtonA_True.png",
    "AlertEyeDetector/zone_20_gallade_simipour_alert_True.png",
    "AutoStoryScreenEvents/de_0302b_battle_frame1_no_hint.png",
    "AutoStoryScreenEvents/it_0302b_battle_no_lock_on.png",
    "AutoStoryScreenEvents/it_0308b_zone_pillar_wild_battle.png",
    //  Somebody speaks, or a card that only A turns.
    "AutoStoryScreenEvents/it_0309_lab_gate_ryon_dialog.png",
    "FlatWhiteDialogDetector/mac_restaurant_True.png",
    "BlueDialogDetector/mac_receive_tyrunt_True.png",
    "TransparentBattleDialogDetector/mac_jacinthe_True.png",
    "AutoStoryScreenEvents/it_menu_save_tutorial_card.png",
};
const char* const ASKING_PICTURES[] = {
    //  Questions.
    "AutoStoryDialogChoices/elevator_3rows_row0.png",
    "AutoStoryDialogChoices/fr_0102_villy_2rows_row0.png",
    "SelectionArrowDetector/french_1_Fossil_True.png",
    "AutoStoryConfirmChoices/English_0.png",
    "BlueDialogDetector/mac_canFastTravel_False.png",
    //  Menus, saving, gifts, the boxes, the map, the name of a new player.
    "MainMenuDetector/mac_main_menu_True.png",
    "MysteryGift/save-dialog-last-saved-1816.png",
    "MysteryGift/save-dialog-zh-hans-1223.png",
    "MysteryGift/gift-list-cursor-on-1.png",
    "MysteryGift/gift-list-ja-stop-receiving.png",
    "MysteryGift/menu-six-rows-cursor-on-6.png",
    "BoxCellInfoDetector/mac_box_1_0_Regular_H014.jpg",
    "BoxCellInfoDetector/held/mac_box_1_5_RegularHeld_H050.jpg",
    "DonutBerriesReader/20260102_01_eng_6.jpg",
    "FlavorPowerScreenDetector/gin_01_eng.jpg",
    "WeatherDetector/clear_overview_True.png",
    "AutoStoryNewGame/2026-11-15/en_kb.png",
    "AutoStoryNewGame/2026-11-15/home_plza.png",
};

//  No stored picture has answers next to something that is harmless without
//  them, so here the answers of the elevator are laid on two such pictures.
class Test_LegendsZAAnswersOnTop : public ImageUnitTest{
public:
    Test_LegendsZAAnswersOnTop()
        : ImageUnitTest(
            "AIPlaysAll::ClaudePlays Legends Z-A asks nothing - not with answers on top",
            {
                "PokemonLZA/AutoStoryDialogChoices/elevator_3rows_row0.png",
                "PokemonLZA/AutoStoryScreenEvents/it_0309_lab_gate_ryon_dialog.png",
                "PokemonLZA/PartyBarDetector/party5_b.png",
            }
        )
    {}

private:
    virtual UnitTestResult run_on_images(Logger&, CancellableScope&, const std::vector<ImageRGB32>& images) const override{
        const ImageRGB32& answers = images[0];
        for (size_t c = 1; c < images.size(); c++){
            if (!asks_nothing(images[c])){
                return "Without the answers, A is harmless on picture " + std::to_string(c) + ".";
            }
            ImageRGB32 both = images[c].copy();
            if (both.width() != answers.width() || both.height() != answers.height()){
                return std::string("The pictures have different sizes.");
            }
            const ImageFloatBox& box = dialog_choice_box();
            const size_t left = (size_t)(box.x * (double)both.width());
            const size_t right = (size_t)((box.x + box.width) * (double)both.width());
            const size_t top = (size_t)(box.y * (double)both.height());
            const size_t bottom = (size_t)((box.y + box.height) * (double)both.height());
            for (size_t y = top; y < bottom; y++){
                for (size_t x = left; x < right; x++){
                    both.pixel(x, y) = answers.pixel(x, y);
                }
            }
            if (asks_nothing(both)){
                return "The answers on picture " + std::to_string(c) + " are not seen.";
            }
        }
        return true;
    }
};


//
//  The tools in the made-up city.
//

//  How often one of "buttons" (A, B) was pressed.
size_t presses_of(const std::vector<std::string>& inputs, const std::vector<std::string>& buttons){
    size_t count = 0;
    for (const std::string& input : inputs){
        for (const std::string& button : buttons){
            count += input == "press " + button;
        }
    }
    return count;
}

Hands city_hands(PilotCityGame& game){
    return Hands{
        .game = game,
        .minimap = [&game](const ScreenObservation&){ return game.minimap(); },
        .marker = [&game](const ScreenObservation&){ return game.marker(); },
        .attack = [&game](const FightPlan&){ return game.attack(); },
        .throw_ball = [](const std::string&){ return BallThrow::NOT_READ; },
        .lead_hp = [](const ScreenObservation&) -> std::optional<double>{ return 0.6; },
        .team = nullptr,
        .speech = [&game]{ return "Text " + std::to_string(presses_of(game.inputs(), {"A", "B"})); },
        .question = []{ return std::string("Is that so? Yes No Never"); },
        .messages = nullptr,
        .why_not = [](const std::string&){ return std::string(); },
    };
}

using Scene = PilotScene;

class Test_LegendsZACity : public UnitTest{
public:
    Test_LegendsZACity()
        : UnitTest("AIPlaysAll::ClaudePlays Legends Z-A - to the missions of a made-up city")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope& scope) const override{
        for (uint32_t seed = 1; seed <= 4; seed++){
            const std::string at = "city " + std::to_string(seed) + ", ";
            //  A talk with a question at the end, then somebody in a house, then
            //  the game no longer guides.
            PilotCityGame game({
                .seed = seed,
                .clutter = 0.2,
                .missions = 3,
                .scenes = {
                    {{Scene::TEXT, 3}, {Scene::MENU, 3, 2}},
                    {{Scene::FADE, 12}, {Scene::ROOM, 10}, {Scene::TEXT, 2}, {Scene::CARD, 2}, {Scene::LOSE_GUIDE}},
                },
                .far = 60,
            }, scope);
            Hands hands = city_hands(game);
            std::string failure = wrong(at + "to the first mission", go_to_mission(hands, 10min), false, "Somebody speaks now");
            const size_t before = presses_of(game.inputs(), {"A"});
            if (failure.empty()){
                failure = wrong(at + "a walk in a talk", go_to_mission(hands, 10min), true, "Nothing was walked. Somebody speaks");
            }
            if (failure.empty()){
                failure = wrong(at + "a flight in a talk", heal_at_counter(hands), true, "not asked. Somebody speaks");
            }
            if (failure.empty()){
                failure = wrong(at + "two texts", next_text(hands, 2), false, "Went past 2 texts:");
            }
            if (failure.empty()){
                failure = wrong(at + "the last text", next_text(hands, 15), false, "which was not answered: \"Is that so?");
            }
            if (failure.empty()){
                failure = wrong(at + "nothing left to read", next_text(hands, 15), false, "There was no text to go on from.");
            }
            if (failure.empty()){
                failure = wrong(at + "out of the question", close_menus(hands), false, "Back in the city");
            }
            if (failure.empty() && presses_of(game.inputs(), {"A"}) != before){
                failure = at + "A was pressed at a text or a question";
            }
            if (failure.empty()){
                failure = wrong(at + "through a house", go_to_mission(hands, 10min), false, "Somebody speaks now");
            }
            if (failure.empty()){
                failure = wrong(at + "a card", next_text(hands, 15), false, "Now a card");
            }
            if (failure.empty()){
                failure = wrong(at + "out of the card", close_menus(hands), false, "Back in the city");
            }
            if (failure.empty()){
                failure = wrong(at + "no marker", go_to_mission(hands, 10min), true, "Turn On Guidance");
            }
            if (!failure.empty()){
                return failure;
            }
        }

        PilotCityGame roof({.seed = 4, .clutter = 0.2, .far = 80, .out_of_reach = true}, scope);
        Hands hands = city_hands(roof);
        const std::string failure = wrong("a mission on a roof", go_to_mission(hands, 10min), true, "The walk to the mission stopped");
        if (!failure.empty()){
            return failure;
        }
        return true;
    }
};


class Test_LegendsZABattles : public UnitTest{
public:
    Test_LegendsZABattles()
        : UnitTest("AIPlaysAll::ClaudePlays Legends Z-A - battles in a made-up city")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope& scope) const override{
        std::string failure;
        {
            //  Wild Pokemon on the way.
            PilotCityGame game({.seed = 2, .clutter = 0.2, .wild = 0.1, .far = 60}, scope);
            Hands hands = city_hands(game);
            failure = wrong("no battle to fight", fight(hands, FightPlan()), true, "nothing to lock on to");
            size_t battles = 0;
            while (failure.empty()){
                const PlayResult walk = go_to_mission(hands, 10min);
                if (holds(walk.text, "Somebody speaks now")){
                    break;
                }
                //  (The next one can begin before a step is made.)
                failure = wrong("the walk", walk, walk.is_error, "Now a battle");
                if (failure.empty()){
                    failure = wrong("a wild battle", fight(hands, FightPlan()), false, "The battle is over after ");
                }
                if (++battles > 60){
                    failure = "60 battles, and still no mission";
                }
            }
            if (failure.empty() && battles == 0){
                failure = "no battle on the way";
            }
        }
        if (failure.empty()){
            //  A battle that is lost asks what to do.
            PilotCityGame game({.seed = 3, .clutter = 0.2, .scenes = {{{Scene::BATTLE, 100, 20}, {Scene::TEXT, 1}}}, .far = 60}, scope);
            Hands hands = city_hands(game);
            hands.lead_hp = [](const ScreenObservation&) -> std::optional<double>{ return 0.05; };
            failure = wrong("to the battle", go_to_mission(hands, 10min), false, "Now a battle");
            if (failure.empty()){
                failure = wrong("a lost battle", fight(hands, FightPlan()), false, "It looks lost");
            }
            if (failure.empty()){
                failure = wrong("a menu, not a battle", fight(hands, FightPlan()), true, "There is no battle to fight. Now a question");
            }
        }
        if (failure.empty()){
            //  The Battle Zone, at night only.
            PilotCityGame game({.seed = 5, .clutter = 0.2, .far = 60}, scope);
            Hands hands = city_hands(game);
            failure = wrong("a battle by day", find_battle(hands, 5min), true, "It is day");
            game.wait(16min);
            if (!game.fly_to_battle_zone()){
                return "the city has no Battle Zone at night";
            }
            if (failure.empty()){
                failure = wrong("a battle at night", find_battle(hands, 5min), false, "Now a battle");
            }
            if (failure.empty()){
                failure = wrong("the battle", fight(hands, FightPlan()), false, "Somebody speaks now");
            }
        }
        if (!failure.empty()){
            return failure;
        }
        return true;
    }
};


//
//  The tools on a made-up stage: a screen that "show" fills in, and that the
//  buttons change.
//

class StageGame : public Pokemon::FakeStoryBackend{
public:
    explicit StageGame(CancellableScope& scope) : FakeStoryBackend({}, scope) {}

    std::function<void(ScreenObservation&)> show;
    std::function<void(Button)> pressed;
    std::function<void()> walked;
    Milliseconds time = 0ms;

    virtual void press(Button button, Milliseconds hold, Milliseconds release) override{
        time += hold + release;
        FakeStoryBackend::press(button, hold, release);
        if (pressed){
            pressed(button);
        }
    }
    virtual void stick(double degrees, Milliseconds duration, Milliseconds release, Pokemon::StoryPace pace) override{
        time += duration + release;
        if (walked){
            walked();
        }
        FakeStoryBackend::stick(degrees, duration, release, pace);
    }
    virtual void wait(Milliseconds duration) override{
        time += duration;
        FakeStoryBackend::wait(duration);
    }
    virtual ScreenObservation observe() override{
        time += 60ms;
        ScreenObservation look;
        look.when = WallClock(time);
        show(look);
        return look;
    }
};

Hands stage_hands(StageGame& game){
    return Hands{
        .game = game,
        .minimap = [](const ScreenObservation&) -> std::optional<MinimapView>{ return std::nullopt; },
        .marker = [](const ScreenObservation&) -> std::optional<double>{ return std::nullopt; },
        .attack = [](const FightPlan&){ return false; },
        .throw_ball = [](const std::string&){ return BallThrow::NOT_READ; },
        .lead_hp = nullptr,
        .team = nullptr,
        .speech = []{ return std::string("Hello!"); },
        .question = []{ return std::string("Shall I? Yes No"); },
        .messages = []{ return std::string("Mareep used Growl!"); },
        .why_not = [](const std::string& text){ return game_rule_refusal(ZA, GameRules::all(ZA), text); },
    };
}


//  A wild Pokemon that is down after three hits, and stays so for four seconds.
struct WildStage{
    StageGame game;
    Hands hands;
    int hp = 3;
    bool there = true;
    bool caught = false;
    std::optional<Milliseconds> down;
    std::vector<std::string> thrown;
    BallThrow hand = BallThrow::THROWN;
    //  Which of the balls holds, from 1.
    size_t holds_at = 1;
    int team = 3;

    explicit WildStage(CancellableScope& scope)
        : game(scope)
        , hands(stage_hands(game))
    {
        game.show = [this](ScreenObservation& look){
            if (down && !caught && game.time - *down > 6s){
                there = false;
            }
            look.events.set(ScreenEvent::PLAYER_CAN_MOVE, true);
            look.events.set(ScreenEvent::BATTLE_STARTED, there && !caught && hp < 3);
        };
        hands.attack = [this](const FightPlan&){
            game.time += 1s;
            if (!there || caught || hp <= 0){
                return false;
            }
            if (--hp == 0){
                down = game.time;
            }
            return true;
        };
        hands.throw_ball = [this](const std::string& ball){
            game.time += 2s;
            if (hand == BallThrow::THROWN){
                thrown.push_back(ball);
                caught = there && hp == 0 && thrown.size() >= holds_at;
                if (!caught && hp == 0){
                    //  It gets up again.
                    hp = 2;
                    down.reset();
                }
            }
            return hand;
        };
        hands.team = [this](const ScreenObservation&) -> std::optional<int>{ return team + (caught && team < 6 ? 1 : 0); };
    }
};

class Test_LegendsZACatch : public UnitTest{
public:
    Test_LegendsZACatch()
        : UnitTest("AIPlaysAll::ClaudePlays Legends Z-A - catching on a made-up stage")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope& scope) const override{
        std::string failure;
        {
            WildStage stage(scope);
            failure = wrong("the first ball", catch_pokemon(stage.hands, {.ball = "ultra-ball"}), false, "Caught: the team has one");
            if (failure.empty() && stage.thrown != std::vector<std::string>{"ultra-ball"}){
                failure = "the first ball: " + std::to_string(stage.thrown.size()) + " balls";
            }
        }
        if (failure.empty()){
            WildStage stage(scope);
            stage.holds_at = 2;
            stage.team = 6;
            failure = wrong("a full team", catch_pokemon(stage.hands, {}), false, "nothing to lock on to any more");
            if (failure.empty() && (stage.thrown.size() != 2 || !stage.caught)){
                failure = "a full team: " + std::to_string(stage.thrown.size()) + " balls";
            }
        }
        if (failure.empty()){
            WildStage stage(scope);
            stage.holds_at = 100;
            failure = wrong("balls that do not hold", catch_pokemon(stage.hands, {.balls = 2}), false, "Balls thrown: 2");
        }
        if (failure.empty()){
            WildStage stage(scope);
            stage.hand = BallThrow::MASTER_BALL;
            failure = wrong("only the Master Ball", catch_pokemon(stage.hands, {}), true, "only the Master Ball");
        }
        if (failure.empty()){
            WildStage stage(scope);
            stage.hand = BallThrow::NOT_READ;
            failure = wrong("a name that is not read", catch_pokemon(stage.hands, {}), true, "could not read");
        }
        if (failure.empty()){
            WildStage stage(scope);
            stage.there = false;
            failure = wrong("nobody there", catch_pokemon(stage.hands, {}), true, "nothing to lock on to");
            if (failure.empty() && !stage.thrown.empty()){
                failure = "a ball at nobody";
            }
        }
        if (failure.empty()){
            WildStage stage(scope);
            failure = wrong("fight, to its end", fight(stage.hands, FightPlan()), false, "The battle is over after 3 attacks");
        }
        if (failure.empty()){
            //  A strong move: the picture is white for a moment. That is not the end.
            WildStage stage(scope);
            const std::function<void(ScreenObservation&)> show = stage.game.show;
            size_t white = 3;
            stage.game.show = [&](ScreenObservation& look){
                show(look);
                if (stage.hp == 1 && white > 0){
                    white--;
                    look.events.set(ScreenEvent::FADE_WHITE, true);
                }
            };
            failure = wrong("a white flash", fight(stage.hands, FightPlan()), false, "The battle is over after 3 attacks");
        }
        if (failure.empty()){
            //  A slow attack that misses, and then one look without the signs of a battle.
            WildStage stage(scope);
            const std::function<void(ScreenObservation&)> show = stage.game.show;
            const std::function<bool(const FightPlan&)> attack = stage.hands.attack;
            bool slow = true;
            bool blind = false;
            stage.hands.attack = [&](const FightPlan& plan){
                if (stage.hp == 1 && slow){
                    slow = false;
                    blind = true;
                    stage.game.time += 5s;
                    return false;
                }
                return attack(plan);
            };
            stage.game.show = [&](ScreenObservation& look){
                show(look);
                if (blind){
                    blind = false;
                    look.events.set(ScreenEvent::BATTLE_STARTED, false);
                }
            };
            failure = wrong("one look without signs", fight(stage.hands, FightPlan()), false, "The battle is over after 3 attacks");
        }
        if (failure.empty()){
            //  A menu or the map: nothing was fought, so nothing is over.
            StageGame game(scope);
            Hands hands = stage_hands(game);
            game.show = [](ScreenObservation&){};
            failure = wrong("no battle in a menu", fight(hands, FightPlan()), true, "There is no battle to fight");
        }
        if (!failure.empty()){
            return failure;
        }
        return true;
    }
};


//  A counter or a bench: its prompt shows after some steps, A opens one text,
//  one question and what follows on a yes.
struct CounterStage{
    StageGame game;
    Hands hands;
    std::string question;
    int steps;
    bool turns_time = false;
    size_t asks = 1;

    enum Place{ WALKS, TEXT, QUESTION, BLACK, THANKS } place = WALKS;
    Milliseconds black_since = 0ms;
    size_t yes = 0;
    double hp = 0.2;
    bool night = false;

    CounterStage(CancellableScope& scope, std::string question_, int steps_)
        : game(scope)
        , hands(stage_hands(game))
        , question(std::move(question_))
        , steps(steps_)
    {
        game.walked = [this]{ steps -= place == WALKS; };
        game.pressed = [this](Button button){
            switch (place){
            case WALKS:
                if (button == BUTTON_A && steps <= 0){
                    place = TEXT;
                }
                break;
            case TEXT:
                place = QUESTION;
                break;
            case QUESTION:
                if (button == BUTTON_A){
                    yes++;
                    place = yes < asks ? TEXT : BLACK;
                    black_since = game.time;
                }else if (button == BUTTON_B){
                    place = THANKS;
                }
                break;
            case BLACK:
                break;
            case THANKS:
                place = WALKS;
                steps = 1000;
                break;
            }
        };
        game.show = [this](ScreenObservation& look){
            if (place == BLACK && game.time - black_since > 7s){
                hp = 1;
                night = night != turns_time;
                place = THANKS;
            }
            switch (place){
            case WALKS:
                look.events.set(ScreenEvent::PLAYER_CAN_MOVE, true);
                look.events.set(ScreenEvent::INTERACT_PROMPT, steps <= 0);
                break;
            case QUESTION:
                look.events.set(ScreenEvent::CHOICE_BOX, true);
                look.readings[std::string(CHOICE_ROWS_READING)] = 2;
                look.readings[std::string(CHOICE_SELECTED_READING)] = 0;
                [[fallthrough]];
            case TEXT:
            case THANKS:
                look.events.set(ScreenEvent::DIALOG_BOX, true);
                look.readings[std::string(ADVANCE_ARROW_READING)] = 1;
                break;
            case BLACK:
                look.events.set(ScreenEvent::FADE_BLACK, true);
                break;
            }
        };
        hands.minimap = [this](const ScreenObservation&) -> std::optional<MinimapView>{
            if (place != WALKS){
                return std::nullopt;
            }
            std::optional<MinimapView> view(std::in_place);
            view->night = night;
            return view;
        };
        hands.question = [this]{ return question; };
        hands.lead_hp = [this](const ScreenObservation&) -> std::optional<double>{ return hp; };
    }
};

class Test_LegendsZARest : public UnitTest{
public:
    Test_LegendsZARest()
        : UnitTest("AIPlaysAll::ClaudePlays Legends Z-A - the nurse and the bench on a made-up stage")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope& scope) const override{
        std::string failure;
        {
            CounterStage stage(scope, "Shall I heal your Pokemon? Yes No", 3);
            failure = wrong(
                "the nurse", heal_at_counter(stage.hands), false,
                "The nurse was asked, and got a yes. The bar of the Pokemon in front: about 100%"
            );
            if (failure.empty() && stage.yes != 1){
                failure = "the nurse: " + std::to_string(stage.yes) + " times yes";
            }
        }
        if (failure.empty()){
            //  The shop beside her: no yes there.
            CounterStage stage(scope, "How can I help you? Buy Sell Never mind", 1);
            failure = wrong("the shop", heal_at_counter(stage.hands), true, "the question got no yes: ");
            if (failure.empty() && stage.yes != 0){
                failure = "yes was said in a shop";
            }
        }
        if (failure.empty()){
            //  Asked again, the tool would do the same: the answer says what to do.
            CounterStage stage(scope, "How can I help you? Buy Sell Never mind", 1);
            failure = wrong("after the shop", heal_at_counter(stage.hands), true, "walk up to her yourself");
        }
        if (failure.empty()){
            CounterStage stage(scope, "", 100);
            failure = wrong("nobody there", heal_at_counter(stage.hands), true, "No nurse was found");
        }
        if (failure.empty()){
            CounterStage stage(scope, "Kill some time here? Yes No", 0);
            stage.turns_time = true;
            stage.asks = 2;
            failure = wrong("a bench", rest_on_bench(stage.hands), false, "It is night now");
            if (failure.empty() && stage.yes != 2){
                failure = "the bench: " + std::to_string(stage.yes) + " times yes";
            }
        }
        if (failure.empty()){
            CounterStage stage(scope, "Shall I tell you something? Yes No", 0);
            failure = wrong("no bench", rest_on_bench(stage.hands), true, "It is still day");
        }
        if (failure.empty()){
            CounterStage stage(scope, "", 5);
            failure = wrong("no prompt", rest_on_bench(stage.hands), true, "There is no A prompt here");
        }
        if (failure.empty()){
            //  A battle right after the rest: nothing is known about the day.
            CounterStage stage(scope, "Kill some time here? Yes No", 0);
            const std::function<void(ScreenObservation&)> show = stage.game.show;
            size_t city = 0;
            stage.game.show = [&](ScreenObservation& look){
                show(look);
                if (stage.yes > 0 && stage.place == CounterStage::WALKS && ++city > 20){
                    look.events.set(ScreenEvent::BATTLE_STARTED, true);
                }
            };
            failure = wrong("a battle after the rest", rest_on_bench(stage.hands), false, "Now a battle");
        }
        if (failure.empty()){
            //  The console's own menu: nothing is pressed.
            StageGame game(scope);
            Hands hands = stage_hands(game);
            game.show = [](ScreenObservation& look){ look.events.set(ScreenEvent::SWITCH_HOME_MENU, true); };
            const std::vector<std::pair<const char*, PlayResult>> results{
                {"next_text", next_text(hands, 5)}, {"close_menus", close_menus(hands)}, {"fight", fight(hands, FightPlan())},
                {"catch_pokemon", catch_pokemon(hands, {})}, {"go_to_mission", go_to_mission(hands, 5min)},
                {"find_battle", find_battle(hands, 5min)}, {"heal", heal_at_counter(hands)}, {"rest_on_bench", rest_on_bench(hands)},
            };
            for (const auto& [name, result] : results){
                if (failure.empty()){
                    failure = wrong(std::string(name) + " in the HOME menu", result, true, "HOME menu");
                }
            }
            for (const std::string& input : game.inputs()){
                if (input.compare(0, 4, "wait") != 0){
                    failure = "in the HOME menu: " + input;
                }
            }
        }
        if (!failure.empty()){
            return failure;
        }
        return true;
    }
};


}   //  namespace


void add_tests_LegendsZA(UnitTestDatabase& database){
    database.add<Test_LegendsZATools>();
    database.add<Test_LegendsZAMoves>();
    database.add<Test_LegendsZABallNames>();
    for (const char* path : HARMLESS_PICTURES){
        database.add<Test_LegendsZAAsksNothing>(path, true);
    }
    for (const char* path : ASKING_PICTURES){
        database.add<Test_LegendsZAAsksNothing>(path, false);
    }
    database.add<Test_LegendsZAAnswersOnTop>();
    database.add<Test_LegendsZACity>();
    database.add<Test_LegendsZABattles>();
    database.add<Test_LegendsZACatch>();
    database.add<Test_LegendsZARest>();
}


}
}
}
