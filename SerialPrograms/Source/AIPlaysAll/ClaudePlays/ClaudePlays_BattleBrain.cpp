/*  AIPlaysAll AI Plays: which move is best in a Pokemon battle
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  How a choice is weighed: what may happen in the next ten turns is worked
 *  out as chances, for both sides at once. Every move of the one that fights
 *  is tried as the first one, followed by its best attack again and again;
 *  the one in front answers with its attacks (half of the time the strongest,
 *  otherwise any). Out come the chance to win, the HP that are left of either
 *  and with that what the choice is worth, counted in Pokemon: 1 for one in
 *  full health, a bit less than half for one that hardly stands. A sleeping
 *  powder, a Swords Dance or a Recover need no rules of their own that way:
 *  they pay in the turns after them, or they do not.
 *
 *  Left out: the weather, items, flinches and what a trainer has behind the
 *  one in front.
 *
 */

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <utility>
#include "ClaudePlays_BattleBrain.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace ClaudePlays{
namespace BattleBrain{


namespace{

//  How many turns are looked ahead.
constexpr int TURNS = 10;
//  "Per turn": 1 to TURNS; 0 is before the first one.
template <typename Thing>
using PerTurn = std::array<Thing, (size_t)TURNS + 1>;

//  A Pokemon that hardly stands, against one in full health (1).
const double STANDS = 0.4;
//  What it costs when the last one faints, on top of that Pokemon itself.
const double ALL_LOST = 1.0;
//  A switch has to be this much better than staying,
const double SWITCH_COST = 0.2;
//  and this much more where the next hit is enough to win.
const double FINISH_FIRST = 0.3;

//  Moves with rules of their own, by their number in the game.
enum MoveNumber : int{
    FLY = 19, LOW_KICK = 67, DIG = 91, LIGHT_SCREEN = 113, REFLECT = 115, PSYWAVE = 149, REST = 156,
    TRIPLE_KICK = 167, SNORE = 173, CURSE = 174, FLAIL = 175, REVERSAL = 179, BELLY_DRUM = 187,
    FALSE_SWIPE = 206, SWAGGER = 207, FUTURE_SIGHT = 248, BEAT_UP = 251, FAKE_OUT = 252, FLATTER = 260,
    FACADE = 263, FOCUS_PUNCH = 264, SMELLINGSALT = 265, REVENGE = 279, YAWN = 281, ENDEAVOR = 283,
    ERUPTION = 284, DIVE = 291, WATER_SPOUT = 323, BOUNCE = 340, DOOM_DESIRE = 353,
    STRUGGLE = 165,
    ROLLOUT = 205,
    FURY_CUTTER = 210,
    ICE_BALL = 301,
};
bool is_sound(int number){
    static const int SOUNDS[] = {45, 46, 47, 48, 103, 173, 195, 215, 253, 304, 319, 320};
    return std::find(std::begin(SOUNDS), std::end(SOUNDS), number) != std::end(SOUNDS);
}

const char* stat_word(Stat stat){
    switch (stat){
    case Stat::ATTACK:      return "Attack";
    case Stat::DEFENSE:     return "Defense";
    case Stat::SPEED:       return "Speed";
    case Stat::SP_ATTACK:   return "Special Attack";
    case Stat::SP_DEFENSE:  return "Special Defense";
    case Stat::ACCURACY:    return "accuracy";
    case Stat::EVASION:     return "evasion";
    default:                return "nothing";
    }
}


//  ----------------------------------------------------------- who is fighting

const size_t STATS = 8;     //  By Stat.

//  A Battler with everything filled in that was not known.
struct Fighter{
    std::string name;
    int species = 0;
    int level = 1;
    Type first = Type::NORMAL;
    Type second = Type::NONE;
    int hp = 1;
    int max_hp = 1;
    std::array<int, STATS> stat{};
    std::array<int, STATS> stage{};
    //  The stages that are in the stats already.
    std::array<int, STATS> included{};
    int base_speed = 70;
    Status status = Status::NONE;
    bool confused = false;
    bool seeded = false;
    bool reflect = false;
    bool light_screen = false;
    std::vector<Move> moves;
    std::string ability;    //  Small letters only: "waterabsorb".

    //  The turn in which a status that is tried out begins to count; 0: it had
    //  it before.
    int status_from = 0;
    int confused_from = 0;
    bool rests = false;     //  Asleep by Rest: two turns exactly.

