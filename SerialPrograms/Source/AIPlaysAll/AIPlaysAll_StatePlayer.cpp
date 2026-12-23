/*  AIPlaysAll State Player
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include "Common/Cpp/Concurrency/ThreadPool.h"
#include "AIPlaysAll_StatePlayer.h"

namespace PokemonAutomation{
namespace AIPlaysAll{

namespace{

//  How long a wait goes on before it looks at its Cancellable again.
constexpr std::chrono::milliseconds CANCEL_CHECK(50);

//  A state that this computer starts later than this lasts its whole time from
//  then on: a press that is cut short could be missed by the game.
constexpr std::chrono::milliseconds TOO_LATE(10);

}


StatePlayer::StatePlayer(ThreadPool& thread_pool, Packet released, std::function<void(const Packet& packet)> send)
    : m_released(std::move(released))
    , m_send(std::move(send))
    , m_sent(m_released)
    , m_thread(thread_pool.dispatch_now_blocking([this]{ thread_loop(); }))
{}
StatePlayer::~StatePlayer(){
    cancel();
    {
        std::lock_guard<Mutex> lg(m_lock);
        m_stopping = true;
    }
    m_wait.wake();
    m_thread.wait_and_ignore_exceptions();
}


void StatePlayer::push(Cancellable* cancellable, Packet packet, WallDuration duration){
    if (duration <= WallDuration::zero()){
        return;
    }
    {
        std::unique_lock<Mutex> lg(m_lock);
        const uint64_t epoch = m_epoch;
        while (true){
            if (cancellable != nullptr){
                cancellable->throw_if_cancelled();
            }
            if (m_epoch != epoch){
                return;
            }
            if (m_replace || m_waiting.size() < MAX_WAITING){
                break;
            }
            m_cv.wait_for(lg, CANCEL_CHECK);
        }
        if (m_replace){
            m_replace = false;
            m_waiting.clear();
            m_playing = false;
        }
        m_waiting.push_back({std::move(packet), std::chrono::duration_cast<Clock::duration>(duration)});
    }
    m_wait.wake();
}

void StatePlayer::wait_for_all(Cancellable* cancellable){
    std::unique_lock<Mutex> lg(m_lock);
    while (m_playing || !m_waiting.empty()){
        if (cancellable != nullptr){
            cancellable->throw_if_cancelled();
        }
        m_cv.wait_for(lg, CANCEL_CHECK);
    }
}

void StatePlayer::cancel(){
    {
        std::lock_guard<Mutex> lg(m_lock);
        m_epoch++;
        m_replace = false;
        m_waiting.clear();
        m_playing = false;
    }
    m_cv.notify_all();
    m_wait.wake();
}
void StatePlayer::replace_on_next(){
    {
        std::lock_guard<Mutex> lg(m_lock);
        m_epoch++;
        m_replace = true;
    }
    m_cv.notify_all();
}

bool StatePlayer::wait_until_released(WallDuration timeout){
    std::unique_lock<Mutex> lg(m_lock);
    return m_cv.wait_for(lg, timeout, [this]{
        return !m_playing && m_waiting.empty() && !m_sending && m_sent == m_released;
    });
}


void StatePlayer::send_if_new(std::unique_lock<Mutex>& lock, const Packet& packet){
    if (m_sent == packet){
        return;
    }
    m_sent = packet;
    m_sending = true;
    lock.unlock();
    m_send(packet);
    lock.lock();
    m_sending = false;
}

void StatePlayer::thread_loop(){
    std::unique_lock<Mutex> lg(m_lock);
    Packet current = m_released;
    while (true){
        const Clock::time_point now = Clock::now();

        //  A state is playing, and it has not ended yet.
        if (m_playing && now < m_until){
            send_if_new(lg, current);
            if (m_playing && Clock::now() < m_until){
                m_wait.wait_until(lg, m_until);
            }
            continue;
        }

        //  The next one.
        if (!m_waiting.empty()){
            Clock::time_point start = m_playing ? m_until : now;
            if (now - start > TOO_LATE){
                start = now;
            }
            current = std::move(m_waiting.front().packet);
            m_until = start + m_waiting.front().duration;
            m_waiting.pop_front();
            m_playing = true;
            m_cv.notify_all();
            send_if_new(lg, current);
            continue;
        }

        //  That was all.
        current = m_released;
        send_if_new(lg, current);
        if (!m_waiting.empty() || m_sent != m_released){
            continue;
        }
        m_playing = false;
        m_cv.notify_all();
        if (m_stopping){
            return;
        }
        m_wait.wait_until(lg, Clock::time_point::max());
    }
}



}
}
