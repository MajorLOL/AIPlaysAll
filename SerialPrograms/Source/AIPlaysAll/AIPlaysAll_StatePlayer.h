/*  AIPlaysAll State Player
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Plays the states of a controller one after the other, each for as long as
 *  it lasts. A board does this for the other controllers; a controller that
 *  this computer makes itself (AIPlaysAll_VirtualPad.h) has no board, so a
 *  thread of the program does it. A state is a packet here: the bytes that
 *  say what is held down.
 *
 *  A state starts when the one before it ends, not when its turn comes up a
 *  little later: small delays do not add up. After the last one everything is
 *  let go. No Qt in here.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_StatePlayer_H
#define PokemonAutomation_AIPlaysAll_StatePlayer_H

#include <stdint.h>
#include <deque>
#include <functional>
#include <vector>
#include "Common/Cpp/Time.h"
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/Concurrency/AsyncTask.h"
#include "Common/Cpp/Concurrency/ConditionVariable.h"
#include "Common/Cpp/Concurrency/Mutex.h"
#include "AIPlaysAll_PreciseWait.h"

namespace PokemonAutomation{

class ThreadPool;

namespace AIPlaysAll{


class StatePlayer{
public:
    using Packet = std::vector<uint8_t>;

    //  How many states wait at most: push() waits for room after that.
    static constexpr size_t MAX_WAITING = 16;

    //  "released" is the packet with nothing held down. "send" is called on
    //  the thread of the player, only when the packet is another one. It must
    //  not throw.
    StatePlayer(ThreadPool& thread_pool, Packet released, std::function<void(const Packet& packet)> send);
    //  Lets everything go, then stops.
    ~StatePlayer();

    //  Plays "packet" for "duration" after all that is waiting. Waits while
    //  the line is full; it is dropped if cancel() or replace_on_next() comes
    //  in between. Throws OperationCancelledException if "cancellable" is
    //  cancelled.
    void push(Cancellable* cancellable, Packet packet, WallDuration duration);

    //  Waits until the last state has ended.
    void wait_for_all(Cancellable* cancellable);

    //  Drops all that is waiting and lets everything go at once.
    void cancel();
    //  All of it goes on until the next push(), which drops the rest and takes
    //  over without a gap.
    void replace_on_next();

    //  Waits until nothing is held down any more. False if that takes longer.
    bool wait_until_released(WallDuration timeout);


private:
    using Clock = PreciseWait::Clock;

    struct Entry{
        Packet packet;
        Clock::duration duration;
    };

    void thread_loop();
    void send_if_new(std::unique_lock<Mutex>& lock, const Packet& packet);


private:
    const Packet m_released;
    const std::function<void(const Packet& packet)> m_send;

    Mutex m_lock;
    //  For the threads that wait for the player; the player has m_wait.
    ConditionVariable m_cv;
    PreciseWait m_wait;

    std::deque<Entry> m_waiting;
    //  A state is playing, until "m_until".
    bool m_playing = false;
    Clock::time_point m_until;
    //  What the other side has last heard, or is hearing now.
    Packet m_sent;
    bool m_sending = false;

    //  One more with each cancel() and replace_on_next().
    uint64_t m_epoch = 0;
    bool m_replace = false;
    bool m_stopping = false;

    AsyncTask m_thread;
};



}
}
#endif
