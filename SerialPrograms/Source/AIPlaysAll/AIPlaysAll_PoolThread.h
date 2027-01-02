/*  Pool Thread
 *
 *  A std::thread that is never ended: when its work is done, the thread waits
 *  for the next PoolThread that is started.
 *
 *  Why: on Windows, Qt 6.9 and newer can mix up a thread that ends with one of
 *  Qt's own (QTBUG-131892, issue 570 of Pokemon Automation). The join() of that
 *  thread then never comes back, and the program hangs when something is
 *  stopped. A thread that never ends cannot be mixed up.
 *
 *  Used as std::thread: the same constructor, joinable(), join() and detach().
 *  Three things are different:
 *    - destroying one that was not joined waits for its work, as does putting
 *      another one in its place (std::thread ends the program);
 *    - an exception that leaves the work is written in the log (std::thread
 *      ends the program);
 *    - the work finds a thread that was used before. What std::thread's end
 *      would have cleaned up is cleaned up after each work: the objects of
 *      deleteLater(), the thread's name and its priority. Not: thread_local
 *      variables, and a CoInitializeEx() without its CoUninitialize().
 *
 *  Why not GlobalThreadPools::unlimited_normal():
 *    - on Windows that one has a low priority, which makes a stream stutter;
 *    - main() waits at its end for all work on it, and some of this work goes
 *      on until the very end of the process (the phone's agent is a static
 *      object);
 *    - the virtual clock (Common/Cpp/Concurrency/VirtualClock.h) waits for its
 *      threads, and these mostly wait for a socket.
 *
 *  Why not Thread (Common/Cpp/Concurrency/Thread.h): on Windows its join() and
 *  its destructor do not wait, so the work may still use what is gone already.
 *
 *  .github/scripts/check_threads.py keeps std::thread and std::async out of the
 *  rest of the program.
 */

#ifndef PokemonAutomation_AIPlaysAll_PoolThread_H
#define PokemonAutomation_AIPlaysAll_PoolThread_H

#include <cstddef>
#include <memory>
#include <type_traits>
#include <utility>

namespace PokemonAutomation{

class UnitTestDatabase;

namespace AIPlaysAll{


class PoolThread{
public:
    PoolThread() noexcept;
    template <typename Work, typename = std::enable_if_t<!std::is_same_v<std::decay_t<Work>, PoolThread>>>
    explicit PoolThread(Work&& work)
        : PoolThread(std::unique_ptr<Job>(new JobOf<std::decay_t<Work>>(std::forward<Work>(work))))
    {}
    ~PoolThread();

    PoolThread(PoolThread&& other) noexcept;
    PoolThread& operator=(PoolThread&& other) noexcept;
    PoolThread(const PoolThread&) = delete;
    PoolThread& operator=(const PoolThread&) = delete;

    //  There is work that was not joined or detached (it may be done already).
    bool joinable() const noexcept{ return m_task != nullptr; }
    //  Waits until the work is done. Nothing when there is none.
    void join() noexcept;
    //  Nobody waits for the work.
    void detach() noexcept;

    //  How many threads were made for all of them together (they all still
    //  exist): the most that ever worked at the same time.
    static size_t threads_made();


private:
    struct Job{
        virtual ~Job() = default;
        virtual void run() = 0;
    };
    template <typename Work>
    struct JobOf final : Job{
        template <typename From>
        explicit JobOf(From&& from) : work(std::forward<From>(from)) {}
        virtual void run() override{ work(); }
        Work work;
    };
    struct Task;
    struct Pool;

    explicit PoolThread(std::unique_ptr<Job> job);

    std::shared_ptr<Task> m_task;
};


void add_tests_PoolThread(UnitTestDatabase& database);


}
}
#endif
