/*  PokemonSwSh Battles: tests
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The battles are played in a made-up game here, from the desk to the desk. The
 *  readers are held to real pictures where there are any, and to pictures that
 *  are drawn here from the game's arrow.
 *
 */

#include <algorithm>
#include <cmath>
#include <deque>
#include <format>
#include <functional>
#include <set>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/GlobalAutoPaths.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "CommonFramework/VideoPipeline/VideoOverlay.h"
#include "Tests/ImageUnitTest.h"
#include "Tests/TestUtils.h"
#include "VideoGames/PokemonSwSh/Programs/AutoStory/PokemonSwSh_AutoStory_MadeUpGame.h"
#include "PokemonSwSh_BattleRunner.h"
#include "PokemonSwSh_BattleScreens.h"
#include "PokemonSwSh_Battles_Tests.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{

using namespace std::chrono_literals;


namespace{


//
//  A made-up game
//

struct MadeUpBattle{
    //  The Pokemon of the opponent, and what each move takes from one of them.
    size_t foes = 2;
    std::array<double, BATTLE_MOVES> damage{0.5, 0.5, 0.5, 0.5};
    BattleMoves info{};
    //  What the opponent takes from the own Pokemon each turn.
    double own_damage = 0.1;
    std::set<size_t> refused = {};
    //  A refused move closes the list too.
    bool back_to_menu = false;
    bool offers_dynamax = true;
    //  The turn in which the screen goes dark for a moment, before the hit.
    size_t dark_turn = 0;
    //  A flash after each Pokemon of the opponent that faints, like the last one of
    //  a Dynamaxed Pokemon.
    bool flashes = false;
    //  A question whether to forget a move, and whether that is sure, after a
    //  Pokemon of the opponent fainted.
    bool asks_to_forget = false;
};

enum class MadeUpPlace{
    DESK,
    //  The list of the own Pokemon before the battle, and what opens on one.
    TEAM,
    TEAM_LIST,
    TEAM_OK,
    MENU,
    GIVE_UP,
    MOVES,
    DYNAMAX_BUTTON,
    PARTY,
    PARTY_LIST,
    FORGET,
    FORGET_SURE,
    GO_ON,
    SHOP,
    NOTHING,
};

//  Something that shows for a while, or until A or B.
struct MadeUpShot{
    BattleScene scene;
    Milliseconds duration;
    bool needs_button = false;
    std::string text = {};
    bool talk = false;
    //  Negative: the bars do not show.
    double own_hp = -1;
    double opponent_hp = -1;
};

struct UsedMove{
    size_t pokemon;
    size_t move;
    bool dynamaxed;
    bool operator==(const UsedMove&) const = default;
};

class MadeUpGame : public BattleDriver{
public:
    std::vector<MadeUpBattle> battles;
    //  Battles until the player is back at the desk, also when they win.
    size_t stretch = 10;
    size_t team = 3;
    //  What the winner gets: nothing in the Battle Tower.
    std::vector<uint32_t> prizes;
    bool asks_to_go_on = true;
    //  What the loser pays, and what else the battle says.
    std::string loss_text;
    std::string battle_text;
    //  The people outside of the battles have the white text box.
    bool white_talk = false;
    bool has_team_choice = true;
    bool opens_team_list = true;
    //  The program has to go there first.
    size_t steps_to_desk = 0;
    //  The desk never starts a battle.
    bool closed = false;
    //  A shop instead of the desk, which asks again after each thing it sold.
    bool shop = false;
    //  The icon of the desk does not read.
    bool desk_is_unknown = false;
    std::string shop_text;
    //  The list of the Pokemon looks other than known, and the HP bars too.
    bool unknown_party = false;
    bool unknown_hp = false;
    bool unknown_party_hp = false;
    //  The battle menu looks other than known from this turn on, and Down on its
    //  last row stays there.
    size_t unknown_menu_from = 0;
    bool reads_labels = true;

    MadeUpPlace place = MadeUpPlace::DESK;
    size_t won = 0;
    size_t lost = 0;
    size_t gave_up = 0;
    size_t forgot = 0;
    size_t bought = 0;
    size_t refusals = 0;
    std::vector<UsedMove> moves;
    std::vector<size_t> chosen;
    std::vector<std::string> lines;

    //  In the middle of a battle.
    void start_in_battle(){
        chosen = {0, 1, 2, 3, 4, 5};
        chosen.resize(team);
        begin_battle();
        m_shots.clear();
    }
    void faint(size_t pokemon){
        m_own_hp[pokemon] = 0;
    }
    Milliseconds time() const{
        return m_now;
    }

    virtual BattleView look() override{
        pass(20ms);
        BattleView ret;
        if (!m_shots.empty()){
            ret.scene = m_shots.front().scene;
            ret.talk = m_shots.front().talk;
            if (!unknown_hp){
                ret.own_hp = m_shots.front().own_hp;
                ret.opponent_hp = m_shots.front().opponent_hp;
            }
            return ret;
        }
        ret.row = m_row;
        const bool hp_bars = place == MadeUpPlace::MENU || place == MadeUpPlace::MOVES;
        if (hp_bars && !unknown_hp){
            ret.own_hp = m_own_hp[m_order[0]];
            ret.opponent_hp = m_foe_hp;
        }
        switch (place){
        case MadeUpPlace::DESK:
            ret.scene = desk_is_unknown ? BattleScene::OTHER : BattleScene::LOBBY;
            break;
        case MadeUpPlace::TEAM:
            ret.scene = BattleScene::PARTY;
            break;
        case MadeUpPlace::TEAM_LIST:
        case MadeUpPlace::PARTY_LIST:
            ret.scene = unknown_party ? BattleScene::OTHER : BattleScene::CHOICE;
            break;
        case MadeUpPlace::TEAM_OK:
        case MadeUpPlace::DYNAMAX_BUTTON:
        case MadeUpPlace::NOTHING:
            break;
        case MadeUpPlace::MENU:
            if (unknown_menu_from > 0 && m_turn + 1 >= unknown_menu_from){
                return BattleView();
            }
            ret.scene = BattleScene::MENU;
            ret.rows = 3;
            break;
        case MadeUpPlace::MOVES:
            ret.scene = BattleScene::MOVES;
            ret.rows = 4;
            break;
        case MadeUpPlace::PARTY:
            if (unknown_party){
                break;
            }
            ret.scene = BattleScene::PARTY;
            for (size_t c = 0; !unknown_party_hp && c < m_order.size(); c++){
                ret.party_hp[c] = m_own_hp[m_order[c]];
            }
            break;
        case MadeUpPlace::GIVE_UP:
        case MadeUpPlace::FORGET:
        case MadeUpPlace::FORGET_SURE:
        case MadeUpPlace::GO_ON:
        case MadeUpPlace::SHOP:
            ret.scene = BattleScene::QUESTION;
            break;
        }
        return ret;
    }
    virtual BattleMoves read_moves() override{
        pass(400ms);
        BattleMoves ret = battle().info;
        if (!reads_labels){
            for (BattleMoveInfo& move : ret){
                move = BattleMoveInfo();
            }
        }
        return ret;
    }
    virtual std::string read_text() override{
        if (!m_shots.empty()){
            return m_shots.front().text;
        }
        return place == MadeUpPlace::SHOP ? shop_text : "";
    }
    virtual void press(Button button, Milliseconds release) override{
        pass(40ms);
        if (!m_shots.empty()){
            if (m_shots.front().scene == BattleScene::TEXT && (button == BUTTON_A || button == BUTTON_B)){
                next_shot();
            }
        }else if (button == BUTTON_A){
            on_a();
        }else if (button == BUTTON_B){
            on_b();
        }
        pass(40ms + release);
    }
    virtual void dpad(DpadPosition direction, Milliseconds release) override{
        pass(40ms);
        if (m_shots.empty()){
            on_dpad(direction);
        }
        pass(40ms + release);
    }
    virtual void step_to_desk() override{
        if (m_shots.empty() && place == MadeUpPlace::DESK && steps_to_desk > 0){
            steps_to_desk--;
        }
        pass(1000ms);
    }
    virtual void wait(Milliseconds duration) override{
        pass(duration);
    }
    virtual WallClock now() override{
        return WallClock::min() + m_now;
    }
    virtual void log(std::string_view line) override{
        lines.emplace_back(line);
    }

private:
    const MadeUpBattle& battle() const{
        return battles[std::min(m_battle, battles.size() - 1)];
    }

