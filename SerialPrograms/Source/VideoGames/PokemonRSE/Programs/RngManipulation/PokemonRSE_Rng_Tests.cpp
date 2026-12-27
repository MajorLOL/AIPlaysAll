/*  RSE RNG Tests
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  AIPlaysAll: the calculations of the RNG programs against numbers that players published and numbers that another
 *  program worked out from the tables of the game, and the learning of the offset against a game that hides its own.
 *
 */

#include <cmath>
#include <cstdio>
#include <random>
#include <string>
#include "PokemonRSE_RngCore.h"
#include "PokemonRSE_RngTiming.h"
#include "PokemonRSE_Rng_Tests.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonRSE{

using namespace Pokemon;


namespace{

std::string hex(uint32_t x){
    char ret[16];
    snprintf(ret, sizeof(ret), "0x%08x", x);
    return ret;
}
std::string describe(const AdvPokemonResult& x){
    return hex(x.pid) + " " + nature_to_string(x.nature)
        + " " + std::to_string(x.ivs.hp) + "/" + std::to_string(x.ivs.attack) + "/" + std::to_string(x.ivs.defense)
        + "/" + std::to_string(x.ivs.spatk) + "/" + std::to_string(x.ivs.spdef) + "/" + std::to_string(x.ivs.speed);
}
const WildPlace* find_place(const std::vector<WildPlace>& places, const std::string& name){
    for (const WildPlace& place : places){
        if (place.name == name){
            return &place;
        }
    }
    return nullptr;
}


class Test_RngState : public UnitTest{
public:
    Test_RngState()
        : UnitTest("PokemonRSE::Rng - State")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        if (rng_state(0, 1) != 0x6073 || rng_state(0, 2) != 0xe97e7b6a || rng_state(0, 1000) != 0xac9937e8){
            return "Wrong states after seed 0";
        }
        if (rng_state(DRY_BATTERY_SEED, 1) != 0xfb798593 || rng_state(DRY_BATTERY_SEED, 1000) != 0x4b650188){
            return "Wrong states after seed 05A0";
        }
        if (rng_skip(rng_state(0, 123456), -123456) != 0){
            return "Going back does not end where it began";
        }
        for (uint32_t distance : {0u, 1u, 1000u, 123456789u, 0xffffffffu}){
            if (rng_distance(0x12345678, rng_skip(0x12345678, distance)) != distance){
                return "Wrong distance: " + std::to_string(distance);
            }
        }
        //  1 January 2000, 00:00 is day 1 of the clock, and what a dry one always says.
        if (clock_seed(1, 0, 0) != DRY_BATTERY_SEED){
            return "Wrong seed for a clock that stands still: " + hex(clock_seed(1, 0, 0));
        }
        return true;
    }
};


class Test_RngMethod1 : public UnitTest{
public:
    Test_RngMethod1()
        : UnitTest("PokemonRSE::Rng - Method 1")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        const std::string expected[][2] = {
            {describe(method1_pokemon(rng_state(0, 5716))),     "0x6e0ab486 Lax 31/22/31/10/15/10"},
            {describe(method1_pokemon(rng_state(0, 5858))),     "0x39cce346 Jolly 12/11/12/10/13/19"},
            {describe(method1_pokemon(rng_state(DRY_BATTERY_SEED, 1000))), "0xa0e797a9 Lonely 3/11/3/2/18/24"},
        };
        for (const auto& item : expected){
            if (item[0] != item[1]){
                return "Calculated " + item[0] + " instead of " + item[1];
            }
        }

        //  Published: with these values the starter and the wild Pokemon in the first battle are both shiny. The wild
        //  one comes 142 steps after the starter on a console, 143 in an emulator.
        struct Published{ uint16_t tsv; uint32_t starter; uint32_t wild; };
        for (const Published& item : {Published{6993, 5716, 142}, {1893, 11993, 142}, {4543, 32804, 143}}){
            const uint16_t tid = 12345;
            const uint16_t sid = tid ^ uint16_t(item.tsv << 3);
            for (uint32_t advance : {item.starter, item.starter + item.wild}){
                if (!is_shiny(method1_pokemon(rng_state(0, advance)).pid, tid, sid)){
                    return "Not shiny at " + std::to_string(advance);
                }
            }
            RngFilters filters;
            filters.shiny = true;
            filters.tid = tid;
            filters.sid = sid;
            const std::vector<RngTarget> found = search_method1(0, filters, 31, item.starter - 50, item.starter + 50, 5);
            if (found.empty() || found[0].advance != item.starter){
                return "The search does not find the shiny at " + std::to_string(item.starter);
            }
        }

