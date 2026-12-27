/*  RNG Loop Tests
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  What the RNG programs decide before and between two resets: the seed delay after a longer launch delay,
 *  whether a target can be reached at all, which method made an egg, whether a target gives an egg at all, how
 *  far a search looks, what to say of a wild Pokemon that the game takes long to find or of a roaming one that is
 *  not the target, whether the Pokemon that was caught is the target, the scenes of the legendary Pokemon, and the
 *  games without a seed list of their own.
 *
 */

#include <algorithm>
#include <string>
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "PokemonFRLG_EggRngChecks.h"
#include "PokemonFRLG_HardReset.h"
#include "PokemonFRLG_RngCalibration.h"
#include "PokemonFRLG_RngMessages.h"
#include "PokemonFRLG_RngParity.h"
#include "PokemonFRLG_RngTargetSearch.h"
#include "PokemonFRLG_SeedsDatabase.h"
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


//  Eggs from outside this program: two that a player got on a real Sapphire cartridge (with an empty battery, so
//  the seed is always 05A0), with the advances that were worked out for them, method Normal. FireRed and
//  LeafGreen make an egg in the same way.
class Test_RngCartridgeEggs : public UnitTest{
public:
    Test_RngCartridgeEggs()
        : UnitTest("PokemonFRLG::RngLoop - Cartridge Eggs")
    {}

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        const uint16_t SEED = 0x05A0;
        //  HP, Attack, Defense, Sp.Attack, Sp.Defense, Speed. The zeros are not known, and not in these eggs.
        AdvIVs parent_a{0, 0, 4, 0, 31, 0};
        AdvIVs parent_b{31, 31, 0, 31, 0, 31};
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
            AdvRngEggSearcher searcher(SEED, known.held, SEED, known.pickup, AdvRngMethod::Method1);
            const AdvPokemonResult egg = searcher.generate_pokemon(parent_a, parent_b);
            if (egg.pid != known.pid){
                return name + "PID " + to_hex_string(egg.pid);
            }
            if (egg.nature != known.nature){
                return name + nature_to_string(egg.nature);
            }
            if (egg.ivs.hp != known.ivs.hp || egg.ivs.attack != known.ivs.attack || egg.ivs.defense != known.ivs.defense
                || egg.ivs.spatk != known.ivs.spatk || egg.ivs.spdef != known.ivs.spdef || egg.ivs.speed != known.ivs.speed
            ){
                return name + "other IVs";
            }
            if (!no_egg_on_target_message(SEED, known.held, AdvEggCompatibility::medium, false).empty()){
                return name + "it should not exist";
            }
        }
        return true;
    }
};


class Test_RngEggTarget : public UnitTest{
public:
    Test_RngEggTarget()
        : UnitTest("PokemonFRLG::RngLoop - Egg Target")
    {}

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        const uint16_t SEED = 0x70FE;
        using Compatibility = AdvEggCompatibility;

        //  "roll": the number that the game draws there, which has to be below 20, 50 or 70.
        struct Known{
            uint64_t advances;
            uint32_t roll;
        };
        for (const Known& known : {
            Known{10000, 80}, Known{9999, 32}, Known{10001, 52}, Known{10003, 36}, Known{DEFAULT_HELD_ADVANCES, 0},
        }){
            const std::string name = "Held Advances " + std::to_string(known.advances) + ": ";
            const uint32_t roll = (AdvRngSearcher(SEED, known.advances).state.s0 >> 16) * 100 / 0xffff;
            if (roll != known.roll){
                return name + "roll " + std::to_string(roll);
            }
            for (const auto& [compatibility, limit] : {
                std::pair{Compatibility::low, 20u}, std::pair{Compatibility::medium, 50u}, std::pair{Compatibility::high, 70u}
            }){
                for (bool egg_waits : {false, true}){
                    if (no_egg_on_target_message(SEED, known.advances, compatibility, egg_waits).empty() != (roll < limit)){
                        return name + "wrong for a limit of " + std::to_string(limit);
                    }
                }
            }
        }

        const std::vector<uint64_t> low = nearest_egg_advances(SEED, 10000, Compatibility::low, 3);
        const std::vector<uint64_t> high = nearest_egg_advances(SEED, 10000, Compatibility::high, 3);
        if (low != std::vector<uint64_t>{9993, 9995, 10009} || high != std::vector<uint64_t>{9998, 9999, 10001}){
            return "Not the nearest advances";
        }
        for (uint64_t advances : nearest_egg_advances(SEED, MIN_HELD_ADVANCES, Compatibility::low, 3)){
            if (advances < MIN_HELD_ADVANCES){
                return "An advance that Held Advances does not take: " + std::to_string(advances);
            }
        }

