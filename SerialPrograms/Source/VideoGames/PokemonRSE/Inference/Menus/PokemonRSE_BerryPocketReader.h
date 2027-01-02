/*  Berry Pocket Reader
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The list of the bag in Ruby, Sapphire and Emerald with the berries in it: eight rows of 16 pixels from (112, 16).
 *  Both write dark letters on a light ground. Emerald's cursor is a black arrow, that of Ruby and Sapphire a red frame
 *  around the row; each of their rows starts with a small dark "No". Not for the Japanese games.
 *
 *  Experimental: not tried on a console yet.
 *
 */

#ifndef PokemonAutomation_PokemonRSE_BerryPocketReader_H
#define PokemonAutomation_PokemonRSE_BerryPocketReader_H

#include <string>
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "CommonFramework/Language.h"

namespace PokemonAutomation{
    class Logger;
namespace NintendoSwitch{
namespace PokemonRSE{


inline constexpr int BAG_LIST_ROWS = 8;

//  The bag is open.
bool bag_list_shown(const ImageViewRGB32& frame);
//  The row of the cursor, from 0. -1: not seen.
int bag_list_cursor(const ImageViewRGB32& frame);

//  The berry in this row ("cheri-berry"). Empty: none, or not read.
std::string read_bag_berry(Logger& logger, Language language, const ImageViewRGB32& frame, int row);
//  How many of them. -1: not read.
int read_bag_quantity(const ImageViewRGB32& frame, int row);


}
}
}
#endif
