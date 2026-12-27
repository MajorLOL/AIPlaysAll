/*  Pokemon RSE Egg Hunt Tests
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Unit tests of the shiny hunt with eggs: the session plays a made-up Day Care
 *  and a made-up Lavaridge Town, with lost presses, pictures that do not tell,
 *  scenes that nobody saw and errors of the menus. It must never reset away a
 *  Pokemon that hatched and was not looked at.
 *
 */

#ifndef PokemonAutomation_PokemonRSE_EggHunt_Tests_H
#define PokemonAutomation_PokemonRSE_EggHunt_Tests_H

namespace PokemonAutomation{
    class UnitTestDatabase;
namespace NintendoSwitch{
namespace PokemonRSE{


void add_tests_EggHunt(UnitTestDatabase& database);


}
}
}
#endif