        const AdvPokemonResult all = roamer_pokemon(rng_state(0, 5716), RseGame::EMERALD);
        const AdvPokemonResult lost = roamer_pokemon(rng_state(0, 5716), RseGame::RUBY);
        if (describe(all) != "0x6e0ab486 Lax 31/22/31/10/15/10" || describe(lost) != "0x6e0ab486 Lax 31/6/0/0/0/0"){
            return "Wrong roamer: " + describe(all) + " and " + describe(lost);
        }
        return true;
    }
};


class Test_RngWild : public UnitTest{
public:
    Test_RngWild()
        : UnitTest("PokemonRSE::Rng - Wild")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        for (RseGame game : {RseGame::RUBY, RseGame::SAPPHIRE, RseGame::EMERALD}){
            const std::pair<WildKind, size_t> KINDS[] = {
                {WildKind::GRASS, 12}, {WildKind::WATER, 5}, {WildKind::ROCK_SMASH, 5},
                {WildKind::OLD_ROD, 2}, {WildKind::GOOD_ROD, 3}, {WildKind::SUPER_ROD, 5},
            };
            for (const auto& kind : KINDS){
                const std::vector<WildPlace> places = wild_places(game, kind.first);
                if (places.empty()){
                    return "No places of kind " + std::to_string(int(kind.first));
                }
                for (const WildPlace& place : places){
                    if (place.slots.size() != kind.second){
                        return place.name + " has " + std::to_string(place.slots.size()) + " slots";
                    }
                    for (const WildSlot& slot : place.slots){
                        if (slot.min_level < 1 || slot.max_level < slot.min_level || species_facts(slot.species) == nullptr){
                            return place.name + ": wrong slot " + slot.species;
                        }
                    }
                }
                if (wild_slot(kind.first, 0) != 0 || wild_slot(kind.first, 99) != kind.second - 1){
                    return "Wrong first or last slot of kind " + std::to_string(int(kind.first));
                }
            }
        }

        const std::vector<WildPlace> places = wild_places(RseGame::EMERALD, WildKind::GRASS);
        const WildPlace* route = find_place(places, "Route 117");
        if (route == nullptr){
            return "No Route 117";
        }
        struct Expected{
            uint32_t advance;
            WildMethod method;
            std::optional<AdvNature> synchronize;
            const char* species;
            uint8_t level;
            const char* pokemon;
            uint32_t rejected;
            uint32_t end;
        };
        const Expected TABLE[] = {
            {1000, WildMethod::H1, std::nullopt, "poochyena", 13, "0xe601f1cd Quiet 14/31/17/18/29/28", 4, 0x765c6979},
            {1000, WildMethod::H2, std::nullopt, "poochyena", 13, "0xe601f1cd Quiet 28/18/29/16/22/18", 4, 0xda1226f8},
            {1000, WildMethod::H4, std::nullopt, "poochyena", 13, "0xe601f1cd Quiet 14/31/17/16/22/18", 4, 0xda1226f8},
            {1000, WildMethod::H2, AdvNature::Adamant, "poochyena", 13, "0xa0298b6c Adamant 14/10/16/30/21/28", 27, 0xd7dc870e},
            {1001, WildMethod::H1, std::nullopt, "illumise", 14, "0x72846b3d Naughty 25/3/24/16/25/29", 92, 0x661d34a8},
            {1001, WildMethod::H2, AdvNature::Adamant, "illumise", 14, "0xd48e4513 Serious 1/16/25/31/17/14", 2, 0x47ee115e},
            {3333, WildMethod::H2, std::nullopt, "oddish", 13, "0xd27a5788 Timid 11/10/12/16/1/27", 10, 0x861bfd13},
        };
        for (const Expected& item : TABLE){
            const WildPokemon wild = wild_pokemon(rng_state(0, item.advance), *route, item.method, item.synchronize);
            if (!wild.appears || route->slots[wild.slot].species != item.species || wild.level != item.level
                || describe(wild.pokemon) != item.pokemon || wild.rejected_pids != item.rejected || wild.end_state != item.end
            ){
                return "Advance " + std::to_string(item.advance) + ": " + route->slots[wild.slot].species + " "
                    + std::to_string(wild.level) + " " + describe(wild.pokemon) + " after "
                    + std::to_string(wild.rejected_pids) + ", instead of " + item.pokemon;
            }
        }
        return true;
    }
};


