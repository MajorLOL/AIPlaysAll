/*  Pokemon LZA - Link Trade
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 *  The screens of a Link Trade, and the way to it: X, Link Play, Link Trade,
 *  Faraway or Nearby Players, the code.
 *
 *  The program knows the boxes and the arrows of the trade by the detectors of
 *  Self Box Trade, and the menus of the trade by their English words. There was
 *  no picture of those menus to try it on.
 *
 */

#ifndef PokemonAutomation_PokemonLZA_LinkTrade_H
#define PokemonAutomation_PokemonLZA_LinkTrade_H

#include "NintendoSwitch/Programs/LinkTrade/NintendoSwitch_LinkTradePrograms.h"

namespace PokemonAutomation{
    class ImageViewRGB32;
namespace NintendoSwitch{
namespace PokemonLZA{


LinkScreen read_link_screen(const ImageViewRGB32& screen);

const LinkTradeWay& link_trade_way(bool internet);

const LinkTradeGame& link_trade_game();



}
}
}
#endif
