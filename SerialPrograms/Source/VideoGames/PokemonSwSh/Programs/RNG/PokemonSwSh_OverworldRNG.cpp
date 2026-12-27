/*  Overworld RNG
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  AIPlaysAll: how the game turns its RNG state into a wild Pokemon that stands in the overworld.
 *
 *  All random numbers come from one Xoroshiro128+. Every number that is used moves it by one
 *  advance. A number from 0 to N-1 is made by keeping the lowest bits and trying again if it is
 *  too high, so it can cost more than one advance.
 */

#include <bit>
#include <cmath>
#include <limits>
#include "Common/Cpp/PrettyPrint.h"
#include "PokemonSwSh_OverworldRNG.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{


namespace{

//  A shiny Pokemon has (PID high) XOR (PID low) XOR (shiny value) below this.
const uint16_t SHINY_LIMIT = 16;

const uint8_t NOT_SET = 0xff;

uint16_t xor_halves(uint32_t value){
    return (uint16_t)((value >> 16) ^ (value & 0xffff));
}

bool weather_gives_mark(OverworldWeather weather){
    return weather != OverworldWeather::CLEAR;
}

PokemonMark generate_mark(
    uint8_t& personality,
    Xoroshiro128Plus& rng, bool mark_charm, OverworldWeather weather
){
    const size_t rolls = mark_charm ? 3 : 1;
    for (size_t c = 0; c < rolls; c++){
        uint64_t rare = rng.nextInt(1000);
        uint64_t personal = rng.nextInt(100);
        uint64_t uncommon = rng.nextInt(50);
        uint64_t in_weather = rng.nextInt(50);
        uint64_t in_time = rng.nextInt(50);
        rng.nextInt(25);    //  The mark for fishing.

        if (rare == 0){
            return PokemonMark::RARE;
        }
        if (personal == 0){
            personality = (uint8_t)rng.nextInt(28);
            return PokemonMark::PERSONALITY;
        }
        if (uncommon == 0){
            return PokemonMark::UNCOMMON;
        }
        if (in_weather == 0 && weather_gives_mark(weather)){
            return PokemonMark::WEATHER;
        }
        if (in_time == 0){
            return PokemonMark::TIME;
        }
    }
    return PokemonMark::NONE;
}

//  The states of the game after it was started depend on state[0] with XOR only.
//  Bit b of "from_s0" is the last bit that state[0] = 2^b gives, "constant" the one of state[1].
struct BootEquation{
    uint64_t from_s0;
    bool constant;
};
std::vector<BootEquation> boot_equations(size_t advances){
    std::vector<BootEquation> ret(advances, BootEquation{0, false});
    for (size_t bit = 0; bit < 64; bit++){
        Xoroshiro128Plus rng((uint64_t)1 << bit, 0);
        for (size_t c = 0; c < advances; c++){
            ret[c].from_s0 |= (rng.next() & 1) << bit;
        }
    }
    Xoroshiro128Plus rng(0, XOROSHIRO_BOOT_S1);
    for (size_t c = 0; c < advances; c++){
        ret[c].constant = (rng.next() & 1) != 0;
    }
    return ret;
}

//  Every state[0] that gives these animations if the first one is at equations[0].
std::vector<uint64_t> solve_boot_state(
    const BootEquation* equations, const std::vector<bool>& animations
){
    //  rows[b] is the equation that has b as its highest bit.
    std::array<uint64_t, 64> rows{};
    std::array<bool, 64> values{};
    for (size_t c = 0; c < animations.size(); c++){
        uint64_t row = equations[c].from_s0;
        bool value = animations[c] != equations[c].constant;
        while (row != 0){
            int bit = 63 - std::countl_zero(row);
            if (rows[bit] == 0){
                rows[bit] = row;
                values[bit] = value;
                break;
            }
            row ^= rows[bit];
            value = value != values[bit];
        }
        if (row == 0 && value){
            return {};
        }
    }

    //  From the lowest bit up: a bit follows from the lower ones, or it can be both.
    std::vector<uint64_t> solutions{0};
    for (int bit = 0; bit < 64; bit++){
        const uint64_t mask = (uint64_t)1 << bit;
        if (rows[bit] == 0){
            const size_t count = solutions.size();
            if (count >= 256){
                return {};
            }
            for (size_t c = 0; c < count; c++){
                solutions.emplace_back(solutions[c] | mask);
            }
            continue;
        }
        for (uint64_t& solution : solutions){
            bool lower = (std::popcount(rows[bit] & (mask - 1) & solution) & 1) != 0;
            if (lower != values[bit]){
                solution |= mask;
            }
        }
    }
    return solutions;
}

bool matches_ivs(const OverworldIVs& ivs, const std::array<ObservedShiny::Range, 6>& ranges){
    for (size_t c = 0; c < ivs.size(); c++){
        if (ivs[c] < ranges[c].min || ivs[c] > ranges[c].max){
            return false;
        }
    }
    return true;
}

}



