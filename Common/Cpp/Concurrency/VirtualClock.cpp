/*  Virtual Clock
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <algorithm>
#include "Common/Cpp/Time.h"
#include "VirtualClock.h"

namespace PokemonAutomation{


namespace{

//  The clock this thread takes part in, if any.
thread_local const VirtualClock* current_thread_clock = nullptr;

}


VirtualClock::VirtualClock(double work_rate)
    : m_work_rate(work_rate > 0 ? work_rate : 1.0)
    , m_real_start(std::chrono::steady_clock::now())
    , m_start(std::chrono::system_clock::now())
{}

VirtualClock::TimePoint VirtualClock::now() const noexcept{
    const std::chrono::duration<double, Duration::period> worked =
        (std::chrono::steady_clock::now() - m_real_start) * m_work_rate;
    return m_start
        + Duration((Duration::rep)worked.count())
        + Duration((Duration::rep)m_jumped.load(std::memory_order_acquire));
}
VirtualClock::Stats VirtualClock::stats() const{
    std::lock_guard<std::mutex> lg(m_lock);
    Stats ret;
    ret.elapsed = now() - m_start;
    ret.real = std::chrono::duration_cast<Duration>(std::chrono::steady_clock::now() - m_real_start);
    ret.jumps = m_jumps;
    ret.jumped = Duration((Duration::rep)m_jumped.load(std::memory_order_relaxed));
    ret.threads = m_threads;
    ret.working = m_working;
    return ret;
}


bool VirtualClock::wait_until(const void* cv, std::unique_lock<std::mutex>& lock, TimePoint deadline){
    Waiter waiter{
        .cv = cv,
        .deadline = deadline,
        .takes_part = current_thread_clock == this,
    };
    {
        std::unique_lock<std::mutex> lg(m_lock);
        m_waiters.push_back(&waiter);
        //  Only now: whoever changes what this thread waits for does it under
        //  "lock", so its notice finds the waiter in the list.
        lock.unlock();
        if (waiter.takes_part){
            m_working--;
            skip_if_idle_locked();
        }
        while (!waiter.woken){
            if (deadline == NEVER){
                waiter.signal.wait(lg);
                continue;
            }
            waiter.measured_at = m_jumped.load(std::memory_order_relaxed);
            const TimePoint time = now();
            if (deadline <= time){
                wake_locked(std::find(m_waiters.begin(), m_waiters.end(), &waiter) - m_waiters.begin(), true);
                remeasure_first_locked();
                break;
            }
            //  In pieces of at most an hour: a deadline years away would not
            //  fit in the real wait.
            const Duration left = deadline - time;
            const std::chrono::duration<double> real = std::min<std::chrono::duration<double>>(
                std::chrono::duration<double>(left) / m_work_rate,
                std::chrono::hours(1)
            );
            waiter.signal.wait_for(
                lg, std::chrono::duration_cast<std::chrono::nanoseconds>(real) + std::chrono::nanoseconds(1)
            );
        }
    }
    lock.lock();
    return !waiter.timed_out;
}
void VirtualClock::notify_one(const void* cv) noexcept{
    std::lock_guard<std::mutex> lg(m_lock);
    for (size_t c = 0; c < m_waiters.size(); c++){
        if (m_waiters[c]->cv == cv){
            wake_locked(c, false);
            remeasure_first_locked();
            return;
        }
    }
}
void VirtualClock::notify_all(const void* cv) noexcept{
    std::lock_guard<std::mutex> lg(m_lock);
    for (size_t c = 0; c < m_waiters.size();){
        if (m_waiters[c]->cv == cv){
            wake_locked(c, false);
        }else{
            c++;
        }
    }
    remeasure_first_locked();
}

void VirtualClock::wake_locked(size_t index, bool timed_out) noexcept{
    Waiter& waiter = *m_waiters[index];
    m_waiters.erase(m_waiters.begin() + index);
    waiter.woken = true;
    waiter.timed_out = timed_out;
    if (waiter.takes_part){
        //  From now on, not from when it gets to run: until then nobody may
        //  move the clock.
        m_working++;
    }
    waiter.signal.notify_one();
}
void VirtualClock::skip_if_idle_locked() noexcept{
    if (m_working > 0){
        return;
    }
    TimePoint next = NEVER;
    for (const Waiter* waiter : m_waiters){
        if (waiter->takes_part){
            next = std::min(next, waiter->deadline);
        }
    }
    if (next == NEVER){
        //  They all wait for a thread that does not take part.
        return;
    }
    skip_to_locked(next);
}
void VirtualClock::skip_to(TimePoint when) noexcept{
    std::lock_guard<std::mutex> lg(m_lock);
    skip_to_locked(when);
}
void VirtualClock::skip_to_locked(TimePoint when) noexcept{
    const TimePoint before = now();
    if (when > before){
        m_jumped.fetch_add((int64_t)(when - before).count(), std::memory_order_acq_rel);
        m_jumps++;
    }
    for (size_t c = 0; c < m_waiters.size();){
        if (m_waiters[c]->deadline <= when){
            wake_locked(c, true);
        }else{
            c++;
        }
    }
    remeasure_first_locked();
}
//  While a thread works the others wait in real time. After a jump they have
//  less of that left than they thought. Only the first to wake up has to know:
//  when it is gone, the one after it is told.
void VirtualClock::remeasure_first_locked() noexcept{
    Waiter* first = nullptr;
    for (Waiter* waiter : m_waiters){
        if (waiter->deadline != NEVER && (first == nullptr || waiter->deadline < first->deadline)){
            first = waiter;
        }
    }
    const int64_t jumped = m_jumped.load(std::memory_order_relaxed);
    if (first != nullptr && first->measured_at != jumped){
        first->measured_at = jumped;
        first->signal.notify_one();
    }
}


void VirtualClock::expect_thread(){
    std::lock_guard<std::mutex> lg(m_lock);
    m_threads++;
    m_working++;
}
void VirtualClock::thread_failed() noexcept{
    std::lock_guard<std::mutex> lg(m_lock);
    m_threads--;
    m_working--;
    skip_if_idle_locked();
}
void VirtualClock::enter_thread(bool expected){
    if (!expected){
        expect_thread();
    }
    current_thread_clock = this;
}
void VirtualClock::leave_thread() noexcept{
    current_thread_clock = nullptr;
    thread_failed();
}



std::atomic<VirtualClock*> virtual_clock_in_use{nullptr};

//  Time.h
std::atomic<bool> virtual_time_in_use{false};
WallClock current_virtual_time() noexcept{
    return virtual_clock()->now();
}

VirtualClock& start_virtual_clock(double work_rate){
    static std::mutex lock;
    std::lock_guard<std::mutex> lg(lock);
    VirtualClock* clock = virtual_clock_in_use.load(std::memory_order_acquire);
    if (clock == nullptr){
        //  Never deleted: threads may still look at it at the very end.
        clock = new VirtualClock(work_rate);
        virtual_clock_in_use.store(clock, std::memory_order_release);
        virtual_time_in_use.store(true, std::memory_order_release);
    }
    return *clock;
}


ClockThread::ClockThread(VirtualClock* expected)
    : m_clock(expected)
{
    if (m_clock != nullptr){
        m_clock->enter_thread(true);
    }
}
ClockThread::ClockThread()
    : m_clock(virtual_clock())
{
    if (m_clock != nullptr){
        m_clock->enter_thread(false);
    }
}
ClockThread::~ClockThread(){
    if (m_clock != nullptr){
        m_clock->leave_thread();
    }
}
VirtualClock* ClockThread::expect(){
    VirtualClock* clock = virtual_clock();
    if (clock != nullptr){
        clock->expect_thread();
    }
    return clock;
}



}
