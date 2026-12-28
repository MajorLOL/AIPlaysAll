/*  Shiny Egg Plan Tests
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  AIPlaysAll. The pickups that Egg RNG aims at to make the egg that waits a shiny one, against the code that makes the
 *  eggs of the RNG programs, and the whole way to a shiny: eggs that hatch from a save that the program knows only
 *  about, with a pickup that is a few advances off.
 *
 */

#include <algorithm>
#include <cmath>
#include <random>
#include <string>
#include "Pokemon/Pokemon_StatsCalculation.h"
#include "PokemonFRLG_ShinyEggPlan.h"
#include "PokemonFRLG_ShinyEggPlan_Tests.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{

using namespace Pokemon;


namespace{

//  The same numbers on every computer.
class TestRandom{
public:
    TestRandom(uint32_t seed)
        : m_random(seed)
    {}
    //  From 0 to count - 1.
    uint32_t below(uint32_t count){
        return uint32_t((uint64_t(m_random()) * count) >> 32);
    }
    int between(int min, int max){
        return min + int(below(uint32_t(max - min + 1)));
    }
    bool percent(uint32_t chance){
        return below(100) < chance;
    }
    uint16_t u16(){
        return uint16_t(below(0x10000));
    }
    AdvIVs ivs(){
        AdvIVs ret;
        for (int c = 0; c < 6; c++){
            ret[c] = uint8_t(below(32));
        }
        return ret;
    }
    AdvRngMethod egg_method(){
        const AdvRngMethod METHODS[] = {
            AdvRngMethod::Method1, AdvRngMethod::Method2, AdvRngMethod::Method3, AdvRngMethod::Method4
        };
        return METHODS[below(4)];
    }

private:
    std::mt19937 m_random;
};

InitialSeedEntry seed_entry(uint16_t seed, uint64_t seed_time_ms){
    return {seed, seed_time_ms, SeedButton::A, BlackoutButton::None};
}
std::vector<InitialSeedEntry> make_seeds(TestRandom& random, size_t count){
    std::vector<InitialSeedEntry> ret;
    for (size_t c = 0; c < count; c++){
        ret.emplace_back(seed_entry(random.u16(), 30500 + 17 * c));
    }
    return ret;
}

bool same_ivs(const AdvIVs& x, const AdvIVs& y){
    return x.hp == y.hp && x.attack == y.attack && x.defense == y.defense
        && x.spatk == y.spatk && x.spdef == y.spdef && x.speed == y.speed;
}
int total(const AdvIVs& ivs){
    return ivs.hp + ivs.attack + ivs.defense + ivs.spatk + ivs.spdef + ivs.speed;
}
std::string name_of(const ShinyEggTarget& target){
    return "seed " + std::to_string(target.seed.seed) + ", advances " + std::to_string(target.advances);
}


class Test_ShinyEggRule : public UnitTest{
public:
    Test_ShinyEggRule()
        : UnitTest("PokemonFRLG::ShinyEggPlan - Shiny Rule")
    {}

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        TestRandom random(1);
        size_t shinies = 0;
        for (size_t c = 0; c < 400000; c++){
            const uint16_t low = random.u16();
            const uint16_t tid = random.u16();
            const uint16_t sid = random.u16();
            //  Half of them close to a shiny one: only the last six bits are random.
            const uint16_t high = c % 2 == 0 ? random.u16() : uint16_t(low ^ tid ^ sid ^ random.below(64));

            const bool plain = (high ^ low ^ tid ^ sid) < 8;
            const bool bucket = (high >> 3) == shiny_bucket(low, tid, sid);
            const bool program = shiny_type((uint32_t(high) << 16) | low, tid, sid) != AdvShinyType::Normal;
            if (plain != bucket || plain != program){
                return "PID " + std::to_string(high) + ", " + std::to_string(low) + " with TID " + std::to_string(tid)
                    + " and SID " + std::to_string(sid) + ": shiny " + std::to_string(plain) + ", by its bucket "
                    + std::to_string(bucket) + ", in the RNG programs " + std::to_string(program);
            }
            shinies += plain;
        }
        //  200,000 / 8.
        if (shinies < 24000 || shinies > 26000){
            return "The test had " + std::to_string(shinies) + " shiny ones";
        }
        return true;
    }
};