NatureCheckerValue nature_from_index(uint8_t nature){
    static const std::array<NatureCheckerValue, 25> NATURES{
        NatureCheckerValue::Hardy,
        NatureCheckerValue::Lonely,
        NatureCheckerValue::Brave,
        NatureCheckerValue::Adamant,
        NatureCheckerValue::Naughty,
        NatureCheckerValue::Bold,
        NatureCheckerValue::Docile,
        NatureCheckerValue::Relaxed,
        NatureCheckerValue::Impish,
        NatureCheckerValue::Lax,
        NatureCheckerValue::Timid,
        NatureCheckerValue::Hasty,
        NatureCheckerValue::Serious,
        NatureCheckerValue::Jolly,
        NatureCheckerValue::Naive,
        NatureCheckerValue::Modest,
        NatureCheckerValue::Mild,
        NatureCheckerValue::Quiet,
        NatureCheckerValue::Bashful,
        NatureCheckerValue::Rash,
        NatureCheckerValue::Calm,
        NatureCheckerValue::Gentle,
        NatureCheckerValue::Sassy,
        NatureCheckerValue::Careful,
        NatureCheckerValue::Quirky,
    };
    return nature < NATURES.size() ? NATURES[nature] : NatureCheckerValue::UnableToDetect;
}

std::string to_string(const OverworldPokemon& pokemon){
    std::string str = pokemon.shiny ? "shiny, " : "not shiny, ";
    str += NATURE_CHECKER_VALUE_STRINGS().get_string(nature_from_index(pokemon.nature));
    str += ", IVs ";
    for (size_t c = 0; c < pokemon.ivs.size(); c++){
        if (c != 0){
            str += "/";
        }
        str += std::to_string(pokemon.ivs[c]);
    }
    switch (pokemon.mark){
    case PokemonMark::NONE:
        break;
    case PokemonMark::RARE:
        str += ", Rare Mark";
        break;
    case PokemonMark::PERSONALITY:
        str += ", personality mark";
        break;
    case PokemonMark::UNCOMMON:
        str += ", Uncommon Mark";
        break;
    case PokemonMark::WEATHER:
        str += ", weather mark";
        break;
    case PokemonMark::TIME:
        str += ", time mark";
        break;
    }
    return str;
}


void advance_menu_close(
    Xoroshiro128Plus& rng,
    size_t num_npcs, OverworldWeather weather, bool holding_direction
){
    for (size_t c = 0; c < num_npcs; c++){
        rng.nextInt(91);
    }
    if (holding_direction){
        return;
    }
    switch (weather){
    case OverworldWeather::CLEAR:
    case OverworldWeather::OVERCAST:
    case OverworldWeather::FOG:
        rng.nextInt(2);
        break;
    case OverworldWeather::SUN:
    case OverworldWeather::SNOW:
    case OverworldWeather::SNOWSTORM:
    case OverworldWeather::SANDSTORM:
        break;
    }
    rng.nextInt(61);
}


void generate_from_seed(
    OverworldPokemon& pokemon,
    uint32_t seed, bool shiny, uint16_t shiny_value, uint8_t perfect_ivs
){
    Xoroshiro128Plus rng(seed, XOROSHIRO_BOOT_S1);
    pokemon.seed = seed;
    pokemon.ec = (uint32_t)rng.next();
    uint32_t pid = (uint32_t)rng.next();

    const bool pid_is_shiny = (xor_halves(pid) ^ shiny_value) < SHINY_LIMIT;
    if (shiny && !pid_is_shiny){
        uint32_t low = pid & 0xffff;
        pid = ((shiny_value ^ low) << 16) | low;
    }
    if (!shiny && pid_is_shiny){
        pid ^= 0x10000000;
    }
    pokemon.pid = pid;

    pokemon.ivs.fill(NOT_SET);
    for (uint8_t c = 0; c < perfect_ivs; c++){
        size_t stat;
        do{
            stat = (size_t)rng.nextInt(6);
        }while (pokemon.ivs[stat] != NOT_SET);
        pokemon.ivs[stat] = 31;
    }
    for (uint8_t& iv : pokemon.ivs){
        if (iv == NOT_SET){
            iv = (uint8_t)rng.nextInt(32);
        }
    }
}


