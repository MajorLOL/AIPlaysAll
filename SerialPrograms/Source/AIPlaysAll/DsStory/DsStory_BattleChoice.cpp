/*  AIPlaysAll Auto Story of the DS games: what to do in a battle
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <stddef.h>
#include <stdint.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include <string>
#include <utility>
#include <vector>
#include "DsStory_BattleChoice.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace DsStory{


//
//  The rules of the game. All divisions round down at each step, as in the
//  game: the order of the steps matters.
//

namespace{

//  Bits of Battler::status.
constexpr uint32_t STATUS_SLEEP         = 7;
constexpr uint32_t STATUS_POISON        = 1 << 3;
constexpr uint32_t STATUS_BURN          = 1 << 4;
constexpr uint32_t STATUS_FREEZE        = 1 << 5;
constexpr uint32_t STATUS_PARALYSIS     = 1 << 6;
constexpr uint32_t STATUS_BAD_POISON    = 1 << 7;

//  Bits of Battler::conditions and Battler::effects that have no name of their own.
constexpr uint32_t CONDITION_FORESIGHT  = 1 << 29;
constexpr uint32_t EFFECT_LOCK_ON       = 3 << 3;
constexpr uint32_t EFFECT_IN_THE_AIR    = 1 << 6;
constexpr uint32_t EFFECT_UNDERGROUND   = 1 << 7;
constexpr uint32_t EFFECT_MINIMIZED     = 1 << 8;
constexpr uint32_t EFFECT_CHARGED       = 1 << 9;
constexpr uint32_t EFFECT_MUD_SPORT     = 1 << 16;
constexpr uint32_t EFFECT_WATER_SPORT   = 1 << 17;
constexpr uint32_t EFFECT_UNDER_WATER   = 1 << 18;
constexpr uint32_t EFFECT_MIRACLE_EYE   = 1 << 22;

int part(int value, int numerator, int denominator){
    return value * numerator / denominator;
}
int staged(int value, int stage){
    stage = std::clamp(stage, -6, 6);
    return stage >= 0 ? part(value, 2 + stage, 2) : part(value, 2, 2 - stage);
}

bool has_weather(const BattleState& state, Weather weather){
    if (state.weather != weather){
        return false;
    }
    for (const Battler& battler : state.battlers){
        const uint8_t ability = ability_of(battler);
        if (battler.hp > 0 && (ability == Ability::CLOUD_NINE || ability == Ability::AIR_LOCK)){
            return false;
        }
    }
    return true;
}

int alive_on_side(const BattleState& state, uint8_t side){
    int count = 0;
    for (const Battler& battler : state.battlers){
        count += (battler.id & 1) == side && battler.hp > 0 ? 1 : 0;
    }
    return count;
}

const BattleSide& side_of(const BattleState& state, const Battler& battler){
    return state.sides[battler.id & 1];
}

//  The Pokemon in the party behind a battler. Null: the memory doesn't fit.
const Pokemon* pokemon_of(const BattleState& state, const Battler& battler){
    const std::vector<Pokemon>& party = state.parties[battler.id & 3];
    if (battler.party_slot >= party.size() || party[battler.party_slot].species != battler.species){
        return nullptr;
    }
    return &party[battler.party_slot];
}

bool is_type(const Battler& battler, uint8_t type){
    return battler.types[0] == type || battler.types[1] == type;
}
bool on_the_ground(const BattleState& state, const Battler& battler, bool ignore_ability){
    if (state.gravity || battler.ingrained || hold_of(battler) == Hold::IRON_BALL){
        return true;
    }
    return !battler.magnet_rise && (ignore_ability || ability_of(battler) != Ability::LEVITATE);
}

//  The type that a berry softens.
uint8_t softened_type(uint8_t hold){
    static constexpr uint8_t TYPES_OF_BERRIES[] = {
        TYPE_FIRE, TYPE_WATER, TYPE_ELECTRIC, TYPE_GRASS, TYPE_ICE, TYPE_FIGHTING, TYPE_POISON, TYPE_GROUND,
        TYPE_FLYING, TYPE_PSYCHIC, TYPE_BUG, TYPE_ROCK, TYPE_GHOST, TYPE_DRAGON, TYPE_DARK, TYPE_STEEL, TYPE_NORMAL,
    };
    if (hold < Hold::RESIST_FIRST || hold > Hold::RESIST_NORMAL){
        return TYPES;
    }
    return TYPES_OF_BERRIES[hold - Hold::RESIST_FIRST];
}

//  Both types of the target after each other. Gives the effect in percent.
int apply_types(int& damage, const BattleState& state, const Battler& target, uint8_t type, bool ignore_ability, bool scrappy){
    int effect = 100;
    const bool grounded = on_the_ground(state, target, ignore_ability);
    if (type == TYPE_GROUND && !grounded){
        damage = 0;
        return 0;
    }
    for (int c = 0; c < 2; c++){
        const uint8_t against = target.types[(size_t)c];
        if (c == 1 && against == target.types[0]){
            break;
        }
        int tenths = type_chart(type, against);
        if (tenths == 0){
            const bool lifted =
                (type == TYPE_GROUND && against == TYPE_FLYING && (state.gravity || target.ingrained || hold_of(target) == Hold::IRON_BALL)) ||
                (against == TYPE_GHOST && (scrappy || (target.conditions & CONDITION_FORESIGHT) != 0)) ||
                (against == TYPE_DARK && (target.effects & EFFECT_MIRACLE_EYE) != 0);
            if (lifted){
                tenths = 10;
            }
        }
        if (tenths != 10){
            effect = effect * tenths / 10;
            if (damage != 0){
                damage = std::max(damage * tenths / 10, tenths == 0 ? 0 : 1);
            }
        }
    }
    if (effect == 0){
        damage = 0;
    }
    return effect;
}

//  Abilities that swallow a move whole.
bool is_swallowed(const Battler& user, const Battler& target, uint16_t move, uint8_t type){
    if (ability_of(user) == Ability::MOLD_BREAKER){
        return false;
    }
    switch (ability_of(target)){
    case Ability::VOLT_ABSORB:
    case Ability::MOTOR_DRIVE:
        return type == TYPE_ELECTRIC;
    case Ability::WATER_ABSORB:
    case Ability::DRY_SKIN:
        return type == TYPE_WATER;
    case Ability::FLASH_FIRE:
        return type == TYPE_FIRE && (target.status & STATUS_FREEZE) == 0;
    case Ability::SOUNDPROOF:
        return is_sound(move);
    default:
        return false;
    }
}

//  Damage that doesn't come from the formula. -1: it does.
int fixed_damage(const Battler& user, const Battler& target, const MoveFacts& facts, int roll){
    switch ((MoveEffect)facts.effect){
    case MoveEffect::FIXED_20:
        return 20;
    case MoveEffect::FIXED_40:
        return 40;
    case MoveEffect::FIXED_LEVEL:
        return user.level;
    case MoveEffect::PSYWAVE:
        //  Half the level to one and a half of it.
        return std::max(user.level * (15 - std::clamp(roll, 0, 15) * 10 / 15) / 10, 1);
    case MoveEffect::HALVE_HP:
        return std::max(target.hp / 2, 1);
    case MoveEffect::ENDEAVOR:
        return std::max(target.hp - user.hp, 0);
    case MoveEffect::ONE_HIT_KO:
        return target.hp;
    default:
        return -1;
    }
}

}


uint8_t ability_of(const Battler& battler){
    return battler.ability_suppressed ? (uint8_t)0 : battler.ability;
}
uint8_t hold_of(const Battler& battler){
    if (battler.embargoed || ability_of(battler) == Ability::KLUTZ){
        return Hold::NONE;
    }
    return item_facts(battler.item).hold;
}

Battler battler_of(const Pokemon& pokemon, uint8_t id, uint8_t party_slot){
    Battler battler;
    battler.id = id;
    battler.party_slot = party_slot;
    battler.species = pokemon.species;
    battler.form = pokemon.form;
    battler.gender = pokemon.gender;
    battler.level = pokemon.level;
    battler.hp = pokemon.hp;
    battler.max_hp = pokemon.max_hp;
    battler.status = pokemon.status;
    battler.stats = pokemon.stats;
    battler.types = base_types(pokemon.species, pokemon.form);
    battler.ability = pokemon.ability;
    battler.item = pokemon.item;
    for (size_t c = 0; c < battler.moves.size(); c++){
        battler.moves[c].id = pokemon.moves[c].id;
        battler.moves[c].pp = pokemon.moves[c].pp;
        battler.moves[c].pp_ups = pokemon.moves[c].pp_ups;
        battler.moves[c].usable = pokemon.moves[c].id != 0 && pokemon.moves[c].pp != 0;
    }
    return battler;
}


uint8_t move_type_now(const BattleState& state, const Battler& user, uint16_t move){
    const MoveFacts& facts = move_facts(move);
    if (ability_of(user) == Ability::NORMALIZE){
        return TYPE_NORMAL;
    }
    if (facts.is(MoveEffect::WEATHER_BALL)){
        if (has_weather(state, Weather::RAIN)){
            return TYPE_WATER;
        }
        if (has_weather(state, Weather::SUN)){
            return TYPE_FIRE;
        }
        if (has_weather(state, Weather::HAIL)){
            return TYPE_ICE;
        }
        if (has_weather(state, Weather::SANDSTORM)){
            return TYPE_ROCK;
        }
    }
    if (facts.is(MoveEffect::JUDGMENT)){
        const uint8_t type = strengthened_type(hold_of(user));
        return type == TYPES ? facts.type : type;
    }
    if (facts.is(MoveEffect::HIDDEN_POWER)){
        if (const Pokemon* pokemon = pokemon_of(state, user)){
            int bits = 0;
            for (size_t c = 0; c < 6; c++){
                bits |= (pokemon->ivs[c] & 1) << c;
            }
            const int type = bits * 15 / 63 + 1;
            return (uint8_t)(type >= TYPE_MYSTERY ? type + 1 : type);
        }
    }
    return facts.type;
}

int move_power_now(const BattleState& state, const Battler& user, const Battler& target, uint16_t move, bool target_moved){
    const MoveFacts& facts = move_facts(move);
    if (facts.category == MoveClass::STATUS){
        return 0;
    }
    const int power = facts.power;
    const Pokemon* pokemon = pokemon_of(state, user);
    const int user_max = std::max(user.max_hp, 1);
    const int target_max = std::max(target.max_hp, 1);
    switch ((MoveEffect)facts.effect){
    case MoveEffect::WEIGHT:{
        const int weight = species_facts(target.species).weight;
        return weight <= 100 ? 20 : weight <= 250 ? 40 : weight <= 500 ? 60 : weight <= 1000 ? 80 : weight <= 2000 ? 100 : 120;
    }
    case MoveEffect::FLAIL:{
        const int left = std::max(user.hp * 64 / user_max, 1);
        return left <= 1 ? 200 : left <= 5 ? 150 : left <= 12 ? 100 : left <= 21 ? 80 : left <= 42 ? 40 : 20;
    }
    case MoveEffect::ERUPTION:
        return std::max(power * user.hp / user_max, 1);
    case MoveEffect::GYRO_BALL:
        return std::min(1 + 25 * battle_speed(state, target) / std::max(battle_speed(state, user), 1), 150);
    case MoveEffect::TRUMP_CARD:
        for (const BattleMove& own : user.moves){
            if (own.id == move){
                //  The use itself takes one away first.
                return own.pp <= 1 ? 200 : own.pp == 2 ? 80 : own.pp == 3 ? 60 : own.pp == 4 ? 50 : 40;
            }
        }
        return 40;
    case MoveEffect::WRING_OUT:
        return 1 + 120 * target.hp / target_max;
    case MoveEffect::PUNISHMENT:{
        int raised = 0;
        for (const int8_t stage : target.stages){
            raised += std::max<int>(stage, 0);
        }
        return std::min(60 + 20 * raised, 200);
    }
    case MoveEffect::RETURN:
        return std::max((pokemon == nullptr ? 150 : pokemon->friendship) * 10 / 25, 1);
    case MoveEffect::FRUSTRATION:
        return std::max((pokemon == nullptr ? 100 : 255 - pokemon->friendship) * 10 / 25, 1);
    case MoveEffect::HIDDEN_POWER:{
        if (pokemon == nullptr){
            return 50;
        }
        int bits = 0;
        for (size_t c = 0; c < 6; c++){
            bits |= ((pokemon->ivs[c] >> 1) & 1) << c;
        }
        return bits * 40 / 63 + 30;
    }
    case MoveEffect::MAGNITUDE:
        return 71;      //  on average
    case MoveEffect::PRESENT:
        return 50;
    case MoveEffect::WEATHER_BALL:
        return state.weather == Weather::NONE || state.weather == Weather::FOG ? power : power * 2;
    case MoveEffect::FACADE:
        return (user.status & (STATUS_POISON | STATUS_BURN | STATUS_PARALYSIS | STATUS_BAD_POISON)) != 0 ? power * 2 : power;
    case MoveEffect::SMELLING_SALT:
        return (target.status & STATUS_PARALYSIS) != 0 ? power * 2 : power;
    case MoveEffect::WAKE_UP_SLAP:
        return (target.status & STATUS_SLEEP) != 0 ? power * 2 : power;
    case MoveEffect::BRINE:
        return target.hp <= target_max / 2 ? power * 2 : power;
    case MoveEffect::PAYBACK:
        return target_moved ? power * 2 : power;
    case MoveEffect::STOMP:
        return (target.effects & EFFECT_MINIMIZED) != 0 ? power * 2 : power;
    case MoveEffect::EARTHQUAKE:
        return (target.effects & EFFECT_UNDERGROUND) != 0 ? power * 2 : power;
    case MoveEffect::GUST:
    case MoveEffect::TWISTER:
        return (target.effects & EFFECT_IN_THE_AIR) != 0 ? power * 2 : power;
    case MoveEffect::SURF:
    case MoveEffect::WHIRLPOOL:
        return (target.effects & EFFECT_UNDER_WATER) != 0 ? power * 2 : power;
    case MoveEffect::DREAM_EATER:
        return (target.status & STATUS_SLEEP) != 0 ? power : 0;
    case MoveEffect::SNORE:
        return (user.status & STATUS_SLEEP) != 0 ? power : 0;
    //  These wait for something that the enemy decides, or need more to know
    //  than the memory tells.
    case MoveEffect::COUNTER:
    case MoveEffect::MIRROR_COAT:
    case MoveEffect::METAL_BURST:
    case MoveEffect::BIDE:
    case MoveEffect::FOCUS_PUNCH:
    case MoveEffect::FUTURE_SIGHT:
    case MoveEffect::SPIT_UP:
    case MoveEffect::NATURAL_GIFT:
    case MoveEffect::FLING:
    case MoveEffect::BEAT_UP:
    case MoveEffect::LAST_RESORT:
        return 0;
    default:
        return power;
    }
}


StrikeResult strike(const BattleState& state, const Strike& hit){
    StrikeResult result;
    if (hit.user == nullptr || hit.target == nullptr){
        return result;
    }
    const Battler& user = *hit.user;
    const Battler& target = *hit.target;
    const MoveFacts& facts = move_facts(hit.move);
    if (facts.category == MoveClass::STATUS){
        return result;
    }

    const uint8_t ability = ability_of(user);
    const bool mold_breaker = ability == Ability::MOLD_BREAKER;
    const uint8_t guard = mold_breaker ? (uint8_t)0 : ability_of(target);
    const uint8_t hold = hold_of(user);
    const int hold_power = item_facts(user.item).hold_power;
    const uint8_t target_hold = hold_of(target);
    const bool scrappy = ability == Ability::SCRAPPY;
    const uint8_t type = hit.move == Move::STRUGGLE ? (uint8_t)TYPE_MYSTERY : move_type_now(state, user, hit.move);

    if (hit.move != Move::STRUGGLE && is_swallowed(user, target, hit.move, type)){
        result.effect = 0;
        return result;
    }
    const int fixed = fixed_damage(user, target, facts, hit.roll);
    if (fixed >= 0){
        int probe = 1;
        result.effect = apply_types(probe, state, target, type, mold_breaker, scrappy) == 0 ? 0 : 100;
        const bool sturdy = facts.is(MoveEffect::ONE_HIT_KO) && (guard == Ability::STURDY || target.level > user.level);
        result.damage = result.effect == 0 || sturdy ? 0 : fixed;
        if (sturdy){
            result.effect = 0;
        }
        return result;
    }

    int power = hit.power != 0 ? hit.power : move_power_now(state, user, target, hit.move, hit.target_moved);
    if (power == 0){
        return result;
    }
    if (facts.is(MoveEffect::REVENGE) && hit.target_struck){
        power *= 2;
    }
    const bool physical = facts.category == MoveClass::PHYSICAL;

    //  The stats, with everything that belongs to one of them.
    int attack = user.stats[0];
    int defense = target.stats[1];
    int sp_attack = user.stats[3];
    int sp_defense = target.stats[4];
    if (type == TYPE_ELECTRIC && (user.effects & EFFECT_CHARGED) != 0){
        power *= 2;
    }
    if (ability == Ability::TECHNICIAN && power <= 60 && hit.move != Move::STRUGGLE){
        power = part(power, 15, 10);
    }
    if (ability == Ability::HUGE_POWER || ability == Ability::PURE_POWER){
        attack *= 2;
    }
    if (ability == Ability::SLOW_START){
        attack /= 2;
    }
    if (hold != Hold::NONE && strengthened_type(hold) == type && type != TYPE_MYSTERY){
        power = part(power, 100 + hold_power, 100);
    }
    switch (hold){
    case Hold::CHOICE_BAND:
        attack = part(attack, 150, 100);
        break;
    case Hold::CHOICE_SPECS:
        sp_attack = part(sp_attack, 150, 100);
        break;
    case Hold::SOUL_DEW:
        if (user.species == 380 || user.species == 381){
            sp_attack = part(sp_attack, 150, 100);
        }
        break;
    case Hold::DEEP_SEA_TOOTH:
        if (user.species == 366){
            sp_attack *= 2;
        }
        break;
    case Hold::LIGHT_BALL:
        if (user.species == 25){
            power *= 2;
        }
        break;
    case Hold::THICK_CLUB:
        if (user.species == 104 || user.species == 105){
            attack *= 2;
        }
        break;
    case Hold::ADAMANT_ORB:
        if (user.species == 483 && (type == TYPE_DRAGON || type == TYPE_STEEL)){
            power = part(power, 100 + hold_power, 100);
        }
        break;
    case Hold::LUSTROUS_ORB:
        if (user.species == 484 && (type == TYPE_DRAGON || type == TYPE_WATER)){
            power = part(power, 100 + hold_power, 100);
        }
        break;
    case Hold::GRISEOUS_ORB:
        if (user.species == 487 && (type == TYPE_DRAGON || type == TYPE_GHOST)){
            power = part(power, 100 + hold_power, 100);
        }
        break;
    case Hold::MUSCLE_BAND:
        power = physical ? part(power, 100 + hold_power, 100) : power;
        break;
    case Hold::WISE_GLASSES:
        power = physical ? power : part(power, 100 + hold_power, 100);
        break;
    default:
        break;
    }
    if (target_hold == Hold::SOUL_DEW && (target.species == 380 || target.species == 381)){
        sp_defense = part(sp_defense, 150, 100);
    }
    if (target_hold == Hold::DEEP_SEA_SCALE && target.species == 366){
        sp_defense *= 2;
    }
    if (target_hold == Hold::METAL_POWDER && target.species == 132){
        defense *= 2;
    }
    if (guard == Ability::THICK_FAT && (type == TYPE_FIRE || type == TYPE_ICE)){
        power /= 2;
    }
    if (ability == Ability::HUSTLE){
        attack = part(attack, 150, 100);
    }
    if (ability == Ability::GUTS && user.status != 0){
        attack = part(attack, 150, 100);
    }
    if (guard == Ability::MARVEL_SCALE && target.status != 0){
        defense = part(defense, 150, 100);
    }
    for (const Battler& battler : state.battlers){
        if (battler.hp <= 0){
            continue;
        }
        if ((type == TYPE_ELECTRIC && (battler.effects & EFFECT_MUD_SPORT) != 0) || (type == TYPE_FIRE && (battler.effects & EFFECT_WATER_SPORT) != 0)){
            power /= 2;
        }
        //  Plus and Minus need each other on the same side.
        const uint8_t other = ability_of(battler);
        if (battler.id != user.id && (battler.id & 1) == (user.id & 1) && (
            (ability == Ability::PLUS && other == Ability::MINUS) || (ability == Ability::MINUS && other == Ability::PLUS)
        )){
            sp_attack = part(sp_attack, 150, 100);
        }
    }
    const bool in_need = user.hp * 3 <= user.max_hp;
    if (in_need && (
        (ability == Ability::OVERGROW && type == TYPE_GRASS) || (ability == Ability::BLAZE && type == TYPE_FIRE) ||
        (ability == Ability::TORRENT && type == TYPE_WATER) || (ability == Ability::SWARM && type == TYPE_BUG)
    )){
        power = part(power, 150, 100);
    }
    if (type == TYPE_FIRE && guard == Ability::HEATPROOF){
        power /= 2;
    }
    if (type == TYPE_FIRE && guard == Ability::DRY_SKIN){
        power = part(power, 125, 100);
    }

    int attack_stage = user.stages[physical ? 0 : 3];
    int defense_stage = target.stages[physical ? 1 : 4];
    if (ability == Ability::SIMPLE){
        attack_stage = std::clamp(attack_stage * 2, -6, 6);
    }
    if (guard == Ability::SIMPLE){
        defense_stage = std::clamp(defense_stage * 2, -6, 6);
    }
    if (guard == Ability::UNAWARE){
        attack_stage = 0;
    }
    if (ability == Ability::UNAWARE){
        defense_stage = 0;
    }
    if (ability == Ability::RIVALRY && user.gender < 2 && target.gender < 2){
        power = user.gender == target.gender ? part(power, 125, 100) : part(power, 75, 100);
    }
    if (ability == Ability::IRON_FIST && is_punch(hit.move)){
        power = part(power, 12, 10);
    }
    if (has_weather(state, Weather::SUN)){
        if (ability == Ability::SOLAR_POWER){
            sp_attack = part(sp_attack, 15, 10);
        }
        if (ability == Ability::FLOWER_GIFT){
            attack = part(attack, 15, 10);
        }
        if (guard == Ability::FLOWER_GIFT){
            sp_defense = part(sp_defense, 15, 10);
        }
    }
    if (has_weather(state, Weather::SANDSTORM) && is_type(target, TYPE_ROCK)){
        sp_defense = part(sp_defense, 15, 10);
    }
    if (facts.is(MoveEffect::EXPLOSION)){
        defense /= 2;
    }

    //  A critical hit doesn't care about what is bad for it.
    if (hit.critical){
        attack_stage = std::max(attack_stage, 0);
        defense_stage = std::min(defense_stage, 0);
    }
    int damage = staged(physical ? attack : sp_attack, attack_stage);
    damage *= power;
    damage *= user.level * 2 / 5 + 2;
    damage /= std::max(staged(physical ? defense : sp_defense, defense_stage), 1);
    damage /= 50;
    if (physical && (user.status & STATUS_BURN) != 0 && ability != Ability::GUTS){
        damage /= 2;
    }
    const BattleSide& side = side_of(state, target);
    if (!hit.critical && !facts.is(MoveEffect::BRICK_BREAK) && (physical ? side.reflect : side.light_screen)){
        damage = state.doubles && alive_on_side(state, target.id & 1) == 2 ? damage * 2 / 3 : damage / 2;
    }
    if (state.doubles){
        const int foes = alive_on_side(state, (user.id & 1) ^ 1);
        const int others = foes + alive_on_side(state, user.id & 1) - 1;
        if ((facts.range == MoveRange::BOTH_FOES && foes >= 2) || (facts.range == MoveRange::ALL_OTHERS && others >= 2)){
            damage = part(damage, 3, 4);
        }
    }
    if (has_weather(state, Weather::RAIN)){
        damage = type == TYPE_FIRE ? damage / 2 : type == TYPE_WATER ? part(damage, 15, 10) : damage;
    }
    if (facts.is(MoveEffect::SOLAR_BEAM) && state.weather != Weather::NONE && !has_weather(state, Weather::SUN)){
        damage /= 2;
    }
    if (has_weather(state, Weather::SUN)){
        damage = type == TYPE_FIRE ? part(damage, 15, 10) : type == TYPE_WATER ? damage / 2 : damage;
    }
    if (hit.flash_fire && type == TYPE_FIRE){
        damage = part(damage, 15, 10);
    }
    damage += 2;

    //  What comes after the formula.
    if (hit.critical){
        damage *= ability == Ability::SNIPER ? 3 : 2;
    }
    if (hold == Hold::LIFE_ORB){
        damage = part(damage, 100 + hold_power, 100);
    }
    if (hold == Hold::METRONOME){
        damage = part(damage, 10 + std::clamp(hit.metronome, 0, 10), 10);
    }
    damage = std::max(part(damage, 100 - std::clamp(hit.roll, 0, 15), 100), 1);
    if (hit.move == Move::STRUGGLE){
        result.damage = damage;
        return result;
    }
    if (is_type(user, type)){
        damage = ability == Ability::ADAPTABILITY ? damage * 2 : part(damage, 15, 10);
    }
    result.effect = apply_types(damage, state, target, type, mold_breaker, scrappy);
    if (guard == Ability::WONDER_GUARD && result.effect <= 100 && !facts.is(MoveEffect::FIRE_FANG)){
        result.effect = 0;
        damage = 0;
    }
    if (result.effect > 100){
        if (guard == Ability::FILTER || guard == Ability::SOLID_ROCK){
            damage = part(damage, 3, 4);
        }
        if (hold == Hold::EXPERT_BELT){
            damage = part(damage, 100 + hold_power, 100);
        }
    }else if (result.effect != 0 && result.effect < 100 && ability == Ability::TINTED_LENS){
        damage *= 2;
    }
    if (result.effect != 0 && softened_type(target_hold) == type && (result.effect > 100 || type == TYPE_NORMAL)){
        damage = std::max(damage / 2, 1);
    }
    result.damage = damage;
    return result;
}


int hit_chance(const BattleState& state, const Battler& user, const Battler& target, uint16_t move, bool target_moved){
    constexpr int SURE = 255;
    const MoveFacts& facts = move_facts(move);
    if (facts.range == MoveRange::SELF || facts.range == MoveRange::OWN_SIDE || facts.range == MoveRange::FIELD || facts.range == MoveRange::PARTNER || facts.range == MoveRange::SELF_OR_PARTNER || facts.range == MoveRange::FOE_SIDE){
        return SURE;
    }
    const uint8_t ability = ability_of(user);
    const uint8_t guard = ability == Ability::MOLD_BREAKER ? (uint8_t)0 : ability_of(target);
    if (ability == Ability::NO_GUARD || ability_of(target) == Ability::NO_GUARD || (target.effects & EFFECT_LOCK_ON) != 0){
        return SURE;
    }
    //  Who is away comes back with its own move: so only the faster one misses.
    if (target.out_of_reach && !target_moved){
        const bool reaches =
            ((target.effects & EFFECT_IN_THE_AIR) != 0 && (facts.is(MoveEffect::GUST) || facts.is(MoveEffect::TWISTER) || facts.is(MoveEffect::THUNDER) || facts.is(MoveEffect::SKY_UPPERCUT))) ||
            ((target.effects & EFFECT_UNDERGROUND) != 0 && (facts.is(MoveEffect::EARTHQUAKE) || facts.is(MoveEffect::MAGNITUDE))) ||
            ((target.effects & EFFECT_UNDER_WATER) != 0 && (facts.is(MoveEffect::SURF) || facts.is(MoveEffect::WHIRLPOOL)));
        if (!reaches){
            return 0;
        }
    }
    if (facts.is(MoveEffect::ONE_HIT_KO)){
        return target.level > user.level || guard == Ability::STURDY ? 0 : std::min(facts.accuracy + user.level - target.level, 100);
    }
    if (facts.accuracy == 0 || facts.is(MoveEffect::NEVER_MISSES) || facts.is(MoveEffect::VITAL_THROW)){
        return SURE;
    }
    if ((facts.is(MoveEffect::THUNDER) && has_weather(state, Weather::RAIN)) || (facts.is(MoveEffect::BLIZZARD) && has_weather(state, Weather::HAIL))){
        return SURE;
    }

    int raised = guard == Ability::UNAWARE ? 0 : user.stage(Stage::ACCURACY);
    int evaded = ability == Ability::UNAWARE ? 0 : target.stage(Stage::EVASION);
    if (ability == Ability::SIMPLE){
        raised = std::clamp(raised * 2, -6, 6);
    }
    if (guard == Ability::SIMPLE){
        evaded = std::clamp(evaded * 2, -6, 6);
    }
    if ((target.conditions & CONDITION_FORESIGHT) != 0 || (target.effects & EFFECT_MIRACLE_EYE) != 0){
        evaded = std::min(evaded, 0);
    }
    static constexpr int BY_STAGE[13] = {33, 36, 43, 50, 60, 75, 100, 133, 166, 200, 233, 266, 300};
    int chance = facts.is(MoveEffect::THUNDER) && has_weather(state, Weather::SUN) ? 50 : facts.accuracy;
    chance = part(chance, BY_STAGE[std::clamp(6 + raised - evaded, 0, 12)], 100);
    if (ability == Ability::COMPOUND_EYES){
        chance = part(chance, 130, 100);
    }
    if ((guard == Ability::SAND_VEIL && has_weather(state, Weather::SANDSTORM)) || (guard == Ability::SNOW_CLOAK && has_weather(state, Weather::HAIL))){
        chance = part(chance, 80, 100);
    }
    if (has_weather(state, Weather::FOG)){
        chance = part(chance, 6, 10);
    }
    if (ability == Ability::HUSTLE && facts.category == MoveClass::PHYSICAL){
        chance = part(chance, 80, 100);
    }
    if (guard == Ability::TANGLED_FEET && target.confused != 0){
        chance = part(chance, 50, 100);
    }
    if (hold_of(target) == Hold::ACCURACY_DOWN){
        chance = part(chance, 100 - item_facts(target.item).hold_power, 100);
    }
    if (hold_of(user) == Hold::WIDE_LENS || (hold_of(user) == Hold::ZOOM_LENS && target_moved)){
        chance = part(chance, 100 + item_facts(user.item).hold_power, 100);
    }
    if (state.gravity){
        chance = part(chance, 10, 6);
    }
    return std::min(chance, 100);
}


double critical_chance(const Battler& user, const Battler& target, const BattleSide& target_side, uint16_t move){
    const MoveFacts& facts = move_facts(move);
    const uint8_t guard = ability_of(user) == Ability::MOLD_BREAKER ? (uint8_t)0 : ability_of(target);
    if (guard == Ability::BATTLE_ARMOR || guard == Ability::SHELL_ARMOR || target_side.lucky_chant || facts.category == MoveClass::STATUS){
        return 0;
    }
    int stage = user.focus_energy ? 2 : 0;
    stage += facts.is(MoveEffect::HIGH_CRITICAL) || facts.is(MoveEffect::RAZOR_WIND) || facts.is(MoveEffect::SKY_ATTACK) || facts.is(MoveEffect::BLAZE_KICK) || facts.is(MoveEffect::POISON_TAIL) ? 1 : 0;
    stage += ability_of(user) == Ability::SUPER_LUCK ? 1 : 0;
    const uint8_t hold = hold_of(user);
    stage += hold == Hold::SCOPE_LENS ? 1 : 0;
    stage += (hold == Hold::LUCKY_PUNCH && user.species == 113) || (hold == Hold::STICK && user.species == 83) ? 2 : 0;
    static constexpr double CHANCES[5] = {1. / 16, 1. / 8, 1. / 4, 1. / 3, 1. / 2};
    return CHANCES[std::min(stage, 4)];
}


int battle_speed(const BattleState& state, const Battler& battler){
    const uint8_t ability = ability_of(battler);
    int stage = battler.stage(Stage::SPEED);
    if (ability == Ability::SIMPLE){
        stage = std::clamp(stage * 2, -6, 6);
    }
    int speed = staged(battler.stats[2], stage);
    if ((ability == Ability::SWIFT_SWIM && has_weather(state, Weather::RAIN)) || (ability == Ability::CHLOROPHYLL && has_weather(state, Weather::SUN))){
        speed *= 2;
    }
    const uint8_t hold = hold_of(battler);
    if (hold == Hold::MACHO_BRACE || hold == Hold::IRON_BALL || (hold >= Hold::POWER_ITEMS_FIRST && hold <= Hold::POWER_ITEMS_LAST)){
        speed /= 2;
    }
    if (hold == Hold::CHOICE_SCARF){
        speed = part(speed, 15, 10);
    }
    if (hold == Hold::QUICK_POWDER && battler.species == 132){
        speed *= 2;
    }
    if (ability == Ability::QUICK_FEET && battler.status != 0){
        speed = part(speed, 15, 10);
    }else if ((battler.status & STATUS_PARALYSIS) != 0){
        speed /= 4;
    }
    if (ability == Ability::SLOW_START){
        speed /= 2;
    }
    if (side_of(state, battler).tailwind){
        speed *= 2;
    }
    return std::max(speed, 1);
}


Prospect prospect(const BattleState& state, const Battler& user, const Battler& target, uint16_t move, bool target_moved){
    Prospect found;
    const MoveFacts& facts = move_facts(move);
    Strike hit;
    hit.user = &user;
    hit.target = &target;
    hit.move = move;
    hit.target_moved = target_moved;
    hit.target_struck = target_moved;
    hit.power = move_power_now(state, user, target, move, target_moved);
    const StrikeResult best = strike(state, hit);
    found.effect = facts.category == MoveClass::STATUS ? 100 : best.effect;
    if (best.damage == 0){
        return found;
    }
    const int chance = hit_chance(state, user, target, move, target_moved);
    found.hit = std::clamp(chance, 0, 100);

    //  How often it hits in one turn.
    std::vector<std::pair<double, int>> times{{1., 1}};
    if (facts.is(MoveEffect::MULTI_HIT)){
        if (ability_of(user) == Ability::SKILL_LINK){
            times = {{1., 5}};
        }else{
            times = {{3. / 8, 2}, {3. / 8, 3}, {1. / 8, 4}, {1. / 8, 5}};
        }
    }else if (facts.is(MoveEffect::HIT_TWICE) || facts.is(MoveEffect::TWINEEDLE)){
        times = {{1., 2}};
    }
    //  Ten, twenty and thirty of power, each with its own chance to miss.
    const bool triple = facts.is(MoveEffect::TRIPLE_KICK);
    const bool is_fixed = fixed_damage(user, target, facts, 0) >= 0;
    const bool one_result = is_fixed && !facts.is(MoveEffect::PSYWAVE);
    const double critical = is_fixed ? 0 : critical_chance(user, target, side_of(state, target), move);

    //  The Focus Sash saves whoever is unhurt, but only from one hit.
    const bool saved = hold_of(target) == Hold::FOCUS_SASH && target.hp == target.max_hp;
    const auto taken = [&](int damage, int count) -> int {
        if (saved && count == 1 && damage >= target.hp){
            return target.hp - 1;
        }
        return damage * count;
    };

    const double sure = found.hit / 100.;
    found.least = -1;
    double critical_damage = 0;
    std::array<int, 16> rolls{};
    for (int roll = 0; roll < 16; roll++){
        hit.roll = roll;
        hit.critical = false;
        rolls[(size_t)roll] = strike(state, hit).damage;
        hit.critical = true;
        critical_damage += critical == 0 ? 0 : strike(state, hit).damage / 16.;
    }
    for (const auto& [share, count] : times){
        const int hits = triple ? 5 : count;
        const int least = taken(rolls[15], hits);
        found.least = found.least < 0 ? least : std::min(found.least, least);
        found.most = std::max(found.most, taken(rolls[0], hits));
        if (count == 1 && !triple){
            const int step = one_result ? 16 : 1;
            for (int roll = 0; roll < 16; roll += step){
                found.results.emplace_back(Prospect::Result{sure * share * (1 - critical) * step / 16., taken(rolls[(size_t)roll], 1)});
            }
            if (critical != 0){
                found.results.emplace_back(Prospect::Result{sure * share * critical, taken((int)critical_damage, 1)});
            }
        }else{
            //  Many hits come close to their middle, critical ones included.
            const double middle = (rolls[0] + rolls[15]) / 2. * (1 - critical) + critical_damage * critical;
            found.results.emplace_back(Prospect::Result{sure * share, (int)(middle * hits)});
        }
    }
    for (const Prospect::Result& result : found.results){
        found.average += result.chance * std::min(result.damage, target.hp);
        found.knock_out += result.damage >= target.hp ? result.chance : 0;
    }
    return found;
}


double catch_chance(const BattleState& state, const Battler& target, uint16_t ball, bool caught_before, bool dark){
    if (ball == Item::MASTER_BALL){
        return 1;
    }
    int tenths = 10;
    switch (ball){
    case Item::ULTRA_BALL:
        tenths = 20;
        break;
    case Item::GREAT_BALL:
    case Item::SAFARI_BALL:
        tenths = 15;
        break;
    case Item::NET_BALL:
        tenths = is_type(target, TYPE_WATER) || is_type(target, TYPE_BUG) ? 30 : 10;
        break;
    case Item::NEST_BALL:
        tenths = std::max(40 - target.level, 10);
        break;
    case Item::REPEAT_BALL:
        tenths = caught_before ? 30 : 10;
        break;
    case Item::TIMER_BALL:
        tenths = 10 + (int)std::min<uint32_t>(state.turn, 30);
        break;
    case Item::DUSK_BALL:
        tenths = dark ? 35 : 10;
        break;
    case Item::QUICK_BALL:
        tenths = state.turn < 1 ? 40 : 10;
        break;
    default:
        break;
    }
    const int max_hp = std::max(target.max_hp, 1);
    int rate = species_facts(target.species).catch_rate * tenths / 10;
    rate = rate * (max_hp * 3 - target.hp * 2) / (max_hp * 3);
    if ((target.status & (STATUS_SLEEP | STATUS_FREEZE)) != 0){
        rate *= 2;
    }
    if ((target.status & (STATUS_POISON | STATUS_BURN | STATUS_PARALYSIS | STATUS_BAD_POISON)) != 0){
        rate = part(rate, 15, 10);
    }
    if (rate >= 255){
        return 1;
    }
    if (rate <= 0){
        return 0;
    }
    //  Two square roots in whole numbers, and four shakes that all must hold.
    const uint32_t first = (uint32_t)std::sqrt((double)((0xFFu << 16) / (uint32_t)rate));
    const uint32_t second = std::max<uint32_t>((uint32_t)std::sqrt((double)first), 1);
    const double shake = std::min((0xFFFFu << 4) / second, 65536u) / 65536.;
    return std::pow(shake, 4);
}


double run_chance(const BattleState& state, const Battler& runner, const Battler& enemy, uint32_t tries){
    if (hold_of(runner) == Hold::SMOKE_BALL || ability_of(runner) == Ability::RUN_AWAY){
        return 1;
    }
    if (state.cannot_run || runner.trapped){
        return 0;
    }
    //  Levitate and wings help against Arena Trap, steel doesn't against Magnet Pull.
    const uint8_t guard = ability_of(enemy);
    if (enemy.hp > 0 && (
        (guard == Ability::SHADOW_TAG && ability_of(runner) != Ability::SHADOW_TAG) ||
        (guard == Ability::ARENA_TRAP && on_the_ground(state, runner, false) && !is_type(runner, TYPE_FLYING)) ||
        (guard == Ability::MAGNET_PULL && is_type(runner, TYPE_STEEL))
    )){
        return 0;
    }
    const uint32_t own = runner.stats[2];
    const uint32_t other = std::max<uint32_t>(enemy.stats[2], 1);
    if (own >= other){
        return 1;
    }
    //  The game counts in a byte, so many tries can make it smaller again.
    return ((own * 128 / other + tries * 30) & 0xFF) / 256.;
}


//
//  The rest of the battle on paper, one against one: how likely it is to be
//  won from every pair of HP. HP are counted in cells, so the whole of it is a
//  small table; the turn that is to be decided now is counted exactly.
//

namespace{

constexpr int CELLS = 20;
constexpr size_t ROW = CELLS + 1;
constexpr size_t MOST_MEMBERS = 3;
constexpr int MOST_HEALS = 5;

//  A turn costs a little, so the shorter way wins between equals.
constexpr double TURN_COST = 0.002;

using Grid = std::array<double, ROW * ROW>;

constexpr size_t at(size_t own, size_t enemy){
    return own * ROW + enemy;
}

int max_pp_of(const BattleMove& move){
    const int pp = move_facts(move.id).pp;
    return std::max(pp + pp / 5 * move.pp_ups, 1);
}

//  The chance that it can move at all: in this turn, or in the turns to come.
double acts(const Battler& battler, bool now){
    double chance = 1;
    const uint32_t sleep = battler.status & STATUS_SLEEP;
    if (sleep != 0){
        chance = now ? (sleep > 1 && ability_of(battler) != Ability::EARLY_BIRD ? 0 : 1) : 0.6;
    }
    if ((battler.status & STATUS_FREEZE) != 0){
        chance = 0.2;
    }
    if ((battler.status & STATUS_PARALYSIS) != 0){
        chance *= 0.75;
    }
    if (battler.confused != 0){
        chance *= now ? 0.5 : 0.7;
    }
    if (battler.infatuated){
        chance *= 0.5;
    }
    if (ability_of(battler) == Ability::TRUANT){
        chance *= 0.55;
    }
    if (now && battler.must_recharge){
        chance = 0;
    }
    return chance;
}

//  What it loses at the end of each turn by itself.
double wears_off(const BattleState& state, const Battler& battler){
    if (ability_of(battler) == Ability::MAGIC_GUARD){
        return 0;
    }
    const double max_hp = battler.max_hp;
    double loss = 0;
    if ((battler.status & STATUS_BAD_POISON) != 0){
        loss += max_hp / 16 * (((battler.status >> 8) & 15) + 1);
    }else if ((battler.status & (STATUS_POISON | STATUS_BURN)) != 0){
        loss += max_hp / 8;
    }
    if (battler.leech_seed){
        loss += max_hp / 8;
    }
    if (battler.cursed || (battler.nightmare && (battler.status & STATUS_SLEEP) != 0)){
        loss += max_hp / 4;
    }
    if (has_weather(state, Weather::SANDSTORM) && !is_type(battler, TYPE_ROCK) && !is_type(battler, TYPE_GROUND) && !is_type(battler, TYPE_STEEL) && ability_of(battler) != Ability::SAND_VEIL){
        loss += max_hp / 16;
    }
    if (has_weather(state, Weather::HAIL) && !is_type(battler, TYPE_ICE) && ability_of(battler) != Ability::SNOW_CLOAK && ability_of(battler) != Ability::ICE_BODY){
        loss += max_hp / 16;
    }
    if (hold_of(battler) == Hold::LEFTOVERS){
        loss -= max_hp / 16;
    }
    return loss;
}

//  Hits itself when it is confused: a move of power 40 without a type.
double hurts_itself(const Battler& battler, bool now){
    if (battler.confused == 0){
        return 0;
    }
    const double damage = battler.stats[0] * 40. * (battler.level * 2 / 5 + 2) / std::max<int>(battler.stats[1], 1) / 50 + 2;
    return damage * (now ? 0.5 : 0.3);
}

bool drops_own_stats(const MoveFacts& facts){
    return facts.is(MoveEffect::OVERHEAT) || facts.is(MoveEffect::SUPERPOWER) || facts.is(MoveEffect::CLOSE_COMBAT) || facts.is(MoveEffect::HAMMER_ARM);
}
bool ends_the_user(const MoveFacts& facts){
    return facts.is(MoveEffect::EXPLOSION) || facts.is(MoveEffect::MEMENTO) || facts.is(MoveEffect::HEALING_WISH);
}
//  Two turns for one hit, and the user can be hit in both.
bool charges_openly(const BattleState& state, const Battler& user, const MoveFacts& facts){
    if (!takes_two_turns(facts) || hold_of(user) == Hold::POWER_HERB){
        return false;
    }
    if (facts.is(MoveEffect::SOLAR_BEAM)){
        return !has_weather(state, Weather::SUN);
    }
    return facts.is(MoveEffect::RAZOR_WIND) || facts.is(MoveEffect::SKULL_BASH) || facts.is(MoveEffect::SKY_ATTACK);
}

//  The part of the damage that comes back to the user; below 0 it costs HP.
double comes_back(const Battler& user, const Battler& target, const MoveFacts& facts){
    const bool safe = ability_of(user) == Ability::ROCK_HEAD || ability_of(user) == Ability::MAGIC_GUARD;
    switch ((MoveEffect)facts.effect){
    case MoveEffect::DRAIN:
    case MoveEffect::DREAM_EATER:
        return ability_of(target) == Ability::LIQUID_OOZE ? -0.5 : 0.5;
    case MoveEffect::RECOIL_QUARTER:
        return safe ? 0 : -0.25;
    case MoveEffect::RECOIL_THIRD:
    case MoveEffect::VOLT_TACKLE:
    case MoveEffect::FLARE_BLITZ:
        return safe ? 0 : -1. / 3;
    case MoveEffect::RECOIL_HALF:
        return safe ? 0 : -0.5;
    default:
        return 0;
    }
}

//  The chance that the user's move comes before the target's.
double comes_first(const BattleState& state, const Battler& user, const MoveFacts& facts, const Battler& target, int target_priority){
    if (facts.priority != target_priority){
        return facts.priority > target_priority ? 1 : 0;
    }
    if (hold_of(user) == Hold::LAGGING_TAIL || ability_of(user) == Ability::STALL){
        return 0;
    }
    const int own = battle_speed(state, user);
    const int other = battle_speed(state, target);
    double first = own > other ? 1 : own < other ? 0 : 0.5;
    if (state.trick_room){
        first = 1 - first;
    }
    if (hold_of(target) == Hold::QUICK_CLAW){
        first *= 0.8;
    }
    if (hold_of(user) == Hold::QUICK_CLAW){
        first += (1 - first) * 0.2;
    }
    return first;
}


//  One move of ours against one enemy.
struct Play{
    uint8_t slot = 0;
    uint16_t move = 0;
    Prospect prospect;
    double first = 1;
    double back = 0;            //  of the damage done
    double own_loss = 0;        //  with each hit: Life Orb
    bool rests = false;         //  a turn without a move after a hit
    bool charges = false;
    double later = 1;           //  what is left of its damage when it goes on and on
    bool usable = true;         //  now
};

//  What the enemy can do to us.
struct Threat{
    Prospect prospect;
    double share = 1;           //  Hyper Beam comes only every other turn
    bool explodes = false;
};
struct Loss{
    double chance;
    double hp;
};

//  One of ours against one of theirs.
struct Meeting{
    const Battler* own = nullptr;
    const Battler* enemy = nullptr;
    std::vector<Play> plays;
    std::vector<Threat> threats;
    double own_wear = 0;
    double enemy_wear = 0;
    bool wild = false;

    //  Where the enemy's turn leads: from cell to cell, 0 is fainted.
    Grid lands{};

    //  Where our moves lead.
    struct Landing{
        Grid lands{};
        std::array<double, ROW> shift{};    //  own HP in cells, by the enemy's cell
        double act = 1;
    };
    std::vector<Landing> landings;

    void losses(double hp, bool now, std::vector<Loss>& list) const;
};

void Meeting::losses(double hp, bool now, std::vector<Loss>& list) const{
    list.clear();
    const double act = acts(*enemy, now);
    const double wear = std::max(own_wear + hurts_itself(*own, now), 0.);
    if (threats.empty()){
        list.emplace_back(Loss{1, wear});
        return;
    }
    //  Trainers mostly take what hurts the most, and nearly always what ends it.
    double best = -1;
    std::array<double, 4> scores{};
    for (size_t c = 0; c < threats.size(); c++){
        const Threat& threat = threats[c];
        double score = 0;
        for (const Prospect::Result& result : threat.prospect.results){
            score += result.chance * (result.damage >= hp ? 1.5 : result.damage / hp);
        }
        scores[c] = threat.explodes ? score * 0.3 : score * threat.share;
        best = std::max(best, scores[c]);
    }
    double weight = 0;
    std::array<double, 4> weights{};
    for (size_t c = 0; c < threats.size(); c++){
        const double base = threats[c].explodes ? (enemy->hp * 2 < enemy->max_hp ? 0.6 : 0.2) : 1;
        weights[c] = wild ? base : scores[c] >= best * 0.98 && best > 0 ? 9 * base : base;
        weight += weights[c];
    }
    double nothing = 1 - act;
    for (size_t c = 0; c < threats.size(); c++){
        const double chance = act * weights[c] / weight;
        double rest = chance;
        for (const Prospect::Result& result : threats[c].prospect.results){
            const double part_of = chance * threats[c].share * result.chance;
            list.emplace_back(Loss{part_of, result.damage + wear});
            rest -= part_of;
        }
        nothing += std::max(rest, 0.);
    }
    list.emplace_back(Loss{nothing, wear});
}


struct Supplies{
    int heals = 0;
    int heal_hp = 0;            //  of the usual item
    double heal_cost = 0.02;
};

class Outlook{
public:
    //  "members": the one in front first, then who goes in after it. "enemies"
    //  likewise.
    Outlook(const BattleState& state, std::vector<Battler> members, std::vector<Battler> enemies, const Supplies& supplies, bool wild);
    Outlook(const Outlook&) = delete;
    Outlook& operator=(const Outlook&) = delete;

    const std::vector<Play>& plays() const{ return m_meetings[0].plays; }

    //  The chance to win (with something for the HP left), when this is done now.
    double of_play(size_t play) const;
    //  When this turn goes for something else: the HP we have before the enemy moves.
    double of_waiting(int hp, int heals) const;
    //  The most that the enemy's turn can cost now, and the chance to faint.
    double chance_to_faint(double hp) const;

private:
    size_t index(size_t member, size_t enemy, int heals) const{
        return (member * m_enemies.size() + enemy) * (size_t)(m_supplies.heals + 1) + (size_t)heals;
    }
    const Meeting& meeting(size_t member, size_t enemy) const{ return m_meetings[member * m_enemies.size() + enemy]; }

    void meet(Meeting& meeting, const Battler& own, const Battler& enemy) const;
    void fill(size_t member, size_t enemy, int heals);

    double won(size_t member, double own) const{ return (member == 0 ? 0.95 : 0.8) + 0.05 * own / CELLS; }
    double lost(size_t enemy, double left) const{ return 0.05 * ((double)enemy + 1 - left / CELLS) / (double)m_enemies.size(); }
    //  In cells, both of them; "own" more than 0.
    static double read(const Grid& grid, double own, double enemy);
    double fainted(size_t member, size_t enemy, int heals, double left) const;
    double next(size_t member, size_t enemy, int heals, double own, bool rests) const;
    double exact(const Play& play, double hp, double act) const;

    double own_cells(double hp) const{ return hp * CELLS / std::max(m_members[0].max_hp, 1); }
    double enemy_cells(double hp) const{ return hp * CELLS / m_enemy_max[0]; }

private:
    const BattleState& m_state;
    std::vector<Battler> m_members;
    std::vector<Battler> m_enemies;
    std::vector<double> m_enemy_max;
    Supplies m_supplies;
    bool m_wild;
    std::vector<Meeting> m_meetings;
    std::vector<Grid> m_values;     //  at the start of a turn
    std::vector<Grid> m_struck;     //  the enemy has its turn first, then as above
};


Outlook::Outlook(const BattleState& state, std::vector<Battler> members, std::vector<Battler> enemies, const Supplies& supplies, bool wild)
    : m_state(state)
    , m_members(std::move(members))
    , m_enemies(std::move(enemies))
    , m_supplies(supplies)
    , m_wild(wild)
{
    m_supplies.heals = std::clamp(m_supplies.heals, 0, MOST_HEALS);
    for (Battler& enemy : m_enemies){
        //  A substitute is so much more to get through.
        if (enemy.substitute){
            enemy.hp += enemy.max_hp / 4;
        }
        m_enemy_max.emplace_back(std::max({enemy.max_hp, enemy.hp, 1}));
    }
    m_meetings.resize(m_members.size() * m_enemies.size());
    for (size_t member = 0; member < m_members.size(); member++){
        for (size_t enemy = 0; enemy < m_enemies.size(); enemy++){
            Meeting& found = m_meetings[member * m_enemies.size() + enemy];
            meet(found, m_members[member], m_enemies[enemy]);
        }
    }
    const size_t tables = m_meetings.size() * (size_t)(m_supplies.heals + 1);
    m_values.resize(tables);
    m_struck.resize(tables);
    for (int heals = 0; heals <= m_supplies.heals; heals++){
        for (size_t member = m_members.size(); member-- > 0;){
            for (size_t enemy = m_enemies.size(); enemy-- > 0;){
                fill(member, enemy, heals);
            }
        }
    }
}

void Outlook::meet(Meeting& found, const Battler& own, const Battler& enemy) const{
    found.own = &own;
    found.enemy = &enemy;
    found.wild = m_wild;
    found.own_wear = wears_off(m_state, own);
    found.enemy_wear = std::max(wears_off(m_state, enemy), 0.);

    //  The enemy's moves.
    for (const BattleMove& move : enemy.moves){
        if (move.id == 0 || move.pp == 0 || (enemy.encored_move != 0 && enemy.encored_move != move.id)){
            continue;
        }
        const MoveFacts& facts = move_facts(move.id);
        Threat threat;
        threat.prospect = prospect(m_state, enemy, own, move.id, false);
        threat.explodes = ends_the_user(facts);
        threat.share = facts.is(MoveEffect::RECHARGE) || takes_two_turns(facts) ? 0.5 : facts.is(MoveEffect::SUCKER_PUNCH) ? 0.8 : 1;
        found.threats.emplace_back(std::move(threat));
    }

    //  Ours. One that is nearly used up doesn't count for the enemies to come.
    const bool now = &own == &m_members[0] && &enemy == &m_enemies[0];
    int with_pp = 0;
    for (const BattleMove& move : own.moves){
        with_pp += move.id != 0 && move.pp >= 3 ? 1 : 0;
    }
    for (size_t slot = 0; slot < own.moves.size(); slot++){
        const BattleMove& move = own.moves[slot];
        if (move.id == 0 || move.pp == 0 || (now && !move.usable) || (!now && with_pp != 0 && move.pp < 3)){
            continue;
        }
        const MoveFacts& facts = move_facts(move.id);
        if (facts.category == MoveClass::STATUS || ends_the_user(facts)){
            continue;
        }
        if (facts.is(MoveEffect::FAKE_OUT) || (now && needs_air(move.id) && m_state.gravity)){
            continue;
        }
        Play play;
        play.slot = (uint8_t)slot;
        play.move = move.id;
        play.first = comes_first(m_state, own, facts, enemy, 0);
        play.prospect = prospect(m_state, own, enemy, move.id, play.first < 0.5);
        if (play.prospect.results.empty()){
            continue;
        }
        if (facts.is(MoveEffect::SUCKER_PUNCH)){
            for (Prospect::Result& result : play.prospect.results){
                result.chance *= 0.7;
            }
        }
        play.back = comes_back(own, enemy, facts);
        play.own_loss = hold_of(own) == Hold::LIFE_ORB && ability_of(own) != Ability::MAGIC_GUARD ? own.max_hp / 10. : 0;
        play.rests = facts.is(MoveEffect::RECHARGE);
        play.charges = charges_openly(m_state, own, facts);
        play.later = facts.is(MoveEffect::OVERHEAT) ? 0.7 : facts.is(MoveEffect::SUPERPOWER) ? 0.8 : 1;
        found.plays.emplace_back(std::move(play));
    }

    //  The enemy's turn, from each cell.
    std::vector<Loss> list;
    const double own_max = std::max(own.max_hp, 1);
    for (size_t cell = 1; cell < ROW; cell++){
        const double hp = own_max * (double)cell / CELLS;
        found.losses(hp, false, list);
        for (const Loss& loss : list){
            const double left = ((double)cell) - loss.hp * CELLS / own_max;
            if (loss.hp >= hp || left <= 0){
                found.lands[at(cell, 0)] += loss.chance;
                continue;
            }
            const size_t low = (size_t)left;
            const double high_share = left - (double)low;
            found.lands[at(cell, std::max<size_t>(low, 1))] += loss.chance * (1 - high_share);
            if (high_share > 0){
                found.lands[at(cell, low + 1)] += loss.chance * high_share;
            }
        }
    }

    //  Our moves, from each cell of the enemy.
    const double enemy_max = std::max(enemy.max_hp, 1);
    const double act = acts(own, false);
    for (const Play& play : found.plays){
        Meeting::Landing landing;
        landing.act = act;
        for (size_t cell = 1; cell < ROW; cell++){
            const double hp = enemy_max * (double)cell / CELLS;
            double nothing = 1;
            double done = 0;
            double hits = 0;
            const auto land = [&](double chance, double damage){
                const double left = (double)cell - damage * CELLS / enemy_max;
                if (left <= 1e-9){
                    landing.lands[at(cell, 0)] += chance;
                    return;
                }
                const size_t low = (size_t)left;
                const double high_share = left - (double)low;
                landing.lands[at(cell, std::max<size_t>(low, 1))] += chance * (1 - high_share);
                if (high_share > 0){
                    landing.lands[at(cell, low + 1)] += chance * high_share;
                }
            };
            for (const Prospect::Result& result : play.prospect.results){
                const double damage = result.damage * play.later;
                const double chance = result.chance * act;
                nothing -= chance;
                hits += chance;
                done += chance * std::min(damage, hp);
                land(chance, damage + found.enemy_wear);
            }
            land(std::max(nothing, 0.), found.enemy_wear);
            landing.shift[cell] = hits <= 0 ? 0 : (play.back * done / hits - play.own_loss) * CELLS / own_max;
        }
        found.landings.emplace_back(landing);
    }
}

double Outlook::read(const Grid& grid, double own, double enemy){
    own = std::clamp(own, 1., (double)CELLS);
    enemy = std::clamp(enemy, 1., (double)CELLS);
    const size_t row = std::min((size_t)own, (size_t)CELLS - 1);
    const size_t column = std::min((size_t)enemy, (size_t)CELLS - 1);
    const double down = own - (double)row;
    const double across = enemy - (double)column;
    return
        (grid[at(row, column)] * (1 - across) + grid[at(row, column + 1)] * across) * (1 - down) +
        (grid[at(row + 1, column)] * (1 - across) + grid[at(row + 1, column + 1)] * across) * down;
}

//  The member has fainted: the next one goes in without a blow.
double Outlook::fainted(size_t member, size_t enemy, int heals, double left) const{
    if (member + 1 >= m_members.size()){
        return lost(enemy, left);
    }
    const Battler& after = m_members[member + 1];
    return read(m_values[index(member + 1, enemy, heals)], after.hp * (double)CELLS / std::max(after.max_hp, 1), left);
}
//  The enemy has fainted.
double Outlook::next(size_t member, size_t enemy, int heals, double own, bool rests) const{
    if (enemy + 1 >= m_enemies.size()){
        return won(member, own);
    }
    const Battler& after = m_enemies[enemy + 1];
    const size_t table = index(member, enemy + 1, heals);
    return read(rests ? m_struck[table] : m_values[table], own, after.hp * (double)CELLS / m_enemy_max[enemy + 1]);
}

void Outlook::fill(size_t member, size_t enemy, int heals){
    const Meeting& found = meeting(member, enemy);
    Grid& values = m_values[index(member, enemy, heals)];
    Grid& struck = m_struck[index(member, enemy, heals)];
    values.fill(0);
    struck.fill(0);
    const Grid& w = found.lands;

    //  What comes when the enemy faints, before and after its last turn.
    std::array<double, ROW> after{};
    std::array<double, ROW> after_struck{};
    std::array<double, ROW> after_rest{};
    bool any_rest = false;
    for (const Play& play : found.plays){
        any_rest = any_rest || play.rests;
    }
    for (size_t own = 1; own < ROW; own++){
        after[own] = next(member, enemy, heals, (double)own, false);
        after_rest[own] = any_rest ? next(member, enemy, heals, (double)own, true) : 0;
    }
    for (size_t own = 1; own < ROW; own++){
        for (size_t to = 1; to <= own; to++){
            after_struck[own] += w[at(own, to)] * after[to];
        }
    }
    const auto between = [](const std::array<double, ROW>& line, double own){
        own = std::clamp(own, 1., (double)CELLS);
        const size_t low = std::min((size_t)own, (size_t)CELLS - 1);
        const double share = own - (double)low;
        return line[low] * (1 - share) + line[low + 1] * share;
    };

    Grid twice{};   //  two turns of the enemy
    std::array<double, ROW> faint{};
    std::vector<std::array<double, ROW>> charged(found.plays.size());
    std::vector<double> stays(found.plays.size());  //  that it doesn't end the enemy, times what a faint is worth then
    const auto sum_of = [](const double* a, const double* b, size_t count){
        double sum = 0;
        for (size_t c = 0; c < count; c++){
            sum += a[c] * b[c];
        }
        return sum;
    };
    const double heal_cells = m_supplies.heal_hp * (double)CELLS / std::max(m_members[member].max_hp, 1);
    for (size_t left = 1; left < ROW; left++){
        faint[left] = fainted(member, enemy, heals, (double)left);
        for (size_t c = 0; c < found.plays.size(); c++){
            stays[c] = sum_of(&found.landings[c].lands[at(left, 1)], &faint[1], left - 1);
        }
        std::array<double, ROW> column{};
        for (size_t own = 1; own < ROW; own++){
            const double goes_on = sum_of(&w[at(own, 1)], &column[1], own - 1);
            const double self = w[at(own, own)];
            const double dies = w[at(own, 0)];
            //  Without anything that hurts it waits for the end, or for who comes after it.
            double best = lost(enemy, (double)left);
            if (found.plays.empty() && self < 0.995){
                best = std::max(best, (dies * faint[left] + goes_on - TURN_COST) / (1 - self));
            }
            for (size_t c = 0; c < found.plays.size(); c++){
                const Play& play = found.plays[c];
                const Meeting::Landing& landing = found.landings[c];
                const double kill = landing.lands[at(left, 0)];
                const double stay = landing.lands[at(left, left)];
                const double moved = std::clamp((double)own + landing.shift[left], 0.5, (double)CELLS);

                double before = stay * (goes_on + dies * faint[left]) + kill * (play.rests ? between(after_rest, moved) : between(after, moved));
                double behind = dies * faint[left] + stay * goes_on + kill * (play.rests ? after_struck[own] * 0.9 : between(after_struck, moved));
                if (left > 1){
                    //  The same as "read" for each cell: only "moved" lies between two.
                    const Grid& then = play.rests ? twice : struck;
                    const double from = std::max(moved, 1.);
                    const size_t row = std::min((size_t)from, (size_t)CELLS - 1);
                    const double share = from - (double)row;
                    const double* const chances = &landing.lands[at(left, 1)];
                    double sum = share < 1 ? sum_of(chances, &then[at(row, 1)], left - 1) * (1 - share) : 0;
                    if (share > 0){
                        sum += sum_of(chances, &then[at(row + 1, 1)], left - 1) * share;
                    }
                    before += sum;
                    behind += sum - dies * stays[c];
                }
                double value = play.first * before + (1 - play.first) * behind - TURN_COST;
                if (play.charges){
                    double sum = dies * faint[left] + self * value - TURN_COST;
                    for (size_t to = 1; to < own; to++){
                        sum += w[at(own, to)] * charged[c][to];
                    }
                    const double again = self * self * stay;
                    const double result = again > 0.995 ? 0 : sum / (1 - again);
                    charged[c][own] = value + stay * self * result;
                    value = result;
                }else{
                    const double again = stay * self;
                    value = again > 0.995 ? 0 : value / (1 - again);
                }
                best = std::max(best, value);
            }
            if (heals > 0 && own < CELLS){
                const double healed = std::min((double)own + heal_cells, (double)CELLS);
                best = std::max(best, read(m_struck[index(member, enemy, heals - 1)], healed, (double)left) - m_supplies.heal_cost - TURN_COST);
            }
            values[at(own, left)] = best;
            column[own] = best;
        }
        for (size_t own = 1; own < ROW; own++){
            double sum = w[at(own, 0)] * faint[left];
            for (size_t to = 1; to <= own; to++){
                sum += w[at(own, to)] * values[at(to, left)];
            }
            struck[at(own, left)] = sum;
        }
        for (size_t own = 1; any_rest && own < ROW; own++){
            double sum = w[at(own, 0)] * faint[left];
            for (size_t to = 1; to <= own; to++){
                sum += w[at(own, to)] * struck[at(to, left)];
            }
            twice[at(own, left)] = sum;
        }
    }
    //  "read" looks one cell further than there is something.
    for (size_t own = 1; own < ROW; own++){
        values[at(own, 0)] = after[own];
        struck[at(own, 0)] = after_struck[own];
    }
    for (size_t left = 0; left < ROW; left++){
        values[at(0, left)] = left == 0 ? 0 : faint[left];
        struck[at(0, left)] = left == 0 ? 0 : faint[left];
    }
}

double Outlook::exact(const Play& play, double hp, double act) const{
    const Meeting& found = m_meetings[0];
    const Battler& enemy = m_enemies[0];
    const int heals = m_supplies.heals;
    const Grid& values = m_values[index(0, 0, heals)];
    const Grid& struck = m_struck[index(0, 0, heals)];
    std::vector<Loss> list;
    found.losses(hp, true, list);

    const auto one = [&](double chance, int damage, bool hits) -> double {
        if (chance <= 0){
            return 0;
        }
        const double back = hits ? play.back * std::min(damage, enemy.hp) - play.own_loss : 0;
        const double left = enemy.hp - damage - found.enemy_wear;
        const bool over = damage >= enemy.hp;
        const auto then = [&](double own_hp) -> double {
            if (over){
                return next(0, 0, heals, own_cells(own_hp), play.rests);
            }
            if (left <= 0){
                return next(0, 0, heals, own_cells(own_hp), false);
            }
            return read(play.rests && hits ? struck : values, own_cells(own_hp), enemy_cells(left));
        };
        double before = 0;
        double behind = 0;
        const double own_after = std::clamp(hp + back, 1., (double)m_members[0].max_hp);
        if (play.first > 0 && over){
            before = then(own_after);
        }else if (play.first > 0){
            for (const Loss& loss : list){
                before += loss.chance * (loss.hp >= own_after ? fainted(0, 0, heals, enemy_cells(std::max(left, 1.))) : then(own_after - loss.hp));
            }
        }
        if (play.first < 1){
            for (const Loss& loss : list){
                behind += loss.chance * (loss.hp >= hp ? fainted(0, 0, heals, enemy_cells(enemy.hp)) : then(std::max(std::min(hp - loss.hp + back, (double)m_members[0].max_hp), 1.)));
            }
        }
        return chance * (play.first * before + (1 - play.first) * behind);
    };

    double value = 0;
    double nothing = 1;
    for (const Prospect::Result& result : play.prospect.results){
        value += one(result.chance * act, result.damage, true);
        nothing -= result.chance * act;
    }
    value += one(std::max(nothing, 0.), 0, false);
    return value - TURN_COST;
}

double Outlook::of_play(size_t play) const{
    const Play& chosen = m_meetings[0].plays[play];
    const double hp = m_members[0].hp;
    const double act = acts(m_members[0], true);
    if (!chosen.charges){
        return exact(chosen, hp, act);
    }
    //  The enemy has a whole turn before anything comes of it.
    std::vector<Loss> list;
    m_meetings[0].losses(hp, true, list);
    double value = 0;
    for (const Loss& loss : list){
        if (loss.chance > 0){
            value += loss.chance * (loss.hp >= hp ? fainted(0, 0, m_supplies.heals, enemy_cells(m_enemies[0].hp)) : exact(chosen, hp - loss.hp, act));
        }
    }
    return value - TURN_COST;
}

double Outlook::of_waiting(int hp, int heals) const{
    std::vector<Loss> list;
    m_meetings[0].losses(hp, true, list);
    heals = std::clamp(heals, 0, m_supplies.heals);
    const double left = enemy_cells(m_enemies[0].hp);
    double value = 0;
    for (const Loss& loss : list){
        value += loss.chance * (loss.hp >= hp
            ? fainted(0, 0, heals, left)
            : read(m_values[index(0, 0, heals)], own_cells(hp - loss.hp), left)
        );
    }
    return value - TURN_COST;
}

double Outlook::chance_to_faint(double hp) const{
    std::vector<Loss> list;
    m_meetings[0].losses(hp, true, list);
    double chance = 0;
    for (const Loss& loss : list){
        chance += loss.hp >= hp ? loss.chance : 0;
    }
    return chance;
}

}



//
//  The choices
//

namespace{

int count_of(const Bag& bag, const BattlePlan& plan, uint16_t item){
    int count = bag.count(item);
    for (const ItemStack& stack : plan.keep){
        if (stack.item == item){
            count -= stack.count;
        }
    }
    return std::max(count, 0);
}

bool is_useless_now(const BattleMemory& memory, const BattleState& state, uint16_t item){
    return memory.refused_turn == state.turn &&
        std::find(memory.useless_items.begin(), memory.useless_items.end(), item) != memory.useless_items.end();
}

//  What the bag has for a battle, of one kind.
template <typename Wanted>
std::vector<uint16_t> items_of(const BattleState& state, const Bag& bag, const BattlePlan& plan, const BattleMemory& memory, const Wanted& wanted){
    std::vector<uint16_t> found;
    if (state.first_battle){
        return found;
    }
    for (const std::vector<ItemStack>& pocket : bag.pockets){
        for (const ItemStack& stack : pocket){
            const ItemFacts& facts = item_facts(stack.item);
            if (
                facts.pockets != 0 && wanted(facts) && count_of(bag, plan, stack.item) > 0 && !is_useless_now(memory, state, stack.item) &&
                std::find(found.begin(), found.end(), stack.item) == found.end()
            ){
                found.emplace_back(stack.item);
            }
        }
    }
    return found;
}

bool stands_in_front(const BattleState& state, uint8_t battler, uint8_t slot){
    for (const Battler& other : state.battlers){
        //  The two of a double battle share a party, a partner has his own.
        const bool same_party = other.id == battler || ((other.id & 1) == (battler & 1) && !state.has_partner);
        if (same_party && other.party_slot == slot && other.species != 0){
            return true;
        }
    }
    return false;
}

bool is_able(const Pokemon& pokemon){
    return pokemon.species != 0 && !pokemon.egg && pokemon.hp > 0;
}

//  The plan's fighters, or the one with the highest level.
std::vector<uint8_t> fighters_of(const BattlePlan& plan, const std::vector<Pokemon>& party){
    std::vector<uint8_t> found;
    for (const uint8_t slot : plan.fighters){
        if (slot < party.size() && party[slot].species != 0 && !party[slot].egg){
            found.emplace_back(slot);
        }
    }
    if (found.empty()){
        int best = -1;
        for (size_t slot = 0; slot < party.size(); slot++){
            if (party[slot].species != 0 && !party[slot].egg && (best < 0 || party[slot].level > party[(size_t)best].level)){
                best = (int)slot;
            }
        }
        if (best >= 0){
            found.emplace_back((uint8_t)best);
        }
    }
    return found;
}

std::vector<Battler> enemies_of(const BattleState& state, const Battler& front){
    std::vector<Battler> enemies{front};
    const std::vector<Pokemon>& party = state.parties[front.id & 3];
    for (size_t slot = 0; slot < party.size() && enemies.size() < 6; slot++){
        if (is_able(party[slot]) && slot != front.party_slot && state.kind != BattleKind::WILD){
            enemies.emplace_back(battler_of(party[slot], front.id, (uint8_t)slot));
        }
    }
    return enemies;
}

std::string percent(double value){
    return std::to_string((int)std::lround(std::clamp(value, 0., 1.) * 100)) + "%";
}
std::string describe(const Prospect& found, const Battler& target){
    return std::to_string(found.least) + " to " + std::to_string(found.most) + " of " + std::to_string(target.hp) + " HP";
}

//  Everything that the choices look at.
struct View{
    const BattleState& state;
    const Bag& bag;
    const BattlePlan& plan;
    const BattleMemory& memory;
    const Battler& own;
    const std::vector<Pokemon>& party;

    bool refused(size_t slot) const{
        return memory.refused_turn == state.turn && (memory.refused_moves & (1 << slot)) != 0;
    }
    uint32_t without_progress() const{
        return state.turn >= memory.progress_turn ? state.turn - memory.progress_turn : 0;
    }
    int heals_left() const{
        return without_progress() >= 8 ? 0 : (int)plan.max_heals - (int)memory.heals;
    }
    int revives_left() const{
        return plan.hard ? (int)plan.max_revives - (int)memory.revives : 0;
    }
    std::vector<uint16_t> healing_items() const{
        if (own.embargoed){
            return {};
        }
        return items_of(state, bag, plan, memory, [](const ItemFacts& facts){
            return facts.hp != 0 && !facts.revives();
        });
    }
    std::vector<uint16_t> revives() const{
        return items_of(state, bag, plan, memory, [](const ItemFacts& facts){ return facts.revives(); });
    }
    std::vector<uint8_t> helpers(const std::vector<uint8_t>& fighters) const{
        std::vector<uint8_t> found;
        for (size_t slot = 0; slot < party.size(); slot++){
            if (is_able(party[slot]) && std::find(fighters.begin(), fighters.end(), (uint8_t)slot) == fighters.end()){
                found.emplace_back((uint8_t)slot);
            }
        }
        return found;
    }

    Supplies supplies() const{
        Supplies found;
        int total = 0;
        int count = 0;
        double price = 0;
        for (const uint16_t item : healing_items()){
            const ItemFacts& facts = item_facts(item);
            const int hp = healed_hp(facts, own.max_hp);
            const int have = count_of(bag, plan, item);
            //  Small ones do nothing for a big Pokemon.
            if (hp * 5 < own.max_hp){
                continue;
            }
            count += have;
            total += have * hp;
            price += have * (double)facts.price;
        }
        found.heals = std::clamp(std::min(count, heals_left()), 0, MOST_HEALS);
        found.heal_hp = count == 0 ? 0 : total / count;
        found.heal_cost = heal_cost(count == 0 ? 0 : (int)(price / count));
        return found;
    }
    //  What an item is worth beside the chance to win.
    double heal_cost(int price) const{
        return (plan.hard ? 0.004 : 0.02) + std::min(price, 4000) / 400000.;
    }
};

Action move_action(const Play& play, uint8_t target, double value, std::string reason){
    Action action;
    action.kind = Action::MOVE;
    action.move = play.slot;
    action.target = target;
    action.value = value;
    action.reason = std::move(reason);
    return action;
}
Action item_action(uint16_t item, uint8_t slot, double value, std::string reason){
    Action action;
    action.kind = Action::USE_ITEM;
    action.item = item;
    action.slot = slot;
    action.value = value;
    action.reason = std::move(reason);
    return action;
}
Action switch_action(const Pokemon& pokemon, uint8_t slot, double value, const std::string& reason){
    Action action;
    action.kind = Action::SWITCH;
    action.slot = slot;
    action.value = value;
    action.reason = "switch to " + std::string(species_name(pokemon.species)) + ": " + reason;
    return action;
}
Action run_action(const std::string& reason){
    Action action;
    action.kind = Action::RUN_AWAY;
    action.value = 0.5;
    action.reason = "run: " + reason;
    return action;
}
//  Nothing can be used: the game takes Struggle by itself.
Action any_move(const View& view, const std::string& reason){
    Action action;
    for (size_t slot = 0; slot < view.own.moves.size(); slot++){
        if (view.own.moves[slot].usable && !view.refused(slot)){
            action.move = (uint8_t)slot;
            action.reason = reason + ", " + move_name(view.own.moves[slot].id);
            return action;
        }
    }
    action.reason = "no move can be used: Struggle";
    return action;
}

//  The own Pokemon as it is after one of its set-up moves or an X item.
bool raise(Battler& battler, uint8_t boosts, int by){
    const size_t STAGES[] = {0, 1, 2, 3, 4, 5};
    bool raised = false;
    for (const size_t stage : STAGES){
        if ((boosts & (1 << stage)) != 0 && battler.stages[stage] < 6){
            battler.stages[stage] = (int8_t)std::min(battler.stages[stage] + by, 6);
            raised = true;
        }
    }
    return raised;
}
//  Those that are worth a look. False: another kind of move.
bool set_up(Battler& battler, const MoveFacts& facts){
    switch ((MoveEffect)facts.effect){
    case MoveEffect::ATTACK_UP:
        return raise(battler, ItemFacts::BOOSTS_ATTACK, 1);
    case MoveEffect::ATTACK_UP_2:
        return raise(battler, ItemFacts::BOOSTS_ATTACK, 2);
    case MoveEffect::SP_ATTACK_UP:
        return raise(battler, ItemFacts::BOOSTS_SP_ATTACK, 1);
    case MoveEffect::SP_ATTACK_UP_2:
        return raise(battler, ItemFacts::BOOSTS_SP_ATTACK, 2);
    case MoveEffect::SPEED_UP_2:
        return raise(battler, ItemFacts::BOOSTS_SPEED, 2);
    case MoveEffect::BULK_UP:
        return raise(battler, ItemFacts::BOOSTS_ATTACK | ItemFacts::BOOSTS_DEFENSE, 1);
    case MoveEffect::CALM_MIND:
        return raise(battler, ItemFacts::BOOSTS_SP_ATTACK | ItemFacts::BOOSTS_SP_DEFENSE, 1);
    case MoveEffect::DRAGON_DANCE:
        return raise(battler, ItemFacts::BOOSTS_ATTACK | ItemFacts::BOOSTS_SPEED, 1);
    default:
        return false;
    }
}

//  0 for a move that has plenty left, up to 1 for the last one.
double scarcity(const BattleMove& move){
    const double left = move.pp * 2. / max_pp_of(move);
    return left >= 1 ? 0 : (1 - left) * (1 - left);
}


//
//  Catching
//

struct Ball{
    uint16_t item = 0;
    double chance = 0;
};
Ball choose_ball(const View& view, const Battler& target){
    if (view.memory.balls >= view.plan.max_balls){
        return {};
    }
    for (const uint16_t item : view.plan.balls){
        if (count_of(view.bag, view.plan, item) > 0){
            return {item, catch_chance(view.state, target, item)};
        }
    }
    Ball best;
    if (!view.plan.balls.empty()){
        return best;
    }
    for (const uint16_t item : items_of(view.state, view.bag, view.plan, view.memory, [](const ItemFacts& facts){ return facts.is_ball(); })){
        if (item == Item::MASTER_BALL || item == Item::SAFARI_BALL){
            continue;
        }
        const double chance = catch_chance(view.state, target, item);
        //  The cheaper one when it is just as good.
        const bool cheaper = item_facts(item).price < item_facts(best.item).price;
        if (best.item == 0 || chance > best.chance + 0.03 || (cheaper && chance > best.chance - 0.03)){
            best = {item, chance};
        }
    }
    return best;
}

Action catch_it(const View& view, const Battler& target, const Ball& ball){
    const std::string name = species_name(target.species);
    const auto chance_after = [&](int hp, uint32_t status) -> double {
        Battler later = target;
        later.hp = std::max(hp, 1);
        later.status = status;
        return catch_chance(view.state, later, ball.item);
    };

    //  First less HP, or asleep, when it is caught sooner that way: so many
    //  turns until then, and a ball counts a little more than a turn. Never a
    //  move that could knock it out.
    constexpr double BALL = 1.3;
    int move = -1;
    double best = 0;
    double least = BALL / std::max(ball.chance, 0.001) - 0.3;
    for (size_t slot = 0; slot < view.own.moves.size(); slot++){
        const BattleMove& own = view.own.moves[slot];
        if (own.id == 0 || !own.usable || view.refused(slot)){
            continue;
        }
        const MoveFacts& facts = move_facts(own.id);
        double after = 0;
        double turns = 0;
        if (facts.category == MoveClass::STATUS){
            const bool sleep = facts.is(MoveEffect::SLEEP);
            const bool paralyzes = facts.is(MoveEffect::PARALYZE);
            if (target.status != 0 || (!sleep && !paralyzes)){
                continue;
            }
            int probe = 1;
            const uint8_t type = move_type_now(view.state, view.own, own.id);
            const bool blocked =
                (paralyzes && apply_types(probe, view.state, target, type, false, false) == 0) || is_swallowed(view.own, target, own.id, type) ||
                ability_of(target) == Ability::LIMBER || ability_of(target) == Ability::INSOMNIA || ability_of(target) == Ability::VITAL_SPIRIT;
            if (blocked){
                continue;
            }
            turns = 100. / std::clamp(hit_chance(view.state, view.own, target, own.id), 1, 100);
            after = chance_after(target.hp, sleep ? 3 : STATUS_PARALYSIS);
        }else{
            if (ends_the_user(facts) || comes_back(view.own, target, facts) < 0){
                continue;
            }
            const Prospect found = prospect(view.state, view.own, target, own.id);
            const bool spares = facts.is(MoveEffect::FALSE_SWIPE);
            if (found.results.empty() || found.average < 1 || (found.knock_out > 0 && !spares)){
                continue;
            }
            int worst = 0;
            for (const Prospect::Result& result : found.results){
                worst = std::max(worst, result.damage);
            }
            int hp = target.hp;
            while (turns < 8 && (spares ? hp > 1 : hp > worst)){
                hp = std::max(hp - (int)found.average, 1);
                turns++;
            }
            after = chance_after(hp, target.status);
        }
        turns += BALL / std::max(after, 0.001);
        if (turns < least){
            least = turns;
            best = after;
            move = (int)slot;
        }
    }
    Action action;
    if (move >= 0){
        action.move = (uint8_t)move;
        action.target = target.id;
        action.value = best;
        action.reason = std::string(move_name(view.own.moves[(size_t)move].id)) + " makes " + name + " easier to catch: " + percent(ball.chance) + " to " + percent(best);
        return action;
    }
    action.kind = Action::THROW_BALL;
    action.item = ball.item;
    action.value = ball.chance;
    action.reason = std::string(item_name(ball.item)) + " at " + name + ": " + percent(ball.chance);
    return action;
}


//  A helper stands in front: its turn is free for the fighter that fainted.
std::optional<Action> care_for_the_fighter(const View& view, const std::vector<uint8_t>& fighters){
    if (fighters.empty() || std::find(fighters.begin(), fighters.end(), view.own.party_slot) != fighters.end() || !view.plan.hard){
        return std::nullopt;
    }
    const uint8_t slot = fighters[0];
    const Pokemon& fighter = view.party[slot];
    //  In a double battle it can stand beside the helper.
    int hp_now = fighter.hp;
    for (const Battler& other : view.state.battlers){
        if ((other.id & 1) == (view.own.id & 1) && !view.state.has_partner && other.party_slot == slot){
            hp_now = other.hp;
        }
    }
    if (hp_now <= 0){
        const std::vector<uint16_t> revives = view.revives();
        if (revives.empty() || view.revives_left() <= 0){
            return std::nullopt;
        }
        //  The ordinary one first, the potions do the rest.
        uint16_t best = revives[0];
        for (const uint16_t item : revives){
            best = item_facts(item).price < item_facts(best).price ? item : best;
        }
        return item_action(best, slot, 0.5, std::string(item_name(best)) + " for " + species_name(fighter.species));
    }
    if (view.heals_left() > 0 && hp_now * 10 < fighter.max_hp * 7){
        uint16_t best = 0;
        int most = 0;
        for (const uint16_t item : view.healing_items()){
            const int hp = std::min(healed_hp(item_facts(item), fighter.max_hp), fighter.max_hp - hp_now);
            const bool cheaper = hp == most && item_facts(item).price < item_facts(best).price;
            if (hp > most || cheaper){
                most = hp;
                best = item;
            }
        }
        if (best != 0 && most * 5 >= fighter.max_hp){
            return item_action(best, slot, 0.5, std::string(item_name(best)) + " for " + species_name(fighter.species) + " while a helper stands in front");
        }
    }
    return std::nullopt;
}

//  No move is left that hurts the enemy, only for want of PP: an Ether.
std::optional<Action> refill(const View& view, const std::vector<uint8_t>& fighters, const Battler& enemy){
    const Battler& own = view.own;
    if (!view.plan.hard || view.heals_left() <= 0 || own.embargoed || std::find(fighters.begin(), fighters.end(), own.party_slot) == fighters.end()){
        return std::nullopt;
    }
    int empty = 0;
    int best = -1;
    double most = 0;
    for (size_t slot = 0; slot < own.moves.size(); slot++){
        const BattleMove& move = own.moves[slot];
        if (move.id == 0 || move_facts(move.id).category == MoveClass::STATUS || move.id == own.disabled_move || ends_the_user(move_facts(move.id))){
            continue;
        }
        const double damage = prospect(view.state, own, enemy, move.id).average;
        if (damage <= 0){
            continue;
        }
        if (move.pp != 0){
            return std::nullopt;
        }
        empty++;
        if (damage > most){
            most = damage;
            best = (int)slot;
        }
    }
    if (best < 0){
        return std::nullopt;
    }
    const std::vector<uint16_t> items = items_of(view.state, view.bag, view.plan, view.memory, [](const ItemFacts& facts){ return facts.pp != 0; });
    if (items.empty()){
        return std::nullopt;
    }
    uint16_t item = items[0];
    for (const uint16_t other : items){
        const bool fits = item_facts(other).fills_all_moves() == (empty > 1);
        const bool fitted = item_facts(item).fills_all_moves() == (empty > 1);
        if (fits != fitted ? fits : item_facts(other).price < item_facts(item).price){
            item = other;
        }
    }
    Action action = item_action(item, own.party_slot, 0.5, std::string(item_name(item)) + ": no PP left");
    action.move = (uint8_t)best;
    return action;
}


//
//  One against one
//

class SingleChoice{
public:
    SingleChoice(const View& view, const Battler& enemy)
        : m_view(view)
        , m_enemy(enemy)
        , m_wild(view.state.kind != BattleKind::TRAINER && view.state.kind != BattleKind::LINK && view.state.kind != BattleKind::FRONTIER)
        , m_supplies(view.supplies())
        , m_fighters(fighters_of(view.plan, view.party))
        , m_enemies(enemies_of(view.state, enemy))
    {}

    Action choose();

    //  How well it would go with this one in front. "struck": the enemy moves first.
    double value_with(uint8_t slot, bool struck) const{
        const Battler front = battler_of(m_view.party[slot], m_view.own.id, slot);
        const Outlook outlook(m_view.state, members(front), m_enemies, m_supplies, m_wild);
        if (struck){
            return outlook.of_waiting(front.hp, m_supplies.heals);
        }
        double best = 0;
        for (size_t c = 0; c < outlook.plays().size(); c++){
            best = std::max(best, outlook.of_play(c));
        }
        return best;
    }

private:
    bool is_fighter(uint8_t slot) const{
        return std::find(m_fighters.begin(), m_fighters.end(), slot) != m_fighters.end();
    }
    std::vector<Battler> members(const Battler& front) const;

private:
    const View& m_view;
    const Battler& m_enemy;
    bool m_wild;
    Supplies m_supplies;
    std::vector<uint8_t> m_fighters;
    std::vector<Battler> m_enemies;
};

//  Who fights on when the one in front has fainted. A revive makes the first
//  fighter come back once, as long as a helper can stand in for that turn.
std::vector<Battler> SingleChoice::members(const Battler& front) const{
    std::vector<Battler> list{front};
    for (const uint8_t slot : m_fighters){
        if (list.size() < MOST_MEMBERS && slot != front.party_slot && is_able(m_view.party[slot])){
            list.emplace_back(battler_of(m_view.party[slot], front.id, slot));
        }
    }
    const std::vector<uint16_t> revives = m_view.revives();
    int count = 0;
    bool whole = false;
    for (const uint16_t item : revives){
        count += count_of(m_view.bag, m_view.plan, item);
        whole = whole || item_facts(item).hp == -1;
    }
    count = std::min({count, m_view.revives_left(), (int)m_view.helpers(m_fighters).size() - (is_fighter(front.party_slot) ? 0 : 1)});
    if (list.size() == 1 && count > 0 && !m_fighters.empty()){
        const uint8_t slot = is_fighter(front.party_slot) ? front.party_slot : m_fighters[0];
        Battler again = battler_of(m_view.party[slot], front.id, slot);
        again.status = 0;
        again.max_hp = std::max(again.max_hp, 1);
        again.hp = whole ? again.max_hp : std::max(again.max_hp / 2, 1);
        for (BattleMove& move : again.moves){
            move.usable = move.id != 0 && move.pp != 0;
        }
        list.emplace_back(std::move(again));
    }
    return list;
}

Action SingleChoice::choose(){
    const Battler& own = m_view.own;
    const bool may_switch = !own.trapped && !m_view.memory.cannot_switch;
    if (std::optional<Action> care = care_for_the_fighter(m_view, m_fighters)){
        return *care;
    }

    //  Perish Song: whoever stays now is gone.
    if (own.perish_count == 1 && may_switch){
        for (size_t slot = 0; slot < m_view.party.size(); slot++){
            if (is_able(m_view.party[slot]) && slot != own.party_slot){
                return switch_action(m_view.party[slot], (uint8_t)slot, 0.5, "Perish Song");
            }
        }
    }

    if (std::optional<Action> filled = refill(m_view, m_fighters, m_enemy)){
        return *filled;
    }

    Battler front = own;
    for (size_t slot = 0; slot < front.moves.size(); slot++){
        if (m_view.refused(slot)){
            front.moves[slot].usable = false;
        }
        //  The game says no only after the choice.
        const MoveFacts& facts = move_facts(front.moves[slot].id);
        if (own.taunt_turns != 0 && facts.category == MoveClass::STATUS){
            front.moves[slot].usable = false;
        }
    }
    const Outlook outlook(m_view.state, members(front), m_enemies, m_supplies, m_wild);
    const std::vector<Play>& plays = outlook.plays();
    const std::string against = species_name(m_enemy.species);

    //  A sure knock-out, with the move that hits best.
    const double danger = outlook.chance_to_faint(own.hp);
    const Play* sure = nullptr;
    double sure_cost = 0;
    for (const Play& play : plays){
        const bool comes = acts(own, true) >= 1 && (play.first >= 1 || danger <= 0);
        if (!comes || play.charges || play.prospect.hit < 95 || play.prospect.least < m_enemy.hp + (m_enemy.substitute ? m_enemy.max_hp : 0)){
            continue;
        }
        const MoveFacts& facts = move_facts(play.move);
        const double cost =
            (100 - play.prospect.hit) * 1. + (play.rests && m_enemies.size() > 1 ? 50 : 0) + (drops_own_stats(facts) && m_enemies.size() > 1 ? 10 : 0) +
            (play.back < 0 ? -play.back * m_enemy.hp * 40 / std::max(own.max_hp, 1) : 0) - (play.back > 0 && own.hp < own.max_hp ? 1 : 0) +
            (play.own_loss > 0 ? 1 : 0) + scarcity(own.moves[play.slot]) * 8 + 2. / own.moves[play.slot].pp + facts.power / 200.;
        if (sure == nullptr || cost < sure_cost){
            sure = &play;
            sure_cost = cost;
        }
    }

    //  The moves, by where they lead.
    double best_value = -1;
    const Play* best = nullptr;
    double best_score = -1;
    for (size_t c = 0; c < plays.size(); c++){
        const double value = outlook.of_play(c);
        const double score = value - scarcity(own.moves[plays[c].slot]) * (m_view.plan.save_pp ? 0.04 : 0.01);
        best_value = std::max(best_value, value);
        if (score > best_score){
            best = &plays[c];
            best_score = score;
        }
    }
    Action action;
    if (sure != nullptr){
        const double value = outlook.of_play((size_t)(sure - plays.data()));
        action = move_action(*sure, m_enemy.id, value, std::string(move_name(sure->move)) + ": knocks out " + against + " (" + describe(sure->prospect, m_enemy) + ")");
        //  Only a much better idea may come before it: to heal in front of a weak
        //  one when a strong one waits.
        if (value > 0.9 || m_enemies.size() == 1){
            return action;
        }
        action.value = value + 0.04;
    }else if (best != nullptr){
        action = move_action(*best, m_enemy.id, best_score, std::string(move_name(best->move)) + " at " + against + ": " + describe(best->prospect, m_enemy) + ", stands at " + percent(best_value));
    }else{
        action = any_move(m_view, "nothing hurts " + against);
        action.value = std::max(outlook.of_waiting(own.hp, m_supplies.heals), 0.);
    }

    //  A wild one that is too strong.
    const bool may_run = m_wild && !m_view.memory.cannot_run && !m_view.state.first_battle && run_chance(m_view.state, own, m_enemy, m_view.memory.runs) > 0;
    const double enough = is_fighter(own.party_slot) ? 0.6 : 0.85;
    if (may_run && action.value < enough && m_view.memory.runs < 6){
        return run_action(against + " is too strong (" + percent(action.value) + ")");
    }

    //  Healing.
    if (m_supplies.heals > 0 || m_view.heals_left() > 0){
        for (const uint16_t item : m_view.healing_items()){
            const ItemFacts& facts = item_facts(item);
            const int hp = std::min(own.hp + healed_hp(facts, own.max_hp), own.max_hp);
            const uint32_t cured =
                ((facts.cures & ItemFacts::CURES_SLEEP) != 0 ? STATUS_SLEEP : 0) | ((facts.cures & ItemFacts::CURES_BURN) != 0 ? STATUS_BURN : 0) |
                ((facts.cures & ItemFacts::CURES_POISON) != 0 ? STATUS_POISON | STATUS_BAD_POISON : 0) |
                ((facts.cures & ItemFacts::CURES_FREEZE) != 0 ? STATUS_FREEZE : 0) | ((facts.cures & ItemFacts::CURES_PARALYSIS) != 0 ? STATUS_PARALYSIS : 0);
            const bool cures = (own.status & cured) != 0;
            if ((hp - own.hp) * 5 < own.max_hp && !cures){
                continue;
            }
            double value = 0;
            if (cures){
                Battler well = front;
                well.status = own.status & ~(cured | ((own.status & cured & STATUS_BAD_POISON) != 0 ? 0xF00u : 0u));
                const Outlook later(m_view.state, members(well), m_enemies, m_supplies, m_wild);
                value = later.of_waiting(hp, m_supplies.heals - 1);
            }else{
                value = outlook.of_waiting(hp, m_supplies.heals - 1);
            }
            value -= m_view.heal_cost(facts.price);
            if (value > action.value){
                action = item_action(item, own.party_slot, value, std::string(item_name(item)) + ": " + std::to_string(own.hp) + " to " + std::to_string(hp) + " HP, stands at " + percent(value));
            }
        }
    }
    //  Something that only cures.
    if (own.status != 0 && m_view.heals_left() > 0){
        const uint8_t wanted =
            (own.status & STATUS_SLEEP) != 0 ? ItemFacts::CURES_SLEEP : (own.status & STATUS_FREEZE) != 0 ? ItemFacts::CURES_FREEZE :
            (own.status & STATUS_PARALYSIS) != 0 ? ItemFacts::CURES_PARALYSIS : (own.status & STATUS_BURN) != 0 ? ItemFacts::CURES_BURN : ItemFacts::CURES_POISON;
        const std::vector<uint16_t> cures = own.embargoed ? std::vector<uint16_t>{} : items_of(m_view.state, m_view.bag, m_view.plan, m_view.memory, [&](const ItemFacts& facts){
            return facts.hp == 0 && (facts.cures & wanted) != 0 && !facts.revives();
        });
        if (!cures.empty()){
            uint16_t item = cures[0];
            for (const uint16_t other : cures){
                item = item_facts(other).price < item_facts(item).price ? other : item;
            }
            Battler well = front;
            well.status = 0;
            const Outlook later(m_view.state, members(well), m_enemies, m_supplies, m_wild);
            const double value = later.of_waiting(own.hp, m_supplies.heals) - m_view.heal_cost(item_facts(item).price);
            if (value > action.value + 0.01){
                action = item_action(item, own.party_slot, value, std::string(item_name(item)) + ", stands at " + percent(value));
            }
        }
    }

    //  Getting stronger first: only when it helps clearly.
    const bool may_boost = m_view.without_progress() < 8 && action.kind == Action::MOVE && best != nullptr;
    if (may_boost && !m_wild){
        for (size_t slot = 0; slot < front.moves.size(); slot++){
            const BattleMove& move = front.moves[slot];
            Battler stronger = front;
            if (move.id == 0 || !move.usable || !set_up(stronger, move_facts(move.id))){
                continue;
            }
            const Outlook later(m_view.state, members(stronger), m_enemies, m_supplies, m_wild);
            //  It needs the turn to work.
            const double value = later.of_waiting(own.hp, m_supplies.heals) * acts(own, true) + (1 - acts(own, true)) * outlook.of_waiting(own.hp, m_supplies.heals);
            if (value > action.value + 0.02){
                action = Action{};
                action.move = (uint8_t)slot;
                action.target = own.id;
                action.value = value;
                action.reason = std::string(move_name(move.id)) + " first, stands at " + percent(value);
            }
        }
    }
    if (may_boost && m_view.plan.hard && m_view.memory.boosts < m_view.plan.max_boosts && !own.embargoed){
        for (const uint16_t item : items_of(m_view.state, m_view.bag, m_view.plan, m_view.memory, [](const ItemFacts& facts){
            return facts.hp == 0 && facts.cures == 0 && (facts.boosts & ~(ItemFacts::GUARDS_STATS | ItemFacts::BOOSTS_CRITICAL)) != 0;
        })){
            Battler stronger = front;
            if (!raise(stronger, item_facts(item).boosts, 1)){
                continue;
            }
            const Outlook later(m_view.state, members(stronger), m_enemies, m_supplies, m_wild);
            const double value = later.of_waiting(own.hp, m_supplies.heals);
            if (value > action.value + 0.02){
                action = item_action(item, own.party_slot, value, std::string(item_name(item)) + ", stands at " + percent(value));
            }
        }
    }

    //  Somebody else in front.
    if (may_switch && action.value < 0.9 && m_view.without_progress() < 12){
        for (const uint8_t slot : m_fighters){
            if (slot == own.party_slot || !is_able(m_view.party[slot])){
                continue;
            }
            const double value = value_with(slot, true) - (is_fighter(own.party_slot) ? 0.08 : 0);
            if (value > action.value){
                action = switch_action(m_view.party[slot], slot, value, "stands at " + percent(value));
            }
        }
    }
    return action;
}


//
//  Two against two: no look ahead, but nobody of our own is hit without need.
//

Action choose_in_doubles(const View& view){
    const BattleState& state = view.state;
    const Battler& own = view.own;
    const Battler* partner = state.battler(own.id ^ 2);
    if (partner != nullptr && partner->hp <= 0){
        partner = nullptr;
    }
    std::vector<const Battler*> enemies;
    for (const Battler& battler : state.battlers){
        if ((battler.id & 1) != (own.id & 1) && battler.hp > 0){
            enemies.emplace_back(&battler);
        }
    }
    if (enemies.empty()){
        return any_move(view, "nobody is there");
    }

    //  A helper: first the fighter, then away for it.
    const std::vector<uint8_t> fighters = fighters_of(view.plan, view.party);
    if (std::optional<Action> care = care_for_the_fighter(view, fighters)){
        return *care;
    }
    if (view.plan.hard && !own.trapped && !view.memory.cannot_switch && std::find(fighters.begin(), fighters.end(), own.party_slot) == fighters.end()){
        for (const uint8_t slot : fighters){
            if (is_able(view.party[slot]) && !stands_in_front(state, own.id, slot) && view.memory.going_in != (int)slot){
                return switch_action(view.party[slot], slot, 0.5, "the fighter goes in");
            }
        }
    }
    if (std::optional<Action> filled = refill(view, fighters, *enemies[0])){
        return *filled;
    }

    //  What each enemy could do to us, and all of them together.
    double expected = 0;
    std::vector<double> threat(enemies.size(), 0);
    for (size_t c = 0; c < enemies.size(); c++){
        for (const BattleMove& move : enemies[c]->moves){
            if (move.id != 0 && move.pp != 0){
                const Prospect found = prospect(state, *enemies[c], own, move.id);
                threat[c] = std::max(threat[c], found.average * acts(*enemies[c], true));
            }
        }
        expected += threat[c] * 0.6;
    }

    double best = -1000;
    Action action = any_move(view, "nothing hurts them");
    bool ends_one = false;
    for (size_t slot = 0; slot < own.moves.size(); slot++){
        const BattleMove& move = own.moves[slot];
        const MoveFacts& facts = move_facts(move.id);
        if (move.id == 0 || !move.usable || view.refused(slot) || facts.category == MoveClass::STATUS || ends_the_user(facts) || facts.is(MoveEffect::FAKE_OUT)){
            continue;
        }
        const bool all = facts.range == MoveRange::BOTH_FOES || facts.range == MoveRange::ALL_OTHERS;
        std::vector<double> scores(enemies.size(), 0);
        std::vector<double> kills(enemies.size(), 0);
        std::vector<Prospect> prospects;
        double sum = 0;
        for (size_t c = 0; c < enemies.size(); c++){
            const Battler& enemy = *enemies[c];
            const bool later = comes_first(state, own, facts, enemy, 0) < 0.5;
            Prospect found = prospect(state, own, enemy, move.id, later);
            const double weight = 1 + 0.6 * std::min(threat[c] / std::max(own.hp, 1), 1.);
            scores[c] = weight * (0.6 * found.average / std::max(enemy.hp, 1) + 0.8 * found.knock_out + 0.1 * std::min(found.average / std::max(enemy.max_hp, 1), 1.));
            kills[c] = found.knock_out;
            sum += scores[c];
            prospects.emplace_back(std::move(found));
        }
        double cost = scarcity(move) * (view.plan.save_pp ? 0.3 : 0.1);
        cost += facts.is(MoveEffect::RECHARGE) ? 0.4 : drops_own_stats(facts) ? 0.1 : 0;
        cost -= comes_back(own, *enemies[0], facts) * 0.2;
        const double factor = charges_openly(state, own, facts) ? 0.5 : takes_two_turns(facts) ? 0.7 : 1;
        if (facts.range == MoveRange::ALL_OTHERS && partner != nullptr){
            const Prospect found = prospect(state, own, *partner, move.id);
            cost += (state.has_partner ? 0.8 : 1.) * (found.average / std::max(partner->hp, 1) + found.knock_out);
        }
        for (size_t c = 0; c < enemies.size(); c++){
            const double score = (all ? sum : facts.range == MoveRange::RANDOM ? sum / (double)enemies.size() : scores[c]) * factor - cost;
            if (sum > 0 && score > best){
                best = score;
                ends_one = all ? *std::max_element(kills.begin(), kills.end()) > 0.9 : kills[c] > 0.9;
                action = Action{};
                action.move = (uint8_t)slot;
                action.target = enemies[c]->id;
                action.value = std::clamp(score, 0., 1.);
                action.reason = std::string(move_name(move.id)) + (all ? " at all, " : " at ") + species_name(enemies[c]->species) + ": " + describe(prospects[c], *enemies[c]);
            }
            if (all){
                break;
            }
        }
    }

    //  Healing: when the next turn could be the last one, and the item gives
    //  more than the turn costs.
    if (view.heals_left() > 0 && own.hp < expected * 1.3 && own.hp * 2 < own.max_hp && !(ends_one && enemies.size() == 1)){
        uint16_t item = 0;
        int most = 0;
        for (const uint16_t other : view.healing_items()){
            const int hp = std::min(healed_hp(item_facts(other), own.max_hp), own.max_hp - own.hp);
            if (hp > most || (hp == most && item != 0 && item_facts(other).price < item_facts(item).price)){
                item = other;
                most = hp;
            }
        }
        const bool counts = view.plan.hard || std::find(fighters.begin(), fighters.end(), own.party_slot) != fighters.end();
        if (item != 0 && most > expected && counts){
            return item_action(item, own.party_slot, 0.5, std::string(item_name(item)) + ": " + std::to_string(own.hp) + " HP are too few");
        }
    }
    return action;
}

}


Action choose_action(const BattleState& state, const Bag& bag, const BattlePlan& plan, const BattleMemory& memory){
    const Battler* own = state.battler(state.asked_battler);
    if (own == nullptr){
        Action action;
        action.reason = "the battle can't be read";
        return action;
    }
    const View view{state, bag, plan, memory, *own, state.parties[own->id & 3]};
    if (state.kind == BattleKind::SAFARI || state.kind == BattleKind::PAL_PARK){
        return run_action("nothing to do here");
    }

    const Battler* enemy = nullptr;
    for (const Battler& battler : state.battlers){
        if ((battler.id & 1) != (own->id & 1) && battler.hp > 0 && enemy == nullptr){
            enemy = &battler;
        }
    }
    if (enemy == nullptr){
        return any_move(view, "nobody is there");
    }

    if (state.kind == BattleKind::WILD){
        const bool shiny = enemy->shiny && plan.shiny != ShinyPolicy::LIKE_OTHERS;
        const bool wanted = std::find(plan.wanted.begin(), plan.wanted.end(), enemy->species) != plan.wanted.end();
        if (shiny || (wanted && !state.doubles)){
            const Ball ball = shiny && plan.shiny == ShinyPolicy::STOP ? Ball{} : choose_ball(view, *enemy);
            if (ball.item != 0 && !state.doubles && !state.first_battle){
                //  Not at the price of our own: heal when the next turn could end it.
                if (own->hp * 2 < own->max_hp && view.heals_left() > 0){
                    double worst = 0;
                    for (const BattleMove& move : enemy->moves){
                        worst = std::max<double>(worst, move.id == 0 ? 0 : prospect(state, *enemy, *own, move.id).most);
                    }
                    uint16_t best = 0;
                    int most = (int)worst;
                    for (const uint16_t item : view.healing_items()){
                        const int hp = healed_hp(item_facts(item), own->max_hp);
                        if (hp > most){
                            most = hp;
                            best = item;
                        }
                    }
                    if (worst >= own->hp && best != 0){
                        return item_action(best, own->party_slot, 0.5, std::string(item_name(best)) + " before the next ball");
                    }
                }
                return catch_it(view, *enemy, ball);
            }
            if (shiny){
                Action action;
                action.kind = Action::LEAVE_OPEN;
                action.reason = "a shiny " + std::string(species_name(enemy->species)) + ": the player goes on";
                return action;
            }
        }
        if (plan.wild == WildPolicy::RUN && !memory.cannot_run && !state.first_battle){
            const double chance = run_chance(state, *own, *enemy, memory.runs);
            if (chance > 0){
                //  After a few tries in vain whatever ends it at once is quicker.
                bool ends = false;
                for (const BattleMove& move : own->moves){
                    const Prospect found = move.usable && !state.doubles ? prospect(state, *own, *enemy, move.id) : Prospect{};
                    ends = ends || (found.knock_out > 0.85 && !ends_the_user(move_facts(move.id)));
                }
                if (memory.runs < 3 || !ends){
                    return run_action("the plan says so (" + percent(chance) + ")");
                }
            }
        }
    }

    if (state.doubles && state.battlers.size() > 2){
        return choose_in_doubles(view);
    }
    SingleChoice choice(view, *enemy);
    return choice.choose();
}


int choose_next_pokemon(const BattleState& state, const Bag& bag, const BattlePlan& plan, const BattleMemory& memory, uint8_t battler){
    const Battler* own = state.battler(battler);
    const std::vector<Pokemon>& party = state.parties[battler & 3];
    std::vector<uint8_t> able;
    for (size_t slot = 0; slot < party.size(); slot++){
        if (is_able(party[slot]) && !stands_in_front(state, battler, (uint8_t)slot)){
            able.emplace_back((uint8_t)slot);
        }
    }
    if (able.empty()){
        return -1;
    }
    if (own == nullptr || able.size() == 1){
        return able[0];
    }
    const std::vector<uint8_t> fighters = fighters_of(plan, party);
    std::vector<uint8_t> choices;
    for (const uint8_t slot : fighters){
        if (std::find(able.begin(), able.end(), slot) != able.end()){
            choices.emplace_back(slot);
        }
    }
    const Battler* enemy = nullptr;
    for (const Battler& other : state.battlers){
        if ((other.id & 1) != (battler & 1) && other.hp > 0 && enemy == nullptr){
            enemy = &other;
        }
    }
    if (choices.size() == 1 || (!choices.empty() && (enemy == nullptr || state.doubles))){
        return choices[0];
    }
    const View view{state, bag, plan, memory, *own, party};
    if (!choices.empty()){
        const SingleChoice choice(view, *enemy);
        int best = -1;
        double most = -1;
        for (const uint8_t slot : choices){
            const double value = choice.value_with(slot, false);
            if (value > most){
                most = value;
                best = slot;
            }
        }
        return best;
    }

    //  Only helpers: the one that lasts longest, for a revive or a last try.
    int best = able[0];
    double most = -1;
    for (const uint8_t slot : able){
        const Battler helper = battler_of(party[slot], battler, slot);
        double worst = 0;
        if (enemy != nullptr){
            for (const BattleMove& move : enemy->moves){
                worst = std::max(worst, move.id == 0 ? 0. : prospect(state, *enemy, helper, move.id).average);
            }
        }
        const double lasts = helper.hp / std::max(worst, 1.);
        if (lasts > most){
            most = lasts;
            best = slot;
        }
    }
    return best;
}


//
//  Moves to learn
//

double value_of_moves(uint16_t species, uint8_t form, const std::vector<uint16_t>& moves){
    //  How often such a type stands on the other side in the story.
    static constexpr double WEIGHTS[TYPES] = {1.0, 0.7, 1.0, 1.0, 0.9, 0.9, 0.7, 0.6, 1.0, 0, 0.6, 1.2, 0.8, 0.6, 0.8, 0.6, 0.6, 0.6};
    const std::array<uint8_t, 2> types = base_types(species, form);
    const SixStats base = base_stats(species, form);
    double sum = 0;
    for (uint8_t against = 0; against < TYPES; against++){
        double first = 0;
        double second = 0;
        for (const uint16_t move : moves){
            const MoveFacts& facts = move_facts(move);
            if (facts.category == MoveClass::STATUS || move == 0){
                continue;
            }
            double power = facts.power;
            switch ((MoveEffect)facts.effect){
            case MoveEffect::FIXED_20:              power = 15; break;
            case MoveEffect::FIXED_40:              power = 30; break;
            case MoveEffect::FIXED_LEVEL:           power = 45; break;
            case MoveEffect::HALVE_HP:              power = 45; break;
            case MoveEffect::PSYWAVE:               power = 35; break;
            case MoveEffect::ONE_HIT_KO:            power = 40; break;
            case MoveEffect::RETURN:                power = 80; break;
            case MoveEffect::MAGNITUDE:             power = 70; break;
            case MoveEffect::HIDDEN_POWER:          power = 50; break;
            case MoveEffect::WEIGHT:                power = 60; break;
            case MoveEffect::GYRO_BALL:             power = 60; break;
            case MoveEffect::MULTI_HIT:             power *= 3; break;
            case MoveEffect::HIT_TWICE:
            case MoveEffect::TWINEEDLE:             power *= 2; break;
            case MoveEffect::TRIPLE_KICK:           power = 45; break;
            case MoveEffect::RECHARGE:              power *= 0.55; break;
            case MoveEffect::EXPLOSION:             power = 10; break;
            case MoveEffect::OVERHEAT:              power *= 0.75; break;
            case MoveEffect::SUPERPOWER:            power *= 0.85; break;
            case MoveEffect::CLOSE_COMBAT:          power *= 0.95; break;
            case MoveEffect::HAMMER_ARM:            power *= 0.95; break;
            case MoveEffect::RECOIL_QUARTER:        power *= 0.9; break;
            case MoveEffect::RECOIL_THIRD:
            case MoveEffect::FLARE_BLITZ:
            case MoveEffect::VOLT_TACKLE:           power *= 0.85; break;
            case MoveEffect::DRAIN:                 power *= 1.15; break;
            case MoveEffect::THRASH:                power *= 0.7; break;
            case MoveEffect::ROLLOUT:               power = 40; break;
            case MoveEffect::FURY_CUTTER:           power = 20; break;
            case MoveEffect::DREAM_EATER:
            case MoveEffect::SNORE:
            case MoveEffect::COUNTER:
            case MoveEffect::MIRROR_COAT:
            case MoveEffect::METAL_BURST:
            case MoveEffect::BIDE:
            case MoveEffect::FOCUS_PUNCH:
            case MoveEffect::FUTURE_SIGHT:
            case MoveEffect::SPIT_UP:
            case MoveEffect::NATURAL_GIFT:
            case MoveEffect::FLING:
            case MoveEffect::LAST_RESORT:
            case MoveEffect::FAKE_OUT:              power = 0; break;
            case MoveEffect::SUCKER_PUNCH:          power *= 0.7; break;
            default:                                break;
            }
            if (takes_two_turns(facts)){
                power *= facts.is(MoveEffect::SOLAR_BEAM) || facts.is(MoveEffect::RAZOR_WIND) || facts.is(MoveEffect::SKULL_BASH) || facts.is(MoveEffect::SKY_ATTACK) ? 0.5 : 0.65;
            }
            power *= facts.accuracy == 0 ? 1 : facts.accuracy / 100.;
            power *= facts.category == MoveClass::PHYSICAL ? base[1] / 100. : base[4] / 100.;
            power *= types[0] == facts.type || types[1] == facts.type ? 1.5 : 1;
            power *= type_chart(facts.type, against) / 10.;
            power *= facts.priority > 0 ? 1.08 : 1;
            power *= facts.pp <= 5 ? 0.88 : facts.pp <= 10 ? 0.95 : 1;
            //  More than enough isn't worth twice as much.
            power = power <= 0 ? 0 : std::pow(power, 0.75);
            if (power > first){
                second = first;
                first = power;
            }else{
                second = std::max(second, power);
            }
        }
        sum += WEIGHTS[against] * (first + second * 0.08);
    }
    return sum;
}

std::vector<MoveWish> default_move_wishes(){
    enum : uint16_t{
        FLAMETHROWER = 53, HYDRO_PUMP = 56, SURF = 57, ICE_BEAM = 58, BLIZZARD = 59, BUBBLE_BEAM = 61, DRILL_PECK = 65, RAZOR_LEAF = 75,
        EARTHQUAKE = 89, FIRE_BLAST = 126, ROCK_SLIDE = 157, FLAME_WHEEL = 172, MACH_PUNCH = 183, RETURN = 216, METAL_CLAW = 232, CRUNCH = 242,
        AERIAL_ACE = 332, BRINE = 362, PLUCK = 365, CLOSE_COMBAT = 370, POISON_JAB = 398, SHADOW_CLAW = 421, FLASH_CANNON = 430,
        STONE_EDGE = 444, GRASS_KNOT = 447,
    };
    //  Those with many PP come before the strongest ones: in the League there
    //  are five battles without a Pokemon Center.
    constexpr uint16_t TURTWIG = 387;
    constexpr uint16_t CHIMCHAR = 390;
    constexpr uint16_t PIPLUP = 393;
    return {
        {TURTWIG, {EARTHQUAKE, ROCK_SLIDE, RETURN, RAZOR_LEAF, GRASS_KNOT, CRUNCH, STONE_EDGE}},
        {CHIMCHAR, {CLOSE_COMBAT, FLAMETHROWER, FLAME_WHEEL, GRASS_KNOT, EARTHQUAKE, SHADOW_CLAW, POISON_JAB, FIRE_BLAST, ROCK_SLIDE, MACH_PUNCH, RETURN}},
        {PIPLUP, {SURF, ICE_BEAM, DRILL_PECK, HYDRO_PUMP, BLIZZARD, FLASH_CANNON, PLUCK, GRASS_KNOT, AERIAL_ACE, BRINE, BUBBLE_BEAM, METAL_CLAW, RETURN}},
    };
}

MoveDecision choose_forgotten_move(uint16_t species, uint8_t form, const std::array<uint16_t, 4>& moves, uint16_t new_move, const BattlePlan& plan){
    MoveDecision decision;
    const std::string name = move_name(new_move);
    std::vector<uint16_t> wishes;
    for (const MoveWish& wish : plan.wishes){
        if (same_line(wish.species, species)){
            wishes.insert(wishes.end(), wish.moves.begin(), wish.moves.end());
        }
    }
    const auto rank = [&](uint16_t move) -> size_t {
        return (size_t)(std::find(wishes.begin(), wishes.end(), move) - wishes.begin());
    };
    for (size_t slot = 0; slot < moves.size(); slot++){
        if (moves[slot] == new_move){
            decision.reason = "knows " + name + " already";
            return decision;
        }
        if (moves[slot] == 0){
            decision.forget = (int)slot;
            decision.reason = name + " has a free place";
            return decision;
        }
    }

    //  What isn't on the list goes first: the one that is missed the least.
    const std::vector<uint16_t> now(moves.begin(), moves.end());
    const double value_now = value_of_moves(species, form, now);
    int best = -1;
    double most = -1;
    for (size_t slot = 0; slot < moves.size(); slot++){
        if (is_hidden_machine_move(moves[slot]) || rank(moves[slot]) < wishes.size()){
            continue;
        }
        std::vector<uint16_t> after = now;
        after[slot] = new_move;
        const double value = value_of_moves(species, form, after);
        if (value > most){
            most = value;
            best = (int)slot;
        }
    }
    //  All four are on it: a less important one of the same type, as Blizzard
    //  for Ice Beam, and otherwise the least important one.
    if (best < 0){
        const auto goes_before = [&](size_t slot, size_t other){
            const uint8_t type = move_facts(new_move).type;
            const bool same = move_facts(moves[slot]).type == type;
            return same != (move_facts(moves[other]).type == type) ? same : rank(moves[slot]) > rank(moves[other]);
        };
        for (size_t slot = 0; slot < moves.size(); slot++){
            if (!is_hidden_machine_move(moves[slot]) && rank(moves[slot]) > rank(new_move) && (best < 0 || goes_before(slot, (size_t)best))){
                best = (int)slot;
            }
        }
    }
    if (best < 0){
        decision.reason = name + " isn't worth any of its moves";
        return decision;
    }
    const std::string old = move_name(moves[(size_t)best]);
    if (rank(new_move) < wishes.size()){
        decision.forget = best;
        decision.reason = name + " is on the list, instead of " + old;
        return decision;
    }
    if (most > value_now * 1.03){
        decision.forget = best;
        decision.reason = name + " is better than " + old;
        return decision;
    }
    decision.reason = name + " isn't better than what it knows";
    return decision;
}


//
//  The memory of the battle
//

void remember(BattleMemory& memory, const BattleState& state, const Action& action){
    remember_turn(memory, state);
    switch (action.kind){
    case Action::USE_ITEM:{
        const ItemFacts& facts = item_facts(action.item);
        if (facts.revives()){
            memory.revives++;
        }else if (facts.hp != 0 || facts.cures != 0 || facts.pp != 0){
            memory.heals++;
        }else{
            memory.boosts++;
        }
        break;
    }
    case Action::THROW_BALL:
        memory.balls++;
        break;
    case Action::RUN_AWAY:
        memory.runs++;
        break;
    case Action::SWITCH:
        memory.going_in = action.slot;
        break;
    default:
        break;
    }
}

void remember_turn(BattleMemory& memory, const BattleState& state){
    if (memory.refused_turn != state.turn){
        memory.refused_turn = state.turn;
        memory.refused_moves = 0;
        memory.useless_items.clear();
        memory.cannot_switch = false;
        memory.going_in = -1;
    }
    int hp = 0;
    uint32_t count = 0;
    for (const uint8_t enemy : {(uint8_t)1, (uint8_t)3}){
        //  The second one of the same trainer is counted with the party.
        if (state.battler(enemy) == nullptr || (enemy == 3 && state.parties[3] == state.parties[1])){
            continue;
        }
        const std::vector<Pokemon>& party = state.parties[enemy];
        for (size_t slot = 0; slot < party.size(); slot++){
            int left = party[slot].hp;
            for (const Battler& battler : state.battlers){
                const bool same_party = battler.id == enemy || (battler.id == (enemy ^ 2) && state.parties[battler.id] == party);
                if (same_party && battler.party_slot == slot){
                    left = battler.hp;
                }
            }
            hp += left;
            count += left > 0 ? 1 : 0;
        }
    }
    //  A little less isn't progress when the enemy heals it again.
    const bool first = memory.enemy_count == 0 && memory.enemy_hp == 0;
    const bool less = count < memory.enemy_count || hp * 100 < memory.enemy_hp * 97;
    if (first || less || state.turn < memory.progress_turn){
        memory.enemy_hp = hp;
        memory.enemy_count = count;
        memory.progress_turn = state.turn;
    }
}


}
}
}
