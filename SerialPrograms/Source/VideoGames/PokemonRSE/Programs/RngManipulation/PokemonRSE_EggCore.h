/*  RSE Egg Core
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  How an egg of the Day Care gets its PID and its IVs, only calculated. The
 *  facts come from pret/pokeemerald and pret/pokeruby (daycare.c, pokemon.c),
 *  the places where the picture interrupt takes a number from eggs that players
 *  published.
 *
 *  An egg is made in two moments:
 *   -  "Held": every 256 steps the game rolls whether there is an egg.
 *      Emerald then makes the whole PID. Its low half is the next random number,
 *      its high half the first one of a second generator, which starts with the
 *      number of pictures since the console was switched on. That is the advance
 *      minus a "calibration": the random numbers that were used on top of one
 *      per picture. Opening the bag moves it, so the same advance has many PIDs.
 *      Ruby and Sapphire only make the low half.
 *   -  "Pickup": when the Day-Care Man hands it over. That gives the IVs, three
 *      of them from the parents, and in Ruby and Sapphire the high half of the PID.
 *
 */

#ifndef PokemonAutomation_PokemonRSE_EggCore_H
#define PokemonAutomation_PokemonRSE_EggCore_H

#include <stdint.h>
#include <optional>
#include <string>
#include <vector>
#include "Pokemon/Pokemon_AdvRng.h"
#include "PokemonRSE_RngCore.h"

namespace PokemonAutomation{
    class UnitTestDatabase;
namespace NintendoSwitch{
namespace PokemonRSE{


struct EggParents{
    //  A is the one that was left there first.
    Pokemon::AdvIVs a;
    Pokemon::AdvIVs b;
    Pokemon::AdvEggCompatibility compatibility = Pokemon::AdvEggCompatibility::low;
};

//  Where the picture interrupt falls while the IVs are made. It takes one number.
enum class EggMethod{
    //  Between the IVs and what comes from the parents. Most eggs on a GBA.
    NORMAL,
    //  Between the two halves of the IVs as well.
    SPLIT,
    //  Two of them before what comes from the parents.
    ALTERNATE,
};
inline constexpr EggMethod EGG_METHODS[] = {EggMethod::NORMAL, EggMethod::SPLIT, EggMethod::ALTERNATE};
const char* egg_method_name(EggMethod method);
//  How often it comes, 0 to 1.
double egg_method_share(EggMethod method);


//  All advances here are counted the way the other tools do.

//  Emerald: the PID of an egg that is made at this advance. Nothing: no egg, or no PID.
std::optional<uint32_t> emerald_egg_pid(uint32_t advance, int calibration, Pokemon::AdvEggCompatibility compatibility);
//  Its high half alone. The low half does not depend on the calibration.
uint16_t emerald_egg_high(uint32_t advance, int calibration);
//  Ruby and Sapphire: only the low half.
std::optional<uint16_t> ruby_sapphire_egg_low(uint16_t seed, uint32_t advance, Pokemon::AdvEggCompatibility compatibility);
//  And the high half, at the pickup.
uint16_t ruby_sapphire_egg_high(uint16_t seed, uint32_t advance);

Pokemon::AdvIVs egg_ivs(RseGame game, uint16_t seed, uint32_t advance, EggMethod method, const EggParents& parents);

Pokemon::AdvPokemonResult egg_result(uint32_t pid, const Pokemon::AdvIVs& ivs);

//  A mother Nidoran (f) also has eggs of Nidoran (m), and an Illumise those of Volbeat: they hatch when the highest bit of
//  the low half of the PID is set. The bit that an egg of this species needs. Nothing for all other species.
std::optional<bool> egg_species_bit(const std::string& species);
bool has_species_bit(uint32_t pid, const std::optional<bool>& bit);


////////////////////////////////////////////////////////////////////////////////////////////
//  Emerald: searching. The two moments do not depend on each other.

struct HeldEgg{
    uint32_t advance = 0;
    //  How many times to open and close the bag before it. Each adds 3 to the calibration.
    int bags = 0;
    int calibration = 0;
    uint32_t pid = 0;
};
inline constexpr int CALIBRATION_PER_BAG = 3;

//  The first ones with everything that "wanted" says of the PID. "bag_pictures": what opening the bag once takes.
std::vector<HeldEgg> search_held(
    const RngFilters& wanted, int16_t gender_threshold, Pokemon::AdvEggCompatibility compatibility,
    int base_calibration, int most_bags, uint32_t bag_pictures,
    uint32_t first_advance, uint32_t last_advance, size_t max_results,
    const std::optional<bool>& species_bit = std::nullopt
);

struct PickupEgg{
    uint32_t advance = 0;
    //  In the order of EGG_METHODS.
    Pokemon::AdvIVs ivs[3];
    //  The chance that it is good enough: how often each method comes.
    double chance = 0;
    //  Of all six IVs, on average.
    double total = 0;
};
//  The best ones: first those that are good with every method, then the highest IVs, then the earliest.
std::vector<PickupEgg> search_pickup(
    const Pokemon::AdvIVs& min_ivs, const EggParents& parents,
    uint32_t first_advance, uint32_t last_advance, size_t max_results
);


////////////////////////////////////////////////////////////////////////////////////////////
//  Ruby and Sapphire: the PID needs both moments.

struct SplitEgg{
    uint32_t held_advance = 0;
    uint32_t pickup_advance = 0;
    Pokemon::AdvPokemonResult pokemon{};
};
//  The highest IVs first, then the shortest. With the method NORMAL.
std::vector<SplitEgg> search_ruby_sapphire(
    uint16_t seed, const RngFilters& wanted, int16_t gender_threshold, const EggParents& parents,
    uint32_t first_advance, uint32_t last_advance, size_t max_results,
    const std::optional<bool>& species_bit = std::nullopt
);


int iv_total(const Pokemon::AdvIVs& ivs);
//  "31/31/4/31/14/3": HP, Attack, Defense, Sp. Atk, Sp. Def, Speed.
std::string ivs_text(const Pokemon::AdvIVs& ivs);
//  "Adamant, male, first ability, shiny"
std::string egg_text(uint32_t pid, int16_t gender_threshold, const RngFilters& wanted);


void add_tests_EggCore(UnitTestDatabase& database);


}
}
}
#endif
