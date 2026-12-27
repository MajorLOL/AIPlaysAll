/*  Hunt Species
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cmath>
#include "Common/Cpp/Exceptions.h"
#include "Pokemon/Pokemon_EncountersDatabase.h"
#include "Pokemon/Resources/Pokemon_PokemonNames.h"
#include "PokemonFRLG_HuntSpecies.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{

namespace{

//  The chance of each slot in percent, in the order of the game's lists
//  (pokefirered, src/data/wild_encounters.json).
const std::vector<int>& slot_chances(const std::string& type){
    static const std::vector<int> GRASS{20, 20, 10, 10, 10, 10, 5, 5, 4, 4, 1, 1};
    static const std::vector<int> ROCKS{60, 30, 5, 4, 1};
    static const std::vector<int> SUPER_ROD{40, 40, 15, 4, 1};
    if (type == "grass"){
        return GRASS;
    }
    if (type == "rocksmash"){
        return ROCKS;
    }
    if (type == "superrod"){
        return SUPER_ROD;
    }
    throw InternalProgramError(nullptr, PA_CURRENT_FUNCTION, "Unknown kind of encounter: " + type);
}

}


std::vector<HuntSpecies> hunt_species(bool leafgreen, const std::string& type, const std::string& location){
    static const Pokemon::EncountersDatabase FIRERED("PokemonFRLG/EncounterSlotsFR.json");
    static const Pokemon::EncountersDatabase LEAFGREEN("PokemonFRLG/EncounterSlotsLG.json");
    const std::vector<int>& chances = slot_chances(type);
    const auto& places = (leafgreen ? LEAFGREEN : FIRERED).get_throw(type);
    const auto place = places.find(location);
    if (place == places.end() || place->second.size() != chances.size()){
        throw InternalProgramError(
            nullptr, PA_CURRENT_FUNCTION, "No list of wild Pokemon (" + type + ") for " + location
        );
    }
    std::vector<HuntSpecies> ret;
    for (size_t c = 0; c < chances.size(); c++){
        const Pokemon::EncounterSlot& slot = place->second[c];
        auto iter = std::find_if(ret.begin(), ret.end(), [&](const HuntSpecies& entry){
            return entry.species == slot.species;
        });
        if (iter == ret.end()){
            ret.push_back({slot.species, 0, slot.minlevel, slot.maxlevel});
            iter = ret.end() - 1;
        }
        iter->chance += chances[c] / 100.;
        iter->min_level = std::min<int>(iter->min_level, slot.minlevel);
        iter->max_level = std::max<int>(iter->max_level, slot.maxlevel);
    }
    std::stable_sort(ret.begin(), ret.end(), [](const HuntSpecies& x, const HuntSpecies& y){
        return x.chance > y.chance + 1e-9;
    });
    return ret;
}

std::string hunt_species_text(const std::vector<HuntSpecies>& species){
    std::string text;
    for (const HuntSpecies& entry : species){
        const Pokemon::PokemonNames* names = Pokemon::get_pokemon_name_nothrow(entry.species);
        text += text.empty() ? "" : ", ";
        text += names != nullptr ? names->display_name() : entry.species;
        text += " " + std::to_string((int)std::lround(entry.chance * 100)) + "%";
    }
    return text;
}



}
}
}
