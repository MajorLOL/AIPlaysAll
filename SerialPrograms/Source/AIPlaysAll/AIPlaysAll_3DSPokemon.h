/*  AIPlaysAll Pokémon on the Nintendo 3DS
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Shiny hunts that look at the summary of a Pokémon, as there is no battle to
 *  time (AIPlaysAll_3DS.h has the hunt by the time of a battle):
 *
 *    - the tile "Pokémon X and Y": "Shiny Hunt - Gift Reset" and "Shiny Hunt -
 *      Eggs";
 *    - in the tile of Ultra Sun and Ultra Moon: "Shiny Hunt - Gift Reset"
 *      (Poipole, Type: Null and others).
 *
 *  How they see it: AIPlaysAll_3DSPokemonEyes.h. What they do:
 *  AIPlaysAll_3DSPokemonHunt.h.
 *
 *  Which Pokémon are offered: only what the game lets be shiny. Never shiny in
 *  X and Y: Xerneas, Yveltal, Zygarde, Mewtwo, Articuno, Zapdos, Moltres,
 *  the Snorlax on Route 7 and Korrina's Lucario. So X and Y have no hunt for a
 *  Pokémon that stands in the world. Never shiny gifts in Ultra Sun and Ultra
 *  Moon: Zygarde, Cosmog and the ones of Totem size.
 *
 *  Nothing that needs the internet: Nintendo ended online play on the 3DS on
 *  8 April 2024.
 *
 *  Experimental: not tried on a 3DS yet.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_3DSPokemon_H
#define PokemonAutomation_AIPlaysAll_3DSPokemon_H

#include <stddef.h>
#include <vector>
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/Panels/PanelList.h"

namespace PokemonAutomation{

namespace AIPlaysAll{
namespace ThreeDS{


//  Pokémon X and Y on the 3DS, a list of its own (shown for the 3DS only).
extern const char* const XY_LIST_NAME;

class XyList : public PanelListDescriptor{
public:
    XyList();

protected:
    virtual std::vector<PanelEntry> make_panels() const override;
};

//  How many programs the list has (for the test).
size_t xy_program_count();

//  The programs of this file for the list of Ultra Sun and Ultra Moon
//  (UsumList::make_panels() in AIPlaysAll_3DS.cpp).
void add_usum_gift_programs(std::vector<PanelEntry>& list);
size_t usum_gift_program_count();


void add_tests_ThreeDSPokemon(UnitTestDatabase& database);


}
}
}
#endif
