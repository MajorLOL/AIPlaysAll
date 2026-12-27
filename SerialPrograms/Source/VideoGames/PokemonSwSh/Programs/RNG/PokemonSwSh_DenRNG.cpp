/*  Den RNG
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  AIPlaysAll: see the header for what the game does and how the search works.
 *
 */

#include <algorithm>
#include <bit>
#include <cmath>
#include <memory>
#include <mutex>
#include <optional>
#include "PokemonSwSh_DenRNG.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{


namespace{

const uint8_t NOT_SET = 0xff;
const uint32_t ALL_NATURES = (1u << 25) - 1;


//  The same as Pokemon::Xoroshiro128Plus, inline: the search calls it billions of times.
struct Rng{
    uint64_t s0;
    uint64_t s1;

    uint64_t next(){
        const uint64_t result = s0 + s1;
        const uint64_t t = s0 ^ s1;
        s0 = std::rotl(s0, 24) ^ t ^ (t << 16);
        s1 = std::rotl(t, 37);
        return result;
    }
    //  The lowest bits, drawn again while they are "bound" or more.
    uint64_t next_int(uint64_t bound){
        const uint64_t mask = std::bit_ceil(bound) - 1;
        uint64_t result = next() & mask;
        while (result >= bound){
            result = next() & mask;
        }
        return result;
    }
};

uint16_t xor_halves(uint32_t value){
    return (uint16_t)((value >> 16) ^ (value & 0xffff));
}

void draw_ability(Rng& rng, DenAbilityDraw ability){
    switch (ability){
    case DenAbilityDraw::NONE:
        return;
    case DenAbilityDraw::TWO:
        rng.next_int(2);
        return;
    case DenAbilityDraw::THREE:
        rng.next_int(3);
        return;
    }
}
void draw_gender(Rng& rng, DenGenderDraw gender){
    if (gender == DenGenderDraw::RANDOM){
        rng.next_int(253);
    }
}

}



DenShinyType den_shiny_type(uint64_t seed){
    Rng rng{seed, DEN_DAY_STEP};
    rng.next();
    const uint32_t trainer = (uint32_t)rng.next();
    const uint32_t pid = (uint32_t)rng.next();
    const uint16_t value = xor_halves(pid) ^ xor_halves(trainer);
    if (value == 0){
        return DenShinyType::SQUARE;
    }
    return value < 16 ? DenShinyType::STAR : DenShinyType::NONE;
}

DenPokemon generate_den_pokemon(
    uint64_t seed, uint8_t perfect_ivs,
    DenAbilityDraw ability, DenGenderDraw gender
){
    DenPokemon ret{};
    Rng rng{seed, DEN_DAY_STEP};
    ret.ec = (uint32_t)rng.next();
    ret.trainer = (uint32_t)rng.next();
    ret.pid = (uint32_t)rng.next();
    const uint16_t value = xor_halves(ret.pid) ^ xor_halves(ret.trainer);
    ret.shiny = value == 0 ? DenShinyType::SQUARE : value < 16 ? DenShinyType::STAR : DenShinyType::NONE;

    ret.ivs.fill(NOT_SET);
    for (uint8_t c = 0; c < std::min<uint8_t>(perfect_ivs, 6); c++){
        size_t stat;
        do{
            stat = (size_t)rng.next_int(6);
        }while (ret.ivs[stat] != NOT_SET);
        ret.ivs[stat] = 31;
    }
    for (uint8_t& iv : ret.ivs){
        if (iv == NOT_SET){
            iv = (uint8_t)rng.next_int(32);
        }
    }
    switch (ability){
    case DenAbilityDraw::NONE:
        break;
    case DenAbilityDraw::TWO:
        ret.ability = (uint8_t)rng.next_int(2);
        break;
    case DenAbilityDraw::THREE:
        ret.ability = (uint8_t)rng.next_int(3);
        break;
    }
    if (gender == DenGenderDraw::RANDOM){
        ret.gender = (uint8_t)rng.next_int(253);
    }
    ret.nature = (uint8_t)rng.next_int(25);
    return ret;
}


