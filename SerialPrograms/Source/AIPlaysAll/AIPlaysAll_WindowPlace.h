/*  AIPlaysAll Window Place
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  What Windows tells about the windows of other programs, for the picture of
 *  a window (AIPlaysAll_WindowVideo.h): their titles, whether one is minimized,
 *  how large it is, and how large its title bar and borders are. Qt gives the
 *  whole window, with those around it, and says none of it.
 *
 *  Nothing here waits for the other program, so a program that hangs holds up
 *  nothing. From any thread. On Linux and macOS there is nothing to tell: no
 *  titles, no window.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_WindowPlace_H
#define PokemonAutomation_AIPlaysAll_WindowPlace_H

#include <optional>
#include <string>
#include <vector>

namespace PokemonAutomation{
namespace AIPlaysAll{


//  A window of another program (an HWND). nullptr: none.
using WindowHandle = void*;

//  The title bar and the borders around what the program draws itself, in
//  pixels of the screen.
struct WindowBorders{
    int left = 0;
    int top = 0;
    int right = 0;
    int bottom = 0;

    bool operator==(const WindowBorders& other) const = default;
};
struct WindowPlace{
    bool minimized = false;
    //  The whole window, with its title bar and borders, and where it is on the
    //  screen. A width of 0: not known.
    int x = 0;
    int y = 0;
    int width = 0;
    int height = 0;
    WindowBorders borders;
};


//  The titles of the windows of other programs that a person can see (or bring
//  back from the taskbar), the one in front first. Windows only.
std::vector<std::wstring> other_window_titles();

//  The first of those windows with exactly this title.
WindowHandle find_other_window(const std::wstring& title);

//  nullopt: the window is gone, or this is not Windows.
std::optional<WindowPlace> window_place(WindowHandle window);

//  Asks the window to draw itself once more, as it is. It does that when it
//  gets to it.
void ask_to_draw(WindowHandle window);


}
}
#endif