class Test_ShinyEggHeld : public UnitTest{
public:
    Test_ShinyEggHeld()
        : UnitTest("PokemonFRLG::ShinyEggPlan - Held Eggs")
    {}

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        TestRandom random(2);
        for (size_t round = 0; round < 60; round++){
            const uint16_t seed = random.u16();
            //  The first ones are at the start of the seed, where there is less before it.
            const uint64_t around = round < 10 ? round : 1000 + random.below(20000);
            const uint64_t radius = random.below(20);
            const AdvEggCompatibility compatibility = AdvEggCompatibility(random.below(3));

            const std::vector<HeldEgg> eggs = held_eggs_around(seed, around, radius, compatibility);
            size_t index = 0;
            AdvRngEggSearcher searcher(seed, 0, seed, 5000, AdvRngMethod::Method1);
            for (uint64_t advances = around - std::min(around, radius); advances <= around + radius; advances++){
                searcher.set_held_state_advances(advances);
                if (!egg_held_at_state(searcher.held_state.s0, compatibility)){
                    continue;
                }
                const std::string name = "Seed " + std::to_string(seed) + ", held advance " + std::to_string(advances);
                if (index >= eggs.size() || eggs[index].advances != advances || eggs[index].seed != seed){
                    return name + ": this egg is not in the list";
                }
                if (eggs[index].pid_low != (searcher.generate_egg().pid & 0xffff)){
                    return name + ": the low half is " + std::to_string(eggs[index].pid_low);
                }
                const double distance = double(advances) - double(around);
                if (std::abs(eggs[index].weight - 1 / (1 + distance * distance / 16)) > 1e-9){
                    return name + ": the weight is " + std::to_string(eggs[index].weight);
                }
                index++;
            }
            if (index != eggs.size()){
                return "There are eggs in the list that these parents do not get";
            }
        }
        return true;
    }
};


//  The two eggs of a real cartridge that Test_RngCartridgeEggs has as well, with a SID that makes them shiny.
class Test_ShinyEggCartridge : public UnitTest{
public:
    Test_ShinyEggCartridge()
        : UnitTest("PokemonFRLG::ShinyEggPlan - Cartridge Eggs")
    {}

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        const uint16_t SEED = 0x05A0;
        const uint16_t TID = 12345;
        ShinyEggFilters filters;
        filters.parent_a = {0, 0, 4, 0, 31, 0};
        filters.parent_b = {31, 31, 0, 31, 0, 31};
        filters.min_advances = 7270;
        filters.max_advances = 7300;
        struct Known{
            uint64_t held;
            uint64_t pickup;
            uint32_t pid;
            AdvNature nature;
            AdvIVs ivs;
        };
        for (const Known& known : {
            Known{1219, 7290, 0x0C6F2AD9, AdvNature::Relaxed, {21, 31, 4, 31, 14, 3}},
            Known{1211, 7281, 0xB8E52A64, AdvNature::Modest, {31, 25, 26, 31, 31, 31}},
        }){
            const std::string name = "The egg of held advance " + std::to_string(known.held) + ": ";
            const std::vector<HeldEgg> eggs = held_eggs_around(SEED, known.held, 0, AdvEggCompatibility::medium);
            if (eggs.size() != 1 || eggs[0].pid_low != (known.pid & 0xffff)){
                return name + "its low half is another one";
            }
            //  Not a copy of "eggs" for each plan: about that, g++ 13 for ARM gives a wrong -Warray-bounds, which is an
            //  error in our builds.
            const HeldEgg& egg = eggs[0];
            const uint16_t sid = uint16_t((known.pid >> 16) ^ (known.pid & 0xffff) ^ TID ^ 5);
            const std::optional<ShinyEggTarget> target = ShinyEggPlan({egg}, TID, {{sid, 1}})
                .best_target({seed_entry(SEED, 35000)}, filters);
            if (!target){
                return name + "no pickup makes it shiny";
            }
            if (target->advances != known.pickup || target->pokemon.pid != known.pid
                || target->pokemon.nature != known.nature || !same_ivs(target->pokemon.ivs, known.ivs)
            ){
                return name + "the target is another egg, on advance " + std::to_string(target->advances);
            }
            if (target->probability != 1 || target->sid != sid || target->egg.advances != known.held){
                return name + "it is not sure of the only possibility";
            }
            if (ShinyEggPlan({egg}, TID, {{uint16_t(sid ^ 8), 1}}).best_target({seed_entry(SEED, 35000)}, filters)){
                return name + "it is shiny with a SID that is 8 off as well";
            }
            ShinyEggFilters before = filters;
            before.min_advances = known.pickup - 3;
            before.max_advances = known.pickup - 1;
            if (ShinyEggPlan({egg}, TID, {{sid, 1}}).best_target({seed_entry(SEED, 35000)}, before)){
                return name + "a target after the highest advance";
            }
        }
        return true;
    }
};


