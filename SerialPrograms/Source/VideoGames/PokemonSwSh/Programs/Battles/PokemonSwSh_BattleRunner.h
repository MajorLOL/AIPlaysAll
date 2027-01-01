/*  PokemonSwSh Battles: plays one battle after the other
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  What the Battle Tower and the Champion Cup share: which move, when to Dynamax,
 *  who comes in after a faint, what ended a battle, and the way through the texts
 *  and questions to the next battle.
 *
 *  It looks before each press. In a battle it goes through the texts with B, so
 *  that it never presses A on a menu that just came up. Between two battles it
 *  takes the first answer of each question.
 *
 */

#ifndef PokemonAutomation_PokemonSwSh_BattleRunner_H
#define PokemonAutomation_PokemonSwSh_BattleRunner_H

#include <stddef.h>
#include <stdint.h>
#include <array>
#include <optional>
#include <string>
#include <string_view>
#include <vector>
#include "Common/Cpp/Time.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"
#include "PokemonSwSh_BattleScreens.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{


enum class BattleDynamax{
    NEVER,
    AT_ONCE,
    AFTER_OPENING,
};

//  How the player wants one of their Pokemon to fight.
struct BattlePokemonPlan{
    //  The move to start with (0 to 3), and how many times.
    std::optional<size_t> opening = std::nullopt;
    size_t opening_times = 1;
    //  The attacks, the best one first. A move that is in none of them is only
    //  used when nothing else is left.
    std::vector<size_t> attacks{0, 1, 2, 3};
    BattleDynamax dynamax = BattleDynamax::NEVER;
};

struct BattlePlan{
    //  In the order in which they come in. The first one starts.
    std::vector<BattlePokemonPlan> team;
    //  Read the PP and how effective each move is.
    bool read_moves = true;
    //  Read the prize money in the texts.
    bool read_money = false;
    //  Choose the team in the list before the battle, the first ones from the
    //  top. Without it that list is left with B.
    bool choose_team = false;
    //  While Dynamaxed the first attack, whatever else is more effective: G-Max
    //  Gold Rush comes from a Normal move only.
    bool dynamax_first_attack = false;
    //  The battles give Exp., so a question in one can be whether to forget a move.
    bool gives_exp = false;
    //  Take a few steps when nobody answers at the desk. Not where a shop is next to it.
    bool walk_to_desk = false;
    size_t most_turns = 150;
};


//  What a move did so far.
struct BattleMoveState{
    //  The game refused it this turn.
    bool blocked = false;
    //  Times in this battle that the game refused it, such as for a Choice item.
    size_t refusals = 0;
    //  Times in a row that the HP of the opponent did not change.
    size_t without_damage = 0;
};

struct BattleMoment{
    BattleMoves moves;
    std::array<BattleMoveState, BATTLE_MOVES> states;
    //  How many times the opening move was used.
    size_t openings_used = 0;
    //  All moves that do no damage are Max Guard then.
    bool dynamaxed = false;
};

//  The move to use, or nothing if the game refused all four.
std::optional<size_t> choose_battle_move(
    const BattlePokemonPlan& plan, const BattleMoment& moment,
    bool dynamax_first_attack = false
);


enum class BattleEnd{
    WON,
    LOST,
    //  The battle is over, but what was on the screen does not say who won.
    UNCLEAR,
};

//  The Switch, or a made-up game in the tests.
class BattleDriver{
public:
    virtual ~BattleDriver() = default;

    //  What is on the screen, once all presses are done.
    virtual BattleView look() = 0;
    virtual BattleMoves read_moves() = 0;
    //  In the text box.
    virtual std::string read_text() = 0;

    virtual void press(Button button, Milliseconds release) = 0;
    virtual void dpad(DpadPosition direction, Milliseconds release) = 0;
    //  A few steps to the person at the desk.
    virtual void step_to_desk() = 0;
    virtual void wait(Milliseconds duration) = 0;
    virtual WallClock now() = 0;
    //  A timeout, fitted to how slow the hardware is.
    virtual Milliseconds fitted(Milliseconds timeout){
        return timeout;
    }
    virtual void log(std::string_view line) = 0;
};

//  What a program counts.
class BattleListener{
public:
    virtual ~BattleListener() = default;
    virtual void on_battle_start(){}
    //  "back": the player is at the desk again, instead of on the way to the
    //  next battle. False: stop here.
    virtual bool on_battle_end(BattleEnd end, bool back) = 0;
    //  The player can walk. "battles": how many there were since the last time,
    //  none at the start. False: stop here.
    virtual bool on_desk(size_t battles){
        return true;
    }
    virtual void on_money(uint32_t amount){}
};

//  Somebody who knows more of a battle than the plan does, such as which Pokemon fight.
//  An answer of "nothing" leaves it to the plan.
class BattleAdviser{
public:
    virtual ~BattleAdviser() = default;
    //  While the list of moves shows. The runner takes care that it is tried a few times
    //  a battle at most.
    virtual bool wants_dynamax() = 0;
    virtual std::optional<size_t> choose_move(const BattleMoment& moment) = 0;
    //  After a faint. "rows": those in the list who can come in.
    virtual std::optional<size_t> choose_next(const std::vector<size_t>& rows) = 0;
    //  While the battle menu shows: another opponent than at the menu before it. False
    //  when that is not known.
    virtual bool is_new_opponent() const = 0;
};


