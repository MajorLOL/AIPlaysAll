/*  Wild Hunt
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  AIPlaysAll_SpeciesTally.h and AIPlaysAll_WildHunt.h for the battles of Ruby,
 *  Sapphire and Emerald: which Pokemon each battle is with, and for which
 *  shinies a hunt stops.
 *
 *  The name is read with PokemonRSE_FoeNameReader.h.
 *
 *  Experimental: not tried on a Switch yet.
 *
 */

#ifndef PokemonAutomation_PokemonRSE_WildHunt_H
#define PokemonAutomation_PokemonRSE_WildHunt_H

#include "AIPlaysAll/AIPlaysAll_SpeciesTally.h"
#include "AIPlaysAll/AIPlaysAll_WildHunt.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonRSE{


class SpeciesTallyOption : public AIPlaysAll::SpeciesTallyOption{
public:
    SpeciesTallyOption();

protected:
    virtual std::string read_species(ConsoleHandle& console, Language language) const override;
};


class WildHunt : public AIPlaysAll::WildHunt{
public:
    using AIPlaysAll::WildHunt::WildHunt;

protected:
    virtual bool go_to_battle_menu() override;
    virtual void wait_for_box() override;
};


}
}
}
#endif
