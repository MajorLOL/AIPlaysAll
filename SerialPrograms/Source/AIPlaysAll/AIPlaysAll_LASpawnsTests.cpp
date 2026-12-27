/*  AIPlaysAll Legends: Arceus: tests of the spawns, the memory and their programs
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The numbers to compare with come from a second version of the arithmetic,
 *  written apart from this one from the same facts, and from the example in
 *  PermuteMMO's documentation. The memory of the Switch is a made-up one.
 *
 */

#include <algorithm>
#include <cstring>
#include <map>
#include <QJsonDocument>
#include <QJsonObject>
#include <QString>
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/Exceptions/OperationFailedException.h"
#include "AIPlaysAll_SysBot.h"
#include "AIPlaysAll_LAMemory.h"
#include "AIPlaysAll_LASpawnSearch.h"
#include "AIPlaysAll_LASpawns.h"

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
    return "0x" + SysBot::hex(value, 16);
}

void put(std::vector<uint8_t>& data, size_t at, uint64_t value, size_t bytes){
    for (size_t c = 0; c < bytes; c++){
        data[at + c] = (uint8_t)(value >> (8 * c));
    }
}
void put_float(std::vector<uint8_t>& data, size_t at, float value){
    uint32_t bits;
    std::memcpy(&bits, &value, sizeof(bits));
    put(data, at, bits, 4);
}

SpawnRules outbreak_rules(uint8_t rolls, size_t total){
    SpawnRules rules;
    rules_of(SpotKind::OUTBREAK, "", total, rules);
    rules.max_rolls = rolls;
    return rules;
}
SpawnRules single_rules(uint8_t rolls, int ivs, bool genders){
    SpawnRules rules;
    rules_of(SpotKind::SINGLE, "", 0, rules);
    rules.max_rolls = rolls;
    rules.guaranteed_ivs = ivs;
    rules.gender_roll = genders;
    return rules;
}



//  ---------------------------------------------------------------------
//  One Pokemon
//  ---------------------------------------------------------------------

class Test_Spawned : public UnitTest{
public:
    Test_Spawned()
        : UnitTest("AIPlaysAll::LegendsArceus - a Pokemon from its seed")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Failures failures;
        struct Case{
            uint64_t seed;
            uint8_t max_rolls;
            int guaranteed_ivs;
            bool genders;
            bool alpha;
            uint32_t ec;
            uint32_t pid;
            int ivs[6];
            int nature;
            uint8_t height;
            uint8_t weight;
            bool shiny;
            uint8_t rolls;
        };
        const Case CASES[] = {
            {0x0123456789ABCDEF, 1, 0, true, false, 0xAC49384A, 0x3DC96B82, {7, 17, 29, 30, 15, 11}, 7, 146, 100, false, 1},
            {0xFEDCBA9876543210, 32, 3, true, true, 0x98F19C6B, 0xF5088AA6, {31, 31, 18, 27, 31, 12}, 8, 255, 255, false, 32},
            {0x1111222233334444, 0, 3, false, false, 0x55D0AE9F, 0x477DCC4F, {31, 31, 29, 11, 13, 31}, 22, 57, 203, false, 1},
            {1, 26, 0, true, false, 0x229D6A5C, 0x4BC28745, {15, 19, 28, 20, 23, 17}, 1, 195, 189, false, 26},
            //  The shiny alpha Garchomp of PermuteMMO's example.
            {0xC50932B428A734FD, 32, 4, true, true, 1262788440, 1292311672, {31, 31, 31, 6, 31, 31}, 24, 255, 255, true, 8},
        };
        for (const Case& item : CASES){
            const SpawnedPokemon made = make_spawned(
                item.seed, item.max_rolls, item.guaranteed_ivs, item.genders, item.alpha
            );
            const std::string name = "seed " + hex64(item.seed) + ": ";
            failures.check(made.ec == item.ec, name + "EC " + SysBot::hex(made.ec, 8));
            failures.check(made.pid == item.pid, name + "PID " + SysBot::hex(made.pid, 8));
            failures.check(std::equal(std::begin(made.ivs), std::end(made.ivs), std::begin(item.ivs)), name + "IVs");
            failures.check(made.nature == item.nature, name + "nature " + std::to_string(made.nature));
            failures.check(
                made.height == item.height && made.weight == item.weight,
                name + "size " + std::to_string(made.height) + ", " + std::to_string(made.weight)
            );
            failures.check(made.shiny == item.shiny && made.rolls == item.rolls, name + "rolls " + std::to_string(made.rolls));

            //  The Seed Finder uses the same generator.
            const Stats stats = generate(item.seed, made.rolls, item.guaranteed_ivs);
            failures.check(
                stats.ec == made.ec && stats.pid == made.pid &&
                std::equal(std::begin(stats.ivs), std::end(stats.ivs), std::begin(made.ivs)),
                name + "the Seed Finder makes another one"
            );
        }

