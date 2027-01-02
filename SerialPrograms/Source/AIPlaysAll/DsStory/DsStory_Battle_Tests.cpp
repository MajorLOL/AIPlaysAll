/*  AIPlaysAll Auto Story of the DS games: tests of the battles
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Three things: the rules of the game against numbers that were worked out by
 *  hand, what is chosen in battles that were set up for it, and whole battles
 *  against a made-up game. That one has the menus of the real one, with their
 *  delays and questions, writes the same memory (DsStory_PretendMemory), and
 *  does things wrong on purpose. The real driver plays it to the end.
 *
 */

#include <stddef.h>
#include <stdint.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <deque>
#include <functional>
#include <iterator>
#include <optional>
#include <random>
#include <string>
#include <utility>
#include <vector>
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "DsStory_Battle.h"
#include "DsStory_BattleChoice.h"
#include "DsStory_BattleData.h"
#include "DsStory_Memory_Layout.h"
#include "DsStory_PretendMemory.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace DsStory{

namespace{


class Failures{
public:
    explicit Failures(const Gen4Layout& the_game = gen4_layouts()[0]) : game(the_game){}

    //  The game that is played.
    const Gen4Layout& game;

    void check(bool ok, const std::string& what){
        if (!ok){
            m_text += m_where + what + "\n";
        }
    }
    template <typename Type>
    void equal(const Type& is, const Type& wanted, const std::string& what){
        check(is == wanted, what + ": " + std::to_string(is) + " instead of " + std::to_string(wanted));
    }
    void at(const std::string& where){
        m_where = where.empty() ? "" : where + ": ";
    }
    UnitTestResult result() const{
        if (m_text.empty()){
            return true;
        }
        return m_text;
    }

private:
    std::string m_where;
    std::string m_text;
};


//  Species and moves by the game's numbers.
constexpr uint16_t GEODUDE = 74;
constexpr uint16_t SCYTHER = 123;
constexpr uint16_t SHEDINJA = 292;
constexpr uint16_t TURTWIG = 387;
constexpr uint16_t CHIMCHAR = 390;
constexpr uint16_t MONFERNO = 391;
constexpr uint16_t INFERNAPE = 392;
constexpr uint16_t PIPLUP = 393;
constexpr uint16_t STARLY = 396;
constexpr uint16_t BIDOOF = 399;
constexpr uint16_t BIBAREL = 400;
constexpr uint16_t SHINX = 403;
constexpr uint16_t LUXIO = 404;
constexpr uint16_t BRONZOR = 436;
constexpr uint16_t GARCHOMP = 445;
constexpr uint16_t GLACEON = 471;

constexpr uint16_t SCRATCH = 10;
constexpr uint16_t CUT = 15;
constexpr uint16_t TACKLE = 33;
constexpr uint16_t LEER = 43;
constexpr uint16_t GROWL = 45;
constexpr uint16_t EMBER = 52;
constexpr uint16_t FLAMETHROWER = 53;
constexpr uint16_t SURF = 57;
constexpr uint16_t HYPER_BEAM = 63;
constexpr uint16_t THUNDERBOLT = 85;
constexpr uint16_t EARTHQUAKE = 89;
constexpr uint16_t NIGHT_SHADE = 101;
constexpr uint16_t SELF_DESTRUCT = 120;
constexpr uint16_t FURY_SWIPES = 154;
constexpr uint16_t ROCK_SLIDE = 157;
constexpr uint16_t SUPER_FANG = 162;
constexpr uint16_t FLAME_WHEEL = 172;
constexpr uint16_t MACH_PUNCH = 183;
constexpr uint16_t TAUNT = 269;
constexpr uint16_t AERIAL_ACE = 332;
constexpr uint16_t CLOSE_COMBAT = 370;
constexpr uint16_t ICE_FANG = 423;
constexpr uint16_t ICE_BEAM = 58;
constexpr uint16_t BLIZZARD = 59;
constexpr uint16_t DRILL_PECK = 65;
constexpr uint16_t FLASH_CANNON = 430;


//  One with IVs of 15, a nature that changes nothing, full HP and all PP.
Pokemon pokemon_of(uint16_t species, int level, const std::vector<uint16_t>& moves){
    Pokemon pokemon;
    pokemon.species = species;
    pokemon.personality = (uint32_t)species * 25 * 256;
    pokemon.trainer_id = 0x12345678;
    pokemon.level = (uint8_t)level;
    pokemon.ability = species_facts(species).abilities[0];
    pokemon.experience = experience_for(species_facts(species).growth, level);
    pokemon.friendship = 70;
    pokemon.ivs.fill(15);
    const std::array<uint16_t, 6> stats = stats_of(base_stats(species, 0), level, pokemon.ivs, pokemon.nature());
    pokemon.max_hp = stats[0];
    pokemon.hp = stats[0];
    std::copy(stats.begin() + 1, stats.end(), pokemon.stats.begin());
    for (size_t c = 0; c < moves.size() && c < 4; c++){
        pokemon.moves[c] = MoveSlot{moves[c], move_facts(moves[c]).pp, 0};
    }
    return pokemon;
}

BattleState battle_of(const std::vector<Pokemon>& own, const std::vector<Pokemon>& enemies, BattleKind kind = BattleKind::TRAINER){
    BattleState state;
    state.phase = BattlePhase::RUNNING;
    state.kind = kind;
    state.cannot_run = kind == BattleKind::TRAINER;
    state.trainers[1] = kind == BattleKind::TRAINER ? 246 : 0;
    state.parties[0] = own;
    state.parties[1] = enemies;
    state.battlers.emplace_back(battler_of(own[0], 0, 0));
    state.battlers.emplace_back(battler_of(enemies[0], 1, 0));
    state.ask = BattleAsk::COMMAND;
    return state;
}
BattleState doubles_of(const std::vector<Pokemon>& own, const std::vector<Pokemon>& enemies, bool partner){
    BattleState state = battle_of(own, enemies);
    state.doubles = true;
    state.has_partner = partner;
    state.parties[2] = own;
    state.parties[3] = enemies;
    if (partner){
        state.parties[0] = {own[0]};
        state.parties[2] = {own[1]};
    }
    state.battlers.emplace_back(battler_of(own[1], 2, partner ? 0 : 1));
    state.battlers.emplace_back(battler_of(enemies[1], 3, 1));
    return state;
}

Bag bag_of(const std::vector<ItemStack>& stacks){
    Bag bag;
    for (const ItemStack& stack : stacks){
        const uint8_t pockets = item_facts(stack.item).pockets;
        const Pocket pocket =
            (pockets & ItemFacts::POCKET_BALLS) != 0 ? Pocket::BALLS :
            (pockets & ItemFacts::POCKET_BATTLE) != 0 ? Pocket::BATTLE_ITEMS : Pocket::MEDICINE;
        bag[pocket].emplace_back(stack);
    }
    return bag;
}


//
//  The rules
//

//  The least and the most damage of one hit.
std::pair<int, int> damage_of(const BattleState& state, Strike hit){
    hit.roll = 15;
    const int least = strike(state, hit).damage;
    hit.roll = 0;
    return {least, strike(state, hit).damage};
}

class Test_Rules : public UnitTest{
public:
    Test_Rules()
        : UnitTest("AIPlaysAll::DsStoryBattle: damage, chances and stats by the rules")
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        Failures failures;
        damage(failures);
        chances(failures);
        numbers(failures);
        return failures.result();
    }

private:
    static void damage(Failures& failures){
        auto expect = [&](const std::pair<int, int>& is, int least, int most, const std::string& what){
            failures.check(is.first == least && is.second == most,
                what + ": " + std::to_string(is.first) + " to " + std::to_string(is.second) + " instead of " + std::to_string(least) + " to " + std::to_string(most));
        };

        //  The well-known example: Glaceon (level 75, Attack 123) uses Ice Fang
        //  against Garchomp (Defense 163): 168 to 196.
        //  32 * 65 * 123 / 163 / 50 + 2 = 33; x 85% = 28; x 1.5 = 42; x 4 = 168.
        BattleState state = battle_of({pokemon_of(GLACEON, 75, {ICE_FANG, SCRATCH})}, {pokemon_of(GARCHOMP, 78, {TACKLE})});
        ice_fang(state, expect);
        state = battle_of({pokemon_of(INFERNAPE, 50, {FLAMETHROWER})}, {pokemon_of(BIDOOF, 50, {TACKLE})});
        flamethrower(state, expect);
        abilities(failures, state, expect);
    }

    template <typename Expect>
    static void ice_fang(BattleState& state, const Expect& expect){
        Battler& own = state.battlers[0];
        Battler& enemy = state.battlers[1];
        own.stats[0] = 123;
        enemy.stats[1] = 163;
        enemy.ability = 0;
        Strike hit;
        hit.user = &own;
        hit.target = &enemy;
        hit.move = ICE_FANG;
        expect(damage_of(state, hit), 168, 196, "Ice Fang");
        //  33 * 2 = 66; x 85% = 56; 84; 336. 66; 99; 396.
        hit.critical = true;
        expect(damage_of(state, hit), 336, 396, "a critical Ice Fang");
        //  A critical hit ignores that the Defense went up, and that the own
        //  Attack went down.
        enemy.stages[(size_t)Stage::DEFENSE] = 2;
        own.stages[(size_t)Stage::ATTACK] = -2;
        expect(damage_of(state, hit), 336, 396, "a critical Ice Fang through the stages");
        //  Without it: 61 against 326: 32 * 65 * 61 / 326 / 50 + 2 = 9.
        //  9 x 85% = 7, 10, 40. 9, 13, 52.
        hit.critical = false;
        expect(damage_of(state, hit), 40, 52, "Ice Fang with stages");
        enemy.stages.fill(0);
        own.stages.fill(0);
        //  Burned: 31 / 2 + 2 = 17; 14, 21, 84. 17, 25, 100.
        own.status = 1 << 4;
        expect(damage_of(state, hit), 84, 100, "Ice Fang with a burn");
        own.status = 0;
        //  Reflect does the same, and both 31 / 2 / 2 + 2 = 9.
        state.sides[1].reflect = true;
        expect(damage_of(state, hit), 84, 100, "Ice Fang through Reflect");
        own.status = 1 << 4;
        expect(damage_of(state, hit), 40, 52, "Ice Fang with a burn through Reflect");
        own.status = 0;
        state.sides[1].reflect = false;
        state.sides[1].light_screen = true;
        expect(damage_of(state, hit), 168, 196, "Ice Fang and Light Screen");
        state.sides[1].light_screen = false;
    }

    template <typename Expect>
    static void flamethrower(BattleState& state, const Expect& expect){
        //  Level 50, 100 against 100, 95 of power: 22 * 95 / 50 + 2 = 43.
        Battler& own = state.battlers[0];
        Battler& enemy = state.battlers[1];
        own.stats = {100, 100, 100, 100, 100};
        enemy.stats = {100, 100, 100, 100, 100};
        own.ability = 0;
        enemy.ability = 0;
        Strike hit;
        hit.user = &own;
        hit.target = &enemy;
        hit.move = FLAMETHROWER;
        //  43 x 85% = 36, 54. 43, 64.
        expect(damage_of(state, hit), 54, 64, "Flamethrower");
        //  In the sun 41 * 3 / 2 + 2 = 63; 53, 79. 63, 94. In the rain 22; 18, 27. 22, 33.
        state.weather = Weather::SUN;
        expect(damage_of(state, hit), 79, 94, "Flamethrower in the sun");
        state.weather = Weather::RAIN;
        expect(damage_of(state, hit), 27, 33, "Flamethrower in the rain");
        enemy.ability = Ability::CLOUD_NINE;
        expect(damage_of(state, hit), 54, 64, "Flamethrower with Cloud Nine");
        state.weather = Weather::NONE;
        //  Thick Fat halves the power: 22 * 47 / 50 + 2 = 22.
        enemy.ability = Ability::THICK_FAT;
        expect(damage_of(state, hit), 27, 33, "Flamethrower against Thick Fat");
        enemy.ability = 0;
        //  Blaze at a third of its HP: 95 * 1.5 = 142: 22 * 142 / 50 + 2 = 64; 54, 81. 64, 96.
        own.ability = Ability::BLAZE;
        own.hp = own.max_hp / 3;
        expect(damage_of(state, hit), 81, 96, "Flamethrower with Blaze");
        own.hp = own.max_hp;
        //  A Life Orb: 43 * 130 / 100 = 55; 46, 69. 55, 82.
        own.item = 270;
        expect(damage_of(state, hit), 69, 82, "Flamethrower with a Life Orb");
        own.item = 0;
    }

    template <typename Expect>
    static void abilities(Failures& failures, BattleState& state, const Expect& expect){
        Battler& own = state.battlers[0];
        Battler& enemy = state.battlers[1];
        Strike hit;
        hit.user = &own;
        hit.target = &enemy;
        hit.move = FLAMETHROWER;
        enemy.ability = Ability::FLASH_FIRE;
        failures.equal(strike(state, hit).effect, 0, "Flamethrower against Flash Fire");
        enemy.ability = 0;

        //  Levels and halves.
        hit.move = NIGHT_SHADE;
        enemy.types = {TYPE_PSYCHIC, TYPE_PSYCHIC};
        expect(damage_of(state, hit), 50, 50, "Night Shade");
        hit.move = SUPER_FANG;
        enemy.hp = 61;
        expect(damage_of(state, hit), 30, 30, "Super Fang");

        //  Ground doesn't reach one in the air.
        enemy.types = {TYPE_FIRE, TYPE_FIRE};
        hit.move = EARTHQUAKE;
        failures.equal(strike(state, hit).effect, 200, "Earthquake");
        enemy.ability = Ability::LEVITATE;
        failures.equal(strike(state, hit).effect, 0, "Earthquake against Levitate");
        state.gravity = true;
        failures.equal(strike(state, hit).effect, 200, "Earthquake against Levitate with Gravity");
        state.gravity = false;
        own.ability = Ability::MOLD_BREAKER;
        failures.equal(strike(state, hit).effect, 200, "Earthquake against Levitate with Mold Breaker");
        own.ability = 0;
        enemy.ability = 0;
        enemy.types = {TYPE_FIRE, TYPE_FLYING};
        failures.equal(strike(state, hit).effect, 0, "Earthquake against a bird");
        //  The absorbing ones, and Wonder Guard.
        enemy.types = {TYPE_WATER, TYPE_FLYING};
        hit.move = THUNDERBOLT;
        failures.equal(strike(state, hit).effect, 400, "Thunderbolt");
        enemy.ability = Ability::VOLT_ABSORB;
        failures.equal(strike(state, hit).effect, 0, "Thunderbolt against Volt Absorb");
        enemy.ability = Ability::MOTOR_DRIVE;
        failures.equal(strike(state, hit).effect, 0, "Thunderbolt against Motor Drive");
        hit.move = SURF;
        enemy.ability = Ability::WATER_ABSORB;
        failures.equal(strike(state, hit).effect, 0, "Surf against Water Absorb");
        enemy.ability = Ability::DRY_SKIN;
        failures.equal(strike(state, hit).effect, 0, "Surf against Dry Skin");
        const Battler shell = battler_of(pokemon_of(SHEDINJA, 50, {SCRATCH}), 1, 0);
        hit.target = &shell;
        failures.equal(strike(state, hit).damage, 0, "Surf against Wonder Guard");
        hit.move = FLAMETHROWER;
        failures.check(strike(state, hit).damage > 0, "Flamethrower goes through Wonder Guard");
    }

