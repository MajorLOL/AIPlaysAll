/*  RNG Loop Tests
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  What the RNG programs decide between two resets: the seed delay after a longer launch delay, whether a
 *  target can be reached at all, and which method made an egg.
 *
 */

#include <algorithm>
#include <string>
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "PokemonFRLG_HardReset.h"
#include "PokemonFRLG_RngMessages.h"
#include "PokemonFRLG_RngParity.h"
#include "PokemonFRLG_RngTargetSearch.h"
#include "PokemonFRLG_RngLoop_Tests.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{


namespace{

class Test_RngLaunchDelay : public UnitTest{
public:
    Test_RngLaunchDelay()
        : UnitTest("PokemonFRLG::RngLoop - Launch Delay")
    {}

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        //  The game runs the launch delay and the seed delay: together they stay the same.
        for (uint64_t extra = 0; extra <= 500; extra += 50){
            const uint64_t delay = seed_delay_after_launch(35000, INITIAL_LAUNCH_DELAY + Milliseconds(extra), true);
            if (delay != 35000 - extra){
                return "A launch delay that is " + std::to_string(extra) + " ms longer gives a seed delay of "
                    + std::to_string(delay) + " ms";
            }
        }
        if (seed_delay_after_launch(35000, INITIAL_LAUNCH_DELAY + 200ms, false) != 35000){
            return "The seed delay changes where the launch delay is not used";
        }
        if (seed_delay_after_launch(MIN_TITLE_SCREEN_DELAY + 20, INITIAL_LAUNCH_DELAY + 50ms, true) != MIN_TITLE_SCREEN_DELAY){
            return "The seed delay becomes shorter than the title screen needs";
        }
        return true;
    }
};


class Test_RngParity : public UnitTest{
public:
    Test_RngParity()
        : UnitTest("PokemonFRLG::RngLoop - Parity")
    {}

    //  After how many resets a target of 3000 is out of reach. 0: never. Reset n misses by misses[n % size].
    static size_t resets_until_out_of_reach(Language language, const std::vector<int>& misses, size_t kept, bool unclear){
        RngCalibrationHistory history;
        RngParityCheck check(language);
        size_t results = 0;
        for (size_t c = 1; c <= 60; c++){
            //  A reset without a clear result adds nothing.
            if (!unclear || c % 2 == 0){
                AdvRngState hit{};
                hit.advance = uint64_t(3000 + misses[results++ % misses.size()]);
                history.results.emplace_back(hit);
                history.calibrations.emplace_back(RngCalibrations{});
                history.total_results++;
                if (history.results.size() > kept){
                    history.results.erase(history.results.begin());
                    history.calibrations.erase(history.calibrations.begin());
                }
            }
            if (check.out_of_reach(history, 3000)){
                return c;
            }
        }
        return 0;
    }

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        const size_t MAX = RngParityCheck::MAX_ODD_MISSES;
        //  With the Teachy TV only 2 results are kept.
        for (size_t kept : {size_t(2), size_t(10)}){
            const std::string name = std::to_string(kept) + " results kept: ";
            if (resets_until_out_of_reach(Language::Japanese, {-201, 1, -1, 3}, kept, false) != MAX){
                return name + "a target on the wrong side of odd and even is not seen";
            }
            if (resets_until_out_of_reach(Language::Japanese, {-201, 1, -1, 3}, kept, true) != 2 * MAX){
                return name + "a reset without a result counts as a miss";
            }
            if (resets_until_out_of_reach(Language::Japanese, {1, -1, 1, -1, 3, 1, -1, 1, 1, 2}, kept, false) != 0){
                return name + "a target that is reached with an even miss counts as out of reach";
            }
            if (resets_until_out_of_reach(Language::English, {1}, kept, false) != 0){
                return name + "a game that is not Japanese is told that its target is out of reach";
            }

            //  Resets that match more than one Pokemon wait for a later one, and then come in together.
            RngCalibrationHistory history;
            auto add = [&](std::initializer_list<int> misses){
                for (int miss : misses){
                    AdvRngState hit{};
                    hit.advance = uint64_t(3000 + miss);
                    history.results.emplace_back(hit);
                    history.calibrations.emplace_back(RngCalibrations{});
                    history.total_results++;
                    if (history.results.size() > kept){
                        history.results.erase(history.results.begin());
                        history.calibrations.erase(history.calibrations.begin());
                    }
                }
            };
            RngParityCheck batches(Language::Japanese);
            add({1, 1, 1, 1, 1, 1, 1, 1, 1, 1});
            if (batches.out_of_reach(history, 3000)){
                return name + "resets that came in together count one by one";
            }
            for (size_t c = 2; c < MAX - 1; c++){
                add({1});
                if (batches.out_of_reach(history, 3000)){
                    return name + "out of reach too early";
                }
            }
            add({2, 1, 1});
            for (size_t c = 1; c < MAX; c++){
                if (batches.out_of_reach(history, 3000)){
                    return name + "an even miss in between is not seen";
                }
                add({1});
            }
        }
        if (out_of_reach_message(3000).find("Pick a target with an odd number") == std::string::npos
            || out_of_reach_message(3001).find("Pick a target with an even number") == std::string::npos
        ){
            return "The message names the wrong side of odd and even";
        }