        struct Text{
            uint64_t advances;
            Compatibility compatibility;
            bool egg_waits;
            std::vector<std::string> wanted;
            std::vector<std::string> unwanted;
        };
        const std::string none = "No Parent Compatibility gives an egg on this advance";
        const std::string there = "on this very advance";
        const std::string very_well = "\"The two seem to get along very well\" there is an egg on this very advance";
        const std::string both = "With \"The two seem to get along\" or " + very_well;
        const std::string ask = "ask the Day-Care Man";
        const std::string wrong = "or the wrong Parent Compatibility";
        for (const Text& text : {
            Text{10000, Compatibility::low,     false, {"Held Seed 70FE", none, "9993, 9995 and 10009, but"}, {there, wrong}},
            Text{10000, Compatibility::high,    false, {none, "9998, 9999 and 10001, but", "frames instead of advances"}, {there, wrong}},
            Text{9999,  Compatibility::low,     false, {"can never give an egg", both, ask, "typing error", wrong}, {none}},
            Text{10001, Compatibility::low,     false, {"With " + very_well, ask, wrong}, {none}},
            //  While an egg waits the Day-Care Man says nothing of the parents.
            Text{10001, Compatibility::medium,  true,  {"The egg that waits in the save", "With " + very_well}, {"can never give an egg", ask}},
        }){
            const std::string message =
                no_egg_on_target_message(SEED, text.advances, text.compatibility, text.egg_waits);
            for (const std::string& wanted : text.wanted){
                if (message.find(wanted) == std::string::npos){
                    return "\"" + wanted + "\" is not in: " + message;
                }
            }
            for (const std::string& unwanted : text.unwanted){
                if (message.find(unwanted) != std::string::npos){
                    return "\"" + unwanted + "\" is in: " + message;
                }
            }
        }
        return true;
    }
};


class Test_RngEggMethodCounts : public UnitTest{
public:
    Test_RngEggMethodCounts()
        : UnitTest("PokemonFRLG::RngLoop - Egg Method Counts")
    {}

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        const AdvRngMethod NORMAL = AdvRngMethod::Method1;
        const AdvRngMethod SPLIT = AdvRngMethod::Method2;
        const AdvRngMethod MIXED = AdvRngMethod::Method4;
        EggMethodCounts counts;
        //  The methods of the matches of each egg, and the line in the log after it.
        struct Egg{
            std::vector<AdvRngMethod> hits;
            std::string message;
        };
        for (const Egg& egg : {
            Egg{{NORMAL, MIXED}, ""},
            Egg{{}, ""},
            Egg{{NORMAL}, "Egg methods so far: Normal 1"},
            Egg{{MIXED, MIXED}, "Egg methods so far: Normal 1, Mixed 1"},
            Egg{{MIXED}, "Egg methods so far: Mixed 2, Normal 1"},
            Egg{{MIXED, SPLIT}, "Egg methods so far: Mixed 2, Normal 1"},
            Egg{{MIXED}, "Egg methods so far: Mixed 3, Normal 1"},
        }){
            std::vector<std::pair<AdvRngState, AdvRngState>> hits;
            for (AdvRngMethod method : egg.hits){
                //  The held state has the method of the target, not the one of the egg.
                AdvRngState held{};
                held.method = SPLIT;
                AdvRngState pickup{};
                pickup.method = method;
                hits.emplace_back(held, pickup);
            }
            counts.add(hits);
            if (counts.message() != egg.message){
                return "\"" + counts.message() + "\" instead of \"" + egg.message + "\"";
            }
        }

