/*  SID Search Tests
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  Each test makes a save (a TID, and a SID some advances later) and lets the code that the
 *  RNG programs use make Pokemon in it until one is shiny. From what the summary screen
 *  shows of that shiny, the search must find the SID back.
 *
 */

#include <set>
#include "PokemonFRLG_RngTargetSearch.h"
#include "PokemonFRLG_SidSearch.h"
#include "PokemonFRLG_SidSearch_Tests.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{

using namespace Pokemon;


namespace{

//  Pidgeotto's.
const BaseStats BASE_STATS = {63, 60, 55, 50, 50, 71};
const int16_t GENDER_THRESHOLD = 126;

struct Save{
    uint16_t tid;
    uint64_t advances;
    uint16_t sid;
};
Save make_save(uint16_t tid, uint64_t advances){
    //  The way SID Helper reads the SID.
    return {tid, advances, uint16_t(AdvRngSearcher(tid, advances).state.s0 >> 16)};
}

AdvPokemonResult make_static_shiny(const Save& save, uint16_t seed){
    AdvRngSearcher rng(seed, 1000, AdvRngMethod::Method1);
    while (true){
        const AdvPokemonResult pokemon = rng.generate_pokemon();
        if (shiny_type(pokemon.pid, save.tid, save.sid) != AdvShinyType::Normal){
            return pokemon;
        }
        rng.advance_state();
    }
}
AdvPokemonResult make_wild_shiny(
    const Save& save, uint16_t seed, AdvRngMethod method, const std::string& species
){
    const std::vector<AdvEncounterSlot> slots(12, AdvEncounterSlot{species, 20, 20});
    AdvRngWildSearcher rng(seed, 1000, slots, method);
    while (true){
        const AdvWildPokemonResult pokemon = rng.generate_pokemon();
        if (shiny_type(pokemon.pid, save.tid, save.sid) != AdvShinyType::Normal){
            return {pokemon.pid, pokemon.gender, pokemon.nature, pokemon.ability, pokemon.ivs};
        }
        rng.advance_state();
    }
}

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

//  What the program knows of the shiny when it saw it on every level from "level" on.
ShinyForSidSearch observe(
    const Save& save, const AdvPokemonResult& pokemon, bool wild, uint8_t level, uint8_t rare_candies
){
    std::vector<StatsOnLevel> levels;
    for (uint8_t c = 0; c <= rare_candies; c++){
        levels.push_back({uint8_t(level + c), stats_at_level(pokemon, uint8_t(level + c))});
    }

    ShinyForSidSearch shiny;
    shiny.tid = save.tid;
    shiny.nature = pokemon.nature;
    shiny.gender = gender_from_gender_value(pokemon.gender, GENDER_THRESHOLD);
    shiny.gender_threshold = GENDER_THRESHOLD;
    shiny.ability = pokemon.ability;
    shiny.ivs = ivs_from_stats(BASE_STATS, pokemon.nature, levels);
    shiny.wild = wild;
    return shiny;
}

//  Returns what is wrong, or nothing.
std::string check_result(const SidSearchResult& result, const Save& save, size_t max_sids){
    const std::string name = "TID " + std::to_string(save.tid) + ", SID " + std::to_string(save.sid) + ": ";
    if (!result.enough_known){
        return name + "too little was known of the shiny";
    }
    if (result.sids.size() > max_sids){
        return name + std::to_string(result.sids.size()) + " are left, expected at most " + std::to_string(max_sids);
    }
    double total = 0;
    double last_share = 1;
    bool found = false;
    for (const PossibleSid& sid : result.sids){
        total += sid.share;
        if (sid.share > last_share){
            return name + "the likeliest one is not first";
        }
        last_share = sid.share;
        found |= same_for_shinies(sid.sid, save.sid);
        //  Counted the way SID Helper does.
        if (AdvRngSearcher(save.tid, sid.advances).state.s0 >> 16 != sid.sid){
            return name + std::to_string(sid.sid) + " is not on advance " + std::to_string(sid.advances);
        }
    }
    if (!found){
        return name + "it is not among the " + std::to_string(result.sids.size()) + " that are left";
    }
    if (total < 0.999 || total > 1.001){
        return name + "the shares add up to " + std::to_string(total);
    }
    return "";
}


struct Case{
    std::string name;
    bool wild;
    AdvRngMethod method;
    uint8_t level;
    uint8_t rare_candies;
    size_t max_sids;
    //  In at least this many of the 8 saves, the first SID must be the right one.
    size_t min_right;
};

class Test_SidSearch : public UnitTest{
public:
    Test_SidSearch(Case test)
        : UnitTest("PokemonFRLG::SidSearch - " + test.name)
        , m_test(std::move(test))
    {}

    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        size_t right = 0;
        for (uint16_t c = 0; c < 8; c++){
            //  From 3,001 to 33,507 advances, odd as on the Switch.
            const Save save = make_save(uint16_t(40419 + c * 8191), 3001 + c * 4358);
            const uint16_t seed = uint16_t(0x1234 + c * 1031);
            const AdvPokemonResult pokemon = m_test.wild
                ? make_wild_shiny(save, seed, m_test.method, "pidgeotto")
                : make_static_shiny(save, seed);
            const SidSearchResult result = search_sids(
                observe(save, pokemon, m_test.wild, m_test.level, m_test.rare_candies)
            );
            const std::string error = check_result(result, save, m_test.max_sids);
            if (!error.empty()){
                return error;
            }
            right += same_for_shinies(result.sids[0].sid, save.sid);
            logger.log(m_test.name + ": " + std::to_string(result.sids.size()) + " left");
        }
        if (right < m_test.min_right){
            return "The first SID was the right one in " + std::to_string(right) + " of 8 saves";
        }
        return true;
    }

private:
    const Case m_test;
};


