/*  PABotBase2 Command Queue
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#ifndef PokemonAutomation_Controllers_PABotBase2_CommandQueue_H
#define PokemonAutomation_Controllers_PABotBase2_CommandQueue_H

#include <map>
#include "Common/Cpp/Logging/AbstractLogger.h"
#include "Common/Cpp/Concurrency/Mutex.h"
#include "Common/Cpp/Concurrency/ConditionVariable.h"
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/StreamConnections/PushingStreamConnections.h"
#include "Common/PABotBase2/PABotBase2_MessageProtocol.h"
#include "Common/PABotBase2/PABotBase2CC_MessageDumper.h"
#include "PABotBase2_MessageHandler.h"

namespace PokemonAutomation{
namespace PABotBase2{



class CommandQueueManager final : public Cancellable, public Cancellable::CancelListener{
public:
    CommandQueueManager(
        Logger& logger,
        CancellableScope& scope,
        ReliableStreamConnectionPushing& connection,
        const MessageLogger& message_loggers
    )
        : m_logger(logger)
        , m_connection(connection)
        , m_message_loggers(message_loggers)
    {
        attach(scope);
    }
    ~CommandQueueManager(){
        detach();
    }

    void set_command_queue_size(uint8_t command_queue_size);

    virtual bool cancel(std::exception_ptr exception) noexcept override;


public:
    enum CancelResult{
        SUCCESS,
        BUFFER_FULL,
        SUPPRESSED_DUPLICATE,
    };

    void wait_for_all(Cancellable* cancellable);
    void wait_for_command_finish(Cancellable* cancellable, uint8_t id);

    CancelResult send_cancel() noexcept;
    CancelResult send_replace_on_next() noexcept;

    //  Call after "send_cancel()". Blocks until the device has acked the
    //  cancel (and everything sent before it) or until the timeout.
    //  Returns true if acked. Throws if the connection is dead.
    bool wait_for_cancel(WallDuration timeout);

    uint8_t send_command(Cancellable* cancellable, MessageHeader& command);
    void report_command_finished(const MessageHeader& finished_message);

    //  AIPlaysAll: how far the device is with its commands. A device whose
    //  console does not listen (the cable between them is out, the console
    //  sleeps) still answers everything, but it carries out nothing.
    struct Progress{
        //  How many commands the device has carried out.
        uint64_t finished = 0;
        //  How long the command it should be busy with is past its time.
        //  Zero: it is in time, or it has nothing to do.
        WallDuration overdue = WallDuration::zero();
    };
    Progress progress() const;


private:
    bool try_push_pending_specials() noexcept;

    virtual void on_cancellable_cancel(
        Cancellable& cancellable,
        std::exception_ptr reason
    ) override;
    void cv_wait(Cancellable* cancellable, std::unique_lock<Mutex>& lg);
    void throw_if_cancelled(Cancellable* cancellable);


private:
    Logger& m_logger;
    ReliableStreamConnectionPushing& m_connection;
    const MessageLogger& m_message_loggers;

    mutable Mutex m_lock;
    ConditionVariable m_cv;
    uint8_t m_command_queue_size = 4;
    uint8_t m_command_seqnum = 0;

    uint8_t m_pending_special = PABB2_MESSAGE_OPCODE_INVALID;

    SpinLock m_pending_commands_lock;
    struct CommandHandle{
        bool finished = false;
        uint32_t device_timestamp = 0;
        uint16_t milliseconds = 0;  //  AIPlaysAll: how long it takes.
    };
    std::map<uint8_t, std::shared_ptr<CommandHandle>> m_pending_commands;

    //  AIPlaysAll: for progress().
    uint64_t m_finished_commands = 0;
    WallClock m_busy_since;         //  since when the device is busy with the first pending one
};




}
}
#endif