//  best_target() against every pickup one by one, with random filters.
class Test_ShinyEggTargets : public UnitTest{
public:
    Test_ShinyEggTargets()
        : UnitTest("PokemonFRLG::ShinyEggPlan - Targets")
    {}

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        TestRandom random(3);
        size_t found = 0;
        size_t shared = 0;
        const size_t ROUNDS = 60;
        for (size_t round = 0; round < ROUNDS; round++){
            const std::string name = "Round " + std::to_string(round) + ": ";
            const uint16_t tid = random.u16();
            const std::vector<HeldEgg> eggs = held_eggs_around(
                random.u16(), 1000 + random.below(9000), 6, AdvEggCompatibility::high
            );
            //  Sometimes two SIDs of one bucket, so that a pickup is shiny with both, and sometimes without weights.
            std::vector<SidCandidate> sids{{random.u16(), 3}, {random.u16(), 1}};
            sids.push_back({uint16_t(round % 2 == 0 ? sids[0].sid ^ 1 : random.u16()), 2});
            if (round % 5 == 0){
                for (SidCandidate& sid : sids){
                    sid.weight = 0;
                }
            }
            const std::vector<InitialSeedEntry> seeds = make_seeds(random, 3);

            ShinyEggFilters filters;
            filters.method = random.egg_method();
            filters.parent_a = random.ivs();
            filters.parent_b = random.ivs();
            filters.min_advances = random.below(1000);
            filters.max_advances = filters.min_advances + 2000 + random.below(3000);
            filters.min_seed_time_ms = round % 4 == 0 ? 30510 : 0;
            filters.parity = RngTargetFilters::Parity(round % 3);
            filters.min_iv_total = round % 3 == 0 ? 0 : 60 + int(random.below(50));
            filters.nature = round % 4 < 2 ? AdvNature::Any : AdvNature(random.below(25));

            double weight_of_eggs = 0;
            for (const HeldEgg& egg : eggs){
                weight_of_eggs += egg.weight;
            }
            double weight_of_sids = 0;
            for (const SidCandidate& sid : sids){
                weight_of_sids += round % 5 == 0 ? 1 : sid.weight;
            }

            double best_ms = 0;
            uint64_t best_advances = 0;
            uint16_t best_seed = 0;
            for (const InitialSeedEntry& seed : seeds){
                if (seed.seed_time_ms < filters.min_seed_time_ms){
                    continue;
                }
                AdvRngSearcher pickup(seed.seed, filters.min_advances, filters.method);
                for (; pickup.state.advance <= filters.max_advances; pickup.advance_state()){
                    const uint64_t advances = pickup.state.advance;
                    if ((filters.parity == RngTargetFilters::Parity::EVEN && advances % 2 == 1)
                        || (filters.parity == RngTargetFilters::Parity::ODD && advances % 2 == 0)
                    ){
                        continue;
                    }
                    double weight = 0;
                    for (const HeldEgg& egg : eggs){
                        for (const SidCandidate& sid : sids){
                            const uint32_t pid = (pickup.state.s0 & 0xffff0000) | egg.pid_low;
                            if (shiny_type(pid, tid, sid.sid) == AdvShinyType::Normal){
                                continue;
                            }
                            const AdvPokemonResult pokemon = AdvRngEggSearcher(
                                egg.seed, egg.advances, seed.seed, advances, filters.method
                            ).generate_pokemon(filters.parent_a, filters.parent_b);
                            if (pokemon.pid != pid){
                                return name + "the program makes another PID";
                            }
                            if ((filters.nature == AdvNature::Any || pokemon.nature == filters.nature)
                                && total(pokemon.ivs) >= filters.min_iv_total
                            ){
                                weight += egg.weight * (round % 5 == 0 ? 1 : sid.weight);
                            }
                        }
                    }
                    if (weight <= 0){
                        continue;
                    }
                    const double probability = weight / weight_of_eggs / weight_of_sids;
                    const double ms = (180000. + double(seed.seed_time_ms) + double(advances) * 1000 / ADVANCES_PER_SECOND)
                        / probability;
                    if (best_ms == 0 || ms < best_ms * (1 - 1e-12)){
                        best_ms = ms;
                        best_advances = advances;
                        best_seed = seed.seed;
                    }
                }
            }

            const ShinyEggPlan plan(eggs, tid, sids);
            const std::optional<ShinyEggTarget> target = plan.best_target(seeds, filters);
            if (!target){
                if (best_ms > 0){
                    return name + "the pickup on advance " + std::to_string(best_advances) + " was not found";
                }
                continue;
            }
            if (best_ms == 0){
                return name + name_of(*target) + " does not pass the filters";
            }
            if (target->seed.seed != best_seed || target->advances != best_advances
                || std::abs(target->ms_per_shiny / best_ms - 1) > 1e-9
            ){
                return name + name_of(*target) + " takes " + std::to_string(target->ms_per_shiny)
                    + " ms per shiny, but advance " + std::to_string(best_advances) + " takes " + std::to_string(best_ms);
            }

            //  What it says of the target is what the program makes there.
            const AdvPokemonResult pokemon = AdvRngEggSearcher(
                target->egg.seed, target->egg.advances, target->seed.seed, target->advances, filters.method
            ).generate_pokemon(filters.parent_a, filters.parent_b);
            if (pokemon.pid != target->pokemon.pid || pokemon.nature != target->pokemon.nature
                || pokemon.gender != target->pokemon.gender || pokemon.ability != target->pokemon.ability
                || !same_ivs(pokemon.ivs, target->pokemon.ivs)
            ){
                return name + name_of(*target) + " gives another egg";
            }
            if (shiny_type(pokemon.pid, tid, target->sid) == AdvShinyType::Normal){
                return name + name_of(*target) + " is not shiny";
            }
            //  Asked again, it says the same.
            const std::optional<ShinyEggTarget> again = plan.next_target(*target, seeds, filters);
            if (!again || again->advances != target->advances || again->probability != target->probability){
                return name + name_of(*target) + " is not the next target too, without an egg that hatched";
            }
            if (plan.best_target(seeds, filters, []{ return true; })){
                return name + "a cancelled search gives a target";
            }
            found++;
            shared += round % 2 == 0;
        }
        if (found < ROUNDS / 2 || found == ROUNDS || shared == 0){
            return "The test had " + std::to_string(found) + " targets";
        }
        return true;
    }
};


