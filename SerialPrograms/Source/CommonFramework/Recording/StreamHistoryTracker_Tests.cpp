/*  Stream History Tracker Tests
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 */

#include <chrono>
#include <memory>
#include <mutex>
#include <random>
#include <string>
#include "Common/Cpp/Time.h"
#include "Common/Cpp/Concurrency/AsyncTask.h"
#include "Common/Cpp/Concurrency/ConditionVariable.h"
#include "Common/Cpp/Concurrency/Mutex.h"
#include "Common/Cpp/Concurrency/ThreadPool.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/Tools/GlobalThreadPools.h"
#include "StreamHistoryTracker_SaveFrames.h"
#include "StreamHistoryTracker_Tests.h"

namespace PokemonAutomation{


//  A tracker that goes away while its worker starts to wait for the first frame.
//  That hung once in some thousands of times, so try it often. It runs on a
//  thread of its own, so that a hang fails this test and doesn't stop the whole
//  test run.
class Test_StreamHistoryTracker_Destroy : public UnitTest{
    static constexpr size_t ROUNDS = 50000;
    static constexpr std::chrono::seconds TIME{5};
    static constexpr std::chrono::seconds LIMIT{60};
    static constexpr uint32_t LONGEST_LIFE_NANOSECONDS = 60000;

public:
    Test_StreamHistoryTracker_Destroy()
        : UnitTest("StreamHistoryTracker: destroyed right after it is made")
    {}

    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        struct State{
            Mutex lock;
            ConditionVariable cv;
            bool done = false;
        };
        std::shared_ptr<State> state = std::make_shared<State>();
        auto task = std::make_unique<AsyncTask>(
            GlobalThreadPools::unlimited_normal().dispatch_now_blocking([state, &logger]{
                std::mt19937 random(1);
                const WallClock end = current_time() + TIME;
                for (size_t c = 0; c < ROUNDS && current_time() < end; c++){
                    StreamHistoryTracker tracker(logger, std::chrono::seconds(30), 0, 0, true);
                    const auto until = std::chrono::steady_clock::now() +
                        std::chrono::nanoseconds(random() % LONGEST_LIFE_NANOSECONDS);
                    while (std::chrono::steady_clock::now() < until){}
                }
                {
                    std::lock_guard<Mutex> lg(state->lock);
                    state->done = true;
                }
                state->cv.notify_all();
            })
        );

        std::unique_lock<Mutex> lg(state->lock);
        if (!state->cv.wait_for(lg, LIMIT, [&]{ return state->done; })){
            //  Leave the task: its destructor would wait for the end that never comes.
            (void)task.release();
            return std::string("A tracker never finished its destructor.");
        }
        return true;
    }
};


void add_tests_StreamHistoryTracker(UnitTestDatabase& database){
    database.add<Test_StreamHistoryTracker_Destroy>();
}



}