OverworldPokemon generate_fixed_spawn(
    Xoroshiro128Plus& rng,
    const FixedSpawn& spawn, const TrainerLuck& luck, OverworldWeather weather
){
    OverworldPokemon ret{};

    //  Whether the ability of the first Pokemon of the party does something.
    rng.nextInt(100);

    const size_t rolls = luck.shiny_charm ? 3 : 1;
    for (size_t c = 0; c < rolls && !ret.shiny; c++){
        ret.shiny = (xor_halves((uint32_t)rng.next()) ^ luck.shiny_value) < SHINY_LIMIT;
    }
    if (!spawn.gender_is_fixed){
        ret.male = rng.nextInt(2) == 1;
    }
    ret.nature = (uint8_t)rng.nextInt(25);
    if (!spawn.ability_is_fixed){
        ret.ability = rng.nextInt(2) == 1 ? 1 : 2;
    }
    uint32_t seed = (uint32_t)rng.next();
    generate_from_seed(ret, seed, ret.shiny, luck.shiny_value, spawn.perfect_ivs);
    ret.mark = generate_mark(ret.personality, rng, luck.mark_charm, weather);
    return ret;
}


std::optional<FixedSpawnTarget> find_fixed_spawn(
    const Xoroshiro128PlusState& state,
    size_t min_advances, size_t max_advances,
    const FixedSpawnSearch& search,
    const std::function<bool(const OverworldPokemon&)>& is_wanted
){
    std::optional<FixedSpawnTarget> ret;
    Xoroshiro128Plus current(state);
    for (size_t advances = 0; advances <= max_advances; advances++){
        if (advances >= min_advances){
            Xoroshiro128Plus rng(current);
            advance_menu_close(rng, search.num_npcs, search.weather, search.holding_direction);
            for (size_t c = 0; c < search.extra_advances; c++){
                rng.next();
            }
            OverworldPokemon pokemon = generate_fixed_spawn(rng, search.spawn, search.luck, search.weather);
            const bool wanted = is_wanted(pokemon);
            if (!ret.has_value()){
                if (wanted){
                    ret = FixedSpawnTarget{advances, advances, pokemon};
                }
            }else if (wanted && pokemon.pid == ret->pokemon.pid && pokemon.nature == ret->pokemon.nature){
                ret->last_advances = advances;
            }else{
                break;
            }
        }
        current.next();
    }
    return ret;
}


FixedSpawnRates measure_fixed_spawn_rates(const FixedSpawnSearch& search, size_t advances){
    //  Any state will do: the rates are the same everywhere.
    Xoroshiro128Plus current(0x9f3c2d6e5a1b4870, XOROSHIRO_BOOT_S1);
    size_t pokemon = 0;
    size_t shiny = 0;
    std::optional<OverworldPokemon> previous;
    for (size_t c = 0; c < advances; c++){
        Xoroshiro128Plus rng(current);
        advance_menu_close(rng, search.num_npcs, search.weather, search.holding_direction);
        for (size_t i = 0; i < search.extra_advances; i++){
            rng.next();
        }
        const OverworldPokemon now = generate_fixed_spawn(rng, search.spawn, search.luck, search.weather);
        const bool same = previous.has_value() &&
            previous->pid == now.pid && previous->ec == now.ec &&
            previous->nature == now.nature && previous->mark == now.mark;
        if (!same){
            pokemon++;
            if (now.shiny){
                shiny++;
            }
        }
        previous = now;
        current.next();
    }
    const double total = (double)std::max<size_t>(advances, 1);
    FixedSpawnRates ret{(double)pokemon / total, (double)shiny / total};
    if (shiny == 0){
        //  Too few advances to see one: 16 shiny values of 65536.
        ret.shiny = ret.pokemon / 4096;
    }
    return ret;
}

double average_advances_to_target(const FixedSpawnRates& rates, bool shiny_needed, double chance){
    const double rate = (shiny_needed ? rates.shiny : rates.pokemon) * chance;
    return rate > 0 ? 1 / rate : std::numeric_limits<double>::infinity();
}

