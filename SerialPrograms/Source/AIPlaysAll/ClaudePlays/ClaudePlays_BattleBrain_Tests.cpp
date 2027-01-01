/*  AIPlaysAll AI Plays: which move is best in a Pokemon battle, tests
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The damage in these tests was worked out by hand from the games' formula
 *  (the steps are next to each), not with the code.
 *
 */

#include <cmath>
#include <functional>
#include <string>
#include <vector>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "ClaudePlays_BattleBrain.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace ClaudePlays{
namespace BattleBrain{

namespace{

const Generation FIRST = Generation::RED_BLUE_YELLOW;
const Generation SECOND = Generation::GOLD_SILVER_CRYSTAL;
const Generation THIRD = Generation::RUBY_TO_EMERALD;
const Generation GENERATIONS[] = {FIRST, SECOND, THIRD};

std::string generation_words(Generation generation){
    return "generation " + std::to_string((int)generation);
}

//  Collects what is wrong.
struct Checks{
    std::string failures;

    void check(bool good, const std::string& what){
        if (!good && failures.size() < 2000){
            failures += what + ". ";
        }
    }
    UnitTestResult result() const{
        return failures.empty() ? UnitTestResult(true) : UnitTestResult(failures);
    }
};


class Test_Types : public UnitTest{
public:
    Test_Types()
        : UnitTest("ClaudePlays::BattleBrain - the type charts of three generations")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Checks checks;
        const auto is = [&](Generation generation, Type attack, Type first, Type second, double wanted){
            const double effect = effectiveness(generation, attack, first, second);
            checks.check(
                std::abs(effect - wanted) < 1e-9,
                generation_words(generation) + ": " + type_name(attack) + " on " + type_name(first) + "/" +
                    type_name(second) + " is " + std::to_string(effect) + ", not " + std::to_string(wanted)
            );
        };
        const Type none = Type::NONE;
        for (const Generation generation : GENERATIONS){
            const bool old = generation == FIRST;
            //  The same in all.
            is(generation, Type::WATER, Type::FIRE, none, 2);
            is(generation, Type::ELECTRIC, Type::GROUND, none, 0);
            is(generation, Type::GROUND, Type::FLYING, none, 0);
            is(generation, Type::NORMAL, Type::GHOST, none, 0);
            is(generation, Type::FIGHTING, Type::GHOST, none, 0);
            is(generation, Type::GHOST, Type::NORMAL, none, 0);
            is(generation, Type::GHOST, Type::GHOST, none, 2);
            is(generation, Type::DRAGON, Type::DRAGON, none, 2);
            is(generation, Type::NORMAL, Type::ROCK, none, 0.5);
            is(generation, Type::PSYCHIC, Type::PSYCHIC, none, 0.5);
            is(generation, Type::BUG, Type::PSYCHIC, none, 2);
            //  Two types, and one type given twice.
            is(generation, Type::GRASS, Type::ROCK, Type::GROUND, 4);
            is(generation, Type::GRASS, Type::GRASS, Type::POISON, 0.25);
            is(generation, Type::ELECTRIC, Type::WATER, Type::GROUND, 0);
            is(generation, Type::FIRE, Type::GRASS, Type::GRASS, 2);
            is(generation, Type::NONE, Type::ROCK, Type::GHOST, 1);
            //  What changed after generation 1.
            is(generation, Type::GHOST, Type::PSYCHIC, none, old ? 0 : 2);
            is(generation, Type::BUG, Type::POISON, none, old ? 2 : 0.5);
            is(generation, Type::POISON, Type::BUG, none, old ? 2 : 1);
            is(generation, Type::ICE, Type::FIRE, none, old ? 1 : 0.5);
            //  Steel and Dark.
            is(generation, Type::FIRE, Type::STEEL, none, old ? 1 : 2);
            is(generation, Type::POISON, Type::STEEL, none, old ? 1 : 0);
            is(generation, Type::PSYCHIC, Type::DARK, none, old ? 1 : 0);
            is(generation, Type::DARK, Type::GHOST, none, old ? 1 : 2);
            is(generation, Type::GHOST, Type::STEEL, none, old ? 1 : 0.5);
        }
        //  How many places are not 1: that of the whole chart.
        const auto places = [&](Generation generation){
            int count = 0;
            for (int attack = 0; attack < (int)Type::NONE; attack++){
                for (int defender = 0; defender < (int)Type::NONE; defender++){
                    const double effect = effectiveness(generation, (Type)attack, (Type)defender, none);
                    checks.check(effect == 0 || effect == 0.5 || effect == 1 || effect == 2, "an odd place in a chart");
                    count += effect != 1;
                }
            }
            return count;
        };
        checks.check(places(FIRST) == 82, "generation 1 has " + std::to_string(places(FIRST)) + " places that are not 1");
        checks.check(places(SECOND) == 110, "generation 2 has " + std::to_string(places(SECOND)) + " places that are not 1");
        checks.check(places(THIRD) == 110, "generation 3 has " + std::to_string(places(THIRD)) + " places that are not 1");