    bool is(Type type) const{
        return first == type || second == type;
    }
    bool has(const char* its_ability) const{
        return ability == its_ability;
    }
    double share() const{
        return (double)hp / max_hp;
    }
};

int guessed_stat(Generation generation, int base, int level){
    //  In between the best and the worst it can be born with, never trained.
    return generation == Generation::RUBY_TO_EMERALD
        ? (2 * base + 15) * level / 100 + 5
        : 2 * (base + 8) * level / 100 + 5;
}
int guessed_hp(Generation generation, int base, int level){
    return guessed_stat(generation, base, level) + level + 5;
}

int clamp_stage(int stage){
    return std::clamp(stage, -6, 6);
}

Fighter make_fighter(Generation generation, const Battler& battler){
    Fighter fighter;
    fighter.name = battler.name;
    fighter.species = battler.species;
    fighter.level = std::clamp(battler.level, 1, 255);
    fighter.first = battler.first;
    fighter.second = battler.second;
    fighter.status = battler.status;
    fighter.confused = battler.confused;
    fighter.seeded = battler.seeded;
    fighter.reflect = battler.reflect;
    fighter.light_screen = battler.light_screen;
    fighter.moves = battler.moves;
    for (const char ch : battler.ability){
        if (std::isalpha((unsigned char)ch)){
            fighter.ability += (char)std::tolower((unsigned char)ch);
        }
    }

    Species species = species_by_number(generation, battler.species);
    if (species.name.empty()){
        species.hp = species.attack = species.defense = species.speed = species.sp_attack = species.sp_defense = 70;
    }
    fighter.base_speed = species.speed;

    int sp_attack = battler.sp_attack;
    int sp_defense = battler.sp_defense;
    if (generation == Generation::RED_BLUE_YELLOW){
        //  One "Special" there: whichever was given.
        if (sp_attack <= 0){
            sp_attack = sp_defense;
        }
        if (sp_defense <= 0){
            sp_defense = sp_attack;
        }
    }
    const auto stat = [&](Stat which, int given, int base){
        int value = given;
        if (value <= 0){
            value = guessed_stat(generation, base, fighter.level);
            if (generation != Generation::RUBY_TO_EMERALD){
                //  As the game would have it in its memory.
                if (which == Stat::ATTACK && fighter.status == Status::BURNED){
                    value /= 2;
                }
                if (which == Stat::SPEED && fighter.status == Status::PARALYZED){
                    value /= 4;
                }
            }
        }
        fighter.stat[(size_t)which] = std::max(value, 1);
    };
    stat(Stat::ATTACK, battler.attack, species.attack);
    stat(Stat::DEFENSE, battler.defense, species.defense);
    stat(Stat::SPEED, battler.speed, species.speed);
    stat(Stat::SP_ATTACK, sp_attack, species.sp_attack);
    stat(Stat::SP_DEFENSE, sp_defense, species.sp_defense);

    fighter.stage[(size_t)Stat::ATTACK] = clamp_stage(battler.attack_stage);
    fighter.stage[(size_t)Stat::DEFENSE] = clamp_stage(battler.defense_stage);
    fighter.stage[(size_t)Stat::SPEED] = clamp_stage(battler.speed_stage);
    fighter.stage[(size_t)Stat::SP_ATTACK] = clamp_stage(battler.sp_attack_stage);
    fighter.stage[(size_t)Stat::SP_DEFENSE] = clamp_stage(battler.sp_defense_stage);
    fighter.stage[(size_t)Stat::ACCURACY] = clamp_stage(battler.accuracy_stage);
    fighter.stage[(size_t)Stat::EVASION] = clamp_stage(battler.evasion_stage);
    if (battler.stages_included){
        fighter.included = fighter.stage;
        fighter.included[(size_t)Stat::ACCURACY] = 0;
        fighter.included[(size_t)Stat::EVASION] = 0;
    }

    fighter.max_hp = battler.max_hp;
    fighter.hp = battler.hp;
    if (fighter.max_hp <= 0){
        fighter.max_hp = std::max(guessed_hp(generation, species.hp, fighter.level), battler.hp);
        if (battler.hp <= 0){
            fighter.hp = fighter.max_hp;
        }
    }
    fighter.hp = std::clamp(fighter.hp, 0, fighter.max_hp);
    return fighter;
}

//  What a stage does with a stat, in percent.
double stage_factor(Generation generation, int stage){
    if (generation == Generation::RUBY_TO_EMERALD){
        return stage >= 0 ? (2.0 + stage) / 2 : 2.0 / (2 - stage);
    }
    static const int PERCENT[] = {25, 28, 33, 40, 50, 66, 100, 150, 200, 250, 300, 350, 400};
    return PERCENT[stage + 6] / 100.0;
}
double accuracy_factor(Generation generation, int stage){
    if (generation == Generation::RED_BLUE_YELLOW){
        return stage_factor(generation, stage);
    }
    return stage >= 0 ? (3.0 + stage) / 3 : 3.0 / (3 - stage);
}

int stat_now(Generation generation, const Fighter& fighter, Stat which){
    const size_t index = (size_t)which;
    double value = fighter.stat[index];
    if (fighter.stage[index] != fighter.included[index]){
        value = value * stage_factor(generation, fighter.stage[index]) / stage_factor(generation, fighter.included[index]);
    }
    if (which == Stat::SPEED && generation == Generation::RUBY_TO_EMERALD && fighter.status == Status::PARALYZED){
        value /= 4;
    }
    return std::max((int)(value + 1e-6), 1);
}


//  ------------------------------------------------------------ what a move does

bool is_physical(Type type){
    return type < Type::FIRE || type == Type::NONE;
}

//  Neither its user's type nor the other's counts.
bool is_typeless(Generation generation, const Move& move){
    return move.type == Type::NONE ||
        move.number == FUTURE_SIGHT || move.number == DOOM_DESIRE || move.number == BEAT_UP ||
        (move.number == STRUGGLE && generation != Generation::RED_BLUE_YELLOW);
}

//  0 when the types or the ability keep the move out.
double effect_on(Generation generation, const Fighter& target, const Move& move){
    if (is_typeless(generation, move)){
        return 1;
    }
    const double effect = effectiveness(generation, move.type, target.first, target.second);
    if (generation == Generation::RUBY_TO_EMERALD && !target.ability.empty()){
        if (
            (move.type == Type::GROUND && target.has("levitate")) ||
            (move.type == Type::WATER && target.has("waterabsorb")) ||
            (move.type == Type::ELECTRIC && target.has("voltabsorb")) ||
            (move.type == Type::FIRE && target.has("flashfire")) ||
            (is_sound(move.number) && target.has("soundproof")) ||
            (move.power > 0 && effect < 2 && target.has("wonderguard"))
        ){
            return 0;
        }
    }
    return effect;
}

//  The power in this very situation; 0: the move fails.
int power_now(Generation generation, const Fighter& user, const Fighter& target, const Move& move){
    int power = move.power;
    switch (move.number){
    case FLAIL:
    case REVERSAL:{
        const int part = 48 * user.hp / user.max_hp;
        power = part <= 1 ? 200 : part <= 4 ? 150 : part <= 9 ? 100 : part <= 16 ? 80 : part <= 32 ? 40 : 20;
        break;
    }
    case ERUPTION:
    case WATER_SPOUT:
        power = std::max(150 * user.hp / user.max_hp, 1);
        break;
    case FACADE:
        if (user.status == Status::POISONED || user.status == Status::BURNED || user.status == Status::PARALYZED){
            power *= 2;
        }
        break;
    case SMELLINGSALT:
        if (target.status == Status::PARALYZED){
            power *= 2;
        }
        break;
    case REVENGE:
        //  Twice as much after a hit, and it always goes last.
        power = power * 3 / 2;
        break;
    case SNORE:
        if (user.status != Status::ASLEEP){
            return 0;
        }
        break;
    case FOCUS_PUNCH:
        //  A hit before it breaks it off.
        if (target.status != Status::ASLEEP && target.status != Status::FROZEN){
            return 0;
        }
        break;
    case FAKE_OUT:
        //  Only in the first turn after coming in, which nobody tells here.
        return 0;
    case TRIPLE_KICK:
        power *= 5;     //  10, 20 and 30, if none misses.
        break;
    default:
        break;
    }
    if (move.effect == Effect::DREAM_EATER && target.status != Status::ASLEEP){
        return 0;
    }
    if (
        generation == Generation::RUBY_TO_EMERALD && user.hp * 3 <= user.max_hp && (
            (move.type == Type::GRASS && user.has("overgrow")) ||
            (move.type == Type::FIRE && user.has("blaze")) ||
            (move.type == Type::WATER && user.has("torrent")) ||
            (move.type == Type::BUG && user.has("swarm"))
        )
    ){
        power = power * 3 / 2;
    }
    return power;
}

//  The damage of one hit with the types in it, before the luck of the draw.
int full_hit(
    Generation generation, const Fighter& user, const Fighter& target,
    const Move& move, int power, bool critical
){
    const bool physical = is_physical(move.type);
    int64_t attack = stat_now(generation, user, physical ? Stat::ATTACK : Stat::SP_ATTACK);
    int64_t defense = stat_now(generation, target, physical ? Stat::DEFENSE : Stat::SP_DEFENSE);
    const bool screen = !critical && (physical ? target.reflect : target.light_screen);
    int64_t damage;
    if (generation == Generation::RUBY_TO_EMERALD){
        const bool ill = user.status != Status::NONE;
        if (physical){
            if (user.has("hugepower") || user.has("purepower")){
                attack *= 2;
            }
            if (user.has("hustle") || (user.has("guts") && ill)){
                attack = attack * 3 / 2;
            }
            if (target.has("marvelscale") && target.status != Status::NONE){
                defense = defense * 3 / 2;
            }
        }else if ((move.type == Type::FIRE || move.type == Type::ICE) && target.has("thickfat")){
            attack = std::max<int64_t>(attack / 2, 1);
        }
        if (move.effect == Effect::EXPLODES){
            defense = std::max<int64_t>(defense / 2, 1);
        }
        damage = (2 * user.level / 5 + 2) * power * attack / defense / 50;
        if (physical && user.status == Status::BURNED && !user.has("guts")){
            damage /= 2;
        }
        if (screen){
            damage /= 2;
        }
        damage = std::max<int64_t>(damage, physical ? 1 : 0) + 2;
        if (critical){
            damage *= 2;
        }
    }else{
        if (screen){
            defense *= 2;
        }
        if (move.effect == Effect::EXPLODES){
            defense = std::max<int64_t>(defense / 2, 1);
        }
        if (attack > 255 || defense > 255){
            //  The game calculates with one byte.
            attack = std::max<int64_t>(attack / 4, 1);
            defense = std::max<int64_t>(defense / 4, 1);
        }
        //  Critical: twice the level in generation 1, twice the damage after it.
        const int level = generation == Generation::RED_BLUE_YELLOW && critical ? 2 * user.level : user.level;
        damage = (2 * level / 5 + 2) * power * attack / defense / 50;
        if (generation == Generation::GOLD_SILVER_CRYSTAL && critical){
            damage *= 2;
        }
        damage = std::min<int64_t>(damage, 997) + 2;
    }
    if (is_typeless(generation, move)){
        return (int)damage;
    }
    if (user.is(move.type)){
        damage = damage * 3 / 2;
    }
    //  One type after the other, rounded down each time.
    const double effects[] = {
        effectiveness(generation, move.type, target.first, Type::NONE),
        target.second == target.first ? 1 : effectiveness(generation, move.type, target.second, Type::NONE),
    };
    for (const double effect : effects){
        if (effect == 0){
            return 0;
        }
        damage = damage * (int)(effect * 10) / 10;
        if (generation != Generation::RED_BLUE_YELLOW){
            damage = std::max<int64_t>(damage, 1);
        }
    }
    return (int)damage;
}

//  The luck of the draw: 217 to 255 parts of 255, or 85 to 100 parts of 100.
int luck_draws(Generation generation){
    return generation == Generation::RUBY_TO_EMERALD ? 16 : 39;
}
int with_luck(Generation generation, int damage, int draw){
    if (damage <= 0){
        return 0;
    }
    if (generation == Generation::RUBY_TO_EMERALD){
        return std::max(damage * (85 + draw) / 100, 1);
    }
    return damage == 1 ? 1 : std::max(damage * (217 + draw) / 255, 1);
}

double critical_chance(Generation generation, const Fighter& user, const Fighter& target, const Move& move){
    switch (generation){
    case Generation::RED_BLUE_YELLOW:
        //  By the speed of the species.
        return std::min(255, (move.often_critical ? 8 : 1) * (user.base_speed / 2)) / 256.0;
    case Generation::GOLD_SILVER_CRYSTAL:
        return move.often_critical ? 1.0 / 4 : 17.0 / 256;
    default:
        if (target.has("battlearmor") || target.has("shellarmor")){
            return 0;
        }
        return move.often_critical ? 1.0 / 8 : 1.0 / 16;
    }
}

double hit_chance(Generation generation, const Fighter& user, const Fighter& target, const Move& move){
    if (move.effect == Effect::ONE_HIT_KO){
        const int above = user.level - target.level;
        switch (generation){
        case Generation::RED_BLUE_YELLOW:
            return stat_now(generation, user, Stat::SPEED) >= stat_now(generation, target, Stat::SPEED)
                ? move.accuracy / 100.0 : 0;
        case Generation::GOLD_SILVER_CRYSTAL:
            return above < 0 ? 0 : std::min(1.0, (move.accuracy * 255 / 100 + 2 * above) / 256.0);
        default:
            return above < 0 || target.has("sturdy") ? 0 : std::min(1.0, (move.accuracy + above) / 100.0);
        }
    }
    if (move.accuracy <= 0){
        return 1;
    }
    double chance = move.accuracy / 100.0;
    if (generation == Generation::RED_BLUE_YELLOW){
        chance *= accuracy_factor(generation, user.stage[(size_t)Stat::ACCURACY]) *
            accuracy_factor(generation, -target.stage[(size_t)Stat::EVASION]);
    }else{
        chance *= accuracy_factor(
            generation, clamp_stage(user.stage[(size_t)Stat::ACCURACY] - target.stage[(size_t)Stat::EVASION])
        );
    }
    if (user.has("compoundeyes")){
        chance *= 1.3;
    }
    if (user.has("hustle") && is_physical(move.type)){
        chance *= 0.8;
    }
    return std::min(chance, 1.0);
}


//  One use of a move against the one in front: every damage it may do with its
//  chance (together 1, the misses are a damage of 0).
struct Hits{
    std::vector<std::pair<int, double>> list;

