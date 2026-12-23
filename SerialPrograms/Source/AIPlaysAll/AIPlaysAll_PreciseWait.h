/*  AIPlaysAll Precise Wait
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Waits until a time, to within about a millisecond, or until another thread
 *  says that something changed. A condition variable does the same, but on
 *  Windows it wakes on the tick of the system's clock, up to 15.6 ms late:
 *  too late for the buttons of a controller that this computer plays itself
 *  (with a board, the board keeps the time).
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_PreciseWait_H
#define PokemonAutomation_AIPlaysAll_PreciseWait_H

#include <chrono>
#include <mutex>
#include "Common/Cpp/Concurrency/ConditionVariable.h"
#include "Common/Cpp/Concurrency/Mutex.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


//  One thread waits, any thread may wake it.
class PreciseWait{
public:
    //  The clock of the computer can be set while a button is held down; this
    //  one only goes forward.
    using Clock = std::chrono::steady_clock;

    PreciseWait();
    ~PreciseWait();
    PreciseWait(const PreciseWait&) = delete;
    void operator=(const PreciseWait&) = delete;

    //  Waits until "time" (time_point::max(): only until wake()). "lock" is
    //  open while it waits. It may return early: look at the clock again.
    void wait_until(std::unique_lock<Mutex>& lock, Clock::time_point time);

    //  Ends the wait, or the next one if none is going on.
    void wake();


private:
#ifdef _WIN32
    //  Handles of Windows: a timer of high resolution and an event.
    void* m_timer;
    void* m_event;
#else
    Mutex m_lock;
    ConditionVariable m_cv;
    bool m_woken = false;
#endif
};



}
}
#endif