//  An Unown shows no gender and has one ability, and the halves of its PID are swapped.
class Test_SidSearch_Unown : public UnitTest{
public:
    Test_SidSearch_Unown()
        : UnitTest("PokemonFRLG::SidSearch - Unown")
    {}

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        const Save save = make_save(2475, 6001);
        const AdvPokemonResult pokemon = make_wild_shiny(save, 0x4321, AdvRngMethod::Method1, "unown-e");
        ShinyForSidSearch shiny = observe(save, pokemon, true, 25, 30);
        shiny.gender = AdvGender::Any;
        shiny.ability = AdvAbility::Any;
        shiny.unown = true;
        const std::string error = check_result(search_sids(shiny), save, 5);
        if (!error.empty()){
            return error;
        }
        return true;
    }
};


//  What the search does with too little, with something impossible, and with a second shiny.
class Test_SidSearch_Limits : public UnitTest{
public:
    Test_SidSearch_Limits()
        : UnitTest("PokemonFRLG::SidSearch - limits")
    {}

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        const Save save = make_save(25978, 9001);
        const AdvPokemonResult first = make_wild_shiny(save, 0x1111, AdvRngMethod::Method1, "pidgeotto");
        const AdvPokemonResult second = make_static_shiny(save, 0x2222);

        SidSearchResult result = search_sids(observe(save, first, true, 5, 0));
        if (result.enough_known || !result.sids.empty()){
            return "A shiny of level 5 says nothing, but it gave " + std::to_string(result.sids.size()) + " SIDs";
        }

        ShinyForSidSearch impossible = observe(save, first, true, 50, 0);
        impossible.ivs.speed = {-1, -1};
        result = search_sids(impossible);
        if (!result.enough_known || !result.sids.empty()){
            return "Stats that no IV gives left " + std::to_string(result.sids.size()) + " SIDs";
        }

        //  Neither shiny is enough alone, the two together are.
        result = search_sids(observe(save, first, true, 30, 0));
        std::string error = check_result(result, save, 500);
        if (!error.empty()){
            return "First shiny: " + error;
        }
        const size_t left = result.sids.size();
        std::set<uint16_t> only;
        for (const PossibleSid& sid : result.sids){
            only.insert(sid.sid);
        }
        const ShinyForSidSearch shiny = observe(save, second, false, 30, 0);
        const size_t left_alone = search_sids(shiny).sids.size();
        result = search_sids(shiny, only);
        error = check_result(result, save, 10);
        if (!error.empty()){
            return "Second shiny: " + error;
        }
        if (left <= 10 || left_alone <= 10){
            return "One shiny was already enough: " + std::to_string(left) + " and " + std::to_string(left_alone) + " left";
        }

        //  A list without the right SID.
        const SidSearchResult wrong = search_sids(observe(save, second, false, 50, 20), {uint16_t(save.sid ^ 8)});
        if (!wrong.enough_known || !wrong.sids.empty()){
            return "A list without the right SID left " + std::to_string(wrong.sids.size()) + " SIDs";
        }
        return true;
    }
};