    void add(int damage, double chance){
        if (chance <= 0){
            return;
        }
        if (!list.empty() && list.back().first == damage){
            list.back().second += chance;
        }else{
            list.emplace_back(damage, chance);
        }
    }
};
struct Attack{
    //  It can do damage in this situation.
    bool damages = false;
    double effect = 1;
    double hit = 1;
    int least = 0;
    int most = 0;
    //  When it hits, with the critical ones.
    double average = 0;
    Hits hits;
    bool halves = false;        //  Super Fang
    bool leaves_one = false;    //  False Swipe
    bool at_once = false;       //  A one-hit KO

    double chance_of(int hp) const{
        double chance = 0;
        for (const auto& [damage, part] : hits.list){
            if (damage >= hp && !(leaves_one || (halves && hp > 1))){
                chance += part;
            }
        }
        return chance;
    }
};

Attack work_out(Generation generation, const Fighter& user, const Fighter& target, const Move& move){
    Attack attack;
    attack.effect = effect_on(generation, target, move);
    attack.hit = hit_chance(generation, user, target, move);
    //  In generation 1 the types do not count for these at all.
    const bool shut_out = attack.effect == 0 && !(
        generation == Generation::RED_BLUE_YELLOW &&
        (move.effect == Effect::FIXED_DAMAGE || move.effect == Effect::LEVEL_DAMAGE || move.effect == Effect::HALF_OF_HP)
    );
    const auto same_every_time = [&](int damage){
        attack.damages = !shut_out && damage > 0 && attack.hit > 0;
        if (attack.damages){
            attack.effect = 1;
            attack.least = attack.most = damage;
            attack.average = damage;
            attack.hits.add(damage, attack.hit);
            attack.hits.add(0, 1 - attack.hit);
        }
    };

    switch (move.effect){
    case Effect::FIXED_DAMAGE:
        same_every_time(move.fixed);
        return attack;
    case Effect::LEVEL_DAMAGE:
        same_every_time(user.level);
        if (attack.damages && move.number == PSYWAVE){
            //  Anything around that.
            attack.least = generation == Generation::RUBY_TO_EMERALD ? std::max(user.level / 2, 1) : 1;
            attack.most = std::max(user.level * 3 / 2, attack.least);
            attack.average = (attack.least + attack.most) / 2.0;
            attack.hits.list.clear();
            for (int part = 0; part < 4; part++){
                attack.hits.add(attack.least + (attack.most - attack.least) * part / 3, attack.hit / 4);
            }
            attack.hits.add(0, 1 - attack.hit);
        }
        return attack;
    case Effect::HALF_OF_HP:
        same_every_time(std::max(target.hp / 2, 1));
        attack.halves = true;
        return attack;
    case Effect::ONE_HIT_KO:
        same_every_time(target.max_hp);
        attack.at_once = true;
        return attack;
    default:
        break;
    }
    if (move.number == ENDEAVOR){
        same_every_time(target.hp - user.hp);
        return attack;
    }

    const int power = power_now(generation, user, target, move);
    if (power <= 0 || shut_out || attack.hit <= 0){
        return attack;
    }
    if (move.effect == Effect::EXPLODES && target.has("damp")){
        return attack;
    }
    const int normal = full_hit(generation, user, target, move, power, false);
    if (normal <= 0){
        return attack;
    }
    attack.damages = true;
    attack.leaves_one = move.number == FALSE_SWIPE;
    const int critical = full_hit(generation, user, target, move, power, true);
    const double often = critical_chance(generation, user, target, move);
    const int draws = luck_draws(generation);
    const int least = with_luck(generation, normal, 0);
    const int most = with_luck(generation, normal, draws - 1);
    const double middle = (least + most) / 2.0 * (1 - often) + critical * 0.925 * often;

    //  How often it hits, and the chance of that.
    std::vector<std::pair<int, double>> times;
    if (move.effect == Effect::TWO_TO_FIVE_HITS){
        times.emplace_back(2, 3.0 / 8);
        times.emplace_back(3, 3.0 / 8);
        times.emplace_back(4, 1.0 / 8);
        times.emplace_back(5, 1.0 / 8);
    }else{
        times.emplace_back(move.effect == Effect::TWO_HITS ? 2 : 1, 1.0);
    }
    attack.least = least * times.front().first;
    attack.most = most * times.back().first;
    for (const auto& [count, part] : times){
        attack.average += middle * count * part;
        if (count == 1){
            for (int draw = 0; draw < draws; draw++){
                attack.hits.add(with_luck(generation, normal, draw), attack.hit * (1 - often) / draws);
            }
            for (int draw = 0; draw < 4; draw++){
                attack.hits.add(with_luck(generation, critical, draw * (draws - 1) / 3), attack.hit * often / 4);
            }
        }else{
            //  More hits together are seldom all low or all high.
            const double spread = (most - least) * count / 6.0;
            for (int draw = -1; draw <= 1; draw++){
                attack.hits.add((int)(middle * count + draw * spread + 0.5), attack.hit * part / 3);
            }
        }
    }
    if (attack.leaves_one){
        attack.least = std::min(attack.least, std::max(target.hp - 1, 0));
        attack.most = std::min(attack.most, std::max(target.hp - 1, 0));
    }
    attack.hits.add(0, 1 - attack.hit);
    return attack;
}

bool can_be_used(const Move& move){
    return move.pp != 0 && !move.disabled;
}


//  ------------------------------------------------------ what a status move does

//  Why "move" cannot do to "target" what it is for (not its damage); nullptr:
//  it can.
const char* no_use(Generation generation, const Fighter& user, const Fighter& target, const Move& move){
    const bool by_itself = move.power <= 0;
    const bool third = generation == Generation::RUBY_TO_EMERALD;
    if (by_itself && third && is_sound(move.number) && target.has("soundproof")){
        return "it cannot be heard";
    }
    if (!by_itself && third && target.has("shielddust")){
        return "no effect on it";
    }
    switch (move.effect){
    case Effect::PUTS_TO_SLEEP:
    case Effect::PARALYZES:
    case Effect::POISONS:
    case Effect::BURNS:
    case Effect::FREEZES:
        if (target.status != Status::NONE){
            return "it has a status already";
        }
        if (!by_itself && generation == Generation::RED_BLUE_YELLOW && target.is(move.type)){
            return "no effect on its type";
        }
        break;
    default:
        break;
    }
    switch (move.effect){
    case Effect::PUTS_TO_SLEEP:
        return target.has("insomnia") || target.has("vitalspirit") ? "it never sleeps" : nullptr;
    case Effect::PARALYZES:
        if (by_itself){
            if (generation == Generation::RED_BLUE_YELLOW){
                if (move.type == Type::ELECTRIC && target.is(Type::GROUND)){
                    return "no effect on its type";
                }
            }else if (effect_on(generation, target, move) == 0){
                return "no effect on its type";
            }
        }
        return target.has("limber") ? "it cannot be paralyzed" : nullptr;
    case Effect::POISONS:
        if (target.is(Type::POISON) || target.is(Type::STEEL)){
            return "no effect on its type";
        }
        return target.has("immunity") ? "it cannot be poisoned" : nullptr;
    case Effect::BURNS:
        if (target.is(Type::FIRE) || (by_itself && effect_on(generation, target, move) == 0)){
            return "no effect on its type";
        }
        return target.has("waterveil") ? "it cannot be burned" : nullptr;
    case Effect::FREEZES:
        return target.is(Type::ICE) || target.has("magmaarmor") ? "it cannot be frozen" : nullptr;
    case Effect::CONFUSES:
        return
            target.confused ? "it is confused already" :
            target.has("owntempo") ? "it cannot be confused" :
            nullptr;
    case Effect::LEECH_SEED:
        return
            target.seeded ? "it is seeded already" :
            target.is(Type::GRASS) ? "no effect on its type" :
            nullptr;
    case Effect::LOWERS_STATS:
        if (third && (target.has("clearbody") || target.has("whitesmoke"))){
            return "its stats cannot be lowered";
        }
        if (
            (move.stat == Stat::ATTACK && target.has("hypercutter")) ||
            (move.stat == Stat::ACCURACY && target.has("keeneye"))
        ){
            return "its stats cannot be lowered";
        }
        if (move.stat == Stat::NONE){
            return "no use here";
        }
        return target.stage[(size_t)move.stat] <= -6 && (
            move.second_stat == Stat::NONE || target.stage[(size_t)move.second_stat] <= -6
        ) ? "it cannot go any lower" : nullptr;
    case Effect::RAISES_STATS:
        if (move.stat == Stat::NONE){
            return "no use here";
        }
        if ((move.number == REFLECT && user.reflect) || (move.number == LIGHT_SCREEN && user.light_screen)){
            return "it is up already";
        }
        if (move.number == REFLECT || move.number == LIGHT_SCREEN){
            return nullptr;
        }
        if (move.number == CURSE && user.is(Type::GHOST)){
            return "for a Ghost it costs half of the HP";
        }
        if (move.number == BELLY_DRUM && user.hp * 2 <= user.max_hp){
            return "it needs more than half of the HP";
        }
        return user.stage[(size_t)move.stat] >= 6 && (
            move.second_stat == Stat::NONE || user.stage[(size_t)move.second_stat] >= 6
        ) ? "it cannot go any higher" : nullptr;
    case Effect::HEALS_USER:
        return user.hp >= user.max_hp ? "nothing to heal" : nullptr;
    default:
        return "no use here";
    }
}

void change_stage(Fighter& fighter, Stat stat, int by){
    if (stat != Stat::NONE){
        int& stage = fighter.stage[(size_t)stat];
        stage = clamp_stage(stage + by);
    }
}

void give_status(Generation generation, Fighter& fighter, Status status, int from_turn){
    fighter.status = status;
    fighter.status_from = from_turn;
    if (generation != Generation::RUBY_TO_EMERALD){
        //  It goes into the stats there.
        if (status == Status::BURNED){
            int& attack = fighter.stat[(size_t)Stat::ATTACK];
            attack = std::max(attack / 2, 1);
        }else if (status == Status::PARALYZED){
            int& speed = fighter.stat[(size_t)Stat::SPEED];
            speed = std::max(speed / 4, 1);
        }
    }
}

//  Both as they are after the move did what it is for. "goes_first": the user
//  was before the other one in this turn.
void take_effect(Generation generation, Fighter& user, Fighter& target, const Move& move, bool goes_first){
    const int next_action = goes_first ? 1 : 2;
    switch (move.effect){
    case Effect::PUTS_TO_SLEEP:
        give_status(generation, target, Status::ASLEEP, next_action + (move.number == YAWN ? 1 : 0));
        break;
    case Effect::PARALYZES:
        give_status(generation, target, Status::PARALYZED, next_action);
        break;
    case Effect::POISONS:
        give_status(generation, target, Status::POISONED, next_action);
        break;
    case Effect::BURNS:
        give_status(generation, target, Status::BURNED, next_action);
        break;
    case Effect::FREEZES:
        give_status(generation, target, Status::FROZEN, next_action);
        break;
    case Effect::CONFUSES:
        target.confused = true;
        target.confused_from = next_action;
        if (move.number == SWAGGER){
            change_stage(target, Stat::ATTACK, 2);
        }else if (move.number == FLATTER){
            change_stage(target, Stat::SP_ATTACK, 1);
        }
        break;
    case Effect::LEECH_SEED:
        target.seeded = true;
        break;
    case Effect::LOWERS_STATS:
        change_stage(target, move.stat, -move.stages);
        change_stage(target, move.second_stat, -move.stages);
        break;
    case Effect::RAISES_STATS:
        if (move.number == REFLECT){
            user.reflect = true;
        }else if (move.number == LIGHT_SCREEN){
            user.light_screen = true;
        }else{
            change_stage(user, move.stat, move.stages);
            change_stage(user, move.second_stat, move.stages);
            if (move.number == CURSE){
                change_stage(user, Stat::SPEED, -1);
            }else if (move.number == BELLY_DRUM){
                user.hp = std::max(user.hp - user.max_hp / 2, 1);
            }
        }
        break;
    case Effect::HEALS_USER:
        if (move.number == REST){
            user.hp = user.max_hp;
            user.status = Status::ASLEEP;
            user.status_from = 2;
            user.rests = true;
        }else{
            user.hp = std::min(user.hp + user.max_hp / 2, user.max_hp);
        }
        break;
    default:
        break;
    }
}

//  The chance that "fighter" gets to do its move in turn "turn".
double acts(Generation generation, const Fighter& fighter, int turn){
    double chance = 1;
    if (fighter.status_from <= turn || fighter.status_from == 0){
        const bool fresh = fighter.status_from > 0;
        //  The how manieth turn with it, as far as is known.
        const int nth = fresh ? turn - fighter.status_from + 1 : turn;
        switch (fighter.status){
        case Status::ASLEEP:
            if (fighter.rests){
                chance = nth <= 2 ? 0 : 1;
            }else{
                //  The most turns that are lost; how many of them are gone is
                //  not known.
                const int longest =
                    generation == Generation::RED_BLUE_YELLOW ? 7 :
                    generation == Generation::GOLD_SILVER_CRYSTAL ? 6 : 4;
                const bool wakes_and_acts = generation != Generation::RED_BLUE_YELLOW;
                chance = (double)(fresh || !wakes_and_acts ? nth - 1 : nth) / longest;
            }
            break;
        case Status::PARALYZED:
            chance = 0.75;
            break;
        case Status::FROZEN:
            chance =
                generation == Generation::RED_BLUE_YELLOW ? 0 :
                generation == Generation::GOLD_SILVER_CRYSTAL ? 1 - std::pow(0.9, nth) :
                1 - std::pow(0.8, nth);
            break;
        default:
            break;
        }
    }
    if (fighter.confused){
        const int nth = fighter.confused_from > 0 ? turn - fighter.confused_from + 1 : turn + 1;
        if (nth >= 1 && nth <= 3){
            chance *= 0.5;
        }
    }
    if (fighter.has("truant")){
        chance *= 0.5;
    }
    return std::clamp(chance, 0.0, 1.0);
}

//  HP lost at the end of every turn.
int lost_every_turn(Generation generation, const Fighter& fighter){
    const int part = std::max(fighter.max_hp / (generation == Generation::RED_BLUE_YELLOW ? 16 : 8), 1);
    int lost = 0;
    if (fighter.status == Status::POISONED || fighter.status == Status::BURNED){
        lost += part;
    }
    if (fighter.seeded){
        lost += part;
    }
    return lost;
}

//  The chance to go before the other one, without a move of priority.
double goes_first(Generation generation, const Fighter& mine, const Fighter& foe){
    const int my_speed = stat_now(generation, mine, Stat::SPEED);
    const int its_speed = stat_now(generation, foe, Stat::SPEED);
    return my_speed > its_speed ? 1 : my_speed == its_speed ? 0.5 : 0;
}


//  ------------------------------------------------------------- the turns ahead

//  How the HP of one side go: the chance that it still stands after each turn,
//  and its HP then (times that chance).
struct Track{
    PerTurn<double> stands{};
    PerTurn<double> hp{};
};
//  What is done to it in one turn: nullptr is nothing.
struct Turn{
    const Attack* attack = nullptr;
    double acts = 1;
    int lost = 0;
};

Track track(const Fighter& target, const PerTurn<Turn>& turns){
    //  In steps of a few HP for one with many.
    const int step = target.hp / 160 + 1;
    const int start = (target.hp + step - 1) / step;
    const auto in_steps = [&](int damage){
        return damage >= target.hp ? start : (damage + step / 2) / step;
    };
    Track result;
    result.stands[0] = 1;
    result.hp[0] = target.hp;
    std::vector<double> now((size_t)start + 1, 0.0);
    std::vector<double> next(now.size());
    now[(size_t)start] = 1;
    std::vector<std::pair<int, double>> hits;
    const Attack* hits_of = nullptr;
    for (int turn = 1; turn <= TURNS; turn++){
        const Turn& what = turns[(size_t)turn];
        const int lost = what.lost > 0 ? std::max(in_steps(what.lost), 1) : 0;
        const bool attacked = what.attack != nullptr && what.acts > 0;
        if (attacked && what.attack != hits_of){
            hits_of = what.attack;
            hits.clear();
            for (const auto& [damage, chance] : what.attack->hits.list){
                const int steps = damage > 0 ? std::max(in_steps(damage), 1) : 0;
                if (!hits.empty() && hits.back().first == steps){
                    hits.back().second += chance;
                }else{
                    hits.emplace_back(steps, chance);
                }
            }
        }
        std::fill(next.begin(), next.end(), 0.0);
        next[0] = now[0];
        for (int hp = 1; hp <= start; hp++){
            const double chance = now[(size_t)hp];
            if (chance < 1e-9){
                continue;
            }
            const auto falls_to = [&](int left, double part){
                next[(size_t)std::max(left - lost, 0)] += chance * part;
            };
            if (!attacked){
                falls_to(hp, 1);
                continue;
            }
            if (what.acts < 1){
                falls_to(hp, 1 - what.acts);
            }
            for (const auto& [damage, part] : hits){
                int left = hp - damage;
                if (damage > 0 && what.attack->halves){
                    left = hp - std::max(hp / 2, 1);
                }
                if (damage > 0 && what.attack->leaves_one){
                    left = std::max(left, 1);
                }
                falls_to(std::max(left, 0), part * what.acts);
            }
        }
        now.swap(next);
        double stands = 0;
        double sum = 0;
        for (int hp = 1; hp <= start; hp++){
            stands += now[(size_t)hp];
            sum += now[(size_t)hp] * hp;
        }
        result.stands[(size_t)turn] = stands;
        result.hp[(size_t)turn] = sum * target.hp / start;
    }
    return result;
}

//  What a Pokemon is worth with this part of its HP.
double worth(double share){
    return share <= 0 ? 0 : STANDS + (1 - STANDS) * share;
}

struct Value{
    double value = 0;       //  In Pokemon, against how it stands now.
    double lose = 0;        //  The chance that the one that fights faints first
    double foe_left = 1;    //  and the part of its HP now that the other one has then.
};

//  The two of them, with what each can do, at one moment.
struct Moment{
    Fighter mine;
    Fighter foe;
    std::vector<Attack> attacks;    //  By the index of the move.
    Attack answer;                  //  Any attack of the foe, by its chance.
    //  The same in the turns after this one, when the foe knows a move that
    //  doubles each time (Fury Cutter, Rollout). Empty: as "answer".
    std::vector<Attack> later;
    double first = 0.5;             //  goes_first()

