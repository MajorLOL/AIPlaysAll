/*  AIPlaysAll Pokemon XD: the random number generator, tests
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The states, teams and Pokemon with a hexadecimal number are the test values
 *  of xddb and PokemonXDRNGLibrary (yatsuna827, MIT, see CREDITS.md), or were
 *  calculated with xddb.
 *
 */

#include <algorithm>
#include <random>
#include "Common/Cpp/Time.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "AIPlaysAll_PokemonXdRng.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


namespace{

struct Checks{
    std::string failures;
    void operator()(bool ok, const std::string& what){
        if (!ok){
            failures += what + "\n";
        }
    }
    UnitTestResult result() const{
        if (failures.empty()){
            return true;
        }
        return failures;
    }
};

std::string hex(uint32_t value){
    static const char DIGITS[] = "0123456789ABCDEF";
    std::string ret;
    for (int shift = 28; shift >= 0; shift -= 4){
        ret += DIGITS[(value >> shift) & 15];
    }
    return ret;
}

XdQuickSeen seen_of(int player, int hp0, int hp1, int enemy, int hp2, int hp3){
    XdQuickSeen ret;
    ret.player = player;
    ret.enemy = enemy;
    ret.numbers = {hp0, hp1, hp2, hp3};
    std::sort(ret.numbers.begin(), ret.numbers.end());
    return ret;
}
XdQuickSeen seen_of(const XdQuickBattle& battle){
    return seen_of(battle.player, battle.hp[0], battle.hp[1], battle.enemy, battle.hp[2], battle.hp[3]);
}


class Test_PokemonXdRng_QuickBattle : public UnitTest{
public:
    Test_PokemonXdRng_QuickBattle()
        : UnitTest("AIPlaysAll::PokemonXdRng - the teams of a quick battle")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Checks check;
        struct Roll{
            uint32_t state;
            uint32_t tsv;
            int player;
            int enemy;
            std::array<int, 4> hp;
            uint32_t after;
        };
        for (const Roll& roll : {
            Roll
            {0xCAFECAFE, XD_NO_TSV, 2, 1, {{244, 696, 304, 314}}, 0x761F0A91},
            {0xE83E76F5, XD_NO_TSV, 3, 1, {{329, 298, 320, 316}}, 0xD71DC25E},
            //  The same, for a player for whom one would have been shiny.
            {0xE83E76F5, 28553,     3, 1, {{328, 274, 320, 316}}, 0x27B193C8},
            {0xCC92D33D, XD_NO_TSV, 2, 1, {{250, 645, 314, 293}}, 0xA534E23C},
            {0x40B2D002, XD_NO_TSV, 1, 0, {{367, 318, 317, 376}}, 0x8911E10D},
            {0x536E95DF, XD_NO_TSV, 2, 2, {{234, 664, 320, 261}}, 0xD64E44EC},
            {0x32833106, XD_NO_TSV, 4, 2, {{367, 332, 335, 280}}, 0x7925CBB3},
            {0x3D90FBAC, XD_NO_TSV, 0, 0, {{335, 381, 316, 363}}, 0x9A419537},
            {0x3170FAB2, XD_NO_TSV, 3, 0, {{351, 293, 324, 335}}, 0xF75A16CF},
            {0xD293056A, XD_NO_TSV, 2, 1, {{274, 635, 347, 343}}, 0x70536D67},
            {0xF08DB22F, XD_NO_TSV, 0, 1, {{351, 370, 300, 330}}, 0x6596B8C0},
        }){
            const XdQuickBattle battle = xd_quick_battle(roll.state, roll.tsv);
            check(
                battle.player == roll.player && battle.enemy == roll.enemy && battle.hp == roll.hp && battle.after == roll.after,
                "the teams after " + hex(roll.state) + ": " + battle.to_str() + ", " + hex(battle.after)
            );
            check(xd_quick_misses(battle, seen_of(battle)) == 0, "they fit with themselves");
        }

