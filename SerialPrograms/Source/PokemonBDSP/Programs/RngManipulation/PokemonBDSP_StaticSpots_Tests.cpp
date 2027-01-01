/*  BDSP Static Spots Tests
 *
 *  From: AIPlaysAll
 *
 *  The blinks here are made up from the game's rules as the RNG programs know them.
 *  They are not from a console.
 *
 */

#include <stddef.h>
#include <stdint.h>
#include <algorithm>
#include <cmath>
#include <format>
#include <optional>
#include <set>
#include <string>
#include <vector>
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "Pokemon/Pokemon_BdspRng.h"
#include "Pokemon/Pokemon_Xorshift128.h"
#include "PokemonBDSP/Rng/PokemonBDSP_BlinkModel.h"
#include "PokemonBDSP/Rng/PokemonBDSP_PokemonStateReidentifier.h"
#include "PokemonBDSP/Rng/PokemonBDSP_RngCalibration.h"
#include "PokemonBDSP/Rng/PokemonBDSP_RngDatabases.h"
#include "PokemonBDSP/Rng/PokemonBDSP_RngTargets.h"
#include "PokemonBDSP_StaticEncounters.h"
#include "PokemonBDSP_StaticSpotOption.h"
#include "PokemonBDSP_StaticSpots.h"
#include "PokemonBDSP_StaticSpots_Tests.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{

using namespace Pokemon;
using namespace std::chrono_literals;


namespace{


const Xorshift128State STATE(0xC9B47572, 0xA33E9DD3, 0x233B508B, 0x67023DE1);


//  Every target can be made, reached and pressed for.
class Test_Table : public UnitTest{
public:
    Test_Table()
        : UnitTest("PokemonBDSP::StaticSpots - Table")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::set<std::string> seen;
        for (const StaticSpot& spot : static_spots()){
            const std::string slug = spot.target_slug;
            if (!seen.insert(slug).second){
                return slug + " is there twice.";
            }
            if (static_encounter(slug) != nullptr){
                return slug + " already has an encounter of its own.";
            }
            if (static_spot(slug) != &spot){
                return slug + " is not found by its slug.";
            }

            //  Throws if there is none.
            const BdspStaticTemplate& pokemon = bdsp_rng_target_info(slug).pokemon;
            if (pokemon.species != slug || pokemon.shiny_locked){
                return slug + " has no template that can be shiny.";
            }
            if (pokemon.roamer != spot.roams){
                return slug + ": the template and the spot differ on whether it roams.";
            }
            if (spot.start_advances < 84 || spot.start_advances > 104){
                return slug + ": " + std::to_string(spot.start_advances) + " advances after the press is not in the range known.";
            }
            if (spot.slate() && pokemon.level != 70){
                return slug + ": the Pokemon of Ramanas Park are level 70.";
            }
            if (spot.slate() && !spot.blinks){
                return slug + ": the Pokemon of Ramanas Park blink.";
            }

            StaticEncounter encounter = static_spot_encounter(spot, spot.walk);
            if (encounter.target_slug != slug || encounter.interaction != StaticInteraction::TurnAndTalk){
                return slug + ": the encounter is not this spot's.";
            }
            if (encounter.humanoids != 1 || encounter.pokemon != (spot.blinks ? 1 : 0)){
                return slug + ": the wrong number blinks there.";
            }
            if (encounter.start_advances != spot.start_advances){
                return slug + ": the encounter has other advances.";
            }
            //  Room for the dialogue box and each A press, at 1.5 s each.
            if (encounter.interact_ahead_seconds < 3 + 1.5 * spot.walk.presses){
                return slug + ": no time for the presses.";
            }
            //  The way in ends facing the camera, or the player's eye can't be seen.
            if (encounter.walk_to_pokemon.empty() || encounter.walk_to_pokemon.back().direction != DPAD_DOWN){
                return slug + ": the walk does not end facing the camera.";
            }
            if (spot.eye_box_measured()){
                const ImageFloatBox& box = spot.eye_box;
                if (box.x < 0.4 || box.x + box.width > 0.6 || box.y < 0.4 || box.y + box.height > 0.9){
                    return slug + ": the eye box is not on the player.";
                }
            }
        }
        for (const char* slug : {"articuno", "groudon", "giratina", "rotom", "cresselia"}){
            if (seen.count(slug) == 0){
                return std::string(slug) + " is missing.";
            }
        }
        if (static_spot("azelf") != nullptr || static_spot("nothing") != nullptr){
            return "A spot was found for a target without one.";
        }
        return true;
    }
};


