/*  AIPlaysAll Window Touch
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <format>
#include <utility>
#include <QString>
#include <QStringList>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "AIPlaysAll_WindowTouch.h"

#ifdef _WIN32

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#ifdef _MSC_VER
#pragma comment(lib, "user32.lib")
#endif

#endif

namespace PokemonAutomation{
namespace AIPlaysAll{

using std::chrono::milliseconds;


//  ---- Where a point of the picture is on the screen

PictureBox window_inside(const WindowPlace& place){
    if (place.minimized || place.width <= 0 || place.height <= 0){
        return PictureBox();
    }
    const PictureBox inside{
        place.x + place.borders.left,
        place.y + place.borders.top,
        place.width - place.borders.left - place.borders.right,
        place.height - place.borders.top - place.borders.bottom
    };
    return inside.empty() ? PictureBox() : inside;
}

PictureBox place_on_canvas(int width, int height, int canvas_width, int canvas_height){
    PictureBox to{0, 0, canvas_width, canvas_height};
    if (width <= 0 || height <= 0 || to.empty()){
        return PictureBox();
    }
    //  As put_on_canvas() does it (a test compares the two).
    const double shape = (double)width * canvas_height / ((double)height * canvas_width);
    if (shape < 0.985){
        to.width = std::max(1, (int)std::lround((double)width * canvas_height / height));
        to.x = (canvas_width - to.width) / 2;
    }else if (shape > 1.015){
        to.height = std::max(1, (int)std::lround((double)height * canvas_width / width));
        to.y = (canvas_height - to.height) / 2;
    }
    return to;
}

std::optional<ScreenPoint> canvas_to_screen(
    const PictureBox& part, int canvas_width, int canvas_height, double x, double y
){
    const PictureBox on_canvas = place_on_canvas(part.width, part.height, canvas_width, canvas_height);
    if (on_canvas.empty()){
        return std::nullopt;
    }
    const double inside_x = (x - on_canvas.x) / on_canvas.width;
    const double inside_y = (y - on_canvas.y) / on_canvas.height;
    //  (Also false for a number that is none.)
    if (!(inside_x >= 0 && inside_x < 1 && inside_y >= 0 && inside_y < 1)){
        return std::nullopt;
    }
    return ScreenPoint{
        part.x + std::min((int)(inside_x * part.width), part.width - 1),
        part.y + std::min((int)(inside_y * part.height), part.height - 1)
    };
}

std::vector<ScreenPoint> line_points(ScreenPoint from, ScreenPoint to, int steps){
    std::vector<ScreenPoint> points{from};
    for (int c = 1; c < steps; c++){
        const double part = (double)c / (steps - 1);
        const ScreenPoint point{
            from.x + (int)std::lround(part * (to.x - from.x)),
            from.y + (int)std::lround(part * (to.y - from.y))
        };
        if (!(point == points.back())){
            points.push_back(point);
        }
    }
    if (!(points.back() == to)){
        points.push_back(to);
    }
    return points;
}

int absolute_mouse(int position, int origin, int size){
    if (size <= 0){
        return 0;
    }
    //  Windows takes the pixel (n * size / 65536), rounded down: the middle of
    //  the pixel stays far from the next one.
    const long long pixel = std::clamp(position - origin, 0, size - 1);
    return (int)(((2 * pixel + 1) * 32768) / size);
}


//  ---- This computer

namespace{

#ifdef _WIN32

ScreenPoint to_point(const POINT& point){
    return {(int)point.x, (int)point.y};
}

class WindowsDesktop : public TouchDesktop{
public:
    virtual std::string why_not() const override{
        return "";
    }
    virtual std::vector<std::wstring> titles() override{
        return other_window_titles();
    }
    virtual WindowHandle find(const std::wstring& title) override{
        return find_other_window(title);
    }
    virtual std::optional<WindowPlace> place(WindowHandle window) override{
        return window_place(window);
    }
    virtual bool is_at(WindowHandle window, ScreenPoint point) override{
        const HWND there = WindowFromPoint(POINT{point.x, point.y});
        return there != nullptr && GetAncestor(there, GA_ROOT) == static_cast<HWND>(window);
    }
    virtual void bring_to_front(WindowHandle handle) override{
        const HWND window = static_cast<HWND>(handle);
        const HWND before = GetForegroundWindow();
        if (before != window){
            m_front_before = before;
        }
        //  Windows lets no program take the front from another one, but it does
        //  put a window above the others for a moment. (Without waiting for that
        //  program. A window that is always above the others stays so.)
        const bool always = (GetWindowLongPtrW(window, GWL_EXSTYLE) & WS_EX_TOPMOST) != 0;
        const UINT how = SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_ASYNCWINDOWPOS;
        SetWindowPos(window, HWND_TOPMOST, 0, 0, 0, 0, how);
        if (!always){
            SetWindowPos(window, HWND_NOTOPMOST, 0, 0, 0, 0, how);
        }
        SetForegroundWindow(window);
    }
    virtual void give_back_front() override{
        const HWND before = m_front_before;
        m_front_before = nullptr;
        if (before != nullptr && IsWindow(before) && !IsIconic(before)){
            SetForegroundWindow(before);
        }
    }

    virtual std::optional<ScreenPoint> mouse() override{
        POINT point;
        if (!GetCursorPos(&point)){
            //  (The lock screen, or a question of Windows itself.)
            return std::nullopt;
        }
        return to_point(point);
    }
    virtual bool button_held() override{
        for (int key : {VK_LBUTTON, VK_RBUTTON, VK_MBUTTON}){
            if (GetAsyncKeyState(key) & 0x8000){
                return true;
            }
        }
        return false;
    }
    virtual void move(ScreenPoint point) override{
        INPUT input = move_input(point);
        SendInput(1, &input, sizeof(INPUT));
    }
    virtual void press(ScreenPoint point) override{
        //  The one that Windows takes for the left button: with the buttons
        //  swapped (for the left hand) that is the right one.
        m_swapped = GetSystemMetrics(SM_SWAPBUTTON) != 0;
        INPUT inputs[2] = {move_input(point), INPUT()};
        inputs[1].type = INPUT_MOUSE;
        inputs[1].mi.dwFlags = m_swapped ? MOUSEEVENTF_RIGHTDOWN : MOUSEEVENTF_LEFTDOWN;
        //  What gets the keyboard by the press itself.
        const HWND before = GetForegroundWindow();
        const HWND there = WindowFromPoint(POINT{point.x, point.y});
        if (m_front_before == nullptr && before != nullptr && there != nullptr && GetAncestor(there, GA_ROOT) != before){
            m_front_before = before;
        }
        SendInput(2, inputs, sizeof(INPUT));
    }
    virtual void release() override{
        INPUT input = INPUT();
        input.type = INPUT_MOUSE;
        input.mi.dwFlags = m_swapped ? MOUSEEVENTF_RIGHTUP : MOUSEEVENTF_LEFTUP;
        SendInput(1, &input, sizeof(INPUT));
    }

private:
    static INPUT move_input(ScreenPoint point){
        INPUT input = INPUT();
        input.type = INPUT_MOUSE;
        input.mi.dx = absolute_mouse(point.x, GetSystemMetrics(SM_XVIRTUALSCREEN), GetSystemMetrics(SM_CXVIRTUALSCREEN));
        input.mi.dy = absolute_mouse(point.y, GetSystemMetrics(SM_YVIRTUALSCREEN), GetSystemMetrics(SM_CYVIRTUALSCREEN));
        input.mi.dwFlags = MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE | MOUSEEVENTF_VIRTUALDESK;
        return input;
    }

private:
    bool m_swapped = false;
    HWND m_front_before = nullptr;
};

#else

class NoDesktop : public TouchDesktop{
public:
    virtual std::string why_not() const override{
#ifdef __APPLE__
        return "Touches with the mouse work on Windows only: not on a Mac yet.";
#else
        return "Touches with the mouse work on Windows only: not on Linux yet.";
#endif
    }
    virtual std::vector<std::wstring> titles() override{ return {}; }
    virtual WindowHandle find(const std::wstring&) override{ return nullptr; }
    virtual std::optional<WindowPlace> place(WindowHandle) override{ return std::nullopt; }
    virtual bool is_at(WindowHandle, ScreenPoint) override{ return false; }
    virtual void bring_to_front(WindowHandle) override{}
    virtual void give_back_front() override{}
    virtual std::optional<ScreenPoint> mouse() override{ return std::nullopt; }
    virtual bool button_held() override{ return false; }
    virtual void move(ScreenPoint) override{}
    virtual void press(ScreenPoint) override{}
    virtual void release() override{}
};

#endif

}

TouchDesktop& this_desktop(){
#ifdef _WIN32
    static WindowsDesktop desktop;
#else
    static NoDesktop desktop;
#endif
    return desktop;
}


WindowHandle find_titled_window(TouchDesktop& desktop, const std::string& title){
    const std::vector<std::wstring> titles = desktop.titles();
    QStringList list;
    for (const std::wstring& one : titles){
        list += QString::fromStdWString(one);
    }
    const int index = find_window_title(list, QString::fromStdString(title));
    return index < 0 ? nullptr : desktop.find(titles[(size_t)index]);
}


//  ---- The touch

std::string touch_end_text(TouchEnd end){
    switch (end){
    case TouchEnd::DONE:
        return "";
    case TouchEnd::NOT_ON_THIS_SYSTEM:
        return "Touches with the mouse work on Windows only, not on this system yet.";
    case TouchEnd::NO_WINDOW:
        return "The window of the video input was not found: it is closed, or its title is not the same any more.";
    case TouchEnd::MINIMIZED:
        return "The window is minimized. The user has to bring it back.";
    case TouchEnd::OUTSIDE:
        return "That point is not in the window as it is now: it was made smaller or moved off the screen.";
    case TouchEnd::COVERED:
        return "Another window is in front of that point and stays there, so nothing was pressed. The user has to "
            "move that window aside.";
    case TouchEnd::MOUSE_IN_USE:
        return "The user is busy with the mouse, so nothing was pressed. Try it again in a moment.";
    case TouchEnd::USER_MOVED:
        return "Stopped halfway: the user moved the mouse, and it was let go at once. The touch may have been too "
            "short, or have ended somewhere else.";
    case TouchEnd::NOT_TAKEN:
        return "Windows did not let this program press the mouse there. That happens when the emulator runs as "
            "administrator and this program does not, or when the screen is locked.";
    }
    return "";
}

namespace{

//  The user's hand is off the mouse when it stood still this long, and it is
//  waited for at most this long.
constexpr milliseconds STILL_FOR{300};
constexpr milliseconds WAIT_FOR_STILL{4000};
constexpr milliseconds LOOK_EVERY{10};
//  A window that comes to the front.
constexpr milliseconds FRONT_WAIT{200};
constexpr int FRONT_TRIES = 3;
//  Between the end of the touch and the way back of the mouse: a program that
//  reads the mouse once a frame has to see where it was let go.
constexpr milliseconds BEFORE_BACK{50};

//  Rounding, and nothing a hand does.
bool about_there(ScreenPoint first, ScreenPoint second){
    return std::abs(first.x - second.x) <= 2 && std::abs(first.y - second.y) <= 2;
}

//  Lets go whatever happens.
class Held{
public:
    explicit Held(TouchDesktop& desktop)
        : m_desktop(desktop)
    {}
    ~Held(){
        let_go();
    }
    void press(ScreenPoint point){
        m_held = true;
        m_desktop.press(point);
    }
    void let_go(){
        if (m_held){
            m_held = false;
            m_desktop.release();
        }
    }

private:
    TouchDesktop& m_desktop;
    bool m_held = false;
};

}

TouchEnd touch_window(
    TouchDesktop& desktop, const WindowTouch& touch,
    const std::function<void(milliseconds)>& wait
){
    if (!desktop.why_not().empty()){
        return TouchEnd::NOT_ON_THIS_SYSTEM;
    }
    const WindowHandle window = find_titled_window(desktop, touch.title);
    if (window == nullptr){
        return TouchEnd::NO_WINDOW;
    }

    //  Not under the hand of the user.
    std::optional<ScreenPoint> home = desktop.mouse();
    milliseconds still(0);
    for (milliseconds waited(0); still < STILL_FOR; waited += LOOK_EVERY){
        if (waited >= WAIT_FOR_STILL){
            return TouchEnd::MOUSE_IN_USE;
        }
        wait(LOOK_EVERY);
        const std::optional<ScreenPoint> now = desktop.mouse();
        still = now && now == home && !desktop.button_held() ? still + LOOK_EVERY : milliseconds(0);
        home = now;
    }

    //  Where the window is now, and whether it is in front there.
    std::vector<ScreenPoint> path;
    bool in_front = false;
    for (int tries = 0; !in_front && tries <= FRONT_TRIES; tries++){
        if (tries > 0){
            desktop.bring_to_front(window);
            wait(FRONT_WAIT);
        }
        const std::optional<WindowPlace> place = desktop.place(window);
        if (!place){
            return TouchEnd::NO_WINDOW;
        }
        if (place->minimized){
            return TouchEnd::MINIMIZED;
        }
        const PictureBox inside = window_inside(*place);
        path = inside.empty() ? std::vector<ScreenPoint>() : touch.path(inside);
        if (path.empty()){
            return TouchEnd::OUTSIDE;
        }
        in_front = std::all_of(path.begin(), path.end(), [&](ScreenPoint point){
            return desktop.is_at(window, point);
        });
    }
    if (!in_front){
        desktop.give_back_front();
        return TouchEnd::COVERED;
    }

    TouchEnd end = TouchEnd::DONE;
    {
        Held held(desktop);
        const milliseconds duration = std::clamp(touch.duration, TOUCH_AT_LEAST, TOUCH_AT_MOST);
        size_t index = 0;
        held.press(path[0]);
        for (milliseconds passed(0); passed < duration && end == TouchEnd::DONE; passed += LOOK_EVERY){
            wait(LOOK_EVERY);
            const std::optional<ScreenPoint> now = desktop.mouse();
            if (!now || !about_there(*now, path[index])){
                //  Where it was before the press: it never went.
                end = passed == milliseconds(0) && (!now || now == home) ? TouchEnd::NOT_TAKEN : TouchEnd::USER_MOVED;
                break;
            }
            //  Along the line, and at its end a moment before it is let go.
            const size_t next = std::min(
                (size_t)((passed + LOOK_EVERY).count() * (long long)path.size() / std::max<long long>(1, (duration * 9 / 10).count())),
                path.size() - 1
            );
            if (next != index){
                if (!desktop.is_at(window, path[next])){
                    end = TouchEnd::COVERED;
                    break;
                }
                index = next;
                desktop.move(path[index]);
            }
        }
    }

    //  Back to where it was, unless the user has it.
    if (end != TouchEnd::USER_MOVED && end != TouchEnd::NOT_TAKEN){
        wait(BEFORE_BACK);
        const std::optional<ScreenPoint> now = desktop.mouse();
        if (now && home && std::any_of(path.begin(), path.end(), [&](ScreenPoint point){ return about_there(*now, point); })){
            desktop.move(*home);
        }
    }
    desktop.give_back_front();
    return end;
}


//  ---- Tests, with a made-up desktop

namespace{


class MadeUpDesktop : public TouchDesktop{
public:
    virtual std::string why_not() const override{
        return can ? "" : "Not here.";
    }
    virtual std::vector<std::wstring> titles() override{
        return {L"Notes", L"[60/60] Emulator 1.0"};
    }
    virtual WindowHandle find(const std::wstring& title) override{
        return title == L"[60/60] Emulator 1.0" ? this : nullptr;
    }
    virtual std::optional<WindowPlace> place(WindowHandle) override{
        return window;
    }
    virtual bool is_at(WindowHandle, ScreenPoint point) override{
        const PictureBox inside = window_inside(window);
        const bool in = point.x >= inside.x && point.x < inside.x + inside.width &&
            point.y >= inside.y && point.y < inside.y + inside.height;
        return in && !covered;
    }
    virtual void bring_to_front(WindowHandle) override{
        fronts++;
        covered = covered && stays_covered;
    }
    virtual void give_back_front() override{
        fronts_back++;
    }
    virtual std::optional<ScreenPoint> mouse() override{
        return at;
    }
    virtual bool button_held() override{
        return held_by_user;
    }
    virtual void move(ScreenPoint point) override{
        if (!locked){
            at = point;
        }
        way.push_back(point);
    }
    virtual void press(ScreenPoint point) override{
        move(point);
        pressed_at = point;
        down = true;
        presses++;
    }
    virtual void release() override{
        released_at = at;
        down = false;
    }

    bool can = true;
    WindowPlace window{false, 100, 50, 274, 445, {9, 38, 9, 9}};
    bool covered = false;
    bool stays_covered = false;
    bool held_by_user = false;
    bool locked = false;
    ScreenPoint at{900, 800};

    int fronts = 0;
    int fronts_back = 0;
    int presses = 0;
    bool down = false;
    ScreenPoint pressed_at;
    ScreenPoint released_at;
    std::vector<ScreenPoint> way;
    milliseconds held{0};
    milliseconds passed{0};
    //  Something that happens after this time.
    std::function<void(MadeUpDesktop&)> event;
    milliseconds event_at{0};

    void pass(milliseconds duration){
        passed += duration;
        if (down){
            held += duration;
        }
        if (event && passed >= event_at){
            event(*this);
            event = nullptr;
        }
    }
};

TouchEnd do_touch(MadeUpDesktop& desktop, const std::string& title, ScreenPoint from, ScreenPoint to, milliseconds duration){
    WindowTouch touch;
    touch.title = title;
    touch.duration = duration;
    //  Points of the inside of the window.
    touch.path = [&](const PictureBox& inside){
        return line_points({inside.x + from.x, inside.y + from.y}, {inside.x + to.x, inside.y + to.y}, 20);
    };
    return touch_window(desktop, touch, [&](milliseconds time){ desktop.pass(time); });
}


class Test_TouchPlace : public UnitTest{
public:
    Test_TouchPlace()
        : UnitTest("AIPlaysAll::WindowTouch - from the picture to the screen")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        //  Where put_on_canvas() really puts a part, and where it is said to be.
        struct Size{
            int width;
            int height;
        };
        for (const Size& size : {Size{256, 406}, Size{512, 214}, Size{800, 900}, Size{1920, 1017}, Size{1920, 1080}, Size{37, 500}}){
            std::vector<uint32_t> pixels((size_t)size.width * (size_t)size.height, 0xffffffff);
            RawPicture raw;
            raw.data = (const uint8_t*)pixels.data();
            raw.bytes_per_row = (size_t)size.width * 4;
            raw.width = size.width;
            raw.height = size.height;
            const ImageRGB32 canvas = put_on_canvas(raw, {0, 0, size.width, size.height}, 1280, 720);
            const PictureBox box = place_on_canvas(size.width, size.height, 1280, 720);
            for (int side = 0; side < 4; side++){
                const int x = side == 0 ? box.x : side == 1 ? box.x + box.width - 1 : box.x + box.width / 2;
                const int y = side == 2 ? box.y : side == 3 ? box.y + box.height - 1 : box.y + box.height / 2;
                const int outside_x = side == 0 ? x - 1 : side == 1 ? x + 1 : x;
                const int outside_y = side == 2 ? y - 1 : side == 3 ? y + 1 : y;
                const bool in_canvas = outside_x >= 0 && outside_x < 1280 && outside_y >= 0 && outside_y < 720;
                if ((canvas.pixel((size_t)x, (size_t)y) & 0xff) < 0x80 ||
                    (in_canvas && (canvas.pixel((size_t)outside_x, (size_t)outside_y) & 0xff) > 0x80)
                ){
                    return std::format("a window of {} x {} is somewhere else on the canvas (side {})", size.width, size.height, side);
                }
            }
        }

        //  The middle and the corners, there and back.
        const PictureBox part{100, 200, 256, 406};
        const PictureBox box = place_on_canvas(part.width, part.height, 1920, 1080);
        const std::optional<ScreenPoint> middle = canvas_to_screen(part, 1920, 1080, 960, 540);
        if (!middle || std::abs(middle->x - 228) > 1 || std::abs(middle->y - 403) > 1){
            return "the middle of the picture";
        }
        const std::optional<ScreenPoint> first = canvas_to_screen(part, 1920, 1080, box.x + 0.5, box.y + 0.5);
        const std::optional<ScreenPoint> last = canvas_to_screen(part, 1920, 1080, box.x + box.width - 0.5, box.y + box.height - 0.5);
        if (!first || !last || !(*first == ScreenPoint{100, 200}) || !(*last == ScreenPoint{355, 605})){
            return "the corners of the window";
        }
        if (canvas_to_screen(part, 1920, 1080, box.x - 2, 540) || canvas_to_screen(part, 1920, 1080, 960, 1080) ||
            canvas_to_screen(PictureBox(), 1920, 1080, 960, 540)
        ){
            return "a point beside the window";
        }
        WindowPlace place{false, 100, 50, 274, 445, {9, 38, 9, 9}};
        if (!(window_inside(place) == PictureBox{109, 88, 256, 398})){
            return "the inside of a window";
        }
        place.minimized = true;
        if (!window_inside(place).empty()){
            return "the inside of a minimized window";
        }

        const std::vector<ScreenPoint> line = line_points({0, 0}, {100, 50}, 11);
        if (line.size() != 11 || !(line.front() == ScreenPoint{0, 0}) || !(line.back() == ScreenPoint{100, 50}) || !(line[5] == ScreenPoint{50, 25})){
            return "the points of a line";
        }
        if (line_points({7, 7}, {7, 7}, 20).size() != 1 || line_points({0, 0}, {2, 0}, 20).size() != 3){
            return "a point twice in a line";
        }

        //  Windows makes a pixel of it again: (n * size) >> 16.
        for (int size : {1280, 1920, 2560, 3840, 5760}){
            for (int pixel = 0; pixel < size; pixel++){
                const int number = absolute_mouse(pixel - 1920, -1920, size);
                if (number < 0 || number > 65535 || (int)(((long long)number * size) >> 16) != pixel){
                    return std::format("pixel {} of {} is not hit", pixel, size);
                }
            }
        }
        return true;
    }
};

class Test_Touch : public UnitTest{
public:
    Test_Touch()
        : UnitTest("AIPlaysAll::WindowTouch - a touch, and when there is none")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        const std::string TITLE = "[59/60] Emulator 1.0";
        const auto check = [](MadeUpDesktop& desktop, TouchEnd end, TouchEnd wanted, int presses, const char* what) -> std::string{
            if (end != wanted || desktop.presses != presses || desktop.down){
                return std::format("{}: ended with {}, {} presses{}", what, (int)end, desktop.presses, desktop.down ? ", and it holds" : "");
            }
            return "";
        };
        std::string error;
        {
            MadeUpDesktop desktop;
            const TouchEnd end = do_touch(desktop, TITLE, {30, 300}, {30, 300}, milliseconds(100));
            error = check(desktop, end, TouchEnd::DONE, 1, "a touch");
            if (error.empty() && !(desktop.pressed_at == ScreenPoint{139, 388})){
                error = "a touch at the wrong place";
            }
            if (error.empty() && (desktop.held != milliseconds(100) || !(desktop.at == ScreenPoint{900, 800}) || desktop.fronts != 0)){
                error = "a touch: how long, or the mouse did not go back";
            }
        }
        if (error.empty()){
            MadeUpDesktop desktop;
            const TouchEnd end = do_touch(desktop, TITLE, {30, 300}, {130, 340}, milliseconds(500));
            error = check(desktop, end, TouchEnd::DONE, 1, "a line");
            if (error.empty() && (!(desktop.released_at == ScreenPoint{239, 428}) || desktop.way.size() < 15 || !(desktop.at == ScreenPoint{900, 800}))){
                error = "a line: it did not end where it should";
            }
        }
        if (error.empty()){
            MadeUpDesktop desktop;
            desktop.can = false;
            error = check(desktop, do_touch(desktop, TITLE, {1, 1}, {1, 1}, milliseconds(100)), TouchEnd::NOT_ON_THIS_SYSTEM, 0, "another system");
        }
        if (error.empty()){
            MadeUpDesktop desktop;
            error = check(desktop, do_touch(desktop, "Another", {1, 1}, {1, 1}, milliseconds(100)), TouchEnd::NO_WINDOW, 0, "no window");
        }
        if (error.empty()){
            MadeUpDesktop desktop;
            desktop.window.minimized = true;
            error = check(desktop, do_touch(desktop, TITLE, {1, 1}, {1, 1}, milliseconds(100)), TouchEnd::MINIMIZED, 0, "a minimized window");
        }
        if (error.empty()){
            MadeUpDesktop desktop;
            desktop.covered = true;
            error = check(desktop, do_touch(desktop, TITLE, {1, 1}, {1, 1}, milliseconds(100)), TouchEnd::DONE, 1, "a window behind another");
        }
        if (error.empty()){
            MadeUpDesktop desktop;
            desktop.covered = true;
            desktop.stays_covered = true;
            error = check(desktop, do_touch(desktop, TITLE, {1, 1}, {1, 1}, milliseconds(100)), TouchEnd::COVERED, 0, "a window that stays behind another");
        }
        if (error.empty()){
            MadeUpDesktop desktop;
            error = check(desktop, do_touch(desktop, TITLE, {1, 1}, {600, 1}, milliseconds(100)), TouchEnd::COVERED, 0, "a line out of the window");
        }
        if (error.empty()){
            MadeUpDesktop desktop;
            desktop.held_by_user = true;
            error = check(desktop, do_touch(desktop, TITLE, {1, 1}, {1, 1}, milliseconds(100)), TouchEnd::MOUSE_IN_USE, 0, "a user who holds the mouse");
            if (error.empty() && desktop.passed > milliseconds(4500)){
                error = "a user who holds the mouse: waited too long";
            }
        }
        if (error.empty()){
            MadeUpDesktop desktop;
            desktop.held_by_user = true;
            desktop.event_at = milliseconds(1000);
            desktop.event = [](MadeUpDesktop& now){ now.held_by_user = false; };
            error = check(desktop, do_touch(desktop, TITLE, {1, 1}, {1, 1}, milliseconds(100)), TouchEnd::DONE, 1, "a user who lets go of the mouse");
        }
        if (error.empty()){
            MadeUpDesktop desktop;
            desktop.event_at = milliseconds(600);
            desktop.event = [](MadeUpDesktop& now){ now.at = {500, 500}; };
            error = check(desktop, do_touch(desktop, TITLE, {1, 1}, {1, 1}, milliseconds(1000)), TouchEnd::USER_MOVED, 1, "a user who takes the mouse");
            //  It is the user's now: not back.
            if (error.empty() && (!(desktop.at == ScreenPoint{500, 500}) || desktop.held > milliseconds(400))){
                error = "a user who takes the mouse: it was moved back, or not let go at once";
            }
        }
        if (error.empty()){
            MadeUpDesktop desktop;
            desktop.locked = true;
            error = check(desktop, do_touch(desktop, TITLE, {1, 1}, {1, 1}, milliseconds(1000)), TouchEnd::NOT_TAKEN, 1, "a desktop that takes nothing");
        }
        if (error.empty()){
            //  Stop, in the middle of a touch.
            MadeUpDesktop desktop;
            desktop.event_at = milliseconds(500);
            desktop.event = [](MadeUpDesktop&){ throw OperationCancelledException(); };
            bool thrown = false;
            try{
                do_touch(desktop, TITLE, {1, 1}, {1, 1}, milliseconds(2000));
            }catch (OperationCancelledException&){
                thrown = true;
            }
            if (!thrown || desktop.presses != 1 || desktop.down){
                error = "Stop during a touch: the mouse still holds";
            }
        }
        if (error.empty()){
            for (TouchEnd end : {
                TouchEnd::NOT_ON_THIS_SYSTEM, TouchEnd::NO_WINDOW, TouchEnd::MINIMIZED, TouchEnd::OUTSIDE, TouchEnd::COVERED,
                TouchEnd::MOUSE_IN_USE, TouchEnd::USER_MOVED, TouchEnd::NOT_TAKEN,
            }){
                if (touch_end_text(end).empty()){
                    error = std::format("no words for the end {}", (int)end);
                }
            }
        }
#ifndef _WIN32
        if (error.empty()){
            WindowTouch touch;
            touch.title = TITLE;
            if (touch_window(this_desktop(), touch, [](milliseconds){}) != TouchEnd::NOT_ON_THIS_SYSTEM){
                error = "this system says that it can touch";
            }
        }
#endif
        if (!error.empty()){
            return error;
        }
        return true;
    }
};


}

void add_tests_WindowTouch(UnitTestDatabase& database){
    database.add<Test_TouchPlace>();
    database.add<Test_Touch>();
}


}
}
