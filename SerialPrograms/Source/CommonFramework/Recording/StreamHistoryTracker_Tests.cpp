/*  Stream History Tracker Tests
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 */

#include <algorithm>
#include <chrono>
#include <deque>
#include <memory>
#include <mutex>
#include <random>
#include <stdexcept>
#include <string>
#include <utility>
#include "Common/Cpp/Time.h"
#include "Common/Cpp/Concurrency/AsyncTask.h"
#include "Common/Cpp/Concurrency/ConditionVariable.h"
#include "Common/Cpp/Concurrency/Mutex.h"
#include "Common/Cpp/Concurrency/ThreadPool.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/Tools/GlobalThreadPools.h"
#include "AIPlaysAll/AIPlaysAll_ClipRate.h"
#include "AIPlaysAll/AIPlaysAll_ShinyClip.h"
#include "StreamHistorySession.h"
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


//  Which frames of a video of 60 a second stay in a history of 30 seconds at 2
//  a second: as ever without a clip, and the last 12 seconds at 15 a second on
//  top of that while a program wants one.
class Test_StreamHistoryTracker_ClipRate : public UnitTest{
    struct Frame{
        WallClock timestamp;
        bool clip_only;
    };
    struct Player{
        AIPlaysAll::HistoryRate rate;
        std::deque<Frame> frames;
        uint64_t played = 0;
        WallClock start = WallClock(std::chrono::hours(1));

        explicit Player(size_t fps) : rate(fps) {}

        void play(std::chrono::seconds time){
            for (const uint64_t end = played + 60 * (uint64_t)time.count(); played < end; played++){
                const WallClock timestamp = start + std::chrono::microseconds(played * 1000000 / 60);
                const AIPlaysAll::HistoryRate::Take take = rate.take(timestamp);
                if (take == AIPlaysAll::HistoryRate::Take::NO){
                    continue;
                }
                frames.push_back(Frame{timestamp, take == AIPlaysAll::HistoryRate::Take::CLIP_ONLY});
                AIPlaysAll::drop_old_frames(frames, std::chrono::seconds(30));
            }
        }
        //  The frames that a video of an error report has: 30 seconds of 2 a
        //  second, without a hole.
        bool error_video_fine() const{
            size_t count = 0;
            WallClock last = frames.front().timestamp;
            for (const Frame& frame : frames){
                if (frame.clip_only){
                    continue;
                }
                if (frame.timestamp - last > std::chrono::milliseconds(600)){
                    return false;
                }
                last = frame.timestamp;
                count++;
            }
            return count >= 60 && count <= 61;
        }
        size_t for_clip_only() const{
            return (size_t)std::count_if(frames.begin(), frames.end(), [](const Frame& frame){ return frame.clip_only; });
        }
        //  The last 12 seconds.
        size_t in_clip() const{
            return (size_t)std::count_if(frames.begin(), frames.end(), [&](const Frame& frame){
                return frame.timestamp >= frames.back().timestamp - AIPlaysAll::CLIP_LENGTH;
            });
        }
    };

public:
    Test_StreamHistoryTracker_ClipRate()
        : UnitTest("StreamHistoryTracker: frames kept for a clip")
    {}

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        using std::chrono::seconds;

        Player low(2);
        low.play(seconds(60));
        if (!low.error_video_fine() || low.for_clip_only() != 0){
            return std::string("Not 2 frames a second without a clip.");
        }
        low.rate.set_clip(true);
        low.play(seconds(60));
        if (low.in_clip() < 180 || low.in_clip() > 181){
            return "The clip has " + std::to_string(low.in_clip()) + " frames, not 15 a second.";
        }
        if (low.frames.size() > 220){
            return std::to_string(low.frames.size()) + " frames are kept: also old ones that are only for a clip.";
        }
        if (!low.error_video_fine()){
            return std::string("The video of an error is not the same while a clip is wanted.");
        }
        low.rate.set_clip(false);
        low.play(seconds(13));
        if (!low.error_video_fine() || low.for_clip_only() != 0){
            return std::string("Not back to 2 frames a second after the clip.");
        }

