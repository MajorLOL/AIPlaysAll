/*  MgbaLink Pacer
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <algorithm>
#include <format>
#include <string>
#include "Common/Cpp/Color.h"
#include "Common/Cpp/Exceptions.h"
#include "MgbaLink_Keys.h"
#include "MgbaLink_Pacer.h"

namespace PokemonAutomation{
namespace MgbaLink{


Pacer::Pacer(
    Logger& logger,
    ThreadPool& thread_pool,
    std::weak_ptr<Connection> connection,
    FrameClock clock,
    std::chrono::milliseconds period,
    std::optional<uint64_t> until
)
    : m_logger(logger)
    , m_connection(std::move(connection))
    , m_clock(clock)
    , m_period(period)
{
    wait_at(until);
    m_task = thread_pool.dispatch_now_blocking([this]{ run(); });
}
Pacer::Pacer(
    Logger& logger,
    ThreadPool& thread_pool,
    std::weak_ptr<Connection> connection,
    HoldStill,
    std::chrono::milliseconds period
)
    : m_logger(logger)
    , m_connection(std::move(connection))
    , m_period(period)
{
    m_task = thread_pool.dispatch_now_blocking([this]{ run(); });
}
Pacer::~Pacer(){
    {
        std::lock_guard<Mutex> lg(m_lock);
        m_stopping = true;
    }
    m_cv.notify_all();
    m_task.wait_and_ignore_exceptions();
}
bool Pacer::running() const{
    std::lock_guard<Mutex> lg(m_lock);
    return !m_stopping && !m_failed;
}

std::optional<uint64_t> Pacer::pause(){
    std::lock_guard<Mutex> lg(m_lock);
    m_paused = true;
    if (!m_clock){
        return std::nullopt;
    }
    return m_last_grant.value_or(m_clock->anchor_frame() + KeySchedule::LEAD_FRAMES);
}
void Pacer::resume(std::optional<uint64_t> until){
    std::lock_guard<Mutex> lg(m_lock);
    m_paused = false;
    wait_at(until);
}
void Pacer::wait_at(std::optional<uint64_t> until){
    m_until = until;
    if (m_until && m_clock){
        //  (A press that was sent late ends in the past.)
        m_patience_ends = std::max(m_clock->timestamp(*m_until), current_time()) + KEYS_PATIENCE;
    }
}
std::optional<uint64_t> Pacer::next_grant(){
    if (!m_clock){
        return 0;
    }
    std::lock_guard<Mutex> lg(m_lock);
    if (m_paused){
        return std::nullopt;
    }
    const WallClock now = current_time();
    uint64_t grant = grant_frame(*m_clock, now, KeySchedule::LEAD_FRAMES);
    if (m_until && grant > *m_until){
        if (now < m_patience_ends){
            grant = *m_until;
        }else{
            m_until.reset();
        }
    }
    //  (Never back: "until" can be a frame that was granted already.)
    grant = std::max(grant, m_last_grant.value_or(0));
    if (grant == m_last_grant){
        return std::nullopt;
    }
    //  Noted before it is sent: whoever pauses now knows of it.
    m_last_grant = grant;
    return grant;
}

void Pacer::run(){
    //  (It stands still already: say so again after the first period.)
    bool say = m_clock.has_value();
    while (true){
        const std::optional<uint64_t> grant = say ? next_grant() : std::nullopt;
        if (grant){
            std::optional<std::string> error;
            if (std::shared_ptr<Connection> connection = m_connection.lock()){
                try{
                    connection->command(std::format("GRANT {}", *grant));
                }catch (ConnectionException& e){
                    error = e.message();
                }
            }else{
                error = "the connection was closed.";
            }
            if (error){
                m_logger.log("MgbaLink: pacer stopped: " + *error, COLOR_RED);
                std::lock_guard<Mutex> lg(m_lock);
                m_failed = true;
                return;
            }
        }
        say = true;
        std::unique_lock<Mutex> lg(m_lock);
        if (m_cv.wait_for(lg, m_period, [this]{ return m_stopping; })){
            return;
        }
    }
}


}  // namespace MgbaLink
}  // namespace PokemonAutomation