        //  Reading them, however they are written.
        const XdQuickSeen expected = seen_of(1, 340, 335, 0, 309, 344);
        for (const std::vector<std::string>& texts : {
            std::vector<std::string>
            {"MICHAEL\nMEW 340/340\nRAIKOU 335/335\nCOOLTRAINER\nARTICUNO 309/309\nSWAMPERT 344/344"},
            {"MEW ARTICUNO\nHP 340 / 340  HP 309 / 309\nRAIKOU SWAMPERT\nHP 335 / 335  HP 344 / 344"},
            {"Mew Lv. 100\n3407340\nRa1kou Lv.100 335335", "Art1cuno 3O9/3O9 LV100\nSwamperl 344"},
            {"MEW RAIKOU ARTICUN0 SWAMPERT", "340", "335 309", "12 344 100"},
        }){
            const XdQuickSeen seen = xd_read_quick_battle(texts);
            check(
                seen.player == 1 && seen.enemy == 0 && seen.numbers == expected.numbers && seen.complete(),
                "read as " + seen.to_str() + ": " + texts[0]
            );
        }
        const XdQuickSeen two = xd_read_quick_battle({"MEWTWO 362 ENTEI 349 LATIOS 300 KANGASKHAN 350"});
        check(two.player == 0 && two.enemy == 3, "MEWTWO is not MEW, LATIOS is not LATIAS");
        const XdQuickSeen latias = xd_read_quick_battle({"JIRACHI 349 SUICUNE 325 LATIAS 300 GENGAR 250"});
        check(latias.player == 4 && latias.enemy == 4, "LATIAS");
        const XdQuickSeen unclear = xd_read_quick_battle({"JIRACHI 349 SUICUNE 325 LATI?S 300 290"});
        check(unclear.player == 4 && unclear.enemy == -1 && !unclear.complete(), "LATI?S can be both");
        check(!xd_read_quick_battle({"EASY NORMAL HARD ULTIMATE"}).complete(), "another screen");
        check(!xd_read_quick_battle({"DEOXYS 257 BLISSEY ZAPDOS 326 BLAZIKEN 281"}).complete(), "one HP is missing");
        return check.result();
    }
};


class Test_PokemonXdRng_Search : public UnitTest{
public:
    Test_PokemonXdRng_Search()
        : UnitTest("AIPlaysAll::PokemonXdRng - from the teams to the state")
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        Checks check;
        auto time = [&](const std::string& name, WallClock start){
            logger.log(
                name + ": " + std::to_string(std::chrono::duration_cast<Milliseconds>(current_time() - start).count()) + " ms"
            );
        };

        struct Search{
            std::vector<XdQuickSeen> rolls;
            std::vector<uint32_t> states;
        };
        //  The searches in the tests of xddb. Its database does not have all
        //  states: it gives two of the first four and three of the five. The others
        //  were checked with its own generator.
        const Search SEARCHES[] = {
            {
                {seen_of(2, 257, 648, 1, 326, 281), seen_of(4, 349, 325, 1, 336, 313)},
                {0x233F7EC1, 0x693F7EC1, 0xE23F7EC1, 0xF03F7EC1},
            },
            {
                {seen_of(2, 256, 650, 2, 327, 256), seen_of(0, 362, 349, 0, 320, 388)},
                {0x4D1FFF4D},
            },
            {
                {seen_of(1, 340, 335, 0, 309, 344), seen_of(1, 357, 321, 4, 289, 290)},
                {0x03297767, 0x19297767, 0x2F297767, 0x51297767, 0x9F297767},
            },
            {
                {seen_of(1, 340, 335, 0, 309, 344), seen_of(1, 357, 321, 4, 289, 290), seen_of(3, 347, 241, 1, 321, 293)},
                {0x1257DEF0},
            },
        };
        for (const Search& search : SEARCHES){
            const WallClock start = current_time();
            const OrreSeeds found = xd_find_states(search.rolls, 0);
            time("The lower 24 bits", start);
            check(found.complete && found.seeds == search.states, "the states for " + search.rolls[0].to_str());
        }

