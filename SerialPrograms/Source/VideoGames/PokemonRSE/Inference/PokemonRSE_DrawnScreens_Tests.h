/*  Drawn Screens Tests
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Tests of the detectors that no picture of the games was at hand for: the
 *  text box while fishing, and the message of a dry battery. The screens are
 *  drawn here with the places and colors of pret/pokeemerald and
 *  pret/pokeruby, and letters of our own.
 *
 */

#ifndef PokemonAutomation_PokemonRSE_DrawnScreens_Tests_H
#define PokemonAutomation_PokemonRSE_DrawnScreens_Tests_H

namespace PokemonAutomation{
    class UnitTestDatabase;
namespace NintendoSwitch{
namespace PokemonRSE{


void add_tests_drawn_screens(UnitTestDatabase& database);


}
}
}
#endif