        //  One that is shiny with rolls can't be with 0.
        failures.check(!make_spawned(0xC50932B428A734FD, 0, 4, true, true).shiny, "0 rolls is never shiny");

        //  Many: the sizes are 0 to 255 with most in the middle, about 1 in
        //  (128 * 129) for each end.
        size_t middle = 0;
        double sum = 0;
        for (uint64_t seed = 1; seed <= 20000; seed++){
            const SpawnedPokemon made = make_spawned(seed * 0x9E3779B97F4A7C15, 1, 0, true, false);
            sum += made.height;
            if (64 <= made.height && made.height < 192){
                middle++;
            }
            failures.check(0 <= made.nature && made.nature < 25, "nature from 0 to 24");
        }
        failures.check(sum / 20000 > 126 && sum / 20000 < 129, "average size " + std::to_string(sum / 20000));
        failures.check(middle > 14600 && middle < 15400, "sizes in the middle " + std::to_string(middle));

        failures.check(std::string(size_class(0)) == "XXXS" && std::string(size_class(1)) == "XXS", "smallest");
        failures.check(std::string(size_class(24)) == "XXS" && std::string(size_class(25)) == "XS", "small");
        failures.check(std::string(size_class(128)) == "M", "middle");
        failures.check(std::string(size_class(254)) == "XXL" && std::string(size_class(255)) == "XXXL", "largest");
        failures.check(std::string(nature_name(3)) == "Adamant" && std::string(nature_name(24)) == "Quirky", "natures");
        failures.check(std::string(nature_name(-1)) == "?" && std::string(nature_name(25)) == "?", "no nature");
        return failures.result();
    }
};



//  ---------------------------------------------------------------------
//  What appears, and the search
//  ---------------------------------------------------------------------

class Test_Spawns : public UnitTest{
public:
    Test_Spawns()
        : UnitTest("AIPlaysAll::LegendsArceus - what comes next at a spot")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Failures failures;

        //  The example of PermuteMMO: 4 at first, then 2, 1 and 3 leave.
        {
            SpawnRules rules = outbreak_rules(32, 0);
            rules.guaranteed_ivs = 3;       //  a second wave
            uint64_t seed = 12880307074085126207ull;
            seed = spawn_batch(seed, 4, rules).next_group_seed;
            for (size_t remove : {2, 1, 3}){
                seed = spawn_batch(seed, remove, rules).next_group_seed;
            }
            const SpawnBatch batch = spawn_batch(seed, 2, rules);
            failures.check(batch.pokemon[1].seed == 0xC50932B428A734FD, "Garchomp " + hex64(batch.pokemon[1].seed));
            failures.check(batch.pokemon[1].alpha && batch.pokemon[1].shiny, "shiny alpha Garchomp");
        }

        //  A table with four kinds.
        {
            SpawnRules rules;
            failures.check(rules_of(SpotKind::MASSIVE_OUTBREAK, "", 10, rules), "usual table");
            rules.max_rolls = 13;
            const SpawnBatch batch = spawn_batch(314, 4, rules);
            const size_t KINDS[] = {0, 2, 0, 1};
            const uint64_t SEEDS[] = {0x7522D72B944CA37F, 0x4B56C55B84BAB623, 0x305AC467EC69E5B8, 0x6973727BC1AEEBCA};
            for (size_t c = 0; c < 4; c++){
                failures.check(
                    batch.pokemon[c].slot == KINDS[c] && batch.pokemon[c].seed == SEEDS[c],
                    "kind " + std::to_string(batch.pokemon[c].slot) + ", seed " + hex64(batch.pokemon[c].seed)
                );
                failures.check(batch.pokemon[c].alpha == (c == 3), "alpha " + std::to_string(c));
            }
            failures.check(
                std::count(std::begin(batch.pokemon[3].ivs), std::end(batch.pokemon[3].ivs), 31) == 3, "IVs of the alpha"
            );
            failures.check(batch.next_group_seed == 0xE73F6119063EA17D, "next group seed " + hex64(batch.next_group_seed));
        }

