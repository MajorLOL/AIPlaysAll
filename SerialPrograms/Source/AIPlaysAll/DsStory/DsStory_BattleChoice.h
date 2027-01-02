/*  AIPlaysAll Auto Story of the DS games: what to do in a battle
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Looks at a battle as DsStory_Memory gives it and says what the player should
 *  do: which move at whom, which Pokemon, which item, which ball, or run. It
 *  presses nothing itself: DsStory_Battle does. The same question always gets
 *  the same answer. Qt-free.
 *
 *  In a battle of one against one it counts the damage as the fourth
 *  generation's games do, and then plays the rest of the battle out on paper,
 *  turn by turn, against every Pokemon that the enemy still has: so it knows
 *  what a healing item, a revive or an X Attack is worth now, and never heals
 *  without end. In a double battle it goes by simpler rules.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_DsStory_BattleChoice_H
#define PokemonAutomation_AIPlaysAll_DsStory_BattleChoice_H

#include <stddef.h>
#include <stdint.h>
#include <array>
#include <string>
#include <vector>
#include "DsStory_BattleData.h"
#include "DsStory_Memory.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace DsStory{


//
//  What the story wants
//

enum class WildPolicy : uint8_t{
    RUN,                //  away from it. Fights when that isn't possible
    FIGHT,              //  for the experience
};
enum class ShinyPolicy : uint8_t{
    CATCH,              //  with whatever ball there is. Without one: STOP
    STOP,               //  leaves the battle open for the player
    LIKE_OTHERS,
};

//  The moves that a line of Pokemon should know, the most important one first.
struct MoveWish{
    uint16_t species = 0;       //  any one of the line
    std::vector<uint16_t> moves;
};
//  For the three starters of Platinum: what won the most battles against the
//  trainers of the story when they were counted out.
std::vector<MoveWish> default_move_wishes();

struct BattlePlan{
    //  Slots of the party, the best fighter first. The others are helpers: they
    //  only go in when no fighter can. Empty: the one with the highest level.
    std::vector<uint8_t> fighters;

    WildPolicy wild = WildPolicy::RUN;
    std::vector<uint16_t> wanted;       //  species to catch instead
    ShinyPolicy shiny = ShinyPolicy::CATCH;
    std::vector<uint16_t> balls;        //  in this order. Empty: the best one, but never the Master Ball
    uint32_t max_balls = 30;            //  in one battle; then it runs

    //  A battle that has to be won: revives and X items may be used, and
    //  healing costs almost nothing. Otherwise it heals only when it must.
    bool hard = false;
    uint32_t max_heals = 8;             //  Potions, Full Heals and so on in one battle
    uint32_t max_revives = 4;           //  only when "hard"
    uint32_t max_boosts = 4;            //  X items, only when "hard"
    std::vector<ItemStack> keep;        //  so many of an item stay in the bag

    //  A long way without a Pokemon Center: a weaker move that does the same is
    //  better than one of which few PP are left.
    bool save_pp = false;

    //  What the fighters should learn. A line that isn't in it learns what makes
    //  its four moves hit more types harder.
    std::vector<MoveWish> wishes = default_move_wishes();
};


//  What happened in this battle so far. The driver keeps it with "remember".
struct BattleMemory{
    uint32_t heals = 0;
    uint32_t revives = 0;
    uint32_t boosts = 0;
    uint32_t balls = 0;
    uint32_t runs = 0;                  //  that failed
    bool cannot_run = false;            //  the game said so
    bool cannot_switch = false;
    //  Moves that the game refused although they looked usable: Taunt, Heal
    //  Block, Imprison. Of this turn only, bits by slot.
    uint8_t refused_moves = 0;
    std::vector<uint16_t> useless_items;    //  "it won't have any effect", this turn
    int going_in = -1;                  //  the first one of a double battle changes to this slot in this turn
    uint32_t refused_turn = 0;

    //  The least that the enemies had left, in HP of all of them, and since when.
    int enemy_hp = 0;
    uint32_t enemy_count = 0;
    uint32_t progress_turn = 0;
};


struct Action{
    enum Kind : uint8_t{
        MOVE,           //  "move" and "target"
        SWITCH,         //  "slot"
        USE_ITEM,       //  "item" on "slot", for an Ether "move"
        THROW_BALL,     //  "item"
        RUN_AWAY,
        LEAVE_OPEN,     //  a shiny Pokemon: the player goes on
    };
    Kind kind = MOVE;
    uint8_t move = 0;           //  0 to 3
    uint8_t target = 1;         //  battler; only asked in double battles
    uint8_t slot = 0;           //  of the party
    uint16_t item = 0;
    double value = 0;           //  how well it stands after it, 0 lost to 1 won
    std::string reason;         //  for the log
};

//  What the battler "state.asked_battler" should do now.
Action choose_action(const BattleState& state, const Bag& bag, const BattlePlan& plan, const BattleMemory& memory);

//  The one that goes in when "battler" has fainted: a slot of the party, -1 none.
int choose_next_pokemon(const BattleState& state, const Bag& bag, const BattlePlan& plan, const BattleMemory& memory, uint8_t battler);

//  Which of its four moves a Pokemon should forget for a new one. -1: it should
//  not learn it.
struct MoveDecision{
    int forget = -1;
    std::string reason;
};
MoveDecision choose_forgotten_move(uint16_t species, uint8_t form, const std::array<uint16_t, 4>& moves, uint16_t new_move, const BattlePlan& plan);
//  How good such a set is: only to compare two of them of the same Pokemon.
double value_of_moves(uint16_t species, uint8_t form, const std::vector<uint16_t>& moves);

//  Call it when a choice was really taken, and at each new turn.
void remember(BattleMemory& memory, const BattleState& state, const Action& action);
void remember_turn(BattleMemory& memory, const BattleState& state);


//
//  The rules of the game: also used by the tests and by whoever wants to know
//

//  One hit of one move. "state" gives the weather, the screens and who stands
//  there; the two need not stand there themselves.
struct Strike{
    const Battler* user = nullptr;
    const Battler* target = nullptr;
    uint16_t move = 0;
    bool critical = false;
    int roll = 0;               //  0 (the most damage) to 15
    int power = 0;              //  0: as the move and the moment say
    bool target_moved = false;  //  earlier in this turn
    bool target_struck = false; //  and hurt the user: Revenge, Avalanche
    bool flash_fire = false;    //  the user's own is burning
    int metronome = 0;          //  how often it used the same move before
};
struct StrikeResult{
    int damage = 0;
    int effect = 100;           //  of the types, in percent; 0 it does nothing
};
StrikeResult strike(const BattleState& state, const Strike& hit);

//  In percent; above 100 it can't miss.
int hit_chance(const BattleState& state, const Battler& user, const Battler& target, uint16_t move, bool target_moved = false);
double critical_chance(const Battler& user, const Battler& target, const BattleSide& target_side, uint16_t move);
//  With stages, items, abilities, weather and Tailwind.
int battle_speed(const BattleState& state, const Battler& battler);
//  The type that the move has now: Normalize, Hidden Power, Weather Ball, ...
uint8_t move_type_now(const BattleState& state, const Battler& user, uint16_t move);
//  0: it does no damage by its power, or can't work now.
int move_power_now(const BattleState& state, const Battler& user, const Battler& target, uint16_t move, bool target_moved = false);
uint8_t ability_of(const Battler& battler);     //  0 when it is suppressed
uint8_t hold_of(const Battler& battler);        //  0 when it can't use its item
//  One that waits in the party, as if it stood in front.
Battler battler_of(const Pokemon& pokemon, uint8_t id, uint8_t party_slot);

//  What a move does to one target, all chances together.
struct Prospect{
    struct Result{
        double chance;
        int damage;
    };
    int hit = 0;                //  percent, 100 at most
    int least = 0;              //  when it hits, without a critical hit
    int most = 0;
    int effect = 100;
    double average = 0;         //  misses and critical hits counted
    double knock_out = 0;       //  chance that nothing of the target's HP is left
    std::vector<Result> results;//  without the misses
};
Prospect prospect(const BattleState& state, const Battler& user, const Battler& target, uint16_t move, bool target_moved = false);

//  0 to 1. "caught_before" and "dark": for the Repeat Ball and the Dusk Ball.
double catch_chance(const BattleState& state, const Battler& target, uint16_t ball, bool caught_before = false, bool dark = false);
//  0 to 1, for the n-th time (from 0).
double run_chance(const BattleState& state, const Battler& runner, const Battler& enemy, uint32_t tries);


}
}
}
#endif