    void show(const MadeUpShot& shot){
        if (m_shots.empty()){
            m_shot_until = m_now + shot.duration;
        }
        m_shots.push_back(shot);
    }
    void next_shot(){
        m_shots.pop_front();
        if (!m_shots.empty()){
            m_shot_until = m_now + m_shots.front().duration;
        }
    }
    void pass(Milliseconds duration){
        m_now += duration;
        while (!m_shots.empty() && !m_shots.front().needs_button && m_now >= m_shot_until){
            const Milliseconds at = m_shot_until;
            m_shots.pop_front();
            if (!m_shots.empty()){
                m_shot_until = at + m_shots.front().duration;
            }
        }
    }
    void show_in_battle(BattleScene scene, Milliseconds duration, bool hp_bars){
        show({
            .scene = scene, .duration = duration,
            .own_hp = hp_bars ? m_own_hp[m_order[0]] : -1,
            .opponent_hp = hp_bars ? m_foe_hp : -1,
        });
    }
    void show_text(bool hp_bars = false){
        show_in_battle(BattleScene::TEXT, 1200ms, hp_bars);
    }
    //  In the text box of a battle, until a button is pressed.
    void show_line(const std::string& text = ""){
        show({.scene = BattleScene::TEXT, .duration = 0ms, .needs_button = true, .text = text});
    }
    void show_talk(){
        show({.scene = BattleScene::TEXT, .duration = 0ms, .needs_button = true, .talk = white_talk});
    }
    void show_dark(){
        show({.scene = BattleScene::FADE, .duration = 800ms});
    }
    void show_scene(Milliseconds duration, bool hp_bars = false){
        show_in_battle(BattleScene::OTHER, duration, hp_bars);
    }

    void begin_battle(){
        m_own_hp.assign(team, 1);
        m_order.clear();
        for (size_t c = 0; c < team; c++){
            m_order.push_back(c);
        }
        m_foe_hp = 1;
        m_foes_left = battle().foes;
        m_turn = 0;
        m_dynamax_left = 0;
        m_dynamax_used = false;
        m_dynamax_picked = false;
        m_move_row = 0;
        show_dark();
        show_scene(20000ms);
        place = MadeUpPlace::MENU;
        m_row = 0;
    }
    void end_battle(bool win){
        m_battle++;
        m_in_stretch++;
        show_text();
        (win ? won : lost)++;
        if (win && !prizes.empty()){
            //  The first press shows the rest of the text.
            const std::string text = std::format("You got {} for winning!", prizes[(won - 1) % prizes.size()]);
            show_line(text);
            show_line(text);
        }
        if (!win && !loss_text.empty()){
            show_line(loss_text);
        }
        show_dark();
        show_talk();
        if (!win || m_in_stretch >= stretch){
            place = MadeUpPlace::DESK;
            m_in_stretch = 0;
            chosen.clear();
        }else if (asks_to_go_on){
            place = MadeUpPlace::GO_ON;
        }else{
            begin_battle();
        }
        m_row = 0;
    }

    //  The turn, once the move is taken.
    void play_turn(size_t move){
        m_turn++;
        moves.emplace_back(UsedMove{m_order[0], move, m_dynamax_picked || m_dynamax_left > 0});
        if (m_dynamax_picked){
            m_dynamax_picked = false;
            m_dynamax_used = true;
            m_dynamax_left = 3;
        }
        if (m_dynamax_left > 0){
            m_dynamax_left--;
        }
        show_text(true);
        if (m_turn == battle().dark_turn){
            show_dark();
        }
        m_foe_hp = std::max(0., m_foe_hp - battle().damage[move]);
        if (m_foe_hp < 0.001){
            m_foe_hp = 0;
        }
        show_scene(1500ms, true);
        show_text(true);
        place = MadeUpPlace::MENU;
        m_row = 0;
        if (m_foe_hp == 0){
            if (--m_foes_left == 0){
                end_battle(true);
                return;
            }
            m_foe_hp = 1;
            if (battle().flashes){
                show_dark();
                show_text();
            }
            if (!battle_text.empty()){
                show_line(battle_text);
            }
            show_scene(2500ms);
            if (battle().asks_to_forget){
                place = MadeUpPlace::FORGET;
            }
            return;
        }
        double& own = m_own_hp[m_order[0]];
        show_text(true);
        own = std::max(0., own - battle().own_damage);
        if (own < 0.001){
            own = 0;
        }
        show_scene(1500ms, true);
        if (own == 0){
            show_text(true);
            const bool one_left = std::any_of(m_own_hp.begin(), m_own_hp.end(), [](double hp){ return hp > 0; });
            if (!one_left){
                end_battle(false);
                return;
            }
            place = MadeUpPlace::PARTY;
        }
    }

