/*  AIPlaysAll Pokémon Ultra Sun and Ultra Moon: the RNG programs
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  "Shiny RNG" and "Trainer ID RNG" on the tile of Ultra Sun and Ultra Moon ("Record
 *  My Walk" there is in UsumStory/UsumStory_Program.h): the
 *  hunts of AIPlaysAll_UsumGame.h, with the memory of the 3DS over the debugger of
 *  Luma3DS (AIPlaysAll_3DSMemory.h) and the buttons over its InputRedirection. No
 *  picture is needed, so no NTR-HR and no capture card.
 *
 *  Experimental: not tried on a 3DS yet.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_UsumRngPrograms_H
#define PokemonAutomation_AIPlaysAll_UsumRngPrograms_H

#include <stddef.h>
#include <memory>
#include <string>
#include <vector>
#include "CommonFramework/Panels/PanelList.h"

namespace PokemonAutomation{
    class CancellableScope;
    class Logger;
namespace AIPlaysAll{
namespace UsumRng{
    class Console;
}
namespace ThreeDS{


//  For the list of Ultra Sun and Ultra Moon (UsumList::make_panels() in
//  AIPlaysAll_3DS.cpp).
void add_usum_rng_programs(std::vector<PanelEntry>& list);
size_t usum_rng_program_count();

//  The 3DS of the setup over Luma3DS: its memory over the debugger, and its buttons over
//  InputRedirection. Throws Stop through the scope.
std::unique_ptr<UsumRng::Console> make_luma_console(Logger& logger, CancellableScope& scope);
//  What all of these programs need, for their pages.
extern const char* const USUM_NEEDS;


//  For "Connect the 3DS": whether these programs can work here, in lines for its
//  report. No address of the 3DS is in them, and no trainer ID.
struct MemoryTest{
    bool connected = false;
    std::vector<std::string> lines;
};
MemoryTest test_the_memory(Logger& logger, CancellableScope& scope, bool press_home);


}
}
}
#endif
