/*  AIPlaysAll Legends: Arceus: tests of Seed from Two Pokemon
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The Pokemon here are made by a second version of the game's arithmetic,
 *  written apart from AIPlaysAll_LASeedCrack.cpp, and the group seeds are
 *  checked against the spawns of Spawn Search (AIPlaysAll_LASpawns.cpp).
 *
 */

#include <algorithm>
#include <atomic>
#include <cmath>
#include <QElapsedTimer>
#include <QFile>
#include <QString>
#include <QTemporaryDir>
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "AIPlaysAll_LASpawns.h"
#include "AIPlaysAll_LASeedCrack.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace LegendsArceus{

namespace{


class Failures{
public:
    void check(bool ok, const std::string& what){
        if (!ok){
            m_text += what + "\n";
        }
    }
    UnitTestResult result() const{
        if (m_text.empty()){
            return true;
        }
        return m_text;
    }

private:
    std::string m_text;
};

std::string hex64(uint64_t value){
    return "0x" + QString("%1").arg((qulonglong)value, 16, 16, QChar('0')).toUpper().toStdString();
}


//  ---------------------------------------------------------------------
//  The game's arithmetic, a second time
//  ---------------------------------------------------------------------

constexpr uint64_t TEST_S1 = 0x82A2B175229D6A5B;

struct Xoro{
    uint64_t s0;
    uint64_t s1 = TEST_S1;

    static uint64_t rotl(uint64_t x, int k){
        return (x << k) | (x >> (64 - k));
    }
    uint64_t next(){
        const uint64_t ret = s0 + s1;
        s1 ^= s0;
        s0 = rotl(s0, 24) ^ s1 ^ (s1 << 16);
        s1 = rotl(s1, 37);
        return ret;
    }
    //  Masked to the next power of two, again while too large.
    uint64_t below(uint64_t bound){
        uint64_t mask = 1;
        while (mask < bound){
            mask <<= 1;
        }
        mask--;
        while (true){
            const uint64_t ret = next() & mask;
            if (ret < bound){
                return ret;
            }
        }
    }
};

//  A small random number source of the test's own (SplitMix64).
struct Dice{
    uint64_t state;
    uint64_t next(){
        uint64_t z = (state += 0x9E3779B97F4A7C15);
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EB;
        return z ^ (z >> 31);
    }
};

struct MadePokemon{
    bool shiny = false;
    int ivs[6] = {};
    int ability = 0;
    SeenGender gender = SeenGender::NONE;
    int nature = 0;
    int height = 0;
    int weight = 0;
};

MadePokemon make_pokemon(uint64_t fixed_seed, uint8_t rolls, uint8_t gender_ratio){
    MadePokemon ret;
    Xoro rng{fixed_seed};
    (void)rng.next();                                   //  EC
    const uint32_t id = (uint32_t)rng.next();
    for (uint8_t c = 0; c < rolls; c++){
        const uint32_t pid = (uint32_t)rng.next();
        if (((pid >> 16) ^ (pid & 0xffff) ^ (id >> 16) ^ (id & 0xffff)) < 16){
            ret.shiny = true;
            break;
        }
    }
    for (int& iv : ret.ivs){
        iv = (int)rng.below(32);
    }
    ret.ability = (int)rng.below(2);
    switch (gender_ratio){
    case 0:     ret.gender = SeenGender::MALE; break;
    case 254:   ret.gender = SeenGender::FEMALE; break;
    case 255:   ret.gender = SeenGender::NONE; break;
    default:    ret.gender = rng.below(253) + 1 < gender_ratio ? SeenGender::FEMALE : SeenGender::MALE;
    }
    ret.nature = (int)rng.below(25);
    ret.height = (int)(rng.below(0x81) + rng.below(0x80));
    ret.weight = (int)(rng.below(0x81) + rng.below(0x80));
    return ret;
}

uint64_t second_number(uint64_t generator_seed){
    Xoro rng{generator_seed};
    (void)rng.next();
    return rng.next();
}

//  What the summary shows, rounded to the nearest.
double height_cm(const SpeciesSize& species, int scalar){
    return species.height_cm * (0.8 + 0.4 * scalar / 255.0);
}
double weight_hg(const SpeciesSize& species, int height, int weight){
    return species.weight_hg * (0.8 + 0.4 * height / 255.0) * (0.8 + 0.4 * weight / 255.0);
}
std::string shown_height(double cm, bool imperial){
    if (!imperial){
        return QString::number(std::round(cm) / 100.0, 'f', 2).toStdString();
    }
    const int inches = (int)std::lround(cm / 2.54);
    return std::to_string(inches / 12) + "'" + std::to_string(inches % 12) + "\"";
}
std::string shown_weight(double hg, bool imperial){
    return QString::number(imperial ? hg / 4.5359237 : hg / 10.0, 'f', 1).toStdString();
}
SizeMeasurement measure(const SpeciesSize& species, int height, int weight, bool imperial){
    SizeMeasurement ret;
    ret.species = &species;
    (void)shown_height_cm(shown_height(height_cm(species, height), imperial), imperial, ret.min_height_cm, ret.max_height_cm);
    (void)shown_weight_hg(shown_weight(weight_hg(species, height, weight), imperial), imperial, ret.min_weight_hg, ret.max_weight_hg);
    return ret;
}

SeenPokemon seen_of(const MadePokemon& made, uint8_t rolls, uint8_t gender_ratio){
    SeenPokemon seen;
    seen.rolls = rolls;
    std::copy(std::begin(made.ivs), std::end(made.ivs), std::begin(seen.ivs));
    seen.ability = made.ability;
    seen.gender = made.gender;
    seen.gender_ratio = gender_ratio;
    seen.nature = made.nature;
    seen.sizes.assign(65536, 0);
    seen.sizes[(size_t)(made.height * 256 + made.weight)] = 1;
    return seen;
}

//  A fixed seed whose Pokemon is not shiny.
uint64_t plain_fixed_seed(Dice& dice, uint8_t rolls, uint8_t gender_ratio){
    while (true){
        const uint64_t seed = dice.next();
        if (!make_pokemon(seed, rolls, gender_ratio).shiny){
            return seed;
        }
    }
}


//  ---------------------------------------------------------------------
//  The tests
//  ---------------------------------------------------------------------

class Test_SizesAndSpecies : public UnitTest{
public:
    Test_SizesAndSpecies()
        : UnitTest("AIPlaysAll::LegendsArceus - Seed from two Pokemon - sizes and species")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Failures f;