    const Attack& answer_in(int turn) const{
        return turn <= 1 || later.empty() ? answer : later[std::min((size_t)turn - 2, later.size() - 1)];
    }
};

//  Moves it probably has: of its own types, as strong as its level.
std::vector<Move> usual_moves(const Fighter& fighter){
    std::vector<Move> moves;
    for (const Type type : {fighter.first, fighter.second}){
        if (type == Type::NONE || (!moves.empty() && moves.front().type == type)){
            continue;
        }
        Move move;
        move.name = std::string("a ") + type_name(type) + " move";
        move.type = type;
        move.power = fighter.level < 15 ? 40 : fighter.level < 32 ? 60 : 80;
        moves.push_back(std::move(move));
    }
    return moves;
}

//  What the one in front does in a turn: half of the time its strongest attack,
//  otherwise any of its moves.
Attack usual_answer(Generation generation, const Fighter& foe, const Fighter& mine){
    std::vector<Move> moves;
    bool attacks = false;
    for (const Move& move : foe.moves){
        if (can_be_used(move)){
            moves.push_back(move);
            attacks |= move.power > 0 || move.effect == Effect::FIXED_DAMAGE ||
                move.effect == Effect::LEVEL_DAMAGE || move.effect == Effect::HALF_OF_HP;
        }
    }
    if (!attacks && foe.moves.size() < 4){
        for (Move& move : usual_moves(foe)){
            moves.push_back(std::move(move));
        }
    }
    std::vector<Attack> worked_out;
    size_t strongest = 0;
    double most = 0;
    for (const Move& move : moves){
        Attack attack = work_out(generation, foe, mine, move);
        double average = std::min(attack.average, (double)mine.hp) * attack.hit;
        if (move.effect == Effect::RECHARGES || move.effect == Effect::CHARGES || move.effect == Effect::EXPLODES){
            //  Every other turn; and few give themselves up.
            average /= 2;
            for (auto& [damage, chance] : attack.hits.list){
                chance = damage > 0 ? chance / 2 : chance;
            }
            attack.hits.add(0, attack.hit / 2);
        }
        if (average > most){
            most = average;
            strongest = worked_out.size();
        }
        worked_out.push_back(std::move(attack));
    }
    Attack answer;
    if (most <= 0){
        answer.hits.add(0, 1);
        return answer;
    }
    answer.damages = true;
    answer.average = most;
    answer.least = worked_out[strongest].least;
    answer.most = worked_out[strongest].most;
    std::vector<std::pair<int, double>> all;
    for (size_t index = 0; index < worked_out.size(); index++){
        const double weight = 0.5 / (double)worked_out.size() + (index == strongest ? 0.5 : 0);
        if (!worked_out[index].damages){
            all.emplace_back(0, weight);
            continue;
        }
        for (const auto& [damage, chance] : worked_out[index].hits.list){
            all.emplace_back(damage, chance * weight);
        }
    }
    //  Near ones together: that is exact enough for it, and much faster.
    std::sort(all.begin(), all.end());
    const int close = std::max(mine.hp / 40, 1);
    size_t index = 0;
    while (index < all.size()){
        double chance = 0;
        double sum = 0;
        const int from = all[index].first;
        const bool out = from >= mine.hp;
        for (; index < all.size() && (
            from == 0 ? all[index].first == 0 :
            out ? true :
            all[index].first < from + close && all[index].first < mine.hp
        ); index++){
            chance += all[index].second;
            sum += all[index].second * all[index].first;
        }
        if (chance > 0){
            answer.hits.add((int)(sum / chance + 0.5), chance);
        }
    }
    return answer;
}

Moment make_moment(Generation generation, Fighter mine, Fighter foe){
    Moment moment;
    moment.mine = std::move(mine);
    moment.foe = std::move(foe);
    for (const Move& move : moment.mine.moves){
        moment.attacks.push_back(
            can_be_used(move) ? work_out(generation, moment.mine, moment.foe, move) : Attack()
        );
    }
    moment.answer = usual_answer(generation, moment.foe, moment.mine);
    //  Whoever waits and heals against a move that doubles is beaten by it.
    Fighter stronger = moment.foe;
    for (int turn = 0; turn < 4; turn++){
        bool grows = false;
        for (Move& move : stronger.moves){
            if (can_be_used(move) && (move.number == FURY_CUTTER || move.number == ROLLOUT || move.number == ICE_BALL)){
                const int most = 16 * move_by_number(generation, move.number).power;
                grows |= move.power < most;
                move.power = std::min(2 * move.power, most);
            }
        }
        if (!grows){
            break;
        }
        moment.later.push_back(usual_answer(generation, stronger, moment.mine));
    }
    moment.first = goes_first(generation, moment.mine, moment.foe);
    return moment;
}

//  What the one that fights does, turn by turn.
struct Plan{
    PerTurn<Turn> turns{};          //  against the foe
    PerTurn<double> first{};        //  The chance to go before the foe.
    PerTurn<double> foe_acts{};     //  What is left of the foe's turn.
    PerTurn<double> cost{};         //  HP the own moves cost so far, on average.
    int filled = 0;