//  What the user sets reaches the encounter, and only where it can be set.
class Test_Walk : public UnitTest{
public:
    Test_Walk()
        : UnitTest("PokemonBDSP::StaticSpots - Walk")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        const StaticSpot& giratina = *static_spot("giratina");
        const StaticSpot& groudon = *static_spot("groudon");

        StaticSpotOption option;
        option.show_for(&giratina);
        option.set_walk(giratina.walk);
        StaticSpotWalk walk = option.walk(giratina);
        if (walk.entrance != giratina.walk.entrance || walk.walk_milliseconds != giratina.walk.walk_milliseconds
            || walk.toward_pokemon != giratina.walk.toward_pokemon || walk.presses != giratina.walk.presses
        ){
            return "The options don't start with the spot's walk.";
        }

        //  Like Azelf's cave: up, then a step to the right.
        option.ENTRANCE.set(StaticEntrance::WalkUp);
        option.WALK_MILLISECONDS.set(4000);
        option.TOWARD_POKEMON.set(DPAD_RIGHT);
        option.PRESSES.set(3);
        option.HUMANOIDS.set(2);
        walk = option.walk(giratina);
        StaticEncounter encounter = static_spot_encounter(giratina, walk);
        const std::vector<StaticEncounterStep>& steps = encounter.walk_to_pokemon;
        if (steps.size() != 3 || steps[0].direction != DPAD_UP || steps[0].hold != 4000ms
            || steps[1].direction != DPAD_RIGHT || steps[2].direction != DPAD_DOWN
        ){
            return "Up, right and facing the camera did not come out.";
        }
        if (encounter.humanoids != 2 || encounter.interact_ahead_seconds != static_spot_ahead_seconds(3)){
            return "The people or the presses were not used.";
        }

        //  Below the player, the camera already shows the eye.
        option.ENTRANCE.set(StaticEntrance::WalkDown);
        option.TOWARD_POKEMON.set(DPAD_DOWN);
        encounter = static_spot_encounter(giratina, option.walk(giratina));
        if (steps.size() != 1 || steps[0].direction != DPAD_DOWN){
            return "Walking down should be one step.";
        }

        //  The options say nothing about a slate's room.
        walk = option.walk(groudon);
        if (walk.entrance != StaticEntrance::Slate || walk.presses != 1 || walk.walk_milliseconds != 2200){
            return "The options changed a slate's walk.";
        }
        option.set_walk(groudon.walk);
        if (option.walk(giratina).entrance != StaticEntrance::WalkDown){
            return "A slate changed the options.";
        }
        return true;
    }
};


//  A seed is only worth the slate if a wanted Pokemon comes after the walk, and not too late.
class Test_TargetAfterWalk : public UnitTest{
public:
    Test_TargetAfterWalk()
        : UnitTest("PokemonBDSP::StaticSpots - TargetAfterWalk")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        const BdspStaticTemplate& latios = bdsp_rng_target_info("latios").pokemon;
        TargetSearch search = [&](const Xorshift128State& state, uint64_t from, uint64_t to){
            std::vector<uint64_t> found;
            BdspStaticSearcher searcher(state, latios, 0);
            for (const BdspRngHit& hit : searcher.scan(
                from, to, [](const BdspPokemonResult& made){ return made.shiny != BdspShiny::None; }
            )){
                found.emplace_back(hit.advances);
            }
            return found;
        };
        const std::vector<uint64_t> shinies = search(STATE, 0, 60000);
        if (shinies.size() < 3){
            return "Too few shinies to test with.";
        }

