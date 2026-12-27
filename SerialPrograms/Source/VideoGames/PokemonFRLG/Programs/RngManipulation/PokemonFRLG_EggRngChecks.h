/*  Egg RNG Checks
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  AIPlaysAll. What Egg RNG can tell without the console: whether the held target gives an egg at all, which
 *  methods made the eggs that hatched, and for "Make the egg shiny" when an egg is worth saving and what an egg
 *  that hatched says about the one that waits.
 *
 *  Parents that get along do not make an egg each time. Every 256 steps the game draws a number from 0 to 100,
 *  and there is only an egg if it is below 20, 50 or 70 (the better they get along, the higher). Each advance has
 *  its own number: where it is too high for the two parents there is never an egg, whatever the timing is.
 *
 */

#ifndef PokemonAutomation_PokemonFRLG_EggRngChecks_H
#define PokemonAutomation_PokemonFRLG_EggRngChecks_H

#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>
#include "Pokemon/Pokemon_AdvRng.h"
#include "PokemonFRLG_RngCalibration.h"
#include "PokemonFRLG_ShinyEggPlan.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{


//  The option Held Advances. The default gives an egg with every compatibility on the default Held Seed, 70FE.
constexpr uint64_t DEFAULT_HELD_ADVANCES = 9995;
constexpr uint64_t MIN_HELD_ADVANCES = 500;

//  The "count" advances closest to this one that give an egg, from low to high.
std::vector<uint64_t> nearest_egg_advances(
    uint16_t held_seed, uint64_t held_advances,
    Pokemon::AdvEggCompatibility compatibility, size_t count
);

//  What to say when the game makes no egg on the held target. Empty if it does make one.
//  "egg_waits": the program starts at the pickup part, with the egg of that target already in the save.
std::string no_egg_on_target_message(
    uint16_t held_seed, uint64_t held_advances,
    Pokemon::AdvEggCompatibility compatibility, bool egg_waits
);

//  The sons of a Nidoran (female) and of an Illumise are of another species, Nidoran (male) and Volbeat. The top bit of
//  the low half of the PID says which one the egg is, so that is fixed once the parents make it (daycare.c).
bool egg_can_be_species(const std::string& species, uint16_t pid_low);

//  What to say when the egg of the held target is of the other species of these two. Empty if it is not.
std::string other_species_on_target_message(
    const std::string& species, uint16_t held_seed, uint64_t held_advances
);


//  Counts the methods of the eggs that hatched.
class EggMethodCounts{
public:
    //  The matches (held, pickup) of one egg. It only counts if they are all of one method: at a low level an egg
    //  often fits more than one.
    void add(const std::vector<std::pair<Pokemon::AdvRngState, Pokemon::AdvRngState>>& hits);

    //  "Egg methods so far: Mixed 4, Normal 1". Empty before the second egg, or when no egg counts yet.
    std::string message() const;

private:
    size_t m_eggs = 0;
    std::map<Pokemon::AdvRngMethod, size_t> m_counts;
};


//  "Make the egg shiny" (PokemonFRLG_ShinyEggPlan.h).

//  The egg that waits was made at most this many advances from the Held Advances. It is also as far as the
//  calibration looks around a target before it knows anything.
constexpr uint64_t SHINY_EGG_RADIUS = 128;
//  With a known timing a reset hardly ever ends further off than this: eight frames.
constexpr uint64_t KNOWN_TIMING_RADIUS = 16;
//  The most eggs whose advance stays unclear, before the held part saves the next one all the same.
constexpr size_t MAX_UNCLEAR_HELD_EGGS = 4;

//  For a Held Seed that is not in the list of the game: a seed of the list, the quickest one, on which the game makes
//  an egg on this advance.
std::optional<uint16_t> seed_with_egg(
    const std::vector<InitialSeedEntry>& seeds, uint64_t held_advances,
    Pokemon::AdvEggCompatibility compatibility, uint64_t min_seed_time_ms
);

std::string held_seed_not_found_message(std::optional<uint16_t> other_seed);

//  As widening_search(), but the seeds that are further away come before a wider range of advances. The estimate of the
//  advances is close, and a match far from it is most likely chance. The other way around, a console whose seeds come
//  out more than the Nearby Seed Radius away gets a wrong seed that looks right, and the egg would be saved with that.
std::vector<Pokemon::AdvRngState> search_far_seeds_first(
    Logger& logger,
    const std::vector<uint16_t>& seed_values, int16_t seed_position, int seed_radius,
    uint64_t advances, uint64_t advances_radius,
    const std::function<std::vector<Pokemon::AdvRngState>(const std::vector<uint16_t>&, uint64_t, uint64_t)>& search
);

//  The resets of which the seeds agree about how far the timing is off, as many as possible, and the newest if none do.
//  For get_seed_calibration_frames(), which goes by the hits closest to the target: one wild Pokemon that matches a
//  seed there by chance would make it leave out all the others.
RngCalibrationHistory agreeing_seeds(
    const RngCalibrationHistory& wild_history, const std::vector<uint16_t>& seed_values, int16_t seed_position
);

