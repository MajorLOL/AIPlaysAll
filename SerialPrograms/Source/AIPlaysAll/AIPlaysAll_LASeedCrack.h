/*  AIPlaysAll Legends: Arceus: the group seed of a spot without a modded Switch
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  What a spot will make follows from its group seed (AIPlaysAll_LASpawns.h).
 *  The game does not show it, but two Pokemon that came from the spot one
 *  after the other tell it: their IVs, ability, gender, nature and sizes are
 *  made from their "fixed seed", which comes from the group seed. The IVs and
 *  the ability are read in another game after Pokemon HOME (Legends: Arceus
 *  only shows effort levels); the rest is on the summary in Legends: Arceus.
 *  The way of doing it is that of pla-reverse-gui by Lincoln-LM
 *  (https://github.com/Lincoln-LM/pla-reverse-gui, its wiki "Usage Guide");
 *  that tool is GPL-3.0 and its code is not used: this is written new.
 *
 *  1. The fixed seed of each Pokemon. Xoroshiro128+ adds two halves that are
 *     each a linear function (over the bits) of the seed. The lowest bits of
 *     a sum only depend on the lowest bits of the halves and the carries
 *     between them, so the low 5 bits of the six IVs and of the nature, and
 *     the lowest bit of the ability, are linear equations once the carries
 *     are known. A search over the carries leaves about 2^28 seeds, each of
 *     which is made into a Pokemon and compared (gender, nature, sizes).
 *  2. The generator seed of each fixed seed of the first Pokemon. The fixed
 *     seed is the second number of Xoroshiro128+ from the generator seed: the
 *     same kind of sum A + B, now of all 64 bits. With x = A ^ B the carry
 *     into a bit only depends on x and A of the bit below, so each bit is a
 *     linear equation once x of the bit below is known; a search tries both
 *     values of an x bit that is still open (about a quarter of a second for
 *     one fixed seed on one core).
 *  3. The group seed is the generator seed minus 0x82A2B175229D6A5B. From it
 *     the second Pokemon is made and looked up among its fixed seeds.
 *
 *  The sizes: height = average height * (0.8 + 0.4 * scalar / 255), weight =
 *  average weight * the same for the height * the same for the weight (from
 *  PKHeX's PA8, as a fact of the game). The averages come from PokeAPI
 *  (https://github.com/PokeAPI/pokeapi, BSD 3-Clause). The game is taken to
 *  round what it shows to the nearest, as other tools take it (half of its
 *  last digit on either side, and a little for its own arithmetic); when that
 *  is not sure, a shown value lets everything within one of its last digit.
 *
 *  Experimental: checked with Pokemon made by AIPlaysAll's own generator, not
 *  with Pokemon of a real game yet.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_LASeedCrack_H
#define PokemonAutomation_AIPlaysAll_LASeedCrack_H

#include <stddef.h>
#include <stdint.h>
#include <atomic>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace PokemonAutomation{
    class PanelDescriptor;
    class UnitTestDatabase;
namespace AIPlaysAll{
namespace LegendsArceus{


//  ---- The species

struct SpeciesSize{
    const char* slug;           //  "bidoof", "growlithe-hisui"
    uint16_t height_cm;         //  the average
    uint16_t weight_hg;         //  in 100 g
    uint8_t gender_ratio;       //  0 male only, 254 female only, 255 none; else female when the roll + 1 is less
};
//  Null when not known. "Growlithe (Hisuian)", "growlithe hisui" and
//  "growlithe-hisui" are the same.
const SpeciesSize* find_species(const std::string& name);


//  ---- The sizes

//  What a shown height or weight allows: "1'6"" or "0.46" (m) for a height,
//  "35.0" (lbs or kg) for a weight. False when it can't be read. The game is
//  taken to round to the nearest (inches, 0.1 lbs, 0.01 m, 0.1 kg), as other
//  tools for this game do; "sure_of_rounding" false allows one whole step
//  either way, which finds more seeds and takes longer.
bool shown_height_cm(const std::string& text, bool imperial, double& min_cm, double& max_cm, bool sure_of_rounding = true);
bool shown_weight_hg(const std::string& text, bool imperial, double& min_hg, double& max_hg, bool sure_of_rounding = true);

struct SizeMeasurement{
    const SpeciesSize* species = nullptr;
    double min_height_cm = 0;
    double max_height_cm = 0;
    double min_weight_hg = 0;
    double max_weight_hg = 0;
};
//  65536 flags, at height scalar * 256 + weight scalar: those that give all
//  the measurements (of the Pokemon and of what it evolved into).
std::vector<uint8_t> possible_sizes(const std::vector<SizeMeasurement>& measurements);
size_t count_sizes(const std::vector<uint8_t>& sizes);


//  ---- One Pokemon

enum class SeenGender{
    MALE,
    FEMALE,
    NONE,
};

struct SeenPokemon{
    uint8_t rolls = 1;          //  shiny rolls of its species (research, Shiny Charm); it was not shiny
    int ivs[6] = {};            //  HP, Atk, Def, SpA, SpD, Spe, exact
    int ability = 0;            //  0 the first, 1 the second
    SeenGender gender = SeenGender::NONE;
    uint8_t gender_ratio = 255;
    int nature = 0;             //  0 to 24, the usual order
    std::vector<uint8_t> sizes; //  possible_sizes(); empty: any
};

//  "31 20 3 15 0 27" (spaces, commas or slashes): six IVs from 0 to 31.
bool parse_exact_ivs(const std::string& text, int ivs[6]);

//  "0,46 m", "35.0 lbs." or "1,460.0" -> "0.46", "35.0" and "1460.0", for
//  shown_height_cm and shown_weight_hg: a decimal comma, a comma between
//  thousands next to a decimal point, and a unit after the number.
std::string clean_shown_number(const std::string& text);

//  0: it makes this Pokemon. Otherwise why not (for the log).
const char* fixed_seed_misfit(uint64_t fixed_seed, const SeenPokemon& seen);

struct SearchControl{
    size_t threads = 0;                             //  0: as many as the computer has
    std::function<void(double)> progress;          //  0 to 1, may be empty; from any thread
    const std::atomic<bool>* stop = nullptr;
};

//  All fixed seeds of this Pokemon. "complete" false: stopped early.
std::vector<uint64_t> find_fixed_seeds(const SeenPokemon& seen, const SearchControl& control, bool* complete = nullptr);

//  All generator seeds whose second number is this fixed seed.
std::vector<uint64_t> generator_seeds_of(uint64_t fixed_seed);
//  The same by trying every seed of a part (for the tests).
uint64_t fixed_seed_of(uint64_t generator_seed);


//  ---- The group seed

enum class SpotSize{
    //  One at a time: the second Pokemon came when the first was gone.
    ONE_AT_A_TIME,
    //  More at a time: after the first ones, one was made to leave for the first
    //  Pokemon, and two (from the same save) for the second one.
    MORE_AT_A_TIME,
};

struct GroupSeedSearch{
    std::vector<uint64_t> group_seeds;  //  usually one
    size_t first_fixed_seeds = 0;
    size_t second_fixed_seeds = 0;
    bool complete = true;
};
//  "first_fixed" and "second_fixed": what find_fixed_seeds() gave.
GroupSeedSearch find_group_seed(
    const std::vector<uint64_t>& first_fixed, const std::vector<uint64_t>& second_fixed,
    SpotSize spot, const SearchControl& control
);
//  The generator seeds of the two Pokemon of a group seed.
void generator_seeds_of_group(uint64_t group_seed, SpotSize spot, uint64_t& first, uint64_t& second);


//  ---- The last one found, for Spawn Search and Advance a Spot

std::string last_group_seed_file();
bool save_last_group_seed(const std::string& path, uint64_t seed, std::string& error);
bool load_last_group_seed(const std::string& path, uint64_t& seed, std::string& error);


std::unique_ptr<PanelDescriptor> make_SeedCrack();

void add_tests_LASeedCrack(UnitTestDatabase& database);



}
}
}
#endif