        //  The species.
        const SpeciesSize* growlithe = find_species("Growlithe (Hisuian)");
        f.check(growlithe != nullptr, "Growlithe (Hisuian)");
        f.check(find_species("hisuian growlithe") == growlithe, "hisuian growlithe");
        f.check(find_species("growlithe-hisui") == growlithe, "growlithe-hisui");
        f.check(find_species("  GROWLITHE HISUI ") == growlithe, "upper case and spaces");
        const SpeciesSize* bidoof = find_species("Bidoof");
        f.check(bidoof != nullptr && bidoof->height_cm == 50 && bidoof->weight_hg == 200 && bidoof->gender_ratio == 127, "Bidoof");
        f.check(find_species("Missingno") == nullptr, "an unknown species");
        f.check(find_species("") == nullptr && find_species("(  )") == nullptr, "no species");
        f.check(find_species("Bibarel") != nullptr && find_species("Arceus") != nullptr, "Bibarel and Arceus");

        //  The shown sizes.
        double low = 0, high = 0;
        f.check(shown_height_cm("0.46", false, low, high), "0.46 m");
        f.check(std::abs(low - 45.48) < 1e-9 && std::abs(high - 46.52) < 1e-9, "0.46 m is 45.48 to 46.52 cm");
        f.check(shown_height_cm("0.46", false, low, high, false) && std::abs(low - 45) < 1e-9 && std::abs(high - 47) < 1e-9, "0.46 m, not sure of the rounding");
        f.check(shown_height_cm("1'6\"", true, low, high), "1'6\"");
        f.check(std::abs(low - 17.48 * 2.54) < 1e-9 && std::abs(high - 18.52 * 2.54) < 1e-9, "1'6\" in cm");
        f.check(shown_height_cm("1\xE2\x80\x99" "6\xE2\x80\x9D", true, low, high) && std::abs(high - 18.52 * 2.54) < 1e-9, "1'6\" with curly quotes");
        f.check(shown_height_cm("0'9\"", true, low, high) && std::abs(low - 8.48 * 2.54) < 1e-9, "0'9\"");
        for (const char* junk : {"", "abc", "-0.4", "0", "1'12\"", "1'", "1'6\" 2", "1.5.2"}){
            f.check(!shown_height_cm(junk, true, low, high) || !shown_height_cm(junk, false, low, high), std::string("junk height: ") + junk);
        }
        f.check(!shown_height_cm("abc", false, low, high) && !shown_height_cm("", false, low, high), "junk metric height");
        f.check(!shown_height_cm("1'12\"", true, low, high) && !shown_height_cm("1.5", true, low, high), "junk imperial height");
        f.check(shown_weight_hg("35.0", false, low, high), "35.0 kg");
        f.check(std::abs(low - 349.48) < 1e-9 && std::abs(high - 350.52) < 1e-9, "35.0 kg is 349.48 to 350.52 hg");
        f.check(shown_weight_hg("47.5", true, low, high), "47.5 lbs");
        f.check(std::abs(low - 47.448 * 4.5359237) < 1e-9 && std::abs(high - 47.552 * 4.5359237) < 1e-9, "47.5 lbs in hg");
        f.check(!shown_weight_hg("x", true, low, high) && !shown_weight_hg("", false, low, high) && !shown_weight_hg("-3", false, low, high), "junk weight");