class Test_RngWildSearch : public UnitTest{
public:
    Test_RngWildSearch()
        : UnitTest("PokemonRSE::Rng - Wild Search")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        const std::vector<WildPlace> places = wild_places(RseGame::EMERALD, WildKind::GRASS);
        const WildPlace* route = find_place(places, "Route 117");
        const SpeciesFacts* poochyena = species_facts("poochyena");
        if (route == nullptr || poochyena == nullptr){
            return "Route 117 or Poochyena is missing";
        }
        if (poochyena->common_item != "" || poochyena->rare_item != "Pecha Berry"){
            return "Wrong items for Poochyena: " + poochyena->common_item + ", " + poochyena->rare_item;
        }

        RngFilters filters;
        filters.shiny = true;
        filters.tid = 2;
        filters.sid = 1;
        filters.species = "poochyena";
        filters.item = HeldItem::RARE;
        filters.item_delay = 40;
        const std::vector<RngTarget> found = search_wild(
            RseGame::EMERALD, 0, *route, WildMethod::H2, std::nullopt, filters, 127, 1000, 20000000, 3
        );
        if (found.empty()){
            return "No shiny Poochyena with a berry in 20,000,000 advances";
        }
        for (const RngTarget& target : found){
            const WildPokemon wild = wild_pokemon(rng_state(0, target.advance), *route, WildMethod::H2);
            const uint32_t roll = rng_output(rng_skip(wild.end_state, 40)) % 100;
            if (!is_shiny(wild.pokemon.pid, 2, 1) || roll < 95 || route->slots[wild.slot].species != "poochyena"){
                return "The target at " + std::to_string(target.advance) + " is not what was asked for";
            }
        }

        //  Back from what the screens show to the advance.
        //  While the game looks for a PID with the right nature, starting two numbers later often ends at the same one: some
        //  neighbours give the same Pokemon.
        size_t unique = 0;
        size_t few = 0;
        for (uint32_t advance = 5000; advance < 5200; advance++){
            const WildPokemon wild = wild_pokemon(rng_state(0, advance), *route, WildMethod::H2);
            AdvRngFilters reading{};
            reading.species = route->slots[wild.slot].species;
            reading.level = wild.level;
            reading.gender = gender_from_gender_value(wild.pokemon.gender, 127);
            reading.nature = wild.pokemon.nature;
            reading.ability = AdvAbility::Any;
            auto around = [](uint8_t iv){
                return IvRange{int8_t(iv < 3 ? 0 : iv - 3), int8_t(iv > 28 ? 31 : iv + 3)};
            };
            reading.ivs.hp      = around(wild.pokemon.ivs.hp);
            reading.ivs.attack  = around(wild.pokemon.ivs.attack);
            reading.ivs.defense = around(wild.pokemon.ivs.defense);
            reading.ivs.spatk   = around(wild.pokemon.ivs.spatk);
            reading.ivs.spdef   = around(wild.pokemon.ivs.spdef);
            reading.ivs.speed   = around(wild.pokemon.ivs.speed);
            if (!fits_wild_reading(rng_state(0, advance), *route, std::nullopt, reading, 127)){
                return "A Pokemon does not fit its own reading at " + std::to_string(advance);
            }
            size_t fits = 0;
            for (uint32_t c = advance - 300; c <= advance + 300; c++){
                fits += fits_wild_reading(rng_state(0, c), *route, std::nullopt, reading, 127);
            }
            unique += fits == 1;
            few += fits <= 4;
        }
        if (unique < 130 || few < 190){
            return "Of 200 readings " + std::to_string(unique) + " point to one advance and "
                + std::to_string(few) + " to four or less";
        }
        return true;
    }
};


