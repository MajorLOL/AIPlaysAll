/*  Virtual Clock Tests
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  Each test makes a clock of its own: the clock of the program stays the real
 *  one, for the tests that run beside these.
 *
 */

#include <atomic>
#include <chrono>
#include <functional>
#include <string>
#include <thread>
#include <vector>
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "VirtualClock.h"
#include "VirtualClock_Tests.h"

using namespace std::chrono_literals;

namespace PokemonAutomation{


namespace{


//  Threads that take part in "clock", all of them expected before the first
//  one runs.
void run_threads(VirtualClock& clock, const std::vector<std::function<void()>>& bodies){
    std::vector<std::thread> threads;
    for (size_t c = 0; c < bodies.size(); c++){
        clock.expect_thread();
    }
    for (const std::function<void()>& body : bodies){
        threads.emplace_back([&clock, &body]{
            clock.enter_thread(true);
            body();
            clock.leave_thread();
        });
    }
    for (std::thread& thread : threads){
        thread.join();
    }
}

//  Sleeps on "clock" (a condition variable that nobody notifies).
void sleep_on(VirtualClock& clock, VirtualClock::Duration duration){
    std::mutex lock;
    std::unique_lock<std::mutex> lg(lock);
    const VirtualClock::TimePoint until = clock.now() + duration;
    while (clock.wait_until(&lock, lg, until));
}

std::string seconds_text(std::chrono::duration<double> duration){
    return std::to_string(duration.count()) + " s";
}


class Test_VirtualClock_SkipsWaits : public UnitTest{
public:
    Test_VirtualClock_SkipsWaits()
        : UnitTest("Common::VirtualClock - waits of hours take no time, and come in the right order")
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        VirtualClock clock;
        const VirtualClock::TimePoint start = clock.now();
        std::mutex lock;
        std::vector<int> order;
        std::vector<VirtualClock::Duration> late;
        auto step = [&](int id, VirtualClock::Duration when){
            sleep_on(clock, start + when - clock.now());
            std::lock_guard<std::mutex> lg(lock);
            order.push_back(id);
            late.push_back(clock.now() - (start + when));
        };
        run_threads(clock, {
            [&]{ step(1, 1h); step(4, 10h); },
            [&]{ step(2, 2h); step(3, 3h); step(5, 11h); },
        });
        const VirtualClock::Stats stats = clock.stats();
        if (order != std::vector<int>{1, 2, 3, 4, 5}){
            return "The waits ended in the wrong order.";
        }
        for (VirtualClock::Duration x : late){
            //  Late by what the threads needed to get there, never early.
            if (x < 0s || x > 5s){
                return "A wait ended " + seconds_text(x) + " after its time.";
            }
        }
        if (stats.elapsed < 11h){
            return "Only " + seconds_text(stats.elapsed) + " passed on the clock.";
        }
        if (stats.real > 10s){
            return "Eleven hours of waiting took " + seconds_text(stats.real) + ".";
        }
        if (stats.threads != 0 || stats.working != 0){
            return "The clock still counts threads that ended.";
        }
        return true;
    }
};


class Test_VirtualClock_WaitsForWork : public UnitTest{
public:
    Test_VirtualClock_WaitsForWork()
        : UnitTest("Common::VirtualClock - does not jump while a thread works, and tells how long that took")
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        VirtualClock clock;
        std::atomic<bool> working{true};
        VirtualClock::Duration worked{};
        bool woke_early = false;
        run_threads(clock, {
            [&]{
                //  Work: not a wait that the clock knows about.
                const VirtualClock::TimePoint start = clock.now();
                std::this_thread::sleep_for(200ms);
                worked = clock.now() - start;
                working = false;
                sleep_on(clock, 1h);
            },
            [&]{
                sleep_on(clock, 30min);
                woke_early = working;
            },
        });
        if (woke_early){
            return "The clock jumped half an hour while a thread worked.";
        }
        if (worked < 200ms || worked > 5s){
            return "Work of 0.2 s took " + seconds_text(worked) + " on the clock.";
        }
        return true;
    }
};


class Test_VirtualClock_JumpThenWork : public UnitTest{
public:
    Test_VirtualClock_JumpThenWork()
        : UnitTest("Common::VirtualClock - after a jump, the waits of the others still end on time while a thread works")
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        VirtualClock clock;
        const VirtualClock::TimePoint start = clock.now();
        std::atomic<bool> working{true};
        std::atomic<int> late{0};
        //  They start to wait hours ahead; the clock jumps to just before the
        //  first, and then a thread works past all of them.
        auto wait = [&](VirtualClock::Duration when){
            sleep_on(clock, start + when - clock.now());
            if (!working){
                late++;
            }
        };
        run_threads(clock, {
            [&]{ wait(5h + 1010ms); },
            [&]{ wait(5h + 1020ms); },
            [&]{ wait(5h + 1030ms); },
            [&]{
                std::this_thread::sleep_for(50ms);
                sleep_on(clock, start + 5h + 1s - clock.now());
                std::this_thread::sleep_for(2s);
                working = false;
            },
        });
        if (late != 0){
            return std::to_string(late) + " of 3 waits did not end before the work of another thread did.";
        }
        return true;
    }
};


