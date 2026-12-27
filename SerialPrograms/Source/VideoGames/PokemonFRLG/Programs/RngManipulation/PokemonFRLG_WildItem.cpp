/*  Wild Item
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cmath>
#include <map>
#include "PokemonFRLG_RngTargetSearch.h"
#include "PokemonFRLG_WildPid.h"
#include "PokemonFRLG_WildItem.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{

using namespace Pokemon;


WildItems wild_items(const std::string& species){
    //  (Of the species that are in the encounter tables of these two games.)
    static const std::map<std::string, WildItems> ITEMS{
        {"abra",        {"", "Twisted Spoon"}},
        {"arbok",       {"", "Poison Barb"}},
        {"chansey",     {"", "Lucky Egg"}},
        {"clefairy",    {"", "Moon Stone"}},
        {"cubone",      {"", "Thick Club"}},
        {"dewgong",     {"Aspear Berry", "Never-Melt Ice"}},
        {"ditto",       {"", "Metal Powder"}},
        {"dragonair",   {"", "Dragon Fang"}},
        {"fearow",      {"", "Sharp Beak"}},
        {"graveler",    {"", "Hard Stone"}},
        {"growlithe",   {"Rawst Berry", ""}},
        {"haunter",     {"", "Spell Tag"}},
        {"jigglypuff",  {"Oran Berry", ""}},
        {"kadabra",     {"", "Twisted Spoon"}},
        {"machoke",     {"", "Focus Band"}},
        {"magneton",    {"", "Magnet"}},
        {"marowak",     {"", "Thick Club"}},
        {"meowth",      {"", "Nugget"}},
        {"misdreavus",  {"", "Spell Tag"}},
        {"onix",        {"", "Hard Stone"}},
        {"paras",       {"Tiny Mushroom", "Big Mushroom"}},
        {"parasect",    {"Tiny Mushroom", "Big Mushroom"}},
        {"raticate",    {"Oran Berry", "Sitrus Berry"}},
        {"sandslash",   {"", "Soft Sand"}},
        {"seel",        {"Aspear Berry", ""}},
        {"sentret",     {"", "Oran Berry"}},
        {"shellder",    {"Pearl", "Big Pearl"}},
        {"skarmory",    {"", "Sharp Beak"}},
        {"staryu",      {"Stardust", "Star Piece"}},
        {"swinub",      {"Aspear Berry", ""}},
        {"venomoth",    {"", "Silver Powder"}},
        {"vulpix",      {"Rawst Berry", ""}},
    };
    const auto iter = ITEMS.find(species);
    return iter == ITEMS.end() ? WildItems() : iter->second;
}


uint32_t wild_item_start(const AdvRngState& state){
    uint32_t low = state.s3;
    for (size_t rejected = count_rejected_pids(state); rejected > 0; rejected--){
        low = lcrng_next(lcrng_next(low));
    }
    return state.method == AdvRngMethod::Method2 || state.method == AdvRngMethod::Method4 ? lcrng_next(low) : low;
}

namespace{

//  45% nothing, 50% the common item, 5% the rare one.
WildItemRoll roll_of(uint32_t state){
    const uint32_t roll = (state >> 16) % 100;
    return roll < 45 ? WildItemRoll::NOTHING : roll < 95 ? WildItemRoll::COMMON : WildItemRoll::RARE;
}
uint32_t advanced(uint32_t state, uint32_t advances){
    for (uint32_t c = 0; c < advances; c++){
        state = lcrng_next(state);
    }
    return state;
}
bool holds_item(const WildItems& items, WildItemRoll roll){
    return (roll == WildItemRoll::COMMON && !items.common.empty()) || (roll == WildItemRoll::RARE && !items.rare.empty());
}

}

WildItemRoll wild_item_roll(uint32_t start, uint32_t distance){
    return roll_of(advanced(start, distance));
}


WildItemDistance::WildItemDistance(uint32_t distance){
    //  Before the first catch: the number of the user first, then those around
    //  it, and those around twice as many.
    const double twice = 2.0 * distance - 3;
    double sum = 0;
    for (uint32_t c = LOWEST; c <= HIGHEST; c++){
        const double away = std::abs((double)c - (double)distance);
        const double away_twice = std::abs((double)c - twice);
        m_weights.emplace_back((away < 0.5 ? 6.0 : 0) + 1 / (1 + away) + 1 / (3 + away_twice) + 0.02);
        sum += m_weights.back();
    }
    for (double& weight : m_weights){
        weight /= sum;
    }
}

void WildItemDistance::add(const std::vector<AdvRngState>& hits, const WildItems& items, bool held){
    if (hits.empty()){
        return;
    }
    //  A catch is now and then taken for one on another advance, and the
    //  distance may slip now and then: one that does not fit does not rule a
    //  number out for good.
    const double WRONG = 0.03;
    m_catches++;
    std::vector<double> fits(m_weights.size(), 0);
    for (const AdvRngState& hit : hits){
        uint32_t state = advanced(wild_item_start(hit), LOWEST);
        for (double& fit : fits){
            fit += holds_item(items, roll_of(state)) == held ? 1 - WRONG : WRONG;
            state = lcrng_next(state);
        }
    }
    double sum = 0;
    for (size_t c = 0; c < m_weights.size(); c++){
        m_weights[c] *= fits[c];
        sum += m_weights[c];
    }
    for (double& weight : m_weights){
        weight /= sum;
    }
}

double WildItemDistance::chance(uint32_t start, WildItemRoll item) const{
    double chance = 0;
    uint32_t state = advanced(start, LOWEST);
    for (double weight : m_weights){
        if (roll_of(state) == item){
            chance += weight;
        }
        state = lcrng_next(state);
    }
    return chance;
}

uint32_t WildItemDistance::distance() const{
    return LOWEST + (uint32_t)(std::max_element(m_weights.begin(), m_weights.end()) - m_weights.begin());
}

double WildItemDistance::certainty() const{
    return *std::max_element(m_weights.begin(), m_weights.end());
}


bool find_wild_item_target(
    WildItemTarget& target,
    uint16_t seed, uint64_t first, uint64_t last, AdvRngMethod method,
    const std::vector<AdvEncounterSlot>& slots, bool super_rod,
    const WildItemWish& wish, const WildItemDistance& distance,
    const std::set<uint64_t>& tried
){
    //  A reset with everything around it, without the wait for the advances.
    const double SECONDS_PER_RESET = 90;
    //  Hitting an advance takes several resets: less than this is no target.
    const double LEAST_CHANCE = 0.02;

    target = WildItemTarget();
    double best_rate = 0;
    AdvRngWildSearcher searcher(seed, first, slots, method);
    for (uint64_t c = first; c <= last; c++, searcher.advance_state()){
        const double seconds = SECONDS_PER_RESET + static_cast<double>(c) / ADVANCES_PER_SECOND;
        if (best_rate * seconds >= 1){
            //  Even a sure one takes longer from here on.
            break;
        }
        const AdvWildPokemonResult pokemon = searcher.generate_pokemon(super_rod);
        if (pokemon.species != wish.species || tried.count(c) != 0){
            continue;
        }
        if (wish.shiny){
            const uint16_t value = (uint16_t)((pokemon.pid >> 16) ^ (pokemon.pid & 0xffff) ^ wish.tid_xor_sid);
            if (value >= 8){
                continue;
            }
        }
        //  One that hardly ever comes is no target (wild_pid_warning()).
        if (count_rejected_pids(searcher.state) >= 220){
            continue;
        }
        const double chance = distance.chance(wild_item_start(searcher.state), wish.item);
        const double rate = chance / seconds;
        if (chance >= LEAST_CHANCE && rate > best_rate){
            best_rate = rate;
            target.advances = c;
            target.chance = chance;
        }
    }
    return best_rate > 0;
}

bool parse_tid_and_sid(const std::string& text, uint16_t& tid, uint16_t& sid){
    uint32_t numbers[2] = {0, 0};
    size_t digits[2] = {0, 0};
    size_t at = 0;
    for (char c : text){
        if (c == ' '){
            continue;
        }
        if (c == '/' && at == 0){
            at = 1;
            continue;
        }
        if (c < '0' || c > '9' || digits[at] == 5){
            return false;
        }
        numbers[at] = numbers[at] * 10 + (uint32_t)(c - '0');
        digits[at]++;
    }
    if (digits[0] == 0 || digits[1] == 0 || numbers[0] > 65535 || numbers[1] > 65535){
        return false;
    }
    tid = (uint16_t)numbers[0];
    sid = (uint16_t)numbers[1];
    return true;
}


}
}
}