//  An egg, given by its held advance, that hatched from this pickup.
std::pair<AdvRngState, AdvRngState> hit(const HeldEgg& egg, uint16_t seed, uint64_t advances){
    const AdvRngEggSearcher searcher(egg.seed, egg.advances, seed, advances, AdvRngMethod::Method1);
    return {searcher.held_state, searcher.pickup_state};
}
bool has_egg(const ShinyEggPlan& plan, uint64_t advances){
    const std::vector<HeldEgg> eggs = plan.eggs();
    return std::any_of(eggs.begin(), eggs.end(), [&](const HeldEgg& egg){ return egg.advances == advances; });
}

class Test_ShinyEggRecord : public UnitTest{
public:
    Test_ShinyEggRecord()
        : UnitTest("PokemonFRLG::ShinyEggPlan - Eggs That Hatched")
    {}

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        const uint16_t TID = 11111;
        const std::vector<HeldEgg> EGGS{
            {0x1234, 9994, 20000, 0.5},
            {0x1234, 9995, 30001, 1},
            {0x1234, 9999, 40002, 0.5},
        };
        ShinyEggFilters filters;
        filters.min_advances = 2000;
        filters.max_advances = 60000;
        TestRandom random(4);
        const std::vector<InitialSeedEntry> seeds = make_seeds(random, 40);
        const ShinyEggPlan START(EGGS, TID, {{22222, 1}});
        const std::optional<ShinyEggTarget> target = START.best_target(seeds, filters);
        if (!target || target->egg.advances != 9995 || std::abs(target->probability - 0.5) > 1e-9){
            return "The first target is not for the likeliest egg";
        }
        const uint16_t seed = target->seed.seed;
        const uint64_t advances = target->advances;