        EggMethodCounts first;
        first.add(std::vector<std::pair<AdvRngState, AdvRngState>>(1));
        if (!first.message().empty()){
            return "One egg is not enough to say something";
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


//  Several advances of one seed give the very same wild Pokemon.
class Test_RngSamePokemon : public UnitTest{
public:
    Test_RngSamePokemon()
        : UnitTest("PokemonFRLG::RngLoop - Same Pokemon on more advances")
    {}

    //  What the program searches with. "spread": how far each IV that was read can be off.
    static AdvRngFilters filters_of(const AdvWildPokemonResult& pokemon, int spread){
        auto range = [=](uint8_t iv){
            return IvRange{int8_t(std::max(iv - spread, 0)), int8_t(std::min(iv + spread, 31))};
        };
        AdvRngFilters filters{};
        filters.species = pokemon.species;
        filters.level = pokemon.level;
        filters.gender = AdvGender::Any;
        filters.nature = pokemon.nature;
        filters.ability = pokemon.ability;
        filters.shiny = AdvShinyType::Any;
        filters.method = AdvRngMethod::Any;
        filters.ivs = {
            range(pokemon.ivs.hp), range(pokemon.ivs.attack), range(pokemon.ivs.defense),
            range(pokemon.ivs.spatk), range(pokemon.ivs.spdef), range(pokemon.ivs.speed),
        };
        return filters;
    }

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        const uint16_t SEED = 0x70FE;
        const uint64_t ADVANCES = 10002;
        const uint64_t RADIUS = 1024;

        const std::vector<AdvEncounterSlot> route_1{
            {"pidgey", 3, 3}, {"rattata", 3, 3}, {"pidgey", 3, 3}, {"rattata", 3, 3},
            {"pidgey", 2, 2}, {"rattata", 2, 2}, {"pidgey", 3, 3}, {"rattata", 3, 3},
            {"pidgey", 4, 4}, {"rattata", 4, 4}, {"pidgey", 5, 5}, {"rattata", 4, 4},
        };
        std::vector<AdvEncounterSlot> monean_chamber(12, AdvEncounterSlot{"unown-a", 25, 25});
        monean_chamber[11].species = "unown-?";

        struct Place{
            std::string name;
            const std::vector<AdvEncounterSlot>& slots;
            std::vector<uint64_t> same;     //  The advances that give the target.
        };
        std::vector<uint64_t> chamber_advances{9980, 9982};
        for (uint64_t c = 9986; c <= 10022; c += 2){
            chamber_advances.emplace_back(c);
        }
        for (const Place& place : {
            Place{"Route 1", route_1, {9990, 10002, 10122}},
            Place{"Monean Chamber", monean_chamber, chamber_advances},
        }){
            const std::string name = place.name + ": ";
            AdvRngWildSearcher searcher(SEED, ADVANCES, place.slots, AdvRngMethod::Method1);
            const AdvWildPokemonResult target = searcher.generate_pokemon();
            auto search = [&](const AdvWildPokemonResult& caught, int spread){
                AdvRngFilters filters = filters_of(caught, spread);
                return searcher.search(filters, {SEED}, ADVANCES - RADIUS, ADVANCES + RADIUS);
            };
            auto only_target = [&](const std::vector<AdvRngState>& hits){
                return only_target_hits(hits, searcher, SEED, ADVANCES, target, false);
            };

            //  The target was caught.
            const std::vector<AdvRngState> hits = search(target, 0);
            std::vector<uint64_t> advances;
            for (const AdvRngState& hit : hits){
                advances.emplace_back(hit.advance);
            }
            if (advances != place.same){
                return name + std::to_string(hits.size()) + " advances give the target";
            }
            std::vector<AdvRngState> left = only_target(hits);
            if (left.size() != 1 || !have_hit_target(SEED, ADVANCES, left[0])){
                return name + "the target is not known as the target";
            }
            if (methods_on_target(SEED, ADVANCES, left) != std::vector<AdvRngMethod>{AdvRngMethod::Method1}){
                return name + "wrong method of the target";
            }

            //  The game used another method: the same PID and other IVs.
            searcher.set_seed(SEED);
            searcher.set_state_advances(ADVANCES);
            searcher.state.method = AdvRngMethod::Method2;
            left = only_target(search(searcher.generate_pokemon(), 0));
            if (left.size() != 1 || methods_on_target(SEED, ADVANCES, left) != std::vector<AdvRngMethod>{AdvRngMethod::Method2}){
                return name + "the other method is not seen";
            }

            //  The IVs are hardly known, so other Pokemon fit too: no hit.
            const std::vector<AdvRngState> vague = search(target, 31);
            left = only_target(vague);
            if (vague.size() <= hits.size() || left != vague || all_equal(left)){
                return name + "a hit although other Pokemon fit too";
            }

            //  One other Pokemon next to the target, on the same seed or on another one.
            for (uint16_t seed : {SEED, uint16_t(SEED + 1)}){
                std::vector<AdvRngState> two = hits;
                AdvRngWildSearcher other(seed, ADVANCES + 1, place.slots, AdvRngMethod::Method1);
                two.emplace_back(other.state);
                if (only_target(two) != two){
                    return name + "a hit although one other Pokemon fits too";
                }
            }

            //  Another Pokemon was caught.
            searcher.set_seed(SEED);
            searcher.set_state_advances(ADVANCES + 1);
            searcher.state.method = AdvRngMethod::Method1;
            const std::vector<AdvRngState> missed = search(searcher.generate_pokemon(), 0);
            left = only_target(missed);
            if (missed.empty() || left != missed || std::any_of(left.begin(), left.end(), [&](const AdvRngState& hit){
                return have_hit_target(SEED, ADVANCES, hit);
            })){
                return name + "a miss counts as a hit";
            }
        }
        AdvRngWildSearcher searcher(SEED, ADVANCES, route_1);
        if (!only_target_hits({}, searcher, SEED, ADVANCES, searcher.generate_pokemon(), false).empty()){
            return "A search without matches gives a hit";
        }
        return true;
    }
};


class Test_RngLegendaryScenes : public UnitTest{
public:
    Test_RngLegendaryScenes()
        : UnitTest("PokemonFRLG::RngLoop - Scenes of the legendary Pokemon")
    {}

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        struct Scene{
            PokemonFRLG_RngTarget target;
            int64_t frames;     //  From the last button press to the moment the game makes the Pokemon.
            uint64_t duration;  //  What check_timings() asks for in ms.
            uint64_t fewest;    //  In-game advances without a calibration.
        };
        for (const Scene& scene : {
            Scene{PokemonFRLG_RngTarget::articuno,       2,   5000, 440},
            Scene{PokemonFRLG_RngTarget::lugia,          273, 5000, 990},
            Scene{PokemonFRLG_RngTarget::hooh,           376, 4000, 1070},
            Scene{PokemonFRLG_RngTarget::deoxys_attack,  498, 5000, 1440},
            Scene{PokemonFRLG_RngTarget::deoxys_defense, 498, 5000, 1440},
        }){
            const std::string name = "Scene of " + std::to_string(scene.frames) + " frames: ";
            const int64_t offset = fixed_advances_offset(scene.target);
            if (offset != 160 - 2 * (scene.frames - 2)){
                return name + "an offset of " + std::to_string(offset);
            }
            for (double calibration : {0., -30., 50.5, -542., 5000.}){
                //  As prepare_timings() works the delay out.
                auto delay = [&](uint64_t advances){
                    return (double(advances) + calibration + double(offset)) * FRLG_FRAME_DURATION / 2;
                };
                const uint64_t fewest = min_ingame_advances(scene.target, Language::English, calibration);
                if (delay(fewest) < double(scene.duration)){
                    return name + std::to_string(fewest) + " in-game advances are too few";
                }
                if (fewest > 0 && delay(fewest - 10) >= double(scene.duration)){
                    return name + std::to_string(fewest) + " in-game advances are more than it needs";
                }
            }
            const uint64_t uncalibrated = min_ingame_advances(scene.target, Language::English, 0);
            if (uncalibrated != scene.fewest){
                return name + "at least " + std::to_string(uncalibrated) + " in-game advances without a calibration";
            }
            //  "Fewest advances" of "Find the target myself" starts at 3000, with the 200 of the Continue screen.
            if (200 + uncalibrated > 3000){
                return name + "the default of Fewest advances is too low";
            }
        }
        return true;
    }
};