    static void chances(Failures& failures){
        BattleState state = battle_of({pokemon_of(LUXIO, 30, {FURY_SWIPES, AERIAL_ACE, THUNDERBOLT})}, {pokemon_of(SCYTHER, 30, {TACKLE})}, BattleKind::WILD);
        Battler& own = state.battlers[0];
        Battler& enemy = state.battlers[1];
        own.ability = 0;
        enemy.ability = 0;
        failures.equal(hit_chance(state, own, enemy, FURY_SWIPES), 80, "Fury Swipes hits");
        failures.check(hit_chance(state, own, enemy, AERIAL_ACE) > 100, "Aerial Ace always hits");
        //  One stage less: x 75%. With one of evasion more: two less: x 60%.
        own.stages[(size_t)Stage::ACCURACY] = -1;
        failures.equal(hit_chance(state, own, enemy, FURY_SWIPES), 60, "Fury Swipes with a stage less");
        enemy.stages[(size_t)Stage::EVASION] = 1;
        failures.equal(hit_chance(state, own, enemy, FURY_SWIPES), 48, "Fury Swipes with two stages less");
        own.stages.fill(0);
        enemy.stages.fill(0);
        own.ability = Ability::COMPOUND_EYES;
        failures.check(hit_chance(state, own, enemy, FURY_SWIPES) >= 100, "Fury Swipes with Compound Eyes");
        own.ability = 0;

        //  Speed: a quarter with a paralysis, twice in the rain with Swift Swim.
        own.stats[2] = 101;
        failures.equal(battle_speed(state, own), 101, "speed");
        own.status = 1 << 6;
        failures.equal(battle_speed(state, own), 25, "speed when paralyzed");
        own.status = 0;
        own.stages[(size_t)Stage::SPEED] = 1;
        failures.equal(battle_speed(state, own), 151, "speed with a stage more");
        own.stages.fill(0);
        own.ability = Ability::SWIFT_SWIM;
        state.weather = Weather::RAIN;
        failures.equal(battle_speed(state, own), 202, "speed with Swift Swim");
        own.ability = 0;
        state.weather = Weather::NONE;

        //  Running from a faster one: 50 * 128 / 100 = 64 of 256, then 30 more
        //  for each time that it failed.
        own.stats[2] = 50;
        enemy.stats[2] = 100;
        auto about = [&](double is, double wanted, const std::string& what){
            failures.check(std::abs(is - wanted) < 0.002, what + ": " + std::to_string(is) + " instead of " + std::to_string(wanted));
        };
        about(run_chance(state, own, enemy, 0), 64 / 256., "running");
        about(run_chance(state, own, enemy, 1), 94 / 256., "running once more");
        enemy.stats[2] = 50;
        about(run_chance(state, own, enemy, 0), 1, "running from one that isn't faster");
        own.trapped = true;
        about(run_chance(state, own, enemy, 0), 0, "running when trapped");
        own.trapped = false;

        //  A catch rate of 45 at full HP: 45 / 3 = 15. The fourth root of
        //  16711680 / 15 is 32, and 1048560 / 32 = 32767 of 65536, four times.
        failures.equal((int)species_facts(SCYTHER).catch_rate, 45, "catch rate");
        about(catch_chance(state, enemy, Item::POKE_BALL), std::pow(32767 / 65536., 4), "a catch");
        about(catch_chance(state, enemy, Item::MASTER_BALL), 1, "a catch with the Master Ball");
        //  Asleep and at 1 HP: 45 * (3 * max - 2) / (3 * max) * 2 = 88, the root is 20.
        enemy.max_hp = 90;
        enemy.hp = 1;
        enemy.status = 3;
        about(catch_chance(state, enemy, Item::POKE_BALL), std::pow(1048560 / 20 / 65536., 4), "a catch of one that sleeps");
    }

    static void numbers(Failures& failures){
        //  The well-known example: Garchomp, level 78, Adamant.
        const std::array<uint16_t, 6> stats = stats_of(base_stats(GARCHOMP, 0), 78, {24, 12, 30, 5, 16, 23}, 3, {74, 190, 91, 23, 48, 84});
        const std::array<uint16_t, 6> wanted{289, 278, 193, 171, 135, 171};
        for (size_t c = 0; c < stats.size(); c++){
            failures.equal((int)stats[c], (int)wanted[c], "stat " + std::to_string(c));
        }
        //  10 * 10 * 10 * 6 / 5 - 15 * 100 + 1000 - 140, and the cube.
        failures.equal(experience_for(GrowthRate::MEDIUM_SLOW, 10), 560u, "experience of a starter at level 10");
        failures.equal(experience_for(GrowthRate::MEDIUM_FAST, 100), 1000000u, "experience at level 100");
        failures.equal(level_of(GrowthRate::MEDIUM_SLOW, 559), 9, "level before it");
        failures.equal(level_of(GrowthRate::MEDIUM_SLOW, 560), 10, "level with it");
        for (const GrowthRate rate : {GrowthRate::MEDIUM_FAST, GrowthRate::ERRATIC, GrowthRate::FLUCTUATING, GrowthRate::MEDIUM_SLOW, GrowthRate::FAST, GrowthRate::SLOW}){
            for (int level = 2; level <= 100; level++){
                failures.check(level_of(rate, experience_for(rate, level)) == level && level_of(rate, experience_for(rate, level) - 1) == level - 1, "level " + std::to_string(level) + " from its experience");
            }
        }

        failures.equal(type_chart(TYPE_FIRE, TYPE_GRASS), 20, "fire against grass");
        failures.equal(type_chart(TYPE_GHOST, TYPE_STEEL), 5, "ghost against steel, as it was then");
        failures.equal(type_chart(TYPE_ELECTRIC, TYPE_GROUND), 0, "electric against ground");
        failures.check(same_line(CHIMCHAR, INFERNAPE) && same_line(MONFERNO, CHIMCHAR) && !same_line(CHIMCHAR, PIPLUP), "lines of evolution");
        failures.equal((int)species_facts(CHIMCHAR).evolves_at, 14, "Chimchar evolves");
        failures.check(is_hidden_machine_move(CUT) && is_hidden_machine_move(SURF) && !is_hidden_machine_move(EARTHQUAKE), "hidden machines");
        failures.equal((int)machine_move(353), (int)EARTHQUAKE, "TM26");
        failures.equal(healed_hp(item_facts(Item::POTION), 100), 20, "a Potion");
        failures.equal(healed_hp(item_facts(Item::MAX_POTION), 100), 100, "a Max Potion");
        failures.check(item_facts(Item::REVIVE).revives() && item_facts(Item::ULTRA_BALL).is_ball(), "kinds of items");
    }
};


//
//  The choice
//

class Test_Choice : public UnitTest{
public:
    Test_Choice()
        : UnitTest("AIPlaysAll::DsStoryBattle: what is chosen")
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        Failures failures;
        moves(failures);
        items(failures);
        doubles(failures);
        wild(failures);
        learning(failures);
        return failures.result();
    }

