/*  Global Thread Pools
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include "Common/Cpp/Concurrency/Backends/ThreadPool_Default.h"
#include "CommonFramework/Logging/Logger.h"
#include "CommonFramework/Options/Environment/PerformanceOptions.h"
#include "GlobalThreadPools.h"
//  AIPlaysAll: the names of the pools' threads in "where the processor goes"
//  (AIPlaysAll_Usage.h). Not in CoreLib, which has no Qt (CoreLib.cmake).
#ifdef QT_CORE_LIB
#include "AIPlaysAll/AIPlaysAll_Usage.h"
#define AIPLAYSALL_NAME_THREAD(name) AIPlaysAll::usage_name_thread(name)
#else
#define AIPLAYSALL_NAME_THREAD(name)
#endif

namespace PokemonAutomation{
namespace GlobalThreadPools{



ThreadPool& computation_realtime(){
    static ThreadPool_Default runner(
        [](){
            AIPLAYSALL_NAME_THREAD("Pool: computation (realtime)");
            PerformanceOptions::instance().REALTIME_THREAD_POOL0.PRIORITY.set_on_this_thread(global_logger_tagged());
        },
        0, PerformanceOptions::instance().REALTIME_THREAD_POOL0.MAX_THREADS
    );
    return runner;
}
ThreadPool& computation_normal(){
    static ThreadPool_Default runner(
        [](){
            AIPLAYSALL_NAME_THREAD("Pool: computation (normal)");
            PerformanceOptions::instance().NORMAL_THREAD_POOL.PRIORITY.set_on_this_thread(global_logger_tagged());
        },
        0, PerformanceOptions::instance().NORMAL_THREAD_POOL.MAX_THREADS
    );
    return runner;
}

ThreadPool& unlimited_realtime(){
    static ThreadPool_Default runner(
        [](){
            AIPLAYSALL_NAME_THREAD("Pool: realtime");
            PerformanceOptions::instance().REALTIME_THREAD_PRIORITY0.set_on_this_thread(global_logger_tagged());
        },
        0
    );
    return runner;
}
ThreadPool& unlimited_pivot(){
    static ThreadPool_Default runner(
        [](){
            AIPLAYSALL_NAME_THREAD("Pool: inference pivot");
            PerformanceOptions::instance().INFERENCE_PIVOT_PRIORITY0.set_on_this_thread(global_logger_tagged());
        },
        0
    );
    return runner;
}
ThreadPool& unlimited_normal(){
    static ThreadPool_Default runner(
        [](){
            AIPLAYSALL_NAME_THREAD("Pool: normal");
            PerformanceOptions::instance().NORMAL_THREAD_POOL.PRIORITY.set_on_this_thread(global_logger_tagged());
        },
        0
    );
    return runner;
}



}
}