        //  As people type it: a decimal comma, a unit, a comma between thousands.
        f.check(clean_shown_number(" 0,46 m ") == "0.46", "0,46 m");
        f.check(clean_shown_number("35.0 lbs.") == "35.0", "35.0 lbs.");
        f.check(clean_shown_number("35,0kg") == "35.0", "35,0kg");
        f.check(clean_shown_number("1,460.0 lbs.") == "1460.0", "1,460.0 lbs.");
        f.check(clean_shown_number("1'6\"") == "1'6\"", "1'6\" stays");
        f.check(clean_shown_number("abc").empty(), "abc");
        f.check(shown_weight_hg(clean_shown_number("35,0 kg"), false, low, high) && std::abs(low - 349.48) < 1e-9, "35,0 kg is 35.0 kg");

        //  Sizes: the true one always fits, and evolving leaves fewer.
        const SpeciesSize* bibarel = find_species("Bibarel");
        if (bidoof != nullptr && bibarel != nullptr){
            Dice dice{7};
            size_t before = 0;
            size_t after = 0;
            for (int c = 0; c < 12; c++){
                const int height = (int)(dice.next() % 256);
                const int weight = (int)(dice.next() % 256);
                const bool imperial = c % 2 == 1;
                const size_t at = (size_t)(height * 256 + weight);
                const std::vector<uint8_t> one = possible_sizes({measure(*bidoof, height, weight, imperial)});
                const std::vector<uint8_t> two = possible_sizes({
                    measure(*bidoof, height, weight, imperial),
                    measure(*bibarel, height, weight, imperial),
                });
                f.check(one.size() == 65536 && one[at] == 1, "size " + std::to_string(height) + "/" + std::to_string(weight) + " fits its Bidoof");
                f.check(two.size() == 65536 && two[at] == 1, "size " + std::to_string(height) + "/" + std::to_string(weight) + " fits Bidoof and Bibarel");
                const size_t count_one = count_sizes(one);
                const size_t count_two = count_sizes(two);
                f.check(count_two <= count_one, "evolving does not add sizes");
                before += count_one;
                after += count_two;
            }
            f.check(after < before, "evolving leaves fewer sizes: " + std::to_string(before) + " -> " + std::to_string(after));
            f.check(count_sizes(possible_sizes({})) == 65536, "no measurement: any size");
        }