private:
    static uint16_t move_in(const BattleState& state, const Action& action){
        return action.kind == Action::MOVE ? state.battler(state.asked_battler)->moves[action.move & 3].id : (uint16_t)0;
    }
    static std::string told(const Action& action){
        return " (kind " + std::to_string((int)action.kind) + ", move " + std::to_string(action.move) + ", target " + std::to_string(action.target) + ", slot " + std::to_string(action.slot) +
            ", item " + std::to_string(action.item) + ": " + action.reason + ")";
    }

    static void moves(Failures& failures){
        BattlePlan plan;
        const BattleMemory memory;
        const Bag nothing;

        //  A sure knock-out with the move that never misses.
        BattleState state = battle_of({pokemon_of(INFERNAPE, 40, {ROCK_SLIDE, AERIAL_ACE, LEER, CLOSE_COMBAT})}, {pokemon_of(SCYTHER, 20, {TACKLE})});
        Action action = choose_action(state, nothing, plan, memory);
        failures.check(move_in(state, action) == AERIAL_ACE || move_in(state, action) == CLOSE_COMBAT, "the sure knock-out" + told(action));

        //  Nothing with an ability in the way.
        state = battle_of({pokemon_of(INFERNAPE, 40, {EARTHQUAKE, FLAMETHROWER, SCRATCH})}, {pokemon_of(BRONZOR, 40, {TACKLE})});
        state.battlers[1].ability = Ability::LEVITATE;
        state.parties[1][0].ability = Ability::LEVITATE;
        action = choose_action(state, nothing, plan, memory);
        failures.check(move_in(state, action) == FLAMETHROWER, "not Earthquake against Levitate" + told(action));

        //  Neither blows itself up nor recharges when something else will do.
        state = battle_of({pokemon_of(GEODUDE, 30, {SELF_DESTRUCT, HYPER_BEAM, ROCK_SLIDE, TACKLE})}, {pokemon_of(BIBAREL, 28, {TACKLE}), pokemon_of(BIBAREL, 28, {TACKLE})});
        action = choose_action(state, nothing, plan, memory);
        failures.check(move_in(state, action) == ROCK_SLIDE, "no Self-Destruct" + told(action));

        //  Only a move that can be used.
        state = battle_of({pokemon_of(INFERNAPE, 40, {FLAMETHROWER, SCRATCH, LEER})}, {pokemon_of(BRONZOR, 40, {TACKLE})});
        state.battlers[0].moves[0].usable = false;
        action = choose_action(state, nothing, plan, memory);
        failures.check(move_in(state, action) == SCRATCH, "a move that is disabled" + told(action));
        BattleMemory refused;
        refused.refused_moves = 1 << 0;
        state.battlers[0].moves[0].usable = true;
        action = choose_action(state, nothing, plan, refused);
        failures.check(move_in(state, action) == SCRATCH, "a move that the game refused" + told(action));
        //  With no PP left still a move: Struggle.
        for (BattleMove& move : state.battlers[0].moves){
            move.pp = 0;
            move.usable = false;
        }
        action = choose_action(state, nothing, plan, memory);
        failures.check(action.kind == Action::MOVE, "Struggle" + told(action));

        //  In a hard battle an item fills them: the one for all moves, and for one only the better of them.
        plan.hard = true;
        const Bag ethers = bag_of({{Item::HYPER_POTION, 1}, {41, 1}, {38, 1}, {40, 1}});
        action = choose_action(state, ethers, plan, memory);
        failures.check(action.kind == Action::USE_ITEM && action.item == 40 && action.slot == 0, "an Elixir" + told(action));
        action = choose_action(state, bag_of({{38, 1}}), plan, memory);
        failures.check(action.kind == Action::USE_ITEM && action.item == 38 && action.move == 0, "an Ether for Flamethrower" + told(action));
        state.battlers[0].moves[1].pp = 1;
        state.battlers[0].moves[1].usable = true;
        action = choose_action(state, ethers, plan, memory);
        failures.check(action.kind == Action::MOVE, "not while there is another move" + told(action));
        plan.hard = false;

        //  A long way: the weaker move that does the same.
        state = battle_of({pokemon_of(INFERNAPE, 50, {FLAMETHROWER, EMBER})}, {pokemon_of(TURTWIG, 5, {TACKLE})});
        state.battlers[0].moves[0].pp = 2;
        plan.save_pp = true;
        action = choose_action(state, nothing, plan, memory);
        failures.check(move_in(state, action) == EMBER, "saves its PP" + told(action));
    }

    static void items(Failures& failures){
        BattlePlan plan;
        plan.hard = true;
        plan.fighters = {0};
        const Bag bag = bag_of({{Item::HYPER_POTION, 5}, {Item::REVIVE, 3}});
        BattleMemory memory;

        //  Slower, few HP left, two hits to go: heals.
        std::vector<Pokemon> party{pokemon_of(BIBAREL, 45, {SURF, TACKLE}), pokemon_of(STARLY, 10, {TACKLE})};
        party[0].hp = 25;
        BattleState state = battle_of(party, {pokemon_of(LUXIO, 45, {TACKLE}), pokemon_of(BRONZOR, 40, {TACKLE})});
        state.battlers[0].stats[3] = 40;
        Action action = choose_action(state, bag, plan, memory);
        failures.check(action.kind == Action::USE_ITEM && action.item == Item::HYPER_POTION && action.slot == 0, "heals" + told(action));
        //  Not when the item is spent for this battle, or must stay.
        memory.heals = plan.max_heals;
        action = choose_action(state, bag, plan, memory);
        failures.check(action.kind != Action::USE_ITEM || action.item != Item::HYPER_POTION, "heals too often" + told(action));
        memory.heals = 0;
        //  Nor when nothing has changed for a long time.
        state.turn = 30;
        memory.progress_turn = 29;
        action = choose_action(state, bag, plan, memory);
        failures.check(action.kind == Action::USE_ITEM, "heals while it gets on" + told(action));
        memory.progress_turn = 10;
        action = choose_action(state, bag, plan, memory);
        failures.check(action.kind != Action::USE_ITEM, "heals without end" + told(action));
        memory = BattleMemory();
        plan.keep = {{Item::HYPER_POTION, 5}};
        action = choose_action(state, bag, plan, memory);
        failures.check(action.kind != Action::USE_ITEM || action.item != Item::HYPER_POTION, "heals with what must stay" + told(action));
        plan.keep.clear();
        //  Nothing is won by it when the enemy does more than the item gives.
        party[0] = pokemon_of(BIDOOF, 12, {TACKLE});
        party[0].hp = 5;
        state = battle_of(party, {pokemon_of(INFERNAPE, 60, {FLAMETHROWER})});
        action = choose_action(state, bag, plan, memory);
        failures.check(action.kind != Action::USE_ITEM, "heals without a chance" + told(action));

        //  The fighter has fainted and a helper stands there: brings it back.
        party = {pokemon_of(INFERNAPE, 50, {FLAMETHROWER, CLOSE_COMBAT}), pokemon_of(BIBAREL, 20, {TACKLE})};
        party[0].hp = 0;
        state = battle_of(party, {pokemon_of(BRONZOR, 40, {TACKLE})});
        state.battlers[0] = battler_of(party[1], 0, 1);
        action = choose_action(state, bag, plan, memory);
        failures.check(action.kind == Action::USE_ITEM && action.item == Item::REVIVE && action.slot == 0, "revives the fighter" + told(action));
        memory.revives = plan.max_revives;
        action = choose_action(state, bag, plan, memory);
        failures.check(action.kind != Action::USE_ITEM || action.item != Item::REVIVE, "revives too often" + told(action));
        memory.revives = 0;
        plan.hard = false;
        action = choose_action(state, bag, plan, memory);
        failures.check(action.kind != Action::USE_ITEM || action.item != Item::REVIVE, "no revive in an ordinary battle" + told(action));

        //  An X Attack against one that does nothing and has three friends.
        plan.hard = true;
        const Bag battle_items = bag_of({{Item::X_ATTACK, 3}});
        state = battle_of({pokemon_of(BIBAREL, 40, {TACKLE})}, {pokemon_of(BIDOOF, 30, {GROWL}), pokemon_of(LUXIO, 44, {TACKLE}), pokemon_of(LUXIO, 44, {TACKLE}), pokemon_of(LUXIO, 44, {TACKLE})});
        action = choose_action(state, battle_items, plan, memory);
        failures.check(action.kind == Action::USE_ITEM && action.item == Item::X_ATTACK, "an X Attack first" + told(action));
        memory.boosts = plan.max_boosts;
        action = choose_action(state, battle_items, plan, memory);
        failures.check(action.kind == Action::MOVE, "too many X items" + told(action));
        memory.boosts = 0;

        //  Who goes in: a fighter before a helper.
        plan.fighters = {0, 2};
        party = {pokemon_of(INFERNAPE, 50, {FLAMETHROWER}), pokemon_of(BIBAREL, 20, {TACKLE}), pokemon_of(LUXIO, 25, {THUNDERBOLT})};
        party[0].hp = 0;
        state = battle_of(party, {pokemon_of(BRONZOR, 40, {TACKLE})});
        failures.equal(choose_next_pokemon(state, bag, plan, memory, 0), 2, "the other fighter goes in");
        party[2].hp = 0;
        state = battle_of(party, {pokemon_of(BRONZOR, 40, {TACKLE})});
        failures.equal(choose_next_pokemon(state, bag, plan, memory, 0), 1, "the helper goes in");
        party[1].hp = 0;
        state = battle_of(party, {pokemon_of(BRONZOR, 40, {TACKLE})});
        failures.equal(choose_next_pokemon(state, bag, plan, memory, 0), -1, "nobody goes in");
    }

    static void doubles(Failures& failures){
        BattlePlan plan;
        const BattleMemory memory;
        const Bag nothing;
        //  Its Earthquake would end the partner.
        std::vector<Pokemon> own{pokemon_of(GARCHOMP, 40, {EARTHQUAKE, SCRATCH, TACKLE}), pokemon_of(LUXIO, 25, {TACKLE})};
        const std::vector<Pokemon> enemies{pokemon_of(BIBAREL, 30, {TACKLE}), pokemon_of(SCYTHER, 30, {TACKLE})};
        BattleState state = doubles_of(own, enemies, true);
        Action action = choose_action(state, nothing, plan, memory);
        failures.check(action.kind == Action::MOVE && move_in(state, action) != EARTHQUAKE, "hits its partner" + told(action));
        //  With one in the air beside it that is the best move.
        own[1] = pokemon_of(STARLY, 25, {TACKLE});
        state = doubles_of(own, {pokemon_of(BIBAREL, 30, {TACKLE}), pokemon_of(LUXIO, 30, {TACKLE})}, true);
        action = choose_action(state, nothing, plan, memory);
        failures.check(move_in(state, action) == EARTHQUAKE, "Earthquake beside a bird" + told(action));
        //  The one that it can end.
        own[0] = pokemon_of(LUXIO, 30, {THUNDERBOLT});
        state = doubles_of(own, {pokemon_of(GEODUDE, 30, {TACKLE}), pokemon_of(STARLY, 25, {TACKLE})}, true);
        action = choose_action(state, nothing, plan, memory);
        failures.check(action.kind == Action::MOVE && action.target == 3, "aims at the bird" + told(action));
        state.battlers[3].hp = 0;
        state.parties[1][1].hp = 0;
        state.parties[3][1].hp = 0;
        action = choose_action(state, nothing, plan, memory);
        failures.check(action.kind == Action::MOVE && action.target == 1, "aims at the one that is left" + told(action));

        //  A helper in a hard one: revives the fighter, heals it and makes room.
        plan.hard = true;
        plan.fighters = {0};
        const Bag bag = bag_of({{Item::HYPER_POTION, 2}, {Item::REVIVE, 1}});
        const std::vector<Pokemon> strong{pokemon_of(SCYTHER, 50, {TACKLE}), pokemon_of(SCYTHER, 50, {TACKLE})};
        state = doubles_of({pokemon_of(BIDOOF, 20, {TACKLE}), pokemon_of(LUXIO, 30, {TACKLE})}, strong, true);
        state.parties[0] = {pokemon_of(INFERNAPE, 50, {FLAMETHROWER}), pokemon_of(BIDOOF, 20, {TACKLE})};
        state.battlers[0].party_slot = 1;
        state.parties[0][0].hp = 0;
        action = choose_action(state, bag, plan, memory);
        failures.check(action.kind == Action::USE_ITEM && action.item == Item::REVIVE && action.slot == 0, "a revive beside a partner" + told(action));
        state.parties[0][0].hp = 20;
        action = choose_action(state, bag, plan, memory);
        failures.check(action.kind == Action::USE_ITEM && action.item == Item::HYPER_POTION && action.slot == 0, "heals the one that waits" + told(action));
        state.parties[0][0].hp = state.parties[0][0].max_hp;
        action = choose_action(state, bag, plan, memory);
        failures.check(action.kind == Action::SWITCH && action.slot == 0, "the fighter goes in again" + told(action));
        BattleMemory once;
        remember(once, state, action);
        failures.check(choose_action(state, bag, plan, once).kind != Action::SWITCH, "both can't change to the same one");
        //  Both are ours: the fighter stands beside it already.
        state = doubles_of({pokemon_of(INFERNAPE, 50, {FLAMETHROWER}), pokemon_of(BIDOOF, 20, {TACKLE})}, strong, false);
        state.asked_battler = 2;
        action = choose_action(state, bag, plan, memory);
        failures.check(action.kind == Action::MOVE, "a helper beside a fighter that is well" + told(action));
        state.battlers[0].hp = 20;
        action = choose_action(state, bag, plan, memory);
        failures.check(action.kind == Action::USE_ITEM && action.item == Item::HYPER_POTION && action.slot == 0, "heals the one beside it" + told(action));
    }

    static void wild(Failures& failures){
        BattlePlan plan;
        BattleMemory memory;
        const Bag bag = bag_of({{Item::POKE_BALL, 5}, {Item::MASTER_BALL, 1}});
        BattleState state = battle_of({pokemon_of(LUXIO, 30, {TACKLE, THUNDERBOLT})}, {pokemon_of(BIDOOF, 5, {TACKLE})}, BattleKind::WILD);
        Action action = choose_action(state, bag, plan, memory);
        failures.check(action.kind == Action::RUN_AWAY, "runs" + told(action));
        memory.cannot_run = true;
        action = choose_action(state, bag, plan, memory);
        failures.check(action.kind == Action::MOVE, "fights when it can't run" + told(action));
        memory.cannot_run = false;
        state.cannot_run = true;
        action = choose_action(state, bag, plan, memory);
        failures.check(action.kind == Action::MOVE, "fights when the battle says so" + told(action));
        state.cannot_run = false;
        plan.wild = WildPolicy::FIGHT;
        action = choose_action(state, bag, plan, memory);
        failures.check(action.kind == Action::MOVE, "fights for the experience" + told(action));

        //  Wants it: a ball, but not the Master Ball.
        plan.wanted = {BIDOOF};
        action = choose_action(state, bag, plan, memory);
        failures.check(action.kind == Action::THROW_BALL && action.item == Item::POKE_BALL, "throws a ball" + told(action));
        plan.balls = {Item::MASTER_BALL};
        action = choose_action(state, bag, plan, memory);
        failures.check(action.kind == Action::THROW_BALL && action.item == Item::MASTER_BALL, "throws the ball that it was given" + told(action));
        plan.balls.clear();
        //  A strong one first gets weaker, and isn't ended by it.
        plan.wanted = {SCYTHER};
        state = battle_of({pokemon_of(LUXIO, 30, {TACKLE, THUNDERBOLT})}, {pokemon_of(SCYTHER, 28, {TACKLE})}, BattleKind::WILD);
        action = choose_action(state, bag, plan, memory);
        failures.check(move_in(state, action) == TACKLE, "weakens it" + told(action));

        //  A shiny one, whatever the plan is.
        plan = BattlePlan();
        state = battle_of({pokemon_of(LUXIO, 30, {TACKLE})}, {pokemon_of(BIDOOF, 5, {TACKLE})}, BattleKind::WILD);
        state.battlers[1].shiny = true;
        action = choose_action(state, bag, plan, memory);
        failures.check(action.kind == Action::THROW_BALL, "catches a shiny one" + told(action));
        action = choose_action(state, Bag(), plan, memory);
        failures.check(action.kind == Action::LEAVE_OPEN, "leaves a shiny one open without a ball" + told(action));
        plan.shiny = ShinyPolicy::STOP;
        action = choose_action(state, bag, plan, memory);
        failures.check(action.kind == Action::LEAVE_OPEN, "leaves a shiny one open" + told(action));
        plan.shiny = ShinyPolicy::LIKE_OTHERS;
        action = choose_action(state, bag, plan, memory);
        failures.check(action.kind == Action::RUN_AWAY, "runs from a shiny one" + told(action));
    }

    static void learning(Failures& failures){
        BattlePlan plan;
        MoveDecision decision = choose_forgotten_move(CHIMCHAR, 0, {SCRATCH, LEER, EMBER, 0}, MACH_PUNCH, plan);
        failures.equal(decision.forget, 3, "a free place");
        decision = choose_forgotten_move(MONFERNO, 0, {SCRATCH, LEER, EMBER, TAUNT}, MACH_PUNCH, plan);
        failures.check(decision.forget == 1 || decision.forget == 3, "forgets a move that does no damage: " + decision.reason);
        decision = choose_forgotten_move(MONFERNO, 0, {SCRATCH, MACH_PUNCH, FLAME_WHEEL, EARTHQUAKE}, LEER, plan);
        failures.equal(decision.forget, -1, "doesn't learn Leer");
        //  Never a hidden machine.
        decision = choose_forgotten_move(BIBAREL, 0, {CUT, SURF, 249, 70}, ROCK_SLIDE, plan);
        failures.equal(decision.forget, -1, "keeps what can't be forgotten");
        //  The list comes first, and the first one on it stays.
        plan.wishes = {MoveWish{CHIMCHAR, {CLOSE_COMBAT, FLAMETHROWER, LEER}}};
        decision = choose_forgotten_move(INFERNAPE, 0, {CLOSE_COMBAT, FLAMETHROWER, EARTHQUAKE, ROCK_SLIDE}, LEER, plan);
        failures.check(decision.forget == 2 || decision.forget == 3, "learns what is on the list: " + decision.reason);
        decision = choose_forgotten_move(INFERNAPE, 0, {CLOSE_COMBAT, FLAMETHROWER, LEER, CUT}, EARTHQUAKE, plan);
        failures.equal(decision.forget, -1, "keeps what is on the list");
        //  All five are on it: the same type goes first, then the last one.
        plan.wishes = {MoveWish{PIPLUP, {SURF, ICE_BEAM, BLIZZARD, DRILL_PECK, FLASH_CANNON}}};
        decision = choose_forgotten_move(PIPLUP, 0, {BLIZZARD, SURF, DRILL_PECK, FLASH_CANNON}, ICE_BEAM, plan);
        failures.equal(decision.forget, 0, "Ice Beam for Blizzard");
        decision = choose_forgotten_move(PIPLUP, 0, {FLASH_CANNON, ICE_BEAM, DRILL_PECK, CUT}, SURF, plan);
        failures.equal(decision.forget, 0, "Surf for the last one on the list");
        decision = choose_forgotten_move(PIPLUP, 0, {DRILL_PECK, SURF, ICE_BEAM, BLIZZARD}, FLASH_CANNON, plan);
        failures.equal(decision.forget, -1, "not the last one for a better one");
        //  Without a list of its own each starter has one.
        for (const uint16_t species : {TURTWIG, CHIMCHAR, PIPLUP}){
            uint32_t lists = 0;
            for (const MoveWish& wish : BattlePlan().wishes){
                lists += wish.species == species && wish.moves.size() >= 4 ? 1u : 0u;
            }
            failures.equal(lists, 1u, "a list of moves for " + std::string(species_name(species)));
        }
    }
};


//
//  A made-up game
//

//  What goes wrong on purpose.
struct Faults{
    const char* name = "all is well";
    uint32_t lost_touches = 0;      //  every so many-th isn't seen
    bool slow = false;              //  a loop takes 2 to 5 pictures
    bool early = false;             //  a menu takes nothing in its first loops, though it looks ready
    bool chatty = false;            //  more texts, and longer ones
};
constexpr Faults ALL_FAULTS[] = {
    {"all is well", 0, false, false, false},
    {"touches get lost", 3, false, false, false},
    {"a slow game", 0, true, false, false},
    {"touches come too early", 0, false, true, false},
    {"more texts", 0, false, false, true},
    {"everything at once", 4, true, true, true},
};

struct Setup{
    std::vector<Pokemon> party;
    std::vector<Pokemon> enemies;
    std::vector<Pokemon> partner;           //  not empty: a double battle with somebody else
    Bag bag;
    BattleKind kind = BattleKind::TRAINER;
    bool doubles = false;
    bool first_battle = false;
    bool shift = false;                     //  asks before the next enemy
    bool trapped = false;
    bool no_effect = false;                 //  of any item on a Pokemon
    std::vector<uint16_t> refuses;          //  moves that aren't allowed, and nothing tells it
    uint8_t stays_out = 0;                  //  bits by slot: isn't taken after the first faint, and nothing tells it
    bool shiny = false;
    bool keyboard = false;                  //  opens the keyboard without being asked
    bool frozen = false;                    //  the first question takes nothing
    bool silent = false;                    //  nothing comes after the first text
    bool title = false;                     //  the game starts again after the first turn
    bool flees = false;                     //  the enemy goes away after the first turn
    bool refuses_all = false;               //  no move is allowed
    uint16_t missing = 0;                   //  an item that the battle's bag doesn't have
    BattleAsk opens = BattleAsk::BUSY;      //  a menu that is open though nobody asked for it
    uint32_t caught_by = 3;                 //  so many balls
    uint32_t seed = 1;
    Faults faults;
};

constexpr uint16_t STRUGGLE = 165;


class PretendGame : public DsConsole{
public:
    PretendGame(const Gen4Layout& game, Setup setup)
        : m_memory(game)
        , m_setup(std::move(setup))
        , m_random(m_setup.seed)
        , m_bag(m_setup.bag)
    {
        m_memory.set_bag(m_setup.bag);
        for (std::vector<ItemStack>& pocket : m_bag.pockets){
            pocket.erase(std::remove_if(pocket.begin(), pocket.end(), [this](const ItemStack& stack){ return stack.item == m_setup.missing; }), pocket.end());
        }
        m_memory.set_party(m_setup.party);
        FieldState field;
        field.loaded = true;
        field.tasks = {FieldTask::ENCOUNTER};
        m_memory.show_field(field);

        m_state = battle_of(m_setup.party, m_setup.enemies, m_setup.kind);
        m_state.battlers[1].shiny = m_setup.shiny;
        m_state.first_battle = m_setup.first_battle;
        m_state.ask = BattleAsk::BUSY;
        m_state.doubles = m_setup.doubles || !m_setup.partner.empty();
        m_state.has_partner = !m_setup.partner.empty();
        for (uint8_t c = 0; c < 6; c++){
            m_state.party_order[c] = c;
        }
        if (m_state.doubles){
            m_state.battlers.emplace_back(m_state.has_partner ? battler_of(m_setup.partner[0], 2, 0) : battler_of(m_setup.party[1], 2, 1));
            m_state.battlers.emplace_back(battler_of(m_setup.enemies[1], 3, 1));
            m_state.parties[2] = m_state.has_partner ? m_setup.partner : m_setup.party;
            m_state.parties[3] = m_setup.enemies;
        }
        m_state.phase = BattlePhase::STARTING;
        say(10);
        then([this]{ show_battle(); });
        say(20);
        then([this]{ m_state.phase = BattlePhase::RUNNING; });
        say(60);
        if (!m_setup.silent){
            then([this]{ begin_turn(); });
        }
    }