        failures.check(guaranteed_ivs_of(outbreak_rules(1, 10), true) == 3, "alpha: 3 IVs of 31");
        failures.check(guaranteed_ivs_of(single_rules(1, 3, true), true) == 4, "alpha of a second wave: 4");
        failures.check(guaranteed_ivs_of(single_rules(1, 3, true), false) == 3, "no alpha: as given");

        //  All paths of an outbreak of 10.
        {
            SpawnFilter filter;
            filter.shiny = true;
            const SpawnSearchResult result = search_spawns(10, outbreak_rules(26, 10), filter, 10, 100, 100000);
            failures.check(result.complete && result.paths == 60, "paths " + std::to_string(result.paths));
            //  The same one is not listed again for every number of others that
            //  leave with it.
            failures.check(result.finds.size() == 2, "finds " + std::to_string(result.finds.size()));
            if (result.finds.size() == 2){
                const SpawnFind& first = result.finds[0];
                failures.check(
                    first.path == std::vector<uint8_t>({4, 1}) && first.index == 1 &&
                    first.pokemon.seed == 0x27A6CD3D2836DC7C && first.pokemon.rolls == 24,
                    "first find: " + find_text(first)
                );
                const SpawnFind& second = result.finds[1];
                failures.check(
                    second.path == std::vector<uint8_t>({2, 1, 1}) && second.index == 1 &&
                    second.pokemon.seed == 0xBD31AC4A530A8DC0 && second.pokemon.rolls == 12,
                    "second find: " + find_text(second)
                );
            }
            const SpawnSearchResult one = search_spawns(10, outbreak_rules(26, 10), filter, 10, 1, 100000);
            failures.check(one.finds.size() == 1 && !one.complete, "limit of the finds");
            const SpawnSearchResult few = search_spawns(10, outbreak_rules(26, 10), filter, 10, 100, 5);
            failures.check(few.paths == 5 && !few.complete, "limit of the paths");
            const SpawnSearchResult steps = search_spawns(10, outbreak_rules(26, 10), filter, 2, 100, 100000);
            //  Of the 16 pairs, 3 + 4, 4 + 3 and 4 + 4 are more than there are.
            failures.check(
                steps.finds.size() == 1 && steps.paths == 1 + 4 + 13, "limit of the steps: " + std::to_string(steps.paths)
            );
            //  Every path uses no more than there are.
            SpawnFilter all;
            for (const SpawnFind& find : search_spawns(10, outbreak_rules(1, 7), all, 10, 100000, 100000).finds){
                size_t sum = 4;
                for (uint8_t step : find.path){
                    sum += step;
                }
                failures.check(sum <= 7, "more than there are: " + path_text(find.path));
            }
            failures.check(
                search_spawns(10, outbreak_rules(1, 3), all, 10, 100, 100).finds.size() == 3, "fewer than fit at a time"
            );
        }

        //  A fixed spot: a legendary with 0 Attack and 0 Speed.
        {
            SpawnFilter filter;
            failures.check(parse_iv_ranges("x 0 x x x 0", filter.ivs), "IV filter");
            const SpawnSearchResult result = search_spawns(0xABCDEF, single_rules(0, 3, false), filter, 5000, 10, 1000000);
            failures.check(result.complete && result.paths == 5001, "steps " + std::to_string(result.paths));
            failures.check(result.finds.size() == 2, "finds " + std::to_string(result.finds.size()));
            if (result.finds.size() == 2){
                failures.check(
                    result.finds[0].path.size() == 1772 && result.finds[0].pokemon.seed == 13019286666565279772ull,
                    "first: " + find_text(result.finds[0])
                );
                failures.check(
                    result.finds[1].path.size() == 4323 && result.finds[1].pokemon.seed == 15052702177101437001ull,
                    "second: " + find_text(result.finds[1])
                );
            }
        }
        //  And the smallest ones.
        {
            SpawnFilter filter;
            filter.max_height = 5;
            const SpawnSearchResult result = search_spawns(0xABCDEF, single_rules(1, 0, true), filter, 1500, 10, 1000000);
            failures.check(
                result.finds.size() == 2 && result.finds[0].path.size() == 876 && result.finds[1].path.size() == 1340 &&
                result.finds[0].pokemon.height == 5,
                "small ones: " + std::to_string(result.finds.size())
            );
            filter.max_height = 255;
            filter.min_height = 255;
            filter.alpha = true;
            failures.check(
                search_spawns(0xABCDEF, single_rules(1, 0, true), filter, 1500, 10, 1000000).finds.empty(), "no alphas there"
            );
        }
        return failures.result();
    }
};