        //  The IVs as typed in.
        int ivs[6] = {};
        f.check(parse_exact_ivs("31 20 3 15 0 27", ivs) && ivs[0] == 31 && ivs[4] == 0 && ivs[5] == 27, "IVs");
        f.check(parse_exact_ivs("31/20/3/15/0/27", ivs) && parse_exact_ivs("31, 20, 3, 15, 0, 27", ivs), "IVs with slashes and commas");
        f.check(!parse_exact_ivs("31 20 3 15 0", ivs) && !parse_exact_ivs("31 20 3 15 0 32", ivs), "five IVs, or one too high");
        f.check(!parse_exact_ivs("31 20 3 15 0 -1", ivs) && !parse_exact_ivs("31 20 x 15 0 1", ivs), "an IV not known");
        return f.result();
    }
};


class Test_PokemonFromFixedSeed : public UnitTest{
public:
    Test_PokemonFromFixedSeed()
        : UnitTest("AIPlaysAll::LegendsArceus - Seed from two Pokemon - a Pokemon from its fixed seed")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Failures f;
        Dice dice{11};
        const uint8_t RATIOS[] = {127, 31, 63, 191, 0, 254, 255};
        for (int c = 0; c < 70; c++){
            const uint8_t ratio = RATIOS[c % 7];
            const uint8_t rolls = (uint8_t)(1 + c % 7);
            const uint64_t seed = plain_fixed_seed(dice, rolls, ratio);
            const MadePokemon made = make_pokemon(seed, rolls, ratio);
            const SeenPokemon seen = seen_of(made, rolls, ratio);
            const std::string name = hex64(seed);
            const char* misfit = fixed_seed_misfit(seed, seen);
            f.check(misfit == nullptr, name + " makes its Pokemon: " + (misfit == nullptr ? "" : misfit));

            SeenPokemon other = seen;
            other.nature = (seen.nature + 1) % 25;
            f.check(fixed_seed_misfit(seed, other) != nullptr, name + ": another nature");
            other = seen;
            other.ivs[c % 6] ^= 1;
            f.check(fixed_seed_misfit(seed, other) != nullptr, name + ": another IV");
            other = seen;
            other.ability ^= 1;
            f.check(fixed_seed_misfit(seed, other) != nullptr, name + ": the other ability");
            if (ratio != 0 && ratio != 254 && ratio != 255){
                other = seen;
                other.gender = seen.gender == SeenGender::MALE ? SeenGender::FEMALE : SeenGender::MALE;
                f.check(fixed_seed_misfit(seed, other) != nullptr, name + ": the other gender");
            }
            other = seen;
            other.sizes.assign(65536, 1);
            other.sizes[(size_t)(made.height * 256 + made.weight)] = 0;
            f.check(fixed_seed_misfit(seed, other) != nullptr, name + ": another size");
            other.sizes.clear();
            f.check(fixed_seed_misfit(seed, other) == nullptr, name + ": no sizes, any size");
        }

        //  One that would be shiny does not fit.
        size_t shinies = 0;
        for (uint64_t c = 0; c < 2000000 && shinies < 3; c++){
            const uint64_t seed = dice.next();
            const MadePokemon made = make_pokemon(seed, 7, 127);
            if (!made.shiny){
                continue;
            }
            shinies++;
            const SeenPokemon seen = seen_of(made, 7, 127);
            const char* misfit = fixed_seed_misfit(seed, seen);
            f.check(misfit != nullptr, hex64(seed) + ": a shiny is no seed of this");
        }
        f.check(shinies == 3, "shiny seeds to try");
        return f.result();
    }
};


class Test_BackToGeneratorSeed : public UnitTest{
public:
    Test_BackToGeneratorSeed()
        : UnitTest("AIPlaysAll::LegendsArceus - Seed from two Pokemon - back to the generator seed")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Failures f;
        Dice dice{23};
        //  Slow (about a second each), so few.
        for (int c = 0; c < 3; c++){
            const uint64_t generator = dice.next();
            const uint64_t fixed = fixed_seed_of(generator);
            f.check(fixed == second_number(generator), "the fixed seed is the second number of " + hex64(generator));
            const std::vector<uint64_t> back = generator_seeds_of(fixed);
            f.check(std::find(back.begin(), back.end(), generator) != back.end(), hex64(generator) + " is found back");
            for (uint64_t seed : back){
                f.check(fixed_seed_of(seed) == fixed, hex64(seed) + " gives " + hex64(fixed));
            }
        }
        return f.result();
    }
};