        {
            //  Eggs that fit only the first one: the others are left out, but not after one egg.
            ShinyEggPlan plan = START;
            ShinyEggResult result{{hit(EGGS[0], seed, advances + 3)}};
            if (plan.record(*target, result) != ShinyEggStep::LOOK_AGAIN || plan.eggs().size() != 3){
                return "One egg ruled out the others";
            }
            if (plan.likeliest_egg()->advances != 9994){
                return "The egg that fits is not the likeliest one";
            }
            const std::optional<ShinyEggTarget> next = plan.next_target(*target, seeds, filters);
            if (!next || next->egg.advances != 9994){
                return "The next target is not for the egg that fits";
            }
            plan.record(*next, result);
            plan.record(*next, result);
            if (plan.eggs().size() != 1 || !has_egg(plan, 9994)){
                return "Three eggs did not rule out the others";
            }
            if (plan.record(*next, result) != ShinyEggStep::SAME_TARGET){
                return "An egg that tells nothing new asks for another target";
            }
            //  Nothing fits any more: it was one of the others after all.
            result.hits.clear();
            size_t eggs = 0;
            while (!has_egg(plan, 9995)){
                if (++eggs > 6 || plan.record(*next, result) == ShinyEggStep::NOTHING_LEFT){
                    return "The eggs that were left out do not come back";
                }
            }
            if (eggs < 2){
                return "The eggs that were left out come back at once";
            }
        }
        {
            //  One egg that does not fit the true one, between those that do.
            ShinyEggPlan plan = START;
            for (size_t c = 0; c < 40; c++){
                const HeldEgg& egg = EGGS[c % 5 == 1 ? 2 : 1];
                if (plan.record(*target, {{hit(egg, seed, advances + 3)}}) == ShinyEggStep::NOTHING_LEFT
                    || !has_egg(plan, 9995)
                ){
                    return "Egg " + std::to_string(c) + " ruled out the true one";
                }
            }
        }
        {
            //  Nothing ever fits.
            ShinyEggPlan plan = START;
            size_t eggs = 1;
            while (plan.record(*target, {}) != ShinyEggStep::NOTHING_LEFT){
                if (++eggs > 10){
                    return "It goes on although nothing fits";
                }
            }
            if (eggs < 4){
                return "It gives up after " + std::to_string(eggs) + " eggs";
            }
            if (!plan.eggs().empty() || !plan.sids().empty() || plan.likeliest_egg()
                || plan.best_target(seeds, filters) || plan.next_target(*target, seeds, filters)
            ){
                return "Something is left after everything was ruled out";
            }
        }
        {
            //  The target was hit without a shiny, and nothing else gives this egg.
            ShinyEggPlan plan = START;
            if (plan.record(*target, {{hit(EGGS[1], seed, advances)}, true, true}) != ShinyEggStep::LOOK_AGAIN){
                return "A hit of the target does not ask for another one";
            }
            if (has_egg(plan, 9995) || !has_egg(plan, 9994) || !has_egg(plan, 9999)){
                return "A hit of the target does not rule out the egg that it was shiny for";
            }
        }
        {
            //  The same without that proof: the second time.
            ShinyEggPlan plan = START;
            const ShinyEggResult result{{hit(EGGS[1], seed, advances)}, true, false};
            plan.record(*target, result);
            if (!has_egg(plan, 9995)){
                return "A hit of the target without proof counts at once";
            }
            plan.record(*target, result);
            if (has_egg(plan, 9995)){
                return "A second hit of the target does not count";
            }
        }
        {
            //  Another pickup gives it as well, but from another held egg. That says nothing about this one.
            ShinyEggPlan plan = START;
            const ShinyEggResult result{{hit(EGGS[1], seed, advances), hit(EGGS[0], seed, advances + 3)}, true, false};
            plan.record(*target, result);
            if (!has_egg(plan, 9995)){
                return "A hit of the target that another held egg explains too counts at once";
            }
            plan.record(*target, result);
            if (has_egg(plan, 9995) || !has_egg(plan, 9994)){
                return "A second hit of the target does not count when another held egg explains it too";
            }
        }
        {
            //  Another pickup gives this egg too: that is no hit, but another target tells more.
            ShinyEggPlan plan = START;
            const ShinyEggResult result{{hit(EGGS[1], seed, advances), hit(EGGS[1], seed, advances + 1)}, true, false};
            if (plan.record(*target, result) != ShinyEggStep::LOOK_AGAIN || !has_egg(plan, 9995)){
                return "An egg of two pickups rules out an egg";
            }
            const std::optional<ShinyEggTarget> next = plan.next_target(*target, seeds, filters);
            if (!next || (next->seed.seed == seed && next->advances == advances)){
                return "An egg of two pickups does not lead to another target";
            }
        }
        {
            //  The target was hit, but the egg fits another one, for which the target is not shiny.
            ShinyEggPlan plan = START;
            plan.record(*target, {{hit(EGGS[0], seed, advances)}, true, true});
            if (!has_egg(plan, 9994) || plan.likeliest_egg()->advances != 9994){
                return "A hit of the target rules out an egg that it is not shiny for";
            }
            //  It fits both: then it was the one that is not shiny there.
            ShinyEggPlan both = START;
            both.record(*target, {{hit(EGGS[0], seed, advances), hit(EGGS[1], seed, advances)}, true, false});
            if (both.likeliest_egg()->advances != 9994){
                return "A pickup that had to give a shiny egg explains one that is not shiny";
            }
        }
        {
            //  Two SIDs: a hit rules out the one that it was shiny for.
            ShinyEggPlan plan({EGGS[1]}, TID, {{22222, 3}, {33333, 1}});
            const std::optional<ShinyEggTarget> first = plan.best_target(seeds, filters);
            if (!first || first->sid != 22222 || plan.sids().size() != 2){
                return "The first target is not for the likeliest SID";
            }
            plan.record(*first, {{hit(EGGS[1], first->seed.seed, first->advances)}, true, true});
            if (plan.sids() != std::vector<uint16_t>{33333} || plan.eggs().size() != 1){
                return "A hit of the target does not rule out the SID that it was shiny for";
            }
            const std::optional<ShinyEggTarget> second = plan.next_target(*first, seeds, filters);
            if (!second || second->sid != 33333 || second->probability != 1){
                return "The next target is not for the SID that is left";
            }
        }
        {
            //  A target that takes less than twice as long as the best one is kept.
            const ShinyEggPlan plan({EGGS[1]}, TID, {{22222, 1}});
            size_t kept = 0;
            size_t left = 0;
            for (uint64_t min_advances = 2000; min_advances < 58000; min_advances += 4000){
                ShinyEggFilters later = filters;
                later.min_advances = min_advances;
                const std::optional<ShinyEggTarget> current = plan.best_target(seeds, later);
                const std::optional<ShinyEggTarget> best = plan.best_target(seeds, filters);
                if (!current || !best){
                    return "No target from advance " + std::to_string(min_advances) + " on";
                }
                const bool keep = best->ms_per_shiny * 2 > current->ms_per_shiny;
                const std::optional<ShinyEggTarget> next = plan.next_target(*current, seeds, filters);
                if (!next || next->advances != (keep ? current->advances : best->advances)){
                    return "Next to " + name_of(*best) + ", " + name_of(*current) + (keep ? " is not kept" : " is kept");
                }
                (keep ? kept : left)++;
            }
            if (kept == 0 || left == 0){
                return "The test kept " + std::to_string(kept) + " targets and left " + std::to_string(left);
            }
        }
        return true;
    }
};