class Test_VirtualClock_SkipTo : public UnitTest{
public:
    Test_VirtualClock_SkipTo()
        : UnitTest("Common::VirtualClock - goes on from a later moment when it is told to")
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        VirtualClock clock;
        const VirtualClock::TimePoint start = clock.now();
        clock.skip_to(start + 48h);
        clock.skip_to(start + 1h);      //  In the past: nothing.
        const VirtualClock::Duration passed = clock.now() - start;
        if (passed < 48h || passed > 48h + 10s){
            return "It is " + seconds_text(passed) + " later instead of 48 hours.";
        }
        return true;
    }
};


class Test_VirtualClock_Rate : public UnitTest{
public:
    Test_VirtualClock_Rate()
        : UnitTest("Common::VirtualClock - work_rate makes the work look shorter")
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        VirtualClock clock(0.1);
        const VirtualClock::TimePoint start = clock.now();
        const std::chrono::steady_clock::time_point real_start = std::chrono::steady_clock::now();
        std::this_thread::sleep_for(300ms);
        const std::chrono::duration<double> passed = clock.now() - start;
        const std::chrono::duration<double> real = std::chrono::steady_clock::now() - real_start;
        if (passed.count() < 0.029 || passed > 0.11 * real){
            return seconds_text(real) + " of work became " + seconds_text(passed) + " instead of a tenth.";
        }
        return true;
    }
};


class Test_VirtualClock_Notify : public UnitTest{
public:
    Test_VirtualClock_Notify()
        : UnitTest("Common::VirtualClock - a notice wakes a thread before the clock moves on")
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        //  Two threads hand a number to each other, each with a wait of an hour
        //  as its limit. If the clock jumped in the moment between the notice
        //  and the wake-up, a wait would end at its limit.
        constexpr int ROUNDS = 2000;
        VirtualClock clock;
        const VirtualClock::TimePoint start = clock.now();
        std::mutex lock;
        int turn = 0;
        std::atomic<int> timeouts{0};
        auto player = [&](int me){
            std::unique_lock<std::mutex> lg(lock);
            for (int c = 0; c < ROUNDS; c++){
                const VirtualClock::TimePoint until = clock.now() + 1h;
                while (turn % 2 != me){
                    if (!clock.wait_until(&turn, lg, until) && turn % 2 != me){
                        timeouts++;
                        return;
                    }
                }
                turn++;
                if (c % 2 == 0){
                    clock.notify_one(&turn);
                }else{
                    clock.notify_all(&turn);
                }
            }
        };
        run_threads(clock, {[&]{ player(0); }, [&]{ player(1); }});
        if (timeouts != 0 || turn != 2 * ROUNDS){
            return "A wait ended at its limit although it was notified (turn " + std::to_string(turn) + ").";
        }
        if (clock.now() - start > 30min){
            return "The clock jumped while a notified thread was still to wake up.";
        }
        return true;
    }
};


class Test_VirtualClock_Outsider : public UnitTest{
public:
    Test_VirtualClock_Outsider()
        : UnitTest("Common::VirtualClock - does not run off while everyone waits for a thread that takes no part")
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        VirtualClock clock;
        const VirtualClock::TimePoint start = clock.now();
        std::mutex lock;
        bool ready = false;
        std::thread outsider([&]{
            std::this_thread::sleep_for(100ms);
            {
                std::lock_guard<std::mutex> lg(lock);
                ready = true;
            }
            clock.notify_all(&ready);
        });
        run_threads(clock, {[&]{
            std::unique_lock<std::mutex> lg(lock);
            while (!ready){
                clock.wait_until(&ready, lg, VirtualClock::NEVER);
            }
        }});
        outsider.join();
        if (clock.now() - start > 30s){
            return "The clock ran off while it had nothing to go by.";
        }
        return true;
    }
};


}   //  namespace


void add_tests_VirtualClock(UnitTestDatabase& database){
    database.add<Test_VirtualClock_SkipsWaits>();
    database.add<Test_VirtualClock_WaitsForWork>();
    database.add<Test_VirtualClock_JumpThenWork>();
    database.add<Test_VirtualClock_SkipTo>();
    database.add<Test_VirtualClock_Rate>();
    database.add<Test_VirtualClock_Notify>();
    database.add<Test_VirtualClock_Outsider>();
}


}
