/*  Den RNG Tests
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  AIPlaysAll: the raids are made with the generator of the game as PokemonSwSh_DenRNG.h
 *  describes it, from random seeds, and the search has to find those seeds back.
 *
 */

#include <algorithm>
#include <cmath>
#include <format>
#include <random>
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Pokemon/Pokemon_Xoroshiro128Plus.h"
#include "PokemonSwSh_DenRNG.h"
#include "PokemonSwSh_DenSeedFinder.h"
#include "PokemonSwSh_DenRNG_Tests.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{
namespace{


void run_in_order(const std::function<void(size_t)>& function, size_t count){
    for (size_t c = 0; c < count; c++){
        function(c);
    }
}

//  What was seen of a raid: exact IVs and nature.
DenDay seen(const DenPokemon& pokemon, uint8_t perfect_ivs, DenAbilityDraw ability, DenGenderDraw gender){
    DenDay day;
    day.perfect_ivs = perfect_ivs;
    for (size_t c = 0; c < 6; c++){
        day.ivs[c] = ObservedShiny::Range{pokemon.ivs[c], pokemon.ivs[c]};
    }
    day.natures = 1u << pokemon.nature;
    day.abilities = {ability};
    day.genders = {gender};
    return day;
}


class Test_DenRNG_Generator : public UnitTest{
public:
    Test_DenRNG_Generator()
        : UnitTest("PokemonSwSh::DenRNG - making a raid")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::mt19937_64 random(1);
        size_t shinies = 0;
        const size_t TRIALS = 1 << 20;
        for (size_t c = 0; c < TRIALS; c++){
            const uint64_t seed = random();
            const uint8_t perfect = (uint8_t)(1 + c % 5);
            const DenPokemon pokemon = generate_den_pokemon(seed, perfect, DenAbilityDraw::THREE, DenGenderDraw::RANDOM);

            //  The same numbers as the generator of the program.
            Pokemon::Xoroshiro128Plus rng(seed, DEN_DAY_STEP);
            if (pokemon.ec != (uint32_t)rng.next()) return std::format("Trial {}: EC", c);
            if (pokemon.trainer != (uint32_t)rng.next()) return std::format("Trial {}: IDs", c);
            if (pokemon.pid != (uint32_t)rng.next()) return std::format("Trial {}: PID", c);
            if (den_shiny_type(seed) != pokemon.shiny) return std::format("Trial {}: shiny", c);
            if (pokemon.shiny != DenShinyType::NONE){
                shinies++;
            }
            const size_t perfect_seen = (size_t)std::count(pokemon.ivs.begin(), pokemon.ivs.end(), 31);
            if (perfect_seen < perfect) return std::format("Trial {}: {} IVs of 31", c, perfect_seen);
            if (pokemon.nature > 24 || pokemon.ability > 2 || pokemon.gender > 252){
                return std::format("Trial {}: nature, ability or gender", c);
            }
            if (den_seed_after(den_seed_after(seed, 1000), -1000) != seed) return "Days back";
            if (den_seed_after(seed, 1) != rng_first_next(seed)) return "A day is one number of the generator";

            //  The raid fits what was seen of it, and a raid with another IV does not.
            DenDay day = seen(pokemon, perfect, DenAbilityDraw::THREE, DenGenderDraw::RANDOM);
            if (!den_day_fits(seed, day)) return std::format("Trial {}: does not fit itself", c);
            const size_t stat = c % 6;
            if (pokemon.ivs[stat] != 31){
                day.ivs[stat].min = day.ivs[stat].max = (uint8_t)((pokemon.ivs[stat] + 1) % 31);
                if (den_day_fits(seed, day)) return std::format("Trial {}: fits another IV", c);
            }
        }
        //  16 shiny values of 65536: on average 256 shinies in 2^20.
        if (shinies < 180 || shinies > 340) return std::format("{} shinies in 2^20 raids", shinies);
        return true;
    }

private:
    static uint64_t rng_first_next(uint64_t seed){
        Pokemon::Xoroshiro128Plus rng(seed, DEN_DAY_STEP);
        return rng.next();
    }
};