bool den_day_fits(uint64_t seed, const DenDay& day){
    Rng rng{seed, DEN_DAY_STEP};
    rng.next();
    rng.next();
    rng.next();

    uint8_t perfect = 0;
    for (uint8_t c = 0; c < day.perfect_ivs && c < 6; c++){
        uint64_t stat;
        do{
            stat = rng.next_int(6);
        }while (perfect & (1u << stat));
        if (day.ivs[stat].max < 31){
            return false;
        }
        perfect |= (uint8_t)(1u << stat);
    }
    for (size_t stat = 0; stat < 6; stat++){
        if (perfect & (1u << stat)){
            continue;
        }
        const uint64_t iv = rng.next() & 31;
        if (iv < day.ivs[stat].min || iv > day.ivs[stat].max){
            return false;
        }
    }

    if ((day.natures & ALL_NATURES) == ALL_NATURES){
        return true;
    }
    for (DenAbilityDraw ability : day.abilities){
        for (DenGenderDraw gender : day.genders){
            Rng after(rng);
            draw_ability(after, ability);
            draw_gender(after, gender);
            if (day.natures & (1u << after.next_int(25))){
                return true;
            }
        }
    }
    return false;
}


namespace{

//  The ways that the guaranteed IVs can have been drawn, for the stats that can be 31.
//  A draw is a number from 0 to 7: 6 and 7 are drawn again, and so is a stat that has its 31.
struct GuaranteedDraws{
    std::vector<std::vector<uint8_t>> values;   //  For each draw, the numbers it can have been.
    uint8_t stats;                              //  Which stats got the 31.
    double probability;
};
//  Ways less likely than "min_probability" are left out, and it stops at "max_ways".
void list_guaranteed_draws(
    std::vector<GuaranteedDraws>& list,
    std::vector<std::vector<uint8_t>>& values, uint8_t chosen, double probability,
    uint8_t perfect_ivs, uint8_t can_be_31, double min_probability, size_t max_ways
){
    if (probability < min_probability || list.size() >= max_ways){
        return;
    }
    if ((size_t)std::popcount(chosen) == perfect_ivs){
        list.emplace_back(GuaranteedDraws{values, chosen, probability});
        return;
    }
    for (uint8_t stat = 0; stat < 6; stat++){
        if ((can_be_31 & (1u << stat)) == 0 || (chosen & (1u << stat)) != 0){
            continue;
        }
        values.emplace_back(std::vector<uint8_t>{stat});
        list_guaranteed_draws(
            list, values, (uint8_t)(chosen | (1u << stat)), probability / 8,
            perfect_ivs, can_be_31, min_probability, max_ways
        );
        values.pop_back();
    }
    std::vector<uint8_t> again{6, 7};
    for (uint8_t stat = 0; stat < 6; stat++){
        if (chosen & (1u << stat)){
            again.emplace_back(stat);
        }
    }
    const double chance = (double)again.size() / 8;
    values.emplace_back(std::move(again));
    list_guaranteed_draws(
        list, values, chosen, probability * chance,
        perfect_ivs, can_be_31, min_probability, max_ways
    );
    values.pop_back();
}

uint8_t stats_that_can_be_31(const DenDay& day){
    uint8_t ret = 0;
    for (uint8_t stat = 0; stat < 6; stat++){
        if (day.ivs[stat].max >= 31){
            ret |= (uint8_t)(1u << stat);
        }
    }
    return ret;
}
uint8_t perfect_ivs_of(const DenDay& day){
    return std::clamp<uint8_t>(day.perfect_ivs, 1, 5);
}

//  A random IV with this many possible values or fewer is used in the equations.
const size_t MAX_IV_VALUES = 8;
//  A nature that can be this many or fewer is used in the equations.
const size_t MAX_NATURE_VALUES = 8;
//  Ways of the guaranteed IVs: the most likely ones are tried until this part is covered.
const double MIN_COVERAGE = 0.995;
//  At most this many of them are tried, out of at most this many that are looked at. Ways that
//  are less likely than this part of a way without numbers that were drawn again are left out.
const size_t MAX_WAYS = 2000;
const size_t MAX_LISTED_WAYS = 100000;
const double MIN_PART = 0.0001;
//  The same for how many numbers the ability and the gender took: each of those costs as
//  much time as the most likely one.
const double MIN_NATURE_PART = 0.005;
//  Natures drawn again (a number from 25 to 31) before the one that was kept.
const size_t MAX_NATURE_AGAIN = 3;

size_t iv_values(const ObservedShiny::Range& range){
    return range.max >= range.min ? (size_t)(range.max - range.min + 1) : 0;
}

//  Per guaranteed stats: the chance that the random IVs fit. "equations_only": a random IV
//  with many possible values counts as anything, since the equations leave it out.
double random_ivs_chance(const DenDay& day, uint8_t stats, bool equations_only){
    double ret = 1;
    for (size_t stat = 0; stat < 6; stat++){
        if (stats & (1u << stat)){
            continue;
        }
        const size_t values = iv_values(day.ivs[stat]);
        if (equations_only && values > MAX_IV_VALUES){
            continue;
        }
        ret *= (double)values / 32;
    }
    return ret;
}

//  The chance that the IVs of a raid fit the day: every set of guaranteed stats is as likely.
double ivs_chance(const DenDay& day){
    const uint8_t perfect = perfect_ivs_of(day);
    double sum = 0;
    size_t sets = 0;
    for (uint8_t stats = 0; stats < 64; stats++){
        if ((size_t)std::popcount(stats) != perfect){
            continue;
        }
        sets++;
        double chance = 1;
        for (size_t stat = 0; stat < 6; stat++){
            if (stats & (1u << stat)){
                chance *= day.ivs[stat].max >= 31 ? 1 : 0;
            }else{
                chance *= (double)iv_values(day.ivs[stat]) / 32;
            }
        }
        sum += chance;
    }
    return sum / (double)sets;
}

//  How many numbers the ability and the gender take together.
struct NumbersBeforeNature{
    std::vector<size_t> counts;     //  The counts that are tried.
    double coverage = 1;            //  For the way of the game that it fits worst.
};
NumbersBeforeNature numbers_before_nature(const DenDay& day){
    //  For each way of the game: how likely each count is.
    std::vector<std::vector<double>> ways;
    for (DenAbilityDraw ability : day.abilities){
        std::vector<double> ability_numbers(8, 0.0);
        switch (ability){
        case DenAbilityDraw::NONE:
            ability_numbers[0] = 1;
            break;
        case DenAbilityDraw::TWO:
            ability_numbers[1] = 1;
            break;
        case DenAbilityDraw::THREE:
            //  A 3 is drawn again: 1 in 4.
            for (size_t c = 1; c < ability_numbers.size(); c++){
                ability_numbers[c] = std::pow(0.25, (double)(c - 1)) * 0.75;
            }
            break;
        }
        for (DenGenderDraw gender : day.genders){
            std::vector<double> gender_numbers(4, 0.0);
            if (gender == DenGenderDraw::NONE){
                gender_numbers[0] = 1;
            }else{
                //  253 to 255 are drawn again: 3 in 256.
                for (size_t c = 1; c < gender_numbers.size(); c++){
                    gender_numbers[c] = std::pow(3.0 / 256, (double)(c - 1)) * (253.0 / 256);
                }
            }
            std::vector<double> chance(ability_numbers.size() + gender_numbers.size(), 0.0);
            for (size_t a = 0; a < ability_numbers.size(); a++){
                for (size_t g = 0; g < gender_numbers.size(); g++){
                    chance[a + g] += ability_numbers[a] * gender_numbers[g];
                }
            }
            ways.emplace_back(std::move(chance));
        }
    }

    NumbersBeforeNature ret;
    if (ways.empty()){
        ret.coverage = 0;
        return ret;
    }
    //  A count is tried if it is likely enough in one of the ways.
    for (size_t c = 0; c < ways[0].size(); c++){
        for (const std::vector<double>& way : ways){
            if (way[c] >= MIN_NATURE_PART){
                ret.counts.emplace_back(c);
                break;
            }
        }
    }
    for (const std::vector<double>& way : ways){
        double covered = 0;
        for (size_t c : ret.counts){
            covered += way[c];
        }
        ret.coverage = std::min(ret.coverage, covered);
    }
    return ret;
}

std::vector<uint8_t> nature_list(uint32_t natures){
    std::vector<uint8_t> ret;
    for (uint8_t c = 0; c < 25; c++){
        if (natures & (1u << c)){
            ret.emplace_back(c);
        }
    }
    return ret;
}


//  One random number: its lowest "bits" bits are one of "values". No values: anything.
struct Draw{
    uint8_t bits;
    std::vector<uint8_t> values;
    bool operator==(const Draw& x) const{ return bits == x.bits && values == x.values; }
};

//  All ways that a day can have been made, as a tree: the draws that the ways share are
//  worked out once.
struct DrawNode{
    Draw draw;
    std::vector<std::unique_ptr<DrawNode>> children;
};

struct DrawPlan{
    DrawNode root;      //  The root has no draw: its children are the first draws after the PID.
    double coverage = 0;
    double candidates = 0;      //  About how many seeds fit the equations.
};

void add_way(DrawNode& root, const std::vector<Draw>& way){
    DrawNode* node = &root;
    for (const Draw& draw : way){
        DrawNode* next = nullptr;
        for (std::unique_ptr<DrawNode>& child : node->children){
            if (child->draw == draw){
                next = child.get();
                break;
            }
        }
        if (next == nullptr){
            node->children.emplace_back(new DrawNode{draw, {}});
            next = node->children.back().get();
        }
        node = next;
    }
}

DrawPlan make_draw_plan(const DenDay& day){
    DrawPlan plan;
    const uint8_t perfect = perfect_ivs_of(day);

    const double total = ivs_chance(day);
    if (total <= 0){
        return plan;
    }

    //  The most likely ways first, until nearly all of the chance is covered.
    std::vector<GuaranteedDraws> all;
    std::vector<std::vector<uint8_t>> values;
    list_guaranteed_draws(
        all, values, 0, 1, perfect, stats_that_can_be_31(day),
        std::pow(0.125, perfect) * MIN_PART, MAX_LISTED_WAYS
    );
    std::vector<std::pair<double, size_t>> order;
    for (size_t c = 0; c < all.size(); c++){
        order.emplace_back(all[c].probability * random_ivs_chance(day, all[c].stats, false), c);
    }
    std::sort(order.begin(), order.end(), std::greater<>());

    const std::vector<uint8_t> natures = nature_list(day.natures);
    const bool use_nature = !natures.empty() && natures.size() <= MAX_NATURE_VALUES;
    const NumbersBeforeNature before_nature = numbers_before_nature(day);

    double covered = 0;
    size_t ways = 0;
    for (const std::pair<double, size_t>& next : order){
        if (covered >= total * MIN_COVERAGE || ways >= MAX_WAYS || next.first <= 0){
            break;
        }
        const GuaranteedDraws& item = all[next.second];
        covered += next.first;
        ways++;

        std::vector<Draw> way;
        for (const std::vector<uint8_t>& draw : item.values){
            way.emplace_back(Draw{3, draw});
        }
        for (uint8_t stat = 0; stat < 6; stat++){
            if (item.stats & (1u << stat)){
                continue;
            }
            Draw draw{5, {}};
            const ObservedShiny::Range& range = day.ivs[stat];
            if (iv_values(range) <= MAX_IV_VALUES){
                for (uint8_t iv = range.min; iv <= range.max; iv++){
                    draw.values.emplace_back(iv);
                }
            }
            way.emplace_back(std::move(draw));
        }
        const double equations_chance = item.probability * random_ivs_chance(day, item.stats, true);
        if (!use_nature){
            add_way(plan.root, way);
            plan.candidates += equations_chance;
            continue;
        }
        for (size_t numbers : before_nature.counts){
            for (size_t again = 0; again <= MAX_NATURE_AGAIN; again++){
                std::vector<Draw> full = way;
                for (size_t c = 0; c < numbers; c++){
                    full.emplace_back(Draw{5, {}});
                }
                for (size_t c = 0; c < again; c++){
                    full.emplace_back(Draw{5, {25, 26, 27, 28, 29, 30, 31}});
                }
                full.emplace_back(Draw{5, natures});
                add_way(plan.root, full);
                plan.candidates += equations_chance * std::pow(7.0 / 32, (double)again) * (double)natures.size() / 32;
            }
        }
    }

    plan.coverage = covered / total;
    if (use_nature){
        double nature_part = 0;
        for (size_t again = 0; again <= MAX_NATURE_AGAIN; again++){
            nature_part += std::pow(7.0 / 32, (double)again) * (25.0 / 32);
        }
        plan.coverage *= nature_part * before_nature.coverage;
    }
    plan.candidates *= 18446744073709551616.0;      //  2^64
    return plan;
}


//  A bit that is linear in the seed x: the XOR of the bits of x in "mask", XOR "value".
struct LinearBit{
    uint64_t mask;
    bool value;
};
LinearBit operator^(const LinearBit& x, const LinearBit& y){
    return LinearBit{x.mask ^ y.mask, x.value != y.value};
}

//  The lowest bits of both halves of the state, "step" numbers after (x, DEN_DAY_STEP).
const size_t MAX_STEPS = 64;
const size_t LOW_BITS = 8;
struct StepBits{
    std::array<LinearBit, LOW_BITS> s0;
    std::array<LinearBit, LOW_BITS> s1;
};
const std::vector<StepBits>& step_bits(){
    static const std::vector<StepBits> table = [](){
        std::vector<StepBits> ret(MAX_STEPS);
        for (StepBits& step : ret){
            step.s0.fill(LinearBit{0, false});
            step.s1.fill(LinearBit{0, false});
        }
        //  The state is linear in (x, DEN_DAY_STEP): the part of each bit of x, and the part
        //  of DEN_DAY_STEP.
        for (size_t bit = 0; bit < 64; bit++){
            Rng rng{(uint64_t)1 << bit, 0};
            for (StepBits& step : ret){
                for (size_t i = 0; i < LOW_BITS; i++){
                    step.s0[i].mask |= ((rng.s0 >> i) & 1) << bit;
                    step.s1[i].mask |= ((rng.s1 >> i) & 1) << bit;
                }
                rng.next();
            }
        }
        Rng rng{0, DEN_DAY_STEP};
        for (StepBits& step : ret){
            for (size_t i = 0; i < LOW_BITS; i++){
                step.s0[i].value = ((rng.s0 >> i) & 1) != 0;
                step.s1[i].value = ((rng.s1 >> i) & 1) != 0;
            }
            rng.next();
        }
        return ret;
    }();
    return table;
}


//  Linear equations over GF(2) in the 64 bits of x, always fully reduced: row p has bit p,
//  and no other bit that is the first bit of a row.
class LinearSystem{
public:
    LinearSystem(){
        m_rows.fill(0);
    }