        //  Just in time for the first one, then just too late for it.
        uint64_t in_time = shinies[0] > STATIC_SPOT_WALK_ADVANCES ? shinies[0] - STATIC_SPOT_WALK_ADVANCES : 0;
        std::optional<uint64_t> target = first_target_after_walk(search, STATE, in_time, 60000);
        if (!target || *target != shinies[0]){
            return "The first shiny was not picked with just enough time.";
        }
        target = first_target_after_walk(search, STATE, shinies[0], 60000);
        size_t next = 1;
        while (next < shinies.size() && shinies[next] < shinies[0] + STATIC_SPOT_WALK_ADVANCES){
            next++;
        }
        if (next >= shinies.size() || !target || *target != shinies[next]){
            return "The next shiny was not picked once the first is too soon.";
        }
        uint64_t reach = shinies[next] - shinies[0] - STATIC_SPOT_WALK_ADVANCES;
        if (!first_target_after_walk(search, STATE, shinies[0], reach)){
            return "The last advance within reach was left out.";
        }
        if (first_target_after_walk(search, STATE, shinies[0], reach - 1)){
            return "A shiny out of reach was picked.";
        }
        return true;
    }
};


//  A slate for several Pokemon: they come out of the same rolls,
//  and the stats tell which one came.
class Test_SameSlate : public UnitTest{
public:
    Test_SameSlate()
        : UnitTest("PokemonBDSP::StaticSpots - SameSlate")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        for (const StaticSpot& spot : static_spots()){
            const std::vector<std::string>& slate = spot.same_slate;
            if (std::find(slate.begin(), slate.end(), spot.target_slug) == slate.end()){
                return std::string(spot.target_slug) + " is not on its own slate.";
            }
            for (const std::string& slug : slate){
                const StaticSpot* other = static_spot(slug);
                if (other == nullptr || other->same_slate != slate || !(slate.size() == 1 || other->slate())
                    || other->start_advances != spot.start_advances
                ){
                    return slug + " does not fit " + spot.target_slug + "'s slate.";
                }
            }
        }

        size_t told_apart = 0;
        size_t tried = 0;
        for (const char* wanted : {"articuno", "raikou", "regirock", "latias"}){
            const StaticSpot& spot = *static_spot(wanted);
            BdspStaticSearcher first(STATE, bdsp_rng_target_info(wanted).pokemon, 0);
            for (const std::string& slug : spot.same_slate){
                const BdspStaticTemplate& pokemon = bdsp_rng_target_info(slug).pokemon;
                BdspStaticSearcher searcher(STATE, pokemon, 0);
                for (uint64_t advance = 1000; advance < 1040; advance++){
                    BdspPokemonResult made = searcher.generate(advance);
                    BdspPokemonResult same = first.generate(advance);
                    if (made.shiny != same.shiny || made.nature != same.nature || made.ivs.hp != same.ivs.hp
                        || made.ivs.speed != same.ivs.speed || made.pid != same.pid
                    ){
                        return slug + " is not made from the same rolls as " + wanted + ".";
                    }

                    //  What the summary shows after a miss by "advance - 1020".
                    BdspObservedPokemon observed;
                    observed.nature = bdsp_nature_to_checker_value(made.nature);
                    observed.gender = made.gender;
                    observed.gender_known = true;
                    observed.stats = bdsp_expected_stats(made, bdsp_species_stats(slug).base_stats, pokemon.level);
                    std::string met = static_spot_species_met(
                        spot, wanted, STATE, 1020, 40, observed, BDSP_NO_SYNCHRONIZE
                    );
                    tried++;
                    told_apart += met == slug;
                }
            }
        }
        //  The stats of one could fit another one at some advance nearby, but hardly ever.
        if (told_apart * 100 < tried * 99){
            return std::format("Only {} of {} were told apart.", told_apart, tried);
        }
        return true;
    }
};


