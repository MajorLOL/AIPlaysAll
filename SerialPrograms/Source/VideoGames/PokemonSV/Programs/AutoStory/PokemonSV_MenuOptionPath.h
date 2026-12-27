/*  Menu Option Path
 *
 *  AIPlaysAll's own.
 *
 *  Which way the cursor of the Options menu goes to an item, from what was read
 *  so far. It presses and reads nothing itself, so it is tested without a game.
 *
 *  The settings of the camera (Camera Support, Camera Interpolation and Camera
 *  Distance) came with version 2.0.1 of the game (13 September 2023). In an
 *  older game Autosave comes right after Horizontal Camera Controls.
 *
 */

#ifndef PokemonAutomation_PokemonSV_MenuOptionPath_H
#define PokemonAutomation_PokemonSV_MenuOptionPath_H

#include <stddef.h>
#include "PokemonSV_MenuOptionDatabase.h"

namespace PokemonAutomation{
    class UnitTestDatabase;
namespace NintendoSwitch{
namespace PokemonSV{


class MenuOptionPath{
public:
    //  "current" was just read under the cursor. Returns how often to press down
    //  (up when negative) to get to "target". 0 when the cursor is there, or
    //  when this turned out to be a game without it: see has_item().
    int next_presses(MenuOptionItemEnum current, MenuOptionItemEnum target);

    //  True until it is certain that this game does not have the item.
    bool has_item(MenuOptionItemEnum item) const;

private:
    MenuOptionItemEnum m_last_item = MenuOptionItemEnum::TEXT_SPEED;
    int m_last_presses = 0;

    //  How often the cursor stepped over all the settings of the camera at once.
    //  Once can be a press that the game took for more; twice is a game that
    //  does not have them.
    size_t m_steps_over_camera = 0;
};


void add_tests_MenuOptionPath(UnitTestDatabase& database);


}
}
}
#endif
