/*  Species Tally
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  AIPlaysAll_SpeciesTally.h for FireRed and LeafGreen: the name is read with
 *  Pokemon Automation's WildEncounterReader.
 *
 *  Experimental: not tried on a Switch yet.
 *
 */

#ifndef PokemonAutomation_PokemonFRLG_SpeciesTally_H
#define PokemonAutomation_PokemonFRLG_SpeciesTally_H

#include "AIPlaysAll/AIPlaysAll_SpeciesTally.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{


class SpeciesTallyOption : public AIPlaysAll::SpeciesTallyOption{
public:
    SpeciesTallyOption();

protected:
    virtual std::string read_species(ConsoleHandle& console, Language language) const override;
};



}
}
}
#endif