//  The Mystery Space, made up: the player rolls once a tick, and the Pokemon each time it blinks.
struct MadeUpRoom{
    //  When each roll happens, in seconds, and whether it is a blink of the player.
    struct Roll{
        double seconds;
        bool player;
        bool blink;
    };
    std::vector<Roll> rolls;
    uint64_t first_advance = 0;     //  of rolls[0]

    MadeUpRoom(uint64_t start_advance, double tick_seconds, double first_pokemon_blink, double duration)
        : first_advance(start_advance)
    {
        Xorshift128 rng(STATE);
        rng.advance(start_advance);
        uint64_t tick = 0;
        double pokemon = first_pokemon_blink;
        while (true){
            double player = (double)tick * tick_seconds;
            if (std::min(player, pokemon) > duration){
                break;
            }
            uint32_t roll = rng.next();
            if (pokemon <= player){
                rolls.push_back({pokemon, false, false});
                pokemon += bdsp_pokemon_blink_interval(roll);
            }else{
                rolls.push_back({player, true, humanoid_blinks(roll)});
                tick++;
            }
        }
    }

    //  How many rolls of the RNG were taken by then, counted from STATE.
    uint64_t advances_at(double seconds) const{
        uint64_t count = 0;
        for (const Roll& roll : rolls){
            count += roll.seconds <= seconds;
        }
        return first_advance + count;
    }
};


//  From the slate to the last A press: find the state from the player's blinks in the room,
//  plan the press for a target, and see on which advance the Pokemon is made.
class Test_WholeAttempt : public UnitTest{
public:
    Test_WholeAttempt()
        : UnitTest("PokemonBDSP::StaticSpots - WholeAttempt")
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        size_t rooms = 0;
        size_t sure = 0;
        size_t sure_hits = 0;
        size_t hits = 0;
        for (const char* slug : {"latios", "groudon", "giratina"}){
            const StaticSpot& spot = *static_spot(slug);
            const StaticEncounter encounter = static_spot_encounter(spot, spot.walk);
            for (uint64_t room_number = 0; room_number < 20; room_number++){
                //  The walk took a different number of advances in each room.
                uint64_t outside = 3000 + 517 * room_number;
                uint64_t start = outside + 60 + 7 * room_number;
                double first_blink = 0.3 + 0.55 * (double)room_number;
                MadeUpRoom room(start, BDSP_HUMANOID_TICK_SECONDS, first_blink, 400);

                //  A target made about 150 s after the player got there.
                double aim_seconds = 150 + (double)room_number;
                uint64_t rolls_wanted = room.advances_at(aim_seconds);
                uint64_t target = rolls_wanted + spot.start_advances;

                //  The blinks are watched until the menu is closed for the talk, or a little earlier.
                double watched = aim_seconds - encounter.interact_ahead_seconds - 1;
                PokemonReidentifyRequest request;
                request.base_state = STATE;
                request.search_min = outside;
                request.search_max = outside + 5000;
                request.model.humanoids = encounter.humanoids;
                request.model.pokemon = encounter.pokemon;
                PokemonBlinkEye eye;
                double zero = -1;
                for (const MadeUpRoom::Roll& roll : room.rolls){
                    if (roll.blink && roll.seconds < watched){
                        if (zero < 0){
                            zero = roll.seconds;
                        }
                        eye.blink_ticks.emplace_back(
                            (uint64_t)std::llround((roll.seconds - zero) / BDSP_HUMANOID_TICK_SECONDS)
                        );
                    }
                }
                request.ticks = eye.blink_ticks.back() + 1;
                request.eyes.emplace_back(std::move(eye));

                rooms++;
                PokemonReidentifyResult placed = reidentify_advances_with_pokemon(request);
                if (!placed.success){
                    return std::format("{}, room {}: the state was not found: {}.", slug, room_number, placed.failure_reason);
                }
                //  One of the ways the Pokemon's blinks could go is the true one.
                bool true_one = false;
                for (const PokemonBlinkGuess& guess : placed.guesses){
                    double last_tick = zero + (double)(guess.next_tick - 1) * BDSP_HUMANOID_TICK_SECONDS;
                    true_one |= guess.next_advance == room.advances_at(last_tick + 0.001);
                }
                if (!true_one){
                    return std::format("{}, room {}: the state was found in the wrong place.", slug, room_number);
                }

                PokemonBlinkMoment moment;
                bool cut_short = false;
                double from = watched - zero + encounter.interact_ahead_seconds + encounter.battle_gap_seconds;
                if (!pick_pokemon_blink_moment(
                    request.base_state, request.model, placed.guesses, target - encounter.start_advances,
                    from, from + 20, 0.1, moment, 20000, &cut_short, encounter.battle_gap_spread_seconds
                )){
                    return std::format("{}, room {}: too many guesses.", slug, room_number);
                }
                if (!moment.found){
                    continue;
                }
                //  The game takes the rolls "battle_gap_seconds" after the press, and makes the Pokemon from there.
                double press = zero + moment.seconds - encounter.battle_gap_seconds;
                uint64_t made = room.advances_at(press + encounter.battle_gap_seconds) + spot.start_advances;
                bool hit = made == target;
                hits += hit;
                if (moment.odds > 0.95){
                    sure++;
                    sure_hits += hit;
                }
            }
        }
        logger.log(std::format(
            "{} rooms: {} hits, and {} of the {} presses with more than 95% odds.", rooms, hits, sure_hits, sure
        ));
        if (sure < rooms / 3){
            return std::format("Only {} of {} presses had good odds.", sure, rooms);
        }
        if (sure_hits != sure){
            return std::format("Only {} of {} presses with good odds hit.", sure_hits, sure);
        }
        if (hits * 10 < rooms * 7){
            return std::format("Only {} of {} rooms hit.", hits, rooms);
        }
        return true;
    }
};