        //  Here a Pokemon was made again because it would have been shiny. Only the
        //  search in all 2^32 states finds that. This one is near the begin of it;
        //  complete, it takes 10 to 60 seconds.
        std::vector<XdQuickSeen> rare;
        uint32_t rare_state = 0x90CFF547;
        for (int c = 0; c < 3; c++){
            const XdQuickBattle battle = xd_quick_battle(rare_state);
            rare_state = battle.after;
            rare.emplace_back(seen_of(battle));
        }
        check(xd_find_states(rare, 0).seeds.empty(), "the short way does not find it");
        WallClock start = current_time();
        double last = 0;
        const OrreSeeds part_of_all = xd_find_states(rare, 0, XD_NO_TSV, true, [&](double part){
            check(part >= last && part <= 1, "it goes on");
            last = part;
            return part < 0.02;
        });
        time("A part of all 2^32 states", start);
        check(
            !part_of_all.complete && part_of_all.seeds == std::vector<uint32_t>{rare_state} && rare_state == 0x0606C45C,
            "all states"
        );

        //  Stopped halfway.
        start = current_time();
        check(!xd_find_states(SEARCHES[0].rolls, 0, XD_NO_TSV, true, [](double){ return false; }).complete, "it can be stopped");
        time("Stopped", start);
        bool thrown = false;
        try{
            xd_find_states(SEARCHES[0].rolls, 0, XD_NO_TSV, true, [](double) -> bool{ throw 1; });
        }catch (int){
            thrown = true;
        }
        check(thrown, "and by an exception");

        //  Games that go on, with things read wrong.
        std::mt19937 random(20261227);
        using Outcome = XdQuickTracker::Outcome;
        int most_rolls = 0;
        for (int game = 0; game < 5; game++){
            uint32_t state = (uint32_t)random();
            const uint32_t tsv = game % 3 == 2 ? (uint32_t)random() & 0xffff : XD_NO_TSV;
            XdQuickTracker tracker;
            int rolls = 0;
            while (!tracker.state() && rolls < 12){
                const XdQuickBattle battle = xd_quick_battle(state, tsv);
                state = battle.after;
                XdQuickSeen seen = seen_of(battle);
                if (game % 4 == 1 && rolls == 1){
                    seen.numbers[1] += 5;               //  One HP is read wrong.
                    std::sort(seen.numbers.begin(), seen.numbers.end());
                }
                if (game % 4 == 2){
                    seen.numbers = {250, 299, 310, 402};    //  Numbers of something else.
                    seen.numbers.insert(seen.numbers.end(), battle.hp.begin(), battle.hp.end());
                    std::sort(seen.numbers.begin(), seen.numbers.end());
                }
                if (game % 4 == 3 && rolls == 0){
                    seen.enemy = -1;                    //  A name was not read.
                }
                rolls++;
                tracker.add(seen);
            }
            check(tracker.state() == state, "game " + std::to_string(game) + ": the state is found");
            most_rolls = std::max(most_rolls, rolls);

            //  It follows, also with one HP that is read wrong.
            for (int c = 0; c < 20; c++){
                const XdQuickBattle battle = xd_quick_battle(state, tsv);
                state = battle.after;
                XdQuickSeen seen = seen_of(battle);
                if (c % 5 == 4){
                    seen.numbers[(size_t)c % 4] = 700;
                    std::sort(seen.numbers.begin(), seen.numbers.end());
                }
                const Outcome outcome = tracker.add(seen);
                check(
                    (outcome == Outcome::FITS || outcome == Outcome::SKIPPED) && tracker.state() == state,
                    "game " + std::to_string(game) + ": it follows"
                );
                check(c != 10 || tracker.add(seen) == Outcome::SAME, "the same teams once more");
            }
            //  One is not seen.
            state = xd_quick_battle(state, tsv).after;
            XdQuickBattle battle = xd_quick_battle(state, tsv);
            state = battle.after;
            check(tracker.add(seen_of(battle)) == Outcome::SKIPPED && tracker.state() == state, "one was missed");
            //  Something else moved it.
            state = (uint32_t)random();
            battle = xd_quick_battle(state, tsv);
            check(tracker.add(seen_of(battle)) == Outcome::LOST && !tracker.state(), "it is lost");
        }
        logger.log("Teams needed: " + std::to_string(most_rolls) + " at most");
        check(most_rolls <= 5, "it takes at most five teams: " + std::to_string(most_rolls));