//  ---------------------------------------------------------------------
//  What the user types and reads
//  ---------------------------------------------------------------------

class Test_SpawnTexts : public UnitTest{
public:
    Test_SpawnTexts()
        : UnitTest("AIPlaysAll::LegendsArceus - the texts of the spawn search")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Failures failures;

        std::vector<SpawnSlot> table;
        failures.check(parse_slots(" 100, 1a 10 / 0.5A", table) && table.size() == 4, "weights");
        failures.check(
            table.size() == 4 && table[0].weight == 100 && !table[0].alpha && table[1].alpha && table[3].weight == 0.5f && table[3].alpha,
            "weights are read right"
        );
        for (const char* wrong : {"", "a", "100 x", "0", "-1", "nan", "inf", "1e99"}){
            failures.check(!parse_slots(wrong, table) && table.empty(), std::string("no weights: ") + wrong);
        }

        IvRange ivs[6];
        failures.check(
            parse_iv_ranges("x 0 X 20-31 31 0-5", ivs) && ivs[0].min == 0 && ivs[0].max == 31 && ivs[1].max == 0 &&
            ivs[3].min == 20 && ivs[3].max == 31 && ivs[4].min == 31 && ivs[5].max == 5,
            "IVs"
        );
        for (const char* wrong : {"x x x x x", "x x x x x x x", "32 x x x x x", "5-3 x x x x x", "1-2-3 x x x x x", "- x x x x x", "y x x x x x"}){
            failures.check(!parse_iv_ranges(wrong, ivs) && ivs[1].max == 0, std::string("wrong IVs: ") + wrong);
        }
        failures.check(parse_iv_ranges("", ivs) && ivs[1].max == 31, "no IVs are any IVs");

        uint64_t seed = 0;
        failures.check(parse_seed("12880307074085126207", seed) && seed == 0xB2C00B0A84CB803F, "decimal seed");
        failures.check(parse_seed(" 0xB2C00B0A84CB803F ", seed) && seed == 12880307074085126207ull, "hex seed");
        failures.check(parse_seed("b2c00b0a84cb803f", seed) && seed == 12880307074085126207ull, "hex seed without 0x");
        failures.check(parse_seed("0x10", seed) && seed == 16, "0x10 is 16");
        for (const char* wrong : {"", "0x", "seed", "18446744073709551616", "0x1B2C00B0A84CB803F", "-1", "1.5"}){
            failures.check(!parse_seed(wrong, seed), std::string("wrong seed: ") + wrong);
        }

        failures.check(path_text({}) == "at the start", "no path");
        failures.check(path_text({2, 1, 4}) == "remove 2, 1, 4", "path");
        failures.check(path_text(std::vector<uint8_t>(57, 1)) == "remove 1, 57 times", "long path");

        SpawnRules rules;
        failures.check(rules_of(SpotKind::OUTBREAK, " ", 12, rules) && rules.table.size() == 2 && rules.at_once == 4 && rules.total == 12, "outbreak");
        failures.check(rules_of(SpotKind::MASSIVE_OUTBREAK, "", 9, rules) && rules.table.size() == 4 && rules.total == 9, "massive");
        failures.check(rules_of(SpotKind::SINGLE, "", 12, rules) && rules.table.size() == 1 && rules.at_once == 1 && rules.total == 0, "single");
        failures.check(rules_of(SpotKind::OUTBREAK, "100", 12, rules) && rules.table.size() == 1, "own table");
        failures.check(!rules_of(SpotKind::OUTBREAK, "Garchomp", 12, rules) && rules.table.size() == 1, "wrong table");