class Test_GroupSeed : public UnitTest{
public:
    Test_GroupSeed()
        : UnitTest("AIPlaysAll::LegendsArceus - Seed from two Pokemon - the group seed")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Failures f;
        Dice dice{31};
        SpawnRules rules;
        rules.table = {SpawnSlot{100, false}};
        rules.max_rolls = 1;
        rules.at_once = 1;

        for (SpotSize spot : {SpotSize::ONE_AT_A_TIME, SpotSize::MORE_AT_A_TIME}){
            const bool one = spot == SpotSize::ONE_AT_A_TIME;
            const std::string kind = one ? "one at a time" : "more at a time";
            const uint64_t group_seed = dice.next();
            uint64_t first = 0, second = 0;
            generator_seeds_of_group(group_seed, spot, first, second);
            const uint64_t first_fixed = fixed_seed_of(first);
            const uint64_t second_fixed = fixed_seed_of(second);

            //  The same as the spawns that Spawn Search shows.
            if (one){
                const SpawnBatch a = spawn_batch(group_seed, 1, rules);
                const SpawnBatch b = spawn_batch(a.next_group_seed, 1, rules);
                f.check(a.pokemon.size() == 1 && a.pokemon[0].seed == first_fixed, kind + ": Pokemon 1 is the first spawn");
                f.check(b.pokemon.size() == 1 && b.pokemon[0].seed == second_fixed, kind + ": Pokemon 2 is the next spawn");
            }else{
                const SpawnBatch a = spawn_batch(group_seed, 2, rules);
                f.check(a.pokemon.size() == 2 && a.pokemon[0].seed == first_fixed, kind + ": Pokemon 1 is the first of two");
                f.check(a.pokemon.size() == 2 && a.pokemon[1].seed == second_fixed, kind + ": Pokemon 2 is the second of two");
            }

            //  Found among others that don't fit.
            const std::vector<uint64_t> firsts = {dice.next(), first_fixed, dice.next()};
            const std::vector<uint64_t> seconds = {dice.next(), dice.next(), second_fixed, dice.next()};
            SearchControl control;
            std::atomic<size_t> calls(0);
            control.progress = [&](double){ calls++; };
            const GroupSeedSearch found = find_group_seed(firsts, seconds, spot, control);
            f.check(found.complete, kind + ": complete");
            f.check(found.first_fixed_seeds == 3 && found.second_fixed_seeds == 4, kind + ": the counts");
            f.check(
                std::find(found.group_seeds.begin(), found.group_seeds.end(), group_seed) != found.group_seeds.end(),
                kind + ": group seed " + hex64(group_seed) + " found (" + std::to_string(found.group_seeds.size()) + " found)"
            );
            f.check(found.group_seeds.size() == 1, kind + ": only that one");
            f.check(calls.load() == 3, kind + ": progress after each one");

            //  With the other kind of spot it is not there.
            const GroupSeedSearch wrong = find_group_seed(
                {first_fixed}, {second_fixed},
                one ? SpotSize::MORE_AT_A_TIME : SpotSize::ONE_AT_A_TIME, SearchControl()
            );
            f.check(
                std::find(wrong.group_seeds.begin(), wrong.group_seeds.end(), group_seed) == wrong.group_seeds.end(),
                kind + ": not found as the other kind"
            );
        }
        return f.result();
    }
};


class Test_StopAndSavedSeed : public UnitTest{
public:
    Test_StopAndSavedSeed()
        : UnitTest("AIPlaysAll::LegendsArceus - Seed from two Pokemon - stop and the saved seed")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Failures f;

