/*  BDSP AutoStory - Journey Tests
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#ifndef PokemonAutomation_PokemonBDSP_AutoStoryJourney_Tests_H
#define PokemonAutomation_PokemonBDSP_AutoStoryJourney_Tests_H

namespace PokemonAutomation{
class UnitTestDatabase;
namespace NintendoSwitch{
namespace PokemonBDSP{


//  The journey's steps without a console: their args, the way over the Town
//  Map, the numbers at the Poke Mart, and the detectors on drawn pictures.
void add_tests_AutoStory_Journey(UnitTestDatabase& database);



}
}
}
#endif