        SpawnFind find;
        find.path = {2, 1};
        find.index = 1;
        find.pokemon = make_spawned(0xC50932B428A734FD, 32, 4, true, true);
        failures.check(
            find_text(find) ==
            "remove 2, 1 -> number 1 of the new ones: SHINY, 8 rolls, ALPHA, kind 1, size 255 (XXXL), weight 255, Quirky, "
            "IVs 31 31 31 6 31 31, seed 0xC50932B428A734FD",
            "text: " + find_text(find)
        );
        find.path.clear();
        find.index = 3;
        failures.check(find_text(find).starts_with("at the start -> number 3: SHINY"), "text at the start");
        return failures.result();
    }
};



//  ---------------------------------------------------------------------
//  The blocks of the outbreaks
//  ---------------------------------------------------------------------

constexpr uint64_t NO_HASH = 0xCBF29CE484222645;
constexpr uint64_t FIELDLANDS = 0xE3BBEF047A645A1D;
constexpr uint64_t ICELANDS = 0xE3BBEB047A645351;

std::vector<uint8_t> outbreak_block(){
    std::vector<uint8_t> block(OUTBREAK_BLOCK_SIZE);
    for (size_t area = 0; area < 5; area++){
        put(block, area * 0x50 + 0x18, NO_HASH, 8);
    }
    const size_t at = 0x50;
    put(block, at + 0x00, 215, 2);      //  Sneasel
    put(block, at + 0x04, 1, 2);
    put(block, at + 0x18, ICELANDS, 8);
    put_float(block, at + 0x20, 489.5f);
    put_float(block, at + 0x28, 432.7f);
    put(block, at + 0x38, 0x1122334455667788, 8);
    put(block, at + 0x40, 13, 1);
    return block;
}
std::vector<uint8_t> massive_block(){
    std::vector<uint8_t> block(MASSIVE_OUTBREAK_BLOCK_SIZE);
    for (size_t area = 0; area < 5; area++){
        put(block, area * 0xB80, area == 2 ? FIELDLANDS : NO_HASH, 8);
    }
    const size_t area = 2 * 0xB80;
    block[area + 8] = 1;
    for (size_t c = 0; c < 20; c++){
        put(block, area + 0x10 + c * 0x90 + 0x38, NO_HASH, 8);
    }
    //  The second one, with a second wave.
    const size_t at = area + 0x10 + 0x90;
    put_float(block, at + 0x00, 300);
    put_float(block, at + 0x08, 700.25f);
    block[at + 0x10] = 1;
    put(block, at + 0x14, 443, 2);      //  Gible
    put(block, at + 0x38, 0xD50704A9B3BC059C, 8);
    put(block, at + 0x40, 0x4D93B808270B420B, 8);
    put(block, at + 0x58, 12880307074085126207ull, 8);
    block[at + 0x60] = 9;
    block[at + 0x74] = 7;
    return block;
}

class Test_OutbreakBlocks : public UnitTest{
public:
    Test_OutbreakBlocks()
        : UnitTest("AIPlaysAll::LegendsArceus - outbreaks and the files of PermuteMMO")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Failures failures;
        std::string error;

        std::vector<OutbreakSpawner> spawners;
        failures.check(read_outbreaks(outbreak_block(), spawners, error), "outbreaks: " + error);
        failures.check(read_massive_outbreaks(massive_block(), spawners, error), "massive outbreaks: " + error);
        failures.check(spawners.size() == 2, std::to_string(spawners.size()) + " outbreaks");
        if (spawners.size() == 2){
            const OutbreakSpawner& one = spawners[0];
            failures.check(
                !one.massive && one.area == "Alabaster Icelands" && one.species == 215 && one.form == 1 &&
                one.x == 489.5f && one.z == 432.7f && one.group_seed == 0x1122334455667788 && one.base_count == 13 && one.bonus_count == 0,
                "the outbreak is read wrong"
            );
            const OutbreakSpawner& two = spawners[1];
            failures.check(
                two.massive && two.area == "Obsidian Fieldlands" && two.species == 443 && two.x == 300 && two.z == 700.25f &&
                two.group_seed == 12880307074085126207ull && two.base_count == 9 && two.bonus_count == 7 &&
                two.base_table == 0xD50704A9B3BC059C && two.bonus_table == 0x4D93B808270B420B,
                "the massive outbreak is read wrong"
            );

            //  The .json: texts for the 64-bit numbers.
            const QJsonObject json = QJsonDocument::fromJson(QByteArray::fromStdString(spawner_json(two))).object();
            failures.check(
                json.size() == 6 && json["Seed"].toString() == "12880307074085126207" && json["Species"].toInt() == 443 &&
                json["BaseCount"].toInt() == 9 && json["BaseTable"].toString() == "0xD50704A9B3BC059C" &&
                json["BonusCount"].toInt() == 7 && json["BonusTable"].toString() == "0x4D93B808270B420B",
                "json: " + spawner_json(two)
            );
            const QJsonObject normal = QJsonDocument::fromJson(QByteArray::fromStdString(spawner_json(one))).object();
            failures.check(
                normal["BaseCount"].toInt() == 13 && normal["BaseTable"].toString() == "0x0000000000000000" &&
                normal["BonusCount"].toInt() == 0 && normal["BonusTable"].toString() == "0x0000000000000000",
                "json: " + spawner_json(one)
            );
        }