        //  Stop ends both steps at once.
        std::atomic<bool> stop(true);
        SearchControl control;
        control.stop = &stop;
        QElapsedTimer timer;
        timer.start();
        Dice dice{41};
        std::vector<uint64_t> many;
        for (int c = 0; c < 200; c++){
            many.push_back(dice.next());
        }
        const GroupSeedSearch group = find_group_seed(many, many, SpotSize::ONE_AT_A_TIME, control);
        f.check(!group.complete && group.group_seeds.empty(), "stop ends the group seed search");
        SeenPokemon seen;
        seen.gender = SeenGender::MALE;
        seen.gender_ratio = 127;
        bool complete = true;
        (void)find_fixed_seeds(seen, control, &complete);
        f.check(!complete, "stop ends the fixed seed search");
        f.check(timer.elapsed() < 20000, "stopped soon: " + std::to_string(timer.elapsed()) + " ms");

        //  The last group seed, written and read back.
        QTemporaryDir folder;
        const std::string path = folder.path().toStdString() + "/GroupSeed.txt";
        uint64_t back = 0;
        std::string error;
        f.check(!load_last_group_seed(path, back, error) && !error.empty(), "none saved yet");
        for (uint64_t seed : {(uint64_t)0, (uint64_t)0xDBE5ED1E1BD5D8FF, ~(uint64_t)0}){
            f.check(save_last_group_seed(path, seed, error), "saved: " + error);
            f.check(load_last_group_seed(path, back, error) && back == seed, "read back " + hex64(seed));
        }
        QFile file(QString::fromStdString(path));
        f.check(file.open(QIODevice::WriteOnly) && file.write("not a seed") > 0, "a broken file written");
        file.close();
        f.check(!load_last_group_seed(path, back, error), "a broken file is refused");
        f.check(!last_group_seed_file().empty(), "a place for it");
        return f.result();
    }
};


class Test_FirstStep : public UnitTest{
public:
    Test_FirstStep()
        : UnitTest("AIPlaysAll::LegendsArceus - Seed from two Pokemon - the first step in full")
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        Failures f;
        const SpeciesSize* bidoof = find_species("Bidoof");
        const SpeciesSize* bibarel = find_species("Bibarel");
        if (bidoof == nullptr || bibarel == nullptr){
            return std::string("Bidoof and Bibarel are needed");
        }
        Dice dice{53};
        const uint8_t rolls = 4;
        const uint64_t seed = plain_fixed_seed(dice, rolls, bidoof->gender_ratio);
        const MadePokemon made = make_pokemon(seed, rolls, bidoof->gender_ratio);
        SeenPokemon seen = seen_of(made, rolls, bidoof->gender_ratio);
        seen.sizes = possible_sizes({
            measure(*bidoof, made.height, made.weight, false),
            measure(*bibarel, made.height, made.weight, false),
        });
        QElapsedTimer timer;
        timer.start();
        bool complete = false;
        std::atomic<size_t> calls(0);
        SearchControl control;
        control.progress = [&](double){ calls++; };
        const std::vector<uint64_t> found = find_fixed_seeds(seen, control, &complete);
        logger.log(
            "Seed from two Pokemon: " + std::to_string(found.size()) + " fixed seeds in " +
            std::to_string(timer.elapsed()) + " ms, " + std::to_string(count_sizes(seen.sizes)) + " sizes"
        );
        f.check(complete, "complete");
        f.check(calls.load() > 0, "progress");
        f.check(std::find(found.begin(), found.end(), seed) != found.end(), hex64(seed) + " is found among " + std::to_string(found.size()));
        for (uint64_t other : found){
            if (fixed_seed_misfit(other, seen) != nullptr){
                f.check(false, hex64(other) + " does not make it");
                break;
            }
        }
        f.check(std::is_sorted(found.begin(), found.end()), "sorted");
        return f.result();
    }
};


}


void add_tests_LASeedCrack(UnitTestDatabase& database){
    database.add<Test_SizesAndSpecies>();
    database.add<Test_PokemonFromFixedSeed>();
    database.add<Test_BackToGeneratorSeed>();
    database.add<Test_GroupSeed>();
    database.add<Test_StopAndSavedSeed>();
    database.add<Test_FirstStep>();
}



}
}
}
