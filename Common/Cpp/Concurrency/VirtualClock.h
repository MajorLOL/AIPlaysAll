/*  Virtual Clock
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  AIPlaysAll: a clock that skips the time in which the whole program only
 *  waits. A program that plays an emulator in this process spends most of its
 *  time waiting for the game. With this clock on, that time costs nothing:
 *
 *    - while any thread works (a detector, OCR, the emulator running a frame),
 *      the clock runs as fast as the real one, so a slow detector is as slow
 *      for the program as it is on a console;
 *    - when every thread waits, the clock jumps to the moment the first of
 *      them wants to wake up.
 *
 *  The program itself does not see the difference: current_time() and
 *  ConditionVariable are the only two places that know about it, and all of
 *  its waits go through those.
 *
 *  Off (always, unless a tool turns it on before the program starts its first
 *  thread) it costs one look at a flag.
 *
 *  "Every thread" is every thread that takes part: those of the thread pools
 *  (ThreadPool_Default) and those that say so themselves (ClockThread). The
 *  other threads live by the same clock, but it does not wait for them. A
 *  thread that takes part and waits for something else than a
 *  ConditionVariable (a socket, a file, a mutex) counts as working: the clock
 *  is then as slow as the real one, never wrong.
 *
 */

#ifndef PokemonAutomation_Concurrency_VirtualClock_H
#define PokemonAutomation_Concurrency_VirtualClock_H

#include <stddef.h>
#include <stdint.h>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <vector>

namespace PokemonAutomation{


class VirtualClock{
public:
    using TimePoint = std::chrono::system_clock::time_point;
    using Duration = std::chrono::system_clock::duration;

    static constexpr TimePoint NEVER = TimePoint::max();

    struct Stats{
        //  Since the clock was made, on this clock and on the real one.
        Duration elapsed{};
        Duration real{};
        //  How often it jumped, and over how much time.
        uint64_t jumps = 0;
        Duration jumped{};
        //  The threads that take part, and how many of them work right now.
        size_t threads = 0;
        size_t working = 0;
    };


public:
    //  "work_rate": how fast the clock runs while a thread works, compared to
    //  the real one. Below 1 the computer looks faster to the program than it
    //  is: 0.5 when two of these runs share the cores of one.
    explicit VirtualClock(double work_rate = 1.0);
    VirtualClock(const VirtualClock&) = delete;
    VirtualClock& operator=(const VirtualClock&) = delete;

    TimePoint now() const noexcept;
    Stats stats() const;

    //  Goes on from "when", as if everyone had waited until then. Does nothing
    //  if that is in the past.
    void skip_to(TimePoint when) noexcept;


public:
    //  What ConditionVariable does with it. "cv" only tells the condition
    //  variables apart. As with std::condition_variable, a wait can end
    //  without a reason. Returns false if "deadline" passed.
    bool wait_until(const void* cv, std::unique_lock<std::mutex>& lock, TimePoint deadline);
    void notify_one(const void* cv) noexcept;
    void notify_all(const void* cv) noexcept;


public:
    //  A thread that takes part. expect_thread() is for the thread that starts
    //  it: from then on the clock counts the new one as working, so that it
    //  does not run off before that has begun. Each call is followed by one
    //  enter_thread(true) on the new thread, or by thread_failed() if it never
    //  started.
    void expect_thread();
    void thread_failed() noexcept;
    void enter_thread(bool expected);
    void leave_thread() noexcept;


private:
    struct Waiter{
        const void* cv;
        TimePoint deadline;
        bool takes_part;
        //  m_jumped when this thread last looked how long to wait for real.
        int64_t measured_at = 0;
        bool woken = false;
        bool timed_out = false;
        std::condition_variable signal;
    };

    void wake_locked(size_t index, bool timed_out) noexcept;
    void skip_if_idle_locked() noexcept;
    void skip_to_locked(TimePoint when) noexcept;
    void remeasure_first_locked() noexcept;


private:
    const double m_work_rate;
    const std::chrono::steady_clock::time_point m_real_start;
    const TimePoint m_start;
    std::atomic<int64_t> m_jumped{0};       //  In Duration's ticks.

    mutable std::mutex m_lock;
    std::vector<Waiter*> m_waiters;         //  In the order in which they came.
    size_t m_threads = 0;
    size_t m_working = 0;
    uint64_t m_jumps = 0;
};



//  The clock of the program, or nullptr when it keeps the real time (nearly
//  always).
extern std::atomic<VirtualClock*> virtual_clock_in_use;
inline VirtualClock* virtual_clock() noexcept{
    return virtual_clock_in_use.load(std::memory_order_acquire);
}

//  Turns it on, for good. Call it at the start of the program: the threads
//  that already run do not take part.
VirtualClock& start_virtual_clock(double work_rate = 1.0);



//  Makes the current thread take part until it is destroyed. Does nothing if
//  the clock is off.
class ClockThread{
public:
    //  "expected": what expect() gave the thread that started this one.
    explicit ClockThread(VirtualClock* expected);
    //  For a thread that nobody announced.
    ClockThread();
    ~ClockThread();
    ClockThread(const ClockThread&) = delete;
    ClockThread& operator=(const ClockThread&) = delete;

    //  On the thread that starts the new one, just before. nullptr = off.
    static VirtualClock* expect();

private:
    VirtualClock* m_clock;
};



}
#endif