    void on_a(){
        switch (place){
        case MadeUpPlace::DESK:
            if (steps_to_desk > 0){
                return;
            }
            show_talk();
            if (closed){
                return;
            }
            if (shop){
                place = MadeUpPlace::SHOP;
                return;
            }
            show_talk();
            chosen.clear();
            m_row = 0;
            if (has_team_choice){
                place = MadeUpPlace::TEAM;
            }else{
                begin_battle();
            }
            return;
        case MadeUpPlace::TEAM:
            if (opens_team_list){
                place = MadeUpPlace::TEAM_LIST;
            }else{
                choose();
            }
            return;
        case MadeUpPlace::TEAM_LIST:
            choose();
            return;
        case MadeUpPlace::TEAM_OK:
            begin_battle();
            return;
        case MadeUpPlace::MENU:
            place = m_row == 0 ? MadeUpPlace::MOVES : m_row == 1 ? MadeUpPlace::PARTY : MadeUpPlace::GIVE_UP;
            m_row = place == MadeUpPlace::MOVES ? m_move_row : 0;
            return;
        case MadeUpPlace::GIVE_UP:
            gave_up++;
            end_battle(false);
            return;
        case MadeUpPlace::MOVES:
            m_move_row = m_row;
            if (battle().refused.contains(m_row) || battle().info[m_row].pp == 0){
                refusals++;
                show_line();
                if (battle().back_to_menu){
                    place = MadeUpPlace::MENU;
                    m_dynamax_picked = false;
                    m_row = 0;
                }
                return;
            }
            play_turn(m_row);
            return;
        case MadeUpPlace::DYNAMAX_BUTTON:
            m_dynamax_picked = !m_dynamax_picked;
            place = MadeUpPlace::MOVES;
            m_row = m_move_row;
            return;
        case MadeUpPlace::PARTY:
            place = MadeUpPlace::PARTY_LIST;
            return;
        case MadeUpPlace::PARTY_LIST:
            place = MadeUpPlace::PARTY;
            if (m_row == 0 || m_row >= m_order.size() || m_own_hp[m_order[m_row]] == 0){
                show_line();
                return;
            }
            std::swap(m_order[0], m_order[m_row]);
            m_dynamax_left = 0;
            place = MadeUpPlace::MENU;
            m_row = 0;
            show_scene(2000ms);
            return;
        case MadeUpPlace::FORGET:
            forgot++;
            place = MadeUpPlace::MENU;
            return;
        case MadeUpPlace::FORGET_SURE:
            place = MadeUpPlace::MENU;
            show_text();
            return;
        case MadeUpPlace::GO_ON:
            begin_battle();
            return;
        case MadeUpPlace::SHOP:
            bought++;
            show_talk();
            return;
        case MadeUpPlace::NOTHING:
            return;
        }
    }
    void on_b(){
        switch (place){
        case MadeUpPlace::TEAM_LIST:
            place = MadeUpPlace::TEAM;
            break;
        case MadeUpPlace::PARTY_LIST:
            place = MadeUpPlace::PARTY;
            break;
        case MadeUpPlace::MENU:
            //  To Run, as in a battle against a wild Pokemon.
            m_row = 2;
            break;
        case MadeUpPlace::GIVE_UP:
            place = MadeUpPlace::MENU;
            m_row = 2;
            break;
        case MadeUpPlace::MOVES:
        case MadeUpPlace::DYNAMAX_BUTTON:
            place = MadeUpPlace::MENU;
            m_dynamax_picked = false;
            m_row = 0;
            break;
        case MadeUpPlace::PARTY:
            if (m_own_hp[m_order[0]] > 0){
                place = MadeUpPlace::MENU;
                m_row = 0;
            }
            break;
        case MadeUpPlace::FORGET:
            place = MadeUpPlace::FORGET_SURE;
            break;
        case MadeUpPlace::FORGET_SURE:
            place = MadeUpPlace::FORGET;
            break;
        case MadeUpPlace::GO_ON:
            place = MadeUpPlace::DESK;
            m_in_stretch = 0;
            break;
        case MadeUpPlace::SHOP:
            place = MadeUpPlace::DESK;
            break;
        default:
            break;
        }
    }
    void on_dpad(DpadPosition direction){
        if (place == MadeUpPlace::MOVES && direction == DPAD_LEFT){
            if (battle().offers_dynamax && !m_dynamax_used){
                m_move_row = m_row;
                place = MadeUpPlace::DYNAMAX_BUTTON;
            }
            return;
        }
        const size_t rows =
            place == MadeUpPlace::MENU ? 3 :
            place == MadeUpPlace::MOVES ? BATTLE_MOVES :
            place == MadeUpPlace::TEAM ? BATTLE_PARTY :
            place == MadeUpPlace::PARTY ? m_order.size() :
            1;
        if (place == MadeUpPlace::MENU && unknown_menu_from > 0 && direction == DPAD_DOWN && m_row + 1 == rows){
            return;
        }
        if (direction == DPAD_DOWN){
            m_row = (m_row + 1) % rows;
        }else if (direction == DPAD_UP){
            m_row = (m_row + rows - 1) % rows;
        }
    }
    void choose(){
        place = MadeUpPlace::TEAM;
        if (std::find(chosen.begin(), chosen.end(), m_row) == chosen.end()){
            chosen.push_back(m_row);
        }
        if (chosen.size() == team){
            place = MadeUpPlace::TEAM_OK;
        }
    }

    Milliseconds m_now = 0ms;
    Milliseconds m_shot_until = 0ms;
    std::deque<MadeUpShot> m_shots;

    size_t m_row = 0;
    size_t m_move_row = 0;
    size_t m_battle = 0;
    size_t m_in_stretch = 0;

    std::vector<double> m_own_hp;
    std::vector<size_t> m_order;
    double m_foe_hp = 1;
    size_t m_foes_left = 1;
    size_t m_turn = 0;
    size_t m_dynamax_left = 0;
    bool m_dynamax_used = false;
    bool m_dynamax_picked = false;
};


//  Counts, and stops after so many battles or at the desk after so many.
class Counter : public BattleListener{
public:
    size_t stop_after = 1;
    bool stop_at_desk = false;

    size_t started = 0;
    std::vector<BattleEnd> ends;
    std::vector<uint32_t> money;
    size_t desks = 0;

    virtual void on_battle_start() override{
        started++;
    }
    virtual bool on_battle_end(BattleEnd end, bool) override{
        ends.push_back(end);
        return stop_at_desk || ends.size() < stop_after;
    }
    virtual bool on_desk(size_t battles) override{
        desks += battles > 0;
        return !stop_at_desk || ends.size() < stop_after;
    }
    virtual void on_money(uint32_t amount) override{
        money.push_back(amount);
    }

