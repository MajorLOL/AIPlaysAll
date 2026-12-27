/*  RNG Loop Tests
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  What the RNG programs decide before and between two resets: the seed delay after a longer launch delay,
 *  whether a target can be reached at all, which method made an egg, how far a search looks, and what to say
 *  of a wild Pokemon that the game takes long to find.
 *
 */

#include <algorithm>
#include <string>
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "PokemonFRLG_HardReset.h"
#include "PokemonFRLG_RngCalibration.h"
#include "PokemonFRLG_RngMessages.h"
#include "PokemonFRLG_RngParity.h"
#include "PokemonFRLG_RngTargetSearch.h"
#include "PokemonFRLG_WildPid.h"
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


class Test_RngWiderSearch : public UnitTest{
public:
    Test_RngWiderSearch()
        : UnitTest("PokemonFRLG::RngLoop - Wider Search")
    {}

    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        const int RADIUS = 5;
        const uint64_t ADVANCES = 10000;
        const uint64_t ADVANCES_RADIUS = 1024;
        std::vector<uint16_t> seeds;
        for (uint16_t c = 0; c < 2 * RADIUS * WIDER_SEED_SEARCH + 1; c++){
            seeds.emplace_back(uint16_t(c * 163 + 7));
        }

        //  The target at the middle of the list, and close to its start.
        for (int position : {RADIUS * WIDER_SEED_SEARCH, 3}){
            for (int hit = 0; hit < int(seeds.size()); hit++){
                const int distance = std::abs(hit - position);
                const std::string name = "Seed " + std::to_string(hit) + " with the target at "
                    + std::to_string(position) + ": ";
                size_t searches = 0;
                std::vector<uint16_t> looked_at;
                const std::vector<AdvRngState> hits = widening_search(
                    logger, seeds, int16_t(position), RADIUS, ADVANCES, ADVANCES_RADIUS,
                    [&](const std::vector<uint16_t>& list, uint64_t min_advances, uint64_t max_advances){
                        searches++;
                        //  The first four look at the same seeds with more and more advances.
                        const uint64_t radius = searches <= 4 ? ADVANCES_RADIUS << (searches - 1) : ADVANCES_RADIUS;
                        std::vector<AdvRngState> ret;
                        if (min_advances != ADVANCES - radius || max_advances != ADVANCES + radius){
                            searches = 1000;
                        }
                        if (searches == 1 || searches > 4){
                            looked_at.insert(looked_at.end(), list.begin(), list.end());
                        }
                        if (std::find(list.begin(), list.end(), seeds[hit]) != list.end()){
                            AdvRngState state{};
                            state.seed = seeds[hit];
                            state.advance = ADVANCES;
                            ret.emplace_back(state);
                        }
                        return ret;
                    }
                );
                if (searches >= 1000){
                    return name + "wrong range of advances";
                }
                if (hits.empty() != (distance > RADIUS * WIDER_SEED_SEARCH)){
                    return name + (hits.empty() ? "not found" : "found too far away");
                }
                const size_t expected = distance <= 5 ? 1 : distance <= 10 ? 5 : distance <= 20 ? 6 : 7;
                if (searches != expected){
                    return name + std::to_string(searches) + " searches";
                }
                std::sort(looked_at.begin(), looked_at.end());
                if (std::adjacent_find(looked_at.begin(), looked_at.end()) != looked_at.end()){
                    return name + "a seed is searched twice";
                }
                if (hits.empty()){
                    continue;
                }

                //  The calibration then brings the next reset back to the target.
                RngCalibrationHistory history;
                history.results.emplace_back(hits[0]);
                history.calibrations.emplace_back(RngCalibrations{});
                const double offset = get_seed_calibration_frames(history, seeds, int16_t(position));
                if (offset != double(position - hit)){
                    return name + "the seed calibration is " + std::to_string(offset) + " frames";
                }
            }
        }

        //  A seed that is in the list twice: the closest one counts.
        RngCalibrationHistory history;
        AdvRngState state{};
        state.seed = 7;
        history.results.emplace_back(state);
        history.calibrations.emplace_back(RngCalibrations{});
        if (get_seed_calibration_frames(history, {7, 1, 2, 3, 7}, 3) != -1){
            return "The closest of two equal seeds is not the one that counts";
        }
        if (get_seed_calibration_frames(history, {7, 1, 2, 3, 7}, 1) != 1){
            return "The closest of two equal seeds is not the one that counts at the start of the list";
        }

