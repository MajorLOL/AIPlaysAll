/*  AIPlaysAll Screen Errors
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_ScreenErrors_H
#define PokemonAutomation_AIPlaysAll_ScreenErrors_H

namespace PokemonAutomation{
namespace AIPlaysAll{

//  The program that runs is in the main window's own screen, which says why it
//  stopped, with what to do: no message window of its own then. (GUI thread.)
bool screen_shows_program_errors();

}
}
#endif