    virtual void frame(uint16_t buttons, std::optional<Touch> touch) override{
        m_frames++;
        if (--m_until_loop > 0){
            return;
        }
        m_until_loop = m_setup.faults.slow ? 2 + (int)(m_random() % 4) : 2;
        loop(buttons, touch);
    }
    virtual uint64_t frames() const override{ return m_frames; }
    virtual const uint8_t* ram() const override{ return m_memory.ram(); }
    virtual std::vector<uint32_t> picture() const override{ return std::vector<uint32_t>(WIDTH * HEIGHT); }
    virtual std::vector<uint8_t> save_state() override{ return {}; }
    virtual bool load_state(const std::vector<uint8_t>& state) override{ return state.empty(); }
    virtual void reset() override{}

public:
    //  What really happened.
    BattleResult result() const{ return m_state.result; }
    uint32_t turns() const{ return m_state.turn; }
    const std::vector<ItemStack>& used() const{ return m_used; }
    const std::vector<Pokemon>& last_party() const{ return m_state.parties[0]; }
    //  How often it didn't take a choice.
    uint32_t refused() const{ return m_refused; }
    const std::vector<uint16_t>& learned() const{ return m_learned; }
    //  At whom, in a double battle.
    const std::vector<uint8_t>& targets() const{ return m_targets; }
    uint32_t evolved() const{ return m_evolved; }
    uint32_t touches() const{ return m_touches; }
    //  What a player must not do.
    const std::string& mistakes() const{ return m_mistakes; }

private:
    using Step = std::function<void()>;

    //  One after the other. What a step adds comes before the rest.
    void then(Step step){ m_steps.emplace_back(std::move(step)); }
    void say(int loops){
        then([this, loops]{ m_delay = loops + (m_setup.faults.chatty ? (int)(m_random() % 40) : 0); });
        if (m_setup.faults.chatty && m_random() % 3 == 0){
            then([this]{ m_delay = 100; });
        }
    }
    void now(const Step& step){
        std::deque<Step> rest;
        rest.swap(m_steps);
        step();
        m_steps.insert(m_steps.end(), std::make_move_iterator(rest.begin()), std::make_move_iterator(rest.end()));
    }
    void open(BattleAsk ask){
        m_state.ask = ask;
        m_open_loops = 0;
    }
    void ask(BattleQuestion question, uint16_t move = 0){
        m_state.yes_no = question;
        m_state.new_move = move;
        open(BattleAsk::YES_NO);
    }
    //  The answer was taken: some loops later comes the next thing.
    void close(const Step& step){
        m_state.ask = BattleAsk::BUSY;
        m_delay = 3;
        now([&]{ then(step); });
    }
    void to(BattleAsk next){
        close([this, next]{ open(next); });
    }
    void mistake(const std::string& what){
        m_mistakes += what + " (" + describe(m_state) + ")\n";
    }

    bool mine(uint8_t id) const{ return id == 0 || (id == 2 && !m_state.has_partner); }
    Battler& battler(uint8_t id){ return m_state.battlers[id]; }
    bool exists(uint8_t id) const{ return id < m_state.battlers.size(); }
    std::vector<Pokemon>& party_of(uint8_t id){
        return m_state.parties[id == 2 && !m_state.has_partner ? 0 : id == 3 ? 1 : id];
    }
    //  The party knows what the battler lost.
    void sync(){
        for (const Battler& from : m_state.battlers){
            Pokemon& pokemon = party_of(from.id)[from.party_slot];
            pokemon.hp = (uint16_t)from.hp;
            pokemon.status = from.status;
            for (size_t c = 0; c < 4; c++){
                pokemon.moves[c] = MoveSlot{from.moves[c].id, from.moves[c].pp, from.moves[c].pp_ups};
            }
        }
        if (m_state.doubles){
            if (!m_state.has_partner){
                m_state.parties[2] = m_state.parties[0];
            }
            m_state.parties[3] = m_state.parties[1];
        }
    }
    void show_battle(){
        sync();
        m_memory.show(m_state);
        m_scene = Scene::BATTLE;
    }
    bool stands(uint8_t slot) const{
        for (const Battler& own : m_state.battlers){
            if (own.party_slot == slot && mine(own.id)){
                return true;
            }
        }
        return false;
    }
    bool can_go_in(uint8_t slot){
        return slot < party().size() && party()[slot].hp > 0 && !party()[slot].egg && !stands(slot);
    }

private:
    //  The loop of the game.
    void loop(uint16_t buttons, std::optional<Touch> touch){
        const uint16_t fresh = (uint16_t)(buttons & ~m_held);
        bool touched = touch.has_value() && !m_touching;
        m_held = buttons;
        m_touching = touch.has_value();
        if (touched){
            m_touches++;
            if (m_setup.faults.lost_touches != 0 && m_touches % m_setup.faults.lost_touches == 0){
                touched = false;
            }
        }
        m_open_loops++;

        bool waits = false;
        switch (m_scene){
        case Scene::BATTLE:
            battle_loop(fresh, touched ? touch : std::nullopt);
            break;
        case Scene::EVOLUTION:
        case Scene::SUMMARY:
            waits = evolution_loop(fresh);
            break;
        case Scene::NAMING:
            keyboard_loop(fresh);
            break;
        default:
            advance();
            break;
        }
        if (m_scene == Scene::BATTLE){
            show_battle();
        }

        UiFrame frame;
        m_loops += 2;
        frame.loops = m_loops;
        frame.held = buttons;
        frame.pressed = fresh;
        frame.touching = m_touching;
        frame.touch_x = (uint8_t)(touch ? touch->x : 0);
        frame.touch_y = (uint8_t)(touch ? touch->y : 0);
        frame.text_printing = m_scene == Scene::BATTLE && m_state.ask == BattleAsk::BUSY && m_delay > 20;
        frame.text_waits_for_button = waits;
        m_memory.set_frame(frame);
    }
    void advance(){
        if (m_delay > 0){
            m_delay--;
        }
        while (m_delay == 0 && !m_steps.empty() && (m_scene != Scene::BATTLE || m_state.ask == BattleAsk::BUSY)){
            const Step step = std::move(m_steps.front());
            m_steps.pop_front();
            now(step);
        }
    }

    void battle_loop(uint16_t fresh, std::optional<Touch> touch){
        if (m_state.ask == BattleAsk::BUSY){
            //  Any button and any touch cuts a text short.
            if (((fresh & (BUTTON_A | BUTTON_B)) != 0 || touch) && m_state.phase == BattlePhase::RUNNING){
                m_delay = std::min(m_delay, 2);
            }
            advance();
            return;
        }
        if (m_setup.frozen || (m_setup.faults.early && m_open_loops < 4)){
            return;
        }
        const bool any = m_state.ask == BattleAsk::LEVEL_UP_BOX || m_state.ask == BattleAsk::DEX_PAGE || m_state.ask == BattleAsk::SUB_MENU_MESSAGE;
        if (touch){
            m_state.cursor_visible = false;
            touched(*touch);
        }else if (any && (fresh & (BUTTON_A | BUTTON_B)) != 0){
            touched(Touch{0, 0});
        }else if (fresh != 0){
            //  The first one only shows the cursor.
            if (!m_state.cursor_visible){
                m_state.cursor_visible = true;
            }else if ((fresh & BUTTON_B) != 0){
                touched(m_state.ask == BattleAsk::YES_NO ? BattleTouch::NO.middle() : m_state.ask == BattleAsk::MOVE ? BattleTouch::MOVE_CANCEL.middle() : BattleTouch::CANCEL.middle());
            }else if ((fresh & BUTTON_A) != 0){
                touched(Touch{64, 50});
            }
        }
    }

    static int hit_box(const TouchBox* boxes, int count, Touch at){
        for (int c = 0; c < count; c++){
            if (boxes[c].contains(at.x, at.y)){
                return c;
            }
        }
        return -1;
    }

    //  A touch in an open menu.
    void touched(Touch at){
        const auto in = [&](const TouchBox& box){ return box.contains(at.x, at.y); };
        const uint8_t id = m_state.asked_battler;
        Battler& own = battler(id);
        switch (m_state.ask){
        case BattleAsk::COMMAND:
            if (in(BattleTouch::FIGHT)){
                bool any = false;
                for (const BattleMove& move : own.moves){
                    any = any || (move.id != 0 && move.pp != 0);
                }
                if (any){
                    to(BattleAsk::MOVE);
                }else{
                    close([this, id]{ say(40); then([this, id]{ given(id, Action(), true); }); });
                }
            }else if (m_setup.first_battle){
                mistake("touched beside Fight in the first battle");
            }else if (in(BattleTouch::BAG)){
                to(BattleAsk::BAG_POCKET);
            }else if (in(BattleTouch::POKEMON)){
                m_state.party_mode = BattlePartyMode::SELECT;
                to(BattleAsk::PARTY_LIST);
            }else if (in(BattleTouch::RUN)){
                if (id == 2){
                    m_state.asked_battler = 0;
                    to(BattleAsk::COMMAND);
                }else if (m_state.kind == BattleKind::TRAINER || m_setup.trapped){
                    m_refused++;
                    close([this]{ say(40); then([this]{ open(BattleAsk::COMMAND); }); });
                }else{
                    Action action;
                    action.kind = Action::RUN_AWAY;
                    close([this, id, action]{ given(id, action); });
                }
            }
            break;
        case BattleAsk::MOVE:{
            if (in(BattleTouch::MOVE_CANCEL)){
                to(BattleAsk::COMMAND);
                break;
            }
            const int slot = hit_box(BattleTouch::MOVES, 4, at);
            if (slot < 0 || own.moves[(size_t)slot].id == 0){
                break;
            }
            const BattleMove& move = own.moves[(size_t)slot];
            const bool status = move_facts(move.id).category == MoveClass::STATUS;
            if (m_setup.refuses_all || move.pp == 0 || (own.taunt_turns != 0 && status) || move.id == own.disabled_move || std::find(m_setup.refuses.begin(), m_setup.refuses.end(), move.id) != m_setup.refuses.end()){
                m_refused++;
                close([this]{ say(40); then([this]{ open(BattleAsk::MOVE); }); });
                break;
            }
            m_action = Action();
            m_action.move = (uint8_t)slot;
            const MoveRange range = move_facts(move.id).range;
            if (m_state.doubles && range == MoveRange::ONE){
                for (uint8_t c = 0; c < 4; c++){
                    m_state.targets[c] = c != id && battler(c).hp > 0;
                }
                to(BattleAsk::TARGET);
            }else{
                close([this, id]{ given(id, m_action); });
            }
            break;
        }
        case BattleAsk::TARGET:{
            if (in(BattleTouch::TARGET_CANCEL)){
                to(BattleAsk::MOVE);
                break;
            }
            const int target = hit_box(BattleTouch::TARGETS, 4, at);
            if (target >= 0 && m_state.targets[(size_t)target]){
                m_action.target = (uint8_t)target;
                m_targets.emplace_back((uint8_t)target);
                close([this, id]{ given(id, m_action); });
            }
            break;
        }
        case BattleAsk::YES_NO:
            if (in(BattleTouch::YES)){
                answered(true);
            }else if (in(BattleTouch::NO)){
                answered(false);
            }
            break;
        case BattleAsk::BAG_POCKET:{
            if (in(BattleTouch::CANCEL)){
                to(BattleAsk::COMMAND);
                break;
            }
            const int pocket = hit_box(BattleTouch::BAG_POCKETS, 4, at);
            if (pocket >= 0){
                fill_pocket((uint8_t)pocket);
                if (!m_state.bag_items.empty()){
                    to(BattleAsk::BAG_ITEM);
                }
            }
            break;
        }
        case BattleAsk::BAG_ITEM:{
            if (in(BattleTouch::CANCEL)){
                to(BattleAsk::BAG_POCKET);
                break;
            }
            if (in(BattleTouch::NEXT_PAGE) || in(BattleTouch::PREVIOUS_PAGE)){
                if (m_state.bag_pages > 1){
                    m_state.bag_page = (uint8_t)((m_state.bag_page + (in(BattleTouch::NEXT_PAGE) ? 1 : m_state.bag_pages - 1)) % m_state.bag_pages);
                    to(BattleAsk::BAG_ITEM);
                }
                break;
            }
            const int place = hit_box(BattleTouch::BAG_ITEMS, 6, at);
            const size_t index = (size_t)(place + m_state.bag_page * 6);
            if (place >= 0 && index < m_state.bag_items.size()){
                m_state.bag_selected = m_state.bag_items[index].item;
                to(BattleAsk::BAG_USE);
            }
            break;
        }
        case BattleAsk::BAG_USE:
            if (in(BattleTouch::CANCEL)){
                to(BattleAsk::BAG_ITEM);
            }else if (in(BattleTouch::USE)){
                m_action = Action();
                m_action.item = m_state.bag_selected;
                m_action.slot = own.party_slot;
                const ItemFacts& facts = item_facts(m_action.item);
                if (facts.is_ball()){
                    m_action.kind = Action::THROW_BALL;
                    close([this, id]{ given(id, m_action); });
                }else if (facts.hp != 0 || facts.cures != 0 || facts.pp != 0){
                    m_action.kind = Action::USE_ITEM;
                    m_state.party_mode = BattlePartyMode::USE_ITEM;
                    to(BattleAsk::PARTY_LIST);
                }else{
                    m_action.kind = Action::USE_ITEM;
                    close([this, id]{ given(id, m_action); });
                }
            }
            break;
        case BattleAsk::PARTY_LIST:
        case BattleAsk::PARTY_POKEMON:
            party_touched(at);
            break;
        case BattleAsk::PARTY_SUMMARY:
        case BattleAsk::PARTY_MOVES:
        case BattleAsk::PARTY_MOVE_SUMMARY:
            if (in(BattleTouch::CANCEL)){
                to(BattleAsk::PARTY_POKEMON);
            }
            break;
        case BattleAsk::PARTY_RESTORE_PP:
            if (hit_box(BattleTouch::MOVES, 4, at) >= 0){
                m_action.move = (uint8_t)hit_box(BattleTouch::MOVES, 4, at);
                close([this, id]{ given(id, m_action); });
            }
            break;
        case BattleAsk::PARTY_LEARN_MOVE:{
            const int slot = hit_box(BattleTouch::MOVES, 4, at);
            if (slot >= 0){
                m_forget = (uint8_t)slot;
                to(BattleAsk::PARTY_CONFIRM_MOVE);
            }else if (in(BattleTouch::CANCEL) || in(BattleTouch::NEW_MOVE)){
                close([this]{ ask(BattleQuestion::GIVE_UP_MOVE, m_state.new_move); });
            }
            break;
        }
        case BattleAsk::PARTY_CONFIRM_MOVE:
            if (in(BattleTouch::CANCEL)){
                to(BattleAsk::PARTY_LEARN_MOVE);
            }else if (in(BattleTouch::FORGET)){
                if (is_hidden_machine_move(party()[m_learner].moves[m_forget].id)){
                    mistake("wants to forget a hidden machine");
                    m_after_message = BattleAsk::PARTY_LEARN_MOVE;
                    to(BattleAsk::SUB_MENU_MESSAGE);
                }else{
                    const uint16_t move = m_state.new_move;
                    close([this, move]{ say(60); then([this, move]{ learn_in(m_forget, move); }); });
                }
            }
            break;
        case BattleAsk::SUB_MENU_MESSAGE:
            to(m_after_message);
            break;
        case BattleAsk::LEVEL_UP_BOX:
        case BattleAsk::DEX_PAGE:
            close([]{});
            break;
        case BattleAsk::BUSY:
        case BattleAsk::NAMING:
            break;
        }
    }

