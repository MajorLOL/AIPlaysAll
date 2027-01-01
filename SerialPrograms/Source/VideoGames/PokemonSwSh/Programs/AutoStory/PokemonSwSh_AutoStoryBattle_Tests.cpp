/*  PokemonSwSh AutoStory: tests: battles in which the program chooses each move
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <format>
#include <functional>
#include <map>
#include <string>
#include <utility>
#include <vector>
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/GlobalAutoPaths.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/Logging/Logger.h"
#include "CommonTools/OCR/OCR_Routines.h"
#include "PokemonSwSh_AutoStoryBattle.h"
#include "PokemonSwSh_AutoStoryFighters.h"
#include "PokemonSwSh_AutoStoryMenus.h"
#include "PokemonSwSh_AutoStoryPlan.h"
#include "PokemonSwSh_AutoStory_MadeUpGame.h"
#include "PokemonSwSh_AutoStory_Tests.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{

using namespace std::chrono_literals;
using namespace StoryTests;


namespace{


//
//  What the moves are worth
//

UnitTestResult check_move_choice(CancellableScope&){
    struct Case{
        const char* name;
        const char* own;
        const char* foe;
        std::array<BattleMoveInfo, BATTLE_MOVES> moves = {};
        std::array<BattleMoveState, BATTLE_MOVES> states = {};
        bool dynamaxed = false;
        std::optional<size_t> move;
    };
    constexpr MoveEffect ANY = MoveEffect::UNKNOWN;
    for (const Case& test : {
        //  Facade, High Horsepower, Close Combat, Assurance
        Case{.name = "four times", .own = "tauros", .foe = "obstagoon", .move = 2},
        Case{.name = "two do nothing", .own = "tauros", .foe = "gengar", .move = 1},
        Case{.name = "Levitate", .own = "tauros", .foe = "haunter", .move = 3},
        //  Fire Pledge, Dragon Pulse, Endure, Inferno
        Case{.name = "weak to fire", .own = "charmeleon", .foe = "eldegoss", .move = 0},
        Case{.name = "evolved", .own = "charizard", .foe = "eldegoss", .move = 0},
        Case{.name = "Flash Fire, most likely", .own = "charmeleon", .foe = "centiskorch", .move = 1},
        //  Thunderbolt, Swift, Shadow Ball, Helping Hand
        Case{.name = "Electric against water", .own = "jolteon", .foe = "drednaw", .move = 0},
        Case{.name = "Electric against ground", .own = "jolteon", .foe = "rhyperior", .move = 2},
        //  The form of Galar, which is of steel: only fire and ground and fighting hurt it.
        Case{.name = "a form of Galar", .own = "tauros", .foe = "stunfisk", .move = 1},

        Case{.name = "any opponent", .own = "tauros", .foe = "", .move = 0},
        Case{.name = "the game knows better", .own = "jolteon", .foe = "drednaw", .moves = {{
            {15, MoveEffect::NO_EFFECT}, {20, MoveEffect::NOT_VERY}, {15, MoveEffect::SUPER}, {20, ANY},
        }}, .move = 2},
        Case{.name = "only the words", .own = "tauros", .foe = "", .moves = {{
            {-1, MoveEffect::SUPER}, {-1, MoveEffect::EFFECTIVE}, {-1, MoveEffect::NO_EFFECT}, {-1, ANY},
        }}, .move = 0},

        Case{.name = "no PP", .own = "tauros", .foe = "obstagoon", .moves = {{{20, ANY}, {10, ANY}, {0, ANY}, {10, ANY}}}, .move = 0},
        Case{.name = "no PP read", .own = "tauros", .foe = "obstagoon", .moves = {{{0, ANY}, {-1, ANY}, {0, ANY}, {-1, ANY}}}, .move = 2},
        Case{.name = "refused", .own = "tauros", .foe = "obstagoon", .states = {{{}, {}, {.blocked = true}, {}}}, .move = 0},
        Case{.name = "one miss", .own = "tauros", .foe = "obstagoon", .states = {{{}, {}, {.without_damage = 1}, {}}}, .move = 2},
        Case{.name = "no damage", .own = "tauros", .foe = "obstagoon", .states = {{{}, {}, {.without_damage = 2}, {}}}, .move = 0},
        Case{.name = "nothing left that hurts", .own = "tauros", .foe = "haunter", .moves = {{
            {20, ANY}, {10, ANY}, {5, ANY}, {0, ANY},
        }}, .move = std::nullopt},

        //  Facade, Play Rough, Feint, Round; and in Alola Assurance, Snarl, Feint, Quash
        Case{.name = "one of two forms", .own = "persian", .foe = "grimmsnarl", .moves = {{
            {10, ANY}, {15, ANY}, {10, ANY}, {15, ANY},
        }}, .move = 2},
        Case{.name = "the other form", .own = "persian", .foe = "grimmsnarl", .moves = {{
            {20, ANY}, {10, ANY}, {10, ANY}, {15, ANY},
        }}, .move = 1},
        Case{.name = "other moves than in the table", .own = "tauros", .foe = "obstagoon", .moves = {{
            {30, ANY}, {30, ANY}, {5, ANY}, {10, ANY},
        }}, .move = std::nullopt},
        Case{.name = "not of the Max Lair", .own = "sobble", .foe = "obstagoon", .move = std::nullopt},
        Case{.name = "no name", .own = "", .foe = "obstagoon", .move = std::nullopt},

        //  Max Starfall comes from Dazzling Gleam and Max Rockfall from Power Gem.
        Case{.name = "Dynamaxed", .own = "starmie", .foe = "charizard", .dynamaxed = true, .move = 0},
        //  Max Guard is no attack.
        Case{.name = "Dynamaxed, and one is Max Guard", .own = "jolteon", .foe = "rhyperior", .dynamaxed = true, .move = 2},
    }){
        const std::optional<size_t> move = choose_story_move(
            test.own, test.foe,
            BattleMoment{.moves = test.moves, .states = test.states, .dynamaxed = test.dynamaxed}
        );
        if (move != test.move){
            std::string values;
            if (const auto all = story_move_values(test.own, test.foe, BattleMoment{.moves = test.moves, .dynamaxed = test.dynamaxed})){
                for (double value : *all){
                    values += std::format(" {:.1f}", value);
                }
            }
            return std::format("{}: move {}, values{}", test.name, move ? std::to_string(*move) : "none", values);
        }
    }
    return true;
}

UnitTestResult check_matchup(CancellableScope&){
    auto better = [](const char* own, const char* other, const char* foe){
        return story_matchup(own, foe) > story_matchup(other, foe);
    };
    //  By what they do, and by what is done to them.
    if (!better("jolteon", "charmeleon", "drednaw") || !better("tauros", "jolteon", "obstagoon")){
        return "the order is wrong";
    }
    if (story_matchup("sobble", "drednaw") || story_matchup("", "drednaw") || !story_matchup("jolteon", "")){
        return "who is known is wrong";
    }
    if (!story_can_hurt("tauros", "drednaw") || story_can_hurt("salazzle", "coalossal") || !story_can_hurt("sobble", "drednaw")){
        return "who can do something is wrong";
    }
    return true;
}


//
//  Questions
//

class AskingGame : public MadeUpGame{
public:
    using MadeUpGame::MadeUpGame;
    std::string text;
    bool english = true;
    virtual std::string read_text_box() override{
        return text;
    }
    virtual bool is_english() const override{
        return english;
    }
};

UnitTestResult check_answers(CancellableScope& scope){
    struct Case{
        const char* name;
        bool english;
        bool fainted;
        std::vector<std::string> texts;
        const char* answers;
        bool foe_fainted = false;
    };
    for (const Case& test : {
        Case{"a new move", true, false, {"Shall it forget another move?", "Give up on the new move?"}, "BA"},
        Case{"another word for it", true, false, {"Shall the new one replace a move?"}, "B"},
        Case{"a letter that is read wrong", true, false, {"Shall it forqet a move?", "Will you swltch?", "Shall it rep1ace a move?"}, "BBB"},
        Case{"three who learn", true, false, {"forget a move?", "Give up?", "forget a move?", "Give up?", "forget a move?"}, "BABAB"},
        Case{"a change of the Pokemon", true, false, {"Will you switch?"}, "B"},
        Case{"the next one", true, true, {"Go on with the next Pokemon?"}, "A"},
        Case{"a quiz", true, false, {"What is my name?", "How old am I?"}, "AA"},
        Case{"a text that cannot be read", true, false, {"", ""}, "BA"},
        Case{"a new move in another language", false, false, {"Soll eine Attacke vergessen werden?", "Aufgeben?", "Vergessen?", "Aufgeben?"}, "BABA"},
        Case{"the next one in another language", false, true, {"Weiter?"}, "A"},
        Case{"both fainted, in another language", false, true, {"Vergessen?", "Aufgeben?"}, "BA", true},
        Case{"the words do not help", true, false, std::vector<std::string>(14, "forget a move?"), "BBBBBBBBBBBBBA"},
    }){
        AskingGame game(scope);
        game.english = test.english;
        StoryBattleSigns signs;
        signs.on_menu();
        if (test.fainted){
            signs.on_look(game, StoryScreen{}, BattleView{.own_hp = 0});
        }
        if (test.foe_fainted){
            signs.on_look(game, StoryScreen{}, BattleView{.opponent_hp = 0});
        }
        StoryBattleAnswers answers;
        std::string given;
        for (const std::string& text : test.texts){
            game.text = text;
            given += answers.answer(game, signs) == BUTTON_A ? "A" : "B";
        }
        if (given != test.answers){
            return std::format("{}: {}", test.name, given);
        }
    }
    return true;
}

//  From the last menu on.
UnitTestResult check_end_texts(CancellableScope& scope){
    struct Look{
        double own_hp;
        double foe_hp;
        std::string text = {};
    };
    struct Case{
        const char* name;
        std::vector<Look> looks;
        StoryBattleEnd end;
    };
    const std::string points = "Tauros gained 2,103 Exp. Points!";
    const std::string no_more = "You have no more Pok\xc3\xa9mon that can fight!";
    for (const Case& test : std::vector<Case>{
        {"the prize", {{1, 0}, {-1, -1, "You got 9,600 for winning!"}}, StoryBattleEnd::WON},
        {"only points", {{1, 0}, {1, -1, points}}, StoryBattleEnd::WON},
        {"only points, and the empty bar was not seen", std::vector<Look>(7, {1, -1, points}), StoryBattleEnd::WON},
        //  A foe that is not the last one, and then the sandstorm takes our last one.
        {"points, and then a loss", {{0.1, 0}, {0.1, -1, points}, {0, -1}, {0, -1}, {-1, -1, no_more}}, StoryBattleEnd::LOST},
        {"points with a wrong letter, and then a loss", {
            {0.1, 0}, {0.1, -1, "Tauros gained 2,103 Exp. Polnts!"}, {0, -1}, {0, -1}, {-1, -1, no_more},
        }, StoryBattleEnd::LOST},
        {"points, and then a loss that is not read", {{0.1, 0}, {0.1, -1, points}, {0, -1}, {0, -1}}, StoryBattleEnd::UNCLEAR},
        {"points that still come in, and then a loss", {
            {0.1, 0}, {0.1, -1, "Tauros gained 2,103"}, {0.1, -1, points}, {0, -1}, {0, -1}, {-1, -1, no_more},
        }, StoryBattleEnd::LOST},
        {"points that still come in, and a loss without an empty bar", {
            {0.1, 0}, {0.1, -1, "Tauros gained 2,103"}, {-1, -1, no_more},
        }, StoryBattleEnd::LOST},
        {"a number, and our bar was empty", {{0.1, 0}, {0.1, -1, "gai 2,103 E P s!"}, {0, -1}, {0, -1}}, StoryBattleEnd::UNCLEAR},
        {"a loss", {{0, 1}, {0, 1}, {-1, -1, no_more}}, StoryBattleEnd::LOST},
    }){
        AskingGame game(scope);
        StoryBattleSigns signs;
        signs.on_menu();
        for (const Look& look : test.looks){
            game.text = look.text;
            signs.on_look(
                game, StoryScreen{.dialog = look.text.empty() ? StoryDialog::NONE : StoryDialog::BLACK},
                BattleView{.own_hp = look.own_hp, .opponent_hp = look.foe_hp}
            );
        }
        if (signs.end() != test.end){
            return std::format("{}: end {}", test.name, (int)signs.end());
        }
    }
    return true;
}


//
//  Whole battles
//

//  A battle with its lists, its bars and its questions. What it shows of itself is as
//  the console backend reads it.
class BattleGame : public MadeUpGame{
public:
    struct Fighter{
        std::string name;
        double hp = 1;
        std::array<int, BATTLE_MOVES> pp{10, 10, 10, 10};
    };
    enum class Scene{
        NONE,
        MENU,
        MOVES,
        DYNAMAX_BUTTON,
        TEXT,
        ASKING,
        FORGET,
        GIVE_UP,
        OLD_MOVES,
        PARTY,
        PARTY_LIST,
        TARGET,
        FAINTING,
        DARK,
        EVOLVING,
        STRANGE,
    };

    //  When the HP bar of an opponent who faints is empty: also in the texts after it,
    //  only before them, or never.
    enum class EmptyBar{
        IN_TEXTS,
        BEFORE_TEXTS,
        NOT_SEEN,
    };

    BattleGame(CancellableScope& scope)
        : MadeUpGame(scope)
    {}

    std::vector<Fighter> party;
    std::vector<Fighter> foes;
    //  What a move of ours takes of the HP of the opponent, and what each turn costs us.
    std::function<double(const std::string& own, size_t move, const std::string& foe)> damage;
    std::function<double(const std::string& own, const std::string& foe)> hits =
        [](const std::string&, const std::string&){ return 0.1; };

    bool english = true;
    //  How long it takes to read a text.
    Milliseconds reading = 0ms;
    //  In the battle. Without it the names and the balls are not read.
    bool reads = true;
    //  A gym leader: the Dynamax button is there.
    bool offers_dynamax = false;
    //  Everybody wants to learn a new move after a faint of an opponent, or once more
    //  after the battle, when it evolves.
    bool learns = false;
    bool evolves = false;
    //  How many of them, and whether the game also asks to give up on the new move.
    size_t learners = 1;
    bool asks_twice = true;
    //  How long the text of a question prints before its box comes up, and how long
    //  the box takes no button.
    Milliseconds prints = 500ms;
    Milliseconds deaf = 0ms;
    //  How much later than the game the picture shows that box.
    Milliseconds late = 0ms;
    //  The list of the Pokemon looks different from what the readers know.
    bool hides_party = false;
    //  Two on each side, and whether that can be seen.
    bool two_on_a_side = false;
    bool sees_two = true;
    EmptyBar empty_bar = EmptyBar::IN_TEXTS;
    //  The turn after which nothing known shows until an A.
    std::optional<size_t> strange_after;
    //  The game refuses this move.
    std::optional<size_t> refuses;

    //  What happened: "tauros 2", "Dynamax", "in jolteon", "forgot".
    std::vector<std::string> events;
    std::string story() const{
        std::string ret;
        for (const std::string& event : events){
            ret += (ret.empty() ? "" : ", ") + event;
        }
        return ret;
    }
    bool has(const std::string& event) const{
        return std::find(events.begin(), events.end(), event) != events.end();
    }

    void start_fight(){
        m_scene = Scene::MENU;
        m_row = 0;
        m_turn = 0;
        showing = Showing::UNKNOWN;
    }

    virtual void press(Button button, Milliseconds hold, Milliseconds release) override{
        if (m_scene == Scene::NONE){
            MadeUpGame::press(button, hold, release);
            return;
        }
        on_button(button);
        wait(hold + release);
    }
    virtual void dpad(DpadPosition direction, Milliseconds hold, Milliseconds release) override{
        if (m_scene == Scene::NONE){
            MadeUpGame::dpad(direction, hold, release);
            return;
        }
        const size_t rows = m_scene == Scene::PARTY ? party.size() : 4;
        if (m_scene == Scene::DYNAMAX_BUTTON){
            if (direction == DPAD_RIGHT){
                m_scene = Scene::MOVES;
            }
        }else if (m_scene == Scene::MOVES && direction == DPAD_LEFT){
            if (offers_dynamax && !m_dynamax_used){
                m_scene = Scene::DYNAMAX_BUTTON;
            }
        }else if (direction == DPAD_DOWN){
            m_row = (m_row + 1) % rows;
        }else if (direction == DPAD_UP){
            m_row = (m_row + rows - 1) % rows;
        }
        wait(hold + release);
    }

    virtual StoryScreen read_screen() override{
        StoryScreen ret;
        switch (seen()){
        case Scene::NONE:
            return MadeUpGame::read_screen();
        case Scene::MENU:
            ret.battle_slot = m_row;
            break;
        case Scene::TEXT:
        case Scene::ASKING:
        case Scene::FORGET:
        case Scene::GIVE_UP:
            ret.dialog = StoryDialog::BLACK;
            break;
        case Scene::DARK:
            ret.fade = StoryFade::BLACK;
            break;
        default:
            break;
        }
        return ret;
    }
    virtual std::optional<size_t> read_move_slot() override{
        return m_scene == Scene::MOVES ? std::optional<size_t>(m_row) : std::nullopt;
    }
    virtual BattleView read_battle() override{
        if (m_scene == Scene::NONE){
            BattleView ret = MadeUpGame::read_battle();
            if (showing == Showing::WORLD){
                ret.scene = BattleScene::LOBBY;
            }
            return ret;
        }
        BattleView ret;
        ret.row = m_row;
        ret.rows = 4;
        switch (seen()){
        case Scene::MENU:       ret.scene = BattleScene::MENU; break;
        case Scene::MOVES:      ret.scene = BattleScene::MOVES; break;
        case Scene::ASKING:
        case Scene::TEXT:       ret.scene = BattleScene::TEXT; break;
        case Scene::FORGET:
        case Scene::GIVE_UP:    ret.scene = BattleScene::QUESTION; break;
        case Scene::EVOLVING:
        case Scene::OLD_MOVES:  return ret;
        case Scene::FAINTING:   break;
        case Scene::PARTY_LIST: ret.scene = hides_party ? BattleScene::OTHER : BattleScene::CHOICE; return ret;
        case Scene::DARK:       ret.scene = BattleScene::FADE; return ret;
        case Scene::PARTY:
            if (hides_party){
                return ret;
            }
            ret.scene = BattleScene::PARTY;
            for (size_t c = 0; c < party.size(); c++){
                ret.party_hp[c] = party[c].hp;
            }
            return ret;
        default:
            return ret;
        }
        ret.own_hp = party[0].hp;
        ret.opponent_hp = foes[m_foe].hp;
        if (ret.opponent_hp == 0 && empty_bar != EmptyBar::IN_TEXTS &&
            (m_scene != Scene::FAINTING || empty_bar == EmptyBar::NOT_SEEN)
        ){
            ret.opponent_hp = -1;
        }
        return ret;
    }
    virtual BattleMoves read_moves() override{
        BattleMoves ret;
        for (size_t c = 0; c < BATTLE_MOVES; c++){
            ret[c].pp = party[0].pp[c];
        }
        return ret;
    }
    virtual StoryFighters read_fighters() override{
        StoryFighters ret;
        ret.double_battle = two_on_a_side && sees_two;
        if (!reads || m_scene != Scene::MENU){
            return ret;
        }
        ret.own = party[0].name;
        ret.foe = foes[m_foe].name;
        ret.own_left = left(party);
        ret.foe_left = left(foes);
        return ret;
    }
    virtual std::array<std::string, BATTLE_PARTY> read_party_names(const std::vector<size_t>& rows) override{
        std::array<std::string, BATTLE_PARTY> ret;
        for (size_t row : rows){
            if (reads && m_scene == Scene::PARTY && row < party.size()){
                ret[row] = party[row].name;
            }
        }
        return ret;
    }
    virtual std::string read_text_box() override{
        wait(reading);
        switch (seen()){
        case Scene::NONE:       return MadeUpGame::read_text_box();
        case Scene::FORGET:     return "Should a move be forgotten for it?";
        case Scene::GIVE_UP:    return "Give up on the new move?";
        default:                return "Something happens.";
        }
    }
    virtual bool is_english() const override{
        return english;
    }

protected:
    virtual void pass(Milliseconds duration) override{
        MadeUpGame::pass(duration);
        if (m_scene == Scene::FAINTING && time() - m_fainting_since >= 1500ms){
            turn_texts();
        }
        if (m_scene == Scene::EVOLVING && time() - m_asking_since >= 14s){
            ask(Scene::FORGET);
        }
        if (m_scene == Scene::ASKING && time() - m_asking_since >= prints){
            m_scene = m_question;
        }
        if (m_scene == Scene::DARK && time() - m_dark_since >= 1000ms){
            m_over = true;
            if (evolves){
                m_scene = Scene::EVOLVING;
                m_asking_since = time();
            }else{
                leave();
            }
        }
    }

private:
    static size_t left(const std::vector<Fighter>& side){
        return (size_t)std::count_if(side.begin(), side.end(), [](const Fighter& fighter){ return fighter.hp > 0; });
    }

    bool asks() const{
        return m_scene == Scene::FORGET || m_scene == Scene::GIVE_UP;
    }
    Scene seen() const{
        return asks() && time() - m_asking_since < prints + late ? Scene::ASKING : m_scene;
    }

    void text(size_t text_boxes, std::function<void()> then){
        m_scene = Scene::TEXT;
        m_boxes = text_boxes;
        m_then = std::move(then);
    }
    void ask(Scene question){
        m_scene = Scene::ASKING;
        m_question = question;
        m_asking_since = time();
    }
    void menu(){
        m_scene = Scene::MENU;
        m_row = 0;
    }
    void dark(){
        m_scene = Scene::DARK;
        m_dark_since = time();
    }
    void leave(){
        m_scene = Scene::NONE;
        showing = Showing::WORLD;
        events.emplace_back(left(party) == 0 ? "lost" : "won");
    }

    void on_button(Button button){
        const bool a = button == BUTTON_A;
        const bool b = button == BUTTON_B;
        if (asks() && time() - m_asking_since < prints + deaf){
            return;
        }
        switch (m_scene){
        case Scene::MENU:
            if (a && m_row == 0){
                m_scene = Scene::MOVES;
                m_row = m_move_row;
            }else if (a){
                events.emplace_back("wrong button");
            }
            break;
        case Scene::MOVES:
            if (b){
                menu();
            }else if (a){
                m_move_row = m_row;
                on_move(m_row);
            }
            break;
        case Scene::DYNAMAX_BUTTON:
            if (a){
                events.emplace_back("Dynamax");
                m_dynamax_used = true;
            }
            if (a || b){
                m_scene = Scene::MOVES;
            }
            break;
        case Scene::TEXT:
            if ((a || b) && --m_boxes == 0){
                std::exchange(m_then, nullptr)();
            }
            break;
        case Scene::FORGET:
            if (a){
                m_scene = Scene::OLD_MOVES;
            }else if (b && asks_twice){
                ask(Scene::GIVE_UP);
            }else if (b){
                text(1, [this]{ after_question(); });
            }
            break;
        case Scene::OLD_MOVES:
            if (a){
                events.emplace_back("forgot");
                after_question();
            }else if (b){
                ask(asks_twice ? Scene::GIVE_UP : Scene::FORGET);
            }
            break;
        case Scene::GIVE_UP:
            if (a){
                after_question();
            }else if (b){
                ask(Scene::FORGET);
            }
            break;
        case Scene::PARTY:
            if (a){
                m_scene = Scene::PARTY_LIST;
            }
            break;
        case Scene::PARTY_LIST:
            if (b){
                m_scene = Scene::PARTY;
            }else if (a && (m_row == 0 || party[m_row].hp <= 0)){
                text(1, [this]{ m_scene = Scene::PARTY; });
            }else if (a){
                std::swap(party[0], party[m_row]);
                events.emplace_back("in " + party[0].name);
                text(1, [this]{ menu(); });
            }
            break;
        case Scene::TARGET:
            if (a){
                resolve();
            }
            break;
        case Scene::STRANGE:
            if (a){
                after_turn();
            }
            break;
        case Scene::EVOLVING:
            if (b){
                events.emplace_back("did not evolve");
                leave();
            }
            break;
        case Scene::NONE:
        case Scene::ASKING:
        case Scene::FAINTING:
        case Scene::DARK:
            break;
        }
    }
    void on_move(size_t slot){
        if (party[0].pp[slot] == 0 || refuses == slot){
            events.emplace_back("refused " + std::to_string(slot));
            text(1, [this]{ m_scene = Scene::MOVES; });
            return;
        }
        party[0].pp[slot]--;
        m_used = slot;
        events.emplace_back(party[0].name + " " + std::to_string(slot));
        if (two_on_a_side){
            m_scene = Scene::TARGET;
        }else{
            resolve();
        }
    }
    void resolve(){
        //  A turn takes a while.
        m_turn++;
        auto lose_hp = [](Fighter& fighter, double hp){
            fighter.hp = fighter.hp - hp < 0.01 ? 0 : fighter.hp - hp;
        };
        const std::string own = party[0].name;
        const std::string foe = foes[m_foe].name;
        lose_hp(foes[m_foe], damage(own, m_used, foe));
        if (foes[m_foe].hp > 0){
            lose_hp(party[0], hits(own, foe));
        }else if (empty_bar != EmptyBar::IN_TEXTS){
            m_scene = Scene::FAINTING;
            m_fainting_since = time();
            return;
        }
        turn_texts();
    }
    void turn_texts(){
        text(6, [this]{
            wait(2000ms);
            if (strange_after == m_turn){
                m_scene = Scene::STRANGE;
            }else{
                after_turn();
            }
        });
    }
    void after_turn(){
        if (foes[m_foe].hp <= 0){
            if (learns){
                ask(Scene::FORGET);
            }else{
                next_foe();
            }
        }else if (party[0].hp > 0){
            menu();
        }else if (left(party) > 0){
            m_scene = Scene::PARTY;
            m_row = 0;
        }else{
            text(2, [this]{ dark(); });
        }
    }
    void after_question(){
        if (++m_learned < learners){
            text(1, [this]{ ask(Scene::FORGET); });
            return;
        }
        m_learned = 0;
        if (m_over){
            leave();
        }else{
            next_foe();
        }
    }
    void next_foe(){
        if (m_foe + 1 < foes.size()){
            text(1, [this]{
                m_foe++;
                menu();
            });
        }else{
            text(2, [this]{ dark(); });
        }
    }

    Scene m_scene = Scene::NONE;
    size_t m_row = 0;
    size_t m_move_row = 0;
    size_t m_turn = 0;
    size_t m_foe = 0;
    size_t m_used = 0;
    size_t m_boxes = 0;
    std::function<void()> m_then;
    bool m_dynamax_used = false;
    bool m_over = false;
    Milliseconds m_dark_since = Milliseconds(0);
    Milliseconds m_fainting_since = Milliseconds(0);
    size_t m_learned = 0;
    Scene m_question = Scene::FORGET;
    Milliseconds m_asking_since = Milliseconds(0);
};

//  Tauros has Facade, High Horsepower, Close Combat and Assurance; Jolteon
//  Thunderbolt, Swift, Shadow Ball and Helping Hand; Charmeleon Fire Pledge, Dragon
//  Pulse, Endure and Inferno.
double usual_damage(const std::string& own, size_t move, const std::string& foe){
    static const std::map<std::string, std::array<double, BATTLE_MOVES>> DAMAGE{
        {"tauros obstagoon",        {0.2, 0.2, 0.7, 0.1}},
        {"tauros haunter",          {0, 0, 0, 0.5}},
        {"tauros drednaw",          {0.1, 0.3, 0.4, 0.1}},
        {"jolteon obstagoon",       {0.3, 0.2, 0.1, 0}},
        {"jolteon haunter",         {0.4, 0, 0.7, 0}},
        {"jolteon drednaw",         {0.8, 0.1, 0.2, 0}},
        {"charmeleon obstagoon",    {0.3, 0.3, 0, 0.3}},
        {"charmeleon haunter",      {0.3, 0.3, 0, 0.3}},
        {"charmeleon drednaw",      {0.05, 0.2, 0, 0.05}},
    };
    const auto found = DAMAGE.find(own + " " + foe);
    return found == DAMAGE.end() ? 0.25 : found->second[move];
}

struct BattleTest{
    const char* name;
    std::function<void(BattleGame& game)> set = {};
    const char* result = "done";
    std::string events;
    StoryBattleEnd end = StoryBattleEnd::WON;
};
UnitTestResult run_battles(CancellableScope& scope, const std::vector<BattleTest>& tests){
    for (const BattleTest& test : tests){
        BattleGame game(scope);
        game.battle_plan = StoryBattlePlan{.style = StoryBattleStyle::CHOOSE, .move = 0, .change_move = true};
        game.party = {{"tauros"}, {"slowpoke"}, {"charmeleon"}, {"sobble"}, {"jolteon"}};
        game.foes = {{"obstagoon"}, {"haunter"}, {"drednaw"}};
        game.damage = usual_damage;
        if (test.set){
            test.set(game);
        }
        game.start_fight();
        const StoryResult result = mash_story(game, StoryMash{});
        if (code_of(result) != test.result || game.story() != test.events || game.battle_end != test.end || game.showing != Showing::WORLD){
            std::string lines;
            for (const std::string& line : game.lines){
                lines += "\n    " + line;
            }
            return std::format(
                "{}: {}, end {}, screen {}, after {} s:\n    {}\ninstead of\n    {}{}", test.name, text_of(result), (int)game.battle_end,
                (int)game.showing, std::chrono::duration_cast<std::chrono::seconds>(game.now() - WallClock::min()).count(),
                game.story(), test.events, lines
            );
        }
    }
    return true;
}

UnitTestResult check_chosen_battles(CancellableScope& scope){
    const std::string easy = "tauros 2, tauros 2, tauros 3, tauros 3, tauros 1, tauros 1, tauros 1, tauros 1, won";
    return run_battles(scope, {
        {.name = "against each the best move", .events = easy},
        {.name = "in another language", .set = [](BattleGame& game){ game.english = false; }, .events = easy},
        {
            .name = "a move without PP",
            .set = [](BattleGame& game){ game.party[0].pp = {10, 10, 1, 10}; game.foes = {{"obstagoon"}}; },
            .events = "tauros 2, tauros 0, tauros 0, won",
        },
        {
            .name = "a move that the game refuses",
            .set = [](BattleGame& game){ game.refuses = 2; game.foes = {{"obstagoon"}}; },
            .events = "refused 2, tauros 0, refused 2, tauros 0, tauros 0, tauros 0, tauros 0, won",
        },
        {
            .name = "a move that does nothing",
            .set = [](BattleGame& game){
                game.foes = {{"obstagoon"}};
                game.damage = [](const std::string&, size_t move, const std::string&){ return move == 2 ? 0 : 0.5; };
            },
            .events = "tauros 2, tauros 2, tauros 0, tauros 0, won",
        },
        {
            .name = "one move for each of them",
            .set = [](BattleGame& game){
                game.reads = false;
                game.empty_bar = BattleGame::EmptyBar::BEFORE_TEXTS;
                game.foes = {{"obstagoon"}, {"obstagoon"}, {"haunter"}, {"drednaw"}};
                game.damage = [](const std::string&, size_t move, const std::string&){ return move == 0 ? 1 : 0.2; };
            },
            .events = "tauros 0, tauros 0, tauros 0, tauros 0, won",
        },
        {
            .name = "one move for each of them, and no empty bar",
            .set = [](BattleGame& game){
                game.empty_bar = BattleGame::EmptyBar::NOT_SEEN;
                game.foes = {{"obstagoon"}, {"obstagoon"}, {"obstagoon"}, {"tyranitar"}};
                game.damage = [](const std::string&, size_t move, const std::string&){ return move == 2 ? 1 : 0.2; };
            },
            .events = "tauros 2, tauros 2, tauros 2, tauros 2, won",
            .end = StoryBattleEnd::UNCLEAR,
        },
        {
            .name = "no names",
            .set = [](BattleGame& game){
                game.reads = false;
                game.foes = {{"obstagoon"}};
                game.damage = [](const std::string&, size_t move, const std::string&){ return move == 1 ? 0.5 : 0; };
            },
            .events = "tauros 0, tauros 0, tauros 1, tauros 1, won",
        },
        {
            .name = "a new move",
            .set = [](BattleGame& game){ game.learns = true; },
            .events = easy,
        },
        {
            .name = "a new move in another language",
            .set = [](BattleGame& game){ game.learns = true; game.english = false; },
            .events = easy,
        },
        {
            .name = "a new move after it",
            .set = [](BattleGame& game){ game.evolves = true; },
            .events = easy,
        },
        {
            .name = "a new move after it in another language",
            .set = [](BattleGame& game){ game.evolves = true; game.english = false; },
            .events = easy,
        },
        {
            .name = "a new move while pressing",
            .set = [](BattleGame& game){
                game.learns = true;
                game.battle_plan.style = StoryBattleStyle::PRESS;
                game.battle_plan.move = 2;
                game.foes = {{"obstagoon"}, {"drednaw"}};
            },
            .events = "tauros 2, tauros 2, tauros 2, tauros 2, tauros 3, tauros 3, won",
        },
    });
}

//  The question comes up by itself after its text, and the picture of it is late: a
//  press for that text may not give up an old move. Nor may one that gets lost.
UnitTestResult check_new_moves(CancellableScope& scope){
    struct Case{
        const char* name;
        StoryBattleStyle style;
        bool english;
        bool after_dark;
        size_t learners;
        bool asks_twice;
        Milliseconds deaf;
    };
    std::vector<Case> cases;
    for (const StoryBattleStyle style : {StoryBattleStyle::CHOOSE, StoryBattleStyle::PRESS}){
        for (const bool english : {true, false}){
            const char* const name = style == StoryBattleStyle::CHOOSE
                ? (english ? "choosing in English" : "choosing in another language")
                : (english ? "pressing in English" : "pressing in another language");
            for (const bool after_dark : {false, true}){
                for (const size_t learners : {1, 3}){
                    for (const bool asks_twice : {true, false}){
                        for (const Milliseconds deaf : {0ms, 100ms, 300ms}){
                            cases.push_back({name, style, english, after_dark, learners, asks_twice, deaf});
                        }
                    }
                }
            }
        }
    }
    for (const Case& test : cases){
        for (Milliseconds prints = 400ms; prints <= 1400ms; prints += 50ms){
            BattleGame game(scope);
            game.battle_plan = StoryBattlePlan{.style = test.style, .move = 0, .change_move = true};
            game.party = {{"tauros"}, {"slowpoke"}};
            game.foes = {{"obstagoon", 0.1}, {"haunter", 0.1}};
            game.damage = [](const std::string&, size_t, const std::string&){ return 1; };
            (test.after_dark ? game.evolves : game.learns) = true;
            game.english = test.english;
            game.learners = test.learners;
            game.asks_twice = test.asks_twice;
            game.prints = prints;
            game.deaf = test.deaf;
            game.late = 120ms;
            game.reading = 80ms;
            game.start_fight();
            const StoryResult result = mash_story(game, StoryMash{});
            if (result || game.has("forgot") || game.has("did not evolve") || game.showing != Showing::WORLD){
                return std::format(
                    "{}{}, {} of them, asks {}, text of {} ms, {} ms without buttons: {}, {}",
                    test.name, test.after_dark ? " after the battle" : "", test.learners, test.asks_twice ? "twice" : "once",
                    prints.count(), test.deaf.count(), text_of(result), game.story()
                );
            }
        }
    }
    return true;
}

UnitTestResult check_faints(CancellableScope& scope){
    return run_battles(scope, {
        {
            .name = "the best one comes in",
            .set = [](BattleGame& game){ game.party[0].hp = 0.05; game.foes = {{"drednaw"}}; },
            .events = "tauros 1, in jolteon, jolteon 0, won",
        },
        {
            .name = "without names the next one",
            .set = [](BattleGame& game){ game.reads = false; game.party[0].hp = 0.05; game.foes = {{"slowbro"}}; },
            .events = "tauros 0, in slowpoke, slowpoke 0, slowpoke 0, slowpoke 0, won",
        },
        {
            .name = "not one who fainted before",
            .set = [](BattleGame& game){ game.party[0].hp = 0.05; game.party[4].hp = 0; game.foes = {{"drednaw"}}; },
            .events = "tauros 1, in charmeleon, charmeleon 1, charmeleon 1, charmeleon 1, charmeleon 1, won",
        },
        {
            .name = "a list that is not known",
            .set = [](BattleGame& game){ game.hides_party = true; game.party[0].hp = 0.05; game.foes = {{"drednaw"}}; },
            .events = "tauros 1, in slowpoke, slowpoke 0, slowpoke 0, slowpoke 0, won",
        },
        {
            .name = "all of them",
            .set = [](BattleGame& game){
                game.party = {{"tauros"}, {"jolteon"}};
                game.hits = [](const std::string&, const std::string&){ return 1; };
            },
            .result = "battle_lost",
            .events = "tauros 2, in jolteon, jolteon 0, jolteon 2, lost",
            .end = StoryBattleEnd::LOST,
        },
    });
}

UnitTestResult check_dynamax(CancellableScope& scope){
    auto leader = [](BattleGame& game){
        game.offers_dynamax = true;
        game.foes = {{"obstagoon"}, {"drednaw"}};
    };
    return run_battles(scope, {
        {
            .name = "at the last one",
            .set = leader,
            .events = "tauros 2, tauros 2, Dynamax, tauros 1, tauros 1, tauros 1, tauros 1, won",
        },
        {
            .name = "at once",
            .set = [&](BattleGame& game){ leader(game); game.battle_plan.dynamax_at_once = true; },
            .events = "Dynamax, tauros 2, tauros 2, tauros 1, tauros 1, tauros 1, tauros 1, won",
        },
        {
            .name = "our last one",
            .set = [&](BattleGame& game){ leader(game); game.party = {{"jolteon"}}; },
            .events = "Dynamax, jolteon 0, jolteon 0, jolteon 0, jolteon 0, jolteon 0, jolteon 0, won",
        },
        {
            .name = "not on one who does little to it",
            .set = [&](BattleGame& game){
                leader(game);
                game.party = {{"salazzle", 0.15}, {"jolteon"}};
                game.foes = {{"coalossal"}};
            },
            .events = "salazzle 1, salazzle 1, in jolteon, Dynamax, jolteon 0, jolteon 0, won",
        },
        {
            .name = "where the game does not offer it",
            .set = [](BattleGame& game){ game.battle_plan.dynamax_at_once = true; game.foes = {{"obstagoon"}}; },
            .events = "tauros 2, tauros 2, won",
        },
    });
}

UnitTestResult check_lost_track(CancellableScope& scope){
    return run_battles(scope, {
        {
            .name = "once",
            .set = [](BattleGame& game){ game.strange_after = 1; game.foes = {{"haunter"}}; },
            .events = "tauros 3, tauros 3, won",
        },
        {
            .name = "two on each side",
            .set = [](BattleGame& game){ game.two_on_a_side = true; game.foes = {{"drednaw"}}; },
            .events = "tauros 0, tauros 0, tauros 0, tauros 0, tauros 1, tauros 1, won",
        },
        {
            .name = "two on each side, and nobody saw it",
            .set = [](BattleGame& game){ game.two_on_a_side = true; game.sees_two = false; game.foes = {{"drednaw"}}; },
            .events = "tauros 1, tauros 1, tauros 0, tauros 0, tauros 0, tauros 0, won",
        },
    });
}


//
//  The next try
//

UnitTestResult check_battle_plans(CancellableScope&){
    constexpr StoryBattleStyle PRESS = StoryBattleStyle::PRESS;
    constexpr StoryBattleStyle CHOOSE = StoryBattleStyle::CHOOSE;
    struct Case{
        const char* id;
        size_t lost;
        StoryBattleStyle style;
        bool at_once;
        size_t move;
    };
    for (const Case& test : {
        Case{"01.05", 0, PRESS, false, 2},
        Case{"02.01", 0, PRESS, false, 0},
        Case{"08.04", 0, PRESS, false, 0},
        Case{"08.04", 1, CHOOSE, true, 0},
        Case{"08.04", 2, CHOOSE, false, 0},
        Case{"08.04", 3, PRESS, false, 0},
        Case{"09.01", 0, CHOOSE, false, 0},
        Case{"09.01", 1, CHOOSE, true, 0},
        Case{"09.01", 2, PRESS, false, 0},
        Case{"12.03", 3, CHOOSE, false, 0},
    }){
        const StoryBattlePlan plan = story_battle_plan(test.id, test.lost);
        if (plan.style != test.style || plan.dynamax_at_once != test.at_once || plan.move != test.move || plan.lost != test.lost){
            return std::format("{} after {} lost ones", test.id, test.lost);
        }
    }
    return true;
}

//  Opal's pitch: a text, and the battle after it.
class LeaderWins : public MadeUpGame{
public:
    LeaderWins(CancellableScope& scope)
        : MadeUpGame(scope)
    {
        loses = true;
    }
    void again(){
        x = 0;
        y = 0;
        triggers = {{-1000, 3000, 1000, 3100, Showing::TEXT, 3}};
        m_started = false;
    }
protected:
    virtual void pass(Milliseconds duration) override{
        MadeUpGame::pass(duration);
        if (!m_started && !triggers.empty() && triggers[0].used && showing == Showing::WORLD){
            m_started = true;
            start_battle(3);
        }
    }
private:
    bool m_started = false;
};

//  A checkpoint that loses its battle, again and again.
UnitTestResult check_second_try(CancellableScope& scope){
    LeaderWins game(scope);
    const SwShStoryHooks hooks{.backend = &game};
    std::vector<Pokemon::StoryCheckpoint> checkpoints = load_swsh_story(hooks);
    const auto found = std::find_if(checkpoints.begin(), checkpoints.end(), [](const Pokemon::StoryCheckpoint& checkpoint){
        return checkpoint.id == "08.04";
    });
    if (found == checkpoints.end()){
        return "there is no 08.04";
    }
    std::string styles;
    for (size_t c = 0; c < 4; c++){
        game.again();
        Pokemon::RunState state;
        StoryResult result;
        for (Pokemon::StoryStep& step : found->steps){
            result = step.run(game, state);
            if (result){
                break;
            }
        }
        if (code_of(result) != "battle_lost"){
            return std::format("try {}: {}", c + 1, text_of(result));
        }
        styles += game.battle_plan.style == StoryBattleStyle::PRESS ? "P" : game.battle_plan.dynamax_at_once ? "D" : "C";
    }
    if (styles != "PDCP" || game.battles_lost != std::map<std::string, size_t>{{"08.04", 4}}){
        return styles;
    }

    //  What the plan of a checkpoint asks for.
    Pokemon::StoryActions actions = swsh_story_actions(hooks);
    auto style = [&](const char* args, size_t lost){
        game.battle_plan = story_battle_plan("09.02", lost);
        const JsonValue json = parse_json(args);
        Pokemon::RunState state;
        actions.at("battle_style")(json.to_object_throw())(game, state);
        return game.battle_plan;
    };
    for (size_t lost = 0; lost < 5; lost++){
        const StoryBattlePlan press = style(R"({"style": "press"})", lost);
        if (press.style != StoryBattleStyle::PRESS || press.dynamax_at_once || press.move != lost % 4 || !press.change_move){
            return std::format("press after {} lost ones", lost);
        }
        const StoryBattlePlan choose = style(R"({"style": "choose"})", lost);
        if ((choose.style == StoryBattleStyle::CHOOSE) != (lost % 3 != 2) || choose.dynamax_at_once != (lost % 3 == 1)){
            return std::format("choose after {} lost ones", lost);
        }
    }
    return true;
}


//
//  Real pictures
//

UnitTestResult check_fighters_frames(CancellableScope&){
    struct Case{
        std::string file;
        std::string own;
        std::string foe;
        std::optional<size_t> own_left;
        std::optional<size_t> foe_left;
    };
    const std::optional<std::string> menus = frames_folder("menus");
    const std::optional<std::string> trainers = frames_folder("y_comm");
    if (!menus || !trainers){
        return UnitTestResult(UnitTestResult::SKIPPED, "the frames are not in CommandLineTests");
    }
    if (!OCR::ocr_language_available(Language::English)){
        return UnitTestResult(UnitTestResult::SKIPPED, "there is no OCR for English");
    }
    std::string wrong;
    for (const Case& test : {
        Case{*menus + "battle-menu.jpg", "sobble", "skwovet", 1, std::nullopt},
        Case{*trainers + "not-battle-menu.jpg", "starmie", "delibird", 3, 1},
    }){
        const ImageRGB32 frame = load_test_image(test.file);
        const StoryFighters read = read_story_fighters(global_logger_command_line(), Language::English, frame);
        if (read.own != test.own || read.foe != test.foe || read.own_left != test.own_left ||
            read.foe_left != test.foe_left || read.double_battle
        ){
            wrong += std::format(
                "{}: {} ({} left) against {} ({} left), double {}\n", test.file, read.own, read.own_left.value_or(0),
                read.foe, read.foe_left.value_or(0), read.double_battle
            );
        }
    }
    const std::string party = "PokemonSwSh/PartyMenuDetector/party-menu-1.png";
    if (std::filesystem::exists(UNIT_TEST_RESOURCE_PATH() + party)){
        const std::string name = read_story_party_name(
            global_logger_command_line(), Language::English, load_test_image(party), 0
        );
        if (name != "volcarona"){
            wrong += std::format("{}: \"{}\"\n", party, name);
        }
    }

    //  Two that have the same name in these languages.
    const ImageRGB32 frame = load_test_image(*trainers + "not-battle-menu.jpg");
    for (Language language : {Language::Spanish, Language::Italian}){
        if (!OCR::ocr_language_available(language)){
            continue;
        }
        const StoryFighters read = read_story_fighters(global_logger_command_line(), language, frame);
        if (read.own != "starmie" || read.foe != "delibird"){
            wrong += std::format("{}: {} against {}\n", language_data(language).name, read.own, read.foe);
        }
    }
    //  A language that nobody can read is no problem.
    if (const StoryFighters read = read_story_fighters(global_logger_command_line(), Language::None, frame);
        !read.own.empty() || !read.foe.empty() || read.own_left != 3
    ){
        wrong += "no language: something else than no names\n";
    }
    return wrong.empty() ? UnitTestResult(true) : UnitTestResult(wrong);
}

//  Its HP bar with the name once more, so far to the right. The real screen of a
//  double battle is not known: this is what the reader looks for.
void draw_again(ImageRGB32& frame, const ImageViewRGB32& from, int x, int y, int w, int h, int right){
    const double scale = (double)frame.width() / 1920;
    for (int row = 0; row < (int)(h * scale); row++){
        for (int column = 0; column < (int)(w * scale); column++){
            const size_t at_x = (size_t)(x * scale) + (size_t)column;
            const size_t at_y = (size_t)(y * scale) + (size_t)row;
            frame.pixel((size_t)((int)at_x + (int)(right * scale)), at_y) = from.pixel(at_x, at_y);
        }
    }
}

UnitTestResult check_double_frames(CancellableScope&){
    const std::optional<std::string> menus = frames_folder("menus");
    if (!menus){
        return UnitTestResult(UnitTestResult::SKIPPED, "the frames are not in CommandLineTests");
    }
    const ImageRGB32 single = load_test_image(*menus + "battle-menu.jpg");
    ImageRGB32 foes = single.copy();
    draw_again(foes, single, 1450, 34, 430, 92, -450);
    ImageRGB32 own = single.copy();
    draw_again(own, single, 0, 926, 430, 90, 470);
    if (!shows_double_battle(foes) || !shows_double_battle(own) || shows_double_battle(single)){
        return std::format(
            "two opponents {}, two of our own {}, one each {}",
            shows_double_battle(foes), shows_double_battle(own), shows_double_battle(single)
        );
    }
    return true;
}

//  None of the real pictures has two on a side.
UnitTestResult check_single_frames(CancellableScope&){
    std::string wrong;
    size_t frames = 0;
    for (const char* folder : {"menus", "y_comm", "pens"}){
        const std::optional<std::string> path = frames_folder(folder);
        if (!path){
            continue;
        }
        for (const std::string& name : files_in(*path)){
            frames++;
            if (shows_double_battle(load_test_image(*path + name))){
                wrong += *path + name + "\n";
            }
        }
    }
    if (frames == 0){
        return UnitTestResult(UnitTestResult::SKIPPED, "the frames are not in CommandLineTests");
    }
    return wrong.empty() ? UnitTestResult(true) : UnitTestResult("two on a side: " + wrong);
}


}   //  namespace


void add_tests_AutoStoryBattle(UnitTestDatabase& database){
    database.add<Test>("what the moves are worth", check_move_choice);
    database.add<Test>("who stands well against whom", check_matchup);
    database.add<Test>("the questions of a battle", check_answers);
    database.add<Test>("the texts at the end of a battle", check_end_texts);
    database.add<Test>("a battle with chosen moves", check_chosen_battles);
    database.add<Test>("a new move does not take the place of an old one", check_new_moves);
    database.add<Test>("the next one after a faint", check_faints);
    database.add<Test>("when to Dynamax", check_dynamax);
    database.add<Test>("a battle that is lost sight of", check_lost_track);
    database.add<Test>("how the battles are fought", check_battle_plans);
    database.add<Test>("another way after a lost battle", check_second_try);
    database.add<Test>("frames with who fights", check_fighters_frames);
    database.add<Test>("frames with one on each side", check_single_frames);
    database.add<Test>("a drawn double battle", check_double_frames);
}



}
}
}
