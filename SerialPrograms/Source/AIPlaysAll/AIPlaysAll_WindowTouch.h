/*  AIPlaysAll Window Touch: a touch on a window of this computer
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  For a game with a touch screen that another program shows in a window: an
 *  emulator of a Nintendo DS takes the mouse for the pen. This program sees
 *  that window as its video input (AIPlaysAll_WindowVideo.h). A point of that
 *  picture is turned back into a point of the screen, and the mouse presses
 *  there, holds, or draws a line. After that it goes back to where it was.
 *
 *  It is the user's own mouse, so with care:
 *
 *    - only in the window that was chosen as the video input, found again by its
 *      title. Never a guess at another one;
 *    - the window that Windows says is at that point has to be that one. If
 *      another is in front of it, it is brought to the front, and if that did
 *      not help, nothing is pressed;
 *    - not while the user moves the mouse or holds one of its buttons;
 *    - when the user moves the mouse meanwhile, it lets go at once and leaves the
 *      mouse to the user.
 *
 *  Windows only (experimental). On Linux and macOS it says that it cannot.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_WindowTouch_H
#define PokemonAutomation_AIPlaysAll_WindowTouch_H

#include <chrono>
#include <functional>
#include <optional>
#include <string>
#include <vector>
#include "AIPlaysAll_WindowPicture.h"
#include "AIPlaysAll_WindowPlace.h"

namespace PokemonAutomation{
    class UnitTestDatabase;
namespace AIPlaysAll{


//  ---- Where a point of the picture is on the screen (no window is touched)

struct ScreenPoint{
    int x = 0;
    int y = 0;

    bool operator==(const ScreenPoint& other) const = default;
};

//  What the program of the window draws itself, without the title bar and the
//  borders: where that is on the screen, in pixels. Empty: not known.
PictureBox window_inside(const WindowPlace& place);

//  Where put_on_canvas() puts a part of this size.
PictureBox place_on_canvas(int width, int height, int canvas_width, int canvas_height);

//  The point of the screen that a point of the canvas (the picture of the video
//  input) shows. "part": the part of the screen that is on the canvas. nullopt:
//  the black around it, or outside of the canvas.
std::optional<ScreenPoint> canvas_to_screen(
    const PictureBox& part, int canvas_width, int canvas_height, double x, double y
);

//  The points on the way from one to the other, both included: at most "steps"
//  of them, and none twice in a row.
std::vector<ScreenPoint> line_points(ScreenPoint from, ScreenPoint to, int steps);

//  What Windows wants to hear for a point of the screen: 0 to 65535 over all
//  screens together ("origin", "size": where those begin, and how large they are
//  together), so that it comes out on the pixel itself.
int absolute_mouse(int position, int origin, int size);


//  ---- The mouse and the windows, as far as a touch needs them

class TouchDesktop{
public:
    virtual ~TouchDesktop() = default;

    //  Empty: it can be done on this computer. If not: why, in a sentence.
    virtual std::string why_not() const = 0;

    virtual std::vector<std::wstring> titles() = 0;
    virtual WindowHandle find(const std::wstring& title) = 0;
    virtual std::optional<WindowPlace> place(WindowHandle window) = 0;
    //  A press at this point goes to this window.
    virtual bool is_at(WindowHandle window, ScreenPoint point) = 0;
    //  In front of the others.
    virtual void bring_to_front(WindowHandle window) = 0;
    //  The window that had the keyboard before gets it back.
    virtual void give_back_front() = 0;

    virtual std::optional<ScreenPoint> mouse() = 0;
    //  The user holds a button of the mouse.
    virtual bool button_held() = 0;
    virtual void move(ScreenPoint point) = 0;
    //  Goes there and presses, in one go.
    virtual void press(ScreenPoint point) = 0;
    virtual void release() = 0;
};

//  The one of this computer.
TouchDesktop& this_desktop();

//  The window with this title, by the rule of the video input
//  (find_window_title()): that one, or none.
WindowHandle find_titled_window(TouchDesktop& desktop, const std::string& title);


//  ---- The touch

enum class TouchEnd{
    DONE,
    NOT_ON_THIS_SYSTEM,
    NO_WINDOW,          //  it is not open, or two could be meant
    MINIMIZED,
    OUTSIDE,            //  the point is not in the window
    COVERED,            //  another window is there, and stays there
    MOUSE_IN_USE,       //  the user is busy with it
    USER_MOVED,         //  the user took the mouse meanwhile
    NOT_TAKEN,          //  Windows did not move the mouse there
};
//  What came of it, in a sentence or two, for the AI and the log. Empty: DONE.
std::string touch_end_text(TouchEnd end);

struct WindowTouch{
    //  The title of the window, as the video input has it.
    std::string title;
    //  The point of the screen to press first, and then to go to, the button
    //  held. It is asked again with the window as it is at that moment. Empty:
    //  the point is not in the window (any more).
    std::function<std::vector<ScreenPoint>(const PictureBox& inside)> path;
    //  How long it is held, all together.
    std::chrono::milliseconds duration{100};
};

//  The shortest and the longest touch. A DS game reads the pen once a frame.
constexpr std::chrono::milliseconds TOUCH_AT_LEAST{50};
constexpr std::chrono::milliseconds TOUCH_AT_MOST{5000};

//  Does it. "wait" passes time, and may throw (the program was stopped): then
//  the mouse has let go. It takes at most about 6 seconds more than the touch.
TouchEnd touch_window(
    TouchDesktop& desktop, const WindowTouch& touch,
    const std::function<void(std::chrono::milliseconds)>& wait
);


void add_tests_WindowTouch(UnitTestDatabase& database);


}
}
#endif