    std::string text() const{
        std::string ret;
        for (BattleEnd end : ends){
            ret += end == BattleEnd::WON ? 'W' : end == BattleEnd::LOST ? 'L' : '?';
        }
        return ret;
    }
};

std::string moves_text(const MadeUpGame& game){
    std::string ret;
    for (const UsedMove& move : game.moves){
        ret += std::format("{}{}{} ", move.pokemon + 1, (char)('a' + move.move), move.dynamaxed ? "!" : "");
    }
    return ret;
}

UnitTestResult play(
    MadeUpGame& game, Counter& counter, const BattlePlan& plan,
    const std::string& ends, const std::string& moves, const std::string& failure = ""
){
    const std::optional<std::string> result = BattleRunner(game, counter, plan).run();
    std::string wrong;
    if (failure.empty() ? result.has_value() : result.value_or("").find(failure) == std::string::npos){
        wrong += std::format("It said: {}\n", result.value_or("(nothing)"));
    }
    if (counter.text() != ends){
        wrong += std::format("Ends: {} instead of {}\n", counter.text(), ends);
    }
    if (!moves.empty() && moves_text(game) != moves){
        wrong += std::format("Moves: {} instead of {}\n", moves_text(game), moves);
    }
    if (game.gave_up > 0 || game.forgot > 0){
        wrong += std::format("Gave up {}, forgot {}\n", game.gave_up, game.forgot);
    }
    if (wrong.empty()){
        return true;
    }
    for (const std::string& line : game.lines){
        wrong += "    " + line + "\n";
    }
    return wrong;
}

BattlePlan plan_of(std::vector<BattlePokemonPlan> team){
    return BattlePlan{.team = std::move(team), .choose_team = true};
}
BattlePlan plain_plan(size_t team = 3){
    return plan_of(std::vector<BattlePokemonPlan>(team));
}


//
//  Battles
//

UnitTestResult check_tower(CancellableScope&){
    MadeUpGame game;
    game.battles = {{}};
    game.stretch = 3;
    Counter counter;
    counter.stop_after = 7;
    UnitTestResult result = play(game, counter, plain_plan(), "WWWWWWW", "");
    if (result.result != UnitTestResult::PASSED){
        return result;
    }
    if (game.won != 7 || counter.started != 7 || counter.desks != 2){
        return std::format("{} won, {} started, {} times at the desk", game.won, counter.started, counter.desks);
    }
    return true;
}

UnitTestResult check_team_choice(CancellableScope&){
    for (const bool list : {false, true}){
        MadeUpGame game;
        game.battles = {{}};
        game.opens_team_list = list;
        class Peek : public Counter{
        public:
            Peek(const MadeUpGame& p_game) : game(p_game){}
            virtual void on_battle_start() override{
                chosen = game.chosen;
            }
            const MadeUpGame& game;
            std::vector<size_t> chosen;
        } peek(game);
        const UnitTestResult result = play(game, peek, plain_plan(), "W", "");
        if (result.result != UnitTestResult::PASSED){
            return result;
        }
        if (peek.chosen != std::vector<size_t>{0, 1, 2}){
            return std::format("chose {} of them wrong", peek.chosen.size());
        }
    }
    return true;
}

//  The desk is some steps away.
UnitTestResult check_steps(CancellableScope&){
    MadeUpGame game;
    game.battles = {{}};
    game.steps_to_desk = 3;
    MadeUpGame still = game;
    Counter counter;
    BattlePlan plan = plain_plan();
    plan.walk_to_desk = true;
    const UnitTestResult result = play(game, counter, plan, "W", "1a 1a 1a 1a ");
    if (result.result != UnitTestResult::PASSED){
        return result;
    }
    Counter still_counter;
    return play(still, still_counter, plain_plan(), "", "", "No battle starts");
}

UnitTestResult check_closed_desk(CancellableScope&){
    MadeUpGame game;
    game.battles = {{}};
    game.closed = true;
    Counter counter;
    const UnitTestResult result = play(game, counter, plain_plan(), "", "", "No battle starts");
    if (result.result == UnitTestResult::PASSED && game.time() > 3min){
        return std::format("it took {} s", game.time().count() / 1000);
    }
    return result;
}

//  The first answer buys something in a shop: not for long.
UnitTestResult check_shop(CancellableScope&){
    for (const bool reads : {false, true}){
        MadeUpGame game;
        game.battles = {{}};
        game.shop = true;
        game.shop_text = reads ? "That will be 25 BP.\nIs that all right?" : "";
        game.has_team_choice = false;
        Counter counter;
        const UnitTestResult result = play(
            game, counter, plain_plan(), "", "",
            reads ? "sells things for BP" : "Only questions and no battle"
        );
        if (result.result != UnitTestResult::PASSED){
            return result;
        }
        if (game.bought > (reads ? 0 : 15)){
            return std::format("it bought {} times", game.bought);
        }
    }
    return true;
}

//  Two that cannot hurt each other.
UnitTestResult check_endless(CancellableScope&){
    MadeUpGame game;
    game.battles = {{.damage = {0, 0, 0, 0}, .own_damage = 0}};
    game.start_in_battle();
    Counter counter;
    BattlePlan plan = plain_plan();
    plan.most_turns = 20;
    const UnitTestResult result = play(game, counter, plan, "", "", "more than 20 turns");
    if (result.result == UnitTestResult::PASSED && game.moves.size() != 20){
        return std::format("{} moves", game.moves.size());
    }
    return result;
}

//  Nobody comes back from a battle that does not go on.
UnitTestResult check_stuck(CancellableScope&){
    for (const bool battle : {false, true}){
        MadeUpGame game;
        game.battles = {{}};
        if (battle){
            game.battles[0].refused = {0, 1, 2, 3};
            game.start_in_battle();
        }else{
            game.place = MadeUpPlace::NOTHING;
        }
        Counter counter;
        const UnitTestResult result = play(
            game, counter, plain_plan(), "", "",
            battle ? "none of the four moves" : "Nothing went on"
        );
        if (result.result != UnitTestResult::PASSED){
            return result;
        }
        if (game.time() > 11min){
            return std::format("it took {} s", game.time().count() / 1000);
        }
    }
    return true;
}

//  The first one faints, then the second, and the third wins. Then all three faint.
UnitTestResult check_faints(CancellableScope&){
    {
        MadeUpGame game;
        game.battles = {{.foes = 1, .damage = {0.2, 0.2, 0.2, 0.2}, .own_damage = 0.5}};
        game.start_in_battle();
        Counter counter;
        const UnitTestResult result = play(game, counter, plain_plan(), "W", "1a 1a 2a 2a 3a ");
        if (result.result != UnitTestResult::PASSED){
            return result;
        }
    }
    {
        //  Started late: the second one fainted before, and the list does not say so.
        //  The game refuses it.
        MadeUpGame game;
        game.battles = {{.foes = 1, .damage = {0.3, 0.3, 0.3, 0.3}, .own_damage = 1}};
        game.team = 4;
        game.unknown_party_hp = true;
        game.start_in_battle();
        game.faint(1);
        Counter counter;
        BattlePlan plan = plain_plan(4);
        plan.team[2].attacks = {2};
        plan.team[3].attacks = {3};
        const UnitTestResult result = play(game, counter, plan, "L", "1a 3c 4d ");
        if (result.result != UnitTestResult::PASSED){
            return result;
        }
    }
    MadeUpGame game;
    game.battles = {{.foes = 1, .damage = {0.1, 0.1, 0.1, 0.1}, .own_damage = 1}};
    game.stretch = 1;
    game.start_in_battle();
    Counter counter;
    //  The HP in the list does not read either: the ones who came in are known.
    game.unknown_party_hp = true;
    const UnitTestResult result = play(game, counter, plain_plan(), "L", "1a 2a 3a ");
    if (result.result != UnitTestResult::PASSED){
        return result;
    }
    return game.lost == 1 ? UnitTestResult(true) : UnitTestResult("not lost in the game");
}

//  After a loss it goes in again, with its team.
UnitTestResult check_after_loss(CancellableScope&){
    MadeUpGame game;
    const MadeUpBattle hard{.damage = {0.1, 0.1, 0.1, 0.1}, .own_damage = 1};
    game.battles = {hard, {}, hard, {}};
    Counter counter;
    counter.stop_after = 4;
    const UnitTestResult result = play(game, counter, plain_plan(), "LWLW", "");
    if (result.result != UnitTestResult::PASSED){
        return result;
    }
    return counter.desks == 2 ? UnitTestResult(true) : UnitTestResult(std::format("{} times at the desk", counter.desks));
}

UnitTestResult check_effects(CancellableScope&){
    MadeUpGame game;
    game.battles = {{
        .foes = 1,
        .damage = {0, 0.1, 0.5, 0.2},
        .info = {{
            {10, MoveEffect::NO_EFFECT}, {10, MoveEffect::NOT_VERY},
            {10, MoveEffect::SUPER}, {10, MoveEffect::EFFECTIVE},
        }},
    }};
    game.start_in_battle();
    Counter counter;
    UnitTestResult result = play(game, counter, plain_plan(), "W", "1c 1c ");
    if (result.result != UnitTestResult::PASSED){
        return result;
    }
    //  Nothing to read: the first attack does nothing, twice, and then the next.
    MadeUpGame blind;
    blind.battles = {{.foes = 1, .damage = {0, 0.5, 0, 0}}};
    blind.reads_labels = false;
    blind.start_in_battle();
    Counter blind_counter;
    return play(blind, blind_counter, plain_plan(), "W", "1a 1a 1b 1b ");
}

UnitTestResult check_refused(CancellableScope&){
    //  Refused in each turn, and without PP.
    MadeUpGame game;
    game.battles = {{.foes = 1, .damage = {0.2, 0.2, 0.2, 0.2}, .info = {{{0}, {10}, {10}, {10}}}, .refused = {1}}};
    game.start_in_battle();
    game.reads_labels = false;
    Counter counter;
    UnitTestResult result = play(game, counter, plain_plan(), "W", "1c 1c 1c 1c 1c ");
    if (result.result != UnitTestResult::PASSED){
        return result;
    }
    if (game.refusals > 4){
        return std::format("{} times refused", game.refusals);
    }
    //  Out of the list again, and the Dynamax with it.
    MadeUpGame menu;
    menu.battles = {{.foes = 1, .refused = {0}, .back_to_menu = true}};
    menu.start_in_battle();
    Counter menu_counter;
    BattlePlan plan = plain_plan();
    plan.team[0].dynamax = BattleDynamax::AT_ONCE;
    result = play(menu, menu_counter, plan, "W", "1b! 1b! ");
    if (result.result != UnitTestResult::PASSED){
        return result;
    }
    //  The PP reads.
    MadeUpGame reads;
    reads.battles = {{.foes = 1, .info = {{{0}, {10}, {10}, {10}}}}};
    reads.start_in_battle();
    Counter reads_counter;
    return play(reads, reads_counter, plain_plan(), "W", "1b 1b ");
}

UnitTestResult check_opening(CancellableScope&){
    MadeUpGame game;
    game.battles = {{.foes = 1, .damage = {0.3, 0.3, 0.3, 0}, .own_damage = 0.3}};
    game.start_in_battle();
    Counter counter;
    BattlePlan plan = plain_plan();
    plan.team[0] = {.opening = 3, .opening_times = 2, .attacks = {1, 0}, .dynamax = BattleDynamax::AFTER_OPENING};
    plan.team[1] = {.attacks = {2}};
    return play(game, counter, plan, "W", "1d 1d 1b! 1b! 2c 2c ");
}

UnitTestResult check_dynamax(CancellableScope&){
    //  Three turns, once per battle.
    MadeUpGame game;
    game.battles = {{.foes = 3, .damage = {0.5, 0.5, 0.5, 0.5}, .own_damage = 0}};
    game.start_in_battle();
    Counter counter;
    BattlePlan plan = plain_plan();
    for (BattlePokemonPlan& pokemon : plan.team){
        pokemon.dynamax = BattleDynamax::AT_ONCE;
    }
    UnitTestResult result = play(game, counter, plan, "W", "1a! 1a! 1a! 1a 1a 1a ");
    if (result.result != UnitTestResult::PASSED){
        return result;
    }
    //  Not offered.
    MadeUpGame without;
    without.battles = {{.foes = 1, .offers_dynamax = false}};
    without.start_in_battle();
    Counter without_counter;
    result = play(without, without_counter, plan, "W", "1a 1a ");
    if (result.result != UnitTestResult::PASSED){
        return result;
    }
    //  The first attack while Dynamaxed, and the best one after that.
    MadeUpGame gold;
    gold.battles = {{
        .foes = 1, .damage = {0.1, 0.1, 0.4, 0.1},
        .info = {{{10, MoveEffect::NOT_VERY}, {10}, {10, MoveEffect::SUPER}, {10}}},
        .own_damage = 0,
    }};
    gold.start_in_battle();
    Counter gold_counter;
    plan.dynamax_first_attack = true;
    return play(gold, gold_counter, plan, "W", "1a! 1a! 1a! 1c 1c ");
}

//  The screen goes dark in a battle: that is not the next one.
UnitTestResult check_dark_turn(CancellableScope&){
    MadeUpGame game;
    game.battles = {{.foes = 2, .damage = {0.4, 0, 0, 0}, .dark_turn = 2}};
    Counter counter;
    counter.stop_after = 3;
    const UnitTestResult result = play(game, counter, plain_plan(), "WWW", "");
    if (result.result != UnitTestResult::PASSED){
        return result;
    }
    //  After a Pokemon of the opponent fainted, with the own one at full HP.
    MadeUpGame flashes;
    flashes.battles = {{.foes = 3, .damage = {1, 0, 0, 0}, .own_damage = 0, .flashes = true}};
    Counter flash_counter;
    flash_counter.stop_after = 3;
    BattlePlan plan = plain_plan();
    plan.team[0].dynamax = BattleDynamax::AT_ONCE;
    return play(flashes, flash_counter, plan, "WWW", "1a! 1a! 1a! 1a! 1a! 1a! 1a! 1a! 1a! ");
}

//  A win is no loss, and the other way around.
UnitTestResult check_who_won(CancellableScope&){
    {
        //  The party is smaller than the player set, and the loser pays.
        MadeUpGame game;
        game.battles = {{.foes = 1, .damage = {0.1, 0.1, 0.1, 0.1}, .own_damage = 1}};
        game.team = 2;
        game.stretch = 1;
        game.loss_text = "You gave 4,200 to the winner...";
        game.start_in_battle();
        Counter counter;
        BattlePlan plan = plain_plan(6);
        plan.read_money = true;
        const UnitTestResult result = play(game, counter, plan, "L", "1a 2a ");
        if (result.result != UnitTestResult::PASSED){
            return result;
        }
        if (!counter.money.empty()){
            return std::string("the loser got money");
        }
    }
    {
        //  No HP bar reads: the text of the loser says it.
        MadeUpGame game;
        game.battles = {{.foes = 1, .damage = {0.1, 0.1, 0.1, 0.1}, .own_damage = 1}};
        game.stretch = 1;
        game.unknown_hp = true;
        game.loss_text = "You gave 4,200 to the winner...";
        game.start_in_battle();
        Counter counter;
        BattlePlan plan = plain_plan();
        plan.read_money = true;
        const UnitTestResult result = play(game, counter, plan, "L", "1a 2a 3a ");
        if (result.result != UnitTestResult::PASSED){
            return result;
        }
        if (!counter.money.empty()){
            return std::string("the loser got money for a loss that no bar showed");
        }
    }
    {
        //  A number in the battle is no prize.
        MadeUpGame game;
        game.battles = {{.foes = 2, .damage = {1, 1, 1, 1}, .flashes = true}};
        game.team = 1;
        game.battle_text = "Meowth grew to Lv. 100!";
        game.prizes = {16800};
        game.start_in_battle();
        Counter counter;
        BattlePlan plan = plain_plan(1);
        plan.read_money = true;
        const UnitTestResult result = play(game, counter, plan, "W", "1a 1a ");
        if (result.result != UnitTestResult::PASSED){
            return result;
        }
        if (counter.money != std::vector<uint32_t>{16800}){
            return std::format("{} amounts", counter.money.size());
        }
    }
    {
        //  Only one in the party, and nothing says that there are no more.
        MadeUpGame game;
        game.battles = {{.foes = 1, .damage = {0.1, 0.1, 0.1, 0.1}, .own_damage = 1}};
        game.team = 1;
        game.stretch = 1;
        game.start_in_battle();
        Counter counter;
        const UnitTestResult result = play(game, counter, plain_plan(6), "L", "1a ");
        if (result.result != UnitTestResult::PASSED){
            return result;
        }
    }
    //  All fainted, and right on to a next battle: still lost.
    MadeUpGame game;
    game.battles = {{.foes = 1, .damage = {0.1, 0.1, 0.1, 0.1}, .own_damage = 1}, {}};
    game.desk_is_unknown = true;
    game.start_in_battle();
    Counter counter;
    counter.stop_after = 2;
    return play(game, counter, plain_plan(), "LW", "");
}

UnitTestResult check_cup(CancellableScope&){
    MadeUpGame game;
    game.battles = {{.foes = 2, .asks_to_forget = true}};
    game.stretch = 3;
    game.team = 6;
    game.prizes = {9600, 9600, 33600};
    game.asks_to_go_on = false;
    game.has_team_choice = false;
    Counter counter;
    counter.stop_after = 6;
    counter.stop_at_desk = true;
    BattlePlan plan{.team = std::vector<BattlePokemonPlan>(6), .read_money = true, .gives_exp = true};
    const UnitTestResult result = play(game, counter, plan, "WWWWWW", "");
    if (result.result != UnitTestResult::PASSED){
        return result;
    }
    const std::vector<uint32_t> money{9600, 9600, 33600, 9600, 9600, 33600};
    if (counter.money != money || counter.desks != 2){
        return std::format("{} amounts, {} times at the desk", counter.money.size(), counter.desks);
    }
    return true;
}

//  The list of the Pokemon after a faint looks other than known.
UnitTestResult check_unknown_party(CancellableScope&){
    MadeUpGame game;
    game.battles = {{.foes = 1, .damage = {0.4, 0.4, 0.4, 0.4}, .own_damage = 0.6}};
    game.unknown_party = true;
    game.start_in_battle();
    Counter counter;
    //  Each one with its own attack.
    BattlePlan plan = plain_plan();
    plan.team[1].attacks = {1};
    return play(game, counter, plan, "W", "1a 1a 2b ");
}

//  Nor is the battle menu, nor any HP bar: it may stop, but it never gives up.
UnitTestResult check_unknown_menu(CancellableScope&){
    MadeUpGame game;
    game.battles = {{.damage = {0, 0, 0, 0}, .own_damage = 0}};
    game.unknown_menu_from = 3;
    game.unknown_hp = true;
    game.start_in_battle();
    Counter counter;
    BattlePlan plan = plain_plan();
    plan.most_turns = 30;
    const std::optional<std::string> result = BattleRunner(game, counter, plan).run();
    if (!result || game.gave_up > 0 || !counter.ends.empty()){
        return std::format("{}, gave up {}, {}", result.value_or("no failure"), game.gave_up, counter.text());
    }
    return game.time() < 2h ? UnitTestResult(true) : UnitTestResult(std::format("it took {} s", game.time().count() / 1000));
}

//  No HP bar reads. Who won is only known by what comes next.
UnitTestResult check_unknown_hp(CancellableScope&){
    MadeUpGame game;
    game.battles = {{}, {}, {.damage = {0.1, 0.1, 0.1, 0.1}, .own_damage = 1}, {}};
    game.unknown_hp = true;
    Counter counter;
    counter.stop_after = 3;
    const UnitTestResult result = play(game, counter, plain_plan(), "WW?", "");
    if (result.result != UnitTestResult::PASSED){
        return result;
    }
    return game.won == 2 && game.lost == 1 ? UnitTestResult(true) : UnitTestResult(std::format("{} won, {} lost", game.won, game.lost));
}

//  Battles and teams of all kinds. Each time the count has to be that of the game,
//  and nothing may give up or forget a move.
UnitTestResult check_many(CancellableScope&){
    uint32_t state = 1;
    auto random = [&](uint32_t below){
        state = state * 1664525 + 1013904223;
        return (state >> 16) % below;
    };
    auto pick = [&](std::initializer_list<double> values){
        return *(values.begin() + random((uint32_t)values.size()));
    };
    for (size_t game_index = 0; game_index < 400; game_index++){
        MadeUpGame game;
        game.team = 1 + random(6);
        game.stretch = 1 + random(5);
        game.steps_to_desk = random(4);
        game.white_talk = random(2) == 0;
        if (random(3) == 0){
            game.loss_text = "You gave 4,200 to the winner...";
        }
        if (random(3) == 0){
            game.battle_text = "It grew to Lv. 100!";
        }
        game.opens_team_list = random(2) == 0;
        game.has_team_choice = random(2) == 0;
        game.asks_to_go_on = random(2) == 0;
        game.unknown_party = !game.has_team_choice && random(8) == 0;
        game.reads_labels = random(3) != 0;
        if (random(2) == 0){
            game.prizes = {9600, 16800, 33600};
        }
        game.battles.resize(1 + random(4));
        for (MadeUpBattle& battle : game.battles){
            battle.foes = 1 + random(6);
            battle.own_damage = pick({0, 0.1, 0.3, 0.5, 1});
            battle.offers_dynamax = random(4) != 0;
            battle.dark_turn = random(6);
            battle.flashes = random(4) == 0;
            battle.asks_to_forget = random(4) == 0;
            const size_t good = random(BATTLE_MOVES);
            for (size_t c = 0; c < BATTLE_MOVES; c++){
                battle.damage[c] = c == good ? pick({0.2, 0.5, 1}) : pick({0, 0.1, 0.4, 1});
                battle.info[c].pp = c != good && random(5) == 0 ? 0 : 5;
                battle.info[c].effect =
                    battle.damage[c] == 0 ? (random(2) == 0 ? MoveEffect::NO_EFFECT : MoveEffect::UNKNOWN) :
                    random(3) == 0 ? MoveEffect::SUPER :
                    random(2) == 0 ? MoveEffect::NOT_VERY :
                    MoveEffect::EFFECTIVE;
                if (c != good && random(5) == 0){
                    battle.refused.insert(c);
                }
            }
        }
        BattlePlan plan = plain_plan(game.team);
        plan.read_money = random(2) == 0;
        plan.walk_to_desk = game.steps_to_desk > 0;
        plan.gives_exp = random(3) == 0 ||
            std::any_of(game.battles.begin(), game.battles.end(), [](const MadeUpBattle& battle){ return battle.asks_to_forget; });
        plan.dynamax_first_attack = random(4) == 0;
        for (BattlePokemonPlan& pokemon : plan.team){
            if (random(3) == 0){
                pokemon.opening = random(BATTLE_MOVES);
                pokemon.opening_times = 1 + random(3);
            }
            while (pokemon.attacks.size() > 1 && random(3) == 0){
                pokemon.attacks.erase(pokemon.attacks.begin() + random((uint32_t)pokemon.attacks.size()));
            }
            pokemon.dynamax = (BattleDynamax)random(3);
        }
        Counter counter;
        counter.stop_after = 1 + random(6);
        counter.stop_at_desk = random(2) == 0;
        const std::optional<std::string> failure = BattleRunner(game, counter, plan).run();
        const size_t won = (size_t)std::count(counter.ends.begin(), counter.ends.end(), BattleEnd::WON);
        const size_t lost = (size_t)std::count(counter.ends.begin(), counter.ends.end(), BattleEnd::LOST);
        const size_t paid = plan.read_money && !game.prizes.empty() ? game.won : 0;
        if (failure || game.gave_up > 0 || game.forgot > 0 || won != game.won || lost != game.lost || counter.money.size() != paid){
            std::string text = std::format(
                "Game {}: {}, {} instead of {} won and {} lost, gave up {}, forgot {}, paid {} times instead of {}\n",
                game_index, failure.value_or("no failure"), counter.text(), game.won, game.lost, game.gave_up, game.forgot,
                counter.money.size(), paid
            );
            for (const std::string& line : game.lines){
                text += "    " + line + "\n";
            }
            return text;
        }
    }
    return true;
}


//
//  Parts
//

UnitTestResult check_choice(CancellableScope&){
    BattlePokemonPlan plan{.attacks = {2, 0}};
    BattleMoment moment;
    std::string wrong;
    auto expect = [&](const char* what, std::optional<size_t> move, bool first_attack = false){
        const std::optional<size_t> choice = choose_battle_move(plan, moment, first_attack);
        if (choice != move){
            wrong += std::format("{}: {}\n", what, choice ? (int)*choice : -1);
        }
    };
    expect("nothing known", 2);
    moment.moves[0].effect = MoveEffect::SUPER;
    expect("super effective", 0);
    //  A move that is no attack, whatever the game says.
    moment.moves[1].effect = MoveEffect::SUPER;
    expect("no attack", 0);
    moment.moves[0].pp = 0;
    moment.moves[2].pp = 5;
    expect("no PP", 2);
    moment.moves[2].effect = MoveEffect::NO_EFFECT;
    expect("nothing but a move that is no attack", 1);
    moment.states[1].blocked = true;
    expect("the last one that is no attack", 3);
    moment.states[3].blocked = true;
    expect("no effect is better than no PP", 2);
    moment.states[2].blocked = true;
    expect("no PP is better than nothing", 0);
    moment.states[0].blocked = true;
    expect("all refused", std::nullopt);

    moment = BattleMoment();
    for (BattleMoveInfo& move : moment.moves){
        move.pp = 0;
    }
    expect("all PP read as 0", 2);
    moment = BattleMoment();
    moment.states[2].without_damage = 2;
    expect("did nothing twice", 0);
    moment.states[0].without_damage = 3;
    expect("both did nothing", 2);
    moment.states[0].without_damage = 4;
    moment.states[2].without_damage = 4;
    expect("both did nothing for long", 1);
    moment = BattleMoment();
    moment.states[2].refusals = 2;
    expect("refused twice", 0);

    moment = BattleMoment();
    plan.opening = 3;
    expect("opening", 3);
    moment.dynamaxed = true;
    moment.moves[0].effect = MoveEffect::SUPER;
    expect("Dynamaxed", 0);
    expect("the first attack while Dynamaxed", 2, true);
    moment.moves[2].effect = MoveEffect::NO_EFFECT;
    expect("the first attack has no effect", 0, true);
    moment = BattleMoment();
    moment.openings_used = 1;
    expect("opening done", 2);
    return wrong.empty() ? UnitTestResult(true) : UnitTestResult(wrong);
}

UnitTestResult check_words(CancellableScope&){
    std::string wrong;
    for (const auto& [text, effect] : std::initializer_list<std::pair<const char*, MoveEffect>>{
        {"Earthquake\nSuper effective", MoveEffect::SUPER},
        {"Close Combat Super effectiue", MoveEffect::SUPER},
        {"Ice Punch\nNot very effective\n", MoveEffect::NOT_VERY},
        {"Pay Day Not uery effective", MoveEffect::NOT_VERY},
        {"Psychic\nEffective", MoveEffect::EFFECTIVE},
        {"Thunderbolt\nNo effect", MoveEffect::NO_EFFECT},
        {"Swords Dance", MoveEffect::UNKNOWN},
        {"Defog", MoveEffect::UNKNOWN},
        {"", MoveEffect::UNKNOWN},
        {"Erdbeben\nSehr effektiv", MoveEffect::UNKNOWN},
    }){
        if (parse_move_effect(text) != effect){
            wrong += std::format("{}: {}\n", text, (int)parse_move_effect(text));
        }
    }
    for (const auto& [text, money] : std::initializer_list<std::pair<const char*, int>>{
        {"You got 9,600 for\nwinning!", 9600},
        {"You got \xe2\x82\xbd" "33,600 for winning!", 33600},
        {"You received P 100,000.", 100000},
        {"Du hast 16.800 PokeDollar gewonnen!", 16800},
        {"Tu gagnes 16 800 P", 16800},
        {"16800", 16800},
        {"1,000,000", 1000000},
        {"You got 9,60 for winning!", -1},
        {"Porygon2 used Tri Attack!", -1},
        {"Lv. 60", -1},
        {"", -1},
        {"12345678901", -1},
        {"007", -1},
    }){
        const std::optional<uint32_t> read = parse_battle_money(text);
        if ((read ? (int)*read : -1) != money){
            wrong += std::format("{}: {}\n", text, read ? (int)*read : -1);
        }
    }
    for (const auto& [text, lost] : std::initializer_list<std::pair<const char*, bool>>{
        {"You gave 4,200 to the winner...", true},
        {"You gave P4,200 to the wlnner..", true},
        {"You have no more Pok\xc3\xa9mon that can fight!", true},
        {"You were overwhelmed by\nyour defeat!", true},
        {"You got 16,800 for winning!", false},
        {"You defeated Leon!", false},
        {"I have no more Pok\xc3\xa9mon!", false},
        {"The winner is decided!", false},
        {"", false},
    }){
        if (says_battle_lost(text) != lost){
            wrong += std::format("lost: {}\n", text);
        }
    }
    for (const auto& [text, price] : std::initializer_list<std::pair<const char*, bool>>{
        {"That will be 25 BP. Is that all right?", true},
        {"50BP", true},
        {"Das macht 25 GP.", true},
        {"\xc3\x87" "a fera 50 PCo.", true},
        {"Son 50 PB.", true},
        {"Costa 50 PL.", true},
        {"You received 2 BP!", true},
        {"Battle Points (BP) are for the winners.", false},
        {"BP", false},
        {"Would you like to take part in a Single Battle?", false},
        {"", false},
    }){
        if (has_price_in_bp(text) != price){
            wrong += std::format("BP: {}\n", text);
        }
    }
    return wrong.empty() ? UnitTestResult(true) : UnitTestResult(wrong);
}


//
//  Pictures
//

std::string scene_text(const BattleView& view){
    static const char* const NAMES[] = {"other", "fade", "text", "question", "choice", "menu", "moves", "party", "lobby"};
    return std::format(
        "{} {}/{} own {:.2f} opponent {:.2f}",
        NAMES[(size_t)view.scene], view.row, view.rows, view.own_hp, view.opponent_hp
    );
}

UnitTestResult check_picture(const std::string& path, BattleScene scene, size_t row, size_t rows, const std::function<bool(const BattleView&)>& more){
    const ImageRGB32 image = load_test_image(path);
    if (!image){
        return "no picture";
    }
    DummyVideoOverlay overlay;
    const BattleView view = read_battle_view(overlay, image);
    if (view.scene != scene || view.row != row || view.rows != rows || (more && !more(view))){
        std::string party;
        for (double hp : view.party_hp){
            party += std::format(" {:.2f}", hp);
        }
        return scene_text(view) + " party" + party;
    }
    return true;
}

void draw_box(ImageRGB32& image, int x, int y, int w, int h, Color color){
    for (int r = std::max(y, 0); r < y + h && r < (int)image.height(); r++){
        for (int c = std::max(x, 0); c < x + w && c < (int)image.width(); c++){
            image.pixel(c, r) = (uint32_t)color;
        }
    }
}
//  The game's arrow, with its middle there and white around it.
void draw_arrow(ImageRGB32& image, int x, int y){
    static const ImageRGB32 arrow(RESOURCE_PATH() + "PokemonSwSh/BattleArrow.png");
    const int left = x - (int)arrow.width() / 2;
    const int top = y - (int)arrow.height() / 2;
    draw_box(image, left - 5, top - 5, (int)arrow.width() + 10, (int)arrow.height() + 10, Color(255, 255, 255));
    for (size_t r = 0; r < arrow.height(); r++){
        for (size_t c = 0; c < arrow.width(); c++){
            const Color pixel(arrow.pixel(c, r));
            image.pixel(left + (int)c, top + (int)r) =
                (uint32_t)(pixel.alpha() < 128 ? Color(255, 255, 255) : pixel);
        }
    }
}
ImageRGB32 field(){
    ImageRGB32 image(1920, 1080);
    for (size_t r = 0; r < image.height(); r++){
        for (size_t c = 0; c < image.width(); c++){
            image.pixel(c, r) = (uint32_t)Color(90, (uint8_t)(130 + (r / 8 + c / 16) % 40), 90);
        }
    }
    return image;
}
void draw_hp(ImageRGB32& image, double own, double opponent){
    draw_box(image, 0, 928, 460, 114, Color(253, 253, 253));
    draw_box(image, 22, 980, 401, 16, Color(90, 90, 90));
    draw_box(image, 22, 980, (int)(401 * own), 16, own > 0.5 ? Color(2, 242, 3) : own > 0.2 ? Color(250, 220, 20) : Color(240, 40, 20));
    draw_box(image, 1450, 52, 470, 74, Color(253, 253, 253));
    draw_box(image, 1468, 94, 401, 16, Color(90, 90, 90));
    draw_box(image, 1468, 94, (int)(401 * opponent), 16, Color(2, 242, 3));
}

UnitTestResult check_drawn(CancellableScope&){
    DummyVideoOverlay overlay;
    std::string wrong;
    auto expect = [&](const std::string& what, const ImageRGB32& image, const BattleView& expected){
        const BattleView view = read_battle_view(overlay, image);
        if (view.scene != expected.scene || view.row != expected.row || view.talk != expected.talk ||
            std::abs(view.own_hp - expected.own_hp) > 0.02 || std::abs(view.opponent_hp - expected.opponent_hp) > 0.02
        ){
            wrong += what + ": " + scene_text(view) + "\n";
        }
    };
    expect("the field", field(), {});
    for (size_t row = 0; row < BATTLE_MOVES; row++){
        ImageRGB32 image = field();
        draw_hp(image, 0.4, 0.75);
        for (size_t c = 0; c < BATTLE_MOVES; c++){
            draw_box(image, 1340, 654 + 104 * (int)c, 540, 90, c == row ? Color(0, 0, 0) : Color(250, 250, 250));
        }
        draw_arrow(image, 1285, 699 + 104 * (int)row);
        expect(std::format("move {}", row), image, {.scene = BattleScene::MOVES, .row = row, .own_hp = 0.4, .opponent_hp = 0.75});
    }
    for (size_t row = 0; row < BATTLE_PARTY; row++){
        ImageRGB32 image = field();
        image.fill((uint32_t)Color(255, 26, 46));
        //  A party of five.
        for (size_t c = 0; c < BATTLE_PARTY - 1; c++){
            draw_box(image, 100, 170 + 144 * (int)c, 573, 127, c == row ? Color(0, 0, 0) : Color(250, 250, 250));
            draw_box(image, 218, 231 + 144 * (int)c, 328, 11, Color(80, 80, 80));
            draw_box(image, 218, 231 + 144 * (int)c, c == 2 ? 0 : 164, 11, Color(250, 220, 20));
        }
        draw_arrow(image, 95, 233 + 144 * (int)row);
        const BattleView view = read_battle_view(overlay, image);
        if (view.scene != BattleScene::PARTY || view.row != row || std::abs(view.party_hp[1] - 0.5) > 0.02 || view.party_hp[2] != 0 || view.party_hp[5] >= 0){
            wrong += std::format("party {}: {}, {:.2f} {:.2f} {:.2f}\n", row, scene_text(view), view.party_hp[1], view.party_hp[2], view.party_hp[5]);
        }
    }
    for (const bool empty : {false, true}){
        ImageRGB32 image = field();
        draw_hp(image, empty ? 0 : 0.1, empty ? 1 : 0);
        draw_box(image, 330, 862, 1260, 190, Color(47, 47, 47));
        expect("text", image, {.scene = BattleScene::TEXT, .own_hp = empty ? 0 : 0.1, .opponent_hp = empty ? 1. : 0.});
        draw_box(image, 1290, 560, 300, 280, Color(253, 253, 253));
        draw_arrow(image, 1295, 600);
        expect("question", image, {.scene = BattleScene::QUESTION, .own_hp = empty ? 0 : 0.1, .opponent_hp = empty ? 1. : 0.});
    }
    ImageRGB32 talk = field();
    draw_box(talk, 330, 862, 1260, 190, Color(253, 253, 253));
    expect("somebody who talks", talk, {.scene = BattleScene::TEXT, .talk = true});
    ImageRGB32 list = field();
    draw_arrow(list, 760, 300);
    expect("a list", list, {.scene = BattleScene::CHOICE});
    ImageRGB32 dark(1920, 1080);
    dark.fill(0xff000000);
    expect("dark", dark, {.scene = BattleScene::FADE});
    return wrong.empty() ? UnitTestResult(true) : UnitTestResult(wrong);
}


class Test : public UnitTest{
public:
    using Check = std::function<UnitTestResult(CancellableScope& scope)>;
    //  "memory": of its pictures, and of the OCR.
    Test(const std::string& name, Check check, uint64_t memory = 0)
        : UnitTest("PokemonSwSh::Battles - " + name)
        , m_check(std::move(check))
    {
        m_memory = memory;
    }
    //  Its pictures also in the colors of other capture cards.
    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        return run_with_test_image_distortions(logger, scope, name(), [&]{ return m_check(scope); });
    }
private:
    Check m_check;
};


}   //  namespace


