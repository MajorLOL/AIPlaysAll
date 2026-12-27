/*  Console System Session
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include "Common/Cpp/ColoredText.h"
#include "Common/Cpp/EarlyShutdown.h"
#include "Common/Cpp/Logging/GlobalLogger.h"
#include "Common/Cpp/Containers/FixedLimitVector.tpp"
#include "CommonFramework/VideoPipeline/Stats/MemoryUtilizationStats.h"
#include "CommonFramework/VideoPipeline/Stats/CpuUtilizationStats.h"
#include "CommonFramework/VideoPipeline/Stats/ThreadUtilizationStats.h"
#include "Integrations/ProgramTracker.h"
#include "AIPlaysAll/AIPlaysAll_CardFeed.h"
#include "AIPlaysAll/AIPlaysAll_RunHealth.h"
#include "ConsoleSystemSession.h"

//#include <iostream>
//using std::cout;
//using std::endl;

namespace PokemonAutomation{
namespace GameConsole{


bool ConsoleSystemSession::try_shutdown() noexcept{
    bool success = true;

    global_input_remove_listener(*this);

    //  AIPlaysAll: a key held while the page closes (or gets another number of
    //  consoles) would stay pressed for up to 2 seconds.
    {
        std::lock_guard<Mutex> lg(m_lock);
        release_held_input();
    }

    m_video.remove_state_listener(m_history);
    m_video.remove_state_listener(m_history);
    //  AIPlaysAll: the picture of the capture card for OBS.
    m_video.remove_frame_listener(AIPlaysAll::CardFeed::frame_listener());
    //  AIPlaysAll: the frames a second of the run health.
    m_video.remove_frame_listener(AIPlaysAll::run_health_frame_listener());
    m_audio.remove_working_stream_listener(m_history);
    m_audio.remove_state_listener(m_history);

    m_overlay.remove_stat(*m_main_thread_utilization);
    m_overlay.remove_stat(*m_cpu_utilization);
    m_overlay.remove_stat(m_memory_usage->m_process);
    m_overlay.remove_stat(m_memory_usage->m_system);

    success &= m_video.try_shutdown();

    return success;
}
ConsoleSystemSession::~ConsoleSystemSession(){
    ProgramTracker::instance().remove_console(m_console_tracking_id);
    blocking_shutdown(
        m_logger,
        "ConsoleSystemSession",
        [this]{ return ConsoleSystemSession::try_shutdown(); }
    );
}
ConsoleSystemSession::ConsoleSystemSession(
    ConsoleSystemOption& option,
    bool allow_commands_while_locked,
    size_t console_number,
    uint64_t panel_tracking_id
)
    : m_allow_commands_while_locked(allow_commands_while_locked)
    , m_console_number(console_number)
    , m_logger(global_logger_raw(), "Console " + std::to_string(console_number))
    , m_option(option)
    , m_video(m_logger, option.m_video)
    , m_audio(m_logger, option.m_audio)
    , m_overlay(m_logger, option.m_overlay)
    , m_controllers(option.m_controllers.size())
    , m_history(m_logger)
    , m_memory_usage(new MemoryUtilizationStats())
    , m_cpu_utilization(new CpuUtilizationStat())
    , m_main_thread_utilization(new ThreadUtilizationStat(current_thread_handle(), "Main Qt Thread:"))
{
    if (option.m_controllers.size() == 1){
        m_controllers.emplace_back(m_logger, option.m_controllers[0]);
    }else{
        for (ControllerOption& controller : option.m_controllers){
            m_controllers.emplace_back(m_logger, m_controllers.size(), controller);
        }
    }

    update_status();
    m_history.set_audio_session(m_audio);
    m_history.start(
        m_audio.input_choice(),
        m_video.current_source() != nullptr
    );

    try{
        m_overlay.add_stat(m_memory_usage->m_system);
        m_overlay.add_stat(m_memory_usage->m_process);
        m_overlay.add_stat(*m_cpu_utilization);
        m_overlay.add_stat(*m_main_thread_utilization);

        m_audio.add_state_listener(m_history);
        m_video.add_state_listener(m_history);
        m_video.add_frame_listener(m_history);
        //  AIPlaysAll: the picture of the capture card for OBS (Windows gives
        //  a card to one program only, so OBS gets it from here).
        m_video.add_frame_listener(AIPlaysAll::CardFeed::frame_listener());
        //  AIPlaysAll: the frames a second of the run health (a frame
        //  counts once: AIPlaysAll_RunHealth.h).
        m_video.add_frame_listener(AIPlaysAll::run_health_frame_listener());

        m_overlay.add_hid_listener(*this);
    }catch (...){
        ConsoleSystemSession::try_shutdown();
        throw;
    }

    m_console_tracking_id = ProgramTracker::instance().add_console(panel_tracking_id, *this);
}


std::string ConsoleSystemSession::status() const{
    std::lock_guard<Mutex> lg(m_lock);
    return m_status_text;
}


JsonValue ConsoleSystemSession::to_json() const{
    std::lock_guard<Mutex> lg(m_lock);
    return m_option.to_json();
}
void ConsoleSystemSession::load_json(const JsonValue& json){
    std::lock_guard<Mutex> lg(m_lock);

    m_option.load_json(json);
    m_video.load(m_option.m_video);
    m_audio.load(m_option.m_audio);
    m_overlay.load(m_option.m_overlay);

    size_t c = 0;

    size_t stop = m_option.m_controllers.size();
    for (; c < stop; c++){
        m_controllers[c].session.load(m_option.m_controllers[c]);
    }
}


void ConsoleSystemSession::lock_controllers(std::string reason){
    std::string status;
    {
        std::lock_guard<Mutex> lg(m_lock);
        m_lock_controllers_reason = std::move(reason);
        for (ControllerEntry& controller : m_controllers){
            controller.session.set_options_locked(true);
        }
        status = update_status();
    }
    m_listeners.run_method(&Listener::on_lock_controllers);
    m_listeners.run_method(&Listener::on_input_status_change, status);
}
void ConsoleSystemSession::unlock_controllers(){
    std::string status;
    {
        std::lock_guard<Mutex> lg(m_lock);
        m_lock_controllers_reason.clear();
        global_input_clear_state();
        for (ControllerEntry& controller : m_controllers){
            controller.session.set_options_locked(false);
        }
        status = update_status();
    }
    m_listeners.run_method(&Listener::on_unlock_controllers);
    m_listeners.run_method(&Listener::on_input_status_change, status);
}
void ConsoleSystemSession::save_history(const std::string& filename){
    m_history.save(filename);
}


std::string ConsoleSystemSession::update_status(){
    //  Must call under the lock.

    //  No controllers are ready.
    bool ok = false;
    for (ControllerEntry& controller : m_controllers){
        if (controller.session.ready()){
            ok = true;
            break;
        }
    }
    if (!ok){
        m_status_text = "Controller input: " + html_color_text("&#x2b24;", COLOR_RED);
        return m_status_text;
    }

    //  Controllers are locked. (program is probably running)
    if (!m_lock_controllers_reason.empty() && !allow_commands_while_locked()){
        m_status_text = "Controller input: " + html_color_text("&#x2b24;", COLOR_PURPLE);
        return m_status_text;
    }

    //  Not focused.
    if (!m_focused){
        m_status_text = "Controller input: " + html_color_text("&#x2b24;", COLOR_ORANGE);
        return m_status_text;
    }

    //  Ready.
    m_status_text = "Controller input: " + html_color_text("&#x2b24;", COLOR_DARKGREEN);
    return m_status_text;
}
void ConsoleSystemSession::on_focus_in(){
//    cout << "ConsoleSystemSession::on_focus_in()" << endl;
    std::string status;
    {
        std::lock_guard<Mutex> lg(m_lock);
        if (m_focused){
            return;
        }
        m_focused = true;

        global_input_add_listener(*this);
        status = update_status();
    }
    m_listeners.run_method(&Listener::on_input_status_change, status);
}
void ConsoleSystemSession::on_focus_out(){
//    cout << "ConsoleSystemSession::on_focus_out()" << endl;
    std::string status;
    {
        std::lock_guard<Mutex> lg(m_lock);
        if (!m_focused){
            return;
        }
        m_focused = false;
        if (!m_lock_controllers_reason.empty() && !allow_commands_while_locked()){
            return;
        }
    }

    //  AIPlaysAll: without the lock. This waits for input that is on its way
    //  (run_controller_input()), and that needs the lock: a key held while the
    //  focus went could make the whole window hang.
    global_input_clear_state();
    global_input_remove_listener(*this);

    {
        std::lock_guard<Mutex> lg(m_lock);

        release_held_input();

        status = update_status();
    }
    m_listeners.run_method(&Listener::on_input_status_change, status);
}
void ConsoleSystemSession::release_held_input(){
    //  Must call under the lock.
    //  AIPlaysAll: only to let go of what the user still holds. Cancelling
    //  also drops the commands of a program that runs with the keyboard on
    //  (Macro, AI Plays): a click elsewhere made it lose steps.
    if (!m_input_held){
        return;
    }
    m_input_held = false;
    for (ControllerEntry& entry : m_controllers){
        std::string error = entry.session.try_run<AbstractController>([](AbstractController& controller){
            controller.cancel_all_commands();
        });
        if (!error.empty()){
            entry.session.logger().log(error, COLOR_RED);
        }
    }
}
void ConsoleSystemSession::set_allow_commands_while_locked(bool allow){
    std::string status;
    {
        std::lock_guard<Mutex> lg(m_lock);
        m_allow_commands_while_locked.store(allow, std::memory_order_relaxed);
        status = update_status();
    }
    m_listeners.run_method(&Listener::on_input_status_change, status);
}
void ConsoleSystemSession::run_controller_input(ControllerInputState& state){
    {
        std::lock_guard<Mutex> lg(m_lock);
        if (!m_focused){
            m_logger.log("Controller Input Suppressed: Not in focus.", COLOR_RED);
            return;
        }
        if (!m_lock_controllers_reason.empty() && !allow_commands_while_locked()){
            m_logger.log("Controller Input Suppressed: " + m_lock_controllers_reason, COLOR_RED);
            return;
        }
    }
    //  Outside the lock, and before the input is sent: a listener may stop
    //  what a program has running, which the input would otherwise wait for.
    m_listeners.run_method(&Listener::on_controller_input, state);

    std::lock_guard<Mutex> lg(m_lock);

//    cout << "ConsoleSystemSession::run_controller_input()" << endl;
    m_input_held = !state.is_neutral();
    for (ControllerEntry& controller : m_controllers){
        std::string error = controller.session.try_run<AbstractController>([&](AbstractController& controller){
            controller.run_controller_input(state);
        });
        if (!error.empty()){
            controller.session.logger().log("Controller Input Failed: " + error, COLOR_RED);
        }
    }
}






}
}
