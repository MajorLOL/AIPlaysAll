/*  AIPlaysAll Pokemon Colosseum and Pokemon XD: a search over all states
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The random number generator of the two GameCube games has 2^32 states. What
 *  the games show on their menus (the teams of a quick battle) follows from the
 *  state alone, so the state can be found by trying all of them. This does that
 *  on a few threads, tells how far it is, and can be stopped.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_PokemonOrreSeedSearch_H
#define PokemonAutomation_AIPlaysAll_PokemonOrreSeedSearch_H

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <functional>
#include <mutex>
#include <thread>
#include <vector>
#include "Common/Cpp/Concurrency/AsyncTask.h"
#include "Common/Cpp/Concurrency/ConditionVariable.h"
#include "Common/Cpp/Concurrency/Mutex.h"
#include "Common/Cpp/Concurrency/ThreadPool.h"
#include "CommonFramework/Tools/GlobalThreadPools.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


struct OrreSeeds{
    //  In ascending order.
    std::vector<uint32_t> seeds;
    //  False: it was stopped, or there were more than "most".
    bool complete = false;
};

//  Called on the thread that searches, about ten times a second: "part" of the
//  work is done (0 to 1). False stops the search. It may throw (a scope that
//  was cancelled): then the search stops too.
using OrreSearchProgress = std::function<bool(double part)>;

//  Half of the processor, and not more than this: the picture and the board
//  need the rest.
inline size_t orre_search_threads(){
    const size_t cores = std::thread::hardware_concurrency();
    return std::clamp<size_t>(cores / 2, 1, 8);
}


//  "block(high, found)" is called once for each of the 65536 upper halves of a
//  state, on more threads at once, and adds the states it finds to "found".
//  For a condition on the first number: leave out the halves that do not fit,
//  before anything else is calculated.
template <typename Block>
OrreSeeds orre_search_blocks(
    const Block& block, const OrreSearchProgress& progress = nullptr,
    size_t most = 1000000, size_t threads = orre_search_threads()
){
    constexpr uint32_t BLOCKS = 0x10000;

    std::atomic<uint32_t> next(0);
    std::atomic<uint32_t> done(0);
    std::atomic<size_t> count(0);
    std::atomic<bool> stop(false);
    std::atomic<bool> failed(false);
    Mutex lock;
    ConditionVariable cv;
    size_t running = threads;
    OrreSeeds ret;

    auto work = [&]{
        std::vector<uint32_t> found;
        try{
            while (!stop){
                const uint32_t high = next.fetch_add(1);
                if (high >= BLOCKS){
                    break;
                }
                const size_t before = found.size();
                block((uint16_t)high, found);
                if (found.size() != before && count.fetch_add(found.size() - before) + found.size() - before > most){
                    stop = true;
                }
                done++;
            }
        }catch (...){
            failed = true;
            stop = true;
        }
        std::lock_guard<Mutex> lg(lock);
        //  Whatever happens here, "running" goes down: it is waited for.
        running--;
        try{
            ret.seeds.insert(ret.seeds.end(), found.begin(), found.end());
        }catch (...){
            failed = true;
        }
        cv.notify_all();
    };

    {
        //  They are waited for when this goes out of scope, before "work" does.
        struct Tasks{
            std::atomic<bool>& stop;
            std::vector<AsyncTask> tasks;
            ~Tasks(){
                stop = true;
                for (AsyncTask& task : tasks){
                    task.wait_and_ignore_exceptions();
                }
            }
        } tasks{stop, {}};
        for (size_t c = 0; c < threads; c++){
            tasks.tasks.emplace_back(GlobalThreadPools::unlimited_normal().dispatch_now_blocking([&work]{ work(); }));
        }
        while (true){
            {
                std::unique_lock<Mutex> lg(lock);
                if (cv.wait_for(lg, std::chrono::milliseconds(100), [&]{ return running == 0; })){
                    break;
                }
            }
            if (progress && !progress((double)done / BLOCKS)){
                stop = true;
            }
        }
    }

    ret.complete = done == BLOCKS && count <= most && !failed;
    std::sort(ret.seeds.begin(), ret.seeds.end());
    return ret;
}


//  All states for which "evaluate(state)" is true. It is called on more threads
//  at once. Let it say "no" as early as it can.
template <typename Evaluate>
OrreSeeds orre_search_seeds(
    const Evaluate& evaluate, const OrreSearchProgress& progress = nullptr,
    size_t most = 1000000, size_t threads = orre_search_threads()
){
    return orre_search_blocks(
        [&evaluate](uint16_t high, std::vector<uint32_t>& found){
            const uint32_t upper = (uint32_t)high << 16;
            for (uint32_t low = 0; low < 0x10000; low++){
                if (evaluate(upper | low)){
                    found.emplace_back(upper | low);
                }
            }
        },
        progress, most, threads
    );
}



}
}
#endif
