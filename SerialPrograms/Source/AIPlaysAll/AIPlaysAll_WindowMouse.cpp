/*  AIPlaysAll Window Mouse
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <stdint.h>
#include <algorithm>
#include "AIPlaysAll_WindowMouse.h"

#ifdef _WIN32

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#ifdef _MSC_VER
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "advapi32.lib")
#endif

#endif

namespace PokemonAutomation{
namespace AIPlaysAll{


int to_mouse_units(int place, int start, int size){
    if (size <= 0){
        return 0;
    }
    //  The middle of the pixel, so that it is that pixel again after Windows
    //  rounded it.
    const int64_t units = ((int64_t)place - start) * 65536 + 32768;
    return (int)std::clamp<int64_t>(units / size, 0, 65535);
}


#ifdef _WIN32

namespace{

//  "known" is false when Windows does not say.
struct Elevation{
    bool known = false;
    bool elevated = false;
};
Elevation elevation_of(HANDLE process){
    Elevation ret;
    HANDLE token = nullptr;
    if (!OpenProcessToken(process, TOKEN_QUERY, &token)){
        return ret;
    }
    TOKEN_ELEVATION elevation = {};
    DWORD size = 0;
    if (GetTokenInformation(token, TokenElevation, &elevation, sizeof(elevation), &size)){
        ret.known = true;
        ret.elevated = elevation.TokenIsElevated != 0;
    }
    CloseHandle(token);
    return ret;
}

}

bool window_is_in_front(WindowHandle window){
    return window != nullptr && GetForegroundWindow() == static_cast<HWND>(window);
}
void bring_window_to_front(WindowHandle handle){
    const HWND window = static_cast<HWND>(handle);
    if (window == nullptr){
        return;
    }
    if (IsIconic(window)){
        ShowWindowAsync(window, SW_RESTORE);
    }
    SetForegroundWindow(window);
}
bool window_is_at(WindowHandle window, const QPoint& place){
    const HWND at = WindowFromPoint(POINT{place.x(), place.y()});
    return at != nullptr && GetAncestor(at, GA_ROOT) == static_cast<HWND>(window);
}
bool window_refuses_input(WindowHandle window){
    const Elevation own = elevation_of(GetCurrentProcess());
    if (own.known && own.elevated){
        return false;
    }
    DWORD id = 0;
    GetWindowThreadProcessId(static_cast<HWND>(window), &id);
    const HANDLE process = id == 0 ? nullptr : OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, id);
    if (process == nullptr){
        return true;
    }
    //  (An administrator's program does not show its token to one that is not:
    //  not known, and that is the answer too.)
    const Elevation other = elevation_of(process);
    CloseHandle(process);
    return !other.known || other.elevated;
}

QPoint mouse_place(){
    POINT place{0, 0};
    GetCursorPos(&place);
    return QPoint((int)place.x, (int)place.y);
}
void move_mouse_to(const QPoint& place){
    INPUT input = {};
    input.type = INPUT_MOUSE;
    input.mi.dx = to_mouse_units(place.x(), GetSystemMetrics(SM_XVIRTUALSCREEN), GetSystemMetrics(SM_CXVIRTUALSCREEN));
    input.mi.dy = to_mouse_units(place.y(), GetSystemMetrics(SM_YVIRTUALSCREEN), GetSystemMetrics(SM_CYVIRTUALSCREEN));
    input.mi.dwFlags = MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE | MOUSEEVENTF_VIRTUALDESK;
    SendInput(1, &input, sizeof(INPUT));
}
void press_mouse(bool down){
    INPUT input = {};
    input.type = INPUT_MOUSE;
    if (GetSystemMetrics(SM_SWAPBUTTON)){
        input.mi.dwFlags = down ? MOUSEEVENTF_RIGHTDOWN : MOUSEEVENTF_RIGHTUP;
    }else{
        input.mi.dwFlags = down ? MOUSEEVENTF_LEFTDOWN : MOUSEEVENTF_LEFTUP;
    }
    SendInput(1, &input, sizeof(INPUT));
}
void press_escape(bool down){
    INPUT input = {};
    input.type = INPUT_KEYBOARD;
    input.ki.wVk = VK_ESCAPE;
    input.ki.wScan = (WORD)MapVirtualKeyW(VK_ESCAPE, MAPVK_VK_TO_VSC);
    input.ki.dwFlags = down ? 0 : KEYEVENTF_KEYUP;
    SendInput(1, &input, sizeof(INPUT));
}

#else

bool window_is_in_front(WindowHandle){
    return false;
}
void bring_window_to_front(WindowHandle){}
bool window_is_at(WindowHandle, const QPoint&){
    return false;
}
bool window_refuses_input(WindowHandle){
    return true;
}
QPoint mouse_place(){
    return QPoint();
}
void move_mouse_to(const QPoint&){}
void press_mouse(bool){}
void press_escape(bool){}

#endif


}
}