        //  A higher rate of the user's own stays.
        Player high(30);
        high.rate.set_clip(true);
        high.play(seconds(60));
        if (high.for_clip_only() != 0 || high.in_clip() < 360 || high.in_clip() > 361){
            return std::string("The user's own 30 frames a second changed.");
        }

        //  The computer's clock is set back an hour, as Windows does when it
        //  gets the time from the internet.
        Player back(2);
        back.play(seconds(60));
        back.start -= std::chrono::hours(1);
        back.rate.set_clip(true);
        back.play(seconds(60));
        if (back.in_clip() < 180 || back.in_clip() > 181 || back.frames.size() > 220 || !back.error_video_fine()){
            return "With the clock set back " + std::to_string(back.frames.size()) + " frames are kept.";
        }
        return true;
    }
};


class Test_StreamHistoryTracker_ClipSize : public UnitTest{
public:
    Test_StreamHistoryTracker_ClipSize()
        : UnitTest("StreamHistoryTracker: size of a clip")
    {}

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        using AIPlaysAll::video_size_within;
        const std::pair<int, int> hd(1280, 720);
        if (video_size_within(1280, 720, 181, 0) != hd || video_size_within(1280, 720, 20, AIPlaysAll::CLIP_VIDEO_BYTES) != hd){
            return std::string("A video that fits is made smaller.");
        }
        if (video_size_within(1280, 720, 181, AIPlaysAll::CLIP_VIDEO_BYTES) != std::pair<int, int>(768, 432)){
            return std::string("A clip of 12 seconds is not 768 x 432.");
        }
        for (const std::pair<int, int>& from : {hd, std::pair<int, int>(1920, 1080), std::pair<int, int>(1280, 960), std::pair<int, int>(720, 1280)}){
            for (const size_t frames : {(size_t)181, (size_t)361}){
                const std::pair<int, int> to = video_size_within(from.first, from.second, frames, AIPlaysAll::CLIP_VIDEO_BYTES);
                if (to.first % 2 != 0 || to.second % 2 != 0 || to.first > from.first || to.second > from.second){
                    return std::string("A size that cannot be written.");
                }
                if ((uint64_t)to.first * (uint64_t)to.second * frames / 8 > AIPlaysAll::CLIP_VIDEO_BYTES){
                    return std::string("Over the limit at one bit a pixel.");
                }
            }
        }
        return true;
    }
};


//  The rate goes back however a program ends, and not while another one on the
//  same console still wants a clip.
class Test_StreamHistoryTracker_ClipScope : public UnitTest{
public:
    Test_StreamHistoryTracker_ClipScope()
        : UnitTest("StreamHistoryTracker: ShinyClipScope")
    {}

    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        const StreamHistorySession history(logger);
        const StreamHistorySession other(logger);
        try{
            AIPlaysAll::ShinyClipScope program(history);
            {
                AIPlaysAll::ShinyClipScope second(history);
                if (history.clip_users() != 2){
                    return std::string("Two scopes are not counted.");
                }
            }
            if (history.clip_users() != 1 || other.clip_users() != 0){
                return std::string("A scope changed another one.");
            }
            throw std::runtime_error("A program that ends by an error.");
        }catch (const std::runtime_error&){}
        if (history.clip_users() != 0){
            return std::string("The rate of a clip stays after an exception.");
        }
        return true;
    }
};


void add_tests_StreamHistoryTracker(UnitTestDatabase& database){
    database.add<Test_StreamHistoryTracker_Destroy>();
    database.add<Test_StreamHistoryTracker_ClipRate>();
    database.add<Test_StreamHistoryTracker_ClipSize>();
    database.add<Test_StreamHistoryTracker_ClipScope>();
}



}