        for (int type = 0; type < (int)Type::NONE; type++){
            checks.check(type_by_name(type_name((Type)type)) == (Type)type, std::string("the name ") + type_name((Type)type));
        }
        checks.check(type_by_name("PSYCHIC") == Type::PSYCHIC && type_by_name("fire") == Type::FIRE, "a type in other letters");
        checks.check(type_by_name("FIGHT") == Type::FIGHTING, "a type as the game shortens it");
        checks.check(type_by_name("Fairy") == Type::NONE && type_by_name("") == Type::NONE, "a type that is none");
        return checks.result();
    }
};


class Test_Tables : public UnitTest{
public:
    Test_Tables()
        : UnitTest("ClaudePlays::BattleBrain - the moves and species of three generations")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Checks checks;
        for (const Generation generation : GENERATIONS){
            const std::string words = generation_words(generation);
            checks.check(move_by_number(generation, 0).name.empty(), words + ": there is a move 0");
            checks.check(move_by_number(generation, moves_in(generation) + 1).name.empty(), words + ": a move too many");
            checks.check(species_by_number(generation, 0).name.empty(), words + ": there is a species 0");
            checks.check(species_by_number(generation, species_in(generation) + 1).name.empty(), words + ": a species too many");
            for (int number = 1; number <= moves_in(generation); number++){
                const Move move = move_by_number(generation, number);
                checks.check(
                    !move.name.empty() && move.number == number && move.pp >= 1 && move.pp <= 40 &&
                        move.power >= 0 && move.power <= 250 && move.accuracy >= 0 && move.accuracy <= 100 &&
                        move.effect_chance >= 10 && move.effect_chance <= 100,
                    words + ": move " + std::to_string(number) + " (" + move.name + ") is odd"
                );
                const bool changes = move.effect == Effect::RAISES_STATS || move.effect == Effect::LOWERS_STATS;
                checks.check(
                    changes == (move.stat != Stat::NONE && move.stages > 0),
                    words + ": the stats of " + move.name
                );
                checks.check(
                    generation != FIRST || (move.type != Type::DARK && move.type != Type::STEEL),
                    words + ": the type of " + move.name
                );
            }
            for (int number = 1; number <= species_in(generation); number++){
                const Species species = species_by_number(generation, number);
                checks.check(
                    !species.name.empty() && species.first != Type::NONE && species.first != species.second &&
                        species.hp >= 1 && species.hp <= 255 && species.attack >= 5 && species.defense >= 5 &&
                        species.speed >= 5 && species.sp_attack >= 10 && species.sp_defense >= 20,
                    words + ": species " + std::to_string(number) + " (" + species.name + ") is odd"
                );
                checks.check(
                    generation != FIRST || species.sp_attack == species.sp_defense,
                    words + ": the Special of " + species.name
                );
            }
        }