        //  Bytes that can't be it: an error, and nothing half read.
        const size_t before = spawners.size();
        const std::vector<std::pair<size_t, uint8_t>> WRONG = {
            {0x50 + 0x01, 0x7F}, {0x50 + 0x40, 0}, {0x50 + 0x40, 99}, {0x50 + 0x23, 0x7F},
        };
        for (const auto& [at, value] : WRONG){
            std::vector<uint8_t> block = outbreak_block();
            block[at] = value;
            error.clear();
            failures.check(!read_outbreaks(block, spawners, error) && !error.empty(), "wrong byte at " + std::to_string(at));
        }
        const size_t mmo = 2 * 0xB80;
        const std::vector<std::pair<size_t, uint8_t>> WRONG_MASSIVE = {
            {mmo, 0x77}, {mmo + 8, 2}, {mmo + 0xA0 + 0x10, 9}, {mmo + 0xA0 + 0x60, 0}, {mmo + 0xA0 + 0x74, 80}, {mmo + 0xA0 + 0x15, 0x40},
        };
        for (const auto& [at, value] : WRONG_MASSIVE){
            std::vector<uint8_t> block = massive_block();
            block[at] = value;
            error.clear();
            failures.check(!read_massive_outbreaks(block, spawners, error) && !error.empty(), "wrong byte in the massive ones at " + std::to_string(at));
        }
        failures.check(!read_outbreaks(std::vector<uint8_t>(0x18F), spawners, error), "too short");
        failures.check(!read_massive_outbreaks(std::vector<uint8_t>(0x397F), spawners, error), "massive too short");
        failures.check(spawners.size() == before, "nothing is added when it is wrong");
        //  All zero: none now.
        failures.check(
            read_outbreaks(std::vector<uint8_t>(OUTBREAK_BLOCK_SIZE), spawners, error) &&
            read_massive_outbreaks(std::vector<uint8_t>(MASSIVE_OUTBREAK_BLOCK_SIZE), spawners, error) &&
            spawners.size() == before,
            "no outbreaks"
        );

        //  The files.
        OutbreakBlocks blocks;
        blocks.outbreaks = outbreak_block();
        blocks.massive_outbreaks = massive_block();
        blocks.spawners = spawners;
        const std::vector<OutputFile> files = permute_mmo_files(blocks);
        failures.check(files.size() == 5, std::to_string(files.size()) + " files");
        if (files.size() == 5){
            failures.check(files[0].name == "mo.bin" && files[0].bytes.size() == 0x190, "mo.bin");
            failures.check(files[1].name == "mmo.bin" && files[1].bytes.size() == 0x3980, "mmo.bin");
            failures.check(files[2].name == "combo.bin" && files[2].bytes == files[0].bytes + files[1].bytes, "combo.bin");
            failures.check(files[3].name == "spawners/1-Alabaster Icelands-215.json", files[3].name);
            failures.check(files[4].name == "spawners/2-Obsidian Fieldlands-443.json", files[4].name);
        }
        return failures.result();
    }
};



//  ---------------------------------------------------------------------
//  The memory
//  ---------------------------------------------------------------------

//  Pieces of memory at made-up addresses.
class MadeUpMemory : public GameMemory{
public:
    std::map<std::vector<uint64_t>, uint64_t> pointers;
    std::map<uint64_t, std::vector<uint8_t>> pieces;

