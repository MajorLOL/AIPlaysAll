/*  AIPlaysAll Logo
 *
 *  Part of AIPlaysAll (AIPlaysAll before), which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The program's mark: four blue direction keys around a round black button
 *  with a white "play" triangle (press play and the game plays itself). Drawn
 *  with shapes, so it is sharp at every size, from the 16 pixels of the task
 *  bar up. The program's name is set beside or under it where there is room
 *  for it (the About window, the README), in the typeface of the headings.
 *  IconResource/aiplaysall.ico and aiplaysall-logo.png are the same drawing; it was
 *  designed for AIPlaysAll by Claude (Claude Code), from no one else's pictures.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_Logo_H
#define PokemonAutomation_AIPlaysAll_Logo_H

#include <QIcon>
#include <QPixmap>
#include <QRectF>

class QPainter;

namespace PokemonAutomation{
namespace AIPlaysAll{


//  The mark is blue: the program's own colour for it.
constexpr unsigned LOGO_BLUE = 0x4c8dff;

//  The mark, as large as fits in "rect" (it is square) and centered in it.
void paint_logo(QPainter& painter, const QRectF& rect);

//  The mark on its tile, as the program's icon: "size" pixels wide and high.
//  A tile that is as dark as the program's screens, so that the blue keys and
//  the white triangle are what is seen, on a dark or a light task bar.
QPixmap app_icon_pixmap(int size);
//  The same in the sizes a window and the task bar ask for.
QIcon app_icon();

//  The proportions of the icon, as fractions of its size: the same numbers
//  draw IconResource/aiplaysall.ico, which the program's file has.
constexpr double ICON_TILE_RADIUS = 0.22;
constexpr double ICON_MARK_WIDTH = 0.8;



}
}
#endif
