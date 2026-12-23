/*  AIPlaysAll Virtual Pad
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  A controller without a board: VIIPER (AIPlaysAll_Viiper.h) makes an Xbox
 *  360 controller or a DualShock 4 on this computer, and the program plays on
 *  it. For a game on this computer, and for a console through its Remote Play
 *  client (chiaki-ng, xbox.com/remoteplay). "Virtual controller" in the list
 *  of controllers. Experimental.
 *
 *  A program sees the wired controller of a Switch, as with a board. A board
 *  keeps the time of the buttons itself; here a thread of the program does
 *  (AIPlaysAll_StatePlayer.h).
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_VirtualPad_H
#define PokemonAutomation_AIPlaysAll_VirtualPad_H

#include <stdint.h>
#include <memory>
#include <string>
#include <vector>
#include <QString>
#include "Common/Cpp/Concurrency/AsyncTask.h"
#include "Common/Cpp/Concurrency/Mutex.h"
#include "Controllers/ControllerConnection.h"
#include "Controllers/ControllerDescriptor.h"
#include "NintendoSwitch/NintendoSwitch_Settings.h"
#include "NintendoSwitch/Controllers/NintendoSwitch_ControllerWithScheduler.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"
#include "AIPlaysAll_StatePlayer.h"
#include "AIPlaysAll_Viiper.h"

namespace PokemonAutomation{

class UnitTestDatabase;

namespace AIPlaysAll{


//  A problem in words: a few in English for the log; for the user, what it is
//  and what to do about it (may be empty).
struct ProblemText{
    std::string for_log;
    QString what;
    QString advice;
};
ProblemText problem_text(const Viiper::Outcome& outcome, uint16_t port);


//  Which controller it is. The settings keep its name in VIIPER.
class VirtualPad_Descriptor final : public UiState<const VirtualPad_Descriptor, ControllerDescriptor>{
public:
    static constexpr ControllerInterface INTERFACE_NAME = ControllerInterface::VirtualPad;

public:
    VirtualPad_Descriptor(Viiper::Pad pad = Viiper::Pad::XBOX_360);

    Viiper::Pad pad() const{
        return m_pad;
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
    Viiper::Pad m_pad;
};



//  Keeps the controller there for as long as this object is. A thread looks
//  for VIIPER, adds the controller, and does it again when it is lost.
class VirtualPad_Connection final : public ControllerConnection{
public:
    VirtualPad_Connection(Logger& logger, Viiper::Pad pad, uint16_t port = Viiper::DEFAULT_PORT);
    ~VirtualPad_Connection();

    Viiper::Pad pad() const{
        return m_pad;
    }

    //  Is the controller there now?
    bool is_open() const;

    //  What is held down from now on: a packet of make_packet(). A controller
    //  that comes back after it was lost gets the last one.
    void send(const std::vector<uint8_t>& packet) noexcept;


private:
    void thread_loop();
    void show_problem(const Viiper::Outcome& outcome);


private:
    Logger& m_logger;
    const Viiper::Pad m_pad;
    const uint16_t m_port;

    mutable Mutex m_lock;
    std::unique_ptr<Viiper::VirtualPad> m_open;
    std::vector<uint8_t> m_held;

    //  Only for the thread: the last one that was shown.
    Viiper::Problem m_problem = Viiper::Problem::NONE;

    AsyncTask m_thread;
};



class ProController_VirtualPad final :
    public NintendoSwitch::ProController,
    public NintendoSwitch::ControllerWithScheduler
{
public:
    using ContextType = NintendoSwitch::ProControllerContext;

    ProController_VirtualPad(Logger& logger, VirtualPad_Connection& connection);
    ~ProController_VirtualPad();


public:
    virtual Logger& logger() override{
        return m_logger;
    }
    virtual bool is_ready() const override{
        return m_connection.is_open();
    }

    virtual ControllerPerformanceClass performance_class() const override{
        return ControllerPerformanceClass::SerialPABotBase_Wired;
    }
    virtual Milliseconds ticksize() const override{
        return Milliseconds::zero();
    }
    virtual Milliseconds cooldown() const override{
        return Milliseconds(8);
    }
    virtual Milliseconds timing_variation() const override{
        return NintendoSwitch::ConsoleSettings::instance().TIMING_OPTIONS.WIRED;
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

    //  The controllers of VIIPER that we use do not turn.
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

    void throw_if_gone() const;


private:
    VirtualPad_Connection& m_connection;
    StatePlayer m_player;
};


//  Against a made-up VIIPER (AIPlaysAll_VirtualPad_Tests.cpp).
void add_tests_VirtualPad(UnitTestDatabase& database);



}
}
#endif
