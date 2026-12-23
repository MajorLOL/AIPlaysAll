/*  AIPlaysAll Precise Wait
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>
#endif
#include "AIPlaysAll_PreciseWait.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


#ifdef _WIN32

#ifndef CREATE_WAITABLE_TIMER_HIGH_RESOLUTION
#define CREATE_WAITABLE_TIMER_HIGH_RESOLUTION 0x00000002
#endif

PreciseWait::PreciseWait()
    : m_timer(CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS))
    , m_event(CreateEventW(nullptr, FALSE, FALSE, nullptr))
{
    if (m_timer == nullptr){
        //  Before Windows 10 version 1803: the ordinary timer.
        m_timer = CreateWaitableTimerExW(nullptr, nullptr, 0, TIMER_ALL_ACCESS);
    }
}
PreciseWait::~PreciseWait(){
    if (m_timer != nullptr){
        CloseHandle(m_timer);
    }
    if (m_event != nullptr){
        CloseHandle(m_event);
    }
}
void PreciseWait::wait_until(std::unique_lock<Mutex>& lock, Clock::time_point time){
    lock.unlock();
    if (time == Clock::time_point::max()){
        WaitForSingleObject(m_event, INFINITE);
        lock.lock();
        return;
    }
    const long long hundred_ns = std::chrono::duration_cast<std::chrono::nanoseconds>(time - Clock::now()).count() / 100;
    if (hundred_ns > 0){
        LARGE_INTEGER due;
        due.QuadPart = -hundred_ns;     //  Negative: from now.
        if (m_timer != nullptr && SetWaitableTimer(m_timer, &due, 0, nullptr, nullptr, FALSE)){
            const HANDLE handles[] = {m_event, m_timer};
            WaitForMultipleObjects(2, handles, FALSE, INFINITE);
        }else{
            WaitForSingleObject(m_event, (DWORD)(hundred_ns / 10000 + 1));
        }
    }
    lock.lock();
}
void PreciseWait::wake(){
    SetEvent(m_event);
}

#else

PreciseWait::PreciseWait() = default;
PreciseWait::~PreciseWait() = default;

void PreciseWait::wait_until(std::unique_lock<Mutex>& lock, Clock::time_point time){
    lock.unlock();
    {
        std::unique_lock<Mutex> lg(m_lock);
        if (time == Clock::time_point::max()){
            m_cv.wait(lg, [this]{ return m_woken; });
        }else{
            m_cv.wait_until(lg, time, [this]{ return m_woken; });
        }
        m_woken = false;
    }
    lock.lock();
}
void PreciseWait::wake(){
    std::lock_guard<Mutex> lg(m_lock);
    m_woken = true;
    m_cv.notify_one();
}

#endif



}
}