        struct MoveSpot{
            Generation generation;
            int number;
            const char* name;
            Type type;
            int power;
            int accuracy;
            int pp;
            Effect effect;
            int chance;
        };
        const MoveSpot MOVES[] = {
            {FIRST,    1, "Pound",         Type::NORMAL,    40, 100, 35, Effect::NONE, 100},
            {FIRST,    2, "Karate Chop",   Type::NORMAL,    50, 100, 25, Effect::NONE, 100},
            {FIRST,   16, "Gust",          Type::NORMAL,    40, 100, 35, Effect::NONE, 100},
            {FIRST,   17, "Wing Attack",   Type::FLYING,    35, 100, 35, Effect::NONE, 100},
            {FIRST,   44, "Bite",          Type::NORMAL,    60, 100, 25, Effect::NONE, 100},
            {FIRST,   49, "Sonicboom",     Type::NORMAL,     0,  90, 20, Effect::FIXED_DAMAGE, 100},
            {FIRST,   51, "Acid",          Type::POISON,    40, 100, 30, Effect::LOWERS_STATS, 33},
            {FIRST,   59, "Blizzard",      Type::ICE,      120,  90,  5, Effect::FREEZES, 10},
            {FIRST,   88, "Rock Throw",    Type::ROCK,      50,  65, 15, Effect::NONE, 100},
            {FIRST,   91, "Dig",           Type::GROUND,   100, 100, 10, Effect::CHARGES, 100},
            {FIRST,  126, "Fire Blast",    Type::FIRE,     120,  85,  5, Effect::BURNS, 30},
            {FIRST,  129, "Swift",         Type::NORMAL,    60,   0, 20, Effect::NONE, 100},
            {FIRST,  153, "Explosion",     Type::NORMAL,   170, 100,  5, Effect::EXPLODES, 100},
            {FIRST,  165, "Struggle",      Type::NORMAL,    50, 100, 10, Effect::RECOIL, 100},

            {SECOND,   2, "Karate Chop",   Type::FIGHTING,  50, 100, 25, Effect::NONE, 100},
            {SECOND,  13, "Razor Wind",    Type::NORMAL,    80,  75, 10, Effect::CHARGES, 100},
            {SECOND,  16, "Gust",          Type::FLYING,    40, 100, 35, Effect::NONE, 100},
            {SECOND,  44, "Bite",          Type::DARK,      60, 100, 25, Effect::NONE, 100},
            {SECOND,  59, "Blizzard",      Type::ICE,      120,  70,  5, Effect::FREEZES, 10},
            {SECOND,  67, "Low Kick",      Type::FIGHTING,  50,  90, 20, Effect::NONE, 100},
            {SECOND,  87, "Thunder",       Type::ELECTRIC, 120,  70, 10, Effect::PARALYZES, 30},
            {SECOND,  91, "Dig",           Type::GROUND,    60, 100, 10, Effect::CHARGES, 100},
            {SECOND, 153, "Explosion",     Type::NORMAL,   250, 100,  5, Effect::EXPLODES, 100},
            {SECOND, 174, "Curse",         Type::NONE,       0,   0, 10, Effect::RAISES_STATS, 100},
            {SECOND, 188, "Sludge Bomb",   Type::POISON,    90, 100, 10, Effect::POISONS, 30},
            {SECOND, 202, "Giga Drain",    Type::GRASS,     60, 100,  5, Effect::DRAINS, 100},
            {SECOND, 231, "Iron Tail",     Type::STEEL,    100,  75, 15, Effect::LOWERS_STATS, 30},
            {SECOND, 251, "Beat Up",       Type::DARK,      10, 100, 10, Effect::NONE, 100},

            {THIRD,   13, "Razor Wind",    Type::NORMAL,    80, 100, 10, Effect::CHARGES, 100},
            {THIRD,   67, "Low Kick",      Type::FIGHTING,  60, 100, 20, Effect::NONE, 100},
            {THIRD,   86, "Thunder Wave",  Type::ELECTRIC,   0, 100, 20, Effect::PARALYZES, 100},
            {THIRD,  101, "Night Shade",   Type::GHOST,      0, 100, 15, Effect::LEVEL_DAMAGE, 100},
            {THIRD,  252, "Fake Out",      Type::NORMAL,    40, 100, 10, Effect::NONE, 100},
            {THIRD,  257, "Heat Wave",     Type::FIRE,     100,  90, 10, Effect::BURNS, 10},
            {THIRD,  261, "Will-O-Wisp",   Type::FIRE,       0,  75, 15, Effect::BURNS, 100},
            {THIRD,  299, "Blaze Kick",    Type::FIRE,      85,  90, 10, Effect::BURNS, 10},
            {THIRD,  309, "Meteor Mash",   Type::STEEL,    100,  85, 10, Effect::RAISES_STATS, 20},
            {THIRD,  332, "Aerial Ace",    Type::FLYING,    60,   0, 20, Effect::NONE, 100},
            {THIRD,  344, "Volt Tackle",   Type::ELECTRIC, 120, 100, 15, Effect::RECOIL, 100},
            {THIRD,  349, "Dragon Dance",  Type::DRAGON,     0,   0, 20, Effect::RAISES_STATS, 100},
            {THIRD,  354, "Psycho Boost",  Type::PSYCHIC,  140,  90,  5, Effect::NONE, 100},
        };
        for (const MoveSpot& spot : MOVES){
            const Move move = move_by_number(spot.generation, spot.number);
            checks.check(
                move.name == spot.name && move.type == spot.type && move.power == spot.power &&
                    move.accuracy == spot.accuracy && move.pp == spot.pp && move.effect == spot.effect &&
                    move.effect_chance == spot.chance,
                generation_words(spot.generation) + ": " + spot.name + " is " + move.name + ", " + type_name(move.type) +
                    ", " + std::to_string(move.power) + ", " + std::to_string(move.accuracy) + ", " +
                    std::to_string(move.pp) + ", effect " + std::to_string((int)move.effect) + " " +
                    std::to_string(move.effect_chance) + "%"
            );
        }
        checks.check(move_by_number(FIRST, 82).fixed == 40 && move_by_number(THIRD, 49).fixed == 20, "the fixed damage");
        checks.check(move_by_number(FIRST, 98).priority == 1 && move_by_number(THIRD, 98).priority == 1, "Quick Attack goes first");
        checks.check(move_by_number(FIRST, 68).priority == -1 && move_by_number(THIRD, 233).priority == -1, "who goes last");
        checks.check(move_by_number(FIRST, 163).often_critical && !move_by_number(FIRST, 1).often_critical, "Slash is often critical");
        checks.check(move_by_number(FIRST, 133).stages == 2 && move_by_number(FIRST, 133).second_stat == Stat::SP_DEFENSE &&
            move_by_number(SECOND, 133).second_stat == Stat::NONE, "Amnesia");

