/*  Den RNG
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  AIPlaysAll: the raid of a den from its seed, and the seed of a den from the raids of a few
 *  days in a row.
 *
 *  What the game does (facts of the game, no code of other tools is used):
 *   - A den keeps a seed of 64 bits. Each day that the date moves forward, it becomes
 *     seed + 0x82A2B175229D6A5B (modulo 2^64). That is the first number of a Xoroshiro128+
 *     that starts at (seed, 0x82A2B175229D6A5B), the same generator as below.
 *   - The raid comes from that Xoroshiro128+, in this order: EC (32 bits), a made-up Trainer
 *     ID and Secret ID (32 bits), PID (32 bits), the guaranteed IVs of 31 (a stat from 0 to 5
 *     again and again until it is one that has no 31 yet), the other IVs (0 to 31, in the
 *     order HP, Attack, Defense, Sp. Atk, Sp. Def, Speed), the ability, the gender, the
 *     nature (0 to 24), the height and the weight.
 *   - It is shiny when the PID fits the made-up IDs: (high ^ low of the PID) ^ (high ^ low of
 *     the IDs) below 16, square when 0. So whether a raid is shiny does not depend on the
 *     player.
 *   - A number from 0 to N-1 is the lowest bits of a number of 64 bits, drawn again while it
 *     is N or more (the same as Xoroshiro128Plus::nextInt()).
 *
 *  Not sure, so the search tries each way: whether the ability takes a number from 0 to 1, from
 *  0 to 2 (dens that can give the hidden ability) or none (a fixed ability), and whether the
 *  gender takes a number from 0 to 252 (a species with two genders) or none.
 *
 *  How the seed is found (worked out for this program):
 *
 *  The state of a Xoroshiro128+ after k steps is linear over GF(2) in the state it started from:
 *  every step is made of XOR, shifts and rotations. The generator of a raid starts at
 *  (x, C) with C known, so after k steps both halves are x * A_k + a_k and x * B_k + b_k: every
 *  bit of them is the XOR of some bits of x, and maybe 1. The number it gives is their sum, and
 *  only the sum is not linear, because of the carries.
 *
 *  An IV that is not guaranteed is the lowest 5 bits of such a sum: v = (a + b) mod 32. The
 *  lowest 5 bits of a and b are linear in x, and so is their XOR. Bit by bit:
 *      v_0 = a_0 ^ b_0                                 (no carry into bit 0)
 *      v_i = a_i ^ b_i ^ c_i,  c_{i+1} = majority(a_i, b_i, c_i)
 *  When the value of c_i is known, a_i ^ b_i = v_i ^ c_i is known too, and then
 *      c_{i+1} = c_i       when a_i ^ b_i = 1 (exactly one of them is 1),
 *      c_{i+1} = a_i       when a_i ^ b_i = 0 (both are the same).
 *  Both are linear in x again. So the search tries c_i = 0 and c_i = 1 (that is one more linear
 *  equation each), and every known value of n bits gives n linear equations plus n - 2 guesses
 *  (c_0 = 0 needs none, and the last carry is not needed). A guess that does not fit the
 *  equations so far is dropped at once: Gaussian elimination over GF(2) says so.
 *
 *  In the same way the guaranteed IVs (which stat got the 31: 3 bits, and the numbers that were
 *  drawn again), and the nature (5 bits, after the ability and the gender, maybe drawn again)
 *  give equations. Every way that the raid can have been made is tried: which stats were the
 *  guaranteed ones, how often a number was drawn again, how many numbers the ability and the
 *  gender took.
 *
 *  The equations of one day are linear in that day's seed only: the next day is seed + C, and an
 *  addition is not linear. So the search uses the day that says the most (fewest guaranteed IVs,
 *  exact IVs), and goes through every seed that fits its equations: about 2^(64 - bits) of them,
 *  for example 2^31 for a raid with 1 guaranteed IV and 2^34 with 2. Each of those is checked
 *  against the other days with the generator itself (a few steps until an IV does not fit), and
 *  at last against everything of its own day.
 *
 */

#ifndef PokemonAutomation_PokemonSwSh_DenRNG_H
#define PokemonAutomation_PokemonSwSh_DenRNG_H

#include <stddef.h>
#include <stdint.h>
#include <array>
#include <atomic>
#include <functional>
#include <string>
#include <vector>
#include "PokemonSwSh_OverworldRNG.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{


//  A day later, the seed of a den is this much higher.
const uint64_t DEN_DAY_STEP = XOROSHIRO_BOOT_S1;

enum class DenShinyType : uint8_t{
    NONE,
    STAR,
    SQUARE,
};