void add_tests_Battles(UnitTestDatabase& database){
    database.add<Test>("the choice of a move", check_choice);
    database.add<Test>("words and money", check_words);
    database.add<Test>("the Battle Tower", check_tower);
    database.add<Test>("the choice of the team", check_team_choice);
    database.add<Test>("some steps from the desk", check_steps);
    database.add<Test>("a desk that starts nothing", check_closed_desk);
    database.add<Test>("a shop instead of the desk", check_shop);
    database.add<Test>("a battle without an end", check_endless);
    database.add<Test>("nothing goes on", check_stuck);
    database.add<Test>("faints", check_faints);
    database.add<Test>("in again after a loss", check_after_loss);
    database.add<Test>("how effective a move is", check_effects);
    database.add<Test>("refused moves", check_refused);
    database.add<Test>("the opening move", check_opening);
    database.add<Test>("Dynamax", check_dynamax);
    database.add<Test>("dark in a battle", check_dark_turn);
    database.add<Test>("who won", check_who_won);
    database.add<Test>("the Champion Cup", check_cup);
    database.add<Test>("an unknown list of the Pokemon", check_unknown_party);
    database.add<Test>("an unknown battle menu", check_unknown_menu);
    database.add<Test>("HP bars that do not read", check_unknown_hp);
    database.add<Test>("battles of all kinds", check_many);
    database.add<Test>("drawn pictures", check_drawn);

    auto add_picture = [&](
        const std::string& path, BattleScene scene, size_t row = 0, size_t rows = 0,
        std::function<bool(const BattleView&)> more = nullptr
    ){
        database.add<Test>(
            path, [=](CancellableScope&){ return check_picture(path, scene, row, rows, more); },
            MAX_TEST_IMAGE_RGB32_BYTES
        );
    };
    add_picture("PokemonSwSh/MaxLair_BattleMenuDetector/MyPin_Q6g_BattleMenuDA_True.jpg", BattleScene::MENU, 0, 3);
    add_picture(
        "PokemonSwSh/PartyMenuDetector/party-menu-1.png", BattleScene::PARTY, 0, 0,
        [](const BattleView& view){ return view.party_hp[0] > 0.98 && view.party_hp[1] < 0; }
    );
    add_picture("PokemonSwSh/RetrieveEggArrowFinder/macOS_bright/Take_Egg_True.png", BattleScene::QUESTION);
    add_picture("PokemonSwSh/BlackDialogBoxDetector2/black-dialog-2-1.png", BattleScene::TEXT);
    database.add<Test>("the words of a text box", [](CancellableScope&) -> UnitTestResult{
        const ImageRGB32 image = load_test_image("PokemonSwSh/BlackDialogBoxDetector2/black-dialog-2-3.jpg");
        const std::string text = image ? read_battle_text(image) : "no picture";
        return text.find("save your adventure") != std::string::npos ? UnitTestResult(true) : UnitTestResult(text);
    }, MAX_TEST_IMAGE_RGB32_BYTES + PADDLE_OCR_MULTILINE_MEMORY_ESTIMATE);

    //  GamePilot's frames of a Switch (MIT), which only the CI has.
    struct Frame{
        const char* folder;
        const char* file;
        BattleScene scene;
    };
    for (const Frame& frame : {
        Frame{"menus", "battle-menu.jpg", BattleScene::MENU},
        Frame{"menus", "white-dialog.jpg", BattleScene::TEXT},
        Frame{"menus", "living-room.jpg", BattleScene::OTHER},
        Frame{"y_comm", "free-turffield-gym-lobby.jpg", BattleScene::LOBBY},
    }){
        database.add<Test>(std::string("GamePilot's ") + frame.file, [theme = frame.folder, file = frame.file, scene = frame.scene](CancellableScope&) -> UnitTestResult{
            const std::optional<std::string> folder = StoryTests::frames_folder(theme);
            if (!folder){
                return UnitTestResult(UnitTestResult::SKIPPED, "dayfine's frames are not in CommandLineTests");
            }
            const bool menu = scene == BattleScene::MENU;
            return check_picture(*folder + file, scene, 0, menu ? 4 : 0, [menu](const BattleView& view){
                return menu ? view.own_hp > 0.98 && view.opponent_hp > 0.98 : view.own_hp < 0 && view.opponent_hp < 0;
            });
        }, MAX_TEST_IMAGE_RGB32_BYTES);
    }
}



}
}
}
