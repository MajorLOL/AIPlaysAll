/*  MgbaLink Pacer
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  Paced lockstep (design: docs/design/Lab-mGBA-Console.md, section 2): the
 *  app owns the clock and mGBA follows it. About every 8 ms the pacer sends
 *  "GRANT F0 + floor((now - t0) * 59.7275 / 1000) + 2", so the emulator runs
 *  at most two frames ahead of app time and stalls when the app does. The
 *  bridge ignores GRANT in free mode.
 *
 *  AIPlaysAll: it can also hold the emulator on the frame it is on, for as
 *  long as it lives (a program that thinks for a while, KeySender::stand_still()).
 *
 *  Runs on a thread pool task; Qt-free.
 *
 */

#ifndef PokemonAutomation_Controllers_MgbaLink_Pacer_H
#define PokemonAutomation_Controllers_MgbaLink_Pacer_H

#include <stdint.h>
#include <chrono>
#include <memory>
#include <optional>
#include "Common/Cpp/Concurrency/AsyncTask.h"
#include "Common/Cpp/Concurrency/ConditionVariable.h"
#include "Common/Cpp/Concurrency/Mutex.h"
#include "Common/Cpp/Concurrency/ThreadPool.h"
#include "Common/Cpp/Logging/AbstractLogger.h"
#include "MgbaLink_Connection.h"
#include "MgbaLink_Protocol.h"

namespace PokemonAutomation{
namespace MgbaLink{


//  Grants frames to the bridge from app time until destroyed.
class Pacer{
public:
    static constexpr std::chrono::milliseconds DEFAULT_PERIOD{8};
    //  The bridge drops its grant and runs free when nothing comes for 30 s.
    static constexpr std::chrono::milliseconds HOLD_PERIOD{5000};
    //  AIPlaysAll: how long the emulator waits for the keys after a press
    //  ("until") before it goes on without them.
    static constexpr std::chrono::milliseconds KEYS_PATIENCE{1000};

    //  Starts granting at once. "clock" is the anchor the controller
    //  schedules its KEYS against. The pacer does not keep "connection"
    //  open: it stops once its owner (the video source) closes it.
    //  "until": see resume().
    Pacer(
        Logger& logger,
        ThreadPool& thread_pool,
        std::weak_ptr<Connection> connection,
        FrameClock clock,
        std::chrono::milliseconds period = DEFAULT_PERIOD,
        std::optional<uint64_t> until = std::nullopt
    );

    //  AIPlaysAll: keeps an emulator that stands still ("GRANT 0" was said)
    //  that way: says it again every "period", so that the bridge knows that
    //  somebody is still there.
    struct HoldStill{};
    Pacer(
        Logger& logger,
        ThreadPool& thread_pool,
        std::weak_ptr<Connection> connection,
        HoldStill,
        std::chrono::milliseconds period = HOLD_PERIOD
    );

    //  Stops granting. The last grant stays with the bridge: the emulator
    //  stalls there until someone grants again (or closes the connection).
    ~Pacer();

    //  False once a GRANT failed or the connection was closed; the pacer
    //  then stops.
    bool running() const;

    //  AIPlaysAll: grants nothing more until resume(). Returns the last grant
    //  (the first one that there can be, if nothing was granted yet): the
    //  emulator runs that frame and the ones after it only later, so keys for
    //  them cannot come late. None: it holds still.
    std::optional<uint64_t> pause();
    //  AIPlaysAll: grants again, but no frame from "until" on: there a press
    //  ends, and the emulator waits for the keys that come after it. Without
    //  that, a press lasts longer than asked on a computer that is so busy
    //  that the release is sent late. After KEYS_PATIENCE it goes on.
    void resume(std::optional<uint64_t> until);

private:
    void run();
    //  The frame to grant now. None: nothing new.
    std::optional<uint64_t> next_grant();
    void wait_at(std::optional<uint64_t> until);

private:
    Logger& m_logger;
    const std::weak_ptr<Connection> m_connection;
    //  None: it holds still.
    const std::optional<FrameClock> m_clock;
    const std::chrono::milliseconds m_period;

    mutable Mutex m_lock;
    ConditionVariable m_cv;
    bool m_stopping = false;
    bool m_failed = false;
    bool m_paused = false;
    std::optional<uint64_t> m_until;
    WallClock m_patience_ends;
    std::optional<uint64_t> m_last_grant;

    AsyncTask m_task;
};


}  // namespace MgbaLink
}  // namespace PokemonAutomation
#endif
