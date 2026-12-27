/*  Hunt Species
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Which wild Pokemon a place has, and how often each of them comes, for the
 *  text under the choice of a place.
 *
 */

#ifndef PokemonAutomation_PokemonFRLG_HuntSpecies_H
#define PokemonAutomation_PokemonFRLG_HuntSpecies_H

#include <string>
#include <vector>

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{


struct HuntSpecies{
    std::string species;
    double chance;              //  Its part of the wild Pokemon there (0 to 1).
    int min_level;
    int max_level;
};

//  The most common one first. "type": "grass" (caves too), "rocksmash",
//  "superrod"; "location": as in EncounterSlots*.json.
std::vector<HuntSpecies> hunt_species(bool leafgreen, const std::string& type, const std::string& location);

//  "Slugma 90%, Magcargo 10%", with the names in the user's language.
std::string hunt_species_text(const std::vector<HuntSpecies>& species);



}
}
}
#endif