//  How many random numbers the ability takes.
enum class DenAbilityDraw : uint8_t{
    NONE,       //  A fixed ability.
    TWO,        //  The first or the second.
    THREE,      //  Also the hidden ability.
};

//  How many random numbers the gender takes.
enum class DenGenderDraw : uint8_t{
    NONE,       //  One gender or none.
    RANDOM,     //  Two genders.
};

struct DenPokemon{
    uint32_t ec;
    uint32_t trainer;   //  The made-up Trainer ID and Secret ID.
    uint32_t pid;
    DenShinyType shiny;
    OverworldIVs ivs;   //  HP, Attack, Defense, Sp. Atk, Sp. Def, Speed.
    uint8_t ability;    //  The number that was drawn: 0 if it was not.
    uint8_t gender;     //  The number that was drawn (0 to 252): 0 if it was not.
    uint8_t nature;     //  In the order of the game. See nature_from_index().
};

DenShinyType den_shiny_type(uint64_t seed);
DenPokemon generate_den_pokemon(
    uint64_t seed, uint8_t perfect_ivs,
    DenAbilityDraw ability, DenGenderDraw gender
);

//  The seed "days" days later. Negative is earlier.
inline uint64_t den_seed_after(uint64_t seed, int64_t days){
    return seed + (uint64_t)days * DEN_DAY_STEP;
}


//  What was seen of the raid of one day.
struct DenDay{
    uint8_t perfect_ivs = 1;                                //  1 to 5.
    std::array<ObservedShiny::Range, 6> ivs = {{{0, 31}, {0, 31}, {0, 31}, {0, 31}, {0, 31}, {0, 31}}};
    uint32_t natures = (1u << 25) - 1;                      //  Bit n: nature n can be it.
    std::vector<DenAbilityDraw> abilities = {DenAbilityDraw::NONE, DenAbilityDraw::TWO, DenAbilityDraw::THREE};
    std::vector<DenGenderDraw> genders = {DenGenderDraw::NONE, DenGenderDraw::RANDOM};
};

//  Whether the raid of this seed can be what was seen.
bool den_day_fits(uint64_t seed, const DenDay& day);

//  How much the IVs and the nature of a day say, in bits. With 64 or more over all days there
//  is mostly one seed that fits.
double den_day_bits(const DenDay& day);


struct DenSearchPlan{
    size_t base_day = 0;            //  The day whose equations are used.
    double base_bits = 0;           //  What its equations say.
    double candidates_log2 = 64;    //  About 2^this seeds are checked against the other days.
    double total_bits = 0;          //  What all days say together.
    double coverage = 0;            //  The part of the ways to make the raid that are tried.
};
DenSearchPlan plan_den_search(const std::vector<DenDay>& days);


//  Runs function(0) to function(count - 1), on more threads if it can. Returns when all are done.
using DenParallelFor = std::function<void(const std::function<void(size_t)>& function, size_t count)>;

struct DenSearchOptions{
    //  Only for the tests: bits of the seed of the base day that are known already.
    uint64_t known_mask = 0;
    uint64_t known_value = 0;
};

struct DenSearchResult{
    std::vector<uint64_t> seeds;    //  The seeds of the first day that fit all days.
    double checked = 0;             //  How many seeds were checked against all days.
    bool stopped = false;           //  "stop" was set: not every seed was checked.
};

//  "days" are in a row, one day apart. "progress" gets the part that is done, from 0 to 1.
//  With "stop" set it ends early. When the days say enough to be almost sure (72 bits), it
//  ends at the first seed it finds.
DenSearchResult find_den_seeds(
    const std::vector<DenDay>& days,
    const DenParallelFor& parallel_for,
    const std::function<void(double)>& progress,
    const std::atomic<bool>* stop,
    const DenSearchOptions& options = {}
);


//  The raid "days" days after a seed.
struct DenShinyDay{
    uint64_t days;
    DenShinyType shiny;
    DenPokemon pokemon;
};
//  The first "max_results" raids from 1 to "max_days" days after "seed" for which "is_wanted"
//  is true, only shiny ones if "shiny_needed". The Pokemon is made with these guaranteed IVs,
//  ability and gender.
std::vector<DenShinyDay> find_den_shinies(
    uint64_t seed, uint64_t max_days, size_t max_results,
    uint8_t perfect_ivs, DenAbilityDraw ability, DenGenderDraw gender, bool shiny_needed,
    const std::function<bool(const DenShinyDay&)>& is_wanted
);


std::string den_ivs_to_string(const OverworldIVs& ivs);



}
}
}
#endif
