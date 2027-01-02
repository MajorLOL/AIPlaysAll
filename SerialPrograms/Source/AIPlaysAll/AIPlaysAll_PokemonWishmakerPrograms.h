/*  AIPlaysAll Pokemon Ruby and Sapphire: a shiny Jirachi from the bonus disc
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Two programs in the tile of Ruby, Sapphire and Emerald:
 *
 *    - Jirachi Calculator: when to save for a shiny Jirachi, which options of the
 *      game make that sooner, and, afterwards, how far the save was off. No
 *      controller and no picture, so it also helps on a Game Boy Advance.
 *    - Shiny Jirachi: saves the game on that frame. For a Game Boy Player with a
 *      BlueRetro adapter and a capture card.
 *
 *  The calculation is in AIPlaysAll_PokemonWishmaker.h.
 *
 *  Experimental: the calculation was checked with the save of a player, the
 *  program was not tried on a console yet.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_PokemonWishmakerPrograms_H
#define PokemonAutomation_AIPlaysAll_PokemonWishmakerPrograms_H

#include <stdint.h>
#include <string>
#include <vector>
#include "CommonFramework/Panels/PanelTools.h"

namespace PokemonAutomation{
    class ImageViewRGB32;
    class UnitTestDatabase;
namespace AIPlaysAll{


void add_wishmaker_programs(std::vector<PanelEntry>& list);


//  The screens that Shiny Jirachi looks for, on a frame of the video. The game is
//  in the GAME_BOX of the settings of the tile.
enum class WishmakerMenu{
    //  The menu of START is not there.
    CLOSED,
    OPEN,
    //  With the cursor on SAVE.
    ON_SAVE,
};
WishmakerMenu wishmaker_menu(const ImageViewRGB32& frame);
bool wishmaker_save_window(const ImageViewRGB32& frame);
bool wishmaker_question(const ImageViewRGB32& frame);
//  The play time in the save window as hours * 60 + minutes, or -1.
int64_t wishmaker_read_window(const ImageViewRGB32& frame);
//  The same from the text: "0:10", and what else that is read as.
int64_t wishmaker_read_minutes(const std::string& text);


void add_tests_PokemonWishmakerPrograms(UnitTestDatabase& database);


}
}
#endif