    void party_touched(Touch at){
        const auto in = [&](const TouchBox& box){ return box.contains(at.x, at.y); };
        const uint8_t id = m_state.asked_battler;
        const bool must = m_state.party_mode == BattlePartyMode::MUST_CHOOSE;
        if (m_state.ask == BattleAsk::PARTY_LIST){
            if (in(BattleTouch::CANCEL)){
                if (!must){
                    to(m_state.party_mode == BattlePartyMode::USE_ITEM ? BattleAsk::BAG_ITEM : BattleAsk::COMMAND);
                }
                return;
            }
            const int place = hit_box(BattleTouch::PARTY, 6, at);
            if (place < 0 || m_state.party_order[(size_t)place] >= party().size()){
                return;
            }
            m_state.party_selected = (uint8_t)place;
            const uint8_t slot = m_state.party_order[(size_t)place];
            if (m_state.party_mode != BattlePartyMode::USE_ITEM){
                to(BattleAsk::PARTY_POKEMON);
                return;
            }
            const Pokemon& pokemon = party()[slot];
            const ItemFacts& facts = item_facts(m_action.item);
            m_action.slot = slot;
            const bool helps =
                facts.revives() ? pokemon.hp == 0 :
                pokemon.hp != 0 && ((facts.hp != 0 && pokemon.hp < pokemon.max_hp) || (facts.cures != 0 && pokemon.status != 0) || facts.pp != 0);
            if (m_setup.no_effect || !helps){
                if (!m_setup.no_effect){
                    mistake("uses an item for nothing");
                }
                m_refused++;
                m_after_message = BattleAsk::BAG_ITEM;
                to(BattleAsk::SUB_MENU_MESSAGE);
            }else if (facts.pp != 0 && !facts.fills_all_moves()){
                to(BattleAsk::PARTY_RESTORE_PP);
            }else{
                close([this, id]{ given(id, m_action); });
            }
            return;
        }

        if (in(BattleTouch::CANCEL)){
            to(BattleAsk::PARTY_LIST);
        }else if (in(BattleTouch::SUMMARY)){
            to(BattleAsk::PARTY_SUMMARY);
        }else if (in(BattleTouch::SHIFT)){
            const uint8_t slot = m_state.party_order[m_state.party_selected];
            if (must && (m_setup.stays_out >> slot & 1) != 0){
                m_after_message = BattleAsk::PARTY_LIST;
                to(BattleAsk::SUB_MENU_MESSAGE);
            }else if (!can_go_in(slot) || (!must && m_setup.trapped)){
                if (!m_setup.trapped || must){
                    mistake("sends in one that can't");
                }
                m_refused++;
                m_after_message = BattleAsk::PARTY_LIST;
                to(BattleAsk::SUB_MENU_MESSAGE);
            }else if (!must && id == 2 && m_actions[0] && m_actions[0]->kind == Action::SWITCH && m_actions[0]->slot == slot){
                mistake("sends the same one in twice");
                m_refused++;
                m_after_message = BattleAsk::PARTY_LIST;
                to(BattleAsk::SUB_MENU_MESSAGE);
            }else if (must){
                m_setup.stays_out = 0;
                close([this, id, slot]{ send_in(id, slot); });
            }else{
                m_action = Action();
                m_action.kind = Action::SWITCH;
                m_action.slot = slot;
                close([this, id]{ given(id, m_action); });
            }
        }
    }

    void fill_pocket(uint8_t pocket){
        m_state.bag_pocket = pocket;
        m_state.bag_page = 0;
        m_state.bag_items.clear();
        for (const std::vector<ItemStack>& stacks : m_bag.pockets){
            for (const ItemStack& stack : stacks){
                if ((item_facts(stack.item).pockets >> pocket & 1) != 0){
                    m_state.bag_items.emplace_back(stack);
                }
            }
        }
        m_state.bag_pages = (uint8_t)((m_state.bag_items.size() + 5) / 6);
    }

    void answered(bool yes){
        const uint16_t move = m_state.new_move;
        switch (m_state.yes_no){
        case BattleQuestion::FORGET_MOVE:
            if (yes){
                m_state.party_mode = BattlePartyMode::LEARN_MOVE;
                to(BattleAsk::PARTY_LEARN_MOVE);
            }else{
                close([this, move]{ ask(BattleQuestion::GIVE_UP_MOVE, move); });
            }
            break;
        case BattleQuestion::GIVE_UP_MOVE:
            close([this, yes, move]{
                if (yes){
                    m_state.new_move = 0;
                    say(40);
                }else{
                    ask(BattleQuestion::FORGET_MOVE, move);
                }
            });
            break;
        case BattleQuestion::USE_NEXT_POKEMON:
            close([this, yes]{
                if (!yes && m_random() % 2 == 0){
                    end(BattleResult::PLAYER_FLED);
                }else{
                    must_choose(0);
                }
            });
            break;
        case BattleQuestion::SWITCH_POKEMON:
            if (yes){
                mistake("switches before the next enemy");
            }
            close([]{});
            break;
        case BattleQuestion::NICKNAME:
            if (yes){
                mistake("wants to give a nickname");
            }
            close([this, yes]{
                if (yes || m_setup.keyboard){
                    m_naming = NamingState();
                    m_naming.kind = NamingKind::POKEMON;
                    m_naming.max_length = 10;
                    m_naming.cursor_y = 1;
                    m_naming_loops = 0;
                    m_scene = Scene::NAMING;
                    m_memory.show(m_naming, Scene::BATTLE);
                }
            });
            break;
        case BattleQuestion::OTHER:
            //  Only one of the two is right, and it comes until it is given.
            m_unknown++;
            if (yes || m_unknown > 5){
                to(BattleAsk::COMMAND);
            }else{
                close([this]{ ask(BattleQuestion::OTHER); });
            }
            break;
        }
    }
    void must_choose(uint8_t id){
        m_state.asked_battler = id;
        m_state.party_mode = BattlePartyMode::MUST_CHOOSE;
        open(BattleAsk::PARTY_LIST);
    }

    void keyboard_loop(uint16_t fresh){
        m_naming_loops++;
        m_naming.accepts_input = m_naming_loops > 10;
        if (m_naming.accepts_input){
            if ((fresh & BUTTON_START) != 0){
                m_naming.cursor_x = NamingState::COLUMNS - 1;
                m_naming.cursor_y = 0;
            }else if ((fresh & BUTTON_A) != 0 && m_naming.cursor_y == 0){
                m_scene = Scene::BATTLE;
                m_state.ask = BattleAsk::BUSY;
                m_delay = 10;
                return;
            }else if ((fresh & BUTTON_A) != 0){
                m_naming.text += "A";
                mistake("types a letter");
            }
        }
        m_memory.show(m_naming, Scene::BATTLE);
    }

private:
    //
    //  The rules of the battle, as simple as they can be
    //

    void begin_turn(){
        if (m_setup.title && m_state.turn == 1){
            m_steps.clear();
            m_scene = Scene::TITLE;
            m_memory.show(Scene::TITLE);
            return;
        }
        if (m_setup.flees && m_state.turn == 1){
            end(BattleResult::ENEMY_FLED);
            return;
        }
        for (Battler& each : m_state.battlers){
            if (each.taunt_turns != 0){
                each.taunt_turns--;
            }
        }
        m_actions.fill(std::nullopt);
        command(0);
    }
    void command(uint8_t id){
        if (!exists(id) || !mine(id) || battler(id).hp <= 0){
            given(id, std::nullopt);
            return;
        }
        m_state.asked_battler = id;
        for (size_t c = 0; c < 4; c++){
            m_state.max_pp[c] = move_facts(battler(id).moves[c].id).pp;
        }
        if (m_setup.opens != BattleAsk::BUSY){
            fill_pocket(0);
            m_state.bag_selected = Item::POTION;
            m_state.party_mode = BattlePartyMode::SELECT;
            m_state.party_selected = 0;
            m_state.yes_no = BattleQuestion::OTHER;
            open(m_setup.opens);
            m_setup.opens = BattleAsk::BUSY;
            return;
        }
        open(BattleAsk::COMMAND);
    }
    void given(uint8_t id, std::optional<Action> action, bool struggles = false){
        m_actions[id] = action;
        m_struggles[id] = struggles;
        if (id == 0 && exists(2)){
            command(2);
        }else{
            play_turn();
        }
    }

    void play_turn(){
        std::vector<uint8_t> order;
        for (Battler& each : m_state.battlers){
            if (!mine(each.id) && each.hp > 0){
                Action action;
                action.move = pick_move(each);
                action.target = (uint8_t)((each.id & 1) ^ 1);
                if (exists(3) && m_random() % 2 == 0){
                    action.target = (uint8_t)(action.target + 2);
                }
                m_struggles[each.id] = each.moves[action.move].pp == 0;
                m_actions[each.id] = action;
            }
            if (m_actions[each.id]){
                order.emplace_back(each.id);
            }
        }
        std::stable_sort(order.begin(), order.end(), [&](uint8_t a, uint8_t b){
            const bool first = m_actions[a]->kind != Action::MOVE;
            const bool second = m_actions[b]->kind != Action::MOVE;
            return first != second ? first : battler(a).stats[2] > battler(b).stats[2];
        });
        for (const uint8_t id : order){
            then([this, id]{ perform(id); });
        }
        then([this]{ after_turn(); });
    }
    uint8_t pick_move(const Battler& user){
        std::vector<uint8_t> all;
        for (uint8_t c = 0; c < 4; c++){
            if (user.moves[c].id != 0 && user.moves[c].pp != 0){
                all.emplace_back(c);
            }
        }
        return all.empty() ? (uint8_t)0 : all[m_random() % all.size()];
    }

    void perform(uint8_t id){
        Battler& user = battler(id);
        if (user.hp <= 0 || m_state.result != BattleResult::NONE){
            return;
        }
        const Action action = *m_actions[id];
        switch (action.kind){
        case Action::MOVE:
            attack(user, action);
            break;
        case Action::SWITCH:
            send_in(id, action.slot);
            break;
        case Action::RUN_AWAY:
            if ((double)(m_random() % 256) < 256 * run_chance(m_state, user, battler(1), m_runs)){
                end(BattleResult::PLAYER_FLED);
            }else{
                m_runs++;
                say(30);
            }
            break;
        case Action::THROW_BALL:
            use_up(action.item);
            say(100);
            if (m_state.kind != BattleKind::WILD){
                mistake("throws a ball at the Pokemon of a trainer");
            }else if (++m_thrown >= m_setup.caught_by){
                then([this]{
                    m_state.result = BattleResult::CAUGHT;
                    say(60);
                    then([this]{ open(BattleAsk::DEX_PAGE); });
                    say(30);
                    then([this]{ ask(BattleQuestion::NICKNAME); });
                    say(30);
                    then([this]{ end(BattleResult::CAUGHT); });
                });
            }
            break;
        case Action::USE_ITEM:
            use_up(action.item);
            use(user, action);
            say(40);
            break;
        case Action::LEAVE_OPEN:
            break;
        }
    }
    void use(Battler& user, const Action& action){
        const ItemFacts& facts = item_facts(action.item);
        if (facts.boosts != 0){
            for (size_t c = 0; c < 6; c++){
                if ((facts.boosts >> c & 1) != 0){
                    user.stages[c] = (int8_t)std::min(user.stages[c] + 1, 6);
                }
            }
            return;
        }
        Pokemon& pokemon = party()[action.slot];
        const int hp = std::min<int>(pokemon.hp + healed_hp(facts, pokemon.max_hp), pokemon.max_hp);
        pokemon.hp = (uint16_t)hp;
        if (facts.cures != 0){
            pokemon.status = 0;
        }
        for (size_t c = 0; c < 4; c++){
            MoveSlot& move = pokemon.moves[c];
            if (facts.pp != 0 && move.id != 0 && (facts.fills_all_moves() || c == (action.move & 3))){
                move.pp = (uint8_t)std::min<int>(move.pp + facts.filled_pp(), move_facts(move.id).pp);
            }
        }
        for (Battler& each : m_state.battlers){
            if (mine(each.id) && each.party_slot == action.slot){
                each.hp = pokemon.hp;
                each.status = pokemon.status;
                for (size_t c = 0; c < 4; c++){
                    each.moves[c].pp = pokemon.moves[c].pp;
                    each.moves[c].usable = each.moves[c].usable || facts.pp != 0;
                }
            }
        }
    }
    std::vector<Pokemon>& party(){ return m_state.parties[0]; }
    void use_up(uint16_t item){
        bool found = false;
        for (std::vector<ItemStack>& pocket : m_bag.pockets){
            for (size_t c = 0; c < pocket.size(); c++){
                if (pocket[c].item == item && !found){
                    found = true;
                    if (--pocket[c].count == 0){
                        pocket.erase(pocket.begin() + (std::ptrdiff_t)c);
                    }
                    break;
                }
            }
        }
        for (ItemStack& stack : m_used){
            if (stack.item == item){
                stack.count++;
                return;
            }
        }
        m_used.emplace_back(ItemStack{item, 1});
    }

    void attack(Battler& user, const Action& action){
        const bool struggles = m_struggles[user.id];
        BattleMove& slot = user.moves[action.move & 3];
        const uint16_t move = struggles ? STRUGGLE : slot.id;
        const MoveFacts& facts = move_facts(move);
        if (!struggles){
            slot.pp--;
        }
        user.last_move = move;
        say(30);
        std::vector<uint8_t> targets;
        const uint8_t side = (uint8_t)((user.id & 1) ^ 1);
        if (facts.category == MoveClass::STATUS){
            return;
        }
        if (facts.range == MoveRange::BOTH_FOES || facts.range == MoveRange::ALL_OTHERS){
            targets = {side, (uint8_t)(side + 2)};
            if (facts.range == MoveRange::ALL_OTHERS){
                targets.emplace_back((uint8_t)(user.id ^ 2));
            }
        }else{
            const uint8_t target = exists(2) ? action.target : side;
            targets = {exists(target) && battler(target).hp > 0 ? target : (uint8_t)(target ^ 2)};
        }
        for (const uint8_t id : targets){
            if (!exists(id) || battler(id).hp <= 0){
                continue;
            }
            Battler& target = battler(id);
            if ((int)(m_random() % 100) >= hit_chance(m_state, user, target, move)){
                say(30);
                continue;
            }
            Strike hit;
            hit.user = &user;
            hit.target = &target;
            hit.move = move;
            hit.roll = (int)(m_random() % 16);
            hit.critical = m_random() % 16 == 0;
            target.hp = std::max(0, target.hp - strike(m_state, hit).damage);
            say(20);
            if (target.hp == 0){
                say(40);
            }
        }
        if (facts.is(MoveEffect::EXPLOSION)){
            user.hp = 0;
        }
        if (struggles){
            user.hp = std::max(0, user.hp - user.max_hp / 4);
        }
    }

