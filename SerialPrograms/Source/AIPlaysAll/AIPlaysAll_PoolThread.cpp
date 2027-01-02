/*  Pool Thread
 *
 *  See AIPlaysAll_PoolThread.h.
 */

#include <deque>
#include <exception>
#include <mutex>
#include <string>
#include <QCoreApplication>
#include <QEvent>
#include "Common/Cpp/Color.h"
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Concurrency/ConditionVariable.h"
#include "Common/Cpp/Concurrency/Mutex.h"
#include "Common/Cpp/Concurrency/Thread.h"
#include "CommonFramework/Logging/Logger.h"
#include "AIPlaysAll_PoolThread.h"
#include "AIPlaysAll_Usage.h"

#ifdef _WIN32
#include <Windows.h>
#else
#include <pthread.h>
#include <sched.h>
#endif

namespace PokemonAutomation{
namespace AIPlaysAll{

namespace{

//  A thread of the pool between two works ("Where the processor goes").
const char* const SPARE_NAME = "Pool: phone and stream";

void tell(const std::string& what) noexcept{
    try{
        global_logger_tagged().log("A thread of the phone or the stream stopped on an error: " + what, COLOR_RED);
    }catch (...){}
}

//  The priority that a std::thread has on Windows. (A new thread can have that
//  of the one that made it, and the work may have asked for another one.)
void normal_priority() noexcept{
#ifdef _WIN32
    if (GetThreadPriority(GetCurrentThread()) != THREAD_PRIORITY_NORMAL){
        (void)SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_NORMAL);
    }
#else
    int policy = SCHED_OTHER;
    struct sched_param param{};
    if (pthread_getschedparam(pthread_self(), &policy, &param) == 0 && policy != SCHED_OTHER){
        param.sched_priority = (sched_get_priority_min(SCHED_OTHER) + sched_get_priority_max(SCHED_OTHER)) / 2;
        (void)pthread_setschedparam(pthread_self(), SCHED_OTHER, &param);
    }
#endif
}

//  Ready for the next work: what the end of a std::thread would have done.
void clean_up_thread() noexcept{
    try{
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    }catch (...){}
    normal_priority();
    usage_name_thread(SPARE_NAME);
}

}


struct PoolThread::Task{
    explicit Task(std::unique_ptr<Job> p_job) : job(std::move(p_job)) {}

    //  Everything but telling that it is done.
    void work() noexcept{
        try{
            job->run();
        }catch (const Exception& e){
            tell(e.to_str());
        }catch (const std::exception& e){
            tell(e.what());
        }catch (...){
            tell("unknown");
        }
        //  What the work holds goes before anybody hears that it is done.
        try{
            job.reset();
        }catch (...){}
        clean_up_thread();
    }
    void tell_done(){
        {
            std::lock_guard<Mutex> lg(lock);
            done = true;
        }
        changed.notify_all();
    }
    void wait(){
        std::unique_lock<Mutex> lg(lock);
        changed.wait(lg, [this]{ return done; });
    }

    std::unique_ptr<Job> job;
    Mutex lock;
    ConditionVariable changed;
    bool done = false;
};


struct PoolThread::Pool{
    //  Never destroyed, and its threads never joined: they may have work until
    //  the process is gone.
    static Pool& instance(){
        static Pool* pool = new Pool();
        return *pool;
    }

    void start(std::shared_ptr<Task> task){
        {
            std::lock_guard<Mutex> lg(lock);
            waiting.push_back(std::move(task));
            if (spare > 0){
                spare--;
            }else{
                try{
                    //  (Leaked: destroying a Thread waits for its end.)
                    (void)new Thread([this]{ loop(); });
                }catch (...){
                    waiting.pop_back();
                    throw;
                }
                made++;
            }
        }
        changed.notify_one();
    }

    void loop(){
        normal_priority();
        usage_name_thread(SPARE_NAME);
        std::unique_lock<Mutex> lg(lock);
        while (true){
            changed.wait(lg, [this]{ return !waiting.empty(); });
            std::shared_ptr<Task> task = std::move(waiting.front());
            waiting.pop_front();
            lg.unlock();
            task->work();
            lg.lock();
            //  (First free, then done: who waited for this work and starts the
            //  next one gets this thread again.)
            spare++;
            lg.unlock();
            task->tell_done();
            task.reset();
            lg.lock();
        }
    }

    Mutex lock;
    ConditionVariable changed;
    std::deque<std::shared_ptr<Task>> waiting;
    //  The threads without work, less the works that wait for one: each work
    //  that starts has a thread of its own.
    size_t spare = 0;
    size_t made = 0;
};



PoolThread::PoolThread() noexcept = default;
PoolThread::PoolThread(std::unique_ptr<Job> job)
    : m_task(std::make_shared<Task>(std::move(job)))
{
    Pool::instance().start(m_task);
}
PoolThread::~PoolThread(){
    join();
}
PoolThread::PoolThread(PoolThread&& other) noexcept = default;
PoolThread& PoolThread::operator=(PoolThread&& other) noexcept{
    if (this != &other){
        join();
        m_task = std::move(other.m_task);
    }
    return *this;
}
void PoolThread::join() noexcept{
    if (m_task){
        m_task->wait();
        m_task.reset();
    }
}
void PoolThread::detach() noexcept{
    m_task.reset();
}
size_t PoolThread::threads_made(){
    Pool& pool = Pool::instance();
    std::lock_guard<Mutex> lg(pool.lock);
    return pool.made;
}



}
}
