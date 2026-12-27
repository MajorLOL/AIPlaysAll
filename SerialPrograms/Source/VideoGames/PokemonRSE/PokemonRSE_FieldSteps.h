/*  Field Steps
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Steps in the field of Ruby, Sapphire and Emerald that more than one program
 *  needs: the start menu, the party, and names that were read from the screen.
 *
 *  Experimental: not tried on a console yet.
 *
 */

#ifndef PokemonAutomation_PokemonRSE_FieldSteps_H
#define PokemonAutomation_PokemonRSE_FieldSteps_H

#include <string>
#include <vector>
#include "VideoGames/PokemonRSE/Inference/Menus/PokemonRSE_StartMenuDetector.h"

namespace PokemonAutomation{
    template <typename Type> class ControllerContext;
    class ImageViewRGB32;
namespace NintendoSwitch{
    class ConsoleHandle;
    class ProController;
    using ProControllerContext = ControllerContext<ProController>;
namespace PokemonRSE{


//  The start menu with the entries of "state": white where it has no letters,
//  and letters in its first line (a picture that is all white has none).
bool start_menu_seen(const ImageViewRGB32& frame, StartMenuState state);

//  START opens the menu, and B closes it again: the player can walk. While a
//  text, a scene or a change of maps is on, START does nothing.
bool start_menu_opens(ConsoleHandle& console, ProControllerContext& context, StartMenuState state);

//  The same again and again, "longest" at most.
bool wait_until_free(ConsoleHandle& console, ProControllerContext& context, StartMenuState state, Milliseconds longest);

//  Open the start menu and put its cursor on "slot" (it starts where it was the
//  last time). False: not seen, and the menu is closed.
bool open_start_menu(ConsoleHandle& console, ProControllerContext& context, StartMenuState state, StartMenuSlot slot);

//  From the field to the party, with the cursor on its first Pokemon. False: not
//  seen, and back in the field.
bool open_party(ConsoleHandle& console, ProControllerContext& context, StartMenuState state);


//  Which of "names" (letters and spaces) is in "text", as an index. One letter
//  in three may be read wrong. "whole": the text is only that name. -1: none.
int nearest_name(const std::string& text, const std::vector<std::string>& names, bool whole);


}
}
}
#endif
