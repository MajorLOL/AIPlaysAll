/*  AIPlaysAll Window Place
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include "AIPlaysAll_WindowPlace.h"

#ifdef _WIN32

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <dwmapi.h>
#ifdef _MSC_VER
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "dwmapi.lib")
#endif

#endif

namespace PokemonAutomation{
namespace AIPlaysAll{


#ifdef _WIN32

namespace{

struct OtherWindow{
    HWND window;
    std::wstring title;
};

BOOL CALLBACK add_window(HWND window, LPARAM parameter){
    if (!IsWindowVisible(window)){
        return TRUE;
    }
    //  Not our own: asking for the title of a window of this process waits for
    //  its thread.
    DWORD process = 0;
    GetWindowThreadProcessId(window, &process);
    if (process == GetCurrentProcessId()){
        return TRUE;
    }
    //  A window that Windows keeps ready but does not show (an app that
    //  sleeps), and the small ones that tools put on the screen.
    DWORD cloaked = 0;
    if (SUCCEEDED(DwmGetWindowAttribute(window, DWMWA_CLOAKED, &cloaked, sizeof(cloaked))) && cloaked != 0){
        return TRUE;
    }
    if (GetWindowLongPtrW(window, GWL_EXSTYLE) & WS_EX_TOOLWINDOW){
        return TRUE;
    }
    wchar_t title[512];
    const int length = GetWindowTextW(window, title, 512);
    if (length > 0){
        reinterpret_cast<std::vector<OtherWindow>*>(parameter)->push_back(
            {window, std::wstring(title, (size_t)length)}
        );
    }
    return TRUE;
}
std::vector<OtherWindow> other_windows(){
    std::vector<OtherWindow> windows;
    EnumWindows(add_window, reinterpret_cast<LPARAM>(&windows));
    return windows;
}

}

std::vector<std::wstring> other_window_titles(){
    std::vector<std::wstring> titles;
    for (OtherWindow& window : other_windows()){
        titles.push_back(std::move(window.title));
    }
    return titles;
}
WindowHandle find_other_window(const std::wstring& title){
    for (const OtherWindow& window : other_windows()){
        if (window.title == title){
            return window.window;
        }
    }
    return nullptr;
}
std::optional<WindowPlace> window_place(WindowHandle handle){
    const HWND window = static_cast<HWND>(handle);
    if (window == nullptr || !IsWindow(window)){
        return std::nullopt;
    }
    WindowPlace place;
    place.minimized = IsIconic(window) != FALSE;
    if (place.minimized){
        return place;
    }

    //  The whole window as it is seen (without its shadow) and what the
    //  program draws in it, both on the screen.
    RECT whole;
    if (FAILED(DwmGetWindowAttribute(window, DWMWA_EXTENDED_FRAME_BOUNDS, &whole, sizeof(whole)))){
        return place;
    }
    place.x = (int)whole.left;
    place.y = (int)whole.top;
    place.width = (int)(whole.right - whole.left);
    place.height = (int)(whole.bottom - whole.top);
    RECT inside;
    POINT corner{0, 0};
    if (!GetClientRect(window, &inside) || !ClientToScreen(window, &corner)){
        return place;
    }
    WindowBorders borders;
    borders.left = (int)(corner.x - whole.left);
    borders.top = (int)(corner.y - whole.top);
    borders.right = (int)(whole.right - (corner.x + inside.right));
    borders.bottom = (int)(whole.bottom - (corner.y + inside.bottom));
    //  (It may move between the questions: then nothing is cut off, until the
    //  next look.)
    if (borders.left >= 0 && borders.top >= 0 && borders.right >= 0 && borders.bottom >= 0){
        place.borders = borders;
    }
    return place;
}
void ask_to_draw(WindowHandle window){
    if (window != nullptr){
        RedrawWindow(static_cast<HWND>(window), nullptr, nullptr, RDW_INVALIDATE | RDW_ALLCHILDREN);
    }
}

#else

std::vector<std::wstring> other_window_titles(){
    return {};
}
WindowHandle find_other_window(const std::wstring&){
    return nullptr;
}
std::optional<WindowPlace> window_place(WindowHandle){
    return std::nullopt;
}
void ask_to_draw(WindowHandle){}

#endif


}
}