        //  The search for a target that can be reached.
        std::vector<InitialSeedEntry> seeds;
        for (uint16_t c = 0; c < 400; c++){
            seeds.push_back({uint16_t(c * 163 + 7), 30000 + uint64_t(c) * 17, SeedButton::A, BlackoutButton::None});
        }
        RngTargetFilters filters;
        filters.min_advances = 1000;
        filters.max_advances = 200000;
        const std::vector<SidCandidate> candidates{{12345, 1}};
        const std::vector<RngTarget> any = search_rng_targets(seeds, 54321, candidates, filters);
        filters.parity = RngTargetFilters::Parity::ODD;
        const std::vector<RngTarget> odd = search_rng_targets(seeds, 54321, candidates, filters);
        filters.parity = RngTargetFilters::Parity::EVEN;
        const std::vector<RngTarget> even = search_rng_targets(seeds, 54321, candidates, filters);
        if (any.empty() || odd.empty() || even.empty()){
            return "No targets were found";
        }
        auto check = [&](const std::vector<RngTarget>& targets, uint64_t rest) -> std::string{
            for (const RngTarget& target : targets){
                if (target.advances % 2 != rest){
                    return "A target with " + std::to_string(target.advances) + " advances is on the wrong side";
                }
                uint32_t state = target.seed.seed;
                for (uint64_t c = 0; c < target.advances; c++){
                    state = lcrng_next(state);
                }
                if (state != target.state){
                    return "The seed of a target does not lead to it";
                }
            }
            return "";
        };
        std::string error = check(odd, 1);
        if (error.empty()){
            error = check(even, 0);
        }
        if (!error.empty()){
            return error;
        }
        //  Each target of the plain search is still found on its own side.
        for (const RngTarget& target : any){
            const std::vector<RngTarget>& same = target.advances % 2 ? odd : even;
            if (std::none_of(same.begin(), same.end(), [&](const RngTarget& x){
                return x.state == target.state && x.advances == target.advances;
            })){
                return "A target with " + std::to_string(target.advances) + " advances is lost";
            }
        }
        return true;
    }
};


class Test_RngEggMethod : public UnitTest{
public:
    Test_RngEggMethod()
        : UnitTest("PokemonFRLG::RngLoop - Egg Method")
    {}

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        AdvIVs parent_a{31, 5, 10, 31, 2, 31};
        AdvIVs parent_b{4, 31, 20, 7, 31, 12};
        const uint16_t SEED = 0x70FE;
        const uint64_t HELD = 10001;
        const uint64_t PICKUP = 10000;
        const AdvRngMethod METHODS[] = {
            AdvRngMethod::Method1, AdvRngMethod::Method2, AdvRngMethod::Method3, AdvRngMethod::Method4
        };
        const uint32_t pid = AdvRngEggSearcher(SEED, HELD, SEED, PICKUP, AdvRngMethod::Method1)
            .generate_pokemon(parent_a, parent_b).pid;
        for (AdvRngMethod method : METHODS){
            const std::string name = egg_method_name(method) + ": ";
            AdvRngEggSearcher searcher(SEED, HELD, SEED, PICKUP, method);
            const AdvPokemonResult egg = searcher.generate_pokemon(parent_a, parent_b);
            if (egg.pid != pid){
                return name + "another PID";
            }

            //  What the program does with an egg on the target frame whose IVs are all known.
            AdvRngFilters filters{};
            filters.gender = AdvGender::Any;
            filters.nature = egg.nature;
            filters.ability = AdvAbility::Any;
            filters.shiny = AdvShinyType::Any;
            filters.method = AdvRngMethod::Any;
            filters.ivs = {
                {int8_t(egg.ivs.hp), int8_t(egg.ivs.hp)},
                {int8_t(egg.ivs.attack), int8_t(egg.ivs.attack)},
                {int8_t(egg.ivs.defense), int8_t(egg.ivs.defense)},
                {int8_t(egg.ivs.spatk), int8_t(egg.ivs.spatk)},
                {int8_t(egg.ivs.spdef), int8_t(egg.ivs.spdef)},
                {int8_t(egg.ivs.speed), int8_t(egg.ivs.speed)},
            };
            std::vector<AdvRngState> hits;
            for (const auto& pair : searcher.search(
                filters, {SEED}, HELD, HELD, {SEED}, PICKUP, PICKUP, parent_a, parent_b, AdvEggCompatibility::high
            )){
                hits.emplace_back(pair.second);
            }
            const std::vector<AdvRngMethod> found = methods_on_target(SEED, PICKUP, hits);
            if (found != std::vector<AdvRngMethod>{method}){
                return name + std::to_string(found.size()) + " methods found";
            }
        }
        const std::string message = other_egg_method_message(
            AdvRngMethod::Method1, {AdvRngMethod::Method2, AdvRngMethod::Method4}
        );
        if (message.find("the method Split or Mixed and the target is one of Normal") == std::string::npos){
            return "Wrong message: " + message;
        }
        return true;
    }
};

}


void add_tests_RngLoop(UnitTestDatabase& database){
    database.add<Test_RngLaunchDelay>();
    database.add<Test_RngParity>();
    database.add<Test_RngEggMethod>();
}


}
}
}
