/*  AIPlaysAll Switch Pi: the controller
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  A Raspberry Pi as the controller of a Switch, instead of a board
 *  (experimental): "TCP: Raspberry Pi (NXBT)" in the list of controllers.
 *  AIPlaysAll_SwitchPi.h says what goes over the network.
 *
 *  A program sees the wireless Pro Controller of the first Switch. As with
 *  sys-botbase 3, the other side has a line of states and keeps their time;
 *  this side keeps that line filled.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_SwitchPiController_H
#define PokemonAutomation_AIPlaysAll_SwitchPiController_H

#include <stdint.h>
#include <algorithm>
#include <chrono>
#include <memory>
#include <optional>
#include <string>
#include "Common/Cpp/Time.h"
#include "Common/Cpp/Concurrency/AsyncTask.h"
#include "Common/Cpp/Concurrency/ConditionVariable.h"
#include "Common/Cpp/Concurrency/Mutex.h"
#include "Controllers/ControllerConnection.h"
#include "Controllers/ControllerDescriptor.h"
#include "NintendoSwitch/NintendoSwitch_Settings.h"
#include "NintendoSwitch/Controllers/NintendoSwitch_ControllerWithScheduler.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"
#include "AIPlaysAll_SwitchPi.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


//  Which Raspberry Pi: its address, as it was typed. Not the token
//  (SwitchPi::kept_token() has that).
class SwitchPi_Descriptor final : public UiState<const SwitchPi_Descriptor, ControllerDescriptor>{
public:
    static constexpr ControllerInterface INTERFACE_NAME = ControllerInterface::RaspberryPi;

public:
    //  Without an address: the one of the setup.
    SwitchPi_Descriptor();
    explicit SwitchPi_Descriptor(std::string address);

    const std::string& address() const{
        return m_address;
    }

    virtual bool operator==(const ControllerDescriptor& x) const override;
    virtual std::string display_name() const override;

    virtual JsonValue to_json() const override;
    virtual void load_json(const JsonValue& json) override;

    virtual std::unique_ptr<ControllerConnection> open_connection(Logger& logger) const override;
    virtual std::unique_ptr<AbstractController> make_controller(
        Logger& logger,
        ControllerConnection& connection,
        ControllerType controller_type
    ) const override;

private:
    std::string m_address;
};



//  Keeps the connection to the Pi for as long as this object is. A thread logs
//  in, listens, and does it again when the connection is lost.
//
//  It is ready once the Switch was there, and stays so (like the connection of
//  a board that can lose its console): is_open() is about now.
class SwitchPi_Connection final : public ControllerConnection{
public:
    //  Longer waits for the Pi than this many states on their way. (It takes 256.)
    static constexpr uint64_t QUEUE_SIZE = 64;

    //  "silence" and "away" are shorter for the tests, "goodbye" is longer.
    struct Times{
        //  A Pi that says nothing for this long is gone.
        std::chrono::milliseconds silence{5000};
        //  A Switch that is away for this long is not coming back by itself:
        //  the program that plays should know. What is pressed until then is
        //  lost, as with a wireless controller.
        std::chrono::milliseconds away{15000};
        //  Between two tries, and when only the user can solve it.
        std::chrono::milliseconds retry{2000};
        std::chrono::milliseconds retry_unlikely{30000};
        //  For the Pi to hear that we are leaving.
        std::chrono::milliseconds goodbye = SwitchPi::Talk::GOODBYE_TIMEOUT;
    };

    SwitchPi_Connection(Logger& logger, const std::string& address, std::string token);
    SwitchPi_Connection(Logger& logger, const std::string& address, std::string token, Times times);
    ~SwitchPi_Connection();

    //  Is the Pi there, and the Switch too?
    bool is_open() const;

    //  Plays "state" for "duration" after all that is on its way. Waits while
    //  the line is full; it is dropped if cancel() or replace_on_next() comes
    //  in between. Throws InvalidConnectionStateException when the program that
    //  plays should know: the Pi is gone, or was gone with states of its, or
    //  the Switch stays away.
    void push(Cancellable* cancellable, const SwitchPi::PadState& state, Milliseconds duration);
    //  Waits until the Pi has played all of it.
    void wait_for_all(Cancellable* cancellable);

    //  Drops all of it, and everything is let go at once.
    void cancel_all();
    //  All of it goes on until the next push(), which takes over without a gap.
    void replace_on_next();
    //  Waits until the Pi says that nothing is held down any more. False if
    //  that takes longer.
    bool wait_until_released(WallDuration timeout);


private:
    void thread_loop();
    //  Until the connection is over.
    void listen(SwitchPi::Talk& talk);
    void show_problem(const SwitchPi::Outcome& outcome);
    void show_console(SwitchPi::Console console);

    //  Both under the lock.
    void throw_if_gone();
    uint64_t on_their_way() const{
        return m_sent - std::max(m_done, m_dropped);
    }


private:
    Logger& m_logger;
    const std::optional<SwitchPi::Address> m_address;
    const std::string m_token;
    const Times m_times;

    mutable Mutex m_lock;
    ConditionVariable m_cv;

    //  There while we are logged in.
    std::shared_ptr<SwitchPi::Talk> m_talk;
    SwitchPi::Console m_console = SwitchPi::Console::STARTING;
    std::chrono::steady_clock::time_point m_away_since;

    //  The states are numbered from 1 on each connection.
    uint64_t m_sent = 0;
    uint64_t m_done = 0;        //  The Pi is done with these,
    uint64_t m_dropped = 0;     //  and these were cancelled or replaced.
    //  One more with each cancel_all() and replace_on_next().
    uint64_t m_epoch = 0;
    bool m_replace = false;
    //  The connection was lost with states of the program: it hears so once.
    bool m_lost_some = false;

    //  Only for the thread: the last one that was shown.
    SwitchPi::Problem m_problem = SwitchPi::Problem::NONE;

    AsyncTask m_thread;
};



class ProController_SwitchPi final :
    public NintendoSwitch::ProController,
    public NintendoSwitch::ControllerWithScheduler
{
public:
    using ContextType = NintendoSwitch::ProControllerContext;

    ProController_SwitchPi(Logger& logger, SwitchPi_Connection& connection);
    ~ProController_SwitchPi();


public:
    virtual Logger& logger() override{
        return m_logger;
    }
    virtual bool is_ready() const override{
        return m_connection.is_open();
    }

    //  Not measured on a Switch yet, so as little is promised as possible. The
    //  Pi keeps the time to the millisecond, but NXBT looks at it 132 times a
    //  second and Bluetooth sends when it can. So: not "wired" or "wireless",
    //  which the programs that need precision ask for.
    virtual ControllerPerformanceClass performance_class() const override{
        return ControllerPerformanceClass::SysbotBase;
    }
    virtual Milliseconds ticksize() const override{
        return Milliseconds::zero();
    }
    //  Three rounds of NXBT.
    virtual Milliseconds cooldown() const override{
        return Milliseconds(24);
    }
    //  A careful guess: what a wireless board has, and at least 30 ms.
    virtual Milliseconds timing_variation() const override{
        return std::max<Milliseconds>(
            NintendoSwitch::ConsoleSettings::instance().TIMING_OPTIONS.WIRELESS,
            Milliseconds(30)
        );
    }
    virtual bool atomic_multibutton() const override{
        return true;
    }


public:
    virtual void cancel_all_commands() override;
    virtual void replace_on_next_command() override;
    virtual bool cancel_all_and_wait(Milliseconds timeout) override;

    virtual void wait_for_all(Cancellable* cancellable) override;


public:
    //  Superscalar Commands (the "ssf" framework)

    virtual void issue_barrier(Cancellable* cancellable) override{
        ControllerWithScheduler::issue_barrier(cancellable);
    }
    virtual void issue_nop(Cancellable* cancellable, Milliseconds duration) override{
        ControllerWithScheduler::issue_nop(cancellable, duration);
    }

    virtual void issue_buttons(
        Cancellable* cancellable,
        Milliseconds delay, Milliseconds hold, Milliseconds cooldown,
        NintendoSwitch::Button button
    ) override{
        ControllerWithScheduler::issue_buttons(cancellable, delay, hold, cooldown, button);
    }
    virtual void issue_dpad(
        Cancellable* cancellable,
        Milliseconds delay, Milliseconds hold, Milliseconds cooldown,
        NintendoSwitch::DpadPosition position
    ) override{
        ControllerWithScheduler::issue_dpad(cancellable, delay, hold, cooldown, position);
    }
    virtual void issue_left_joystick(
        Cancellable* cancellable,
        Milliseconds delay, Milliseconds hold, Milliseconds cooldown,
        const JoystickPosition& position
    ) override{
        ControllerWithScheduler::issue_left_joystick(cancellable, delay, hold, cooldown, position);
    }
    virtual void issue_right_joystick(
        Cancellable* cancellable,
        Milliseconds delay, Milliseconds hold, Milliseconds cooldown,
        const JoystickPosition& position
    ) override{
        ControllerWithScheduler::issue_right_joystick(cancellable, delay, hold, cooldown, position);
    }

    //  NXBT does not turn.
    virtual void issue_gyro_accel_x(
        Cancellable* cancellable,
        Milliseconds delay, Milliseconds hold, Milliseconds cooldown,
        int16_t value
    ) override{
        ControllerWithScheduler::issue_gyro_accel_x(cancellable, delay, hold, cooldown, value);
    }
    virtual void issue_gyro_accel_y(
        Cancellable* cancellable,
        Milliseconds delay, Milliseconds hold, Milliseconds cooldown,
        int16_t value
    ) override{
        ControllerWithScheduler::issue_gyro_accel_y(cancellable, delay, hold, cooldown, value);
    }
    virtual void issue_gyro_accel_z(
        Cancellable* cancellable,
        Milliseconds delay, Milliseconds hold, Milliseconds cooldown,
        int16_t value
    ) override{
        ControllerWithScheduler::issue_gyro_accel_z(cancellable, delay, hold, cooldown, value);
    }
    virtual void issue_gyro_rotate_x(
        Cancellable* cancellable,
        Milliseconds delay, Milliseconds hold, Milliseconds cooldown,
        int16_t value
    ) override{
        ControllerWithScheduler::issue_gyro_rotate_x(cancellable, delay, hold, cooldown, value);
    }
    virtual void issue_gyro_rotate_y(
        Cancellable* cancellable,
        Milliseconds delay, Milliseconds hold, Milliseconds cooldown,
        int16_t value
    ) override{
        ControllerWithScheduler::issue_gyro_rotate_y(cancellable, delay, hold, cooldown, value);
    }
    virtual void issue_gyro_rotate_z(
        Cancellable* cancellable,
        Milliseconds delay, Milliseconds hold, Milliseconds cooldown,
        int16_t value
    ) override{
        ControllerWithScheduler::issue_gyro_rotate_z(cancellable, delay, hold, cooldown, value);
    }

    virtual void issue_full_controller_state(
        Cancellable* cancellable,
        bool enable_logging,
        Milliseconds duration,
        NintendoSwitch::Button button,
        NintendoSwitch::DpadPosition dpad,
        const JoystickPosition& left_joystick,
        const JoystickPosition& right_joystick
    ) override{
        ControllerWithScheduler::issue_full_controller_state(
            cancellable,
            enable_logging,
            duration,
            button,
            dpad,
            left_joystick,
            right_joystick
        );
    }


public:
    //  High speed RPCs.

    virtual void issue_mash_button(
        Cancellable* cancellable,
        Milliseconds duration,
        NintendoSwitch::Button button,
        Milliseconds delay, Milliseconds hold, Milliseconds cooldown
    ) override{
        ControllerWithScheduler::issue_mash_button(cancellable, duration, button, delay, hold, cooldown);
    }
    virtual void issue_mash_button(
        Cancellable* cancellable,
        Milliseconds duration,
        NintendoSwitch::Button button0, NintendoSwitch::Button button1
    ) override{
        ControllerWithScheduler::issue_mash_button(cancellable, duration, button0, button1);
    }
    virtual void issue_mash_AZs(
        Cancellable* cancellable,
        Milliseconds duration
    ) override{
        ControllerWithScheduler::issue_mash_AZs(cancellable, duration);
    }
    virtual void issue_system_scroll(
        Cancellable* cancellable,
        Milliseconds delay, Milliseconds hold, Milliseconds cooldown,
        NintendoSwitch::DpadPosition direction  //  Diagonals not allowed.
    ) override{
        ControllerWithScheduler::issue_system_scroll(cancellable, delay, hold, cooldown, direction);
    }


private:
    virtual void execute_state(
        Cancellable* cancellable,
        const SuperscalarScheduler::ScheduleEntry& entry
    ) override;


private:
    SwitchPi_Connection& m_connection;
};



}
}
#endif
