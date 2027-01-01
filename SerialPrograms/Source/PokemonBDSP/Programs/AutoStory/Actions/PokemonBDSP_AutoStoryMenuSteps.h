/*  BDSP AutoStory - Menu steps
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  A menu with an entry on each line (Detect/PokemonBDSP_AutoStoryChoiceMenu.h):
 *  waited for, and its entry chosen by where the arrow is.
 *
 */

#ifndef PokemonAutomation_PokemonBDSP_AutoStoryMenuSteps_H
#define PokemonAutomation_PokemonBDSP_AutoStoryMenuSteps_H

#include <stddef.h>
#include <optional>
#include <string>
#include "Common/Cpp/Time.h"
#include "CommonFramework/Tools/VideoStream.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"
#include "Pokemon/AutoStory/Pokemon_StoryFailure.h"
#include "PokemonBDSP/Programs/AutoStory/Detect/PokemonBDSP_AutoStoryChoiceMenu.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{


//  The next press that brings the arrow to entry "index".
enum class MenuPress{
    A,
    UP,
    DOWN,
};
MenuPress menu_press(size_t selected, size_t index);

//  Waits until a menu shows, for at most "limit". Lines before it get an A,
//  "lines" of them at most. Returns whether there is a menu.
struct MenuWait{
    Milliseconds limit = Milliseconds(10000);
    size_t lines = 0;
};
bool wait_for_choice_menu(VideoStream& stream, ProControllerContext& context, const std::string& label, const MenuWait& wait);

//  Brings the arrow of the menu on the screen to entry "index" (0 at the
//  top) and presses A there. Fails when it has no such entry, and when it
//  stays on the screen.
std::optional<Pokemon::StoryFailure> choose_entry(
    VideoStream& stream, ProControllerContext& context, const std::string& label, size_t index
);



}
}
}
#endif