    virtual uint64_t follow(const std::vector<uint64_t>& chain) override{
        auto iter = pointers.find(chain);
        if (iter == pointers.end()){
            throw OperationFailedException(ErrorReportMode::NO_ERROR_REPORT, "a pointer that is not there");
        }
        return iter->second;
    }
    virtual std::vector<uint8_t> read(uint64_t address, size_t bytes) override{
        auto iter = pieces.upper_bound(address);
        if (iter != pieces.begin()){
            --iter;
            const size_t from = (size_t)(address - iter->first);
            if (from + bytes <= iter->second.size()){
                const auto begin = iter->second.begin() + (ptrdiff_t)from;
                return std::vector<uint8_t>(begin, begin + (ptrdiff_t)bytes);
            }
        }
        throw OperationFailedException(ErrorReportMode::NO_ERROR_REPORT, "a read outside of the made-up memory");
    }
};

template <typename Function>
bool fails(Function&& function){
    try{
        function();
    }catch (OperationFailedException&){
        return true;
    }
    return false;
}

const std::vector<uint64_t> CHAIN_OUTBREAKS = {0x42BA6B0, 0x2B0, 0x58, 0x18, 0x20};
const std::vector<uint64_t> CHAIN_SPOTS = {0x42A6EE0, 0x330, 0};
const std::vector<uint64_t> CHAIN_PLAYER = {0x42F18E8, 0x88, 0x90, 0x1F0, 0x18, 0x80, 0x90};
const std::vector<uint64_t> CHAIN_PARTY = {0x42A7000, 0xD0, 0x58, 0x88};
const std::vector<uint64_t> CHAIN_EVERYONE = {0x42A6F00, 0xB0, 0xE0, 0xD0, 0x1A0};
std::vector<uint64_t> chain_battler(uint64_t index){
    return {0x42A6F00, 0xB0, 0xE0, 0xD0, 0xB0 + 8 * index, 0x70, 0x60, 0x98, 0x10};
}

class Test_LAMemory : public UnitTest{
public:
    Test_LAMemory()
        : UnitTest("AIPlaysAll::LegendsArceus - outbreaks, spots and battles in a made-up memory")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Failures failures;

        //  The outbreaks.
        {
            MadeUpMemory memory;
            failures.check(fails([&]{ read_outbreak_blocks(memory); }), "no memory at all");
            std::vector<uint8_t> both = outbreak_block();
            const std::vector<uint8_t> massive = massive_block();
            both.insert(both.end(), massive.begin(), massive.end());
            memory.pointers[CHAIN_OUTBREAKS] = 0x5000;
            memory.pieces[0x5000] = both;
            const OutbreakBlocks blocks = read_outbreak_blocks(memory);
            failures.check(
                blocks.spawners.size() == 2 && blocks.outbreaks == outbreak_block() && blocks.massive_outbreaks == massive,
                "outbreaks"
            );
            memory.pieces[0x5000].assign(both.size(), 0x5A);
            failures.check(fails([&]{ read_outbreak_blocks(memory); }), "bytes that make no sense");
        }

        //  The spots: 250, of which the numbers 7, 130 and 249 have something.
        {
            MadeUpMemory memory;
            std::vector<uint8_t> player(12);
            put_float(player, 0, 500);
            put_float(player, 4, 30);
            put_float(player, 8, 400);
            memory.pointers[CHAIN_PLAYER] = 0x100;
            memory.pieces[0x100] = player;

            const size_t COUNT = 250;
            const uint64_t GROUP_SEED = 0x1234567890ABCDEF;
            std::vector<uint8_t> spots(0x70 + COUNT * 0x440 + 0x100);
            put(spots, 0x18, COUNT * 0x440, 4);
            const struct{ size_t group; float x; float z; } PLACES[] = {{7, 900, 900}, {130, 503, 404}, {249, 480, 400}};
            for (const auto& place : PLACES){
                const size_t at = 0x70 + place.group * 0x440;
                put_float(spots, at, place.x);
                put_float(spots, at + 4, 20);
                put_float(spots, at + 8, place.z);
                //  The first number of the group's generator is the seed of the slot.
                put(spots, at + 0x20, spawn_seed(GROUP_SEED + place.group), 8);
            }
            //  One with a place but nothing there.
            put_float(spots, 0x70 + 9 * 0x440, 500);
            put_float(spots, 0x70 + 9 * 0x440 + 8, 400);
            memory.pointers[CHAIN_SPOTS] = 0x10000;
            memory.pieces[0x10000] = spots;

            size_t calls = 0;
            const std::vector<MemorySpot> found = read_nearest_spots(memory, 2, [&](double part){
                calls++;
                failures.check(0 < part && part <= 1, "part done");
            });
            failures.check(calls == 2, "progress");
            failures.check(found.size() == 2, "spots " + std::to_string(found.size()));
            if (found.size() == 2){
                failures.check(found[0].group == 130 && found[0].distance == 5, "the nearest one");
                failures.check(found[0].group_seed == GROUP_SEED + 130, "its group seed " + hex64(found[0].group_seed));
                failures.check(found[1].group == 249 && found[1].distance == 20, "the second one");
            }
            //  Nothing there anywhere.
            memory.pieces[0x10000].assign(spots.size(), 0);
            put(memory.pieces[0x10000], 0x18, COUNT * 0x440, 4);
            failures.check(fails([&]{ read_nearest_spots(memory, 2, {}); }), "no spots");
            memory.pieces[0x100].assign(12, 0);
            failures.check(fails([&]{ read_nearest_spots(memory, 2, {}); }), "no player");
        }

