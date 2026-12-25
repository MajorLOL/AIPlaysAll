/*  PABotBase2: Controller
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#ifndef PokemonAutomation_NintendoSwitch_PABotBase2_Controller_H
#define PokemonAutomation_NintendoSwitch_PABotBase2_Controller_H

#include "Controllers/PABotBase2/PABotBase2_Connection.h"
#include "NintendoSwitch/Controllers/NintendoSwitch_ControllerWithScheduler.h"

namespace PokemonAutomation{
namespace NintendoSwitch{



class PABotBase2_Controller : public ControllerWithScheduler{
public:
    PABotBase2_Controller(
        Logger& logger,
        RecursiveThrottler& logging_throttler,
        PABotBase2::Connection& connection
    )
        : ControllerWithScheduler(logger, logging_throttler)
        , m_connection(connection)
    {}

    void stop_with_error(std::string error_message) noexcept;

    bool is_ready() const{
        return m_connection.is_ready();
    }
    std::string error_string() const;


public:
    void cancel_all_commands();
    void replace_on_next_command();
    bool cancel_all_and_wait(Milliseconds timeout);

    void wait_for_all(Cancellable* cancellable);


protected:
    //  These are set on construction and never changed again. So it is safe to
    //  access these asynchronously.
    PABotBase2::Connection& m_connection;

    mutable SpinLock m_error_lock;
    std::string m_error_string;

    //  AIPlaysAll: goes up with every error. When the board is ready again,
    //  update_status() clears the error that was there before it asked, and
    //  not one that arrived since: the answer can be older than that one.
    //  Both are under "m_error_lock".
    uint64_t m_error_count = 0;
};



}
}
#endif