//  A roamer is made long before it is met, so a lead with Synchronize changes its nature and nothing else.
class Test_RoamerSynchronize : public UnitTest{
public:
    Test_RoamerSynchronize()
        : UnitTest("PokemonBDSP::StaticSpots - RoamerSynchronize")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        const uint8_t NATURE = 3;
        for (const char* slug : {"mesprit", "cresselia"}){
            const BdspStaticTemplate& pokemon = bdsp_rng_target_info(slug).pokemon;
            if (!pokemon.roamer){
                return std::string(slug) + " should roam.";
            }
            Xorshift128 rng(STATE);
            for (size_t advance = 0; advance < 200; advance++, rng.next()){
                BdspPokemonResult alone = bdsp_generate_roamer(rng, pokemon, 0);
                BdspPokemonResult led = bdsp_generate_roamer(rng, pokemon, 0, NATURE);
                if (led.nature != NATURE){
                    return std::format("{}, advance {}: Synchronize did not set the nature.", slug, advance);
                }
                if (led.ec != alone.ec || led.pid != alone.pid || led.shiny != alone.shiny
                    || led.ivs.to_string() != alone.ivs.to_string()
                    || led.ability != alone.ability || led.gender != alone.gender
                ){
                    return std::format("{}, advance {}: Synchronize changed more than the nature.", slug, advance);
                }
                if (led.height != alone.height || led.weight != alone.weight){
                    return std::format(
                        "{}, advance {}: height {} and weight {} with Synchronize, {} and {} without.",
                        slug, advance, led.height, led.weight, alone.height, alone.weight
                    );
                }
            }
        }
        return true;
    }
};


}  //  namespace


void add_tests_StaticSpots(UnitTestDatabase& database){
    database.add<Test_Table>();
    database.add<Test_Walk>();
    database.add<Test_TargetAfterWalk>();
    database.add<Test_SameSlate>();
    database.add<Test_WholeAttempt>();
    database.add<Test_RoamerSynchronize>();
}


}
}
}
