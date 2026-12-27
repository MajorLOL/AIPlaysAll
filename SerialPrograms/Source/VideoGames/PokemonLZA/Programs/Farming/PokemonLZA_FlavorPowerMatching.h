/*  Flavor Power Matching
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  Whether the powers of a donut are what the player asked for. No screens and
 *  no presses: only the slugs of FlavorPowerDetector ("item-power-berries-3")
 *  and of the options ("sparkling-power-any-23").
 *
 */

#ifndef PokemonAutomation_PokemonLZA_FlavorPowerMatching_H
#define PokemonAutomation_PokemonLZA_FlavorPowerMatching_H

#include <string>
#include <vector>

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{


enum class AllTypesRule{
    //  "All Types" is what was asked for when a single type was: it has that one too.
    COUNTS_AS_EACH_TYPE,
    //  Only when "All Types" itself was asked for.
    ONLY_ITSELF,
};

//  Whether one power of a donut is the one that the option asks for.
bool flavor_power_matches(const std::string& wanted, const std::string& donut_power, AllTypesRule all_types);

//  Whether each of the wanted powers is on the donut.
bool donut_has_powers(const std::vector<std::string>& donut_powers, const std::vector<std::string>& wanted_powers);

//  The first power of the donut that is one of the unwanted ones, or "".
//  "All Types" is not taken for a single type here: a player who does not want
//  Catching: Fire did not say no to Catching: All Types.
std::string find_unwanted_power(const std::vector<std::string>& donut_powers, const std::vector<std::string>& unwanted_powers);



}
}
}
#endif