    int able(uint8_t side){
        int count = 0;
        for (const Pokemon& pokemon : m_state.parties[side]){
            count += pokemon.hp > 0 && !pokemon.egg ? 1 : 0;
        }
        return count;
    }
    void after_turn(){
        if (m_state.result != BattleResult::NONE){
            return;
        }
        sync();
        for (const uint8_t id : {(uint8_t)1, (uint8_t)3}){
            if (exists(id) && battler(id).hp <= 0 && !m_paid[id]){
                m_paid[id] = true;
                const uint16_t species = battler(id).species;
                const uint8_t level = battler(id).level;
                then([this, species, level]{ experience(species, level); });
            }
        }
        then([this]{ replace(); });
    }
    void replace(){
        sync();
        if (able(0) == 0){
            end(BattleResult::LOST);
            return;
        }
        if (able(1) == 0){
            end(BattleResult::WON);
            return;
        }
        for (const uint8_t id : {(uint8_t)0, (uint8_t)2}){
            if (!exists(id) || !mine(id) || battler(id).hp > 0){
                continue;
            }
            then([this, id]{
                bool any = false;
                for (uint8_t slot = 0; slot < party().size(); slot++){
                    any = any || can_go_in(slot);
                }
                if (!any){
                    return;
                }
                m_state.asked_battler = id;
                if (m_state.kind == BattleKind::WILD){
                    ask(BattleQuestion::USE_NEXT_POKEMON);
                }else{
                    must_choose(id);
                }
            });
        }
        for (const uint8_t id : {(uint8_t)1, (uint8_t)3}){
            if (!exists(id) || battler(id).hp > 0){
                continue;
            }
            for (uint8_t slot = 0; slot < m_state.parties[1].size(); slot++){
                const bool there = battler(1).party_slot == slot || (exists(3) && battler(3).party_slot == slot);
                if (m_state.parties[1][slot].hp > 0 && !there){
                    if (m_setup.shift && able(0) > 1 && !exists(2)){
                        then([this]{ ask(BattleQuestion::SWITCH_POKEMON); });
                    }
                    then([this, id, slot]{
                        battler(id) = battler_of(m_state.parties[1][slot], id, slot);
                        m_paid[id] = false;
                    });
                    say(60);
                    break;
                }
            }
        }
        then([this]{
            if (m_state.result == BattleResult::NONE){
                m_state.turn++;
                begin_turn();
            }
        });
    }
    void send_in(uint8_t id, uint8_t slot){
        const uint8_t before = battler(id).party_slot;
        sync();
        battler(id) = battler_of(party()[slot], id, slot);
        uint8_t* const order = m_state.party_order.data();
        std::swap(*std::find(order, order + 6, before), *std::find(order, order + 6, slot));
        say(40);
    }

    void experience(uint16_t species, uint8_t level){
        const uint8_t slot = battler(0).hp > 0 || !exists(2) || m_state.has_partner ? battler(0).party_slot : battler(2).party_slot;
        if (party()[slot].hp == 0){
            return;
        }
        party()[slot].experience += (uint32_t)species_facts(species).experience * level / 7 * (m_state.kind == BattleKind::TRAINER ? 3 : 2) / 2;
        say(40);
        then([this, slot]{ level_up(slot); });
    }
    void level_up(uint8_t slot){
        Pokemon& pokemon = party()[slot];
        const SpeciesFacts& facts = species_facts(pokemon.species);
        if (pokemon.level >= 100 || pokemon.experience < experience_for(facts.growth, pokemon.level + 1)){
            return;
        }
        pokemon.level++;
        m_levels = true;
        const std::array<uint16_t, 6> stats = stats_of(base_stats(pokemon.species, 0), pokemon.level, pokemon.ivs, pokemon.nature());
        const uint16_t more = (uint16_t)(stats[0] - pokemon.max_hp);
        pokemon.max_hp = stats[0];
        pokemon.hp = (uint16_t)(pokemon.hp + more);
        std::copy(stats.begin() + 1, stats.end(), pokemon.stats.begin());
        for (Battler& each : m_state.battlers){
            if (mine(each.id) && each.party_slot == slot){
                each.level = pokemon.level;
                each.max_hp = pokemon.max_hp;
                each.hp = pokemon.hp;
                each.stats = pokemon.stats;
            }
        }
        say(40);
        then([this]{ open(BattleAsk::LEVEL_UP_BOX); });
        then([this]{ open(BattleAsk::LEVEL_UP_BOX); });
        for (const LevelMove& learns : level_moves(pokemon.species)){
            if (learns.level == pokemon.level){
                const uint16_t move = learns.move;
                then([this, slot, move]{ learn(slot, move); });
            }
        }
        then([this, slot]{ level_up(slot); });
    }
    void learn(uint8_t slot, uint16_t move){
        m_learner = slot;
        for (const MoveSlot& known : party()[slot].moves){
            if (known.id == move){
                return;
            }
        }
        for (uint8_t c = 0; c < 4; c++){
            if (party()[slot].moves[c].id == 0){
                learn_in(c, move);
                return;
            }
        }
        say(100);
        then([this, move]{ ask(BattleQuestion::FORGET_MOVE, move); });
    }
    void learn_in(uint8_t place, uint16_t move){
        m_state.new_move = 0;
        m_learned.emplace_back(move);
        party()[m_learner].moves[place] = MoveSlot{move, move_facts(move).pp, 0};
        for (Battler& each : m_state.battlers){
            if (mine(each.id) && each.party_slot == m_learner){
                each.moves[place] = BattleMove{move, move_facts(move).pp, 0, true};
            }
        }
        say(40);
    }

private:
    //
    //  The end
    //

    void end(BattleResult result){
        m_steps.clear();
        m_state.result = result;
        say(result == BattleResult::PLAYER_FLED ? 30 : 90);
        then([this]{ m_state.phase = BattlePhase::ENDING; });
        say(10);
        for (uint8_t slot = 0; slot < m_state.parties[0].size() && m_levels && result == BattleResult::WON; slot++){
            then([this, slot]{ evolve(slot); });
        }
        then([this]{ m_state.phase = BattlePhase::DONE; });
        say(10);
        then([this]{
            m_scene = Scene::LOADING;
            m_memory.show(Scene::LOADING);
        });
        say(20);
        then([this]{
            FieldState field;
            field.loaded = true;
            if (m_state.result == BattleResult::LOST){
                //  The text comes before the map.
                field.loaded = false;
                field.tasks = {FieldTask::BLACK_OUT};
            }else{
                field.player_free = true;
            }
            m_scene = Scene::FIELD;
            m_memory.show_field(field);
        });
    }

    void evolve(uint8_t slot){
        const Pokemon& pokemon = party()[slot];
        const SpeciesFacts& facts = species_facts(pokemon.species);
        if (pokemon.hp == 0 || facts.evolves_into == 0 || pokemon.level < facts.evolves_at){
            return;
        }
        m_learner = slot;
        m_state.phase = BattlePhase::EVOLVING;
        show_battle();
        m_evolution = EvolutionState();
        m_evolution.from = pokemon.species;
        m_evolution.into = facts.evolves_into;
        m_evolution.b_stops_it = true;
        evolution_step(EvolutionStep::PRINTING);
        m_scene = Scene::EVOLUTION;
        m_evolution_moves.clear();
        for (const LevelMove& learns : level_moves(facts.evolves_into)){
            if (learns.level == pokemon.level){
                m_evolution_moves.emplace_back(learns.move);
            }
        }
        m_animated = false;
    }
    void evolution_step(EvolutionStep step){
        m_evolution.step = step;
        m_evolution_loops = 0;
        m_evolution.menu.reset();
        if (step == EvolutionStep::LEARN_MOVE_YES_NO || step == EvolutionStep::STOP_LEARNING_YES_NO){
            MenuState menu;
            menu.values = {0, 1};
            menu.visible = 2;
            menu.cancel_with_b = true;
            menu.accepts_input = true;
            m_evolution.menu = menu;
        }
        m_memory.show(m_evolution, Scene::BATTLE);
    }
    //  True: a text waits for a button.
    bool evolution_loop(uint16_t fresh){
        m_evolution_loops++;
        Pokemon& pokemon = party()[m_learner];
        const bool any = (fresh & (BUTTON_A | BUTTON_B)) != 0;
        //  One B too late, and the evolution is stopped.
        const bool question = m_evolution.step == EvolutionStep::LEARN_MOVE_YES_NO || m_evolution.step == EvolutionStep::STOP_LEARNING_YES_NO;
        if ((fresh & BUTTON_B) != 0 && !question){
            mistake("presses B in an evolution");
        }
        switch (m_evolution.step){
        case EvolutionStep::PRINTING:{
            const bool waits = m_evolution_loops > 20;
            if (!waits || !any){
                return waits;
            }
            if (!m_animated){
                evolution_step(EvolutionStep::ANIMATING);
                return false;
            }
            next_evolution_move();
            return false;
        }
        case EvolutionStep::ANIMATING:
            if (m_evolution_loops > 200){
                m_animated = true;
                m_evolved++;
                pokemon.species = m_evolution.into;
                evolution_step(EvolutionStep::PRINTING);
            }
            return false;
        case EvolutionStep::LEARN_MOVE_YES_NO:
        case EvolutionStep::STOP_LEARNING_YES_NO:{
            const bool first = m_evolution.step == EvolutionStep::LEARN_MOVE_YES_NO;
            const bool yes = (fresh & BUTTON_A) != 0;
            const bool no = !yes && (fresh & BUTTON_B) != 0;
            if (first && yes){
                m_summary = SummaryState();
                m_summary.selecting_move = true;
                m_summary.new_move = m_evolution.new_move;
                m_summary.pokemon = m_learner;
                evolution_step(EvolutionStep::CHOOSE_MOVE);
                m_scene = Scene::SUMMARY;
                m_memory.show(m_summary, Scene::EVOLUTION);
            }else if (first && no){
                evolution_step(EvolutionStep::STOP_LEARNING_YES_NO);
            }else if (yes){
                m_evolution_moves.erase(m_evolution_moves.begin());
                next_evolution_move();
            }else if (no){
                evolution_step(EvolutionStep::LEARN_MOVE_YES_NO);
            }
            return false;
        }
        case EvolutionStep::CHOOSE_MOVE:
            if (!m_summary.accepts_input){
                m_summary.accepts_input = m_evolution_loops > 15;
            }else if ((fresh & BUTTON_DOWN) != 0){
                m_summary.cursor = (m_summary.cursor + 1) % 5;
            }else if ((fresh & BUTTON_A) != 0 && m_summary.cursor < 4){
                m_scene = Scene::EVOLUTION;
                m_learned.emplace_back(m_evolution.new_move);
                pokemon.moves[(size_t)m_summary.cursor] = MoveSlot{m_evolution.new_move, move_facts(m_evolution.new_move).pp, 0};
                m_evolution_moves.erase(m_evolution_moves.begin());
                next_evolution_move();
                return false;
            }else if (any){
                m_scene = Scene::EVOLUTION;
                evolution_step(EvolutionStep::STOP_LEARNING_YES_NO);
                return false;
            }
            m_memory.show(m_summary, Scene::EVOLUTION);
            return false;
        case EvolutionStep::ENDING:
        case EvolutionStep::BUSY:
            if (m_evolution_loops > 20){
                m_scene = Scene::BATTLE;
                for (Battler& each : m_state.battlers){
                    if (mine(each.id) && each.party_slot == m_learner){
                        each = battler_of(pokemon, each.id, m_learner);
                    }
                }
                m_delay = 5;
            }
            return false;
        }
        return false;
    }
    void next_evolution_move(){
        m_evolution.new_move = 0;
        if (m_evolution_moves.empty()){
            evolution_step(EvolutionStep::ENDING);
            return;
        }
        m_evolution.new_move = m_evolution_moves[0];
        evolution_step(EvolutionStep::LEARN_MOVE_YES_NO);
    }

private:
    PretendMemory m_memory;
    Setup m_setup;
    std::mt19937 m_random;
    Bag m_bag;
    BattleState m_state;
    Scene m_scene = Scene::FIELD;
    std::deque<Step> m_steps;
    int m_delay = 0;

    uint64_t m_frames = 0;
    uint32_t m_loops = 0;
    int m_until_loop = 2;
    uint16_t m_held = 0;
    bool m_touching = false;
    uint32_t m_touches = 0;
    uint32_t m_open_loops = 0;

    Action m_action;
    std::array<std::optional<Action>, 4> m_actions;
    std::array<bool, 4> m_struggles{};
    std::array<bool, 4> m_paid{};
    BattleAsk m_after_message = BattleAsk::BAG_ITEM;
    uint8_t m_forget = 0;
    uint8_t m_learner = 0;
    uint32_t m_runs = 0;
    uint32_t m_thrown = 0;
    uint32_t m_unknown = 0;
    bool m_levels = false;

    EvolutionState m_evolution;
    SummaryState m_summary;
    std::vector<uint16_t> m_evolution_moves;
    uint32_t m_evolution_loops = 0;
    bool m_animated = false;
    NamingState m_naming;
    uint32_t m_naming_loops = 0;

    std::vector<ItemStack> m_used;
    std::vector<uint16_t> m_learned;
    std::vector<uint8_t> m_targets;
    uint32_t m_evolved = 0;
    uint32_t m_refused = 0;
    std::string m_mistakes;
};


//
//  Whole battles
//

BattleOutcome::End end_of(BattleResult result){
    switch (result){
    case BattleResult::WON:         return BattleOutcome::End::WON;
    case BattleResult::LOST:        return BattleOutcome::End::LOST;
    case BattleResult::DRAW:        return BattleOutcome::End::DRAW;
    case BattleResult::CAUGHT:      return BattleOutcome::End::CAUGHT;
    case BattleResult::PLAYER_FLED: return BattleOutcome::End::RAN;
    case BattleResult::ENEMY_FLED:  return BattleOutcome::End::ENEMY_FLED;
    case BattleResult::NONE:        break;
    }
    return BattleOutcome::End::UNKNOWN;
}
bool same_items(std::vector<ItemStack> a, std::vector<ItemStack> b){
    const auto before = [](const ItemStack& x, const ItemStack& y){ return x.item < y.item; };
    std::sort(a.begin(), a.end(), before);
    std::sort(b.begin(), b.end(), before);
    return a == b;
}

struct Played{
    BattleOutcome outcome;
    std::string error;
    std::string log;
    bool finished = false;