        //  The TSV of the player, from the Pokemon that would have been shiny.
        XdQuickTracker tracker;
        tracker.moved_to(0xE83E76F5);
        check(tracker.add(seen_of(3, 328, 274, 1, 320, 316)) == Outcome::SKIPPED, "other HP than expected");
        check(tracker.state() == 0x27B193C8 && (tracker.tsv() ^ 28553) < 8, "and the TSV is known");
        return check.result();
    }
};


//  Does what the plan says, in the made-up menu of a game.
uint32_t follow(const XdMenuPlan& plan, uint32_t state, uint32_t tsv, double& seconds, const XdMenuCosts& costs, bool& allowed){
    bool in_quick = true;
    for (const XdMenuStep& step : plan.steps){
        for (uint32_t c = 0; c < step.times; c++){
            switch (step.action){
            case XdMenuAction::ROLL:
                allowed &= in_quick;
                state = xd_quick_battle(state, tsv).after;
                seconds += costs.roll;
                break;
            case XdMenuAction::LEAVE:
                allowed &= in_quick;
                in_quick = false;
                seconds += costs.leave;
                break;
            case XdMenuAction::ENTER:
                allowed &= !in_quick;
                in_quick = true;
                state = xd_enter_quick_battle(state, tsv);
                seconds += costs.enter;
                break;
            case XdMenuAction::RUMBLE_SAVE:
                allowed &= !in_quick;
                state = xd_rng_advance(state, 40);
                seconds += costs.rumble_save;
                break;
            case XdMenuAction::NAME_SCREEN:
                allowed &= !in_quick && costs.name_screens;
                state = xd_rng_advance(state, 2);
                seconds += costs.name_screen;
                break;
            }
        }
    }
    allowed &= !in_quick;
    return state;
}

class Test_PokemonXdRng_Plan : public UnitTest{
public:
    Test_PokemonXdRng_Plan()
        : UnitTest("AIPlaysAll::PokemonXdRng - counting to a state")
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        Checks check;
        std::mt19937 random(99);
        for (int game = 0; game < 12; game++){
            const uint32_t start = (uint32_t)random();
            const uint32_t tsv = game % 3 == 0 ? (uint32_t)random() & 0xffff : XD_NO_TSV;
            XdMenuCosts costs;
            costs.name_screens = game % 2 == 0;
            //  A Trainer ID, 1100 steps later. Or one state alone.
            const uint16_t wanted_id = (uint16_t)random();
            const uint32_t distance = game < 4 ? 30000 + (uint32_t)random() % 3000 : 0;
            const uint32_t only = xd_rng_advance(start, distance);
            auto wanted = [&](uint32_t state){
                return distance != 0 ? state == only : (xd_rng_advance(state, 1100) >> 16) == wanted_id;
            };
            const WallClock before = current_time();
            const std::optional<XdMenuPlan> plan = xd_plan_menus(start, wanted, costs, 24 * 3600, tsv);
            check(plan.has_value(), "there is a plan");
            if (!plan){
                continue;
            }
            double seconds = 0;
            bool allowed = true;
            const uint32_t end = follow(*plan, start, tsv, seconds, costs, allowed);
            check(end == plan->state && wanted(end), "it ends where it should");
            check(xd_rng_steps(start, end) == plan->distance, "so far away");
            check(allowed && std::abs(seconds - plan->cost) < 1, "in ways that exist, and it costs what it says");
            logger.log(
                std::to_string(plan->distance) + " steps: " + std::to_string(plan->count(XdMenuAction::ROLL)) + " rolls, "
                + std::to_string(plan->count(XdMenuAction::ENTER)) + " times in again, "
                + std::to_string(plan->count(XdMenuAction::RUMBLE_SAVE)) + " saves, "
                + std::to_string(plan->count(XdMenuAction::NAME_SCREEN)) + " name screens, cost "
                + std::to_string((int)plan->cost) + ". Calculated in "
                + std::to_string(std::chrono::duration_cast<Milliseconds>(current_time() - before).count()) + " ms"
            );

            //  No way without going in again is cheaper.
            uint32_t rolled = start;
            for (double cost = costs.leave; cost < plan->cost; cost += costs.roll, rolled = xd_quick_battle(rolled, tsv).after){
                uint32_t saved = rolled;
                for (double saves = cost; saves < plan->cost - 0.5; saves += costs.rumble_save, saved = xd_rng_advance(saved, 40)){
                    uint32_t named = saved;
                    for (double names = saves; names < plan->cost - 0.5; names += costs.name_screen, named = xd_rng_advance(named, 2)){
                        check(!wanted(named), "a cheaper way was missed");
                        if (!costs.name_screens){
                            break;
                        }
                    }
                }
            }
        }