    size_t free_bits() const{
        return 64 - (size_t)std::popcount(m_pivots);
    }

    //  False if it does not fit the equations so far.
    bool add(LinearBit equation){
        reduce(equation);
        if (equation.mask == 0){
            return !equation.value;
        }
        const int pivot = std::countr_zero(equation.mask);
        const uint64_t pivot_bit = (uint64_t)1 << pivot;
        uint64_t others = m_pivots;
        while (others != 0){
            const int row = std::countr_zero(others);
            others &= others - 1;
            if (m_rows[row] & pivot_bit){
                m_rows[row] ^= equation.mask;
                m_values ^= (uint64_t)equation.value << row;
            }
        }
        m_rows[pivot] = equation.mask;
        m_values |= (uint64_t)equation.value << pivot;
        m_pivots |= pivot_bit;
        return true;
    }

    //  The value of a bit, if the equations decide it.
    std::optional<bool> value_of(LinearBit bit) const{
        reduce(bit);
        if (bit.mask != 0){
            return std::nullopt;
        }
        return bit.value;
    }

    //  All solutions: "first" XOR any combination of "basis".
    void solutions(uint64_t& first, std::vector<uint64_t>& basis) const{
        first = 0;
        basis.clear();
        const uint64_t free = ~m_pivots;
        std::array<uint64_t, 64> vectors;
        vectors.fill(0);
        uint64_t pivots = m_pivots;
        while (pivots != 0){
            const int row = std::countr_zero(pivots);
            pivots &= pivots - 1;
            first |= m_values & ((uint64_t)1 << row);
            uint64_t uses = m_rows[row] & free;
            while (uses != 0){
                const int bit = std::countr_zero(uses);
                uses &= uses - 1;
                vectors[bit] |= (uint64_t)1 << row;
            }
        }
        uint64_t bits = free;
        while (bits != 0){
            const int bit = std::countr_zero(bits);
            bits &= bits - 1;
            basis.emplace_back(vectors[bit] | ((uint64_t)1 << bit));
        }
    }

private:
    void reduce(LinearBit& bit) const{
        uint64_t hit = bit.mask & m_pivots;
        while (hit != 0){
            const int row = std::countr_zero(hit);
            hit &= hit - 1;
            bit.mask ^= m_rows[row];
            bit.value ^= ((m_values >> row) & 1) != 0;
        }
    }

private:
    uint64_t m_pivots = 0;
    uint64_t m_values = 0;
    std::array<uint64_t, 64> m_rows;
};


//  Seeds of one part: "first" XOR any combination of "basis".
struct SeedBlock{
    uint64_t first;
    uint8_t count;
    std::array<uint64_t, 64> basis;
};

//  Blocks of at most 2^this seeds, so that the threads share the work.
const size_t BLOCK_BITS = 20;
//  Stop making equations when this few bits are left free.
const size_t MIN_FREE_BITS = 10;
//  Check the blocks when there are this many, or when they have this many seeds together (a few
//  seconds): "stop", the progress and a seed that was found are looked at in between.
const size_t BLOCKS_AT_ONCE = 4096;
const uint64_t SEEDS_AT_ONCE = (uint64_t)1 << 28;


class DenSearch{
public:
    DenSearch(
        const std::vector<DenDay>& days, size_t base_day,
        const DenParallelFor& parallel_for,
        const std::function<void(double)>& progress,
        const std::atomic<bool>* stop,
        double candidates, double total_bits
    )
        : m_days(days)
        , m_base_day(base_day)
        , m_parallel_for(parallel_for)
        , m_progress(progress)
        , m_stop(stop)
        , m_candidates(std::max(candidates, 1.0))
        , m_stop_when_found(total_bits >= 72)
        , m_steps(step_bits())
    {
        //  The other days first, the one that says the most first: most seeds fail there.
        for (size_t c = 0; c < days.size(); c++){
            if (c != base_day){
                m_order.emplace_back(c);
            }
        }
        std::sort(m_order.begin(), m_order.end(), [&](size_t x, size_t y){
            return den_day_bits(days[x]) > den_day_bits(days[y]);
        });
        m_order.emplace_back(base_day);
    }

