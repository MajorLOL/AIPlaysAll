/*  AIPlaysAll Pokemon Showdown: a battle in the head
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  A single battle of one Pokemon against one, by the rules of generation 1 to 9:
 *  small enough to copy, and fast enough to play it out thousands of times a second.
 *  The search (Showdown_Search) tries its options in it.
 *
 *  It follows the battles of Pokemon Showdown closely (the damage is the same to the
 *  point; the tests hold it to numbers of Showdown itself), but leaves out what
 *  hardly happens: rare moves do only what the data says of them.
 *
 *  No Qt in this file.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_Showdown_Battle_H
#define PokemonAutomation_AIPlaysAll_Showdown_Battle_H

#include <stddef.h>
#include <stdint.h>
#include <deque>
#include <memory>
#include <vector>
#include "Showdown_Dex.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace Showdown{


//  Small and fast; the same numbers on every computer.
class Random{
public:
    explicit Random(uint64_t seed = 1) : m_state(seed * 0x9E3779B97F4A7C15ull + 0x1234567ull){}
    uint64_t next(){
        uint64_t z = (m_state += 0x9E3779B97F4A7C15ull);
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
        return z ^ (z >> 31);
    }
    //  0 to count - 1
    int below(int count){ return (int)(((next() >> 32) * (uint64_t)count) >> 32); }
    bool chance(int part, int whole){ return below(whole) < part; }
    double unit(){ return (double)(next() >> 11) * (1.0 / 9007199254740992.0); }
private:
    uint64_t m_state;
};


//  What does not change of a Pokemon during a battle.
struct Build{
    uint16_t species = 0;
    uint8_t level = 100;
    uint8_t gender = 0;         //  'M', 'F' or 'N'
    A ability = A::NONE;
    I item = I::NONE;           //  At the start.
    Type types[2] = {Type::NONE, Type::NONE};
    Type tera = Type::NONE;
    bool gigantamax = false;
    bool no_dynamax = false;    //  Zacian and the like cannot.
    uint16_t max_hp = 1;
    uint16_t stats[5] = {1, 1, 1, 1, 1};
    M moves[4] = {M::NONE, M::NONE, M::NONE, M::NONE};
    uint8_t pp[4] = {0, 0, 0, 0};
    //  The Mega, or another forme that it changes into.
    const Build* mega = nullptr;
    const Build* other = nullptr;
};

//  Makes and keeps them, with the formes that they can change into.
class Builds{
public:
    explicit Builds(const Dex& dex) : m_dex(dex){}
    //  "stats": what is known of it, HP first (0: not known), instead of what the set would give.
    const Build* make(uint16_t species, const KnownSet& set, uint8_t gender, const uint16_t* stats = nullptr);
private:
    Build* add(uint16_t species, const KnownSet& set, uint8_t gender, const uint16_t* stats);
    const Dex& m_dex;
    std::deque<Build> m_all;
};

struct Mon{
    const Build* build = nullptr;       //  nullptr: there is none
    uint16_t hp = 0;
    I item = I::NONE;
    I used_item = I::NONE;              //  For Recycle and Harvest.
    Status status = Status::NONE;
    uint8_t status_turns = 0;           //  Sleep: turns left. Toxic: how far it is.
    bool rested = false;                //  Sleeps by its own Rest.
    bool terastallized = false;
    bool ability_used = false;          //  What works once in a battle: Disguise, Intrepid Sword...
    uint8_t times_hit = 0;              //  Rage Fist
    uint8_t pp[4] = {0, 0, 0, 0};
};

struct Active{
    uint8_t slot = 0;
    A ability = A::NONE;
    uint16_t species = 0;
    Type types[2] = {Type::NONE, Type::NONE};
    Type extra_type = Type::NONE;
    uint16_t stats[5] = {1, 1, 1, 1, 1};
    M moves[4] = {M::NONE, M::NONE, M::NONE, M::NONE};
    uint8_t copied_pp[4] = {0, 0, 0, 0};    //  Of a transformed Pokemon.
    int8_t boosts[STATS] = {};
    uint64_t volatiles[2] = {0, 0};
    uint16_t substitute = 0;
    uint16_t hurt_physical = 0, hurt_special = 0;   //  This turn, by moves.
    uint16_t bind_damage = 0;           //  Generation 1: the damage of the first Wrap.
    M last_move = M::NONE;
    M locked = M::NONE;                 //  Outrage, a charging move...
    M choice = M::NONE;                 //  By a Choice item.
    M encored = M::NONE;
    M disabled = M::NONE;
    uint8_t locked_turns = 0;
    uint8_t confusion = 0;
    uint8_t taunt = 0;
    uint8_t encore = 0;
    uint8_t disable = 0;
    uint8_t bound = 0;
    uint8_t perish = 0;
    uint8_t yawn = 0;
    uint8_t throat_chop = 0;
    uint8_t heal_block = 0;
    uint8_t magnet_rise = 0;
    uint8_t slow_start = 0;
    uint8_t dynamax = 0;
    uint8_t syrup = 0;
    uint8_t stockpile = 0;
    uint8_t stall = 0;                  //  Protect in a row.
    uint8_t acts = 0;                   //  Moves since it came in.
    uint8_t rolls = 0;                  //  Rollout, Fury Cutter, Metronome
    uint8_t best_stat = 0;              //  Protosynthesis and Quark Drive: the stat + 1
    bool hidden = false;                //  Up in the air, underground.
    bool hurt = false;                  //  By anything, this turn.
    bool moved = false;                 //  This turn.
    bool failed = false;                //  The last move did: Stomping Tantrum.
    bool dropped = false;               //  A stat went down this turn: Lash Out.
    bool raised = false;                //  Up: Alluring Voice, Burning Jealousy.
    bool fresh = false;                 //  Came in this turn.
    bool changed = false;               //  Protean did its work (once, from generation 9 on).
    bool hangry = false;                //  Morpeko
    uint8_t slowed = 0;                 //  Generation 1: how often paralysis cut the Speed,
    uint8_t weakened = 0;               //  and a burn the Attack. (Raising the stat undoes it.)
    uint8_t catch_of = 0;               //  Cramorant: 1 has an Arrokuda, 2 a Pikachu.
    bool used_stellar[TYPES] = {};

    bool has(Volatile v) const{ return (volatiles[(size_t)v >> 6] >> ((size_t)v & 63) & 1) != 0; }
    void set(Volatile v){ volatiles[(size_t)v >> 6] |= (uint64_t)1 << ((size_t)v & 63); }
    void clear(Volatile v){ volatiles[(size_t)v >> 6] &= ~((uint64_t)1 << ((size_t)v & 63)); }
};

struct Side{
    Mon team[6];
    Active active;
    uint8_t conditions[SIDE_CONDITIONS] = {};   //  Turns left, or layers.
    uint8_t wish = 0;                   //  Turns until it comes,
    uint16_t wish_hp = 0;
    uint8_t future = 0;                 //  Future Sight: turns until it lands on this side,
    uint8_t future_from = 0;            //  the slot of who used it,
    M future_move = M::NONE;
    bool healing_wish = false;
    bool lunar_dance = false;
    bool mega_used = false, z_used = false, dynamax_used = false, tera_used = false;
    bool fainted_last_turn = false, fainted_now = false;

    Mon& mon(){ return team[active.slot]; }
    const Mon& mon() const{ return team[active.slot]; }
};

enum class Phase : uint8_t{
    CHOOSE,     //  Both choose.
    PIVOT,      //  One switches in the middle of a turn (U-turn).
    REPLACE,    //  Who fainted is replaced.
    END,
};

//  What a player can choose.
enum Choice : uint8_t{
    MOVE_1 = 0,         //  to 3
    SPECIAL_1 = 4,      //  to 7: with the Mega Evolution, Z-Move, Dynamax or Terastallization
    SWITCH_1 = 8,       //  to 13: the slot in State::team
    PASS = 14,          //  Nothing to choose.
    FORCED = 15,        //  Struggle, recharging, or going on with a move.
};
constexpr size_t MAX_CHOICES = 16;

struct State{
    Side sides[2];
    Weather weather = Weather::NONE;
    uint8_t weather_turns = 0;          //  255: until something ends it
    Terrain terrain = Terrain::NONE;
    uint8_t terrain_turns = 0;
    uint8_t trick_room = 0;
    uint8_t gravity = 0;
    uint8_t magic_room = 0;
    uint8_t wonder_room = 0;
    Phase phase = Phase::CHOOSE;
    uint8_t choosers = 3;               //  Bits: who chooses now.
    uint8_t todo[2] = {PASS, PASS};     //  What is still to be done this turn.
    bool started = false;               //  The turn: the Mega Evolutions and so on are done,
    bool late = false;                  //  and what comes after the moves too (Leftovers, the weather...).
    bool mold = false;                  //  The move that is on goes through abilities.
    Move::Pivot pivot = Move::Pivot::NONE;  //  How the one of Phase::PIVOT goes out.
    int8_t last_down = -1;              //  Who fainted last.
    int8_t winner = -1;                 //  2: nobody
    uint16_t turn = 1;
};


//  A move as it is used now.
struct Use{
    const Move* move = nullptr;
    M id = M::NONE;
    Type type = Type::NORMAL;
    Category category = Category::PHYSICAL;
    int power = 0;
    uint32_t flags = 0;
    bool changed_type = false;          //  By Pixilate and the like.
    bool z = false;
    bool max = false;
    bool pursuit = false;               //  On one that switches out.
    uint8_t hit = 1;

    bool has(MoveFlag flag) const{ return (flags & flag) != 0; }
};

//  The damage of a hit for each roll.
struct Damage{
    int fixed = -1;             //  Always this much.
    int base = 0;
    int gen = 9;
    bool confusion = false;
    uint32_t stab = 4096;       //  In 4096ths, like Showdown.
    int types = 8;              //  8 is neutral.
    bool halved = false;        //  Burned
    uint32_t last = 4096;

    //  "roll": 0 (the least) to 15 of the newer games, 0 to 38 in generation 1 and 2.
    int at(int roll) const;
    int rolls() const{ return fixed >= 0 ? 1 : gen <= 2 ? 39 : 16; }
    int least() const{ return at(0); }
    int most() const{ return at(rolls() - 1); }
};


class Battle{
public:
    Battle(const Dex& dex, Random& random) : m_dex(dex), m_gen(dex.gen()), m_random(random){}

    const Dex& dex() const{ return m_dex; }

    //  What "side" can choose. At least one.
    size_t choices(const State& state, int side, uint8_t out[MAX_CHOICES]);
    //  Goes on until somebody has to choose again, or the battle ended. For who does
    //  not choose now: PASS.
    void play(State& state, uint8_t first, uint8_t second);

    //  The Pokemon of a side come in (at the start of a battle), without what they do.
    void put_in(State& state, int side, int slot);
    //  The one that is out looks like this now, for as long as it stays in.
    void look_like(State& state, int side, const Build* build);
    void start(State& state);

    //  For the opponent's view and the tests.
    Damage damage(State& state, int side, M move, bool critical);
    //  How much of its HP the foe loses on average, 0 to 1, misses included. 0 to 1 more for a sure KO.
    double pressure(State& state, int side, int choice);
    int speed(State& state, int side);
    bool moves_first(State& state, int side);
    Type type_of_move(State& state, int side, M move);
    //  8 is neutral, 0 nothing at all.
    int effectiveness(State& state, int side, const Use& use);
    bool can_switch(State& state, int side);
    bool grounded(State& state, int side);

    //  Leave the luck out: every roll in the middle, no critical hits, no side effects
    //  below 30%. For the parts of the tests that need the same every time.
    bool plain = false;
    //  A roll for every hit. (Otherwise only where it decides about a KO: the rest is the
    //  middle, which makes a search calmer.)
    bool every_roll = false;

private:
    enum class Cause : uint8_t{ MOVE, INDIRECT, SELF, RECOIL };

    //  Reading
    A ability(int side) const;
    A foe_ability(int side) const;      //  Of the foe of the user "side", for its move.
    I item(int side) const;
    Weather weather() const;
    bool has_type(int side, Type type) const;
    void types_of(int side, Type out[3]) const;
    int boosted(int stat, int boost) const;
    int max_hp(int side) const;
    int base_hp(int side) const;        //  Without the Dynamax: what heals or hurts by a part goes by this.
    int weight(int side) const;
    int critical_stage(int side, const Use& use) const;
    double critical_chance(int side, const Use& use) const;
    int priority(int side, uint8_t choice);
    bool moves_first(int side, uint8_t own, uint8_t other);
    uint8_t* pp_of(int side, int slot);
    bool removable(int side) const;

    //  Moves
    Use prepare(int side, M move, bool special);
    int base_power(int side, const Use& use);
    int accuracy(int side, const Use& use);     //  In percent of 100; -1: cannot miss
    bool immune(int side, const Use& use);
    bool goes_through_abilities(int side, const Move& move) const;
    Damage calculate(int side, const Use& use, bool critical);
    Damage calculate_old(int side, const Use& use, bool critical);
    int roll(const Damage& damage, int hp);
    void do_move(int side, uint8_t choice);
    void use_move(int side, M move, bool special, bool called, bool pursuit = false);
    bool before_move(int side, M move);
    void hit_with(int side, Use& use);
    void status_move(int side, Use& use);
    bool blocked(int side, const Use& use);
    void after_hit(int side, const Use& use, int dealt, bool on_substitute);
    void apply(int from, int to, const Effect& effect, bool secondary);
    void max_move_effect(int side, const Use& use);
    void z_effect(int side, const Use& use);
    void crash(int side);
    void drain(int side, const Use& use, int dealt);
    void rampage(int side);

    //  Changes
    int hurt(int side, int amount, Cause cause);
    void heal(int side, int amount);
    bool boost(int side, const int8_t boosts[STATS], int from);
    bool boost(int side, Stat stat, int amount, int from);
    bool give_status(int side, Status status, int from, bool hazard = false);
    bool give_volatile(int side, Volatile v, int from, bool secondary);
    void set_weather(Weather weather, int side, bool lasting);
    void set_terrain(Terrain terrain, int side);
    void strong_weather();      //  The weather of a Primal goes with it.
    void lose_item(int side, bool used);
    void eat_check(int side);
    void cure(int side);
    void change_forme(int side, const Build* build, bool for_good);
    void switch_out(int side);
    void switch_in(int side, int slot, bool pass_on = false, bool shed_tail = false);
    void arrive(int side);
    void hazards(int side);
    void abilities_in(int side);
    void boosted_by_field(int side);
    void forme_by_hp(int side);
    void ice_face(int side);
    void drag(int side);
    void ask_pivot(int side, Move::Pivot kind);

    //  The turn
    void run();
    void gimmicks(int side);
    void residual();
    void end_turn();
    bool wait_for_pivot();
    bool settle();          //  Who fainted? True: the battle ended.
    void put(int side, int slot);
    void absorb(int side, const Use& use);
    void transform(int side);
    void touched(int side, const Use& use);
    void replace_ability(int side, A ability);
    bool status_immune(int side, Status status, int from) const;
    bool usable(int side, int slot, bool special);
    int living(int side) const;
    bool has_living_bench(int side) const;

    //  By poison, a burn and Leech Seed.
    void hurt_by_status(int side);

    const Dex& m_dex;
    const int m_gen;
    Random& m_random;
    State* s = nullptr;
    int m_pivot = -1;               //  Who has to switch before the turn goes on.
    bool m_meal = false;            //  Up to generation 3 berries for HP are eaten at one moment of the turn.
};



}
}
}
#endif
