/*  Overworld RNG
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  AIPlaysAll: how the game turns its RNG state into a wild Pokemon that stands in the overworld.
 */

#ifndef PokemonAutomation_PokemonSwSh_OverworldRNG_H
#define PokemonAutomation_PokemonSwSh_OverworldRNG_H

#include <stddef.h>
#include <stdint.h>
#include <array>
#include <functional>
#include <optional>
#include <string>
#include <vector>
#include "Pokemon/Pokemon_NatureChecker.h"
#include "Pokemon/Pokemon_Xoroshiro128Plus.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{

using namespace Pokemon;


//  state[1] when the game starts. state[0] is random then.
const uint64_t XOROSHIRO_BOOT_S1 = 0x82a2b175229d6a5b;

//  Rain and thunderstorms are left out: they keep using random numbers while the menu closes.
enum class OverworldWeather{
    CLEAR,
    OVERCAST,
    FOG,
    SUN,
    SNOW,
    SNOWSTORM,
    SANDSTORM,
};

enum class PokemonMark{
    NONE,
    RARE,
    PERSONALITY,
    UNCOMMON,
    WEATHER,
    TIME,
};

//  Pokemon that always stand in the same place ("strong spawns").
struct FixedSpawn{
    bool gender_is_fixed;
    bool ability_is_fixed;
    uint8_t perfect_ivs;
};

struct TrainerLuck{
    //  Trainer ID XOR Secret ID, both 16 bits. The lowest 4 bits make no difference
    //  between shiny and not shiny.
    uint16_t shiny_value;
    bool shiny_charm;
    bool mark_charm;
};

//  In the order of the game: HP, Attack, Defense, Sp. Atk, Sp. Def, Speed.
using OverworldIVs = std::array<uint8_t, 6>;

struct OverworldPokemon{
    bool shiny;
    bool male;          //  Only for a species with both genders.
    uint8_t nature;     //  In the order of the game. See nature_from_index().
    uint8_t ability;    //  1 or 2. 0 if the ability is fixed.
    uint32_t seed;
    uint32_t ec;
    uint32_t pid;
    OverworldIVs ivs;
    PokemonMark mark;
    uint8_t personality;    //  0 - 27 for a personality mark.
};

NatureCheckerValue nature_from_index(uint8_t nature);
std::string to_string(const OverworldPokemon& pokemon);


//  Moves the state to where it is when the menu is closed.
//  "holding_direction": the left stick is held while the menu closes.
void advance_menu_close(
    Xoroshiro128Plus& rng,
    size_t num_npcs, OverworldWeather weather, bool holding_direction
);

//  EC, PID and IVs follow from a seed of 32 bits.
void generate_from_seed(
    OverworldPokemon& pokemon,
    uint32_t seed, bool shiny, uint16_t shiny_value, uint8_t perfect_ivs
);

//  The Pokemon that appears if it is made at this state. Leaves the state as it is afterwards.
//  The first Pokemon of the party has no ability that changes this (Orbeetle has none).
OverworldPokemon generate_fixed_spawn(
    Xoroshiro128Plus& rng,
    const FixedSpawn& spawn, const TrainerLuck& luck, OverworldWeather weather
);


//  Often a few states in a row give the same Pokemon, because the game skips numbers that are too
//  high. The one in the middle still works if there is one advance more or less than expected.
struct FixedSpawnTarget{
    size_t first_advances;
    size_t last_advances;
    OverworldPokemon pokemon;

    size_t middle_advances() const{ return first_advances + (last_advances - first_advances) / 2; }
};
struct FixedSpawnSearch{
    FixedSpawn spawn;
    TrainerLuck luck;
    OverworldWeather weather;
    size_t num_npcs;
    bool holding_direction;
    //  Random numbers that are used between closing the menu and the Pokemon.
    size_t extra_advances;
};

//  The first states that are min_advances to max_advances from this one and that give a wanted
//  Pokemon when the menu is closed there.
std::optional<FixedSpawnTarget> find_fixed_spawn(
    const Xoroshiro128PlusState& state,
    size_t min_advances, size_t max_advances,
    const FixedSpawnSearch& search,
    const std::function<bool(const OverworldPokemon&)>& is_wanted
);


//  AIPlaysAll: how often, per advance, another Pokemon starts (advances in a row often give the
//  same one), and how often another shiny one. Measured by walking "advances" advances from a
//  fixed state: they depend on the spawn, the charms, the NPCs and the weather.
struct FixedSpawnRates{
    double pokemon;
    double shiny;
};
FixedSpawnRates measure_fixed_spawn_rates(const FixedSpawnSearch& search, size_t advances);

//  About how many advances the first wanted Pokemon is away from a state, on average.
//  "chance": the part of the Pokemon (or of the shiny ones) that is wanted.
double average_advances_to_target(const FixedSpawnRates& rates, bool shiny_needed, double chance);

//  The chance that the first wanted Pokemon is at most "max_advances" away.
double chance_within_advances(double average, double max_advances);

//  The Max Advances (at most "max_value") with which the target takes the least time on average,
//  when every attempt also costs "overhead" advances (starting the game, reading the state). An
//  attempt only advances when the target is close enough, so restarting is often quicker than
//  advancing. Also gives the advances that it takes in all, on average, overhead included.
size_t best_max_advances(double average, double overhead, double max_value, double& total);
//  What that takes with a Max Advances of "value".
double total_advances_to_target(double average, double overhead, double value);


//  After the game was started only state[0] is unknown, so about 64 attack animations are enough.
//  "animations" (true = special) are consecutive, and the first one was at most
//  max_first_advance advances after the start of the game.
//  Returns the states after the last animation that fit, at most max_results.
std::vector<Xoroshiro128PlusState> find_states_since_boot(
    const std::vector<bool>& animations,
    size_t max_first_advance, size_t max_results
);

//  How many animations find_states_since_boot() needs before it is worth calling it.
//  With this many, a state fits by chance in about 1 of 2^confirmations cases.
size_t animations_needed_since_boot(size_t max_first_advance, size_t confirmations);

//  The state one advance earlier.
Xoroshiro128PlusState previous_state(const Xoroshiro128PlusState& state);


struct ObservedShiny{
    struct Range{
        uint8_t min;
        uint8_t max;
    };

    FixedSpawn spawn;               //  Other wild Pokemon are like an ordinary fixed spawn.
    std::optional<bool> male;       //  Unknown for a species with one gender or none.
    uint8_t nature;
    std::optional<uint8_t> ability; //  1 or 2
    std::array<Range, 6> ivs;
};

struct ShinyValueMatch{
    uint16_t shiny_value;   //  The lowest 4 bits are 0.
    size_t advances_ago;
};
struct ShinyValueSearch{
    bool reached_boot;
    size_t advances;        //  How far back it looked. Since the start of the game if it reached that.
    std::vector<ShinyValueMatch> matches;
};

//  Goes back from the state at which the game is now to when a shiny was made, and returns
//  each shiny value that made it shiny.
//  "max_advances_since_boot" leaves out what is later than that, if the start of the game is reached.
ShinyValueSearch find_shiny_values(
    const Xoroshiro128PlusState& now,
    const ObservedShiny& shiny,
    size_t max_advances,
    size_t max_advances_since_boot
);



}
}
}
#endif