    void run(const DrawNode& root, const LinearSystem& start){
        walk(root, 3, start);
        check_blocks();
    }

    std::vector<uint64_t> base_seeds(){
        std::sort(m_found.begin(), m_found.end());
        m_found.erase(std::unique(m_found.begin(), m_found.end()), m_found.end());
        return m_found;
    }
    double checked() const{
        return m_done;
    }

private:
    bool stopped() const{
        if (m_stop != nullptr && m_stop->load(std::memory_order_relaxed)){
            return true;
        }
        return m_finished;
    }

    //  "node" was worked into the equations. "step" is the number of its first child.
    void walk(const DrawNode& node, size_t step, const LinearSystem& system){
        if (stopped()){
            return;
        }
        if (node.children.empty() || system.free_bits() <= MIN_FREE_BITS || step >= MAX_STEPS){
            add_blocks(system);
            return;
        }
        for (const std::unique_ptr<DrawNode>& child : node.children){
            if (child->draw.values.empty()){
                walk(*child, step + 1, system);
                continue;
            }
            for (uint8_t value : child->draw.values){
                add_bit(*child, step, value, 0, LinearBit{0, false}, system);
            }
        }
    }

    //  Bit "i" of the number "step", which is "value" in its lowest bits. "carry" goes into it.
    void add_bit(
        const DrawNode& node, size_t step, uint8_t value, size_t i,
        LinearBit carry, LinearSystem system
    ){
        if (stopped()){
            return;
        }
        const LinearBit& a = m_steps[step].s0[i];
        const LinearBit& b = m_steps[step].s1[i];
        const bool v = ((value >> i) & 1) != 0;
        LinearBit equation = a ^ b ^ carry;
        equation.value ^= v;
        if (!system.add(equation)){
            return;
        }
        if (i + 1 == node.draw.bits){
            walk(node, step + 1, system);
            return;
        }
        const std::optional<bool> known = system.value_of(carry);
        for (bool c : {false, true}){
            if (known.has_value() && known.value() != c){
                continue;
            }
            LinearSystem branch = system;
            if (!known.has_value()){
                LinearBit guess = carry;
                guess.value ^= c;
                if (!branch.add(guess)){
                    continue;
                }
            }
            //  a ^ b is now known: v ^ c.
            const LinearBit next = (v != c) ? LinearBit{0, c} : a;
            add_bit(node, step, value, i + 1, next, branch);
        }
    }

