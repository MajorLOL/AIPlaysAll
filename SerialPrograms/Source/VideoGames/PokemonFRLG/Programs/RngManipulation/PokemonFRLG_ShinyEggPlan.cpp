/*  Shiny Egg Plan
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <algorithm>
#include <cmath>
#include <cstdint>
#include "PokemonFRLG_ShinyEggPlan.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{

using namespace Pokemon;


namespace{

//  What a try takes besides the title screen and the advances: starting the game, the wild Pokemon that tells the
//  seed, and hatching the egg.
const double OTHER_TIME_PER_TRY_MS = 180000;

//  What the eggs that hatched tell of a suspect (one egg together with one SID). These numbers come from a simulation
//  of the whole loop.
//
//  The true suspect explains nearly every egg, unless the pickup was further away than the search looks or something
//  was misread. Another one explains an egg only by chance: one in fifty when the search has become narrow, half of
//  them or more while it is wide and the egg is of level 5. So a miss makes a suspect much less likely than those that
//  do explain that egg, but it never rules it out by itself.
const double MISS_WEIGHT = 1.0 / 20;
//  With this many more misses than the best one a suspect is left out, until the best one is ruled out or fails too.
const size_t MAX_EXTRA_MISSES = 3;
//  A suspect is wrong when it fails too often without the others: six eggs in a row, or more if it explains some.
//  An egg that it does explain takes 1 away again.
const size_t DOUBT_PER_MISS = 3;
const size_t MAX_DOUBT = 18;

//  The target had to be shiny for this suspect, it looks as if it was hit, and the egg was not shiny. If a pickup close
//  to it gives the same egg, that is weak: the same pickup can be hit again and again. So it counts for half, and only
//  once for each target.
const size_t FAILED_HIT = 2;
const size_t UNCLEAR_FAILED_HIT = 1;
const size_t MAX_FAILED_HITS = 4;


//  A number of calls of the game's random number generator, done at once: state * mult + add.
struct LcrngSteps{
    uint32_t mult;
    uint32_t add;

    uint32_t operator()(uint32_t state) const{ return state * mult + add; }
};
LcrngSteps lcrng_steps(uint64_t count){
    LcrngSteps ret{1, 0};
    LcrngSteps power{lcrng_next(1) - lcrng_next(0), lcrng_next(0)};
    for (; count > 0; count >>= 1){
        if (count & 1){
            ret = {ret.mult * power.mult, power(ret.add)};
        }
        power = {power.mult * power.mult, power(power.add)};
    }
    return ret;
}

//  The state whose top half is the random number of this advance, as AdvRngState::s0.
uint32_t state_of_advance(uint16_t seed, uint64_t advances){
    return lcrng_steps(advances + 1)(seed);
}
AdvRngState rng_state(uint16_t seed, uint64_t advances, AdvRngMethod method, uint32_t s0){
    const uint32_t s1 = lcrng_next(s0);
    const uint32_t s2 = lcrng_next(s1);
    const uint32_t s3 = lcrng_next(s2);
    const uint32_t s4 = lcrng_next(s3);
    return {seed, advances, method, s0, s1, s2, s3, s4, lcrng_next(s4)};
}

uint16_t pid_low_of_held_state(uint32_t s1){
    return uint16_t((s1 >> 16) % 0xfffe + 1);
}
uint32_t pid_of(uint32_t pickup_s0, uint16_t pid_low){
    return (pickup_s0 & 0xffff0000) | pid_low;
}

const size_t SHINY_BUCKETS = 0x10000 >> 3;


//  What hatches from the egg with this low half after this pickup.
class EggHatcher{
public:
    EggHatcher(const ShinyEggFilters& filters)
        : m_searcher(0, 0, 0, 0, filters.method)
        , m_method(filters.method)
        , m_parent_a(filters.parent_a)
        , m_parent_b(filters.parent_b)
    {}

    AdvPokemonResult hatch(uint16_t pid_low, uint16_t seed, uint64_t advances, uint32_t pickup_s0){
        //  pid_low_of_held_state() of this is "pid_low", which goes from 1 to 0xfffe.
        m_searcher.held_state.s1 = uint32_t(pid_low - 1) << 16;
        m_searcher.pickup_state = rng_state(seed, advances, m_method, pickup_s0);
        return m_searcher.generate_pokemon(m_parent_a, m_parent_b);
    }

    //  The IVs of this pickup add up to at most this: each of them is the one that the game draws, or that of a parent.
    //  hatch() says which, but it takes ten times as long.
    int most_ivs(uint32_t pickup_s0) const{
        //  The same two random numbers as in AdvRngEggSearcher::generate_egg().
        const uint32_t s1 = lcrng_next(pickup_s0);
        const uint32_t s2 = lcrng_next(s1);
        const uint32_t s3 = lcrng_next(s2);
        const bool early = m_method == AdvRngMethod::Method2 || m_method == AdvRngMethod::Method4;
        const uint32_t first = early ? s1 : s2;
        const uint32_t second = m_method == AdvRngMethod::Method4 ? s2 : s3;
        auto most = [](uint32_t drawn, uint8_t a, uint8_t b){
            return std::max(int(drawn & 0x1f), int(std::max(a, b)));
        };
        return most(first >> 16, m_parent_a.hp, m_parent_b.hp)
            + most(first >> 21, m_parent_a.attack, m_parent_b.attack)
            + most(first >> 26, m_parent_a.defense, m_parent_b.defense)
            + most(second >> 16, m_parent_a.speed, m_parent_b.speed)
            + most(second >> 21, m_parent_a.spatk, m_parent_b.spatk)
            + most(second >> 26, m_parent_a.spdef, m_parent_b.spdef);
    }

private:
    AdvRngEggSearcher m_searcher;
    const AdvRngMethod m_method;
    AdvIVs m_parent_a;
    AdvIVs m_parent_b;
};

int iv_total(const AdvIVs& ivs){
    return ivs.hp + ivs.attack + ivs.defense + ivs.spatk + ivs.spdef + ivs.speed;
}

double ms_per_shiny(uint64_t seed_time_ms, uint64_t advances, double probability){
    return (double(seed_time_ms) + double(advances) * 1000 / ADVANCES_PER_SECOND + OTHER_TIME_PER_TRY_MS) / probability;
}

bool nature_allowed(const ShinyEggFilters& filters, uint32_t pid){
    return filters.nature == AdvNature::Any || AdvNature(pid % 25) == filters.nature;
}


}


std::vector<HeldEgg> held_eggs_around(
    uint16_t held_seed, uint64_t held_advances, uint64_t radius,
    AdvEggCompatibility compatibility
){
    std::vector<HeldEgg> ret;
    const uint64_t start = held_advances - std::min(held_advances, radius);
    uint32_t state = state_of_advance(held_seed, start);
    for (uint64_t advances = start; advances <= held_advances + radius; advances++){
        const uint32_t next = lcrng_next(state);
        if (egg_held_at_state(state, compatibility)){
            const double distance = std::abs(double(advances) - double(held_advances)) / 4;
            ret.push_back({held_seed, advances, pid_low_of_held_state(next), 1 / (1 + distance * distance)});
        }
        state = next;
    }
    return ret;
}


uint16_t shiny_bucket(uint16_t pid_low, uint16_t tid, uint16_t sid){
    //  Less than 8 is: nothing but the lowest three bits. So the other bits of "high" are those of the rest.
    return uint16_t(uint16_t(pid_low ^ tid ^ sid) >> 3);
}


ShinyEggPlan::ShinyEggPlan(std::vector<HeldEgg> eggs, uint16_t tid, std::vector<SidCandidate> sids)
    : m_eggs(std::move(eggs))
    , m_tid(tid)
    , m_sids(std::move(sids))
{
    //  Without weights all of them are equal.
    auto weight = [](double value){ return value > 0 ? value : 1; };
    for (size_t egg = 0; egg < m_eggs.size(); egg++){
        for (size_t sid = 0; sid < m_sids.size(); sid++){
            m_suspects.push_back({egg, sid, weight(m_eggs[egg].weight) * weight(m_sids[sid].weight)});
        }
    }
}


std::vector<double> ShinyEggPlan::weights() const{
    size_t fewest_misses = SIZE_MAX;
    for (const Suspect& suspect : m_suspects){
        if (suspect.failed_hits < MAX_FAILED_HITS && suspect.doubt < MAX_DOUBT){
            fewest_misses = std::min(fewest_misses, suspect.misses);
        }
    }
    std::vector<double> ret;
    ret.reserve(m_suspects.size());
    for (const Suspect& suspect : m_suspects){
        const bool left = suspect.failed_hits < MAX_FAILED_HITS && suspect.doubt < MAX_DOUBT
            && suspect.misses < fewest_misses + MAX_EXTRA_MISSES;
        ret.emplace_back(left ? suspect.weight * std::pow(MISS_WEIGHT, double(suspect.misses - fewest_misses)) : 0);
    }
    return ret;
}

std::vector<HeldEgg> ShinyEggPlan::eggs() const{
    const std::vector<double> left = weights();
    std::vector<HeldEgg> ret;
    for (size_t egg = 0; egg < m_eggs.size(); egg++){
        double weight = 0;
        for (size_t c = 0; c < m_suspects.size(); c++){
            weight += m_suspects[c].egg == egg ? left[c] : 0;
        }
        if (weight > 0){
            ret.emplace_back(m_eggs[egg]);
            ret.back().weight = weight;
        }
    }
    return ret;
}
std::vector<uint16_t> ShinyEggPlan::sids() const{
    const std::vector<double> left = weights();
    std::vector<uint16_t> ret;
    for (size_t sid = 0; sid < m_sids.size(); sid++){
        for (size_t c = 0; c < m_suspects.size(); c++){
            if (m_suspects[c].sid == sid && left[c] > 0){
                ret.emplace_back(m_sids[sid].sid);
                break;
            }
        }
    }
    return ret;
}
std::optional<HeldEgg> ShinyEggPlan::likeliest_egg() const{
    const std::vector<HeldEgg> left = eggs();
    auto iter = std::max_element(left.begin(), left.end(), [](const HeldEgg& x, const HeldEgg& y){
        return x.weight < y.weight;
    });
    return iter == left.end() ? std::nullopt : std::optional<HeldEgg>(*iter);
}


std::optional<ShinyEggTarget> ShinyEggPlan::make_target(
    const std::vector<double>& left, const InitialSeedEntry& seed, uint64_t advances, const ShinyEggFilters& filters
) const{
    if (is_used(seed.seed, advances)){
        return std::nullopt;
    }
    const uint32_t state = state_of_advance(seed.seed, advances);
    double total = 0;
    double shiny = 0;
    size_t likeliest = SIZE_MAX;
    for (size_t c = 0; c < m_suspects.size(); c++){
        total += left[c];
        if (left[c] > 0 && is_shiny(m_suspects[c], state)
            && nature_allowed(filters, pid_of(state, m_eggs[m_suspects[c].egg].pid_low))
        ){
            shiny += left[c];
            if (likeliest == SIZE_MAX || left[c] > left[likeliest]){
                likeliest = c;
            }
        }
    }
    if (likeliest == SIZE_MAX){
        return std::nullopt;
    }
    const HeldEgg& egg = m_eggs[m_suspects[likeliest].egg];
    const double probability = shiny / total;
    return ShinyEggTarget{
        seed, advances,
        probability, ms_per_shiny(seed.seed_time_ms, advances, probability),
        egg, m_sids[m_suspects[likeliest].sid].sid,
        EggHatcher(filters).hatch(egg.pid_low, seed.seed, advances, state)
    };
}

bool ShinyEggPlan::is_used(uint16_t seed, uint64_t advances) const{
    return std::find(m_used_targets.begin(), m_used_targets.end(), std::pair(seed, advances)) != m_used_targets.end();
}

bool ShinyEggPlan::is_shiny(const Suspect& suspect, uint32_t pickup_s0) const{
    const uint32_t pid = pid_of(pickup_s0, m_eggs[suspect.egg].pid_low);
    return shiny_type(pid, m_tid, m_sids[suspect.sid].sid) != AdvShinyType::Normal;
}


std::optional<ShinyEggTarget> ShinyEggPlan::best_target(
    const std::vector<InitialSeedEntry>& seeds, const ShinyEggFilters& filters,
    const std::function<bool()>& cancelled
) const{
    //  The suspects that a pickup is shiny for are those in the bucket of its random number.
    struct Entry{
        uint16_t pid_low;
        double probability;
    };
    std::vector<std::vector<Entry>> buckets(SHINY_BUCKETS);
    //  The most that a pickup in this bucket can be worth: the nature can still take some away.
    std::vector<double> bucket_probability(SHINY_BUCKETS);
    std::vector<uint8_t> bucket_used(SHINY_BUCKETS);
    double highest_probability = 0;
    {
        const std::vector<double> left = weights();
        double total = 0;
        for (double weight : left){
            total += weight;
        }
        for (size_t c = 0; c < m_suspects.size(); c++){
            if (left[c] <= 0){
                continue;
            }
            const uint16_t pid_low = m_eggs[m_suspects[c].egg].pid_low;
            const uint16_t bucket = shiny_bucket(pid_low, m_tid, m_sids[m_suspects[c].sid].sid);
            buckets[bucket].push_back({pid_low, left[c] / total});
            bucket_probability[bucket] += left[c] / total;
            bucket_used[bucket] = 1;
            highest_probability = std::max(highest_probability, bucket_probability[bucket]);
        }
    }
    if (highest_probability <= 0){
        return std::nullopt;
    }

    //  Only odd or only even advances: two at a time.
    const uint64_t stride = filters.parity == RngTargetFilters::Parity::ANY ? 1 : 2;
    uint64_t first = filters.min_advances;
    if (stride == 2 && (first % 2 == 1) != (filters.parity == RngTargetFilters::Parity::ODD)){
        first++;
    }
    const LcrngSteps to_first = lcrng_steps(first + 1);
    const LcrngSteps step1 = lcrng_steps(stride);
    const LcrngSteps step2 = lcrng_steps(2 * stride);
    const LcrngSteps step3 = lcrng_steps(3 * stride);
    const LcrngSteps step4 = lcrng_steps(4 * stride);

    //  With the quickest seeds first, the best one so far soon leaves nothing to look for.
    std::vector<InitialSeedEntry> by_time;
    for (const InitialSeedEntry& seed : seeds){
        if (seed.seed_time_ms >= filters.min_seed_time_ms){
            by_time.emplace_back(seed);
        }
    }
    std::stable_sort(by_time.begin(), by_time.end(), [](const InitialSeedEntry& x, const InitialSeedEntry& y){
        return x.seed_time_ms < y.seed_time_ms;
    });

    EggHatcher hatcher(filters);
    const InitialSeedEntry* best_seed = nullptr;
    uint64_t best_advances = 0;
    double best_ms = 0;
    //  The last advance of a seed that can still be as good as the best one.
    auto last_worth_a_look = [&](const InitialSeedEntry& seed){
        if (best_seed == nullptr){
            return filters.max_advances;
        }
        const double ms = best_ms * highest_probability - ms_per_shiny(seed.seed_time_ms, 0, 1);
        const double advances = ms / 1000 * ADVANCES_PER_SECOND;
        return advances < double(filters.max_advances) ? uint64_t(std::max(advances, 0.)) + 1 : filters.max_advances;
    };
    auto look = [&](const InitialSeedEntry& seed, uint64_t advances, uint32_t state){
        auto better = [&](double probability){
            const double ms = ms_per_shiny(seed.seed_time_ms, advances, probability);
            return best_seed == nullptr || ms < best_ms || (ms == best_ms && advances < best_advances);
        };
        const uint32_t bucket = state >> 19;
        double probability = bucket_probability[bucket];
        if (!better(probability)){
            return;
        }
        if (filters.nature != AdvNature::Any){
            probability = 0;
            for (const Entry& entry : buckets[bucket]){
                if (nature_allowed(filters, pid_of(state, entry.pid_low))){
                    probability += entry.probability;
                }
            }
            if (probability <= 0 || !better(probability)){
                return;
            }
        }
        //  The IVs are the same whatever the low half is.
        if (filters.min_iv_total > 0
            && (hatcher.most_ivs(state) < filters.min_iv_total
                || iv_total(hatcher.hatch(1, seed.seed, advances, state).ivs) < filters.min_iv_total)
        ){
            return;
        }
        if (is_used(seed.seed, advances)){
            return;
        }
        best_seed = &seed;
        best_advances = advances;
        best_ms = ms_per_shiny(seed.seed_time_ms, advances, probability);
    };

    for (const InitialSeedEntry& seed : by_time){
        if (cancelled && cancelled()){
            return std::nullopt;
        }
        uint64_t last = last_worth_a_look(seed);
        uint32_t state = to_first(seed.seed);
        for (uint64_t advances = first; advances <= last; advances += 4 * stride){
            //  Four at a time: nearly all of them are shiny for nothing.
            const uint32_t states[4] = {state, step1(state), step2(state), step3(state)};
            if (bucket_used[states[0] >> 19] | bucket_used[states[1] >> 19]
                | bucket_used[states[2] >> 19] | bucket_used[states[3] >> 19]
            ){
                for (uint64_t c = 0; c < 4; c++){
                    if (bucket_used[states[c] >> 19] && advances + c * stride <= last){
                        look(seed, advances + c * stride, states[c]);
                    }
                }
                last = last_worth_a_look(seed);
            }
            state = step4(state);
        }
    }
    if (best_seed == nullptr){
        return std::nullopt;
    }
    return make_target(weights(), *best_seed, best_advances, filters);
}

std::optional<ShinyEggTarget> ShinyEggPlan::next_target(
    const ShinyEggTarget& current,
    const std::vector<InitialSeedEntry>& seeds, const ShinyEggFilters& filters,
    const std::function<bool()>& cancelled
) const{
    //  What the current one is worth now.
    std::optional<ShinyEggTarget> same = make_target(weights(), current.seed, current.advances, filters);
    std::optional<ShinyEggTarget> best = best_target(seeds, filters, cancelled);
    if (!same || (best && best->ms_per_shiny * 2 <= same->ms_per_shiny)){
        return best;
    }
    return same;
}


ShinyEggStep ShinyEggPlan::record(const ShinyEggTarget& target, const ShinyEggResult& result){
    const std::vector<double> before = weights();
    auto on_target = [&](const AdvRngState& pickup){
        return pickup.seed == target.seed.seed && pickup.advance == target.advances;
    };
    bool unclear_hit = false;

    for (size_t c = 0; c < m_suspects.size(); c++){
        Suspect& suspect = m_suspects[c];
        bool explained = false;
        bool failed_hit = false;
        //  Whether no other pickup gives this egg from the held egg of the suspect. What the pickups give from another held
        //  egg says nothing here: with many of them left there is nearly always one that fits.
        bool clear = result.on_target;
        for (const auto& [held, pickup] : result.hits){
            if (held.seed != m_eggs[suspect.egg].seed || held.advance != m_eggs[suspect.egg].advances){
                continue;
            }
            clear = clear && on_target(pickup);
            //  A pickup that would have made it shiny is not the one that was hit.
            if (!is_shiny(suspect, pickup.s0)){
                explained = true;
            }else if (on_target(pickup)){
                failed_hit = true;
            }
        }

        if (explained){
            suspect.doubt -= suspect.doubt > 0 ? 1 : 0;
        }else if (before[c] > 0 || !result.hits.empty()){
            //  Those that were left out were not searched for. When nothing else fits either, that says nothing about
            //  them, so they come back if the others keep failing.
            suspect.misses++;
            suspect.doubt += DOUBT_PER_MISS;
        }

        if (failed_hit){
            suspect.failed_hits += !clear ? UNCLEAR_FAILED_HIT : result.only_target_fits ? MAX_FAILED_HITS : FAILED_HIT;
            unclear_hit |= !clear;
        }
    }
    if (unclear_hit){
        m_used_targets.emplace_back(target.seed.seed, target.advances);
    }

    const std::vector<double> after = weights();
    if (std::none_of(after.begin(), after.end(), [](double weight){ return weight > 0; })){
        return ShinyEggStep::NOTHING_LEFT;
    }
    return after == before && !unclear_hit ? ShinyEggStep::SAME_TARGET : ShinyEggStep::LOOK_AGAIN;
}


std::string ShinyEggPlan::message(int16_t gender_threshold) const{
    if (m_eggs.empty()){
        return "The egg that waits: these parents get no egg on any of these Held Advances.";
    }
    const std::vector<HeldEgg> left = eggs();
    const std::optional<HeldEgg> likeliest = likeliest_egg();
    if (!likeliest){
        return "The egg that waits: nothing is left that fits the eggs that hatched. The egg, the Trainer ID or the SIDs "
            "are not what they were said to be.";
    }

    auto looks = [&](const HeldEgg& egg) -> std::string{
        const AdvGender gender = gender_from_gender_value(uint8_t(egg.pid_low & 0xff), gender_threshold);
        const std::string ability = AdvAbility(egg.pid_low % 2) == AdvAbility::Zero ? "first ability" : "second ability";
        return (gender == AdvGender::Male ? "male, " : gender == AdvGender::Female ? "female, " : "") + ability;
    };
    double total = 0;
    bool all_look_the_same = true;
    for (const HeldEgg& egg : left){
        total += egg.weight;
        all_look_the_same &= looks(egg) == looks(*likeliest);
    }

    const std::string advances = "Held Advances " + std::to_string(likeliest->advances);
    std::string ret = "The egg that waits: ";
    if (left.size() == 1){
        ret += "only the one of " + advances + " is left: " + looks(*likeliest) + ".";
    }else{
        //  Not 100%: the others are not ruled out.
        const long percent = std::clamp(std::lround(100 * likeliest->weight / total), 1L, 99L);
        ret += std::to_string(left.size()) + " possibilities, the likeliest one on " + advances + " ("
            + std::to_string(percent) + "%)" + (all_look_the_same ? ". All of them: " : ": ") + looks(*likeliest) + ".";
    }
    const size_t sids_left = sids().size();
    if (sids_left > 1){
        ret += " " + std::to_string(sids_left) + " SIDs are still possible.";
    }
    return ret;
}


}
}
}