class Test_DenRNG_Search : public UnitTest{
public:
    Test_DenRNG_Search()
        : UnitTest("PokemonSwSh::DenRNG - finding the seed of a den")
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        //  The search of a whole den takes minutes. Here the highest 46 bits of the seed of the day
        //  that the search uses are given, so that it finds the other 18 bits in a moment. The rest
        //  of the search is the same.
        const uint64_t KNOWN = ~(uint64_t)0 << 18;
        std::mt19937_64 random(2);
        const size_t TRIALS = 60;
        for (size_t c = 0; c < TRIALS; c++){
            const uint64_t seed = random();
            const size_t days_count = 2 + c % 2;
            const DenAbilityDraw ability = (DenAbilityDraw)(c % 3);
            const DenGenderDraw gender = (DenGenderDraw)(c / 3 % 2);
            std::vector<DenDay> days;
            for (size_t d = 0; d < days_count; d++){
                const uint8_t perfect = (uint8_t)(1 + (c + d) % 3);
                const uint64_t day_seed = den_seed_after(seed, (int64_t)d);
                DenDay day = seen(generate_den_pokemon(day_seed, perfect, ability, gender), perfect, ability, gender);
                if (c % 4 == 0){
                    //  Not sure of the ability and the gender.
                    day.abilities = {DenAbilityDraw::NONE, DenAbilityDraw::TWO, DenAbilityDraw::THREE};
                    day.genders = {DenGenderDraw::NONE, DenGenderDraw::RANDOM};
                }
                if (c % 5 == 1 && d != 0){
                    //  Only the judge for the other days.
                    for (ObservedShiny::Range& range : day.ivs){
                        if (range.min >= 16 && range.min <= 25){
                            range = ObservedShiny::Range{16, 25};
                        }
                    }
                }
                days.emplace_back(std::move(day));
            }
            const DenSearchPlan plan = plan_den_search(days);
            const uint64_t base_seed = den_seed_after(seed, (int64_t)plan.base_day);
            const DenSearchResult result = find_den_seeds(
                days, run_in_order, nullptr, nullptr,
                DenSearchOptions{KNOWN, base_seed & KNOWN}
            );
            if (std::find(result.seeds.begin(), result.seeds.end(), seed) == result.seeds.end()){
                return std::format(
                    "Trial {}: seed {:016x} not found ({} days, day {} used, 2^{:.1f} seeds, {:.1f} bits).",
                    c, seed, days_count, plan.base_day + 1, plan.candidates_log2, plan.total_bits
                );
            }
            if (result.seeds.size() > 1 && plan.total_bits >= 72){
                return std::format("Trial {}: {} seeds with {:.1f} bits.", c, result.seeds.size(), plan.total_bits);
            }
        }

        //  Days that do not belong together: no seed.
        {
            const uint64_t first = random();
            const uint64_t second = random();
            std::vector<DenDay> days{
                seen(generate_den_pokemon(first, 1, DenAbilityDraw::TWO, DenGenderDraw::RANDOM), 1, DenAbilityDraw::TWO, DenGenderDraw::RANDOM),
                seen(generate_den_pokemon(second, 1, DenAbilityDraw::TWO, DenGenderDraw::RANDOM), 1, DenAbilityDraw::TWO, DenGenderDraw::RANDOM),
            };
            const DenSearchResult result = find_den_seeds(
                days, run_in_order, nullptr, nullptr,
                DenSearchOptions{KNOWN, first & KNOWN}
            );
            if (!result.seeds.empty()) return "Days of two dens";
        }

        //  Stop at once.
        {
            const uint64_t seed = random();
            std::vector<DenDay> days{
                seen(generate_den_pokemon(seed, 1, DenAbilityDraw::TWO, DenGenderDraw::RANDOM), 1, DenAbilityDraw::TWO, DenGenderDraw::RANDOM),
            };
            std::atomic<bool> stop(true);
            const DenSearchResult result = find_den_seeds(days, run_in_order, nullptr, &stop);
            if (!result.stopped || result.checked > 0) return "Stop";
        }