    void add_blocks(const LinearSystem& system){
        uint64_t first;
        std::vector<uint64_t> basis;
        system.solutions(first, basis);
        //  The first ones in "basis" are changed in a block, the others give the blocks.
        const size_t inside = std::min(basis.size(), BLOCK_BITS);
        const size_t outside = basis.size() - inside;
        for (uint64_t c = 0; c < ((uint64_t)1 << outside); c++){
            SeedBlock block;
            block.first = first;
            for (size_t i = 0; i < outside; i++){
                if ((c >> i) & 1){
                    block.first ^= basis[inside + i];
                }
            }
            block.count = (uint8_t)inside;
            std::copy(basis.begin(), basis.begin() + inside, block.basis.begin());
            m_blocks.emplace_back(block);
            m_waiting += (uint64_t)1 << block.count;
            if (m_blocks.size() >= BLOCKS_AT_ONCE || m_waiting >= SEEDS_AT_ONCE){
                check_blocks();
                if (stopped()){
                    return;
                }
            }
        }
    }

    bool fits_all(uint64_t base_seed) const{
        for (size_t day : m_order){
            const uint64_t seed = den_seed_after(base_seed, (int64_t)day - (int64_t)m_base_day);
            if (!den_day_fits(seed, m_days[day])){
                return false;
            }
        }
        return true;
    }

