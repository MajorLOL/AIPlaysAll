/*  PokemonSwSh Battles: plays one battle after the other
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cmath>
#include <format>
#include <utility>
#include "PokemonSwSh_BattleRunner.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{

using namespace std::chrono_literals;


namespace{

//  Without a battle, a turn or a Pokemon that ends.
constexpr Milliseconds MOST_WITHOUT_PROGRESS = 10min;

//  A turn takes longer than this, a move that the game refuses does not. Auto Max
//  Lair waits 7 seconds for the battle menu to come back.
constexpr Milliseconds REFUSAL_BACK_TO_MENU = 6s;
constexpr Milliseconds REFUSAL_BACK_TO_LIST = 8s;

//  From the last move of a battle to the menu of the next one it takes longer: the
//  end, the way to the next one, and all who come in. A turn with a Dynamax on both
//  sides is not much shorter, so it needs more time when nobody was seen to faint.
constexpr Milliseconds BETWEEN_BATTLES = 15s;
constexpr Milliseconds BETWEEN_BATTLES_UNSURE = 25s;

//  How long the screen may show nothing that is known, before a button is
//  pressed, and before the program guesses that it is the list of the Pokemon.
constexpr Milliseconds QUIET_BEFORE_NUDGE = 2500ms;
constexpr Milliseconds QUIET_BEFORE_GUESS = 25s;

constexpr size_t MOST_DESK_TRIES = 10;
constexpr size_t MOST_CHOICE_LOOKS = 40;
//  From the desk to the battle. More of them: this is a shop, or something else that
//  keeps asking, and the first answer can cost something there.
constexpr size_t MOST_QUESTIONS = 15;
constexpr size_t MOST_PARTY_LOOKS = 20;
constexpr size_t MOST_DYNAMAX_TRIES = 2;
constexpr size_t DYNAMAX_TURNS = 3;

//  Each battle of the Champion Cup gives more. "Lv. 100" is no money.
constexpr uint32_t LEAST_PRIZE = 1000;

//  A move that did not change the HP of the opponent so many times in a row is
//  left for the others.
constexpr size_t USELESS_AFTER = 2;

bool is_full(double hp){
    return hp >= 0.97;
}
bool is_same(double hp, double before){
    return hp >= 0 && before >= 0 && std::abs(hp - before) < 0.005;
}

}   //  namespace


std::optional<size_t> choose_battle_move(
    const BattlePokemonPlan& plan, const BattleMoment& moment,
    bool dynamax_first_attack
){
    const BattleMoves& moves = moment.moves;
    const std::array<BattleMoveState, BATTLE_MOVES>& states = moment.states;

    //  What the OCR makes of a PP that it cannot read can be 0. If all are, that
    //  says nothing.
    const bool pp_reads = std::any_of(moves.begin(), moves.end(), [](const BattleMoveInfo& move){ return move.pp > 0; });
    auto is_empty = [&](size_t move){
        return pp_reads && moves[move].pp == 0;
    };

    if (plan.opening && !moment.dynamaxed && moment.openings_used < plan.opening_times &&
        !states[*plan.opening].blocked && !is_empty(*plan.opening)
    ){
        return plan.opening;
    }
    if (dynamax_first_attack && moment.dynamaxed && !plan.attacks.empty()){
        const size_t first = plan.attacks[0];
        if (!states[first].blocked && !is_empty(first) && moves[first].effect != MoveEffect::NO_EFFECT){
            return first;
        }
    }

    std::optional<size_t> best;
    int best_score = 0;
    for (size_t move = 0; move < BATTLE_MOVES; move++){
        if (states[move].blocked){
            continue;
        }
        const auto place = std::find(plan.attacks.begin(), plan.attacks.end(), move);
        int score = 0;
        if (place != plan.attacks.end()){
            switch (moves[move].effect){
            case MoveEffect::SUPER:
                score = 500;
                break;
            case MoveEffect::EFFECTIVE:
            case MoveEffect::UNKNOWN:
                score = 400;
                break;
            case MoveEffect::NOT_VERY:
                score = 300;
                break;
            case MoveEffect::NO_EFFECT:
                score = 20;
                break;
            }
            if (states[move].without_damage >= 2 * USELESS_AFTER){
                score = std::min(score, 40);
            }else if (states[move].without_damage >= USELESS_AFTER){
                score = std::min(score, 200);
            }
            //  The order of the player.
            score += 10 - (int)std::min<ptrdiff_t>(place - plan.attacks.begin(), 9);
        }else if (moves[move].effect == MoveEffect::NO_EFFECT){
            score = 10;
        }else{
            score = (states[move].without_damage >= USELESS_AFTER ? 30 : 100) - (int)move;
        }
        if (states[move].refusals >= USELESS_AFTER){
            score = std::min(score, 5);
        }
        if (is_empty(move)){
            score = 1;
        }
        if (score > best_score){
            best = move;
            best_score = score;
        }
    }
    return best;
}


BattleRunner::BattleRunner(
    BattleDriver& driver, BattleListener& listener, const BattlePlan& plan,
    BattleAdviser* adviser
)
    : m_driver(driver)
    , m_listener(listener)
    , m_plan(plan)
    , m_adviser(adviser)
{}

std::optional<std::string> BattleRunner::run(){
    m_progress = m_driver.now();
    m_known = m_progress;
    m_nudged = m_progress;
    if (m_plan.team.empty()){
        fail("The team is empty.");
    }
    while (!m_stop){
        const BattleView view = m_driver.look();
        const WallClock now = m_driver.now();
        if (now - m_progress > MOST_WITHOUT_PROGRESS){
            fail("Nothing went on for 10 minutes: the screen is not what the program expects.");
            break;
        }
        if (view.scene != BattleScene::OTHER){
            m_known = now;
            m_nudges = 0;
        }
        if (m_in_battle){
            in_battle(view);
        }else{
            between_battles(view);
        }
    }
    return m_failure;
}

void BattleRunner::fail(std::string message){
    m_failure = std::move(message);
    m_stop = true;
}


//
//  From one battle to the next
//

void BattleRunner::start_battle(){
    m_in_battle = true;
    m_had_battle = true;
    m_turns = 1;
    m_fighters.assign(m_plan.team.size(), Fighter());
    m_rows.clear();
    for (size_t c = 0; c < m_plan.team.size(); c++){
        m_rows.emplace_back(c);
    }
    m_row_tried.fill(false);
    m_party_looks = 0;
    m_sent_in.reset();
    m_blind = false;
    m_guesses = 0;
    m_opponent_hp_reads = false;
    m_dynamax_used = false;
    m_dynamax_tries = 0;
    m_dynamax_turns = 0;
    m_signs = Signs();
    m_blocked.fill(false);
    m_all_blocked = 0;
    m_move_sent = false;
    m_dynamax_chosen = false;
    m_last_move.reset();
    m_own_hp_before = -1;
    m_opponent_hp_before = -1;
    m_menu_own_hp = -1;
    m_menu_opponent_hp = -1;

    m_at_desk = false;
    m_desk_tries = 0;
    m_chosen = 0;
    m_choice_looks = 0;
    m_money.clear();

    m_progress = m_driver.now();
    m_move_time = m_progress;
    m_driver.log("A battle starts.");
    m_listener.on_battle_start();
}

bool BattleRunner::is_last_one() const{
    return std::count_if(m_fighters.begin(), m_fighters.end(), [](const Fighter& fighter){ return !fighter.fainted; }) <= 1;
}

BattleEnd BattleRunner::who_won(bool next) const{
    const bool only_own_empty = m_signs.own_empty && !m_signs.opponent_empty;
    if (m_signs.lost || (only_own_empty && is_last_one())){
        return BattleEnd::LOST;
    }
    //  Who loses gets no prize, and is sent back to the desk.
    if (m_signs.prize || next || (m_signs.opponent_empty && !m_signs.own_empty)){
        return BattleEnd::WON;
    }
    //  Nobody came in after the faint: the party can be smaller than the player set.
    if (only_own_empty){
        return BattleEnd::LOST;
    }
    //  Not all of the own Pokemon can have fainted.
    return !m_blind && !is_last_one() ? BattleEnd::WON : BattleEnd::UNCLEAR;
}

void BattleRunner::end_battle(bool back, bool next){
    const BattleEnd end = who_won(next);
    m_in_battle = false;
    m_battles_since_desk++;
    m_progress = m_driver.now();
    m_driver.log(
        end == BattleEnd::WON ? "Battle won." :
        end == BattleEnd::LOST ? "Battle lost." :
        "The battle is over. The screen did not say who won."
    );
    if (end == BattleEnd::WON){
        for (uint32_t amount : m_money){
            m_listener.on_money(amount);
        }
    }
    m_money.clear();
    //  The questions from here on are other ones.
    m_signs = Signs();
    if (!m_listener.on_battle_end(end, back)){
        m_stop = true;
    }
}

bool BattleRunner::is_over() const{
    if (!m_signs.fade){
        return false;
    }
    return m_signs.prize || m_signs.lost || m_signs.opponent_empty || (m_signs.own_empty && is_last_one());
}

bool BattleRunner::can_ask_to_go_on() const{
    return m_signs.fade && (!m_plan.gives_exp || m_signs.prize || m_signs.talk);
}

bool BattleRunner::is_next_battle(const BattleView& view) const{
    //  The screen also goes dark in a battle, such as for a Dynamax. A battle
    //  starts with an opponent at full HP.
    if (!m_signs.fade){
        return false;
    }
    if (view.opponent_hp >= 0 && !is_full(view.opponent_hp)){
        return false;
    }
    if (m_signs.prize || m_signs.talk){
        return true;
    }
    if (view.opponent_hp < 0 && m_opponent_hp_reads){
        return false;
    }
    //  The team is healed between two battles.
    if (view.own_hp >= 0 && !is_full(view.own_hp)){
        return false;
    }
    const Milliseconds between = m_signs.opponent_empty ? BETWEEN_BATTLES : BETWEEN_BATTLES_UNSURE;
    //  A guess at the next Pokemon takes that long too.
    return (m_signs.asked && can_ask_to_go_on()) || (m_guesses == 0 && m_driver.now() - m_move_time > between);
}


void BattleRunner::in_battle(const BattleView& view){
    if (view.scene != BattleScene::MENU && view.scene != BattleScene::MOVES){
        const bool own_empty = view.own_hp == 0 && !m_signs.own_empty;
        const bool opponent_empty = view.opponent_hp == 0 && !m_signs.opponent_empty;
        if (own_empty || opponent_empty){
            m_signs.own_empty |= own_empty;
            m_signs.opponent_empty |= opponent_empty;
            //  Before the faint it was a Dynamax or another scene. What counts is
            //  the dark after it.
            m_signs.fade = false;
        }
    }
    if (m_signs.fade){
        m_signs.talk |= view.talk;
        m_signs.asked |= view.scene == BattleScene::QUESTION || view.scene == BattleScene::CHOICE;
    }
    switch (view.scene){
    case BattleScene::OTHER:
        on_unknown(view);
        return;
    case BattleScene::FADE:
        m_signs.fade = true;
        m_driver.wait(100ms);
        return;
    case BattleScene::LOBBY:
        //  Not in the corner of the last picture of the battle by chance.
        m_driver.wait(300ms);
        if (m_driver.look().scene == BattleScene::LOBBY){
            end_battle(true, false);
        }
        return;
    case BattleScene::MOVES:
        //  Without an HP bar, where there were some, this is another list.
        if (m_signs.fade && m_opponent_hp_reads && view.own_hp < 0 && view.opponent_hp < 0){
            m_signs.asked = true;
            on_question(false);
            return;
        }
        [[fallthrough]];
    case BattleScene::MENU:
        if (is_next_battle(view)){
            end_battle(false, true);
            if (m_stop){
                return;
            }
            start_battle();
        }
        if (view.scene == BattleScene::MENU){
            on_menu(view);
        }else{
            on_moves(view);
        }
        return;
    case BattleScene::PARTY:
        if (is_over() && (m_signs.lost || !m_signs.own_empty || is_last_one())){
            end_battle(false, false);
            return;
        }
        on_replacement(view);
        return;
    case BattleScene::TEXT:
        read_prize();
        if (is_over() && view.talk){
            end_battle(false, false);
            return;
        }
        m_signs.texts++;
        m_driver.press(BUTTON_B, 300ms);
        return;
    case BattleScene::QUESTION:
    case BattleScene::CHOICE:
        if (is_over() && can_ask_to_go_on()){
            end_battle(false, false);
            return;
        }
        on_question(!can_ask_to_go_on());
        return;
    }
}

void BattleRunner::between_battles(const BattleView& view){
    switch (view.scene){
    case BattleScene::OTHER:
        on_unknown(view);
        return;
    case BattleScene::FADE:
        m_driver.wait(100ms);
        return;
    case BattleScene::LOBBY:
        on_desk();
        return;
    case BattleScene::MENU:
        start_battle();
        on_menu(view);
        return;
    case BattleScene::MOVES:
        //  An A for the last text can have pressed Fight. Without an HP bar it
        //  can be another list.
        if (view.own_hp < 0 && view.opponent_hp < 0){
            on_question(false);
            return;
        }
        start_battle();
        on_moves(view);
        return;
    case BattleScene::PARTY:
        on_team_choice(view);
        return;
    case BattleScene::TEXT:
        m_driver.press(BUTTON_A, 400ms);
        return;
    case BattleScene::QUESTION:
    case BattleScene::CHOICE:
        on_question(false);
        return;
    }
}

void BattleRunner::on_desk(){
    if (!m_at_desk){
        m_at_desk = true;
        if (!m_listener.on_desk(std::exchange(m_battles_since_desk, 0))){
            m_stop = true;
            return;
        }
    }
    if (m_desk_tries >= MOST_DESK_TRIES){
        fail("No battle starts. The player has to stand right in front of the person at the desk, and look at them.");
        return;
    }
    //  The icon shows a moment before the player can walk.
    m_driver.wait(500ms);
    m_chosen = 0;
    if (m_plan.walk_to_desk && m_desk_tries % 2 == 1){
        m_driver.step_to_desk();
    }
    m_desk_tries++;
    m_driver.press(BUTTON_A, 500ms);
    look_until(2500ms, [](const BattleView& view){ return view.scene != BattleScene::LOBBY; });
}

void BattleRunner::on_question(bool decline){
    m_signs.questions++;
    if (!m_in_battle && m_signs.questions > MOST_QUESTIONS){
        fail("Only questions and no battle. The player has to stand in front of the person who starts the battles.");
        return;
    }
    //  Right after a battle it can say how many BP that gave.
    if (has_price_in_bp(read_text()) && !m_in_battle && (m_at_desk || !m_had_battle)){
        fail("This person sells things for BP. The player has to stand in front of the person who starts the battles.");
        return;
    }
    //  In a battle "No" to a question such as whether to forget a move, and "Yes"
    //  to the one after it, whether that is sure. Outside of it the first answer,
    //  and now and then the way out of a list that comes back.
    const bool no = decline
        ? m_signs.questions % 2 == 1
        : m_signs.questions % 8 == 0;
    m_driver.press(no ? BUTTON_B : BUTTON_A, 700ms);
}

void BattleRunner::on_unknown(const BattleView& view){
    const WallClock now = m_driver.now();
    if (now - m_known < QUIET_BEFORE_NUDGE || now - m_nudged < QUIET_BEFORE_NUDGE){
        m_driver.wait(100ms);
        return;
    }
    m_nudged = now;
    m_nudges++;
    if (!m_in_battle){
        m_driver.press(m_nudges % 5 == 0 ? BUTTON_B : BUTTON_A, 300ms);
        return;
    }
    const bool quiet = m_guesses > 0 || now - m_known >= QUIET_BEFORE_GUESS;
    if (!quiet || m_sent_in || view.own_hp >= 0 || view.opponent_hp >= 0){
        m_driver.press(BUTTON_B, 300ms);
        return;
    }
    if (is_over()){
        end_battle(false, false);
        return;
    }
    guess_next_pokemon();
}

//  Perhaps the list of the Pokemon after a faint, with another look than the one
//  that is known: the next one down, and in it goes.
void BattleRunner::guess_next_pokemon(){
    if (m_guesses == 0){
        m_driver.log("The screen is not known. Trying the next Pokemon.");
        m_blind = true;
    }
    if (m_guesses++ % 2 == 1){
        m_driver.press(BUTTON_B, 700ms);
        return;
    }
    m_driver.dpad(DPAD_DOWN, 400ms);
    m_driver.press(BUTTON_A, 700ms);
    for (size_t c = 0; c < 4; c++){
        const BattleScene after = m_driver.look().scene;
        if (after == BattleScene::TEXT || after == BattleScene::QUESTION){
            //  Not that list. It can ask whether to give up the battle.
            m_driver.press(BUTTON_B, 700ms);
            continue;
        }
        if (c == 0 && (after == BattleScene::OTHER || after == BattleScene::CHOICE || after == BattleScene::PARTY)){
            m_driver.press(BUTTON_A, 700ms);
        }
        return;
    }
}

//  The battle goes on after the guess: the one on the row that it got to is in.
void BattleRunner::judge_guesses(){
    if (m_guesses == 0){
        return;
    }
    const size_t row = (m_guesses + 1) / 2 % m_rows.size();
    m_guesses = 0;
    if (row > 0){
        active().fainted = true;
        replace_active(row);
    }
}

//  The texts are in the log too: what they say at the desk is not known yet.
std::string BattleRunner::read_text(){
    std::string text = m_driver.read_text();
    for (char& ch : text){
        if (ch == '\r' || ch == '\n'){
            ch = ' ';
        }
    }
    if (!text.empty() && text != m_last_text){
        m_last_text = text;
        m_driver.log("The game says: " + text);
    }
    return text;
}

void BattleRunner::read_prize(){
    if (!m_plan.read_money){
        return;
    }
    const std::string text = read_text();
    if (says_battle_lost(text)){
        m_signs.lost = true;
        return;
    }
    const std::optional<uint32_t> amount = parse_battle_money(text);
    if (!amount || *amount < LEAST_PRIZE){
        return;
    }
    m_signs.prize = true;
    //  The same text again, or more of it than the last time.
    if (!m_money.empty() && std::to_string(*amount).starts_with(std::to_string(m_money.back()))){
        m_money.back() = *amount;
        return;
    }
    m_money.emplace_back(*amount);
    m_driver.log(std::format("Money read: {}", *amount));
}

void BattleRunner::on_team_choice(const BattleView& view){
    if (!m_plan.choose_team){
        m_driver.press(BUTTON_B, 700ms);
        return;
    }
    if (++m_choice_looks > MOST_CHOICE_LOOKS){
        fail(
            "The team could not be chosen. Choose it yourself, and start the program when the first battle has started."
        );
        return;
    }
    if (m_chosen < m_plan.team.size()){
        if (!go_to_row(BattleScene::PARTY, m_chosen)){
            return;
        }
        m_driver.press(BUTTON_A, 800ms);
        const BattleScene after = m_driver.look().scene;
        if (after == BattleScene::CHOICE || after == BattleScene::QUESTION){
            //  The list that opens on a Pokemon.
            m_driver.press(BUTTON_A, 800ms);
        }
        m_chosen++;
        return;
    }
    //  All are chosen. The button to go on is below the list, if the cursor is
    //  not on it already.
    m_driver.dpad(DPAD_DOWN, 400ms);
    const BattleView after = m_driver.look();
    if (after.scene != BattleScene::PARTY || after.row == view.row){
        m_driver.press(BUTTON_A, 800ms);
    }
}


//
//  In a battle
//

void BattleRunner::judge_last_move(const BattleView& view, Milliseconds refusal_time){
    if (!m_move_sent){
        return;
    }
    m_move_sent = false;
    const bool opponent_as_before = is_same(view.opponent_hp, m_opponent_hp_before);
    //  One text and the list again, and nobody's HP changed.
    const bool refused =
        m_driver.now() - m_move_time < refusal_time && m_signs.texts <= 2 &&
        !m_signs.opponent_empty && !m_signs.own_empty && !m_signs.fade &&
        (opponent_as_before || view.opponent_hp < 0 || m_opponent_hp_before < 0) &&
        (is_same(view.own_hp, m_own_hp_before) || view.own_hp < 0 || m_own_hp_before < 0);
    if (refused){
        if (m_last_move){
            m_driver.log(std::format("The game does not take move {} now.", *m_last_move + 1));
            m_blocked[*m_last_move] = true;
            active().refusals[*m_last_move]++;
        }
        if (m_dynamax_chosen && view.scene == BattleScene::MENU){
            //  Leaving the list takes the Dynamax back too.
            m_dynamax_used = false;
            m_dynamax_turns = 0;
            m_dynamax_chosen = false;
        }
        return;
    }

    //  The turn is over.
    m_dynamax_chosen = false;
    m_blocked.fill(false);
    m_all_blocked = 0;
    m_turns++;
    m_progress = m_driver.now();
    Fighter& fighter = active();
    if (m_last_move){
        if (active_plan().opening == m_last_move && m_dynamax_turns == 0){
            fighter.openings_used++;
        }
        if (m_signs.opponent_empty || view.opponent_hp > m_opponent_hp_before + 0.05 ||
            (m_adviser != nullptr && m_adviser->is_new_opponent())
        ){
            //  Another opponent, most likely.
            fighter.without_damage.fill(0);
        }else if (opponent_as_before){
            fighter.without_damage[*m_last_move]++;
        }else{
            fighter.without_damage[*m_last_move] = 0;
        }
    }
    if (m_dynamax_turns > 0){
        m_dynamax_turns--;
    }
}

bool BattleRunner::takes_too_long(){
    if (m_turns <= m_plan.most_turns){
        return false;
    }
    fail(std::format("The battle takes more than {} turns.", m_plan.most_turns));
    return true;
}

void BattleRunner::on_menu(const BattleView& view){
    judge_guesses();
    judge_replacement();
    judge_last_move(view, REFUSAL_BACK_TO_MENU);
    m_signs = Signs();
    m_party_looks = 0;
    m_row_tried.fill(false);
    m_opponent_hp_reads |= view.opponent_hp >= 0;
    m_menu_own_hp = view.own_hp;
    m_menu_opponent_hp = view.opponent_hp;
    if (takes_too_long()){
        return;
    }

    if (!go_to_row(BattleScene::MENU, 0)){
        return;
    }
    m_driver.press(BUTTON_A, 400ms);
    const BattleView after = look_until(3000ms, [](const BattleView& now){ return now.scene != BattleScene::MENU && now.scene != BattleScene::OTHER; });
    if (after.scene == BattleScene::MOVES){
        on_moves(after);
    }else if (after.scene != BattleScene::MENU){
        //  No list: a move that goes on, or no PP left at all.
        send_move(std::nullopt, view);
    }
}

void BattleRunner::send_move(std::optional<size_t> move, const BattleView& view){
    m_move_sent = true;
    m_last_move = move;
    m_move_time = m_driver.now();
    m_own_hp_before = view.own_hp >= 0 ? view.own_hp : m_menu_own_hp;
    m_opponent_hp_before = view.opponent_hp >= 0 ? view.opponent_hp : m_menu_opponent_hp;
}

bool BattleRunner::wants_dynamax() const{
    if (m_dynamax_used || m_dynamax_tries >= MOST_DYNAMAX_TRIES){
        return false;
    }
    if (m_adviser != nullptr){
        return m_adviser->wants_dynamax();
    }
    const BattlePokemonPlan& plan = active_plan();
    switch (plan.dynamax){
    case BattleDynamax::NEVER:
        return false;
    case BattleDynamax::AT_ONCE:
        return true;
    case BattleDynamax::AFTER_OPENING:
        return !plan.opening || m_fighters[m_rows[0]].openings_used >= plan.opening_times;
    }
    return false;
}

bool BattleRunner::choose_dynamax(){
    m_dynamax_tries++;
    m_driver.dpad(DPAD_LEFT, 500ms);
    if (m_driver.look().scene == BattleScene::MOVES){
        m_driver.log("The game does not offer a Dynamax now.");
        return true;
    }
    m_driver.press(BUTTON_A, 800ms);
    const BattleView view = look_until(3000ms, [](const BattleView& now){ return now.scene == BattleScene::MOVES; });
    if (view.scene != BattleScene::MOVES){
        return false;
    }
    m_driver.log("Dynamax.");
    m_dynamax_used = true;
    m_dynamax_chosen = true;
    m_dynamax_turns = DYNAMAX_TURNS;
    return true;
}

void BattleRunner::on_moves(const BattleView& view){
    judge_guesses();
    judge_replacement();
    judge_last_move(view, REFUSAL_BACK_TO_LIST);
    m_signs = Signs();
    m_party_looks = 0;
    m_row_tried.fill(false);
    m_opponent_hp_reads |= view.opponent_hp >= 0;
    if (takes_too_long()){
        return;
    }

    if (wants_dynamax() && !choose_dynamax()){
        return;
    }

    BattleMoment moment;
    if (m_plan.read_moves){
        moment.moves = m_driver.read_moves();
    }
    for (size_t c = 0; c < BATTLE_MOVES; c++){
        moment.states[c] = BattleMoveState{
            .blocked = m_blocked[c],
            .refusals = active().refusals[c],
            .without_damage = active().without_damage[c],
        };
    }
    moment.openings_used = active().openings_used;
    moment.dynamaxed = m_dynamax_turns > 0;
    std::optional<size_t> move;
    if (m_adviser != nullptr){
        move = m_adviser->choose_move(moment);
    }
    if (!move){
        move = choose_battle_move(active_plan(), moment, m_plan.dynamax_first_attack);
    }
    if (!move){
        if (++m_all_blocked >= 3){
            fail("The game takes none of the four moves.");
            return;
        }
        m_blocked.fill(false);
        m_driver.press(BUTTON_B, 700ms);
        return;
    }
    if (!go_to_row(BattleScene::MOVES, *move)){
        if (m_driver.look().scene == BattleScene::MOVES){
            //  A Pokemon with fewer moves.
            m_blocked[*move] = true;
        }
        return;
    }
    m_driver.log(std::format("Turn {}: Pokemon {} uses move {}.", m_turns, m_rows[0] + 1, *move + 1));
    m_driver.press(BUTTON_A, 500ms);
    send_move(move, view);
}

void BattleRunner::on_replacement(const BattleView& view){
    if (++m_party_looks > MOST_PARTY_LOOKS){
        fail("The next Pokemon could not be sent in.");
        return;
    }
    //  The list is known after all.
    m_guesses = 0;
    if (m_sent_in && m_signs.own_empty){
        //  It fainted before its first turn.
        judge_replacement();
        m_signs.own_empty = true;
    }else if (m_sent_in){
        //  The game did not take it.
        m_fighters[m_rows[*m_sent_in]].fainted = true;
    }
    m_sent_in.reset();
    //  The list was opened by mistake: the one who fights still has HP.
    if (view.party_hp[0] > 0 && !m_signs.own_empty && m_party_looks <= 2){
        m_driver.press(BUTTON_B, 900ms);
        return;
    }
    if (view.party_hp[0] <= 0 || m_signs.own_empty){
        active().fainted = true;
    }
    //  Who fainted before the program started, and rows without a Pokemon.
    if (std::any_of(view.party_hp.begin(), view.party_hp.end(), [](double hp){ return hp > 0; })){
        for (size_t row = 1; row < m_rows.size() && row < BATTLE_PARTY; row++){
            m_fighters[m_rows[row]].fainted |= view.party_hp[row] <= 0;
        }
    }

    std::optional<size_t> next;
    if (m_adviser != nullptr){
        std::vector<size_t> healthy;
        for (size_t row = 1; row < m_rows.size() && row < BATTLE_PARTY; row++){
            if (!m_row_tried[row] && !m_fighters[m_rows[row]].fainted){
                healthy.emplace_back(row);
            }
        }
        if (healthy.size() > 1){
            next = m_adviser->choose_next(healthy);
        }
    }
    //  In the order of the team, without the ones who fainted. When nobody is
    //  left by that, whoever was not tried yet.
    for (bool all : {false, true}){
        if (next){
            break;
        }
        for (size_t row = 1; row < m_rows.size() && row < BATTLE_PARTY; row++){
            if (m_row_tried[row] || (!all && m_fighters[m_rows[row]].fainted)){
                continue;
            }
            if (!next || m_rows[row] < m_rows[*next]){
                next = row;
            }
        }
    }
    if (!next){
        m_row_tried.fill(false);
        m_driver.press(BUTTON_B, 900ms);
        return;
    }
    m_row_tried[*next] = true;
    if (!go_to_row(BattleScene::PARTY, *next)){
        return;
    }
    m_driver.press(BUTTON_A, 800ms);
    m_driver.press(BUTTON_A, 800ms);
    const BattleView after = look_until(3000ms, [](const BattleView& now){ return now.scene != BattleScene::PARTY; });
    if (after.scene == BattleScene::PARTY){
        //  Out of the list on the Pokemon, if that is open.
        m_driver.press(BUTTON_B, 700ms);
        return;
    }
    //  The game can still refuse it, and show the list again.
    m_sent_in = *next;
    m_move_sent = false;
    m_signs = Signs();
}

//  The battle goes on: whoever was sent in is there.
void BattleRunner::judge_replacement(){
    if (m_sent_in){
        const size_t row = *m_sent_in;
        m_sent_in.reset();
        replace_active(row);
    }
}

void BattleRunner::replace_active(size_t row){
    m_driver.log(std::format("The next Pokemon comes in: {}.", m_rows[row] + 1));
    std::swap(m_rows[0], m_rows[row]);
    active().fainted = false;
    m_move_sent = false;
    m_last_move.reset();
    m_blocked.fill(false);
    m_all_blocked = 0;
    m_dynamax_turns = 0;
    m_dynamax_chosen = false;
    m_turns++;
    m_signs = Signs();
    m_row_tried.fill(false);
    m_progress = m_driver.now();
}


template <typename Condition>
BattleView BattleRunner::look_until(Milliseconds timeout, Condition&& condition){
    const WallClock deadline = m_driver.now() + m_driver.fitted(timeout);
    while (true){
        const BattleView view = m_driver.look();
        if (condition(view) || m_driver.now() >= deadline){
            return view;
        }
        m_driver.wait(100ms);
    }
}

bool BattleRunner::go_to_row(BattleScene scene, size_t row){
    size_t still = 0;
    std::optional<size_t> last;
    for (size_t c = 0; c < 3 * BATTLE_PARTY; c++){
        const BattleView view = m_driver.look();
        if (view.scene != scene){
            return false;
        }
        if (view.row == row){
            return true;
        }
        still = view.row == last ? still + 1 : 0;
        if (still >= 3){
            return false;
        }
        last = view.row;
        m_driver.dpad(view.row < row ? DPAD_DOWN : DPAD_UP, 300ms);
    }
    return false;
}



}
}
}