        //  A first hit far away, and then one close to the target: only the close one counts.
        std::vector<uint16_t> list(81);
        for (size_t c = 0; c < list.size(); c++){
            list[c] = uint16_t(100 + c);
        }
        history = {};
        state.seed = 110;
        history.results.emplace_back(state);
        history.calibrations.emplace_back(RngCalibrations{});
        if (get_seed_calibration_frames(history, list, 40) != 30){
            return "A hit far away does not bring the next reset closer";
        }
        state.seed = 138;
        history.results.emplace_back(state);
        history.calibrations.emplace_back(RngCalibrations{30, 0, 0});
        if (get_seed_calibration_frames(history, list, 40) != 32){
            return "A hit far away still counts after a close one";
        }
        state.seed = 141;
        history.results.emplace_back(state);
        history.calibrations.emplace_back(RngCalibrations{32, 0, 0});
        if (get_seed_calibration_frames(history, list, 40) != 31.5){
            return "Close hits are not averaged";
        }
        return true;
    }
};


class Test_RngWildPid : public UnitTest{
public:
    Test_RngWildPid()
        : UnitTest("PokemonFRLG::RngLoop - Wild PID")
    {}

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        const std::vector<AdvEncounterSlot> slots(12, AdvEncounterSlot{"rattata", 2, 5});
        struct Known{
            uint64_t advances;
            AdvNature nature;
            size_t rejected;
        };
        //  Targets with many of them, which players worked out in Emerald.
        for (const Known& known : {Known{1697, AdvNature::Hardy, 119}, Known{34028, AdvNature::Naughty, 70}}){
            AdvRngWildSearcher searcher(0, known.advances, slots, AdvRngMethod::Method1);
            const size_t rejected = count_rejected_pids(searcher.state);
            if (rejected != known.rejected || searcher.generate_pokemon().nature != known.nature){
                return "Advance " + std::to_string(known.advances) + ": " + std::to_string(rejected) + " PIDs thrown away";
            }
        }

        //  The PID behind the ones that are thrown away is that of the Pokemon.
        AdvRngWildSearcher searcher(0x70FE, 5000, slots, AdvRngMethod::Method1);
        for (size_t c = 0; c < 2000; c++){
            uint32_t low = searcher.state.s3;
            for (size_t i = count_rejected_pids(searcher.state); i > 0; i--){
                low = lcrng_next(lcrng_next(low));
            }
            const uint32_t pid = (lcrng_next(low) & 0xFFFF0000) | (low >> 16);
            if (searcher.generate_pokemon().pid != pid){
                return "Another PID at advance " + std::to_string(5000 + c);
            }
            searcher.advance_state();
        }

        struct Case{
            size_t rejected;
            AdvRngMethod method;
            bool rod;
            std::string start;
        };
        for (const Case& item : {
            Case{350, AdvRngMethod::Method1, false, "This target most likely cannot be caught."},
            Case{300, AdvRngMethod::Method2, true,  "This target most likely cannot be caught."},
            Case{299, AdvRngMethod::Method1, false, "This target may be hard to catch."},
            Case{220, AdvRngMethod::Method4, true,  "This target may be hard to catch."},
            Case{219, AdvRngMethod::Method1, false, ""},
            Case{11,  AdvRngMethod::Method2, true,  "This target may never be caught with these IVs."},
            Case{12,  AdvRngMethod::Method2, true,  ""},
            Case{11,  AdvRngMethod::Method2, false, ""},
            Case{0,   AdvRngMethod::Method4, true,  ""},
        }){
            const std::string warning = wild_pid_warning(item.rejected, item.method, item.rod);
            if (item.start.empty() ? !warning.empty() : warning.find(item.start) != 0){
                return std::to_string(item.rejected) + " PIDs thrown away: \"" + warning + "\"";
            }
        }
        return true;
    }
};

}


void add_tests_RngLoop(UnitTestDatabase& database){
    database.add<Test_RngLaunchDelay>();
    database.add<Test_RngParity>();
    database.add<Test_RngEggMethod>();
    database.add<Test_RngWiderSearch>();
    database.add<Test_RngWildPid>();
}


}
}
}