    void check_blocks(){
        if (m_blocks.empty() || stopped()){
            m_waiting = 0;
            m_blocks.clear();
            return;
        }
        m_parallel_for([&](size_t index){
            const SeedBlock& block = m_blocks[index];
            uint64_t seed = block.first;
            std::vector<uint64_t> found;
            const uint64_t count = (uint64_t)1 << block.count;
            for (uint64_t c = 0;;){
                if (fits_all(seed)){
                    found.emplace_back(seed);
                }
                c++;
                if (c >= count){
                    break;
                }
                if ((c & 0xffff) == 0 && m_stop != nullptr && m_stop->load(std::memory_order_relaxed)){
                    return;
                }
                //  Gray code: one basis vector changes at each step.
                seed ^= block.basis[std::countr_zero(c)];
            }
            if (!found.empty()){
                std::lock_guard<std::mutex> lg(m_lock);
                m_found.insert(m_found.end(), found.begin(), found.end());
            }
        }, m_blocks.size());

        m_done += (double)m_waiting;
        m_waiting = 0;
        m_blocks.clear();
        if (m_progress){
            m_progress(std::min(m_done / m_candidates, 0.99));
        }
        if (m_stop_when_found && !m_found.empty()){
            m_finished = true;
        }
    }

private:
    const std::vector<DenDay>& m_days;
    const size_t m_base_day;
    const DenParallelFor& m_parallel_for;
    const std::function<void(double)>& m_progress;
    const std::atomic<bool>* m_stop;
    const double m_candidates;
    const bool m_stop_when_found;
    const std::vector<StepBits>& m_steps;
    std::vector<size_t> m_order;

