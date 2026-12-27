/*  Egg RNG Checks
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  AIPlaysAll. What Egg RNG can tell without the console: whether the held target gives an egg at all, and
 *  which methods made the eggs that hatched.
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
#include <map>
#include <string>
#include <utility>
#include <vector>
#include "Pokemon/Pokemon_AdvRng.h"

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


}
}
}
#endif