class Test_ShinyEggMessage : public UnitTest{
public:
    Test_ShinyEggMessage()
        : UnitTest("PokemonFRLG::ShinyEggPlan - Message")
    {}

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        //  The low byte tells the gender, the lowest bit the ability.
        const HeldEgg MALE_FIRST{1, 9995, 0x40f0, 6.1};
        const HeldEgg MALE_FIRST_TOO{1, 9998, 0x51fe, 2};
        const HeldEgg FEMALE_SECOND{1, 9999, 0x6205, 1.9};
        const std::vector<SidCandidate> SID{{100, 1}};
        struct Case{
            std::vector<HeldEgg> eggs;
            std::vector<SidCandidate> sids;
            int16_t gender_threshold;
            std::string message;
        };
        for (const Case& test : {
            Case{
                {MALE_FIRST, MALE_FIRST_TOO, FEMALE_SECOND}, SID, 126,
                "The egg that waits: 3 possibilities, the likeliest one on Held Advances 9995 (61%): male, first ability."
            },
            Case{
                {MALE_FIRST, MALE_FIRST_TOO}, SID, 126,
                "The egg that waits: 2 possibilities, the likeliest one on Held Advances 9995 (75%). "
                "All of them: male, first ability."
            },
            Case{
                {FEMALE_SECOND}, SID, 126,
                "The egg that waits: only the one of Held Advances 9999 is left: female, second ability."
            },
            //  Only females, only males, and no gender.
            Case{
                {MALE_FIRST}, SID, 255,
                "The egg that waits: only the one of Held Advances 9995 is left: female, first ability."
            },
            Case{
                {FEMALE_SECOND}, SID, -1,
                "The egg that waits: only the one of Held Advances 9999 is left: male, second ability."
            },
            Case{
                {MALE_FIRST}, SID, -2,
                "The egg that waits: only the one of Held Advances 9995 is left: first ability."
            },
            Case{
                {MALE_FIRST}, {{100, 1}, {200, 1}}, 126,
                "The egg that waits: only the one of Held Advances 9995 is left: male, first ability. "
                "2 SIDs are still possible."
            },
            Case{
                {}, SID, 126,
                "The egg that waits: these parents get no egg on any of these Held Advances."
            },
            Case{
                {MALE_FIRST}, {}, 126,
                "The egg that waits: nothing is left that fits the eggs that hatched. The egg, the Trainer ID or the "
                "SIDs are not what they were said to be."
            },
        }){
            const std::string message = ShinyEggPlan(test.eggs, 1, test.sids).message(test.gender_threshold);
            if (message != test.message){
                return "It says: " + message;
            }
        }
        return true;
    }
};


//  Charmander's.
const BaseStats BASE_STATS = {39, 52, 43, 60, 50, 65};

StatReads stats_at_level(const AdvPokemonResult& pokemon, uint8_t level){
    const NatureAdjustments nature = nature_to_adjustment(pokemon.nature);
    const AdvIVs& ivs = pokemon.ivs;
    auto stat = [&](uint8_t base, uint8_t iv, NatureAdjustment adjustment){
        return int16_t(calc_stats_nonhp(base, level, iv, 0, adjustment));
    };
    return {
        int16_t(calc_stats_hp(BASE_STATS.hp, level, ivs.hp, 0)),
        stat(BASE_STATS.attack, ivs.attack, nature.attack),
        stat(BASE_STATS.defense, ivs.defense, nature.defense),
        stat(BASE_STATS.spatk, ivs.spatk, nature.spatk),
        stat(BASE_STATS.spdef, ivs.spdef, nature.spdef),
        stat(BASE_STATS.speed, ivs.speed, nature.speed),
    };
}