        struct SpeciesSpot{
            Generation generation;
            int number;
            const char* name;
            Type first;
            Type second;
            int stats[6];   //  HP, attack, defense, speed, special attack and defense
        };
        const SpeciesSpot SPECIES[] = {
            {FIRST,    1, "Bulbasaur",  Type::GRASS,    Type::POISON,   { 45,  49,  49,  45,  65,  65}},
            {FIRST,    6, "Charizard",  Type::FIRE,     Type::FLYING,   { 78,  84,  78, 100,  85,  85}},
            {FIRST,   81, "Magnemite",  Type::ELECTRIC, Type::NONE,     { 25,  35,  70,  45,  95,  95}},
            {FIRST,  113, "Chansey",    Type::NORMAL,   Type::NONE,     {250,   5,   5,  50, 105, 105}},
            {FIRST,  151, "Mew",        Type::PSYCHIC,  Type::NONE,     {100, 100, 100, 100, 100, 100}},
            {SECOND,   6, "Charizard",  Type::FIRE,     Type::FLYING,   { 78,  84,  78, 100, 109,  85}},
            {SECOND,  29, "Nidoran F",  Type::POISON,   Type::NONE,     { 55,  47,  52,  41,  40,  40}},
            {SECOND,  81, "Magnemite",  Type::ELECTRIC, Type::STEEL,    { 25,  35,  70,  45,  95,  55}},
            {SECOND, 122, "Mr. Mime",   Type::PSYCHIC,  Type::NONE,     { 40,  45,  65,  90, 100, 120}},
            {SECOND, 250, "Ho-Oh",      Type::FIRE,     Type::FLYING,   {106, 130,  90,  90, 110, 154}},
            {SECOND, 251, "Celebi",     Type::PSYCHIC,  Type::GRASS,    {100, 100, 100, 100, 100, 100}},
            {THIRD,   83, "Farfetch'd", Type::NORMAL,   Type::FLYING,   { 52,  65,  55,  60,  58,  62}},
            {THIRD,  252, "Treecko",    Type::GRASS,    Type::NONE,     { 40,  45,  35,  70,  65,  55}},
            {THIRD,  276, "Taillow",    Type::NORMAL,   Type::FLYING,   { 40,  55,  30,  85,  30,  30}},
            {THIRD,  282, "Gardevoir",  Type::PSYCHIC,  Type::NONE,     { 68,  65,  65,  80, 125, 115}},
            {THIRD,  292, "Shedinja",   Type::BUG,      Type::GHOST,    {  1,  90,  45,  40,  30,  30}},
            {THIRD,  376, "Metagross",  Type::STEEL,    Type::PSYCHIC,  { 80, 135, 130,  70,  95,  90}},
            {THIRD,  384, "Rayquaza",   Type::DRAGON,   Type::FLYING,   {105, 150,  90,  95, 150,  90}},
        };
        for (const SpeciesSpot& spot : SPECIES){
            const Species species = species_by_number(spot.generation, spot.number);
            checks.check(
                species.name == spot.name && species.first == spot.first && species.second == spot.second &&
                    species.hp == spot.stats[0] && species.attack == spot.stats[1] && species.defense == spot.stats[2] &&
                    species.speed == spot.stats[3] && species.sp_attack == spot.stats[4] && species.sp_defense == spot.stats[5],
                generation_words(spot.generation) + ": " + spot.name + " is " + species.name + ", " +
                    type_name(species.first) + "/" + type_name(species.second) + ", " + std::to_string(species.hp) + ", " +
                    std::to_string(species.attack) + ", " + std::to_string(species.defense) + ", " +
                    std::to_string(species.speed) + ", " + std::to_string(species.sp_attack) + ", " +
                    std::to_string(species.sp_defense)
            );
        }
        return checks.result();
    }
};


//  Somebody with round numbers, for the tests of the formula.
Battler somebody(int level, Type first, Type second, int stat, int hp = 100){
    Battler battler;
    battler.name = "somebody";
    battler.level = level;
    battler.first = first;
    battler.second = second;
    battler.hp = battler.max_hp = hp;
    battler.attack = battler.defense = battler.speed = battler.sp_attack = battler.sp_defense = stat;
    return battler;
}

class Test_Damage : public UnitTest{
public:
    Test_Damage()
        : UnitTest("ClaudePlays::BattleBrain - the damage, worked out by hand")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Checks checks;
        const auto is = [&](
            const std::string& what, Generation generation, const Battler& attacker, const Battler& defender,
            const Move& move, int least_wanted, int most_wanted
        ){
            int least = -1;
            int most = -1;
            damage_range(generation, attacker, defender, move, least, most);
            checks.check(
                least == least_wanted && most == most_wanted,
                what + ": " + std::to_string(least) + " to " + std::to_string(most) + ", not " +
                    std::to_string(least_wanted) + " to " + std::to_string(most_wanted)
            );
        };
        const auto move = [](Generation generation, int number){
            return move_by_number(generation, number);
        };

