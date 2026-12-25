/*  Watchdog
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *      This class runs callbacks at specified intervals. The user can also
 *  delay the next call.
 *
 *  The primary use case here is watchdog timers. If nothing happens within a
 *  time window, fire a callback to sound an alarm. But if something does
 *  happen, delay it since there's nothing wrong.
 *
 */

#ifndef PokemonAutomation_Watchdog_H
#define PokemonAutomation_Watchdog_H

#include <stdint.h>
#include <map>
#include "Common/Cpp/Time.h"
#include "Common/Cpp/Concurrency/SpinLock.h"
#include "Common/Cpp/Concurrency/Mutex.h"
#include "Common/Cpp/Concurrency/ConditionVariable.h"
#include "Common/Cpp/Concurrency/AsyncTask.h"
#include "Common/Cpp/Concurrency/ThreadPool.h"

namespace PokemonAutomation{



struct WatchdogCallback{
    virtual void on_watchdog_timeout() = 0;
};


//  AIPlaysAll: Which timeout in a row resets a source that gives nothing (the
//  video and the audio use it): the 1st, 2nd, 4th and 8th, then every 12th.
//  With the default of 5 seconds: after 5, 10, 20 and 40 seconds, then once a
//  minute. "misses" counts from 1. The next frame or sound starts over.
//
//  A console that went to sleep, or a capture card that lost its signal or
//  its USB device, gives no video and no sound for hours. Every video reset
//  tears the camera down and builds it again on the GUI thread, and with a
//  device that is going away the camera driver can take seconds to answer or
//  not answer at all. Resetting every 5 seconds for hours (seen: 1,809 resets
//  in 3 hours) gives such a hang many chances and fills the log. An audio
//  reset also clears the stream history.
inline bool watchdog_should_reset(uint32_t misses){
    if (misses <= 2){
        return true;
    }
    if (misses < 12){
        return (misses & (misses - 1)) == 0;
    }
    return misses % 12 == 0;
}


class Watchdog{
public:
    Watchdog(ThreadPool& thread_pool);
    ~Watchdog();

    void stop() noexcept;

    //  Add a callback which will be called at the specified period.
    //  If callback already exists, the period will be overwritten and the next
    //  call will be set to (now + period).
    void add(WatchdogCallback& callback, std::chrono::milliseconds period);
    void remove(WatchdogCallback& callback) noexcept;
    bool try_remove(WatchdogCallback& callback) noexcept;

    //  Delay the specified callback. If the callback is current running, this
    //  function does nothing.
    void delay(WatchdogCallback& callback);                                     //  Delay by the set period.
    void delay(WatchdogCallback& callback, WallClock next_call);                //  Delay to timestamp.
    void delay(WatchdogCallback& callback, std::chrono::milliseconds delay);    //  Delay by specific duration.

    //
    //  All public methods are fully thread-safe with each other. (except the destructor)
    //
    //  The above methods add() and delay(), are fast and will return quickly.
    //  So it is safe to call them in semi-performance critical places.
    //  (The critical section involves one spin-lock acquisition and 3 map lookups.)
    //
    //  remove() will also return quickly unless the callback being removed
    //  is currently running. In that case, it will block until it is done
    //  running.
    //

private:
    using Schedule = std::multimap<WallClock, WatchdogCallback&>;

    struct Entry{
        WatchdogCallback& callback;
        std::chrono::milliseconds period;
        Schedule::iterator iter;
        Mutex lock;

        Entry(
            WatchdogCallback& p_callback,
            std::chrono::milliseconds p_period,
            Schedule::iterator p_iter
        )
            : callback(p_callback), period(p_period), iter(p_iter)
        {}
    };
    using CallbackMap = std::map<WatchdogCallback*, Entry>;

    //  Return true if the next call has moved up and we should signal.
    bool update_unprotected(CallbackMap::iterator iter, WallClock next_call);
    void thread_body();

private:
    bool m_stopped = false;
    CallbackMap m_callbacks;
    Schedule m_schedule;

    //  Nothing should ever acquire both locks at once.
    SpinLock m_state_lock;
    Mutex m_sleep_lock;

    ConditionVariable m_cv;
    AsyncTask m_thread;
};





}
#endif
