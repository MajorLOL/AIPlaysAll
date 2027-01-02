/*  Pool Thread Tests
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  A PoolThread does what a std::thread does, but its thread does not end.
 *
 */

#include <atomic>
#include <chrono>
#include <future>
#include <memory>
#include <mutex>
#include <set>
#include <stdexcept>
#include <string>
#include <thread>
#include <utility>
#include <vector>
#include <QObject>
#include <QPointer>
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "AIPlaysAll_PoolThread.h"

#ifdef _WIN32
#include <Windows.h>
#else
#include <pthread.h>
#include <sched.h>
#endif

namespace PokemonAutomation{
namespace AIPlaysAll{

namespace{

using std::chrono::milliseconds;
using std::chrono::seconds;

#define CHECK(condition, what) if (!(condition)) return std::string("not true: ") + (what)

//  Changes the priority of this thread. False: not allowed here.
bool higher_priority(){
#ifdef _WIN32
    return SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL) != 0;
#else
    struct sched_param param{};
    param.sched_priority = sched_get_priority_min(SCHED_RR);
    return pthread_setschedparam(pthread_self(), SCHED_RR, &param) == 0;
#endif
}
bool has_normal_priority(){
#ifdef _WIN32
    return GetThreadPriority(GetCurrentThread()) == THREAD_PRIORITY_NORMAL;
#else
    int policy = -1;
    struct sched_param param{};
    return pthread_getschedparam(pthread_self(), &policy, &param) == 0 && policy == SCHED_OTHER;
#endif
}


class PoolThread_AsStdThread : public UnitTest{
public:
    PoolThread_AsStdThread() : UnitTest("AIPlaysAll::PoolThread - as std::thread") {}

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        //  Nothing to wait for.
        PoolThread none;
        CHECK(!none.joinable(), "nothing to join");
        none.join();

        //  join() waits, and what the work held is gone by then.
        std::atomic<int> done{0};
        std::shared_ptr<int> held = std::make_shared<int>(1);
        std::weak_ptr<int> left = held;
        PoolThread one([&done, held = std::move(held)]{
            std::this_thread::sleep_for(milliseconds(30));
            done += *held;
        });
        CHECK(one.joinable(), "work to join");
        one.join();
        CHECK(!one.joinable(), "joined");
        CHECK(done.load() == 1, "join() waits");
        CHECK(left.expired(), "what the work held is gone after join()");

        //  Work that can only be moved, in a thread that is moved.
        PoolThread two([&done, held = std::make_unique<int>(10)]{
            std::this_thread::sleep_for(milliseconds(30));
            done += *held;
        });
        PoolThread three(std::move(two));
        CHECK(!two.joinable(), "moved away");
        CHECK(three.joinable(), "moved to here");
        //  Another one in its place: waits for the first.
        three = PoolThread([&done]{ done += 100; });
        CHECK(done.load() == 11 || done.load() == 111, "another one in its place waits for the first");
        three.join();
        CHECK(done.load() == 111, "all three are done");

        //  Destroyed: waits too.
        {
            PoolThread four([&done]{
                std::this_thread::sleep_for(milliseconds(30));
                done += 1000;
            });
        }
        CHECK(done.load() == 1111, "destroying one waits");

        //  Nobody waits.
        std::promise<void> go;
        std::promise<int> answer;
        std::future<int> answered = answer.get_future();
        PoolThread([&answer, gone = go.get_future()]() mutable{
            gone.wait();
            answer.set_value(5);
        }).detach();
        go.set_value();
        CHECK(answered.wait_for(seconds(60)) == std::future_status::ready, "detached work goes on");
        CHECK(answered.get() == 5, "the answer of detached work");
        return true;
    }
};


class PoolThread_Reused : public UnitTest{
public:
    PoolThread_Reused() : UnitTest("AIPlaysAll::PoolThread - reused") {}

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        //  One after the other: no new threads. (Other tests can use some of
        //  them at the same time.)
        constexpr size_t WORKS = 500;
        const size_t before = PoolThread::threads_made();
        size_t done = 0;
        for (size_t c = 0; c < WORKS; c++){
            PoolThread([&done]{ done++; }).join();
        }
        CHECK(done == WORKS, "all work is done");
        CHECK(PoolThread::threads_made() - before < WORKS / 10, "its threads are used again");

        //  At the same time: each has a thread of its own, also when they wait
        //  for each other.
        constexpr int TOGETHER = 12;
        for (int round = 0; round < 20; round++){
            std::atomic<int> here{0};
            std::mutex lock;
            std::set<std::thread::id> ids;
            std::vector<PoolThread> threads;
            for (int c = 0; c < TOGETHER; c++){
                threads.emplace_back([&]{
                    {
                        std::lock_guard<std::mutex> lg(lock);
                        ids.insert(std::this_thread::get_id());
                    }
                    here++;
                    const auto end = std::chrono::steady_clock::now() + seconds(60);
                    while (here < TOGETHER && std::chrono::steady_clock::now() < end){
                        std::this_thread::yield();
                    }
                });
            }
            threads.clear();
            CHECK(here.load() == TOGETHER, "work that waits for other work");
            CHECK(ids.size() == (size_t)TOGETHER, "a thread for each");
        }
        CHECK(PoolThread::threads_made() - before < WORKS / 10, "its threads are used again");
        return true;
    }
};


class PoolThread_CleanedUp : public UnitTest{
public:
    PoolThread_CleanedUp() : UnitTest("AIPlaysAll::PoolThread - cleaned up") {}

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        //  deleteLater(), on a thread without an event loop.
        QPointer<QObject> object;
        PoolThread([&object]{
            object = new QObject();
            object->deleteLater();
        }).join();
        CHECK(object.isNull(), "deleteLater() is done before join() comes back");

        //  The priority that the work asked for is not that of the next one.
        bool all_normal = true;
        for (int c = 0; c < 20; c++){
            PoolThread([&all_normal]{
                all_normal &= has_normal_priority();
                (void)higher_priority();
            }).join();
        }
        CHECK(all_normal, "a normal priority for each work");

        //  Nor that of the thread that starts it.
        PoolThread([&all_normal]{
            (void)higher_priority();
            std::vector<PoolThread> threads;
            std::mutex lock;
            for (int c = 0; c < 20; c++){
                threads.emplace_back([&]{
                    std::lock_guard<std::mutex> lg(lock);
                    all_normal &= has_normal_priority();
                });
            }
            threads.clear();
        }).join();
        CHECK(all_normal, "a normal priority for each work");

        //  An error ends the work, not the program or the thread.
        bool after = false;
        PoolThread([]{ throw std::runtime_error("the test of PoolThread, not an error"); }).join();
        PoolThread([]{ throw 5; }).join();
        PoolThread([&after]{ after = true; }).join();
        CHECK(after, "work after an error");
        return true;
    }
};

}


void add_tests_PoolThread(UnitTestDatabase& database){
    database.add<PoolThread_AsStdThread>();
    database.add<PoolThread_Reused>();
    database.add<PoolThread_CleanedUp>();
}


}
}