        //  A state that is there already, and one that never comes.
        XdMenuCosts costs;
        const std::optional<XdMenuPlan> here = xd_plan_menus(5, [](uint32_t state){ return state == 5; }, costs, 1000);
        check(here && here->steps.size() == 1 && here->steps[0].action == XdMenuAction::LEAVE, "only leave");
        const WallClock before = current_time();
        check(!xd_plan_menus(5, [](uint32_t){ return false; }, costs, 3600), "never within an hour");
        logger.log(
            "An hour of rolls: calculated in "
            + std::to_string(std::chrono::duration_cast<Milliseconds>(current_time() - before).count()) + " ms"
        );
        check(!xd_plan_menus(5, [](uint32_t){ return false; }, costs, 1e6, XD_NO_TSV, [](double){ return false; }), "stopped");
        return check.result();
    }
};


class Test_PokemonXdRng_Targets : public UnitTest{
public:
    Test_PokemonXdRng_Targets()
        : UnitTest("AIPlaysAll::PokemonXdRng - Shadow Pokemon, gifts and new games")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Checks check;
        const std::vector<XdShadow>& shadows = xd_shadows();
        check(shadows.size() == 83, "all 83 Shadow Pokemon: " + std::to_string(shadows.size()));

        struct Made{
            const char* name;
            uint32_t state;
            uint32_t tsv;
            bool others_seen;
            uint32_t pid;
            XdStats ivs;
        };
        for (const Made& made : {
            Made
            {"Zapdos",    0x604DB56E, XD_NO_TSV, true,  0x3F3C705E, {{30, 31, 31, 30, 31, 31}}},
            {"Zapdos",    0xD4E241C7, XD_NO_TSV, true,  0x3F3C705E, {{30, 31, 31, 30, 31, 31}}},
            {"Zapdos",    0x37E1798A, XD_NO_TSV, true,  0x3F3C705E, {{30, 31, 31, 30, 31, 31}}},
            {"Articuno",  0xE06758FD, XD_NO_TSV, false, 0xC351DEF2, {{31, 31, 31, 31, 31, 31}}},
            {"Articuno",  0xF9B0EF42, XD_NO_TSV, false, 0xC351DEF2, {{31, 31, 31, 31, 31, 31}}},
            {"Articuno",  0x68031769, XD_NO_TSV, false, 0xC351DEF2, {{31, 31, 31, 31, 31, 31}}},
            {"Dragonite", 0x00F402D5, XD_NO_TSV, false, 0xB1961329, {{31, 31, 31, 4, 31, 31}}},
            {"Dragonite", 0xBBCAB518, XD_NO_TSV, false, 0xB1961329, {{31, 31, 31, 4, 31, 31}}},
            {"Dragonite", 0x6F0240B9, XD_NO_TSV, false, 0xB1961329, {{31, 31, 31, 4, 31, 31}}},
            {"Ralts",     0x0671D11D, XD_NO_TSV, false, 0x9D8707EB, {{31, 0, 31, 31, 31, 31}}},
            {"Ralts",     0x0671D11D, 39528,     false, 0xED1D5D5B, {{31, 0, 31, 31, 31, 31}}},
        }){
            const auto shadow = std::find_if(shadows.begin(), shadows.end(), [&](const XdShadow& x){
                return std::string(x.name) == made.name;
            });
            const XdPokemon pokemon = xd_shadow_pokemon(*shadow, made.state, made.tsv, made.others_seen);
            check(
                pokemon.pid == made.pid && pokemon.ivs == made.ivs,
                std::string(made.name) + " after " + hex(made.state) + ": " + hex(pokemon.pid) + " " + pokemon.to_str()
            );
        }

