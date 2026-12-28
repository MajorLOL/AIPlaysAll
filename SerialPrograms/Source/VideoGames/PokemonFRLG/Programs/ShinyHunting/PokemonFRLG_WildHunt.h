/*  Wild Hunt
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  AIPlaysAll_WildHunt.h for the battles of FireRed and LeafGreen.
 *
 *  Experimental: not tried on a Switch yet.
 *
 */

#ifndef PokemonAutomation_PokemonFRLG_WildHunt_H
#define PokemonAutomation_PokemonFRLG_WildHunt_H

#include "AIPlaysAll/AIPlaysAll_WildHunt.h"
#include "PokemonFRLG_SpeciesTally.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{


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
