/*  PABotBase2: OEM Controller (Nintendo Switch 1)
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#ifndef PokemonAutomation_NintendoSwitch_PABotBase2_OemController_H
#define PokemonAutomation_NintendoSwitch_PABotBase2_OemController_H

#include "Common/ControllerStates/NintendoSwitch_OemController_State.h"
#include "Controllers/ControllerStatusThread.h"
//#include "NintendoSwitch/NintendoSwitch_Settings.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"
#include "NintendoSwitch_PABotBase2_Controller.h"

namespace PokemonAutomation{
namespace NintendoSwitch{



class PABotBase2_OemController :
    public PABotBase2_Controller,
    private ControllerStatusThreadCallback
{
public:
    using ContextType = ProControllerContext;

    static void add_message_loggers(PABotBase2::MessageLogger& message_logger);


public:
    PABotBase2_OemController(
        Logger& logger,
        RecursiveThrottler& logging_throttler,
        PABotBase2::Connection& connection,
        ControllerType controller_type,
        std::function<void(double magnitude)> on_rumble
    );
    ~PABotBase2_OemController();
    void stop();

    static bool run_preconnect_configure(
        Logger& logger,
        PABotBase2::Connection& connection,
        ControllerType controller_type
    );

    //  AIPlaysAll: the console said, since this controller was made, that it
    //  does not allow a Pro Controller or Joy-Con on a cable ("Pro Controller
    //  Wired Communication" is off), and has not taken it after that. It says
    //  so once, when the cable is plugged in (AIPlaysAll_WiredFallback.h).
    bool usb_refused() const{
        return m_usb_refused.load(std::memory_order_acquire);
    }

    ControllerPlayerNumber get_player_number(Cancellable& cancellable);
    //  AIPlaysAll: the same as the status thread last read it (once a second),
    //  without asking the board: for the window, which must not wait for it.
    ControllerPlayerNumber last_player_number() const{
        return m_player_number.load(std::memory_order_relaxed);
    }
    //  AIPlaysAll: for the error of a console that does not take it.
    ControllerType controller_type() const{
        return m_controller_type;
    }


protected:
    static Button populate_report_buttons(
        OemController_State0x30_Buttons& buttons,
        const SwitchControllerState& controller_state
    );
    static bool populate_report_gyro(
        OemController_State0x30_Gyro& gyro,
        const SwitchControllerState& controller_state
    );

    void issue_report(
        Cancellable* cancellable,
        WallDuration duration,
        const OemController_State0x30_Buttons& buttons
    );
    void issue_report(
        Cancellable* cancellable,
        WallDuration duration,
        const OemController_State0x30_Buttons& buttons,
        const OemController_State0x30_Gyro& gyro
    );


private:
    virtual void update_status(Cancellable& cancellable) override;
    virtual void stop_with_error(std::string message) override;

#if 0
    virtual void execute_state(
        Cancellable* cancellable,
        const SuperscalarScheduler::ScheduleEntry& entry
    ) override;
#endif


protected:
    //  Shared Utils

    struct RumbleData{
        double lo_freq;
        double lo_amp;
        double hi_freq;
        double hi_amp;
    };
    static double rumble_index_to_amp(uint8_t index);
    static double rumble_index_to_freq(double index);
    static RumbleData parse_rumble(const uint8_t data[4]);
    static std::string rumble_to_str(const RumbleData& data);


protected:
    //  Do not change after construction.
    const ControllerType m_controller_type;
    ControllerPerformanceClass m_performance_class;
    Milliseconds m_ticksize;
    Milliseconds m_cooldown;
    Milliseconds m_timing_variation;

    std::function<void(double magnitude)> m_on_rumble;

    std::unique_ptr<ControllerStatusThread> m_status_thread;

    std::string m_color_html;   //  AIPlaysAll: under "m_error_lock".
    std::atomic<ControllerPlayerNumber> m_player_number;
    std::atomic<bool> m_usb_refused{false};     //  AIPlaysAll: written under "m_error_lock".
};



}
}
#endif
