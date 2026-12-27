/*  AIPlaysAll Window Mouse
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The mouse of this computer in the window of another program, for a game
 *  that is played there (AIPlaysAll_PhoneGameWindow.h). It is the player's own
 *  mouse: the pointer goes there and clicks, as Windows does it for a mouse on
 *  the desk, so only the window in front gets it.
 *
 *  Only what Windows does. What may be clicked, and when not, is decided in
 *  AIPlaysAll_PhoneGameWindow.cpp. Every place is in pixels of the screen (of
 *  all screens together: a second one may be at negative numbers).
 *
 *  Windows only: elsewhere there is no window, and nothing is clicked.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_WindowMouse_H
#define PokemonAutomation_AIPlaysAll_WindowMouse_H

#include <QPoint>
#include "AIPlaysAll_WindowPlace.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


//  Is this the window that has the keyboard?
bool window_is_in_front(WindowHandle window);
//  Asks Windows to put it there (it may refuse), also when it was minimized.
void bring_window_to_front(WindowHandle window);
//  Is it this window that a click at this place goes to?
bool window_is_at(WindowHandle window, const QPoint& place);
//  Windows gives a program that runs as administrator no clicks of one that
//  does not, and does not say so. true too when it cannot be found out.
bool window_refuses_input(WindowHandle window);

QPoint mouse_place();
void move_mouse_to(const QPoint& place);
//  The main button: the left one, or the right one of who has them swapped.
void press_mouse(bool down);
void press_escape(bool down);


//  A place as SendInput wants it: 0 to 65535 over a side of all screens
//  together, which starts at "start" and has "size" pixels.
int to_mouse_units(int place, int start, int size);


}
}
#endif