class BattleRunner{
public:
    BattleRunner(
        BattleDriver& driver, BattleListener& listener, const BattlePlan& plan,
        BattleAdviser* adviser = nullptr
    );

    //  Until the listener says stop: nothing. Otherwise why it cannot go on.
    std::optional<std::string> run();

private:
    //  One of the Pokemon in the battle.
    struct Fighter{
        size_t openings_used = 0;
        std::array<size_t, BATTLE_MOVES> refusals{};
        std::array<size_t, BATTLE_MOVES> without_damage{};
        bool fainted = false;
    };
    //  What ended, if the screen says so.
    struct Signs{
        bool fade = false;
        bool own_empty = false;
        bool opponent_empty = false;
        bool prize = false;
        //  The text of the loser, in English.
        bool lost = false;
        //  After the dark: a text box as people outside of a battle have it, or a question.
        bool talk = false;
        bool asked = false;
        size_t questions = 0;
        size_t texts = 0;
    };

    void fail(std::string message);

    void start_battle();
    //  "back": the player can walk. "next": the menu of the next battle shows.
    void end_battle(bool back, bool next);
    BattleEnd who_won(bool next) const;
    //  Nobody but the one who fights can still fight.
    bool is_last_one() const;

    void in_battle(const BattleView& view);
    void between_battles(const BattleView& view);

    void on_menu(const BattleView& view);
    void on_moves(const BattleView& view);
    void on_replacement(const BattleView& view);
    void replace_active(size_t row);
    void judge_replacement();
    void guess_next_pokemon();
    void judge_guesses();
    bool takes_too_long();
    void on_team_choice(const BattleView& view);
    void on_question(bool decline);
    void on_unknown(const BattleView& view);
    void on_desk();
    std::string read_text();
    void read_prize();

    //  The next battle, instead of the next turn of this one.
    bool is_next_battle(const BattleView& view) const;
    //  The last Pokemon of one side has fainted, and the screen went dark. It can
    //  also flash in a battle: only for a screen that a battle does not have.
    bool is_over() const;
    //  Whether a question can be one after the battle, which gets the first answer.
    bool can_ask_to_go_on() const;

    //  What came of the last move, now that the battle menu or the list shows.
    void judge_last_move(const BattleView& view, Milliseconds refusal_time);
    void send_move(std::optional<size_t> move, const BattleView& view);
    bool wants_dynamax() const;
    //  False: the list of moves does not show any more.
    bool choose_dynamax();
    //  Looks at the list after each press. False: the cursor did not get there.
    bool go_to_row(BattleScene scene, size_t row);
    template <typename Condition>
    BattleView look_until(Milliseconds timeout, Condition&& condition);

    Fighter& active(){
        return m_fighters[m_rows[0]];
    }
    const BattlePokemonPlan& active_plan() const{
        return m_plan.team[m_rows[0]];
    }

private:
    BattleDriver& m_driver;
    BattleListener& m_listener;
    const BattlePlan& m_plan;
    BattleAdviser* const m_adviser;

    std::optional<std::string> m_failure;
    bool m_stop = false;
    //  When a battle, a turn or a Pokemon last ended, when the screen last showed
    //  something that is known, and when a button was last pressed without it.
    WallClock m_progress;
    WallClock m_known;
    WallClock m_nudged;
    size_t m_nudges = 0;

    //  The battle.
    bool m_in_battle = false;
    bool m_had_battle = false;
    size_t m_turns = 0;
    std::vector<Fighter> m_fighters;
    //  Who of the team is on which row of the list. The one who fights is on the
    //  first row, and changes places with the one who comes in.
    std::vector<size_t> m_rows;
    std::array<bool, BATTLE_PARTY> m_row_tried{};
    size_t m_party_looks = 0;
    //  The row that was sent in, until the battle goes on with it or the list comes back.
    std::optional<size_t> m_sent_in;
    //  Buttons were pressed on a screen that is not known, which can have sent in
    //  the next Pokemon.
    bool m_blind = false;
    size_t m_guesses = 0;
    bool m_opponent_hp_reads = false;
    bool m_dynamax_used = false;
    size_t m_dynamax_tries = 0;
    size_t m_dynamax_turns = 0;
    Signs m_signs;

    //  The turn.
    std::array<bool, BATTLE_MOVES> m_blocked{};
    size_t m_all_blocked = 0;
    bool m_move_sent = false;
    bool m_dynamax_chosen = false;
    std::optional<size_t> m_last_move;
    WallClock m_move_time;
    double m_own_hp_before = -1;
    double m_opponent_hp_before = -1;
    double m_menu_own_hp = -1;
    double m_menu_opponent_hp = -1;

    //  Since the last battle, or the last time at the desk.
    bool m_at_desk = false;
    size_t m_battles_since_desk = 0;
    size_t m_desk_tries = 0;
    size_t m_chosen = 0;
    size_t m_choice_looks = 0;
    //  The amounts that the texts at the end of this battle gave.
    std::vector<uint32_t> m_money;
    std::string m_last_text;
};



}
}
}
#endif