    bool says(const std::string& text) const{ return log.find(text) != std::string::npos; }
    uint32_t times(const std::string& text) const{
        uint32_t count = 0;
        for (size_t at = log.find(text); at != std::string::npos; at = log.find(text, at + 1)){
            count++;
        }
        return count;
    }
};
//  Plays it, and looks whether what the driver tells is what happened.
Played play(PretendGame& game, const BattlePlan& plan, Failures& failures){
    Played played;
    try{
        played.outcome = play_battle(game, plan, [&](const std::string& line){ played.log += "    " + line + "\n"; });
        played.finished = true;
    }catch (const BattleError& error){
        played.error = error.what();
    }
    failures.check(game.mistakes().empty(), "mistakes: " + game.mistakes() + played.log);
    if (!played.finished || played.outcome.end == BattleOutcome::End::LEFT_OPEN){
        return played;
    }
    const BattleOutcome& outcome = played.outcome;
    failures.check(outcome.end == end_of(game.result()), std::string("the end is ") + to_string(outcome.end) + " instead of " + to_string(end_of(game.result())) + "\n" + played.log);
    failures.check(same_items(outcome.used, game.used()), "other items were used: " + describe(outcome) + "\n" + played.log);
    failures.check(outcome.learned.size() == game.learned().size(), "learned " + std::to_string(outcome.learned.size()) + " moves instead of " + std::to_string(game.learned().size()) + "\n" + played.log);
    for (size_t c = 0; c < outcome.learned.size() && c < game.learned().size(); c++){
        failures.equal((int)outcome.learned[c].move, (int)game.learned()[c], "the move that was learned");
    }
    failures.equal((uint32_t)outcome.evolved.size(), game.evolved(), "evolutions");
    //  Every "no" of the game is noticed, and nothing else is taken for one.
    failures.check(played.times("The game doesn't allow that") == game.refused(), "the game refused " + std::to_string(game.refused()) + " times\n" + played.log);
    failures.check(outcome.turns == game.turns() + 1 || outcome.turns == game.turns(), "turns: " + std::to_string(outcome.turns) + " instead of " + std::to_string(game.turns() + 1));
    return played;
}
Played play_on(const Setup& setup, const BattlePlan& plan, Failures& failures){
    PretendGame game(failures.game, setup);
    Played played = play(game, plan, failures);
    failures.check(played.finished, "an error: " + played.error + "\n" + played.log);
    return played;
}


//  The same test for each game that is known.
class GameTest : public UnitTest{
public:
    GameTest(const std::string& name, const Gen4Layout& game)
        : UnitTest(&game == &gen4_layouts()[0] ? name : name + " (" + game.game_code + ")")
        , m_game(game)
    {}

protected:
    const Gen4Layout& m_game;
};


class Test_Battles : public GameTest{
public:
    explicit Test_Battles(const Gen4Layout& game)
        : GameTest("AIPlaysAll::DsStoryBattle: whole battles against a made-up game", game)
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        Failures failures(m_game);
        for (const Faults& faults : ALL_FAULTS){
            for (uint32_t seed = 1; seed <= 3; seed++){
                failures.at(std::string(faults.name) + ", " + std::to_string(seed));
                trainers(failures, faults, seed);
                losing(failures, faults, seed);
                hard(failures, faults, seed);
                running(failures, faults, seed);
                catching(failures, faults, seed);
                refusing(failures, faults, seed);
                next_one(failures, faults, seed);
                doubles(failures, faults, seed);
                surprises(failures, faults, seed);
            }
        }
        return failures.result();
    }

private:
    static Setup setup_of(const Faults& faults, uint32_t seed){
        Setup setup;
        setup.faults = faults;
        setup.seed = seed;
        return setup;
    }

    //  Three Pokemon of a trainer: levels, a move that is learned for another
    //  one, an evolution that brings one more, "will you switch?".
    static void trainers(Failures& failures, const Faults& faults, uint32_t seed){
        Setup setup = setup_of(faults, seed);
        setup.party = {pokemon_of(CHIMCHAR, 13, {SCRATCH, LEER, EMBER, GROWL}), pokemon_of(BIDOOF, 5, {TACKLE})};
        setup.party[0].experience = experience_for(GrowthRate::MEDIUM_SLOW, 14) - 60;
        setup.enemies = {pokemon_of(TURTWIG, 9, {TACKLE}), pokemon_of(STARLY, 9, {TACKLE, GROWL}), pokemon_of(BIDOOF, 8, {TACKLE})};
        setup.shift = seed % 2 == 0;
        setup.bag = bag_of({{Item::POTION, 3}});
        const Played played = play_on(setup, BattlePlan(), failures);
        const BattleOutcome& outcome = played.outcome;
        if (outcome.end == BattleOutcome::End::WON){
            failures.check(outcome.enemies == std::vector<uint16_t>{TURTWIG, STARLY, BIDOOF}, "saw other enemies\n" + played.log);
            failures.check(outcome.evolved.size() == 1 && outcome.evolved[0].into == MONFERNO, "Chimchar hasn't evolved\n" + played.log);
            bool learned = false;
            for (const BattleOutcome::Learned& each : outcome.learned){
                learned = learned || (each.move == MACH_PUNCH && (each.forgot == LEER || each.forgot == GROWL));
            }
            failures.check(learned, "Mach Punch wasn't learned for Leer or Growl\n" + played.log);
        }
        failures.check(outcome.trainers[1] == 246 && outcome.kind == BattleKind::TRAINER, "another trainer");

        //  The same with a list that wants to keep the four: no new move, in the
        //  battle and in the evolution.
        BattlePlan plan;
        plan.wishes = {MoveWish{CHIMCHAR, {EMBER, SCRATCH, LEER, GROWL}}};
        const Played keeps = play_on(setup, plan, failures);
        failures.check(keeps.outcome.learned.empty(), "learned a move that isn't on the list\n" + keeps.log);
        failures.check(keeps.outcome.end != BattleOutcome::End::WON || keeps.outcome.evolved.size() == 1, "Chimchar hasn't evolved without a new move\n" + keeps.log);

        //  One that it doesn't want in the battle itself: "no", and "yes, give it up".
        setup.party = {pokemon_of(BIDOOF, 12, {TACKLE, SCRATCH, EMBER, GROWL})};
        setup.party[0].experience = experience_for(species_facts(BIDOOF).growth, 13) - 5;
        setup.enemies = {pokemon_of(STARLY, 5, {GROWL}), pokemon_of(STARLY, 5, {GROWL})};
        plan.wishes = {MoveWish{BIDOOF, {TACKLE, SCRATCH, EMBER, GROWL}}};
        const Played without = play_on(setup, plan, failures);
        failures.check(without.outcome.end == BattleOutcome::End::WON && without.outcome.learned.empty() && without.says("New move"), "a move that isn't wanted in the battle\n" + without.log);
    }

    static void losing(Failures& failures, const Faults& faults, uint32_t seed){
        Setup setup = setup_of(faults, seed);
        setup.party = {pokemon_of(CHIMCHAR, 8, {SCRATCH, EMBER}), pokemon_of(BIDOOF, 5, {TACKLE}), pokemon_of(STARLY, 5, {TACKLE})};
        setup.enemies = {pokemon_of(GARCHOMP, 60, {EARTHQUAKE, ROCK_SLIDE})};
        const Played played = play_on(setup, BattlePlan(), failures);
        failures.check(played.outcome.lost(), "a battle that can't be won was " + describe(played.outcome));
    }

    //  With items, more than one page of them, and with a helper that goes in.
    static void hard(Failures& failures, const Faults& faults, uint32_t seed){
        Setup setup = setup_of(faults, seed);
        setup.party = {pokemon_of(INFERNAPE, 38, {FLAMETHROWER, CLOSE_COMBAT, EARTHQUAKE, MACH_PUNCH}), pokemon_of(BIBAREL, 15, {TACKLE}), pokemon_of(BIDOOF, 5, {TACKLE})};
        setup.enemies = {pokemon_of(GARCHOMP, 42, {EARTHQUAKE, TACKLE}), pokemon_of(LUXIO, 40, {THUNDERBOLT, TACKLE}), pokemon_of(SCYTHER, 40, {AERIAL_ACE})};
        setup.bag = bag_of({
            {Item::POTION, 9}, {Item::FULL_RESTORE, 1}, {Item::SUPER_POTION, 2}, {Item::MAX_REVIVE, 1}, {30, 2}, {31, 2}, {32, 3}, {33, 1}, {Item::HYPER_POTION, 8},
            {Item::REVIVE, 4}, {Item::X_ATTACK, 2}, {Item::X_SPEED, 2}, {Item::X_SP_DEF, 2}, {Item::POKE_BALL, 9},
        });
        BattlePlan plan;
        plan.hard = true;
        plan.fighters = {0};
        const Played played = play_on(setup, plan, failures);
        failures.check(!played.outcome.used.empty() || played.outcome.end == BattleOutcome::End::WON, "lost without a single item\n" + played.log);
        //  No more of them than it may use.
        plan.max_heals = 2;
        plan.max_revives = 1;
        plan.max_boosts = 1;
        const Played few = play_on(setup, plan, failures);
        uint32_t count = 0;
        for (const ItemStack& stack : few.outcome.used){
            count += stack.count;
        }
        failures.check(count <= 4, "used " + std::to_string(count) + " items\n" + few.log);
        plan = BattlePlan();
        plan.hard = true;
        plan.fighters = {0};

        //  What it needs is on the second page.
        setup.party = {pokemon_of(BIBAREL, 40, {SURF, TACKLE}), pokemon_of(BIDOOF, 5, {TACKLE})};
        setup.party[0].hp = 30;
        setup.enemies = {pokemon_of(LUXIO, 38, {TACKLE}), pokemon_of(BRONZOR, 36, {TACKLE})};
        setup.bag = bag_of({{Item::POTION, 1}, {30, 1}, {31, 1}, {32, 1}, {33, 1}, {43, 1}, {Item::HYPER_POTION, 4}});
        plan.keep = {{30, 1}, {31, 1}, {32, 1}, {33, 1}, {43, 1}};
        const Played second = play_on(setup, plan, failures);
        bool used = false;
        for (const ItemStack& stack : second.outcome.used){
            used = used || stack.item == Item::HYPER_POTION;
        }
        failures.check(used, "doesn't use what is on the second page\n" + second.log);
        //  And it isn't there.
        setup.missing = Item::HYPER_POTION;
        play_on(setup, plan, failures);
    }

    static void running(Failures& failures, const Faults& faults, uint32_t seed){
        Setup setup = setup_of(faults, seed);
        setup.kind = BattleKind::WILD;
        setup.party = {pokemon_of(TURTWIG, 12, {TACKLE, CUT}), pokemon_of(BIDOOF, 4, {TACKLE})};
        setup.enemies = {pokemon_of(STARLY, 14, {TACKLE, GROWL})};
        Played played = play_on(setup, BattlePlan(), failures);
        failures.check(played.outcome.end != BattleOutcome::End::WON || played.outcome.turns > 2, "didn't run\n" + played.log);
        //  When it can't, it fights, and asks only once.
        setup.trapped = true;
        played = play_on(setup, BattlePlan(), failures);
        failures.check(played.times("no running away") == 1, "didn't see at once that it can't run\n" + played.log);
        failures.check(played.outcome.end != BattleOutcome::End::RAN || played.outcome.turns > 0, "ran away though it can't\n" + played.log);
        //  The first battle has only Fight.
        setup.trapped = false;
        setup.first_battle = true;
        setup.party = {pokemon_of(CHIMCHAR, 5, {SCRATCH, LEER})};
        setup.enemies = {pokemon_of(STARLY, 2, {TACKLE, GROWL})};
        setup.bag = bag_of({{Item::POTION, 3}});
        played = play_on(setup, BattlePlan(), failures);
        failures.check(played.outcome.end == BattleOutcome::End::WON && played.outcome.turns < 9, "the first battle\n" + played.log);
    }

    static void catching(Failures& failures, const Faults& faults, uint32_t seed){
        Setup setup = setup_of(faults, seed);
        setup.kind = BattleKind::WILD;
        setup.party = {pokemon_of(LUXIO, 20, {TACKLE, THUNDERBOLT})};
        setup.enemies = {pokemon_of(BIDOOF, 5, {TACKLE, GROWL})};
        setup.bag = bag_of({{Item::POKE_BALL, 5}, {Item::GREAT_BALL, 1}});
        setup.keyboard = seed % 2 == 0;
        BattlePlan plan;
        plan.wanted = {BIDOOF};
        Played played = play_on(setup, plan, failures);
        failures.check(played.outcome.end == BattleOutcome::End::CAUGHT && played.outcome.caught == BIDOOF, "didn't catch it\n" + played.log);
        uint32_t balls = 0;
        for (const ItemStack& stack : played.outcome.used){
            balls += stack.count;
        }
        failures.equal(balls, 3u, "balls");
        //  No balls left: runs.
        setup.caught_by = 100;
        played = play_on(setup, plan, failures);
        failures.check(played.outcome.end == BattleOutcome::End::RAN, "goes on without balls\n" + played.log);

        //  A shiny one for the player: not a touch.
        setup.shiny = true;
        plan.shiny = ShinyPolicy::STOP;
        PretendGame game(failures.game, setup);
        played = play(game, plan, failures);
        failures.check(played.finished && played.outcome.end == BattleOutcome::End::LEFT_OPEN && played.outcome.shiny && game.touches() == 0, "a shiny one\n" + played.log);
    }

    //  What the game doesn't allow, though it looks as if it did.
    static void refusing(Failures& failures, const Faults& faults, uint32_t seed){
        Setup setup = setup_of(faults, seed);
        setup.party = {pokemon_of(MONFERNO, 25, {FLAME_WHEEL, SCRATCH, LEER}), pokemon_of(BIDOOF, 5, {TACKLE})};
        setup.enemies = {pokemon_of(TURTWIG, 17, {TACKLE}), pokemon_of(SHINX, 17, {TACKLE})};
        setup.refuses = {FLAME_WHEEL};
        PretendGame game(failures.game, setup);
        Played played = play(game, BattlePlan(), failures);
        failures.check(played.finished && game.refused() > 0 && played.outcome.end == BattleOutcome::End::WON, "a move that is refused\n" + played.error + played.log);
        failures.check(game.refused() <= played.outcome.turns, "tries a move that is refused again in the same turn\n" + played.log);

        //  Two of them: both are kept in mind.
        setup.party[0] = pokemon_of(MONFERNO, 25, {FLAME_WHEEL, MACH_PUNCH, SCRATCH, LEER});
        setup.refuses = {FLAME_WHEEL, MACH_PUNCH, LEER};
        PretendGame twice(failures.game, setup);
        played = play(twice, BattlePlan(), failures);
        failures.check(played.finished && twice.refused() > 0 && twice.refused() <= played.outcome.turns * 2, "two moves that are refused\n" + played.error + played.log);
        setup.refuses = {FLAME_WHEEL};

        //  The only one: somebody else goes in.
        setup.party = {pokemon_of(MONFERNO, 22, {FLAME_WHEEL}), pokemon_of(LUXIO, 25, {TACKLE, THUNDERBOLT})};
        BattlePlan both;
        both.fighters = {0, 1};
        both.hard = true;
        play_on(setup, both, failures);

        //  An item that has no effect.
        setup.refuses.clear();
        setup.no_effect = true;
        setup.bag = bag_of({{Item::POTION, 2}, {Item::HYPER_POTION, 5}});
        setup.party[0].hp = 6;
        BattlePlan plan;
        plan.hard = true;
        plan.fighters = {0};
        setup.enemies = {pokemon_of(BIBAREL, 28, {TACKLE}), pokemon_of(SHINX, 20, {TACKLE})};
        played = play_on(setup, plan, failures);
        failures.check(played.outcome.used.empty(), "used an item without an effect\n" + played.log);
        failures.check(played.times("has no effect") <= played.outcome.turns * 2, "tries an item without an effect again in the same turn\n" + played.log);

        //  Hardly any PP: ends with Struggle.
        setup = setup_of(faults, seed);
        setup.party = {pokemon_of(GEODUDE, 30, {TACKLE, LEER})};
        setup.party[0].moves[0].pp = 1;
        setup.party[0].moves[1].pp = 0;
        setup.enemies = {pokemon_of(BIBAREL, 18, {GROWL, TACKLE})};
        played = play_on(setup, BattlePlan(), failures);
        failures.check(played.outcome.turns >= 2, "Struggle\n" + played.log);
        //  In a hard one there are items for it: for one move, and for all of them.
        setup.party = {pokemon_of(GEODUDE, 30, {LEER, TACKLE, ROCK_SLIDE})};
        setup.enemies = {pokemon_of(BIBAREL, 26, {GROWL, TACKLE})};
        plan.hard = true;
        plan.fighters = {0};
        for (const uint16_t item : {(uint16_t)38, (uint16_t)39, (uint16_t)40, (uint16_t)41}){
            setup.party[0].moves[1].pp = 0;
            setup.party[0].moves[2].pp = item < 40 ? 1 : 0;
            setup.bag = bag_of({{item, 1}});
            played = play_on(setup, plan, failures);
            failures.check(same_items(played.outcome.used, {{item, 1}}), std::string("no ") + item_name(item) + "\n" + played.log);
        }
    }

    //  After a faint the game doesn't take the first three that it gets.
    static void next_one(Failures& failures, const Faults& faults, uint32_t seed){
        Setup setup = setup_of(faults, seed);
        setup.party = {pokemon_of(CHIMCHAR, 8, {SCRATCH, EMBER}), pokemon_of(BIDOOF, 12, {TACKLE}), pokemon_of(STARLY, 12, {TACKLE}), pokemon_of(SHINX, 10, {TACKLE}), pokemon_of(SHINX, 6, {TACKLE})};
        setup.party[0].hp = 1;
        setup.enemies = {pokemon_of(GARCHOMP, 60, {EARTHQUAKE})};
        setup.stays_out = 1 << 1 | 1 << 2 | 1 << 3;
        const Played played = play_on(setup, BattlePlan(), failures);
        failures.check(played.outcome.lost() && played.times("goes in") >= 4, "the next one is refused\n" + played.log);
    }

    static void doubles(Failures& failures, const Faults& faults, uint32_t seed){
        //  Two of our own against a trainer's three.
        Setup setup = setup_of(faults, seed);
        setup.doubles = true;
        setup.party = {pokemon_of(MONFERNO, 22, {FLAME_WHEEL, MACH_PUNCH, SCRATCH}), pokemon_of(LUXIO, 20, {TACKLE, THUNDERBOLT}), pokemon_of(BIDOOF, 5, {TACKLE})};
        setup.enemies = {pokemon_of(BIDOOF, 17, {TACKLE}), pokemon_of(STARLY, 17, {TACKLE}), pokemon_of(TURTWIG, 18, {TACKLE, CUT})};
        setup.bag = bag_of({{Item::SUPER_POTION, 3}});
        play_on(setup, BattlePlan(), failures);
        //  With somebody else beside us: only ours is asked.
        setup.doubles = false;
        setup.party = {pokemon_of(MONFERNO, 22, {FLAME_WHEEL, MACH_PUNCH, ROCK_SLIDE}), pokemon_of(BIDOOF, 5, {TACKLE})};
        setup.partner = {pokemon_of(LUXIO, 22, {TACKLE})};
        play_on(setup, BattlePlan(), failures);
        //  The one that the move hits, wherever it stands.
        setup.party = {pokemon_of(LUXIO, 30, {THUNDERBOLT}), pokemon_of(BIDOOF, 5, {TACKLE})};
        setup.partner = {pokemon_of(BIDOOF, 5, {GROWL})};
        for (const uint8_t flies : {(uint8_t)1, (uint8_t)3}){
            setup.enemies = {pokemon_of(GEODUDE, 17, {TACKLE}), pokemon_of(GEODUDE, 17, {TACKLE})};
            setup.enemies[flies / 2] = pokemon_of(STARLY, 40, {TACKLE});
            PretendGame game(failures.game, setup);
            const Played played = play(game, BattlePlan(), failures);
            failures.check(played.finished && !game.targets().empty() && game.targets()[0] == flies, "hits the wrong one\n" + played.error + played.log);
        }
        //  Two wild ones: running is the first one's choice.
        setup.partner.clear();
        setup.doubles = true;
        setup.kind = BattleKind::WILD;
        setup.party = {pokemon_of(TURTWIG, 8, {TACKLE}), pokemon_of(BIDOOF, 8, {TACKLE})};
        setup.enemies = {pokemon_of(STARLY, 14, {TACKLE, GROWL}), pokemon_of(STARLY, 14, {TACKLE, GROWL})};
        play_on(setup, BattlePlan(), failures);
    }

    static void surprises(Failures& failures, const Faults& faults, uint32_t seed){
        Setup setup = setup_of(faults, seed);
        setup.party = {pokemon_of(MONFERNO, 22, {FLAME_WHEEL, SCRATCH}), pokemon_of(BIDOOF, 5, {TACKLE})};
        setup.enemies = {pokemon_of(TURTWIG, 15, {TACKLE}), pokemon_of(STARLY, 15, {TACKLE})};
        setup.bag = bag_of({{Item::POTION, 3}, {Item::HYPER_POTION, 3}});
        //  A menu is open that nobody opened, or a question that isn't known.
        for (const BattleAsk opens : {
            BattleAsk::MOVE, BattleAsk::BAG_POCKET, BattleAsk::BAG_ITEM, BattleAsk::BAG_USE, BattleAsk::PARTY_LIST, BattleAsk::PARTY_POKEMON,
            BattleAsk::PARTY_SUMMARY, BattleAsk::PARTY_MOVES, BattleAsk::PARTY_MOVE_SUMMARY, BattleAsk::YES_NO,
        }){
            setup.opens = opens;
            const Played played = play_on(setup, BattlePlan(), failures);
            failures.check(played.outcome.end == BattleOutcome::End::WON, std::string("with an open menu: ") + to_string(opens) + "\n" + played.log);
        }
        //  The page of one that shouldn't go in.
        setup.opens = BattleAsk::PARTY_POKEMON;
        setup.party = {pokemon_of(MONFERNO, 22, {FLAME_WHEEL}), pokemon_of(BIBAREL, 24, {SURF})};
        setup.enemies = {pokemon_of(GEODUDE, 24, {NIGHT_SHADE}), pokemon_of(GEODUDE, 24, {NIGHT_SHADE})};
        BattlePlan both;
        both.hard = true;
        both.fighters = {0, 1};
        const Played changes = play_on(setup, both, failures);
        failures.check(changes.says("goes back"), "Monferno stays in\n" + changes.log);
        //  The enemy goes away.
        setup.opens = BattleAsk::BUSY;
        setup.kind = BattleKind::WILD;
        setup.enemies = {pokemon_of(BRONZOR, 40, {GROWL})};
        setup.flees = true;
        BattlePlan plan;
        plan.wild = WildPolicy::FIGHT;
        const Played played = play_on(setup, plan, failures);
        failures.check(played.outcome.end == BattleOutcome::End::ENEMY_FLED, "the enemy hasn't fled\n" + played.log);
    }
};


