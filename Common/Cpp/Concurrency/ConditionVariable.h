/*  Condition Variable
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#ifndef PokemonAutomation_Concurrency_ConditionVariable_H
#define PokemonAutomation_Concurrency_ConditionVariable_H

#include "Qt6.9ThreadBugWorkaround.h"

//  Note from Kuro (2026/08/15): I think it's ok to disable this workaround for
//  mutex and conditional_variable since we're completely leaking the thread.
//  So the parasitic adoption should dangle these sync classes.
#if 0 //def PA_ENABLE_QT_ADOPTION_WORKAROUND

#include <mutex>
#include <QWaitCondition>

//#include <iostream>
//using std::cout;
//using std::endl;

namespace PokemonAutomation{

class ConditionVariable{
public:
    void notify_one(){
        m_cv.notify_one();
    }
    void notify_all(){
        m_cv.notify_all();
    }

    void wait(std::unique_lock<QMutex>& lock){
        m_cv.wait(lock.mutex());
    }
    template <class Predicate>
    void wait(std::unique_lock<QMutex>& lock, Predicate pred){
        while (!pred()){
            m_cv.wait(lock.mutex());
        }
    }

    template <class Rep, class Period>
    bool wait_for(
        std::unique_lock<QMutex>& lock,
        const std::chrono::duration<Rep, Period>& rel_time
    ){
        return m_cv.wait(lock.mutex(), rel_time);
    }
    template <class Rep, class Period, class Predicate>
    bool wait_for(
        std::unique_lock<QMutex>& lock,
        const std::chrono::duration<Rep, Period>& rel_time,
        Predicate pred
    ){
        if (rel_time == std::chrono::duration<Rep, Period>::max()){
            while (!pred()){
                m_cv.wait(lock.mutex());
            }
            return true;
        }
        auto abs_time = std::chrono::system_clock::now() + rel_time;
        while (true){
            if (pred()){
                return true;
            }
            if (!m_cv.wait(lock.mutex(), abs_time - std::chrono::system_clock::now())){
                return false;
            }
        }
    }

    template <class Clock, class Duration>
    std::cv_status wait_until(
        std::unique_lock<QMutex>& lock,
        const std::chrono::time_point<Clock, Duration>& abs_time
    ){
        if (abs_time == std::chrono::time_point<Clock, Duration>::max()){
            m_cv.wait(lock.mutex());
            return std::cv_status::no_timeout;
        }
        return m_cv.wait(lock.mutex(), abs_time - std::chrono::system_clock::now())
            ? std::cv_status::no_timeout
            : std::cv_status::timeout;
    }
    template <class Clock, class Duration, class Predicate>
    bool wait_until(
        std::unique_lock<QMutex>& lock,
        const std::chrono::time_point<Clock, Duration>& abs_time,
        Predicate pred
    ){
        if (abs_time == std::chrono::time_point<Clock, Duration>::max()){
            while (!pred()){
                m_cv.wait(lock.mutex());
            }
            return true;
        }
        while (true){
            if (pred()){
                return true;
            }
            if (!m_cv.wait(lock.mutex(), abs_time - std::chrono::system_clock::now())){
                return false;
            }
        }
    }


private:
    QWaitCondition m_cv;
};

}

#else

#include <chrono>
#include <condition_variable>
#include <mutex>
#include <type_traits>
#include "VirtualClock.h"

namespace PokemonAutomation{


//  AIPlaysAll: std::condition_variable, except that its waits go by the
//  virtual clock (VirtualClock.h) when a tool turned that on.
class ConditionVariable{
public:
    ConditionVariable() = default;
    ConditionVariable(const ConditionVariable&) = delete;
    ConditionVariable& operator=(const ConditionVariable&) = delete;

    void notify_one() noexcept{
        m_cv.notify_one();
        if (VirtualClock* clock = virtual_clock()){
            clock->notify_one(this);
        }
    }
    void notify_all() noexcept{
        m_cv.notify_all();
        if (VirtualClock* clock = virtual_clock()){
            clock->notify_all(this);
        }
    }

    void wait(std::unique_lock<std::mutex>& lock){
        if (VirtualClock* clock = virtual_clock()){
            clock->wait_until(this, lock, VirtualClock::NEVER);
            return;
        }
        m_cv.wait(lock);
    }
    template <class Predicate>
    void wait(std::unique_lock<std::mutex>& lock, Predicate pred){
        while (!pred()){
            wait(lock);
        }
    }

    template <class Clock, class Duration>
    std::cv_status wait_until(
        std::unique_lock<std::mutex>& lock,
        const std::chrono::time_point<Clock, Duration>& abs_time
    ){
        if (VirtualClock* clock = virtual_clock()){
            return clock->wait_until(this, lock, deadline(*clock, abs_time))
                ? std::cv_status::no_timeout
                : std::cv_status::timeout;
        }
        return m_cv.wait_until(lock, abs_time);
    }
    template <class Clock, class Duration, class Predicate>
    bool wait_until(
        std::unique_lock<std::mutex>& lock,
        const std::chrono::time_point<Clock, Duration>& abs_time,
        Predicate pred
    ){
        if (VirtualClock* clock = virtual_clock()){
            return wait_virtual(*clock, lock, deadline(*clock, abs_time), pred);
        }
        return m_cv.wait_until(lock, abs_time, std::move(pred));
    }

    template <class Rep, class Period>
    std::cv_status wait_for(
        std::unique_lock<std::mutex>& lock,
        const std::chrono::duration<Rep, Period>& rel_time
    ){
        if (VirtualClock* clock = virtual_clock()){
            return clock->wait_until(this, lock, deadline(*clock, rel_time))
                ? std::cv_status::no_timeout
                : std::cv_status::timeout;
        }
        return m_cv.wait_for(lock, rel_time);
    }
    template <class Rep, class Period, class Predicate>
    bool wait_for(
        std::unique_lock<std::mutex>& lock,
        const std::chrono::duration<Rep, Period>& rel_time,
        Predicate pred
    ){
        if (VirtualClock* clock = virtual_clock()){
            return wait_virtual(*clock, lock, deadline(*clock, rel_time), pred);
        }
        return m_cv.wait_for(lock, rel_time, std::move(pred));
    }


private:
    template <class Rep, class Period>
    static VirtualClock::TimePoint deadline(
        const VirtualClock& clock, const std::chrono::duration<Rep, Period>& rel_time
    ){
        //  A wait of more than a century has no end (and would not fit).
        if (std::chrono::duration<double>(rel_time) > std::chrono::hours(24 * 365 * 100)){
            return VirtualClock::NEVER;
        }
        return clock.now() + std::chrono::ceil<VirtualClock::Duration>(rel_time);
    }
    template <class Clock, class Duration>
    static VirtualClock::TimePoint deadline(
        const VirtualClock& clock, const std::chrono::time_point<Clock, Duration>& abs_time
    ){
        if constexpr (std::is_same_v<std::chrono::time_point<Clock, Duration>, VirtualClock::TimePoint>){
            return abs_time;
        }else if (abs_time == std::chrono::time_point<Clock, Duration>::max()){
            return VirtualClock::NEVER;
        }else if constexpr (std::is_same_v<Clock, VirtualClock::TimePoint::clock>){
            //  current_time() plus something in other units.
            return std::chrono::ceil<VirtualClock::Duration>(abs_time);
        }else{
            //  A moment on another clock (steady_clock) is one as far from now.
            return deadline(clock, abs_time - Clock::now());
        }
    }
    template <class Predicate>
    bool wait_virtual(
        VirtualClock& clock,
        std::unique_lock<std::mutex>& lock,
        VirtualClock::TimePoint until,
        Predicate& pred
    ){
        while (!pred()){
            if (!clock.wait_until(this, lock, until)){
                return pred();
            }
        }
        return true;
    }


private:
    std::condition_variable m_cv;
};


}

#endif

#endif