//  The whole mode without the console: eggs hatch until one is shiny or nothing is left.
class ShinyEggLoop{
public:
    enum class Mistake{
        NONE,
        //  The egg was made on another held advance than those that the program looks at.
        OTHER_EGG,
        //  The SID is none of those that were filled in.
        OTHER_SID,
    };
    struct Result{
        bool shiny = false;
        bool nothing_left = false;
        //  At some time the true egg or the true SID was not among those that were left.
        bool ruled_out = false;
        size_t eggs = 0;
    };

    static Result run(uint32_t number, Mistake mistake){
        TestRandom random(number);
        const std::vector<InitialSeedEntry> seeds = make_seeds(random, 200);

        //  The egg that waits, and what the program believes of it.
        const AdvEggCompatibility compatibility = AdvEggCompatibility(random.below(3));
        const uint16_t held_seed = random.u16();
        AdvRngSearcher held(held_seed, 1000 + random.below(15000));
        while (!egg_held_at_state(held.state.s0, compatibility)){
            held.advance_state();
        }
        const uint64_t held_advances = held.state.advance;
        const uint64_t believed = mistake == Mistake::OTHER_EGG
            ? held_advances + 100
            : held_advances + 8 - random.below(17);
        const std::vector<HeldEgg> eggs = held_eggs_around(held_seed, believed, 8, compatibility);

        const uint16_t tid = random.u16();
        const uint16_t sid = random.u16();
        std::vector<SidCandidate> sids(1 + random.below(3));
        for (SidCandidate& candidate : sids){
            candidate = {random.u16(), 1. + random.below(3)};
        }
        if (mistake != Mistake::OTHER_SID){
            sids[random.below(uint32_t(sids.size()))].sid = sid;
        }

        ShinyEggFilters filters;
        filters.method = random.egg_method();
        filters.parent_a = random.ivs();
        filters.parent_b = random.ivs();
        filters.min_advances = 1500;
        filters.max_advances = 60000;
        //  Most eggs come from the usual method of the console, which need not be the one that was filled in.
        const AdvRngMethod usual_method = random.egg_method();
        const int16_t GENDER_THRESHOLDS[] = {30, 126, 190, -1, -2};
        const int16_t gender_threshold = GENDER_THRESHOLDS[random.below(5)];
        const bool ability_known = random.percent(50);
        const uint8_t rare_candies = random.percent(50) ? 3 : 0;

        Result ret;
        ShinyEggPlan plan(eggs, tid, sids);
        std::optional<ShinyEggTarget> target = plan.best_target(seeds, filters);
        AdvRngEggSearcher searcher(held_seed, 0, 0, 0, AdvRngMethod::Any);
        size_t eggs_on_target = 0;
        while (target && ret.eggs < 200){
            ret.eggs++;
            //  The pickup comes closer to the target with every egg. A few are far off, and a few natures are misread.
            const int spread = std::max(2, 40 >> eggs_on_target);
            int missed_by = (random.between(-spread, spread) + random.between(-spread, spread)) / 2;
            if (random.percent(3)){
                missed_by += random.between(-300, 300);
            }
            const uint64_t advances = uint64_t(int64_t(target->advances) + missed_by);
            const AdvRngMethod method = random.percent(85) ? usual_method : random.egg_method();
            const AdvPokemonResult egg = AdvRngEggSearcher(
                held_seed, held_advances, target->seed.seed, advances, method
            ).generate_pokemon(filters.parent_a, filters.parent_b);
            if (shiny_type(egg.pid, tid, sid) != AdvShinyType::Normal){
                ret.shiny = true;
                break;
            }

            //  What the program sees of it, and which pickups it finds for that.
            AdvObservedPokemon seen;
            seen.species = "charmander";
            seen.gender = gender_from_gender_value(egg.gender, gender_threshold);
            seen.nature = random.percent(2) ? AdvNature(random.below(25)) : egg.nature;
            seen.ability = ability_known ? egg.ability : AdvAbility::Any;
            seen.shiny = AdvShinyType::Any;
            for (uint8_t level = 5; level <= 5 + rare_candies; level++){
                seen.level.emplace_back(level);
                seen.stats.emplace_back(stats_at_level(egg, level));
                seen.evs.emplace_back();
            }
            AdvRngFilters observed = observation_to_filters(seen, BASE_STATS, AdvRngMethod::Any);
            const uint64_t WIDEST = 128;
            std::vector<std::pair<AdvRngState, AdvRngState>> wide;
            for (const HeldEgg& held_egg : plan.eggs()){
                const std::vector<std::pair<AdvRngState, AdvRngState>> hits = searcher.search(
                    observed, {held_egg.seed}, held_egg.advances, held_egg.advances,
                    {target->seed.seed}, target->advances - WIDEST, target->advances + WIDEST,
                    filters.parent_a, filters.parent_b, compatibility, gender_threshold
                );
                wide.insert(wide.end(), hits.begin(), hits.end());
            }

            eggs_on_target++;
            const uint64_t radius = std::max<uint64_t>(4, WIDEST >> eggs_on_target);
            ShinyEggResult result;
            result.only_target_fits = !wide.empty();
            for (const auto& found : wide){
                const uint64_t pickup = found.second.advance;
                const uint64_t distance = std::max(pickup, target->advances) - std::min(pickup, target->advances);
                result.only_target_fits &= distance == 0;
                if (distance <= radius){
                    result.hits.emplace_back(found);
                    result.on_target |= distance == 0;
                }
            }

            const ShinyEggStep step = plan.record(*target, result);
            const std::vector<uint16_t> sids_left = plan.sids();
            ret.ruled_out |= !has_egg(plan, held_advances)
                || std::find(sids_left.begin(), sids_left.end(), sid) == sids_left.end();
            if (step == ShinyEggStep::NOTHING_LEFT){
                ret.nothing_left = true;
                break;
            }
            if (step == ShinyEggStep::LOOK_AGAIN){
                std::optional<ShinyEggTarget> next = plan.next_target(*target, seeds, filters);
                if (next && (next->seed.seed != target->seed.seed || next->advances != target->advances)){
                    eggs_on_target = 0;
                }
                target = std::move(next);
            }
        }
        //  No egg at all on these held advances: that is known before the first try.
        ret.nothing_left |= eggs.empty();
        return ret;
    }
};