    std::vector<SeedBlock> m_blocks;
    uint64_t m_waiting = 0;     //  The seeds in m_blocks.
    double m_done = 0;
    bool m_finished = false;
    std::mutex m_lock;
    std::vector<uint64_t> m_found;
};


}



double den_day_bits(const DenDay& day){
    //  Not sure how the ability and the gender are drawn: each way gives a nature, and a wrong
    //  seed fits when one of them does. So the nature says less then. (Some ways often give the
    //  same nature: this is a bit on the safe side.)
    const double nature = (double)std::popcount(day.natures & ALL_NATURES) / 25;
    const size_t ways = std::max<size_t>(day.abilities.size() * day.genders.size(), 1);
    const double chance = ivs_chance(day) * (1 - std::pow(1 - nature, (double)ways));
    return chance > 0 ? -std::log2(chance) : 1000;
}


DenSearchPlan plan_den_search(const std::vector<DenDay>& days){
    DenSearchPlan ret;
    ret.candidates_log2 = 1000;
    double best_cost = 1000;
    for (size_t c = 0; c < days.size(); c++){
        ret.total_bits += den_day_bits(days[c]);
        const DrawPlan plan = make_draw_plan(days[c]);
        if (plan.candidates <= 0){
            continue;
        }
        //  A plan that leaves many ways out looks quick, but would often miss the seed.
        const double candidates = std::log2(plan.candidates);
        const double cost = candidates - std::log2(plan.coverage);
        if (cost < best_cost){
            best_cost = cost;
            ret.base_day = c;
            ret.candidates_log2 = candidates;
            ret.base_bits = den_day_bits(days[c]);
            ret.coverage = plan.coverage;
        }
    }
    return ret;
}