//  Whether the wild Pokemon with these matches can have been met on this seed. Without a match it says nothing.
bool can_be_on_seed(const std::vector<Pokemon::AdvRngState>& wild_hits, uint16_t seed);

//  The matches (held, pickup) of one egg.
using EggHits = std::vector<std::pair<Pokemon::AdvRngState, Pokemon::AdvRngState>>;

//  An egg that hatched, and the reset that it came from.
struct EggSighting{
    uint64_t target_advances;
    RngCalibrations calibrations;
    //  Within SHINY_EGG_RADIUS of the target.
    EggHits hits;
};

//  The timing: how many advances after the target a reset ends that has no calibration. Nothing as long as another
//  timing is likely too.
//  One egg fits many advances, and a few eggs agree on a wrong timing by chance quite often. So this weighs all eggs
//  against every timing. In the pickup part they all come from one save: then one of the held eggs has to explain them
//  all with the same timing, which chance seldom does. "initial" are the calibrations of the options.
std::optional<double> held_timing(const std::vector<EggSighting>& eggs, const RngCalibrations& initial);
std::optional<double> pickup_timing(
    const std::vector<EggSighting>& eggs, const std::vector<HeldEgg>& held_eggs, const RngCalibrations& initial
);

//  Where a reset with these calibrations ends.
uint64_t expected_advances(double timing, uint64_t target_advances, const RngCalibrations& calibrations);

//  The calibrations of the next reset: those of the timing, or of the options as long as that is not known.
//  "retries": the resets that told nothing. Each one goes an advance further to one side or the other, because the same
//  advance gives the same egg again, or none again.
RngCalibrations calibrations_of_timing(std::optional<double> timing, const RngCalibrations& initial, size_t retries);

//  When each egg was picked up if this is the one that waits, as if every reset had aimed at this target. Without those
//  that do not fit it and the timing.
RngCalibrationHistory pickups_of_timing(
    const std::vector<EggSighting>& eggs, double timing, const HeldEgg& held_egg,
    uint16_t target_seed, uint64_t target_advances
);

//  Held part, when there is an egg: the advance on which it was made, if that is known well enough to save it. It need
//  not be the target. Without Rare Candies an egg fits nearly every advance and the timing stays unknown. After
//  MAX_UNCLEAR_HELD_EGGS eggs this is then the target: the pickup part finds out which egg it really is.
std::optional<uint64_t> held_advances_to_save(
    const std::vector<EggSighting>& eggs, std::optional<double> timing,
    uint64_t target_advances, const RngCalibrations& calibrations
);

//  The eggs that can be the one in the save, after that one hatched once too: it is the last of "eggs". They weigh more
//  the better they fit what hatched, and the timing of the eggs before it.
std::vector<HeldEgg> held_eggs_in_save(
    uint16_t held_seed, Pokemon::AdvEggCompatibility compatibility, const std::string& species,
    const std::vector<EggSighting>& eggs, const RngCalibrations& initial
);

//  The advance of the one that is likelier than all the others together. A next run looks at the eggs around the Held
//  Advances of the options, and around a mere guess the real one can be out of its reach.
std::optional<uint64_t> clear_held_advances(const std::vector<HeldEgg>& eggs);

//  What an egg that is not shiny tells ShinyEggPlan. Once the timing is known, a match far from it is most likely
//  chance, unless there is no other. With more than one egg left, two pickups next to each other often fit equally well:
//  if the target is one of them and close to what the timing says, this is a hit.
ShinyEggResult shiny_egg_result(const EggSighting& egg, std::optional<double> timing);

//  From one target to another: the wild Pokemon tell how many seeds a reset missed by, and that stays the same. The
//  lists are those around the targets.
void move_seeds_to_target(
    RngCalibrationHistory& wild_history,
    const std::vector<uint16_t>& old_seeds, int16_t old_position,
    const std::vector<uint16_t>& new_seeds, int16_t new_position
);

//  What to say when no pickup makes the egg a shiny one that passes the filters: which filter to loosen. "exists" says
//  whether there is one with other filters.
std::string no_shiny_egg_target_message(
    const ShinyEggFilters& filters, const std::function<bool(const ShinyEggFilters&)>& exists
);
//  The natures that this egg can have when it is shiny, with a comma between them. An egg has 8 shiny PIDs, whatever the
//  pickup is, so there are at most 8 of the 25 for each SID.
std::string shiny_natures(const HeldEgg& egg, uint16_t tid, const std::vector<uint16_t>& sids);
//  When every egg and SID is ruled out.
std::string no_shiny_egg_left_message();
//  When Max Resets comes first.
std::string max_resets_without_shiny_egg_message(size_t sids_left);


}
}
}
#endif
