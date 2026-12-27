/*  Day Skipper: the Town Map at the end
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  After the last skip the Day Skippers can go back to the game and open the
 *  Town Map, so that the player sees the dens of the new day at once.
 *
 */

#ifndef PokemonAutomation_PokemonSwSh_DaySkipperTownMap_H
#define PokemonAutomation_PokemonSwSh_DaySkipperTownMap_H

#include "Common/Cpp/Options/BooleanCheckBoxOption.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"
#include "NintendoSwitch/NintendoSwitch_ConsoleHandle.h"

namespace PokemonAutomation{
    class ImageViewRGB32;
    class UnitTestDatabase;
namespace NintendoSwitch{
namespace PokemonSwSh{


class OpenTownMapOption : public BooleanCheckBoxOption{
public:
    OpenTownMapOption();
};


//  Where the app "Town Map" is in the X menu: 0 to 9, from left to right and
//  from top to bottom. The player can move the apps (Y: Swap), so this looks
//  for the green of its icon: no other app has it, in any language.
//  -1 if this is not the menu or no icon stands out.
int find_town_map_app(const ImageViewRGB32& screen);


//  The date menu of the Switch's settings is open and the last skip is done:
//  go back to the game, open the Town Map, and keep the Switch awake there
//  until the user stops the program. With a picture it looks where the app is.
//  Without one it presses X and A once: the cursor of the menu stays where the
//  player left it.
[[noreturn]] void town_map_after_skips(ConsoleHandle& console, ProControllerContext& context);


void add_tests_DaySkipperTownMap(UnitTestDatabase& database);


}
}
}
#endif