        //  New games of players: the ID, the Secret ID, the PID and the IVs.
        struct Game{
            uint32_t state;
            uint16_t trainer_id;
            uint16_t secret_id;
            uint32_t pid;
            XdStats ivs;
        };
        for (const Game& game : {
            Game
            {0x2E1AAE52, 11802, 38682, 0x43FEFAFE, {{29, 0, 25, 29, 31, 31}}},
            {0xE7BFCA5F, 59327, 39365, 0x4615386A, {{18, 0, 25, 31, 23, 31}}},
            {0x3B27D8BE, 15143, 28283, 0xD5F080AE, {{30, 0, 8, 31, 22, 30}}},
        }){
            const XdEevee eevee = xd_new_game(game.state);
            check(
                eevee.trainer_id == game.trainer_id && eevee.secret_id == game.secret_id && eevee.pid == game.pid &&
                eevee.ivs == game.ivs && eevee.shiny,
                "the new game with ID " + std::to_string(game.trainer_id)
            );
        }

        //  What is wanted.
        XdWanted wanted;
        const XdEevee eevee = xd_new_game(0x2E1AAE52);
        check(wanted.fits(eevee), "everything");
        wanted.shiny = true;
        wanted.nature = xd_read_nature("Calm");
        wanted.least_ivs = {{29, 0, 20, 0, 0, 31}};
        wanted.trainer_ids = {{1, 1}, {11800, 11810}};
        check(wanted.fits(eevee), "and this one exactly");
        wanted.least_ivs[1] = 1;
        check(!wanted.fits(eevee), "an IV is too low");
        wanted.least_ivs[1] = 0;
        wanted.trainer_ids = {{11803, 11810}};
        check(!wanted.fits(eevee), "another ID");

        //  As it is typed.
        using Ranges = std::vector<std::pair<uint16_t, uint16_t>>;
        check(xd_parse_ids(" 12345, 7; 100 - 200 ") == Ranges{{12345, 12345}, {7, 7}, {100, 200}}, "a list of IDs");
        check(xd_parse_ids("") == Ranges{}, "no ID");
        for (const char* wrong : {"70000", "12a", "5-", "9-5", "1 2", "-3", "123456789012345"}){
            check(!xd_parse_ids(wrong), std::string("no list: ") + wrong);
        }
        check(xd_parse_ivs("20/0/ 20/25/20/31") == XdStats{{20, 0, 20, 25, 20, 31}}, "IVs");
        check(xd_parse_ivs(" ") == XdStats{}, "no IVs");
        for (const char* wrong : {"20/0/20/25/20", "20/0/20/25/20/32", "20/0/20/25/20/31/1", "x"}){
            check(!xd_parse_ivs(wrong), std::string("no IVs: ") + wrong);
        }
        check(xd_parse_tsv("11802/38682") == (uint32_t)(11802 ^ 38682), "the TSV");
        check(xd_parse_tsv("") == XD_NO_TSV && !xd_parse_tsv("11802"), "no TSV");

        //  What the game does by itself.
        std::mt19937 random(3);
        int found = 0;
        for (int c = 0; c < 50; c++){
            const uint32_t menu = (uint32_t)random();
            const int64_t off = (int64_t)(random() % 201) - 100;
            const XdEevee came = xd_new_game(xd_rng_advance(menu, (uint32_t)(1003 + off)));
            found += xd_steps_off(menu, 1003, came.trainer_id, came.nature, 2000) == off;
        }
        check(found == 50, "the steps are found again: " + std::to_string(found));
        check(!xd_steps_off(5, 1003, xd_new_game(5).trainer_id, -1, 10), "nothing in that range");

        //  A gift: a new game has the same numbers after the two IDs.
        for (const XdGift& gift : xd_gifts()){
            const XdPokemon pokemon = xd_gift_pokemon(gift, xd_rng_advance(0x2E1AAE52, 3 - gift.skip));
            check(pokemon.pid == 0x43FEFAFE && pokemon.ivs == eevee.ivs, std::string("the numbers of ") + gift.name);
        }
        return check.result();
    }
};

}   //  namespace

void add_tests_PokemonXdRng(UnitTestDatabase& database){
    database.add<Test_PokemonXdRng_QuickBattle>();
    database.add<Test_PokemonXdRng_Search>();
    database.add<Test_PokemonXdRng_Plan>();
    database.add<Test_PokemonXdRng_Targets>();
}



}
}