        {
            //  2 x 20 / 5 + 2 = 10; 10 x 35 (Tackle) x 30 = 10500; / 25 = 420;
            //  / 50 = 8; + 2 = 10. Least: 10 x 217 / 255 = 8.5 -> 8.
            Battler user = somebody(20, Type::WATER, Type::NONE, 30);
            Battler target = somebody(20, Type::GRASS, Type::NONE, 25);
            is("a plain hit", FIRST, user, target, move(FIRST, 33), 8, 10);
        }
        {
            //  10 x 40 (Ember) x 40 = 16000; / 30 = 533; / 50 = 10; + 2 = 12;
            //  own type: 18; on Grass: 36. Least: 36 x 217 / 255 = 30.6 -> 30.
            Battler user = somebody(20, Type::FIRE, Type::NONE, 40);
            Battler target = somebody(20, Type::GRASS, Type::POISON, 30);
            is("own type, super effective", FIRST, user, target, move(FIRST, 52), 30, 36);
            //  Behind Light Screen: 16000 / 60 = 266; / 50 = 5; + 2 = 7; 10; 20.
            target.light_screen = true;
            is("behind Light Screen", FIRST, user, target, move(FIRST, 52), 17, 20);
        }
        {
            //  Level 60: 26; both a quarter above 255: 26 x 100 x 75 = 195000;
            //  / 50 = 3900; / 50 = 78; + 2 = 80. Least: 68.07 -> 68.
            Battler user = somebody(60, Type::WATER, Type::NONE, 300);
            Battler target = somebody(60, Type::WATER, Type::NONE, 200);
            is("stats above 255", FIRST, user, target, move(FIRST, 89), 68, 80);
        }
        {
            //  Level 30: 14; 14 x 250 (Explosion) x 60 = 210000; / 25 (half the
            //  defense) = 8400; / 50 = 168; + 2 = 170. Least: 144.7 -> 144.
            Battler user = somebody(30, Type::ELECTRIC, Type::NONE, 60);
            Battler target = somebody(30, Type::WATER, Type::NONE, 50);
            is("Explosion", SECOND, user, target, move(SECOND, 153), 144, 170);
            //  In generation 1 its power is 170: 142800 / 25 = 5712; 114; 116.
            is("Explosion in generation 1", FIRST, user, target, move(FIRST, 153), 98, 116);
            is("Explosion on a Ghost", SECOND, user, somebody(30, Type::GHOST, Type::POISON, 50), move(SECOND, 153), 0, 0);
        }
        {
            //  Level 50: 22; 95 (Flamethrower) x 120 x 22 = 250800; / 100 = 2508;
            //  / 50 = 50; + 2 = 52; own type 78; Grass 156; Steel 312. Least:
            //  85% of it = 265.2 -> 265.
            Battler user = somebody(50, Type::FIRE, Type::NONE, 120);
            Battler target = somebody(50, Type::GRASS, Type::STEEL, 100, 400);
            is("generation 3, four times", THIRD, user, target, move(THIRD, 53), 265, 312);
            target.ability = "Flash Fire";
            is("Flash Fire", THIRD, user, target, move(THIRD, 53), 0, 0);
        }
        {
            //  80 (Strength) x 100 x 22 = 176000; / 100 = 1760; / 50 = 35;
            //  + 2 = 37; least 31.45 -> 31. With a burn: 17 + 2 = 19; 16.15 -> 16.
            Battler user = somebody(50, Type::WATER, Type::NONE, 100);
            Battler target = somebody(50, Type::WATER, Type::NONE, 100);
            is("generation 3, a plain hit", THIRD, user, target, move(THIRD, 70), 31, 37);
            user.status = Status::BURNED;
            is("with a burn", THIRD, user, target, move(THIRD, 70), 16, 19);
            user.ability = "GUTS";
            //  Guts: 150 attack and no halving: 52 + 2 = 54; 45.9 -> 45.
            is("Guts", THIRD, user, target, move(THIRD, 70), 45, 54);
            user.status = Status::NONE;
            user.ability.clear();
            target.reflect = true;
            is("behind Reflect", THIRD, user, target, move(THIRD, 70), 16, 19);
            target.reflect = false;
            //  Two stages up: 200 attack: 70 + 2 = 72; 61.2 -> 61.
            user.attack_stage = 2;
            is("after a Swords Dance", THIRD, user, target, move(THIRD, 70), 61, 72);
            //  They are in the stat already: 37 again.
            user.stages_included = true;
            is("the stages are in the stats", THIRD, user, target, move(THIRD, 70), 31, 37);
        }
        {
            //  Damage that does not go by the formula, and by the type charts.
            Battler user = somebody(37, Type::WATER, Type::NONE, 50);
            Battler ghost = somebody(30, Type::GHOST, Type::NONE, 50);
            is("Seismic Toss on a Ghost, generation 1", FIRST, user, ghost, move(FIRST, 69), 37, 37);
            is("Seismic Toss on a Ghost, generation 2", SECOND, user, ghost, move(SECOND, 69), 0, 0);
            is("Sonicboom", THIRD, user, somebody(30, Type::ROCK, Type::NONE, 50), move(THIRD, 49), 20, 20);
            is("Super Fang", SECOND, user, somebody(30, Type::ROCK, Type::NONE, 50, 81), move(SECOND, 162), 40, 40);
            is("Dream Eater on one that is awake", THIRD, user, somebody(30, Type::WATER, Type::NONE, 50), move(THIRD, 138), 0, 0);
            is("a move without damage", THIRD, user, ghost, move(THIRD, 14), 0, 0);
            //  Level 30 against 31: it never hits.
            checks.check(
                knock_out_chance(THIRD, somebody(30, Type::WATER, Type::NONE, 50), somebody(31, Type::WATER, Type::NONE, 50), move(THIRD, 90)) == 0,
                "Fissure on a higher level"
            );
            const double fissure = knock_out_chance(THIRD, somebody(40, Type::WATER, Type::NONE, 50), somebody(30, Type::WATER, Type::NONE, 50), move(THIRD, 90));
            checks.check(std::abs(fissure - 0.4) < 1e-9, "Fissure ten levels higher: " + std::to_string(fissure));
        }
        {
            Battler user = somebody(40, Type::GROUND, Type::NONE, 100);
            Battler gengar = make_battler(THIRD, 94, 40);
            int least = 0;
            int most = 0;
            damage_range(THIRD, user, gengar, move(THIRD, 89), least, most);
            checks.check(least > 0, "Earthquake on a Poison type");
            gengar.ability = "Levitate";
            is("Levitate", THIRD, user, gengar, move(THIRD, 89), 0, 0);
            Battler shedinja = make_battler(THIRD, 292, 40);
            shedinja.ability = "Wonder Guard";
            is("Wonder Guard", THIRD, user, shedinja, move(THIRD, 57), 0, 0);
            damage_range(THIRD, user, shedinja, move(THIRD, 53), least, most);
            checks.check(least > 0, "Wonder Guard lets a super effective move through");
            is("Double Kick hits twice", THIRD, somebody(50, Type::WATER, Type::NONE, 100), somebody(50, Type::WATER, Type::NONE, 100),
                //  30 x 100 x 22 / 100 / 50 = 13; + 2 = 15; least 12.75 -> 12.
                move(THIRD, 24), 24, 30);
        }
        {
            //  Stats that are not known: guessed. Bulbasaur at level 20 with
            //  middling DVs: (45 + 8) x 2 x 20 / 100 + 20 + 10 = 51 HP, attack
            //  (49 + 8) x 2 x 20 / 100 + 5 = 27.
            const Battler bulbasaur = make_battler(FIRST, 1, 20);
            checks.check(
                bulbasaur.max_hp == 51 && bulbasaur.hp == 51 && bulbasaur.attack == 27 && bulbasaur.name == "Bulbasaur" &&
                    bulbasaur.first == Type::GRASS && bulbasaur.second == Type::POISON,
                "Bulbasaur at level 20: " + std::to_string(bulbasaur.max_hp) + " HP, attack " + std::to_string(bulbasaur.attack)
            );
            Battler bare = bulbasaur;
            bare.attack = bare.defense = bare.speed = bare.sp_attack = bare.sp_defense = bare.max_hp = bare.hp = 0;
            int least = 0;
            int most = 0;
            damage_range(FIRST, bulbasaur, bulbasaur, move(FIRST, 33), least, most);
            is("the same without its stats", FIRST, bare, bare, move(FIRST, 33), least, most);
        }
        return checks.result();
    }
};


