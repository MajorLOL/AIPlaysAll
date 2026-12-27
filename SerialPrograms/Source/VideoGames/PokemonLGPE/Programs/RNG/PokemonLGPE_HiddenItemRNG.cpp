/*  LGPE Hidden Item RNG
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include "CommonTools/OCR/OCR_StringNormalization.h"
#include "CommonTools/OCR/OCR_TextMatcher.h"
#include "PokemonLGPE_HiddenItemRNG.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLGPE{


bool next_sleep_text(Xoroshiro128Plus& rng){
    rng.nextInt(121);
    return (rng.next() & 1) != 0;
}

const char* item_of_roll(uint64_t roll){
    //  50, 100, 125, 1 and 25 of the 301.
    if (roll < 50){
        return "Poke Ball";
    }
    if (roll < 150){
        return "Great Ball";
    }
    if (roll < MASTER_BALL_ROLL){
        return "Ultra Ball";
    }
    return roll == MASTER_BALL_ROLL ? "Master Ball" : "10 Ultra Balls";
}
const char* item_after(Xoroshiro128Plus rng, uint64_t lead){
    for (uint64_t c = 0; c < lead; c++){
        rng.next();
    }
    return item_of_roll(rng.nextInt(ITEM_ROLLS));
}


//
//  The state of the generator, from the texts
//

namespace{

//  The search for the 64 bits. The texts are taken in groups. In a group where
//  no number took a second try, the place of every text is known, and so which
//  of the bits it adds up. A group with a second try in it is left out: only how
//  many of them there were counts, for the groups after it.
class TextSearch{
public:
    TextSearch(const std::vector<bool>& texts, const TextSearchOptions& options)
        : m_texts(texts)
        , m_options(options)
    {
        //  Which of the 64 bits are in the last bit of each number. The
        //  generator only shifts and adds without carrying, so its state is a
        //  sum of what every bit does by itself.
        const size_t numbers = texts.size() * 2 + options.max_start + MAX_AGAIN + 2;
        m_masks.assign(numbers, 0);
        m_fixed.assign(numbers, 0);
        for (int bit = 0; bit < 64; bit++){
            Xoroshiro128Plus rng(uint64_t(1) << bit, 0);
            for (uint64_t& mask : m_masks){
                mask |= last_bit(rng) << bit;
            }
        }
        Xoroshiro128Plus rng(0, RNG_FIXED_HALF);
        for (uint8_t& fixed : m_fixed){
            fixed = (uint8_t)last_bit(rng);
        }
    }

    //  All the ways with "again" second tries in the texts that are used, in
    //  groups of "group" texts, and "start" numbers before the first text.
    //  False: out of steps, or stopped.
    bool run(size_t group, uint32_t start, uint32_t again){
        m_group = group;
        m_start = start;
        m_rank = 0;
        m_rows.fill(Row{});
        return go(0, 0, again);
    }

    TextSearchResult& result(){ return m_result; }

    static constexpr size_t MAX_GROUP = 4;
    //  More of them in 72 texts is less likely than 1 in 500.
    static constexpr uint32_t MAX_AGAIN = 12;

private:
    struct Row{
        uint64_t mask = 0;
        uint64_t bit = 0;
    };

    //  (The first number of a state is the sum of its halves: its last bit is
    //  without a carry.)
    static uint64_t last_bit(Xoroshiro128Plus& rng){
        return rng.next() & 1;
    }

    bool go(size_t at, uint32_t used, uint32_t left){
        if ((++m_result.steps & 0xfffff) == 0 && m_options.stop && m_options.stop()){
            return false;
        }
        if (m_result.steps > m_options.max_steps){
            return false;
        }
        if (m_rank == 64 || at + m_group > m_texts.size()){
            //  (With tries left over it is one of the ways with fewer of them.)
            if (left == 0){
                solve();
            }
            return true;
        }
        //  Too few texts are left to know enough bits.
        if (m_rank + (m_texts.size() - at) + MAX_FREE < 64){
            return true;
        }

        //  No second try in this group.
        std::array<uint8_t, MAX_GROUP> added;
        size_t count = 0;
        bool agrees = true;
        for (size_t c = at; c < at + m_group && agrees; c++){
            const size_t number = m_start + used + 2 * c + 1;
            uint64_t mask = m_masks[number];
            uint64_t bit = (uint64_t)m_fixed[number] ^ (uint64_t)m_texts[c];
            while (mask != 0){
                Row& row = m_rows[(size_t)std::countr_zero(mask)];
                if (row.mask == 0){
                    row.mask = mask;
                    row.bit = bit;
                    added[count++] = (uint8_t)std::countr_zero(mask);
                    break;
                }
                mask ^= row.mask;
                bit ^= row.bit;
            }
            agrees = mask != 0 || bit == 0;
        }
        m_rank += count;
        bool go_on = true;
        if (agrees){
            go_on = go(at + m_group, used, left);
        }
        m_rank -= count;
        for (size_t c = 0; c < count; c++){
            m_rows[added[c]] = Row{};
        }

        //  Some of them.
        for (uint32_t c = 1; c <= left && go_on; c++){
            go_on = go(at + m_group, used + c, left - c);
        }
        return go_on;
    }

    //  The 64 bits, from the rows. The bits that are still free are tried.
    void solve(){
        std::array<uint8_t, MAX_FREE> open;
        size_t free_bits = 0;
        for (size_t c = 0; c < 64; c++){
            if (m_rows[c].mask == 0){
                if (free_bits == MAX_FREE){
                    return;
                }
                open[free_bits++] = (uint8_t)c;
            }
        }
        for (uint32_t choice = 0; choice < (uint32_t(1) << free_bits); choice++){
            uint64_t bits = 0;
            for (size_t c = 0; c < free_bits; c++){
                bits |= (uint64_t)((choice >> c) & 1) << open[c];
            }
            //  Each row has its own bit as the lowest one.
            for (size_t c = 64; c-- > 0;){
                const Row& row = m_rows[c];
                if (row.mask != 0){
                    const uint64_t higher = row.mask & ~(uint64_t(1) << c) & bits;
                    bits |= (row.bit ^ (uint64_t)(std::popcount(higher) & 1)) << c;
                }
            }
            check(bits);
        }
    }

    //  Plays it: the same texts, all of them?
    void check(uint64_t bits){
        Xoroshiro128Plus rng(bits, RNG_FIXED_HALF);
        for (uint32_t c = 0; c < m_start; c++){
            rng.next();
        }
        for (const bool text : m_texts){
            if (next_sleep_text(rng) != text){
                return;
            }
        }
        for (const Xoroshiro128PlusState& state : m_result.after){
            if (state.s0 == rng.state.s0 && state.s1 == rng.state.s1){
                return;
            }
        }
        m_result.after.emplace_back(rng.state);
    }

private:
    //  Bits that may be left to try.
    static constexpr size_t MAX_FREE = 6;

    const std::vector<bool>& m_texts;
    const TextSearchOptions& m_options;
    std::vector<uint64_t> m_masks;
    std::vector<uint8_t> m_fixed;

    size_t m_group = 1;
    uint32_t m_start = 0;
    size_t m_rank = 0;
    std::array<Row, 64> m_rows;

    TextSearchResult m_result;
};

}

TextSearchResult find_state(const std::vector<bool>& texts, const TextSearchOptions& options){
    TextSearch search(texts, options);
    if (texts.size() < 64){
        return search.result();
    }
    //  Small groups need fewer texts, large ones fewer steps. The next one is
    //  always the one that takes the fewest steps: each second try more takes
    //  some eight times as many.
    struct Level{
        size_t group;
        uint32_t again = 0;
        uint64_t steps = 1;
    };
    std::array<Level, 3> levels{Level{4}, Level{3}, Level{2}};
    for (;;){
        Level* level = nullptr;
        for (Level& item : levels){
            if (item.again <= TextSearch::MAX_AGAIN && (level == nullptr || item.steps < level->steps)){
                level = &item;
            }
        }
        if (level == nullptr || search.result().steps + level->steps > options.max_steps){
            break;
        }
        const uint64_t before = search.result().steps;
        for (uint32_t start = 0; start <= options.max_start; start++){
            if (!search.run(level->group, start, level->again)){
                return search.result();
            }
        }
        if (!search.result().after.empty()){
            break;
        }
        level->steps = (search.result().steps - before) * 8;
        level->again++;
    }
    return search.result();
}


//
//  Until the Master Ball
//

WalkPlan plan_walk(Xoroshiro128Plus rng, uint64_t lead, uint64_t max_advances){
    WalkPlan plan;
    while (plan.advances <= max_advances){
        Xoroshiro128Plus item = rng;
        for (uint64_t c = 0; c < lead; c++){
            item.next();
        }
        if (item.nextInt(ITEM_ROLLS) == MASTER_BALL_ROLL){
            plan.found = true;
            return plan;
        }
        Xoroshiro128Plus after = rng;
        next_sleep_text(after);
        plan.advances += rng.advances_to_state(after.get_state()).second;
        plan.texts++;
        rng = after;
    }
    return plan;
}

uint64_t next_master_ball(Xoroshiro128Plus rng, uint64_t lead, uint64_t max_advances){
    for (uint64_t c = 0; c < max_advances; c++){
        Xoroshiro128Plus item = rng;
        for (uint64_t i = 0; i < lead; i++){
            item.next();
        }
        if (item.nextInt(ITEM_ROLLS) == MASTER_BALL_ROLL){
            return c;
        }
        rng.next();
    }
    return max_advances;
}


HiddenItemHunt::HiddenItemHunt(
    const HiddenItemOptions& options,
    const Xoroshiro128PlusState& known, uint64_t max_used
)
    : m_options(options)
    , m_known(known)
{
    start(known, max_used);
}

void HiddenItemHunt::start(const Xoroshiro128PlusState& known, uint64_t max_used){
    m_known = known;
    m_range = max_used;
    m_places.clear();
    m_places.reserve((size_t)max_used + 1);
    Xoroshiro128Plus rng(known);
    for (uint64_t c = 0; c <= max_used; c++){
        m_places.emplace_back(Place{c, rng});
        rng.next();
    }
    m_since_known = 0;
    m_texts = 0;
    //  Every text leaves half of the wrong places. So this many until the right
    //  one is alone, and twelve more: a wrong one gets through those once in
    //  four thousand times.
    m_needed = max_used == 0 ? 0 : (size_t)std::bit_width(max_used) + 12;
}

bool HiddenItemHunt::sure() const{
    return m_places.size() == 1 && m_texts >= m_needed;
}
Xoroshiro128PlusState HiddenItemHunt::state() const{
    return m_places.empty() ? m_known : m_places[0].rng.state;
}
uint64_t HiddenItemHunt::used() const{
    return m_places.empty() ? 0 : m_places[0].advances;
}
WalkPlan HiddenItemHunt::plan() const{
    //  (A Master Ball comes once in 510 numbers. Reading texts passes by one in
    //  three of them.)
    return m_places.empty() ? WalkPlan() : plan_walk(m_places[0].rng, m_options.lead, 20000);
}

HiddenItemHunt::Action HiddenItemHunt::next() const{
    if (m_places.empty()){
        return Action::LOST;
    }
    if (!sure()){
        return Action::READ;
    }
    const WalkPlan walk = plan();
    if (walk.found && walk.texts == 0){
        return Action::PICK_UP;
    }
    if (m_options.skip_days && (!walk.found || walk.advances > m_options.max_walk)){
        return Action::SKIP_DAYS;
    }
    return Action::READ;
}

void HiddenItemHunt::read(bool text){
    m_texts++;
    m_since_known++;
    std::vector<Place> left;
    for (Place& place : m_places){
        Xoroshiro128Plus before = place.rng;
        if (next_sleep_text(place.rng) != text){
            continue;
        }
        place.advances += before.advances_to_state(place.rng.get_state()).second;
        //  Two places can come to the same one: the numbers in between were
        //  second tries. (The places are in order.)
        if (left.empty() || left.back().advances < place.advances){
            left.emplace_back(place);
        }
    }
    m_places = std::move(left);
    if (sure()){
        m_known = state();
        m_range = 0;
        m_since_known = 0;
    }
}

uint32_t HiddenItemHunt::days() const{
    //  (Some 20 texts of two numbers find the place again.)
    const WalkPlan walk = plan();
    const uint64_t days = walk.found && walk.advances > 50 ? (walk.advances - 50) / NUMBERS_PER_DAY : m_options.max_days;
    return (uint32_t)std::clamp<uint64_t>(days, 1, m_options.max_days);
}
void HiddenItemHunt::skipped_days(uint32_t days){
    //  Up to two days more than that, for what the menus around it may use.
    start(state(), (days + 2) * NUMBERS_PER_DAY);
}
bool HiddenItemHunt::look_again(bool wider){
    //  (The texts that were read used some, too.)
    const uint64_t range = m_range * (wider ? 4 : 1) + m_since_known * 4 + 100;
    if (range > MAX_RANGE){
        return false;
    }
    start(m_known, range);
    return true;
}


//
//  The two texts, as they are read
//

double text_likeness(const std::string& first, const std::string& second){
    const std::u32string a = OCR::normalize_utf32(first);
    const std::u32string b = OCR::normalize_utf32(second);
    const size_t longest = std::max(a.size(), b.size());
    if (longest == 0){
        return 1;
    }
    return 1 - (double)OCR::levenshtein_distance(a, b) / (double)longest;
}

SleepTextSorter::Kind SleepTextSorter::add(const std::string& text){
    //  (Two letters: "Zz" of a sleeping partner is not a text.)
    if (OCR::normalize_utf32(text).size() < 4){
        return Kind::NONE;
    }
    if (m_first.empty()){
        m_first = text;
        return Kind::FIRST;
    }
    const double first = text_likeness(m_first, text);
    if (m_second.empty()){
        if (first >= SAME){
            return Kind::FIRST;
        }
        m_second = text;
        return Kind::SECOND;
    }
    const double second = text_likeness(m_second, text);
    if (std::max(first, second) < ANY){
        return Kind::OTHER;
    }
    return first >= second ? Kind::FIRST : Kind::SECOND;
}

int SleepTextSorter::first_is_peaceful() const{
    const auto kind = [](const std::string& text){
        const std::u32string letters = OCR::normalize_utf32(text);
        const auto has = [&](const char* word){
            return letters.find(OCR::normalize_utf32(word)) != std::u32string::npos;
        };
        //  English, and Japanese (gussuri, bakusui).
        const bool peaceful = has("peaceful") || has("\xE3\x81\x90\xE3\x81\xA3\xE3\x81\x99\xE3\x82\x8A");
        const bool deep = has("deep") || has("\xE7\x88\x86\xE7\x9D\xA1");
        return peaceful == deep ? -1 : (peaceful ? 1 : 0);
    };
    const int first = m_first.empty() ? -1 : kind(m_first);
    const int second = m_second.empty() ? -1 : kind(m_second);
    if (first == second){
        return -1;
    }
    return first >= 0 ? first : 1 - second;
}


std::string state_to_text(const Xoroshiro128PlusState& state){
    static const char HEX[] = "0123456789abcdef";
    std::string ret;
    for (const uint64_t half : {state.s0, state.s1}){
        if (!ret.empty()){
            ret += '-';
        }
        for (int shift = 60; shift >= 0; shift -= 4){
            ret += HEX[(half >> shift) & 15];
        }
    }
    return ret;
}
bool state_from_text(const std::string& text, Xoroshiro128PlusState& state){
    uint64_t halves[2] = {0, 0};
    size_t digits = 0;
    for (const char ch : text){
        if (ch == ' ' || ch == '-'){
            continue;
        }
        const char low = ch >= 'A' && ch <= 'F' ? (char)(ch - 'A' + 'a') : ch;
        uint64_t digit = 0;
        if (low >= '0' && low <= '9'){
            digit = (uint64_t)(low - '0');
        }else if (low >= 'a' && low <= 'f'){
            digit = (uint64_t)(low - 'a' + 10);
        }else{
            return false;
        }
        if (digits == 32){
            return false;
        }
        halves[digits / 16] = (halves[digits / 16] << 4) | digit;
        digits++;
    }
    //  (All zeros is no state: it stays at zero.)
    if (digits != 32 || (halves[0] == 0 && halves[1] == 0)){
        return false;
    }
    state = Xoroshiro128PlusState(halves[0], halves[1]);
    return true;
}



}
}
}