double chance_within_advances(double average, double max_advances){
    if (!(average > 0) || std::isinf(average)){
        return 0;
    }
    return 1 - std::exp(-max_advances / average);
}

double total_advances_to_target(double average, double overhead, double value){
    //  An attempt reads the state, and only advances if the target is at most "value" away: it
    //  costs the overhead plus that distance. It works with the chance q.
    if (!(average > 0) || std::isinf(average)){
        return std::numeric_limits<double>::infinity();
    }
    const double beyond = std::exp(-value / average);
    const double q = 1 - beyond;
    if (q <= 0){
        return std::numeric_limits<double>::infinity();
    }
    return (overhead + average * q - value * beyond) / q;
}

size_t best_max_advances(double average, double overhead, double max_value, double& total){
    size_t best = 100;
    total = std::numeric_limits<double>::infinity();
    for (double value = 100; value <= max_value; value *= 1.02){
        const double cost = total_advances_to_target(average, overhead, value);
        if (cost < total){
            total = cost;
            best = (size_t)value;
        }
    }
    return best;
}


std::vector<Xoroshiro128PlusState> find_states_since_boot(
    const std::vector<bool>& animations,
    size_t max_first_advance, size_t max_results
){
    std::vector<Xoroshiro128PlusState> ret;
    const std::vector<BootEquation> equations = boot_equations(max_first_advance + animations.size());
    for (size_t first = 0; first <= max_first_advance; first++){
        for (uint64_t s0 : solve_boot_state(equations.data() + first, animations)){
            if (ret.size() >= max_results){
                return ret;
            }
            Xoroshiro128Plus rng(s0, XOROSHIRO_BOOT_S1);
            for (size_t c = 0; c < first + animations.size(); c++){
                rng.next();
            }
            ret.emplace_back(rng.state);
        }
    }
    return ret;
}
size_t animations_needed_since_boot(size_t max_first_advance, size_t confirmations){
    return 64 + (size_t)std::bit_width(max_first_advance) + confirmations;
}


Xoroshiro128PlusState previous_state(const Xoroshiro128PlusState& state){
    //  The other way round of Xoroshiro128Plus::next().
    uint64_t mixed = std::rotr(state.s1, 37);
    uint64_t s0 = std::rotr(state.s0 ^ mixed ^ (mixed << 16), 24);
    return Xoroshiro128PlusState(s0, s0 ^ mixed);
}


ShinyValueSearch find_shiny_values(
    const Xoroshiro128PlusState& now,
    const ObservedShiny& shiny,
    size_t max_advances,
    size_t max_advances_since_boot
){
    ShinyValueSearch ret{false, 0, {}};
    Xoroshiro128PlusState state = now;
    while (ret.advances < max_advances && state.s1 != XOROSHIRO_BOOT_S1){
        state = previous_state(state);
        ret.advances++;
    }
    ret.reached_boot = state.s1 == XOROSHIRO_BOOT_S1;

    const size_t end = ret.reached_boot
        ? std::min(ret.advances, max_advances_since_boot)
        : ret.advances;

    Xoroshiro128Plus current(state);
    for (size_t advance = 0; advance < end; advance++, current.next()){
        Xoroshiro128Plus rng(current);

        //  Only the roll that made it shiny says something about the shiny value.
        uint16_t shiny_value = xor_halves((uint32_t)rng.next()) & 0xfff0;
        if (!shiny.spawn.gender_is_fixed){
            bool male = rng.nextInt(2) == 1;
            if (shiny.male.has_value() && shiny.male.value() != male){
                continue;
            }
        }
        if (rng.nextInt(25) != shiny.nature){
            continue;
        }
        if (!shiny.spawn.ability_is_fixed){
            uint8_t ability = rng.nextInt(2) == 1 ? 1 : 2;
            if (shiny.ability.has_value() && shiny.ability.value() != ability){
                continue;
            }
        }

        //  A Pokemon that can hold an item in the wild uses one more number, others do not.
        for (bool can_hold_item : {false, true}){
            Xoroshiro128Plus last(rng);
            if (can_hold_item){
                last.nextInt(100);
            }
            OverworldPokemon pokemon{};
            generate_from_seed(pokemon, (uint32_t)last.next(), true, shiny_value, shiny.spawn.perfect_ivs);
            if (!matches_ivs(pokemon.ivs, shiny.ivs)){
                continue;
            }
            ret.matches.emplace_back(ShinyValueMatch{shiny_value, ret.advances - advance});
            break;
        }
    }
    return ret;
}


}
}
}