class Test_Choices : public UnitTest{
public:
    Test_Choices()
        : UnitTest("ClaudePlays::BattleBrain - the best move where it is plain")
    {}

    static Battler with(Generation generation, int species, int level, const std::vector<int>& moves){
        Battler battler = make_battler(generation, species, level);
        for (const int number : moves){
            battler.moves.push_back(move_by_number(generation, number));
        }
        return battler;
    }

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Checks checks;
        const auto told = [](const Situation& situation, const std::vector<Choice>& all){
            return "\"" + in_words(situation, all) + "\"";
        };
        const auto best_is = [&](const std::string& what, const Situation& situation, Choice::Kind kind, int index){
            const std::vector<Choice> all = choices(situation);
            checks.check(
                !all.empty() && all[0].kind == kind && all[0].index == index,
                what + ": " + told(situation, all)
            );
            for (size_t n = 1; n < all.size(); n++){
                checks.check(all[n - 1].score >= all[n].score, what + ": the order");
            }
        };
        const Choice::Kind MOVE = Choice::Kind::MOVE;
        const Choice::Kind SWITCH = Choice::Kind::SWITCH;
        const Choice::Kind STRUGGLE = Choice::Kind::STRUGGLE;

        for (const Generation generation : GENERATIONS){
            const std::string words = generation_words(generation) + ", ";
            Situation situation;
            situation.generation = generation;
            //  Charmander (Scratch, Growl, Ember) against Bulbasaur (Tackle).
            situation.mine = with(generation, 4, 12, {10, 45, 52});
            situation.foe = with(generation, 1, 12, {33});
            best_is(words + "Ember on Bulbasaur", situation, MOVE, 2);

            //  Pikachu (Thunderbolt, Quick Attack) against Geodude.
            situation.mine = with(generation, 25, 20, {85, 98});
            situation.foe = with(generation, 74, 20, {33});
            best_is(words + "no Thunderbolt on Ground", situation, MOVE, 1);

            //  Both nearly out, the other one is faster and hits hard: who goes
            //  first wins.
            situation.mine = with(generation, 143, 30, {34, 98});
            situation.mine.hp = 5;
            situation.foe = with(generation, 101, 30, {85});
            situation.foe.hp = 6;
            best_is(words + "Quick Attack decides", situation, MOVE, 1);
            situation.foe.speed = 5;
            situation.foe.hp = 60;
            situation.foe.max_hp = 90;
            situation.mine.hp = situation.mine.max_hp;
            best_is(words + "Body Slam when there is time", situation, MOVE, 0);

            //  A sure hit that is enough, against a strong one that may miss or
            //  costs a turn: Strength, Hyper Beam, Mega Kick.
            situation.mine = with(generation, 143, 50, {63, 25, 70});
            situation.foe = with(generation, 19, 20, {33});
            best_is(words + "the sure hit is enough", situation, MOVE, 2);

            //  A long fight against an even one: first to sleep, then no more.
            situation.mine = with(generation, 1, 30, {79, 22});
            situation.foe = with(generation, 143, 30, {34, 29});
            best_is(words + "Sleep Powder first", situation, MOVE, 0);
            situation.foe.status = Status::ASLEEP;
            best_is(words + "it sleeps already", situation, MOVE, 1);
            situation.foe.status = Status::NONE;
            situation.foe.hp = 1;
            best_is(words + "no Sleep Powder on one that is nearly out", situation, MOVE, 1);

            //  Dream Eater (Hypno, with Pound) only on one that sleeps.
            situation.mine = with(generation, 97, 30, {138, 1});
            situation.foe = with(generation, 66, 30, {2});
            best_is(words + "no Dream Eater on one that is awake", situation, MOVE, 1);
            situation.foe.status = Status::ASLEEP;
            best_is(words + "Dream Eater on one that sleeps", situation, MOVE, 0);

            //  Without PP.
            situation.mine = with(generation, 7, 20, {55, 33});
            situation.foe = with(generation, 4, 20, {52});
            best_is(words + "Water Gun", situation, MOVE, 0);
            situation.mine.moves[0].pp = 0;
            best_is(words + "Water Gun has no PP left", situation, MOVE, 1);
            checks.check(choices(situation).back().index == 0, words + "no PP comes last");
            situation.mine.moves[1].disabled = true;
            best_is(words + "Struggle", situation, STRUGGLE, 0);

            //  Explosion only when nothing else is left to do.
            situation.mine = with(generation, 76, 40, {153, 89});
            situation.foe = with(generation, 25, 30, {85});
            best_is(words + "Earthquake, no Explosion", situation, MOVE, 1);

            //  Tackle and Splash.
            situation.mine = with(generation, 129, 20, {150, 33});
            situation.foe = with(generation, 41, 10, {141});
            best_is(words + "no Splash", situation, MOVE, 1);

            //  Recover when it is hurt and the other one hardly hits.
            situation.mine = with(generation, 121, 40, {105, 55});
            situation.mine.hp = situation.mine.max_hp / 4;
            situation.foe = with(generation, 143, 22, {33});
            best_is(words + "Recover", situation, MOVE, 0);
            situation.mine.hp = situation.mine.max_hp;
            best_is(words + "nothing to recover", situation, MOVE, 1);

            //  Bulbasaur against a Charmeleon that burns it down, with a
            //  Squirtle and a Pidgey in the party.
            situation.mine = with(generation, 1, 20, {33, 22});
            situation.foe = with(generation, 5, 22, {52, 10});
            situation.bench = {with(generation, 16, 12, {33}), with(generation, 8, 22, {55, 33})};
            best_is(words + "Wartortle for Bulbasaur", situation, SWITCH, 1);
            situation.may_switch = false;
            checks.check(choices(situation)[0].kind == MOVE, words + "no switch when it may not");
            situation.may_switch = true;
            situation.foe.hp = 1;
            checks.check(choices(situation)[0].kind == MOVE, words + "no switch when one hit is enough");
            situation.foe.hp = situation.foe.max_hp;
            situation.mine.hp = 0;
            best_is(words + "who comes in next", situation, SWITCH, 1);
            checks.check(choices(situation).size() == 2, words + "only the bench when it has fainted");
            situation.bench[1].hp = 0;
            best_is(words + "one that has fainted does not come in", situation, SWITCH, 0);

            //  To be caught: no knock-out.
            situation = Situation();
            situation.generation = generation;
            situation.to_catch = true;
            situation.mine = with(generation, 65, 40, {60, 86, 93});
            situation.foe = with(generation, 16, 8, {33});
            best_is(words + "Thunder Wave on one to catch", situation, MOVE, 1);
            situation.mine = with(generation, 20, 15, {158, 39, 33});
            situation.foe = with(generation, 143, 20, {33});
            checks.check(
                choices(situation)[0].kind == MOVE && choices(situation)[0].index != 1,
                words + "weaken a strong one: " + told(situation, choices(situation))
            );
            checks.check(
                choices(situation)[0].why.find("leaves about ") != std::string::npos,
                words + "what is left of it: " + told(situation, choices(situation))
            );
            //  Everything would knock it out: the one without damage is best.
            situation.mine = with(generation, 6, 50, {53, 163, 45});
            situation.foe = with(generation, 16, 4, {33});
            best_is(words + "nothing that knocks it out", situation, MOVE, 2);
            checks.check(
                in_words(situation, choices(situation)).find("throw a ball now") != std::string::npos,
                words + "the ball: " + told(situation, choices(situation))
            );
        }