        //  What the plan expects.
        {
            DenDay day = seen(generate_den_pokemon(random(), 1, DenAbilityDraw::TWO, DenGenderDraw::RANDOM), 1, DenAbilityDraw::TWO, DenGenderDraw::RANDOM);
            const DenSearchPlan plan = plan_den_search({day});
            logger.log(std::format("1 guaranteed IV: 2^{:.1f} seeds, {:.1f} bits, {:.1f}% covered.", plan.candidates_log2, plan.total_bits, plan.coverage * 100));
            if (plan.candidates_log2 < 30 || plan.candidates_log2 > 36) return "Plan of 1 guaranteed IV";
            if (plan.coverage < 0.98) return "Coverage of 1 guaranteed IV";
            //  5 IVs of 5 bits, which of the 6 stats has the 31, and 1 nature of 25: 32.2 bits.
            if (std::abs(plan.total_bits - 32.2) > 0.1) return "Bits of 1 guaranteed IV";
            //  Not sure of the ability and the gender: the nature says less.
            day.abilities = {DenAbilityDraw::NONE, DenAbilityDraw::TWO, DenAbilityDraw::THREE};
            day.genders = {DenGenderDraw::NONE, DenGenderDraw::RANDOM};
            const double not_sure = plan_den_search({day}).total_bits;
            if (not_sure > plan.total_bits - 2 || not_sure < plan.total_bits - 3) return "Bits when not sure";
            day.natures = (1u << 25) - 1;
            for (ObservedShiny::Range& range : day.ivs){
                range = ObservedShiny::Range{0, 31};
            }
            if (plan_den_search({day}).total_bits > 0.5) return "Nothing seen says nothing";
        }
        return true;
    }
};


class Test_DenRNG_Shinies : public UnitTest{
public:
    Test_DenRNG_Shinies()
        : UnitTest("PokemonSwSh::DenRNG - shiny days and the seed as text")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        const uint64_t seed = 0x0123456789abcdefull;
        const std::vector<DenShinyDay> found = find_den_shinies(
            seed, 200000, 1000, 4, DenAbilityDraw::TWO, DenGenderDraw::RANDOM, true,
            [](const DenShinyDay&){ return true; }
        );
        size_t expected = 0;
        for (uint64_t day = 1; day <= 200000; day++){
            const DenShinyType shiny = den_shiny_type(den_seed_after(seed, (int64_t)day));
            if (shiny == DenShinyType::NONE){
                continue;
            }
            if (expected >= found.size() || found[expected].days != day || found[expected].shiny != shiny){
                return std::format("Shiny day {}", day);
            }
            expected++;
        }
        if (expected != found.size()) return "Too many shiny days";
        if (expected < 20 || expected > 80) return std::format("{} shiny days in 200,000", expected);
        const std::vector<DenShinyDay> squares = find_den_shinies(
            seed, 200000, 2, 4, DenAbilityDraw::TWO, DenGenderDraw::RANDOM, true,
            [](const DenShinyDay& day){ return day.shiny == DenShinyType::SQUARE; }
        );
        for (const DenShinyDay& day : squares){
            if (day.shiny != DenShinyType::SQUARE) return "Square filter";
        }
        if (squares.size() > 2) return "Max results";

        //  Without a shiny: every day, and with 4 guaranteed IVs six IVs of 31 in 1 day of 1,024.
        const std::vector<DenShinyDay> all_days = find_den_shinies(
            seed, 50, 1000, 4, DenAbilityDraw::TWO, DenGenderDraw::RANDOM, false,
            [](const DenShinyDay&){ return true; }
        );
        if (all_days.size() != 50 || all_days[0].days != 1 || all_days[49].days != 50) return "Days without a shiny";
        const std::vector<DenShinyDay> six = find_den_shinies(
            seed, 200000, 1000, 4, DenAbilityDraw::TWO, DenGenderDraw::RANDOM, false,
            [](const DenShinyDay& day){
                for (uint8_t iv : day.pokemon.ivs){
                    if (iv != 31){
                        return false;
                    }
                }
                return true;
            }
        );
        //  About 195 expected.
        if (six.size() < 140 || six.size() > 250) return std::format("{} days with six IVs of 31 in 200,000", six.size());

        if (parse_den_seed("0x0123456789ABCDEF") != 0x0123456789abcdefull) return "Seed with 0x";
        if (parse_den_seed(" 0123 4567 89ab cdef ") != 0x0123456789abcdefull) return "Seed with spaces";
        if (parse_den_seed("ff") != 0xffull) return "Short seed";
        for (const char* text : {"", "0x", "0x10000000000000000", "12g4", "-1"}){
            if (parse_den_seed(text).has_value()) return std::format("Not a seed: {}", text);
        }
        if (den_seed_to_string(0xabcull) != "0x0000000000000abc") return "Seed to text";
        return true;
    }
};


}

void add_tests_DenRNG(UnitTestDatabase& database){
    database.add<Test_DenRNG_Generator>();
    database.add<Test_DenRNG_Search>();
    database.add<Test_DenRNG_Shinies>();
}


}
}
}
