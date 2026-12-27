/*  Battle HUD Reader
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 *  The HP bars of a single battle, the name of the opponent, and the Battle/Pokemon/Bag/Run menu with its
 *  cursor.
 *  Ported from dayfine/GamePilot (MIT): the places of the bars, what counts as filled, and the
 *  orange corners of the cursor (battle_hud.ml).
 *
 */

#ifndef PokemonAutomation_PokemonBDSP_BattleHudReader_H
#define PokemonAutomation_PokemonBDSP_BattleHudReader_H

#include <stddef.h>
#include <optional>
#include "Common/Cpp/Color.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"

namespace PokemonAutomation{
    class ImageViewRGB32;
    class VideoOverlaySet;
namespace NintendoSwitch{
namespace PokemonBDSP{


//  How full each HP bar is, from 0 to 1. Nothing if the white plate around the bar is not on the screen.
struct BattleHud{
    std::optional<double> opponent;
    std::optional<double> own;
};
BattleHud read_battle_hud(const ImageViewRGB32& screen);

//  The filled part of an HP bar, whatever is around it. "bar" has nothing but the bar in it.
double read_hp_bar(const ImageViewRGB32& bar);

ImageFloatBox opponent_hp_box();
ImageFloatBox own_hp_box();

//  The name on the opponent's plate, with the gender behind it.
ImageFloatBox opponent_name_box();

//  Whether two pictures of a name (black on white, of the same size) show the same name.
bool is_same_name(const ImageViewRGB32& name0, const ImageViewRGB32& name1);


//  The row of the cursor in the menu with Battle, Pokemon, Bag and Run: 0 for Battle.
//  Nothing if that menu is not there, or is still sliding in.
//  It looks for Battle and one of its neighbours only: nobody has seen yet what the Bag button looks like
//  in the Battle Tower, where items can't be used.
std::optional<int> read_battle_menu_row(const ImageViewRGB32& screen);


//  How much of "area" is the orange of the corners around a selected button (0 to 1).
double cursor_orange(const ImageViewRGB32& area);
const double CURSOR_ORANGE_NEEDED = 0.04;


void add_battle_hud_overlays(VideoOverlaySet& items, Color color);



}
}
}
#endif
