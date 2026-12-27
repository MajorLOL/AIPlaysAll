/*  Battle Tower Logic
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 */

#include <algorithm>
#include <regex>
#include <utility>
#include "PokemonBDSP_BattleTowerLogic.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{
namespace BattleTowerLogic{


std::vector<MoveOrder> all_move_orders(){
    std::vector<MoveOrder> ret;
    MoveOrder order{0, 1, 2, 3};
    do{
        ret.emplace_back(order);
    }while (std::next_permutation(order.begin(), order.end()));
    return ret;
}
std::string to_string(const MoveOrder& order){
    std::string ret;
    for (size_t move : order){
        ret += ret.empty() ? "" : ", ";
        ret += std::to_string(move + 1);
    }
    return ret;
}


void MoveMemory::clear(){
    m_idle.fill(0);
    m_hp.reset();
    m_used.reset();
}
void MoveMemory::new_turn(bool same, std::optional<double> opponent_hp){
    if (!same){
        clear();
    }else if (m_used && m_hp && opponent_hp){
        //  Half a percent is about two pixels of the bar.
        if (*opponent_hp > *m_hp - 0.005){
            m_idle[*m_used]++;
        }else{
            m_idle[*m_used] = 0;
        }
    }
    m_hp = opponent_hp;
    m_used.reset();
}
void MoveMemory::used(size_t move){
    m_used = move;
}
bool MoveMemory::is_useless(size_t move) const{
    return m_idle[move] >= USELESS_AFTER;
}


static int move_rank(const MoveSlot& move, bool useless){
    if (move.label == MoveLabel::NO_EFFECT){
        return 0;
    }
    if (useless){
        return 1;
    }
    switch (move.label){
    case MoveLabel::NOT_VERY_EFFECTIVE:
        return 2;
    case MoveLabel::SUPER_EFFECTIVE:
        return 4;
    default:
        return 3;
    }
}
std::optional<size_t> choose_move(
    const MoveList& list, const MoveOrder& order,
    const MoveMemory& memory, const std::set<size_t>& refused
){
    std::optional<size_t> ret;
    int best = -1;
    for (size_t slot : order){
        const MoveSlot& move = list.moves[slot];
        if (!move.present || move.out_of_pp || refused.contains(slot)){
            continue;
        }
        const int rank = move_rank(move, memory.is_useless(slot));
        if (rank > best){
            best = rank;
            ret = slot;
        }
    }
    return ret;
}


void TeamOrder::clear(){
    m_rows = {0, 1, 2};
}
void TeamOrder::sent_in(size_t row){
    if (row < m_rows.size()){
        std::swap(m_rows[0], m_rows[row]);
    }
}


std::vector<HpNumbers> parse_hp_numbers(const std::string& text){
    //  Between the two numbers the text reader can see another thin line than the slash.
    static const std::regex NUMBERS("(^|[^0-9])([0-9]{1,3}) ?[/|\\\\] ?([0-9]{1,3})(?![0-9])");
    std::vector<HpNumbers> ret;
    for (std::sregex_iterator iter(text.begin(), text.end(), NUMBERS), end; iter != end; ++iter){
        const HpNumbers hp{std::stoi((*iter)[2].str()), std::stoi((*iter)[3].str())};
        if (hp.full > 0 && hp.now <= hp.full){
            ret.emplace_back(hp);
        }
    }
    return ret;
}

std::optional<size_t> next_fighter(const std::vector<HpNumbers>& rows, const std::set<size_t>& tried){
    for (size_t row = 1; row < rows.size(); row++){
        if (rows[row].now > 0 && !tried.contains(row)){
            return row;
        }
    }
    return std::nullopt;
}


const char* to_string(BattleResult result){
    switch (result){
    case BattleResult::WON:     return "won";
    case BattleResult::LOST:    return "lost";
    case BattleResult::UNCLEAR: return "unclear";
    }
    return "?";
}

BattleResult infer_result(bool own_empty, bool opponent_empty, size_t fainted){
    if (own_empty && opponent_empty){
        //  Both went down in the same turn. With one of ours left, that is a win.
        return fainted + 1 < TEAM_SIZE ? BattleResult::WON : BattleResult::UNCLEAR;
    }
    if (opponent_empty){
        return BattleResult::WON;
    }
    if (own_empty){
        return fainted + 1 < TEAM_SIZE ? BattleResult::UNCLEAR : BattleResult::LOST;
    }
    return BattleResult::UNCLEAR;
}


TowerRecord::TowerRecord(size_t won_in_set)
    : m_streak(won_in_set)
    , m_won_in_set(won_in_set)
{}
void TowerRecord::add_win(){
    m_wins++;
    m_streak++;
    m_won_in_set++;
    if (m_won_in_set == BATTLES_IN_SET){
        m_won_in_set = 0;
        m_sets++;
    }
}
void TowerRecord::add_loss(){
    m_losses++;
    m_streak = 0;
    m_won_in_set = 0;
}
bool TowerRecord::team_picked(){
    if (m_waiting){
        m_waiting = false;
        m_unclear--;
        if (m_won_in_set + 1 == BATTLES_IN_SET){
            add_win();
        }else{
            add_loss();
        }
        return true;
    }
    if (m_won_in_set == 0){
        return true;
    }
    m_won_in_set = 0;
    return false;
}
void TowerRecord::battle_started(){
    if (m_waiting){
        m_waiting = false;
        m_unclear--;
        add_win();
    }
}
void TowerRecord::battle_ended(BattleResult result){
    m_battles++;
    switch (result){
    case BattleResult::WON:
        add_win();
        break;
    case BattleResult::LOST:
        add_loss();
        break;
    case BattleResult::UNCLEAR:
        m_unclear++;
        m_waiting = true;
        break;
    }
}
bool TowerRecord::should_stop(uint64_t max_sets, bool stop_at_loss) const{
    return (max_sets != 0 && m_sets >= max_sets) || (stop_at_loss && m_losses > 0);
}



}
}
}
}
