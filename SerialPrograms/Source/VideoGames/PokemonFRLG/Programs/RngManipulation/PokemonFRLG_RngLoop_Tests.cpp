/*  RNG Loop Tests
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  What the RNG programs decide before and between two resets: the seed delay after a longer launch delay,
 *  whether a target can be reached at all, which method made an egg, whether a target gives an egg at all, when an
 *  egg is worth saving for a shiny one and what the eggs that hatch from it tell, how far a search looks, what to say
 *  of a wild Pokemon that the game takes long to find or of a roaming one that is not the target, whether a wild Pokemon
 *  holds an item, whether the Pokemon that was caught is the target, the scenes of the legendary Pokemon, and the games
 *  without a seed list of their own.
 *
 */

#include <algorithm>
#include <cmath>
#include <functional>
#include <optional>
#include <set>
#include <string>
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "PokemonFRLG_EggRngChecks.h"
#include "PokemonFRLG_HardReset.h"
#include "PokemonFRLG_RngCalibration.h"
#include "PokemonFRLG_RngMessages.h"
#include "PokemonFRLG_RngParity.h"
#include "PokemonFRLG_RngTargetSearch.h"
#include "PokemonFRLG_SeedsDatabase.h"
#include "PokemonFRLG_WildItem.h"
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


//  The sons of a Nidoran (female) and an Illumise are of another species.
class Test_RngEggSonOfOtherSpecies : public UnitTest{
public:
    Test_RngEggSonOfOtherSpecies()
        : UnitTest("PokemonFRLG::RngLoop - Egg Son Of Other Species")
    {}

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        const uint16_t SEED = 0x70FE;
        const AdvEggCompatibility HIGH = AdvEggCompatibility::high;
        size_t sons = 0;
        size_t eggs = 0;
        AdvRngEggSearcher searcher(SEED, 0, SEED, 5000, AdvRngMethod::Method1);
        for (uint64_t advances = 9000; advances < 9500; advances++){
            searcher.set_held_state_advances(advances);
            if (!egg_held_at_state(searcher.held_state.s0, HIGH)){
                continue;
            }
            const uint16_t pid_low = uint16_t(searcher.generate_egg().pid & 0xffff);
            const bool son = pid_low >= 0x8000;
            eggs++;
            sons += son ? 1 : 0;
            for (const std::string species : {"nidoran-f", "illumise"}){
                const std::string message = other_species_on_target_message(species, SEED, advances);
                if (egg_can_be_species(species, pid_low) == son || message.empty() == son){
                    return species + ", Held Advances " + std::to_string(advances) + ": wrong";
                }
                if (son && message.find(species == "illumise" ? "is a Volbeat" : "is a male Nidoran") == std::string::npos){
                    return "The message does not name what hatches: " + message;
                }
            }
            for (const std::string species : {"nidoran-m", "volbeat", "togepi"}){
                if (!egg_can_be_species(species, pid_low) || !other_species_on_target_message(species, SEED, advances).empty()){
                    return species + ": this can be any egg";
                }
            }
        }
        if (sons < eggs / 3 || sons > eggs * 2 / 3){
            return std::to_string(sons) + " of " + std::to_string(eggs) + " eggs are a son";
        }

