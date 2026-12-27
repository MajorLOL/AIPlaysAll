/*  Battle Tower Logic
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 *  What the Battle Tower program decides, without the screen and the controller: which move, which Pokemon
 *  next, who won, and how far the streak is.
 *
 */

#ifndef PokemonAutomation_PokemonBDSP_BattleTowerLogic_H
#define PokemonAutomation_PokemonBDSP_BattleTowerLogic_H

#include <stddef.h>
#include <stdint.h>
#include <array>
#include <optional>
#include <set>
#include <string>
#include <vector>
#include "PokemonBDSP/Inference/Battles/PokemonBDSP_MoveListReader.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{
namespace BattleTowerLogic{


//  A single battle is with three of your own. A set is seven battles.
const size_t TEAM_SIZE = 3;
const size_t BATTLES_IN_SET = 7;


//  ---- Moves ----

//  The moves (0 to 3) from the one to use first to the one to use last.
using MoveOrder = std::array<size_t, MOVE_SLOTS>;

//  Every order there is, "1, 2, 3, 4" first.
std::vector<MoveOrder> all_move_orders();
std::string to_string(const MoveOrder& order);      //  "1, 2, 3, 4"


//  Remembers which moves do nothing to the opponent. For when the game shows no label, and for abilities
//  and items that the label leaves out.
class MoveMemory{
public:
    static constexpr size_t USELESS_AFTER = 2;

    void clear();
    //  At the start of each of our turns. "same" = both Pokemon are the same as at the last turn.
    void new_turn(bool same, std::optional<double> opponent_hp);
    void used(size_t move);
    //  Used at least twice on this opponent, and its HP did not go down in the last times.
    bool is_useless(size_t move) const;

private:
    std::array<size_t, MOVE_SLOTS> m_idle{};
    std::optional<double> m_hp;
    std::optional<size_t> m_used;
};


//  The best move: super effective first, then the others in the order of the user, then not very effective,
//  then what turned out to do nothing, then no effect. Never one without PP or one of "refused".
//  Nothing if there is none.
std::optional<size_t> choose_move(
    const MoveList& list, const MoveOrder& order,
    const MoveMemory& memory, const std::set<size_t>& refused
);


//  ---- The team ----

//  In a battle the list of Pokemon starts with the one that is fighting: whoever is sent in changes places
//  with it. This follows who is where.
class TeamOrder{
public:
    void clear();
    void sent_in(size_t row);
    size_t active() const{ return m_rows[0]; }  //  0 for the one that was picked first.

private:
    std::array<size_t, TEAM_SIZE> m_rows{0, 1, 2};
};


struct HpNumbers{
    int now;
    int full;
};
//  Every "72/204" in a text, from the top. The list of Pokemon has one on each row.
std::vector<HpNumbers> parse_hp_numbers(const std::string& text);

//  The first row that can fight, except the top one and the ones that were already tried.
std::optional<size_t> next_fighter(const std::vector<HpNumbers>& rows, const std::set<size_t>& tried);


//  ---- The result ----

enum class BattleResult{
    WON,
    LOST,
    UNCLEAR,
};
const char* to_string(BattleResult result);

//  The game says who won in words. This goes by the HP bars instead, which are the same in every language.
//  "own_empty" and "opponent_empty": the last thing seen of each bar. "fainted": how many of ours were replaced
//  after they fainted. If those do not agree it is unclear.
BattleResult infer_result(bool own_empty, bool opponent_empty, size_t fainted);


//  Counts battles, sets and the streak.
class TowerRecord{
public:
    //  "won_in_set": what was already won in the running set.
    explicit TowerRecord(size_t won_in_set = 0);

    //  The three Pokemon are only picked at the start of a set. So this also says how an unclear battle ended:
    //  lost, except the seventh, which was most likely won.
    //  Returns false if the last set was cut short, or if a battle was counted wrong.
    bool team_picked();
    //  A battle that starts without that: the last one was won.
    void battle_started();
    void battle_ended(BattleResult result);

    uint64_t battles() const{ return m_battles; }
    uint64_t wins() const{ return m_wins; }
    uint64_t losses() const{ return m_losses; }
    uint64_t unclear() const{ return m_unclear; }   //  Not known yet, or never.
    uint64_t sets() const{ return m_sets; }         //  Seven won.
    uint64_t streak() const{ return m_streak; }
    size_t won_in_set() const{ return m_won_in_set; }

    //  "max_sets": 0 for no limit.
    bool should_stop(uint64_t max_sets, bool stop_at_loss) const;

private:
    void add_win();
    void add_loss();

    uint64_t m_battles = 0;
    uint64_t m_wins = 0;
    uint64_t m_losses = 0;
    uint64_t m_unclear = 0;
    uint64_t m_sets = 0;
    uint64_t m_streak = 0;
    size_t m_won_in_set;
    bool m_waiting = false;     //  The last battle is unclear.
};



}
}
}
}
#endif