        //  A battle: two in the party, then a Burmy and an empty place.
        {
            MadeUpMemory memory;
            memory.pointers[CHAIN_PARTY] = 0x10;
            memory.pointers[CHAIN_EVERYONE] = 0x20;
            memory.pieces[0x10] = {2};
            memory.pieces[0x20] = {2};
            failures.check(fails([&]{ read_battle(memory); }), "no battle");
            memory.pieces[0x20] = {4};
            failures.check(fails([&]{ read_battle(memory); }), "a battle without Pokemon");

            const Stats made = generate(0xC50932B428A734FD, 2, 3);
            std::vector<uint8_t> burmy(PA8_STORED_SIZE);
            put(burmy, 0x00, made.ec, 4);
            put(burmy, 0x08, 412, 2);
            put(burmy, 0x1C, made.pid, 4);
            uint32_t ivs = 0;
            //  In the bytes the Speed comes before the special ones.
            const int ORDER[] = {0, 1, 2, 5, 3, 4};
            for (size_t c = 0; c < 6; c++){
                ivs |= (uint32_t)made.ivs[ORDER[c]] << (5 * c);
            }
            put(burmy, 0x94, ivs, 4);
            uint16_t sum = 0;
            for (size_t c = 8; c < PA8_STORED_SIZE; c += 2){
                sum = (uint16_t)(sum + burmy[c] + (burmy[c + 1] << 8));
            }
            put(burmy, 0x06, sum, 2);
            encrypt_pa8(burmy);
            memory.pointers[chain_battler(2)] = 0x2000;
            memory.pieces[0x2000] = burmy;
            memory.pointers[chain_battler(3)] = 0x4000;
            memory.pieces[0x4000] = std::vector<uint8_t>(PA8_STORED_SIZE, 0x11);
            const std::vector<BoxPokemon> wild = read_battle(memory);
            failures.check(wild.size() == 1, "wild ones " + std::to_string(wild.size()));
            if (wild.size() == 1){
                const Stats stats = stats_of(wild[0]);
                failures.check(
                    wild[0].species == 412 && stats.ec == made.ec && stats.pid == made.pid &&
                    std::equal(std::begin(stats.ivs), std::end(stats.ivs), std::begin(made.ivs)),
                    "Burmy: " + stats_text(stats)
                );
            }
            memory.pieces[0x2000][0x50] ^= 1;
            failures.check(fails([&]{ read_battle(memory); }), "a wrong checksum");
        }
        return failures.result();
    }

private:
    static uint64_t spawn_seed(uint64_t group_seed){
        return group_seed + XOROSHIRO_S1;
    }
};


}


void add_tests_LASpawns(UnitTestDatabase& database){
    database.add<Test_Spawned>();
    database.add<Test_Spawns>();
    database.add<Test_OutbreakBlocks>();
}
void add_tests_LAMemory(UnitTestDatabase& database){
    database.add<Test_LAMemory>();
}
void add_tests_LASpawnSearch(UnitTestDatabase& database){
    database.add<Test_SpawnTexts>();
}



}
}
}