class Test_RngCatch : public UnitTest{
public:
    Test_RngCatch()
        : UnitTest("PokemonRSE::Rng - Catch")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        const SpeciesFacts rate3{3, false, "", ""};
        const SpeciesFacts rate45{45, true, "", ""};
        const SpeciesFacts rate255{255, false, "", ""};
        const uint32_t results[][2] = {
            {catch_threshold(rate3, 70, Ball::ULTRA),   19784},
            {catch_threshold(rate3, 70, Ball::POKE),    16643},
            {catch_threshold(rate45, 40, Ball::POKE),   32767},
            {catch_threshold(rate255, 5, Ball::ULTRA),  61680},
            {catch_threshold(rate255, 5, Ball::NEST),   65536},
            {catch_threshold(rate3, 70, Ball::MASTER),  65536},
        };
        for (const auto& item : results){
            if (item[0] != item[1]){
                return "A limit of " + std::to_string(item[0]) + " instead of " + std::to_string(item[1]);
            }
        }
        if (catch_threshold(rate45, 40, Ball::NET) <= catch_threshold(rate45, 40, Ball::ULTRA)){
            return "A Net Ball is not better for a Pokemon of the water";
        }
        //  The numbers from advance 2000 on: 471, 50033, 62417, 48663.
        const uint32_t state = rng_state(0, 2000);
        if (ball_shakes(state, 471) != 0 || ball_shakes(state, 472) != 1 || ball_shakes(state, 50034) != 2
            || ball_shakes(state, 62418) != 4 || ball_shakes(state, 65536) != 4
        ){
            return "Wrong number of shakes";
        }
        return true;
    }
};


//  A game with an offset of its own, a press that does not always land in the same picture, and now and then a reading
//  that is wrong or a press that lands far away.
class Test_RngOffset : public UnitTest{
public:
    Test_RngOffset()
        : UnitTest("PokemonRSE::Rng - Learning the offset")
    {}

    static UnitTestResult learn_one(
        uint64_t seed, double offset, double jitter, double wrong, size_t max_tries, size_t& tries
    ){
        std::mt19937_64 random(seed);
        std::normal_distribution<double> late(0, jitter);
        std::uniform_real_distribution<double> chance(0, 1);

        OffsetEstimator estimator({.guess = 0, .uncertainty = 20});
        const uint32_t target = 3000 + uint32_t(random() % 3000);
        for (tries = 1; tries <= max_tries; tries++){
            const double picture = estimator.press_for(target);
            double error = late(random);
            if (chance(random) < wrong){
                error += double(random() % 41) - 20;
            }
            const uint32_t hit = uint32_t(std::floor(picture + offset + error));
            if (hit == target){
                return true;
            }
            //  Level 5: the stats only say in which third the IVs are.
            const AdvPokemonResult seen = method1_pokemon(rng_state(0, hit));
            const bool misread = chance(random) < wrong / 2;
            estimator.add(picture, [&](int64_t advance){
                const AdvPokemonResult x = method1_pokemon(rng_state(0, advance));
                return double(
                    (misread || x.nature == seen.nature) && (x.gender < 31) == (seen.gender < 31)
                    && x.ivs.hp / 11 == seen.ivs.hp / 11 && x.ivs.attack / 16 == seen.ivs.attack / 16
                    && x.ivs.defense / 16 == seen.ivs.defense / 16 && x.ivs.speed / 16 == seen.ivs.speed / 16
                );
            });
            //  There the programs stop, because the seed must be wrong.
            if (estimator.unsettled_tries() >= 30){
                return "After " + std::to_string(tries) + " tries an offset of " + std::to_string(offset) + " is still in doubt";
            }
        }
        return "An offset of " + std::to_string(offset) + " was not learned in "
            + std::to_string(max_tries) + " tries (used: " + std::to_string(estimator.offset()) + ")";
    }

    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        std::mt19937_64 random(1);
        size_t total = 0;
        size_t runs = 0;
        for (uint64_t seed = 0; seed < 120; seed++){
            const double offset = double(random() % 1200) / 10 - 60;
            size_t tries = 0;
            UnitTestResult result = learn_one(seed, offset, seed % 3 == 0 ? 0.05 : 0.6, seed % 3 == 2 ? 0.15 : 0, 60, tries);
            if (result.result != UnitTestResult::PASSED){
                return result;
            }
            total += tries;
            runs++;
        }
        logger.log("Tries until the target, on average: " + std::to_string(double(total) / double(runs)));
        if (total > runs * 12){
            return "It takes " + std::to_string(double(total) / double(runs)) + " tries on average";
        }

