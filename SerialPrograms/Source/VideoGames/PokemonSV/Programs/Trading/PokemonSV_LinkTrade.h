/*  Pokemon SV - Link Trade
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 *  The screens of a Link Trade, and the way to it: X, Poke Portal, Link Trade,
 *  + for the code, Begin Searching.
 *
 *  The program knows the boxes, the menus and the messages by the detectors of
 *  the other programs, and the menus of the trade by their English words. There
 *  was no picture of those menus to try it on.
 *
 */

#ifndef PokemonAutomation_PokemonSV_LinkTrade_H
#define PokemonAutomation_PokemonSV_LinkTrade_H

#include "NintendoSwitch/Programs/LinkTrade/NintendoSwitch_LinkTradePrograms.h"

namespace PokemonAutomation{
    class ImageViewRGB32;
namespace NintendoSwitch{
namespace PokemonSV{


LinkScreen read_link_screen(const ImageViewRGB32& screen);

const LinkTradeWay& link_trade_way();

const LinkTradeGame& link_trade_game();



}
}
}
#endif
