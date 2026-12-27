/*  Typewriter Text Mappings - Tests
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#ifndef PokemonAutomation_NintendoSwitch_Typewriter_Tests_H
#define PokemonAutomation_NintendoSwitch_Typewriter_Tests_H

#include "Common/Cpp/TestRunners/UnitTestDatabase.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace Typewriter{


void add_tests_TypewriterTextMapping(UnitTestDatabase& database);

//  Called by the one above.
void add_tests_TypewriterJapanese(UnitTestDatabase& database);



}
}
}
#endif