//  Any battle at all: it must come to an end, and the driver must know which.
class Test_ManyBattles : public GameTest{
public:
    explicit Test_ManyBattles(const Gen4Layout& game)
        : GameTest("AIPlaysAll::DsStoryBattle: any battle comes to an end", game)
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        Failures failures(m_game);
        std::mt19937 random(20261229);
        constexpr uint16_t SPECIES[] = {GEODUDE, SCYTHER, TURTWIG, CHIMCHAR, MONFERNO, PIPLUP, STARLY, BIDOOF, BIBAREL, SHINX, LUXIO, BRONZOR, GLACEON};
        constexpr uint16_t MOVES[] = {
            SCRATCH, CUT, TACKLE, LEER, GROWL, EMBER, FLAMETHROWER, SURF, HYPER_BEAM, THUNDERBOLT, EARTHQUAKE, NIGHT_SHADE,
            SELF_DESTRUCT, FURY_SWIPES, ROCK_SLIDE, SUPER_FANG, FLAME_WHEEL, MACH_PUNCH, TAUNT, AERIAL_ACE, CLOSE_COMBAT, ICE_FANG,
        };
        const auto some = [&](int level){
            std::vector<uint16_t> moves;
            for (size_t c = 1 + random() % 4; c > 0; c--){
                const uint16_t move = MOVES[random() % std::size(MOVES)];
                if (std::find(moves.begin(), moves.end(), move) == moves.end()){
                    moves.emplace_back(move);
                }
            }
            Pokemon pokemon = pokemon_of(SPECIES[random() % std::size(SPECIES)], std::max(2, level + (int)(random() % 7) - 3), moves);
            pokemon.experience += (uint32_t)(random() % 60);
            return pokemon;
        };
        for (uint32_t round = 0; round < 120; round++){
            Setup setup;
            setup.faults = ALL_FAULTS[random() % std::size(ALL_FAULTS)];
            setup.seed = round;
            failures.at("battle " + std::to_string(round) + ", " + setup.faults.name);
            const int level = 5 + (int)(random() % 40);
            const uint32_t type = random() % 4;
            setup.doubles = type == 0;
            setup.kind = type == 1 ? BattleKind::WILD : BattleKind::TRAINER;
            for (size_t c = 2 + random() % 4; c > 0; c--){
                setup.party.emplace_back(some(level));
            }
            for (size_t c = type == 1 ? 1 : 2 + random() % 3; c > 0; c--){
                setup.enemies.emplace_back(some(level));
            }
            if (type == 2){
                setup.partner = {some(level)};
            }
            setup.shift = random() % 2 == 0;
            setup.trapped = random() % 4 == 0;
            setup.bag = bag_of({{Item::POTION, 3}, {Item::SUPER_POTION, 4}, {Item::FULL_HEAL, 1}, {Item::REVIVE, 2}, {Item::X_ATTACK, 1}, {Item::X_DEFENSE, 2}, {Item::POKE_BALL, 3}});
            BattlePlan plan;
            plan.hard = random() % 2 == 0;
            plan.save_pp = random() % 2 == 0;
            plan.wild = random() % 2 == 0 ? WildPolicy::FIGHT : WildPolicy::RUN;
            if (random() % 3 == 0){
                plan.wanted = {setup.enemies[0].species};
            }
            if (random() % 2 == 0){
                plan.fighters = {(uint8_t)(random() % setup.party.size())};
            }
            play_on(setup, plan, failures);
        }
        return failures.result();
    }
};


//  When nothing helps it must say so, and soon enough.
class Test_BattleErrors : public GameTest{
public:
    explicit Test_BattleErrors(const Gen4Layout& game)
        : GameTest("AIPlaysAll::DsStoryBattle: a battle that hangs is told", game)
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        Failures failures(m_game);
        Setup setup;
        setup.party = {pokemon_of(CHIMCHAR, 10, {SCRATCH, EMBER})};
        setup.enemies = {pokemon_of(STARLY, 9, {TACKLE}), pokemon_of(BIDOOF, 9, {TACKLE})};

        const auto fails_with = [&](const Setup& with, const std::string& words, uint64_t pictures, const std::string& what){
            failures.at(what);
            PretendGame game(failures.game, with);
            const Played played = play(game, BattlePlan(), failures);
            failures.check(!played.finished, "no error");
            failures.check(played.error.find(words) != std::string::npos, "another error: " + played.error);
            failures.check(played.error.find("Chimchar L10") != std::string::npos || with.title, "the error doesn't tell what the game showed: " + played.error);
            failures.check(game.frames() < pictures, "it took " + std::to_string(game.frames()) + " pictures");
        };
        Setup wrong = setup;
        wrong.frozen = true;
        fails_with(wrong, "doesn't answer", 4000, "a menu that takes nothing");
        wrong = setup;
        wrong.silent = true;
        fails_with(wrong, "two minutes", 9000, "nothing comes any more");
        wrong = setup;
        wrong.refuses_all = true;
        fails_with(wrong, "refuses every choice", 20000, "nothing is allowed");
        wrong = setup;
        wrong.title = true;
        fails_with(wrong, "started again", 5000, "the game starts again");

        //  No battle at all.
        failures.at("no battle");
        class Field : public DsConsole{
        public:
            explicit Field(const Gen4Layout& game) : m_memory(game){
                FieldState field;
                field.loaded = true;
                field.player_free = true;
                m_memory.show_field(field);
            }
            virtual void frame(uint16_t, std::optional<Touch>) override{ m_frames++; }
            virtual uint64_t frames() const override{ return m_frames; }
            virtual const uint8_t* ram() const override{ return m_memory.ram(); }
            virtual std::vector<uint32_t> picture() const override{ return {}; }
            virtual std::vector<uint8_t> save_state() override{ return {}; }
            virtual bool load_state(const std::vector<uint8_t>&) override{ return false; }
            virtual void reset() override{}

        private:
            PretendMemory m_memory;
            uint64_t m_frames = 0;
        };
        Field field(m_game);
        std::string error;
        try{
            play_battle(field, BattlePlan());
        }catch (const BattleError& thrown){
            error = thrown.what();
        }
        failures.check(error.find("No battle has begun") != std::string::npos, "another error: " + error);
        return failures.result();
    }
};


//  It must not dawdle: a turn is the game's own time and little more.
class Test_BattleSpeed : public GameTest{
public:
    explicit Test_BattleSpeed(const Gen4Layout& game)
        : GameTest("AIPlaysAll::DsStoryBattle: a battle takes no longer than it must", game)
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        Failures failures(m_game);
        Setup setup;
        setup.party = {pokemon_of(BIBAREL, 30, {TACKLE})};
        setup.enemies = {pokemon_of(BIBAREL, 15, {GROWL}), pokemon_of(BIBAREL, 15, {GROWL}), pokemon_of(BIBAREL, 15, {GROWL})};
        const Played played = play_on(setup, BattlePlan(), failures);
        failures.check(played.outcome.end == BattleOutcome::End::WON, "lost");
        //  The start, the end and the levels; and a turn: two menus and its texts.
        const uint64_t most = 500 + played.outcome.turns * 150;
        failures.check(played.outcome.pictures <= most, std::to_string(played.outcome.pictures) + " pictures for " + std::to_string(played.outcome.turns) + " turns");
        return failures.result();
    }
};


}

void add_tests_DsStoryBattle(UnitTestDatabase& database){
    database.add<Test_Rules>();
    database.add<Test_Choice>();
    for (const Gen4Layout& game : gen4_layouts()){
        //  Pearl's battles have the numbers of Diamond's.
        if (std::string(game.game_code) != "APAE"){
            database.add<Test_Battles>(game);
            database.add<Test_ManyBattles>(game);
            database.add<Test_BattleErrors>(game);
            database.add<Test_BattleSpeed>(game);
        }
    }
}


}
}
}