DenSearchResult find_den_seeds(
    const std::vector<DenDay>& days,
    const DenParallelFor& parallel_for,
    const std::function<void(double)>& progress,
    const std::atomic<bool>* stop,
    const DenSearchOptions& options
){
    DenSearchResult ret;
    if (days.empty()){
        return ret;
    }
    const DenSearchPlan plan = plan_den_search(days);
    const DrawPlan draws = make_draw_plan(days[plan.base_day]);

    LinearSystem start;
    for (size_t bit = 0; bit < 64; bit++){
        if ((options.known_mask >> bit) & 1){
            if (!start.add(LinearBit{(uint64_t)1 << bit, ((options.known_value >> bit) & 1) != 0})){
                return ret;
            }
        }
    }
    double candidates = draws.candidates;
    for (uint64_t mask = options.known_mask; mask != 0; mask &= mask - 1){
        candidates /= 2;
    }

    DenSearch search(days, plan.base_day, parallel_for, progress, stop, candidates, plan.total_bits);
    search.run(draws.root, start);

    for (uint64_t seed : search.base_seeds()){
        ret.seeds.emplace_back(den_seed_after(seed, -(int64_t)plan.base_day));
    }
    std::sort(ret.seeds.begin(), ret.seeds.end());
    ret.checked = search.checked();
    ret.stopped = stop != nullptr && stop->load(std::memory_order_relaxed);
    return ret;
}


std::vector<DenShinyDay> find_den_shinies(
    uint64_t seed, uint64_t max_days, size_t max_results,
    uint8_t perfect_ivs, DenAbilityDraw ability, DenGenderDraw gender, bool shiny_needed,
    const std::function<bool(const DenShinyDay&)>& is_wanted
){
    std::vector<DenShinyDay> ret;
    for (uint64_t day = 1; day <= max_days && ret.size() < max_results; day++){
        const uint64_t current = den_seed_after(seed, (int64_t)day);
        const DenShinyType shiny = den_shiny_type(current);
        if (shiny_needed && shiny == DenShinyType::NONE){
            continue;
        }
        DenShinyDay item{day, shiny, generate_den_pokemon(current, perfect_ivs, ability, gender)};
        if (is_wanted(item)){
            ret.emplace_back(item);
        }
    }
    return ret;
}


std::string den_ivs_to_string(const OverworldIVs& ivs){
    std::string ret;
    for (size_t c = 0; c < ivs.size(); c++){
        if (c != 0){
            ret += "/";
        }
        ret += std::to_string(ivs[c]);
    }
    return ret;
}



}
}
}
