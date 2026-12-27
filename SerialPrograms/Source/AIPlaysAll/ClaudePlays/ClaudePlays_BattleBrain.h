/*  AIPlaysAll AI Plays: which move is best in a Pokemon battle
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The first three generations (Red to Emerald): what each move does to the
 *  Pokemon in front, calculated with the damage formula of the game, and which
 *  is the best one, or whether another member had better come in. The numbers
 *  come from whoever asks: the memory of an emulator, or the screen. Nothing
 *  here presses a button or reads a screen, so that any program can use it.
 *
 *  For battles against the computer, or against a friend who agrees. Not for
 *  a ladder or another online battle.
 *
 *  No Qt.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_ClaudePlays_BattleBrain_H
#define PokemonAutomation_AIPlaysAll_ClaudePlays_BattleBrain_H

#include <stdint.h>
#include <string>
#include <vector>

namespace PokemonAutomation{

class UnitTestDatabase;

namespace AIPlaysAll{
namespace ClaudePlays{
namespace BattleBrain{


//  Whose rules: the types, the formula and the critical hits differ.
enum class Generation{
    RED_BLUE_YELLOW = 1,
    GOLD_SILVER_CRYSTAL = 2,
    RUBY_TO_EMERALD = 3,        //  FireRed and LeafGreen too.
};

enum class Type{
    NORMAL, FIGHTING, FLYING, POISON, GROUND, ROCK, BUG, GHOST, STEEL,
    FIRE, WATER, GRASS, ELECTRIC, PSYCHIC, ICE, DRAGON, DARK,
    NONE,
};
const char* type_name(Type type);           //  "Fire"
Type type_by_name(const std::string& name); //  Any case. NONE: no such type.

//  0, 0.25, 0.5, 1, 2 or 4: "attack" on a Pokemon of these types ("second":
//  NONE, or the same as "first", for a Pokemon of one type).
double effectiveness(Generation generation, Type attack, Type first, Type second);

enum class Status{
    NONE, ASLEEP, POISONED, BURNED, FROZEN, PARALYZED,
};

//  What a move does besides, or instead of, its damage, as far as it counts
//  for the choice.
enum class Effect{
    NONE,
    FIXED_DAMAGE,       //  "fixed" HP (Sonic Boom, Dragon Rage)
    LEVEL_DAMAGE,       //  As much as the user's level (Seismic Toss, Night Shade)
    HALF_OF_HP,         //  Super Fang
    ONE_HIT_KO,
    TWO_HITS,
    TWO_TO_FIVE_HITS,
    DRAINS,             //  Half of the damage comes back (Absorb)
    DREAM_EATER,        //  The same, only on one that sleeps
    RECOIL,
    EXPLODES,           //  The user faints
    RECHARGES,          //  A turn lost afterwards (Hyper Beam)
    CHARGES,            //  A turn lost before (Solar Beam, Dig, Fly)
    PUTS_TO_SLEEP,
    PARALYZES,
    POISONS,
    BURNS,
    CONFUSES,
    LOWERS_STATS,       //  Growl, Sand Attack
    RAISES_STATS,       //  Swords Dance
    HEALS_USER,         //  Recover, Rest
    TRAPS,              //  Wrap
    LEECH_SEED,
    USELESS,            //  Splash, Teleport and what does nothing for a choice
    FREEZES,            //  Ice Beam, with its chance
};

//  What LOWERS_STATS and RAISES_STATS change. (Generation 1 has one "Special":
//  SP_ATTACK and SP_DEFENSE there go together.)
enum class Stat{
    NONE, ATTACK, DEFENSE, SPEED, SP_ATTACK, SP_DEFENSE, ACCURACY, EVASION,
};

struct Move{
    std::string name;
    Type type = Type::NORMAL;
    int power = 0;          //  0: no damage by the formula
    int accuracy = 100;     //  0: cannot miss
    int pp = -1;            //  What is left; -1: not known
    Effect effect = Effect::NONE;
    int effect_chance = 100;//  In percent, of an effect beside damage
    int fixed = 0;          //  FIXED_DAMAGE
    bool often_critical = false;
    int priority = 0;       //  Quick Attack: 1
    bool disabled = false;
    //  Filled in by move_by_number().
    int number = 0;         //  In the game; 0: not known. Some moves have rules of their own.
    Stat stat = Stat::NONE; //  LOWERS_STATS and RAISES_STATS: which, and by how many stages.
    Stat second_stat = Stat::NONE;
    int stages = 0;
};
//  How many moves and species a generation has.
int moves_in(Generation generation);        //  165, 251, 354
int species_in(Generation generation);      //  151, 251, 386
//  A move by its number in the game (the same number in all three
//  generations: 1 is Pound, 354 is Psycho Boost), with the data of that
//  generation. Its name is empty if the generation has no such move.
Move move_by_number(Generation generation, int number);

//  The types and base stats of a species by its number in the National Dex.
struct Species{
    std::string name;       //  "Bulbasaur"; empty: no such Pokemon there
    Type first = Type::NORMAL;
    Type second = Type::NONE;
    int hp = 0, attack = 0, defense = 0, speed = 0;
    //  Generation 1 has one "Special": both are that.
    int sp_attack = 0, sp_defense = 0;
};
Species species_by_number(Generation generation, int national_dex);

struct Battler{
    std::string name;
    int species = 0;        //  National Dex number; 0: not known
    int level = 1;
    Type first = Type::NORMAL;
    Type second = Type::NONE;
    int hp = 0, max_hp = 0;
    //  As the game has them in its memory during the battle: in generations 1
    //  and 2 what raised or lowered them, a burn and a paralysis are in them
    //  already; in generation 3 they are not (the stages come from below, and
    //  the burn and the paralysis from "status"). 0: not known, then they are
    //  guessed from the species and the level.
    int attack = 0, defense = 0, speed = 0, sp_attack = 0, sp_defense = 0;
    Status status = Status::NONE;
    //  -6 to 6. (0 for all when the stats above have them in already.)
    int attack_stage = 0, defense_stage = 0, speed_stage = 0, sp_attack_stage = 0, sp_defense_stage = 0;
    int accuracy_stage = 0, evasion_stage = 0;
    //  The stats have the stages in already, and the stages only tell how far
    //  they are (so that a stat that is up already is not raised for ever).
    bool stages_included = false;
    bool confused = false, seeded = false, reflect = false, light_screen = false;
    //  The moves it has (at most four). Of the one in front: what is known.
    std::vector<Move> moves;
    //  The ability in generation 3 ("Levitate"); empty: not known or none.
    std::string ability;
};

//  A Pokemon with the data of its species: name, types and, guessed from the
//  species and the level (nobody trained it), HP and stats, all healthy. For a
//  Pokemon of which only that is known; fill in what is known after it.
Battler make_battler(Generation generation, int national_dex, int level);

struct Choice{
    enum class Kind{
        MOVE,       //  "index" in the moves of the one that fights
        SWITCH,     //  "index" in the bench
        STRUGGLE,   //  No move has PP left
    };
    Kind kind = Kind::MOVE;
    int index = 0;
    //  Higher is better; only to compare the choices of one turn.
    double score = 0;
    //  Of a move that does damage: the lowest and highest without a critical
    //  hit, in HP.
    int least_damage = 0, most_damage = 0;
    //  "Ember: 14 to 17 of its 21 HP, super effective, 2 hits to win"
    std::string why;
};

struct Situation{
    Generation generation = Generation::RED_BLUE_YELLOW;
    Battler mine;
    Battler foe;
    //  The other members that can still fight, for a switch.
    std::vector<Battler> bench;
    bool may_switch = true;
    //  A wild Pokemon that is to be caught: nothing that may knock it out.
    bool to_catch = false;
    //  Badges that raise a stat by an eighth (Red to Crystal), the weather and
    //  so on are left to the stats that are given.
};

//  Every choice there is, the best one first. Never empty. With "mine" at 0 HP
//  these are the ones on the bench: who comes in next.
std::vector<Choice> choices(const Situation& situation);

//  The lowest and highest damage of one use of "move" when it hits (of all its
//  hits together), without a critical hit.
void damage_range(
    Generation generation, const Battler& attacker, const Battler& defender, const Move& move,
    int& least, int& most
);

//  The chance (0 to 1) that the move knocks the other one out at once, with its
//  misses and its critical hits.
double knock_out_chance(
    Generation generation, const Battler& attacker, const Battler& defender, const Move& move
);

//  Of the choices of a situation "to_catch": none makes it easier to catch any
//  more, without the danger that it faints.
bool time_for_a_ball(const std::vector<Choice>& choices);

//  The choices in a few lines, for an AI or a log: the best three, and a word
//  when the one in front may knock out who fights.
std::string in_words(const Situation& situation, const std::vector<Choice>& choices);


void add_tests_BattleBrain(UnitTestDatabase& database);


}
}
}
}
#endif