class Test_ShinyEggLoop : public UnitTest{
public:
    Test_ShinyEggLoop()
        : UnitTest("PokemonFRLG::ShinyEggPlan - Whole Loop")
    {}

    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        using Mistake = ShinyEggLoop::Mistake;
        struct Case{
            std::string name;
            Mistake mistake;
            size_t runs;
            //  The most that is allowed: on average and in one run.
            size_t mean_eggs;
            size_t most_eggs;
        };
        for (const Case& test : {
            Case{"The egg and the SID are among those that are possible", Mistake::NONE, 300, 12, 80},
            Case{"The egg is another one", Mistake::OTHER_EGG, 60, 20, 80},
            Case{"The SID is another one", Mistake::OTHER_SID, 60, 25, 100},
        }){
            size_t shiny = 0;
            size_t nothing_left = 0;
            size_t ruled_out = 0;
            size_t eggs = 0;
            size_t most_eggs = 0;
            for (size_t c = 0; c < test.runs; c++){
                scope.throw_if_cancelled();
                const ShinyEggLoop::Result result = ShinyEggLoop::run(uint32_t(1000 + c), test.mistake);
                shiny += result.shiny;
                nothing_left += result.nothing_left;
                ruled_out += result.ruled_out;
                eggs += result.eggs;
                most_eggs = std::max(most_eggs, result.eggs);
            }
            const std::string message = test.name + ": " + std::to_string(shiny) + " of " + std::to_string(test.runs)
                + " runs end in a shiny egg and " + std::to_string(nothing_left) + " with nothing left, after "
                + std::to_string(double(eggs) / double(test.runs)) + " eggs on average and at most "
                + std::to_string(most_eggs) + ". The true one was ruled out in " + std::to_string(ruled_out) + ".";
            logger.log(message);
            const size_t good = test.mistake == Mistake::NONE ? shiny : nothing_left;
            //  One in a hundred may go wrong, and only if the egg and the SID were right.
            const size_t bad_allowed = test.mistake == Mistake::NONE ? test.runs / 100 : 0;
            if (good + bad_allowed < test.runs || eggs > test.mean_eggs * test.runs || most_eggs > test.most_eggs
                || (test.mistake == Mistake::NONE && ruled_out > bad_allowed)
            ){
                return message;
            }
        }
        return true;
    }
};


}


void add_tests_ShinyEggPlan(UnitTestDatabase& database){
    database.add<Test_ShinyEggRule>();
    database.add<Test_ShinyEggHeld>();
    database.add<Test_ShinyEggCartridge>();
    database.add<Test_ShinyEggTargets>();
    database.add<Test_ShinyEggRecord>();
    database.add<Test_ShinyEggMessage>();
    database.add<Test_ShinyEggLoop>();
}


}
}
}