    explicit Plan(){
        foe_acts.fill(1);
    }

    void add(Generation generation, const Move& move, const Attack& attack, double speed_first, int foe_hp){
        if (filled >= TURNS){
            return;
        }
        const size_t turn = (size_t)filled + 1;
        const auto at = [&](size_t which){
            return which <= (size_t)TURNS;
        };
        const double order = move.priority > 0 ? 1 : move.priority < 0 ? 0 : speed_first;
        double hit_cost = 0;
        if (attack.damages){
            const double done = std::min(attack.average, (double)foe_hp) * attack.hit;
            if (move.effect == Effect::RECOIL){
                hit_cost = done / 4;
            }else if (move.effect == Effect::DRAINS || move.effect == Effect::DREAM_EATER){
                hit_cost = -done / 2;
            }
        }
        const auto uses = [&](size_t which, bool strikes){
            if (at(which)){
                turns[which].attack = strikes ? &attack : nullptr;
                first[which] = order;
                cost[which] = cost[which - 1] + (strikes ? hit_cost : 0);
            }
        };
        switch (move.effect){
        case Effect::CHARGES:
            uses(turn, false);
            uses(turn + 1, true);
            if (move.number == FLY || move.number == DIG || move.number == DIVE || move.number == BOUNCE){
                //  Out of reach in between.
                foe_acts[turn] *= 1 - order;
                if (at(turn + 1)){
                    foe_acts[turn + 1] *= order;
                }
            }
            filled += 2;
            break;
        case Effect::RECHARGES:
            uses(turn, true);
            uses(turn + 1, false);
            filled += 2;
            break;
        case Effect::TRAPS:
            uses(turn, true);
            filled++;
            if (generation == Generation::RED_BLUE_YELLOW){
                //  The other one cannot do anything as long as it holds: three
                //  turns or so.
                foe_acts[turn] *= 1 - order * attack.hit;
                for (size_t more = turn + 1; more <= turn + 2 && at(more); more++){
                    uses(more, true);
                    foe_acts[more] *= 1 - attack.hit;
                    filled++;
                }
            }
            break;
        default:
            uses(turn, true);
            filled++;
            break;
        }
    }
    void add_nothing(double speed_first){
        filled++;
        first[(size_t)filled] = speed_first;
        cost[(size_t)filled] = cost[(size_t)filled - 1];
    }
};

//  How it goes: turn 1 is "opening" (nullptr: something else, or nothing, such
//  as the turn of a switch) as things are "now", and from there on the best
//  attack again and again, as things are "then".
Value fight(Generation generation, const Moment& now, const Moment& then, const Move* opening, const Attack* opening_attack){
    const double order = opening == nullptr ? now.first :
        opening->priority > 0 ? 1 : opening->priority < 0 ? 0 : now.first;
    //  The foe's own turn 1 is before or after the effect of the opening.
    const Moment& its_first = order >= 0.5 ? then : now;

    PerTurn<Turn> on_me;
    for (int turn = 1; turn <= TURNS; turn++){
        const Moment& moment = turn == 1 ? its_first : then;
        Turn& what = on_me[(size_t)turn];
        what.attack = &moment.answer_in(turn);
        what.acts = acts(generation, moment.foe, turn);
        what.lost = lost_every_turn(generation, then.mine);
    }
    const Track untouched = track(then.mine, on_me);

    const double own_before = worth(now.mine.share());
    const double foe_before = worth(now.foe.share());
    const int foe_lost = lost_every_turn(generation, then.foe);

    Value best;
    bool any = false;
    const auto try_out = [&](const Move* again, const Attack* again_attack){
        Plan plan;
        if (opening != nullptr && opening_attack != nullptr && opening_attack->damages){
            plan.add(generation, *opening, *opening_attack, now.first, now.foe.hp);
        }else{
            plan.add_nothing(order);
        }
        const int opened = plan.filled;
        while (plan.filled < TURNS){
            if (again != nullptr){
                plan.add(generation, *again, *again_attack, then.first, then.foe.hp);
            }else{
                plan.add_nothing(then.first);
            }
        }
        bool foe_kept_busy = false;
        for (int turn = 1; turn <= TURNS; turn++){
            Turn& what = plan.turns[(size_t)turn];
            what.acts = acts(generation, turn == 1 ? now.mine : then.mine, turn);
            what.lost = turn <= opened && &now == &then ? lost_every_turn(generation, now.foe) : foe_lost;
            foe_kept_busy |= plan.foe_acts[(size_t)turn] < 1;
        }
        const Track foe = track(then.foe, plan.turns);
        Track me = untouched;
        if (foe_kept_busy){
            PerTurn<Turn> less = on_me;
            for (int turn = 1; turn <= TURNS; turn++){
                less[(size_t)turn].acts *= plan.foe_acts[(size_t)turn];
            }
            me = track(then.mine, less);
        }

        double own_after = 0;
        double foe_after = 0;
        double lose = 0;
        double left = 0;
        double turns = 0;
        for (size_t turn = 1; turn <= (size_t)TURNS; turn++){
            const double before = plan.first[turn];
            const double foe_falls = foe.stands[turn - 1] - foe.stands[turn];
            const double me_falls = me.stands[turn - 1] - me.stands[turn];
            const double win = foe_falls * (before * me.stands[turn - 1] + (1 - before) * me.stands[turn]);
            const double my_hp = foe_falls * (before * me.hp[turn - 1] + (1 - before) * me.hp[turn]);
            const double my_left = std::min(my_hp - win * plan.cost[turn], win * then.mine.max_hp);
            if (my_left > 0){
                own_after += STANDS * win + (1 - STANDS) * my_left / then.mine.max_hp;
            }
            const double lost = me_falls * (before * foe.stands[turn] + (1 - before) * foe.stands[turn - 1]);
            const double its_hp = me_falls * (before * foe.hp[turn] + (1 - before) * foe.hp[turn - 1]);
            foe_after += STANDS * lost + (1 - STANDS) * its_hp / now.foe.max_hp;
            lose += lost;
            left += its_hp;
            turns += (win + lost) * (double)turn;
        }
        const double both = foe.stands[(size_t)TURNS] * me.stands[(size_t)TURNS];
        own_after += both * STANDS + (1 - STANDS) * foe.stands[(size_t)TURNS] * me.hp[(size_t)TURNS] / then.mine.max_hp;
        foe_after += both * STANDS + (1 - STANDS) * me.stands[(size_t)TURNS] * foe.hp[(size_t)TURNS] / now.foe.max_hp;
        turns += both * TURNS;

        Value value;
        value.value = own_after - own_before + foe_before - foe_after - 0.004 * turns;
        value.lose = lose;
        value.foe_left = lose > 0 && now.foe.hp > 0 ? left / lose / now.foe.hp : 0;
        if (!any || value.value > best.value){
            best = value;
            any = true;
        }
    };
    for (size_t index = 0; index < then.attacks.size(); index++){
        const Move& move = then.mine.moves[index];
        if (then.attacks[index].damages && move.effect != Effect::EXPLODES){
            try_out(&move, &then.attacks[index]);
        }
    }
    if (!any){
        try_out(nullptr, nullptr);
    }
    return best;
}

//  With nothing but attacks: the best of them again and again.
Value plain_fight(Generation generation, const Moment& moment){
    Value best;
    bool any = false;
    for (size_t index = 0; index < moment.attacks.size(); index++){
        const Move& move = moment.mine.moves[index];
        if (moment.attacks[index].damages && move.effect != Effect::EXPLODES){
            const Value value = fight(generation, moment, moment, &move, &moment.attacks[index]);
            if (!any || value.value > best.value){
                best = value;
                any = true;
            }
        }
    }
    return any ? best : fight(generation, moment, moment, nullptr, nullptr);
}


//  Who goes on when the one that fights has fainted: what that brings, by the
//  HP the other one has left.
struct Follower{
    double fresh = 0;       //  The other one as it is now.
    double weakened = 0;    //  With a third of that.
};
double follow(const std::vector<Follower>& all, size_t without, double foe_left){
    double best = 0;
    bool any = false;
    for (size_t index = 0; index < all.size(); index++){
        if (index != without){
            const double part = std::clamp((foe_left - 1.0 / 3) / (2.0 / 3), 0.0, 1.0);
            const double value = all[index].fresh * part + all[index].weakened * (1 - part);
            best = any ? std::max(best, value) : value;
            any = true;
        }
    }
    return any ? best : -ALL_LOST;
}
Follower make_follower(Generation generation, const Fighter& mine, const Fighter& foe){
    Follower follower;
    follower.fresh = plain_fight(generation, make_moment(generation, mine, foe)).value;
    Fighter weak = foe;
    weak.hp = std::max(foe.hp / 3, 1);
    follower.weakened = plain_fight(generation, make_moment(generation, mine, weak)).value;
    return follower;
}


//  ------------------------------------------------------------------ in words

std::string percent(double chance){
    return std::to_string(std::clamp((int)(chance * 100 + 0.5), 1, 100)) + "%";
}

std::string damage_words(const Move& move, const Attack& attack, const Fighter& foe, bool to_catch){
    std::string text;
    const double at_once = attack.chance_of(foe.hp);
    if (attack.at_once){
        text = "knocks it out at once when it hits";
    }else{
        text = attack.least == attack.most
            ? std::to_string(attack.least)
            : std::to_string(attack.least) + " to " + std::to_string(attack.most);
        text += " of its " + std::to_string(foe.hp) + " HP";
        if (attack.effect >= 4){
            text += ", doubly super effective";
        }else if (attack.effect > 1){
            text += ", super effective";
        }else if (attack.effect < 1){
            text += ", not very effective";
        }
        if (attack.leaves_one){
            text += ", never knocks it out";
        }else if (attack.least >= foe.hp){
            text += ", knocks it out";
        }else if (at_once >= 0.01){
            text += ", may knock it out (" + percent(at_once) + ")";
        }else if (to_catch){
            //  (Not how many hits win: it is not to be beaten.)
            text += ", leaves about " + std::to_string(std::max(foe.hp - (attack.least + attack.most) / 2, 1));
        }else if (attack.average > 0){
            const int hits = (int)std::ceil(foe.hp / attack.average - 1e-9);
            text += ", " + std::to_string(std::max(hits, 2)) + " hits to win";
        }
    }
    if (attack.hit < 0.95){
        text += ", hits " + percent(attack.hit) + " of the time";
    }
    if (move.priority > 0){
        text += ", goes first";
    }else if (move.effect == Effect::CHARGES){
        text += ", takes two turns";
    }else if (move.effect == Effect::RECHARGES){
        text += ", then rests a turn";
    }else if (move.effect == Effect::EXPLODES){
        text += ", and its user faints";
    }
    return text;
}

std::string effect_words(const Move& move){
    const auto stats = [&]{
        std::string text = stat_word(move.stat);
        if (move.second_stat != Stat::NONE){
            text += std::string(" and ") + stat_word(move.second_stat);
        }
        if (move.stages >= 2 && move.stages < 6){
            text += " a lot";
        }
        return text;
    };
    switch (move.effect){
    case Effect::PUTS_TO_SLEEP: return "puts it to sleep";
    case Effect::PARALYZES:     return "paralyzes it";
    case Effect::POISONS:       return "poisons it";
    case Effect::BURNS:         return "burns it";
    case Effect::FREEZES:       return "freezes it";
    case Effect::CONFUSES:      return "confuses it";
    case Effect::LEECH_SEED:    return "takes HP from it every turn";
    case Effect::LOWERS_STATS:  return "lowers its " + stats();
    case Effect::RAISES_STATS:
        return
            move.number == REFLECT ? "halves the damage of physical hits" :
            move.number == LIGHT_SCREEN ? "halves the damage of special hits" :
            "raises the own " + stats();
    case Effect::HEALS_USER:
        return move.number == REST ? "heals everything and sleeps two turns" : "heals half of the own HP";
    default:
        return "does nothing that helps now";
    }
}

std::string status_words(Generation generation, const Moment& moment, const Move& move, double hit){
    if (const char* const why = no_use(generation, moment.mine, moment.foe, move)){
        return std::string("no use: ") + (move.effect == Effect::USELESS || move.effect == Effect::NONE
            ? "it does nothing that helps now" : why);
    }
    std::string text = effect_words(move);
    const bool on_itself = move.effect == Effect::RAISES_STATS || move.effect == Effect::HEALS_USER;
    if (!on_itself && hit < 0.95){
        text += ", hits " + percent(hit) + " of the time";
    }
    return text;
}

}   //  namespace



//  ------------------------------------------------------------------ the choice

Battler make_battler(Generation generation, int national_dex, int level){
    Battler battler;
    battler.species = national_dex;
    battler.level = level;
    const Species species = species_by_number(generation, national_dex);
    if (!species.name.empty()){
        battler.name = species.name;
        battler.first = species.first;
        battler.second = species.second;
    }
    const Fighter fighter = make_fighter(generation, battler);
    battler.max_hp = battler.hp = fighter.max_hp;
    battler.attack = fighter.stat[(size_t)Stat::ATTACK];
    battler.defense = fighter.stat[(size_t)Stat::DEFENSE];
    battler.speed = fighter.stat[(size_t)Stat::SPEED];
    battler.sp_attack = fighter.stat[(size_t)Stat::SP_ATTACK];
    battler.sp_defense = fighter.stat[(size_t)Stat::SP_DEFENSE];
    return battler;
}

void damage_range(
    Generation generation, const Battler& attacker, const Battler& defender, const Move& move,
    int& least, int& most
){
    const Attack attack = work_out(
        generation, make_fighter(generation, attacker), make_fighter(generation, defender), move
    );
    least = attack.least;
    most = attack.most;
}

double knock_out_chance(
    Generation generation, const Battler& attacker, const Battler& defender, const Move& move
){
    const Fighter target = make_fighter(generation, defender);
    const Attack attack = work_out(generation, make_fighter(generation, attacker), target, move);
    return attack.damages ? attack.chance_of(target.hp) : 0;
}


//  A wild Pokemon that is to be caught: how good its state is for a ball.
static double catch_state(int hp, int max_hp, Status status){
    const double by_hp = (3.0 * max_hp - 2.0 * hp) / (3.0 * max_hp);
    return by_hp * (
        status == Status::ASLEEP || status == Status::FROZEN ? 2.0 :
        status != Status::NONE ? 1.4 : 1.0
    );
}
static double catch_score(Generation generation, const Moment& moment, size_t index){
    const Move& move = moment.mine.moves[index];
    const Attack& attack = moment.attacks[index];
    const Fighter& foe = moment.foe;
    //  What takes HP from it without a hit of ours: confusion (also the one that
    //  its own Thrash ends in), poison, a burn. It needs some HP left for that.
    const bool hurts_itself =
        foe.confused || foe.status == Status::POISONED || foe.status == Status::BURNED ||
        std::any_of(foe.moves.begin(), foe.moves.end(), [](const Move& one){
            return one.number == 37 || one.number == 80 || one.number == 200;   //  Thrash, Petal Dance, Outrage
        });
    const int enough = hurts_itself ? foe.max_hp / 4 : 0;
    const double before = catch_state(std::max(foe.hp, enough), foe.max_hp, foe.status);
    double after = 0;
    double out = 0;
    if (attack.damages){
        for (const auto& [damage, chance] : attack.hits.list){
            int left = attack.halves && damage > 0 ? foe.hp - std::max(foe.hp / 2, 1) : foe.hp - damage;
            if (attack.leaves_one){
                left = std::max(left, 1);
            }
            if (left <= 0){
                out += chance;
            }else if (left < enough){
                const double soon = 0.5 * (enough - left) / enough;
                out += chance * soon;
                after += chance * (1 - soon) * catch_state(enough, foe.max_hp, foe.status);
            }else{
                after += chance * catch_state(left, foe.max_hp, foe.status);
            }
        }
    }else{
        after = before;
    }
    double score = after - before * (1 - out) - 3 * out;
    if (move.effect == Effect::EXPLODES){
        score -= 5;
    }
    if (no_use(generation, moment.mine, foe, move) == nullptr){
        double chance = attack.hit * (move.power > 0 ? move.effect_chance / 100.0 : 1.0);
        Status gives = Status::NONE;
        switch (move.effect){
        case Effect::PUTS_TO_SLEEP: gives = Status::ASLEEP;     break;
        case Effect::PARALYZES:     gives = Status::PARALYZED;  break;
        case Effect::FREEZES:       gives = Status::FROZEN;     break;
        case Effect::LEECH_SEED:
            score -= 0.3;       //  They go on taking HP.
            chance = 0;
            break;
        case Effect::POISONS:
        case Effect::BURNS:
            score -= chance * (foe.hp > foe.max_hp / 2 ? 0.0 : 0.5);
            chance *= 0.3;
            gives = Status::POISONED;
            break;
        default:
            chance = 0;
            break;
        }
        if (gives != Status::NONE){
            score += chance * (catch_state(foe.hp, foe.max_hp, gives) - before);
        }
    }
    return score;
}


std::vector<Choice> choices(const Situation& situation){
    const Generation generation = situation.generation;
    const Fighter mine = make_fighter(generation, situation.mine);
    const Fighter foe = make_fighter(generation, situation.foe);
    const bool fainted = mine.hp <= 0;
    std::vector<Choice> all;

    std::vector<std::pair<size_t, Fighter>> bench;
    for (size_t index = 0; index < situation.bench.size(); index++){
        Fighter member = make_fighter(generation, situation.bench[index]);
        if (member.hp > 0){
            bench.emplace_back(index, std::move(member));
        }
    }

    //  Who can come in for whom: the bench, and before it the one that fights
    //  (for a member that came in for it).
    std::vector<Follower> followers;
    if (!fainted){
        followers.push_back(make_follower(generation, mine, foe));
    }
    const size_t first_of_bench = followers.size();
    for (const auto& member : bench){
        followers.push_back(make_follower(generation, member.second, foe));
    }

    double danger = 0;      //  That the one that fights faints in this turn.
    double finish = 0;      //  That it knocks out the other one.
    if (!fainted){
        const Moment now = make_moment(generation, mine, foe);
        bool usable = false;
        for (size_t index = 0; index < mine.moves.size(); index++){
            const Move& move = mine.moves[index];
            const Attack& attack = now.attacks[index];
            Choice choice;
            choice.kind = Choice::Kind::MOVE;
            choice.index = (int)index;
            if (!can_be_used(move)){
                choice.score = -1000;
                choice.why = move.name + (move.pp == 0 ? ": no PP left" : ": cannot be used now");
                all.push_back(std::move(choice));
                continue;
            }
            usable = true;
            finish = std::max(finish, attack.damages ? attack.chance_of(foe.hp) : 0.0);
            choice.least_damage = attack.least;
            choice.most_damage = attack.most;

            Value value;
            if (attack.damages && move.effect == Effect::EXPLODES){
                const double out = attack.chance_of(foe.hp);
                double left = 0;
                for (const auto& [damage, chance] : attack.hits.list){
                    left += chance * std::max(foe.hp - damage, 0);
                }
                value.lose = 1;
                value.foe_left = left / foe.hp;
                value.value = worth(foe.share()) - (1 - out) * STANDS - (1 - STANDS) * left / foe.max_hp
                    - worth(mine.share()) - 0.15;
            }else{
                const Move* const opening = attack.damages ? &move : nullptr;
                const Attack* const opening_attack = attack.damages ? &attack : nullptr;
                value = fight(generation, now, now, opening, opening_attack);
                const bool helps = (attack.damages || move.power <= 0) && attack.hit > 0 &&
                    no_use(generation, mine, foe, move) == nullptr;
                if (helps){
                    const bool on_itself =
                        move.effect == Effect::RAISES_STATS || move.effect == Effect::HEALS_USER;
                    double chance = attack.damages
                        ? attack.hit * move.effect_chance / 100.0
                        : on_itself ? 1 : attack.hit;
                    if (attack.damages && mine.has("serenegrace")){
                        chance = std::min(2 * chance, 1.0);
                    }
                    const bool before =
                        move.priority > 0 || (move.priority == 0 && now.first >= 0.5);
                    Fighter mine_then = mine;
                    Fighter foe_then = foe;
                    take_effect(generation, mine_then, foe_then, move, before);
                    const Moment then = make_moment(generation, std::move(mine_then), std::move(foe_then));
                    Value with = fight(generation, now, then, opening, opening_attack);
                    if (move.effect == Effect::HEALS_USER){
                        //  A turn that ends nothing: it has to be worth it. And
                        //  one that comes too late does not help.
                        with.value -= 0.08;
                        if (!before){
                            const double late = now.answer.chance_of(mine.hp);
                            with.value = (1 - late) * with.value - late * (worth(mine.share()));
                            with.lose = (1 - late) * with.lose + late;
                        }
                    }
                    value.foe_left = value.lose + with.lose > 0
                        ? ((1 - chance) * value.lose * value.foe_left + chance * with.lose * with.foe_left)
                            / std::max((1 - chance) * value.lose + chance * with.lose, 1e-9)
                        : 1;
                    value.value = (1 - chance) * value.value + chance * with.value;
                    value.lose = (1 - chance) * value.lose + chance * with.lose;
                }else if (!attack.damages){
                    value.value -= 0.05;
                }
            }
            double score = value.value + value.lose * follow(followers, 0, value.foe_left);
            if (move.pp > 0){
                //  Of two that do as well, the one there is more of.
                score -= 0.01 / move.pp;
            }
            if (situation.to_catch){
                score = catch_score(generation, now, index) + 0.01 * score;
            }
            choice.score = 100 * score;
            choice.why = move.name + ": " + (attack.damages
                ? damage_words(move, attack, foe, situation.to_catch)
                : move.power > 0 && attack.effect == 0
                    ? std::string("no effect on it")
                    : move.power > 0 || move.effect == Effect::ONE_HIT_KO
                        ? std::string("fails now")
                        : status_words(generation, now, move, attack.hit));
            if (move.pp > 0 && move.pp <= 3){
                choice.why += ", " + std::to_string(move.pp) + " PP left";
            }
            all.push_back(std::move(choice));
        }
        if (!usable){
            Move struggle = move_by_number(generation, STRUGGLE);
            struggle.pp = -1;
            const Attack attack = work_out(generation, mine, foe, struggle);
            Choice choice;
            choice.kind = Choice::Kind::STRUGGLE;
            choice.least_damage = attack.least;
            choice.most_damage = attack.most;
            Moment moment = now;
            moment.mine.moves = {struggle};
            moment.attacks = {attack};
            const Value value = plain_fight(generation, moment);
            choice.score = 100 * (value.value + value.lose * follow(followers, 0, value.foe_left));
            choice.why = mine.moves.empty()
                ? std::string("no move is known")
                : "Struggle (no move has PP left): " + damage_words(struggle, attack, foe, situation.to_catch) + ", and it hurts its user";
            all.push_back(std::move(choice));
        }
        danger = now.answer.chance_of(mine.hp);
        finish *= now.first + (1 - now.first) * (1 - danger);
    }

    if (situation.may_switch || fainted){
        for (size_t place = 0; place < bench.size(); place++){
            const Fighter& member = bench[place].second;
            const Moment moment = make_moment(generation, member, foe);
            const Value value = fainted
                ? plain_fight(generation, moment)
                : fight(generation, moment, moment, nullptr, nullptr);
            Choice choice;
            choice.kind = Choice::Kind::SWITCH;
            choice.index = (int)bench[place].first;
            double score = value.value + value.lose * follow(followers, first_of_bench + place, value.foe_left);
            if (!fainted){
                score -= SWITCH_COST + FINISH_FIRST * finish;
            }
            if (situation.to_catch && !fainted){
                //  Only when the one that fights may not stand much longer.
                score = (danger > 0.3 ? 0.3 : -0.5) + 0.01 * score;
            }
            choice.score = 100 * score;

            size_t strongest = moment.attacks.size();
            double most = 0;
            for (size_t index = 0; index < moment.attacks.size(); index++){
                const double average = moment.attacks[index].damages
                    ? std::min(moment.attacks[index].average, (double)foe.hp) * moment.attacks[index].hit : 0;
                if (average > most){
                    most = average;
                    strongest = index;
                }
            }
            choice.why = std::string(fainted ? "send in " : "switch to ") + member.name + " (level " +
                std::to_string(member.level) + ", " + std::to_string(member.hp) + " of " +
                std::to_string(member.max_hp) + " HP" + (
                    member.status == Status::NONE ? "" :
                    member.status == Status::ASLEEP ? ", asleep" :
                    member.status == Status::POISONED ? ", poisoned" :
                    member.status == Status::BURNED ? ", burned" :
                    member.status == Status::FROZEN ? ", frozen" :
                    ", paralyzed"
                ) + ")";
            if (moment.answer.damages){
                choice.why += ", a hit takes " + (moment.answer.least < moment.answer.most
                    ? std::to_string(moment.answer.least) + " to " : std::string()) +
                    std::to_string(moment.answer.most);
            }
            if (strongest < moment.attacks.size()){
                choice.least_damage = moment.attacks[strongest].least;
                choice.most_damage = moment.attacks[strongest].most;
                choice.why += ", then " + member.moves[strongest].name + ": " +
                    damage_words(member.moves[strongest], moment.attacks[strongest], foe, situation.to_catch);
            }
            all.push_back(std::move(choice));
        }
    }
    if (all.empty()){
        Choice choice;
        choice.kind = Choice::Kind::STRUGGLE;
        choice.score = -1000;
        choice.why = "nobody is left to fight";
        all.push_back(std::move(choice));
    }
    std::stable_sort(all.begin(), all.end(), [](const Choice& a, const Choice& b){
        return a.score > b.score;
    });
    return all;
}


bool time_for_a_ball(const std::vector<Choice>& choices){
    return choices.empty() || choices.front().score < 5;
}

std::string in_words(const Situation& situation, const std::vector<Choice>& choices){
    static const char* const LEADS[] = {"Best: ", "Or: ", "Or: "};
    std::string text;
    size_t line = 0;
    for (const Choice& choice : choices){
        if (line == std::size(LEADS)){
            break;
        }
        if (line > 0 && choice.score <= -1000){
            break;
        }
        text += std::string(line > 0 ? "\n" : "") + LEADS[line] + choice.why + ".";
        line++;
    }
    const Fighter mine = make_fighter(situation.generation, situation.mine);
    const Fighter foe = make_fighter(situation.generation, situation.foe);
    if (situation.to_catch){
        const std::string ball = time_for_a_ball(choices)
            ? "It is as weak as it can safely be made: throw a ball now."
            : "Then throw a ball.";
        text += "\n" + ball;
    }
    if (mine.hp > 0){
        const Attack answer = usual_answer(situation.generation, foe, mine);
        const double danger = answer.damages ? answer.chance_of(mine.hp) *
            acts(situation.generation, foe, 1) : 0;
        if (danger >= 0.1){
            text += "\nCareful: " + (foe.name.empty() ? std::string("the one in front") : foe.name) +
                " does up to " + std::to_string(answer.most) + " damage and may knock out " +
                (mine.name.empty() ? std::string("who fights") : mine.name) + " (" +
                std::to_string(mine.hp) + " HP) this turn.";
        }
    }
    return text;
}


}
}
}
}