        {
            //  False Swipe (generation 2 on) never knocks out.
            Situation situation;
            situation.generation = THIRD;
            situation.to_catch = true;
            situation.mine = with(THIRD, 123, 40, {206, 163});
            situation.foe = with(THIRD, 16, 10, {33});
            best_is("False Swipe to catch", situation, MOVE, 0);
        }
        for (const Generation generation : {SECOND, THIRD}){
            //  Fury Cutter doubles each time: no time for Synthesis.
            Situation situation;
            situation.generation = generation;
            situation.mine = with(generation, 153, 30, {33, 235});
            situation.mine.hp = situation.mine.max_hp * 2 / 3;
            situation.foe = with(generation, 123, 16, {210});
            situation.foe.hp = situation.foe.max_hp * 2 / 5;
            situation.foe.moves[0].power = 40;      //  After two hits in a row
            best_is("no rest against Fury Cutter", situation, MOVE, 0);
            const auto behind = [&]{
                const std::vector<Choice> all = choices(situation);
                return all[0].score - all[1].score;
            };
            const double with_it = behind();
            situation.foe.moves[0].number = 0;
            checks.check(with_it > behind() + 5, "a move that stays as it is: " + told(situation, choices(situation)));
            //  A wild one that is confused or burned may hurt itself: more is left.
            situation.to_catch = true;
            situation.mine = with(generation, 153, 30, {33, 39});
            situation.foe = with(generation, 130, 30, {33});
            situation.foe.hp = situation.foe.max_hp / 4;
            best_is("weaken it a little more", situation, MOVE, 0);
            situation.foe.confused = true;
            checks.check(time_for_a_ball(choices(situation)), "enough for one that may hurt itself: " + told(situation, choices(situation)));
        }
        {
            //  Lick does nothing to a Psychic type in generation 1.
            Situation situation;
            situation.mine = with(FIRST, 93, 30, {122, 101});
            situation.foe = with(FIRST, 64, 30, {93});
            best_is("no Ghost on Psychic, generation 1", situation, MOVE, 1);
        }
        {
            //  Levitate: the Earthquake of a Golem does nothing to a Gengar.
            Situation situation;
            situation.generation = THIRD;
            situation.mine = with(THIRD, 76, 40, {89, 88});
            situation.foe = with(THIRD, 94, 40, {101});
            situation.foe.ability = "Levitate";
            best_is("Levitate", situation, MOVE, 1);
            const std::string text = in_words(situation, choices(situation));
            checks.check(text.find("Earthquake: no effect on it") != std::string::npos, "no effect: \"" + text + "\"");
        }
        {
            //  Nothing known at all still gives an answer.
            const std::vector<Choice> all = choices(Situation());
            checks.check(all.size() == 1 && all[0].kind == STRUGGLE, "an empty situation");
            Situation fainted;
            fainted.mine.max_hp = 20;
            checks.check(choices(fainted).size() == 1, "nobody left");
            checks.check(!in_words(fainted, choices(fainted)).empty(), "nobody left, in words");
        }
        {
            //  The words.
            Situation situation;
            situation.mine = with(FIRST, 4, 14, {52, 10, 45});
            situation.foe = with(FIRST, 1, 12, {33});
            const std::string text = in_words(situation, choices(situation));
            int least = 0;
            int most = 0;
            damage_range(FIRST, situation.mine, situation.foe, situation.mine.moves[0], least, most);
            const std::string wanted = "Best: Ember: " + std::to_string(least) + " to " + std::to_string(most) + " of its " +
                std::to_string(situation.foe.hp) + " HP, super effective, ";
            checks.check(text.rfind(wanted, 0) == 0, "\"" + text + "\" does not begin with \"" + wanted + "\"");
            checks.check(text.find("Careful") == std::string::npos, "no danger here");
            situation.mine.hp = 2;
            checks.check(in_words(situation, choices(situation)).find("Careful: Bulbasaur") != std::string::npos, "danger");
        }
        return checks.result();
    }
};

}

void add_tests_BattleBrain(UnitTestDatabase& database){
    database.add<Test_Types>();
    database.add<Test_Tables>();
    database.add<Test_Damage>();
    database.add<Test_Choices>();
}


}
}
}
}