class Test_RngSeedListLanguage : public UnitTest{
public:
    Test_RngSeedListLanguage()
        : UnitTest("PokemonFRLG::RngLoop - Language of the seed list")
    {}

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        for (Language language : {
            Language::English, Language::Japanese, Language::Spanish, Language::French, Language::German, Language::Italian,
        }){
            const std::string name = language_data(language).name;
            const std::string message = english_seed_list_message(language);
            const bool english_list = seeds_json_path(true, language) == seeds_json_path(true, Language::English);
            if (message.empty() == (english_list && language != Language::English)){
                return name + (message.empty() ? ": no message" : ": a message that is not needed");
            }
            if (!message.empty() && message.find("for the " + name + " game") == std::string::npos){
                return name + ": the message does not name the game";
            }
        }
        return true;
    }
};


class Test_RngOtherRoamer : public UnitTest{
public:
    Test_RngOtherRoamer()
        : UnitTest("PokemonFRLG::RngLoop - Other Roamer")
    {}

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        const std::string roamers[3][2] = {{"raikou", "Raikou"}, {"entei", "Entei"}, {"suicune", "Suicune"}};
        for (const auto& target : roamers){
            for (const auto& caught : roamers){
                const std::string message = other_roamer_message(target[0], caught[0]);
                const std::string start = "Target is set to " + target[1] + ", but " + caught[1] + " is the one that roams";
                const bool right = target[0] == caught[0]
                    ? message.empty()
                    : message.find(start) == 0 && message.find("Set Target to " + caught[1]) != std::string::npos;
                if (!right){
                    return caught[1] + " with the target " + target[1] + ": \"" + message + "\"";
                }
            }
            //  Not read, or another one of the same grass.
            for (const char* caught : {"", "rattata", "pidgey"}){
                if (!other_roamer_message(target[0], caught).empty()){
                    return "Stops for \"" + std::string(caught) + "\"";
                }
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
    database.add<Test_RngCartridgeEggs>();
    database.add<Test_RngEggTarget>();
    database.add<Test_RngEggMethodCounts>();
    database.add<Test_RngWiderSearch>();
    database.add<Test_RngWildPid>();
    database.add<Test_RngSamePokemon>();
    database.add<Test_RngLegendaryScenes>();
    database.add<Test_RngSeedListLanguage>();
    database.add<Test_RngOtherRoamer>();
}


}
}
}