        const std::vector<EggSighting> saved{{10000, {}, {}}};
        const size_t all = held_eggs_in_save(SEED, HIGH, "nidoran-m", saved, {}).size();
        const std::vector<HeldEgg> daughters = held_eggs_in_save(SEED, HIGH, "nidoran-f", saved, {});
        if (daughters.empty() || daughters.size() >= all){
            return "The egg that waits: " + std::to_string(daughters.size()) + " of " + std::to_string(all);
        }
        for (const HeldEgg& egg : daughters){
            if (egg.pid_low >= 0x8000){
                return "A son is still among the eggs that wait";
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


//  "Make the egg shiny", held part: which egg to save.
class Test_RngShinyEggHeld : public UnitTest{
public:
    Test_RngShinyEggHeld()
        : UnitTest("PokemonFRLG::RngLoop - Shiny Egg Held")
    {}

    static std::string text(std::optional<uint64_t> advances){
        return advances ? std::to_string(*advances) : "nothing";
    }
    static EggHits hits_on(const std::vector<uint64_t>& held){
        EggHits hits;
        for (uint64_t advances : held){
            hits.emplace_back();
            hits.back().first.advance = advances;
        }
        return hits;
    }
    //  Every how many advances an egg without Rare Candies fits.
    static std::vector<int> fits_every(int step){
        std::vector<int> ret;
        for (int c = -int(SHINY_EGG_RADIUS); c <= int(SHINY_EGG_RADIUS); c += step){
            ret.emplace_back(c);
        }
        return ret;
    }

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        const uint64_t TARGET = 9995;
        const RngCalibrations INITIAL{0, 0, 6};

        //  Each reset with another calibration, and the advances that its egg fits: the true one is always 20 too late.
        auto sightings = [&](const std::vector<std::vector<int>>& others, int spread){
            std::vector<EggSighting> eggs;
            for (size_t c = 0; c < others.size(); c++){
                const RngCalibrations calibrations{0, double(c % 2), double(6 + 2 * c)};
                std::vector<uint64_t> held;
                for (int other : others[c]){
                    held.emplace_back(uint64_t(int(TARGET) + other));
                }
                held.emplace_back(expected_advances(20, TARGET, calibrations) + uint64_t(c % 2 == 0 ? spread : 0));
                eggs.push_back({TARGET, calibrations, hits_on(held)});
            }
            return eggs;
        };
        struct Case{
            const char* name;
            std::vector<EggSighting> eggs;
            bool known;
        };
        for (const Case& item : std::vector<Case>{
            {"No eggs", {}, false},
            {"An egg that fits nothing", {{TARGET, INITIAL, {}}}, false},
            {"Two clear eggs", sightings({{}, {}}, 0), true},
            {"Two clear eggs, two advances apart", sightings({{}, {}}, 2), true},
            {"Two eggs that fit two timings", sightings({{-60}, {-57}}, 0), false},
            {"Three eggs that fit two timings, and a fourth", sightings({{-60}, {-57}, {-56}, {90}}, 0), true},
            {"Two eggs that fit nearly every advance", sightings({fits_every(3), fits_every(4)}, 0), false},
        }){
            const std::optional<double> timing = held_timing(item.eggs, INITIAL);
            if (timing.has_value() != item.known || (timing && std::abs(*timing - 20) > 2)){
                return std::string(item.name) + ": the timing is " + (timing ? std::to_string(*timing) : "unknown");
            }
            //  An egg is worth saving with the second one that agrees, or if the eggs keep being unclear.
            const RngCalibrations calibrations{0, 0, -20};
            std::optional<uint64_t> wanted;
            if (item.known){
                wanted = expected_advances(*timing, TARGET, calibrations);
            }else if (item.eggs.size() >= MAX_UNCLEAR_HELD_EGGS){
                wanted = TARGET;
            }
            const std::optional<uint64_t> saved = held_advances_to_save(item.eggs, timing, TARGET, calibrations);
            if (saved != wanted){
                return std::string(item.name) + ": takes " + text(saved) + " and not " + text(wanted);
            }
        }
        const std::vector<EggSighting> unclear(MAX_UNCLEAR_HELD_EGGS);
        if (held_advances_to_save(unclear, std::nullopt, TARGET, INITIAL) != TARGET
            || held_advances_to_save({unclear[0]}, 20., TARGET, INITIAL)
        ){
            return "Eggs that stay unclear keep it waiting, or one egg is enough";
        }

        //  The next reset ends on the target, or next to it as long as the resets tell nothing.
        for (double timing : {0., 7., -13., 3.4}){
            for (size_t retries = 0; retries < 6; retries++){
                const RngCalibrations calibrations = calibrations_of_timing(timing, {5, 0.5, 9}, retries);
                const int bumps[] = {0, 1, -1, 2, -2, 3};
                if (expected_advances(timing, TARGET, calibrations) != uint64_t(int(TARGET) + bumps[retries])
                    || std::abs(calibrations.csf_offset) >= 2 || calibrations.seed_offset != 5
                ){
                    return "Timing " + std::to_string(timing) + ", " + std::to_string(retries) + " retries: ends on "
                        + std::to_string(expected_advances(timing, TARGET, calibrations));
                }
            }
        }
        if (!(calibrations_of_timing(std::nullopt, INITIAL, 0) == INITIAL)){
            return "Does not start with the calibrations of the options";
        }

        //  The egg that was saved, once it hatched. It fits three advances, and the other eggs tell which one it is.
        const uint64_t SAVED = nearest_egg_advances(0x70FE, TARGET + 40, AdvEggCompatibility::high, 1)[0];
        for (bool others : {false, true}){
            std::vector<EggSighting> eggs;
            if (others){
                eggs = sightings({fits_every(20), fits_every(30), {}}, 0);
                for (EggSighting& egg : eggs){
                    egg.calibrations.ingame_offset += double(TARGET + 20) - double(SAVED);
                }
            }
            eggs.push_back({TARGET, {0, 0, 0}, hits_on({TARGET - 90, TARGET, SAVED})});
            const std::vector<HeldEgg> held_eggs = held_eggs_in_save(
                0x70FE, AdvEggCompatibility::high, "togepi", eggs, INITIAL
            );
            const HeldEgg* likeliest = &held_eggs[0];
            for (const HeldEgg& egg : held_eggs){
                likeliest = egg.weight > likeliest->weight ? &egg : likeliest;
                if (egg.weight <= 0 || egg.seed != 0x70FE){
                    return "Rules an egg out with what a single one says";
                }
            }
            if (likeliest->advances != (others ? SAVED : TARGET)){
                return "The egg that waits: takes " + std::to_string(likeliest->advances) + " and not "
                    + std::to_string(others ? SAVED : TARGET);
            }
            if (others && clear_held_advances(held_eggs) != SAVED){
                return "Does not see that the egg is clear";
            }
        }
        //  The Held Advances only move once it is clear.
        if (clear_held_advances({{0x70FE, 9930, 1, 0.4}, {0x70FE, 10119, 2, 0.5}, {0x70FE, 9995, 3, 0.3}})
            || clear_held_advances({{0x70FE, 9930, 1, 0.4}, {0x70FE, 10119, 2, 0.9}, {0x70FE, 9995, 3, 0.3}}) != 10119
            || clear_held_advances({})
        ){
            return "The Held Advances move to a guess, or not to the egg that it is";
        }

        //  A seed that gives an egg, for who has none.
        std::vector<InitialSeedEntry> seeds;
        for (uint16_t c = 0; c < 200; c++){
            seeds.push_back({uint16_t(c * 331 + 5), 40000 - uint64_t(c) * 17, SeedButton::A, BlackoutButton::None});
        }
        const std::optional<uint16_t> seed = seed_with_egg(seeds, TARGET, AdvEggCompatibility::low, 38000);
        if (!seed || !no_egg_on_target_message(*seed, TARGET, AdvEggCompatibility::low, false).empty()){
            return "No seed with an egg was found";
        }
        //  The list goes from slow to quick: every seed after this one is too early, or gives no egg.
        for (size_t c = seeds.size(); c-- > 0 && seeds[c].seed != *seed;){
            if (seeds[c].seed_time_ms >= 38000
                && no_egg_on_target_message(seeds[c].seed, TARGET, AdvEggCompatibility::low, false).empty()
            ){
                return "There is a quicker seed with an egg";
            }
        }
        if (seed_with_egg(seeds, TARGET, AdvEggCompatibility::low, 40001)){
            return "Takes a seed that comes too early";
        }
        if (held_seed_not_found_message(uint16_t(0xAB)).find("fill in 00AB.") == std::string::npos
            || held_seed_not_found_message(std::nullopt).find("there is none") == std::string::npos
        ){
            return "The advice about the Held Seed is wrong: " + held_seed_not_found_message(uint16_t(0xAB));
        }
        return true;
    }
};

//  "Make the egg shiny", pickup part: what an egg that hatched says, and the way to another target.
class Test_RngShinyEggPickup : public UnitTest{
public:
    Test_RngShinyEggPickup()
        : UnitTest("PokemonFRLG::RngLoop - Shiny Egg Pickup")
    {}

    static constexpr uint64_t HELD = 9995;

    static EggHits hits_on(uint64_t held, const std::vector<uint64_t>& pickups){
        EggHits hits;
        for (uint64_t advances : pickups){
            hits.emplace_back();
            hits.back().first.advance = held;
            hits.back().second.advance = advances;
        }
        return hits;
    }

    //  Eggs of one save. Each held egg alone fits a timing that chance made up: only the true one fits the same one in
    //  every egg.
    static UnitTestResult check_timing(){
        const RngCalibrations INITIAL{0, 0, 0};
        const double TIMING = -31;
        std::vector<HeldEgg> held_eggs;
        for (uint64_t c = 0; c < 40; c++){
            held_eggs.push_back({0, HELD - 20 + c, 0, 1});
        }
        std::vector<EggSighting> eggs;
        uint32_t random = 12345;
        for (size_t egg = 0; egg < 12; egg++){
            const uint64_t target = egg < 6 ? 5000 : 71001;
            const RngCalibrations calibrations = calibrations_of_timing(std::nullopt, INITIAL, egg);
            EggHits hits;
            for (uint64_t c = 0; c < held_eggs.size(); c++){
                std::vector<uint64_t> pickups;
                if (c == 7){
                    pickups.emplace_back(expected_advances(TIMING, target, calibrations) + egg % 3 - 1);
                }
                for (int other = 0; other < 3; other++){
                    random = random * 1103515245 + 12345;
                    pickups.emplace_back(target - SHINY_EGG_RADIUS + (random >> 16) % (2 * SHINY_EGG_RADIUS + 1));
                }
                const EggHits more = hits_on(held_eggs[size_t(c)].advances, pickups);
                hits.insert(hits.end(), more.begin(), more.end());
            }
            eggs.push_back({target, calibrations, hits});
            const std::optional<double> timing = pickup_timing(eggs, held_eggs, INITIAL);
            if (egg == 0 && timing){
                return "One egg is enough to know the timing";
            }
            if ((timing || egg + 1 == 12) && std::abs(timing.value_or(0) - TIMING) > 2){
                return "After " + std::to_string(egg + 1) + " eggs the timing is "
                    + (timing ? std::to_string(*timing) : "unknown") + " and not " + std::to_string(TIMING);
            }
        }

        //  To another target the misses stay the same.
        const RngCalibrationHistory history = pickups_of_timing(eggs, TIMING, held_eggs[7], 0xBEEF, 3000);
        if (history.total_results != eggs.size() || history.results.size() != 5 || history.calibrations.size() != 5){
            return "Keeps " + std::to_string(history.results.size()) + " of " + std::to_string(history.total_results) + " eggs";
        }
        for (size_t c = 0; c < history.results.size(); c++){
            const uint64_t expected = expected_advances(TIMING, 3000, history.calibrations[c]);
            if (history.results[c].seed != 0xBEEF || history.results[c].advance + 5 < expected
                || history.results[c].advance > expected + 5
            ){
                return "The misses change on the way to another target";
            }
        }
        return true;
    }

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        const uint64_t TARGET = 5000;
        struct Case{
            const char* name;
            std::vector<uint64_t> pickups;
            std::optional<double> timing;
            size_t hits;
            bool on_target;
            bool only_target_fits;
        };
        for (const Case& item : std::vector<Case>{
            {"No match", {}, std::nullopt, 0, false, false},
            {"Timing unknown", {4900, 5000, 5100}, std::nullopt, 3, false, false},
            {"Matches far away", {4900, 4990, 5010, 5100}, 11, 2, false, false},
            {"Only matches far away", {4900, 5100}, 11, 2, false, false},
            {"On the target", {4900, 5000}, 11, 1, true, false},
            {"Only the target", {5000, 5000}, 11, 2, true, true},
            {"The target or the one before it", {4999, 5000}, 11, 2, true, false},
            {"The target, but it was expected elsewhere", {4999, 5000}, 20, 2, false, false},
        }){
            //  The calibration of this reset takes 10 of the timing away.
            const ShinyEggResult result = shiny_egg_result(
                {TARGET, {0, 0, -10}, hits_on(HELD, item.pickups)}, item.timing
            );
            if (result.hits.size() != item.hits || result.on_target != item.on_target
                || result.only_target_fits != item.only_target_fits
            ){
                return std::string(item.name) + ": " + std::to_string(result.hits.size()) + " matches"
                    + (result.on_target ? ", on the target" : "") + (result.only_target_fits ? ", only the target" : "");
            }
        }

        const UnitTestResult timing_result = check_timing();
        if (timing_result.result != UnitTestResult::PASSED){
            return timing_result;
        }

        //  To another target: as many seeds away from it.
        RngCalibrationHistory wild;
        for (uint16_t seed : {uint16_t(12), uint16_t(9), uint16_t(3)}){
            AdvRngState hit{};
            hit.seed = seed;
            wild.results.emplace_back(hit);
            wild.calibrations.emplace_back(RngCalibrations{double(seed), 0, 0});
        }
        move_seeds_to_target(wild, {3, 6, 9, 12, 15}, 2, {100, 200, 300, 400}, 1);
        if (wild.results.size() != 2 || wild.calibrations.size() != 2
            || wild.results[0].seed != 300 || wild.results[1].seed != 200 || wild.calibrations[1].seed_offset != 9
        ){
            return "The misses of the seed change on the way to another target";
        }

        //  What the wild Pokemon says of the seed.
        AdvRngState on_target{};
        on_target.seed = 0x1234;
        AdvRngState elsewhere{};
        elsewhere.seed = 0x4321;
        if (!can_be_on_seed({}, 0x1234) || !can_be_on_seed({elsewhere, on_target}, 0x1234) || can_be_on_seed({elsewhere}, 0x1234)){
            return "Leaves an egg behind that can be the shiny one, or hatches one that cannot";
        }
        return check_messages();
    }

    //  Which filter to loosen.
    static UnitTestResult check_messages(){
        ShinyEggFilters filters;
        filters.nature = AdvNature::Timid;
        filters.min_iv_total = 150;
        filters.min_advances = 3000;
        filters.max_advances = 10000;
        auto advice = [&](const std::function<bool(const ShinyEggFilters&)>& exists){
            return no_shiny_egg_target_message(filters, exists);
        };
        struct Case{
            std::function<bool(const ShinyEggFilters&)> exists;
            const char* advice;
        };
        for (const Case& item : std::vector<Case>{
            {[](const ShinyEggFilters& f){ return f.nature == AdvNature::Any; }, "One of these is enough: Nature on \"Any\"."},
            {
                [](const ShinyEggFilters& f){ return f.min_iv_total == 0 || f.max_advances > 30000; },
                "One of these is enough: a lower \"Fewest IVs in total\", or \"Most pickup advances\" up to four times as high."
            },
            {[](const ShinyEggFilters&){ return false; }, "Loosen more than one of them"},
        }){
            if (advice(item.exists).find(item.advice) == std::string::npos){
                return "Says \"" + advice(item.exists) + "\" and not \"" + item.advice + "\"";
            }
        }

        //  The natures of a shiny egg, against every pickup.
        for (uint16_t pid_low : {uint16_t(1), uint16_t(0x8123), uint16_t(0xfffe)}){
            std::set<std::string> natures;
            for (uint32_t high = 0; high < 0x10000; high++){
                const uint32_t pid = (high << 16) | pid_low;
                if (shiny_type(pid, 12345, 54321) != AdvShinyType::Normal){
                    natures.insert(nature_to_string(AdvNature(pid % 25)));
                }
            }
            const std::string text = shiny_natures({0x70FE, 9995, pid_low, 1}, 12345, {54321});
            if (natures.size() != size_t(std::count(text.begin(), text.end(), ',')) + 1
                || !std::all_of(natures.begin(), natures.end(), [&](const std::string& nature){
                    return text.find(nature) != std::string::npos;
                })
            ){
                return "Wrong natures for a shiny egg: " + text;
            }
        }

        filters.max_advances = 2000;
        if (advice([](const ShinyEggFilters&){ return true; }).find("at least 3000 advances") == std::string::npos){
            return "Does not say that there are too few advances: " + advice([](const ShinyEggFilters&){ return true; });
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


//  "Make the egg shiny" on a console of which the seeds come out far from the target.
class Test_RngShinyEggSeeds : public UnitTest{
public:
    Test_RngShinyEggSeeds()
        : UnitTest("PokemonFRLG::RngLoop - Shiny Egg Seeds")
    {}

    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        const int RADIUS = 5;
        const uint64_t ADVANCES = 10000;
        const uint64_t ADVANCES_RADIUS = 1024;
        const int16_t TARGET = int16_t(RADIUS * WIDER_SEED_SEARCH);
        std::vector<uint16_t> seeds;
        for (uint16_t c = 0; c < 2 * RADIUS * WIDER_SEED_SEARCH + 1; c++){
            seeds.emplace_back(uint16_t(c * 163 + 7));
        }

        //  The seed that was hit is 12 further, and a nearby one fits by chance, but many advances away.
        auto found = [&](std::vector<std::pair<int, uint64_t>> matches){
            return search_far_seeds_first(
                logger, seeds, TARGET, RADIUS, ADVANCES, ADVANCES_RADIUS,
                [&](const std::vector<uint16_t>& list, uint64_t min_advances, uint64_t max_advances){
                    std::vector<AdvRngState> ret;
                    for (const auto& match : matches){
                        const uint16_t seed = seeds[size_t(TARGET + match.first)];
                        if (std::find(list.begin(), list.end(), seed) != list.end()
                            && min_advances <= match.second && match.second <= max_advances
                        ){
                            AdvRngState state{};
                            state.seed = seed;
                            state.advance = match.second;
                            ret.emplace_back(state);
                        }
                    }
                    return ret;
                }
            );
        };
        auto is = [&](const std::vector<AdvRngState>& hits, int rows){
            return hits.size() == 1 && hits[0].seed == seeds[size_t(TARGET + rows)];
        };
        if (!is(found({{2, ADVANCES + 3000}, {12, ADVANCES + 20}}), 12)){
            return "Takes a nearby seed that is far off in advances for the one that was hit";
        }
        if (!is(found({{2, ADVANCES + 3000}}), 2)){
            return "Does not find a nearby seed that is far off in advances";
        }
        if (!is(found({{1, ADVANCES}, {12, ADVANCES}}), 1)){
            return "Does not start with the nearby seeds";
        }

        //  What the calibration makes of those resets.
        auto offset = [&](std::vector<int> rows){
            RngCalibrationHistory history;
            for (int row : rows){
                AdvRngState state{};
                state.seed = seeds[size_t(TARGET + row)];
                history.results.emplace_back(state);
                history.calibrations.emplace_back(RngCalibrations{});
                history.total_results++;
            }
            return get_seed_calibration_frames(agreeing_seeds(history, seeds, TARGET), seeds, TARGET);
        };
        struct Case{
            std::vector<int> rows;
            double expected;
        };
        for (const Case& item : std::vector<Case>{
            {{}, 0},
            {{12}, -12},
            {{12, 1, 13, 14, 12}, -12},     //  The nearby one is chance.
            {{0, 1, -1, 12}, 0},            //  Here the far one is.
            {{1, 12}, -12},                 //  The newest, if there is nothing else to go by.
        }){
            const double result = offset(item.rows);
            if (std::abs(result - item.expected) > 0.01){
                return "Seed offset " + std::to_string(result) + " and not " + std::to_string(item.expected)
                    + " after " + std::to_string(item.rows.size()) + " resets";
            }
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


//  AIPlaysAll: the item that a wild Pokemon holds.
class Test_RngWildItem : public UnitTest{
public:
    Test_RngWildItem()
        : UnitTest("PokemonFRLG::RngLoop - Wild Item")
    {}

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        const std::vector<AdvEncounterSlot> slots(12, AdvEncounterSlot{"clefairy", 8, 12});

        //  Five Clefairy that a player caught at Mt. Moon in mGBA, from seed 16E9: the call that gave the low half
        //  of the PID, the PID, the method, and whether it held its Moon Stone (the rare item).
        struct Known{
            uint32_t call;
            uint32_t pid;
            AdvRngMethod method;
            bool held;
        };
        const Known CAUGHT[] = {
            {1425,  0x1DE88305, AdvRngMethod::Method1, true},
            {8182,  0x638A38BE, AdvRngMethod::Method1, true},
            {12699, 0xC7EC99C8, AdvRngMethod::Method1, true},
            {24151, 0x93C40F4E, AdvRngMethod::Method1, true},
            {20426, 0x05B362AE, AdvRngMethod::Method4, false},
        };
        const WildItems items = wild_items("clefairy");
        if (items.rare != "Moon Stone" || !items.common.empty()){
            return "The items of Clefairy are wrong";
        }
        WildItemDistance learned(150);
        for (const Known& known : CAUGHT){
            uint32_t state = 0x16E9;
            for (uint32_t c = 0; c < known.call; c++){
                state = lcrng_next(state);
            }
            //  As the searcher has it, for a PID that was not thrown away: the nature comes before it.
            AdvRngState hit{};
            hit.method = known.method;
            hit.s2 = (known.pid % 25) << 16;
            hit.s3 = state;
            if (((lcrng_next(state) & 0xFFFF0000) | (state >> 16)) != known.pid){
                return "Not the PID of call " + std::to_string(known.call);
            }
            if ((wild_item_roll(wild_item_start(hit), 92) == WildItemRoll::RARE) != known.held){
                return "Wrong item for call " + std::to_string(known.call);
            }
            learned.add({hit}, items, known.held);
        }
        if (learned.distance() != 92 || learned.certainty() < 0.9){
            return "Learned " + std::to_string(learned.distance()) + " from the five that were caught";
        }

        //  Hunts for that item, on a console where the distance is another one than the page says.
        WildItemWish wish;
        wish.species = "clefairy";
        wish.item = WildItemRoll::RARE;
        size_t hits = 0;
        size_t hunts = 0;
        for (uint32_t distance : {92u, 90u, 97u, 181u, 187u, 240u}){
            WildItemDistance guess(92);
            std::set<uint64_t> tried;
            hunts++;
            for (size_t c = 1; ; c++){
                WildItemTarget target;
                if (!find_wild_item_target(
                    target, 0x16E9, 5000, 25000, AdvRngMethod::Method1, slots, false, wish, guess, tried
                )){
                    return "No target left for distance " + std::to_string(distance);
                }
                const AdvRngWildSearcher searcher(0x16E9, target.advances, slots, AdvRngMethod::Method1);
                const bool held = wild_item_roll(wild_item_start(searcher.state), distance) == WildItemRoll::RARE;
                hits++;
                if (held){
                    break;
                }
                if (c >= 60){
                    return "60 targets without the item for distance " + std::to_string(distance);
                }
                guess.add({searcher.state}, items, held);
                tried.insert(target.advances);
            }
        }
        if (hits > 15 * hunts){
            return std::to_string(hits) + " targets for " + std::to_string(hunts) + " items";
        }

        //  Shiny too, for these IDs.
        wish.shiny = true;
        wish.tid_xor_sid = 12345 ^ 54321;
        WildItemTarget target;
        if (!find_wild_item_target(
            target, 0x16E9, 5000, 1000000, AdvRngMethod::Method1, slots, false, wish, WildItemDistance(92), {}
        )){
            return "No shiny with an item";
        }
        const uint32_t pid = AdvRngWildSearcher(0x16E9, target.advances, slots, AdvRngMethod::Method1).generate_pokemon().pid;
        if (((pid >> 16) ^ (pid & 0xFFFF) ^ 12345 ^ 54321) >= 8){
            return "Not a shiny at advance " + std::to_string(target.advances);
        }

        uint16_t tid = 0;
        uint16_t sid = 0;
        if (!parse_tid_and_sid("12345/54321", tid, sid) || tid != 12345 || sid != 54321 ||
            !parse_tid_and_sid(" 00007 / 65535 ", tid, sid) || tid != 7 || sid != 65535
        ){
            return "The IDs were not read";
        }
        for (const char* wrong : {"", "12345", "12345/", "/12345", "12345/65536", "1/2/3", "12345-54321"}){
            if (parse_tid_and_sid(wrong, tid, sid)){
                return std::string("Taken for two IDs: \"") + wrong + "\"";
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
    database.add<Test_RngEggSonOfOtherSpecies>();
    database.add<Test_RngEggMethodCounts>();
    database.add<Test_RngShinyEggHeld>();
    database.add<Test_RngShinyEggPickup>();
    database.add<Test_RngWiderSearch>();
    database.add<Test_RngShinyEggSeeds>();
    database.add<Test_RngWildPid>();
    database.add<Test_RngWildItem>();
    database.add<Test_RngSamePokemon>();
    database.add<Test_RngLegendaryScenes>();
    database.add<Test_RngSeedListLanguage>();
    database.add<Test_RngOtherRoamer>();
}


}
}
}