        //  What fits two offsets equally well changes nothing.
        OffsetEstimator doubt({.guess = 0, .uncertainty = 20});
        doubt.add(1000, [](int64_t advance){ return double(advance == 1012 || advance == 988); });
        if (doubt.settled() || doubt.offset() != 0){
            return "A match with two sides moves the offset";
        }
        if (std::abs(doubt.press_for(1000) - 1000) < 2){
            return "After a doubtful match the same moment is tried again";
        }
        //  Once it is known, one strange try does not move it, and a row of them does.
        OffsetEstimator known({.guess = 0, .uncertainty = 20});
        auto exactly = [](int64_t hit){
            return [hit](int64_t advance){ return double(advance == hit); };
        };
        for (int c = 0; c < 4; c++){
            known.add(1000.5, exactly(1005));
        }
        if (!known.settled() || std::abs(known.offset() - 5) > 0.6){
            return "A clear offset is not learned: " + std::to_string(known.offset());
        }
        known.add(1000.5, exactly(1040));
        if (std::abs(known.offset() - 5) > 0.6){
            return "One strange try moves the offset to " + std::to_string(known.offset());
        }
        for (int c = 0; c < 6; c++){
            known.add(1000.5, exactly(1007));
        }
        if (std::abs(known.offset() - 7) > 0.8){
            return "Six misses to the same side leave the offset at " + std::to_string(known.offset());
        }
        if (known.add(1000.5, [](int64_t){ return 0.0; })){
            return "Something that fits nothing counts as a try";
        }

        //  One wrong reading that only fits far away moves nothing, not at the start and not later. Two of them at the same
        //  distance do: then the first guess was far off.
        OffsetEstimator misread({.guess = 0, .uncertainty = 20});
        misread.add(1000.5, exactly(1200));
        if (misread.settled() || misread.offset() != 0){
            return "One match far away moves the offset to " + std::to_string(misread.offset());
        }
        for (int c = 0; c < 3; c++){
            misread.add(1000.5, exactly(1003));
        }
        if (!misread.settled() || std::abs(misread.offset() - 3) > 0.6){
            return "After a wrong first reading the offset is " + std::to_string(misread.offset());
        }
        misread.add(1000.5, exactly(870));
        if (std::abs(misread.offset() - 3) > 0.6){
            return "A match far away moves the offset later on to " + std::to_string(misread.offset());
        }
        OffsetEstimator bad_guess({.guess = 0, .uncertainty = 20});
        bad_guess.add(1000.5, exactly(1200));
        bad_guess.add(1004.5, exactly(1204));
        if (!bad_guess.settled() || std::abs(bad_guess.offset() - 200) > 0.8){
            return "A guess that is far off is not put right: " + std::to_string(bad_guess.offset());
        }

        //  Two steps per picture: what lies on the other side of odd and even is never reached.
        OffsetEstimator battle({.guess = 10, .uncertainty = 5, .per_picture = 2});
        for (int c = 0; c < 6; c++){
            battle.add(500.5, exactly(1013));
        }
        const double picture = battle.press_for(2013);
        if (std::abs(picture - 1000.5) > 0.6 || battle.chance(picture, 2013) < 0.5 || battle.chance(1000.5, 2014) > 0.1){
            return "Wrong moment with two steps per picture: " + std::to_string(picture);
        }
        const OffsetEstimator::Best best = battle.best_press(700, 900, [](int64_t advance){
            return double(advance == 1500 || advance == 1601);
        });
        if (std::abs(best.picture - 794.5) > 0.6 || best.chance < 0.5){
            return "Wrong best moment: " + std::to_string(best.picture);
        }
        return true;
    }
};


class Test_RngPresses : public UnitTest{
public:
    Test_RngPresses()
        : UnitTest("PokemonRSE::Rng - Presses")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        TimedPresses presses = soft_reset_presses();
        presses.repeat(1000, 2000, BUTTON_PLUS, 400).press(2500.4, DPAD_DOWN).press(3000, BUTTON_A);
        const std::vector<TimedPresses::Press>& list = presses.presses();
        if (list.size() != 6 || list[3].start != 1800 || list[4].start != 2500 || list[4].dpad != DPAD_DOWN || presses.end() != 3100){
            return "Wrong row of presses";
        }
        bool refused = false;
        try{
            presses.press(3050, BUTTON_A);
        }catch (InternalProgramError&){
            refused = true;
        }
        if (!refused){
            return "A press inside another one is accepted";
        }
        return true;
    }
};


}


void add_tests_rng(UnitTestDatabase& database){
    database.add<Test_RngState>();
    database.add<Test_RngMethod1>();
    database.add<Test_RngWild>();
    database.add<Test_RngWildSearch>();
    database.add<Test_RngCatch>();
    database.add<Test_RngOffset>();
    database.add<Test_RngPresses>();
}


}
}
}