//  A stat that is read wrong on one level must not hide the right IVs.
class Test_SidSearch_WrongStat : public UnitTest{
public:
    Test_SidSearch_WrongStat()
        : UnitTest("PokemonFRLG::SidSearch - a stat that was read wrong")
    {}

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        const Save save = make_save(10955, 7777);
        const AdvPokemonResult pokemon = make_static_shiny(save, 0x3333);
        std::vector<StatsOnLevel> levels;
        for (uint8_t level = 40; level <= 50; level++){
            levels.push_back({level, stats_at_level(pokemon, level)});
        }
        const IvRanges right = ivs_from_stats(BASE_STATS, pokemon.nature, levels);

        auto fits = [](const IvRange& range, uint8_t iv){
            return range.low <= iv && iv <= range.high;
        };
        if (!fits(right.hp, pokemon.ivs.hp) || !fits(right.speed, pokemon.ivs.speed)){
            return "The right IVs don't fit the right stats";
        }

        //  An 8 that was read as a 3, and a digit that was not read.
        levels[4].stats.speed -= 5;
        levels[7].stats.hp /= 10;
        const IvRanges ivs = ivs_from_stats(BASE_STATS, pokemon.nature, levels);
        if (!fits(ivs.hp, pokemon.ivs.hp) || !fits(ivs.speed, pokemon.ivs.speed)){
            return "One wrong stat hides the right IVs";
        }
        if (ivs.hp.high - ivs.hp.low > right.hp.high - right.hp.low + 2 ||
            ivs.speed.high - ivs.speed.low > right.speed.high - right.speed.low + 2
        ){
            return "One wrong stat leaves many more IVs";
        }

        //  Stats that no IV gives on any level.
        const IvRanges none = ivs_from_stats(BASE_STATS, pokemon.nature, {{50, {999, 999, 999, 999, 999, 999}}});
        if (none.hp.low >= 0 || none.speed.low >= 0){
            return "Impossible stats gave IVs";
        }
        return true;
    }
};


class Test_SidSearch_Experience : public UnitTest{
public:
    Test_SidSearch_Experience()
        : UnitTest("PokemonFRLG::SidSearch - experience")
    {}

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        struct Row{
            uint8_t level;
            uint32_t experience;
        };
        for (const Row& row : {
            //  As on the pictures of the tests of StatsReader and ShinySymbolDetector.
            Row{5, 156}, Row{8, 314}, Row{22, 7577}, Row{22, 10648}, Row{25, 15625},
            Row{30, 33750}, Row{50, 156250}, Row{70, 428750},
            //  What each growth rate needs for level 100.
            Row{100, 600000}, Row{100, 800000}, Row{100, 1000000},
            Row{100, 1059860}, Row{100, 1250000}, Row{100, 1640000},
        }){
            if (!is_first_experience_of_level(row.level, row.experience)){
                return "Level " + std::to_string(row.level) + " starts with " + std::to_string(row.experience);
            }
            if (is_first_experience_of_level(row.level, row.experience + 1)){
                return "Level " + std::to_string(row.level) + " doesn't start with " + std::to_string(row.experience + 1);
            }
        }
        return true;
    }
};

}


void add_tests_SidSearch(UnitTestDatabase& database){
    using enum AdvRngMethod;
    for (const Case& test : std::vector<Case>{
        {"wild, level 5 and 15 Rare Candies", true, Method1, 5, 15, 20, 6},
        {"wild, level 20 and 10 Rare Candies", true, Method1, 20, 10, 5, 7},
        {"wild, level 50", true, Method1, 50, 0, 60, 2},
        {"wild, level 50 and 5 Rare Candies", true, Method1, 50, 5, 5, 7},
        {"wild, Method 2", true, Method2, 50, 5, 5, 6},
        {"wild, Method 4", true, Method4, 50, 5, 5, 6},
        {"static, level 50", false, Method1, 50, 0, 25, 3},
        {"static, level 50 and 5 Rare Candies", false, Method1, 50, 5, 3, 7},
        {"static, level 70", false, Method1, 70, 0, 10, 5},
    }){
        database.add<Test_SidSearch>(test);
    }
    database.add<Test_SidSearch_Unown>();
    database.add<Test_SidSearch_Limits>();
    database.add<Test_SidSearch_WrongStat>();
    database.add<Test_SidSearch_Experience>();
}



}
}
}
