/*  AIPlaysAll Switch Pi: the controller
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <mutex>
#include "Common/Cpp/Color.h"
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Json/JsonValue.h"
#include "CommonFramework/Tools/GlobalThreadPools.h"
#include "AIPlaysAll_Instances.h"
#include "AIPlaysAll_Language.h"
#include "AIPlaysAll_SwitchPiController.h"
#include "AIPlaysAll_SwitchPiSetup.h"

namespace PokemonAutomation{

template class InterfaceType_t<AIPlaysAll::SwitchPi_Descriptor>;

namespace AIPlaysAll{

using namespace NintendoSwitch;
using std::chrono::steady_clock;

namespace{

//  How often the Pi is asked if it is still there. (It drops us after five
//  seconds of silence, and lets go of everything.)
constexpr std::chrono::milliseconds PING(1000);
//  How long a wait goes on before it looks around again.
constexpr std::chrono::milliseconds LOOK(100);
constexpr std::chrono::milliseconds CANCEL_CHECK(20);
//  A longer state goes in parts.
constexpr Milliseconds LONGEST(3600 * 1000);

const char* const LOG_NAME = "Raspberry Pi (NXBT): ";

}


SwitchPi_Descriptor::SwitchPi_Descriptor()
    : SwitchPi_Descriptor(kept_switch_pi().toStdString())
{}
SwitchPi_Descriptor::SwitchPi_Descriptor(std::string address)
    : UiState<const SwitchPi_Descriptor, ControllerDescriptor>(INTERFACE_NAME)
    , m_address(std::move(address))
{}
bool SwitchPi_Descriptor::operator==(const ControllerDescriptor& x) const{
    if (typeid(*this) != typeid(x)){
        return false;
    }
    return m_address == static_cast<const SwitchPi_Descriptor&>(x).m_address;
}
std::string SwitchPi_Descriptor::display_name() const{
    return m_address;
}
JsonValue SwitchPi_Descriptor::to_json() const{
    return m_address;
}
void SwitchPi_Descriptor::load_json(const JsonValue& json){
    m_address = json.to_string_default();
}
std::unique_ptr<ControllerConnection> SwitchPi_Descriptor::open_connection(Logger& logger) const{
    const std::optional<SwitchPi::Address> address = SwitchPi::read_address(m_address);
    if (address && keep_off_address(QString::fromStdString(address->ip))){
        log_kept_off("the Raspberry Pi of a Switch");
        return nullptr;
    }
    return std::make_unique<SwitchPi_Connection>(
        logger, m_address, address ? SwitchPi::kept_token(*address) : std::string()
    );
}
std::unique_ptr<AbstractController> SwitchPi_Descriptor::make_controller(
    Logger& logger,
    ControllerConnection& connection,
    ControllerType
) const{
    return std::make_unique<ProController_SwitchPi>(logger, static_cast<SwitchPi_Connection&>(connection));
}



SwitchPi_Connection::SwitchPi_Connection(Logger& logger, const std::string& address, std::string token)
    : SwitchPi_Connection(logger, address, std::move(token), Times())
{}
SwitchPi_Connection::SwitchPi_Connection(
    Logger& logger, const std::string& address, std::string token, Times times
)
    : m_logger(logger)
    , m_address(SwitchPi::read_address(address))
    , m_token(std::move(token))
    , m_times(times)
{
    m_controller_list.emplace_back(ControllerType::NintendoSwitch_WirelessProController);
    m_current_controller = ControllerType::NintendoSwitch_WirelessProController;
    if (!m_address || SwitchPi::plain_token(m_token).empty()){
        show_problem({m_address ? SwitchPi::Problem::NO_TOKEN : SwitchPi::Problem::ADDRESS, address});
        declare_failed();
        return;
    }
    set_status_line0(tr_ui("Looking for the Raspberry Pi...").toStdString(), COLOR_DARKGREEN);
    m_thread = GlobalThreadPools::unlimited_realtime().dispatch_now_blocking([this]{ thread_loop(); });
}
SwitchPi_Connection::~SwitchPi_Connection(){
    cancel(nullptr);
    m_thread.wait_and_ignore_exceptions();
}

bool SwitchPi_Connection::is_open() const{
    std::lock_guard<Mutex> lg(m_lock);
    return m_talk && m_console == SwitchPi::Console::CONNECTED;
}

void SwitchPi_Connection::throw_if_gone(){
    if (m_lost_some){
        m_lost_some = false;
        throw InvalidConnectionStateException(
            tr_ui("The connection to the Raspberry Pi broke off while it was playing. It has released all buttons.").toStdString()
        );
    }
    if (!m_talk){
        throw InvalidConnectionStateException(
            tr_ui("The Raspberry Pi is gone. Is it on, and on the same network?").toStdString()
        );
    }
    if (m_console != SwitchPi::Console::CONNECTED && steady_clock::now() - m_away_since > m_times.away){
        throw InvalidConnectionStateException(
            tr_ui("The Raspberry Pi has lost the Switch. Is the Switch on and awake? If it does not come back, open Controllers and then Change Grip/Order on the Switch.").toStdString()
        );
    }
}

void SwitchPi_Connection::push(Cancellable* cancellable, const SwitchPi::PadState& state, Milliseconds duration){
    std::unique_lock<Mutex> lg(m_lock);
    const uint64_t epoch = m_epoch;
    while (duration > Milliseconds::zero()){
        while (true){
            if (cancellable != nullptr){
                cancellable->throw_if_cancelled();
            }
            if (m_epoch != epoch){
                return;
            }
            throw_if_gone();
            if (m_replace || on_their_way() < QUEUE_SIZE){
                break;
            }
            m_cv.wait_for(lg, CANCEL_CHECK);
        }

        const Milliseconds part = std::min(duration, LONGEST);
        duration -= part;
        const bool now = m_replace;
        m_replace = false;
        if (now){
            m_dropped = m_sent;
        }
        m_sent++;
        //  (Not in the log: people enter passwords with this.)
        if (!m_talk->send(SwitchPi::state_line(now, m_sent, part, state))){
            throw InvalidConnectionStateException(
                tr_ui("The Raspberry Pi is gone. Is it on, and on the same network?").toStdString()
            );
        }
    }
}

void SwitchPi_Connection::wait_for_all(Cancellable* cancellable){
    std::unique_lock<Mutex> lg(m_lock);
    while (true){
        if (cancellable != nullptr){
            cancellable->throw_if_cancelled();
        }
        throw_if_gone();
        if (on_their_way() == 0){
            return;
        }
        m_cv.wait_for(lg, CANCEL_CHECK);
    }
}

void SwitchPi_Connection::cancel_all(){
    {
        std::lock_guard<Mutex> lg(m_lock);
        m_epoch++;
        m_replace = false;
        m_lost_some = false;
        m_dropped = m_sent;
        if (m_talk){
            m_talk->send("CANCEL");
        }
    }
    m_cv.notify_all();
}
void SwitchPi_Connection::replace_on_next(){
    {
        std::lock_guard<Mutex> lg(m_lock);
        m_epoch++;
        m_replace = true;
    }
    m_cv.notify_all();
}
bool SwitchPi_Connection::wait_until_released(WallDuration timeout){
    std::unique_lock<Mutex> lg(m_lock);
    const std::shared_ptr<SwitchPi::Talk> talk = m_talk;
    const uint64_t last = m_sent;
    return talk && m_cv.wait_for(lg, timeout, [&]{
        return m_talk != talk || m_done >= last;
    }) && m_talk == talk;
}


void SwitchPi_Connection::thread_loop(){
    while (!cancelled()){
        std::shared_ptr<SwitchPi::Talk> talk = std::make_shared<SwitchPi::Talk>(
            GlobalThreadPools::unlimited_realtime()
        );
        const SwitchPi::Outcome outcome = talk->login(this, *m_address, m_token);
        if (!outcome.ok()){
            show_problem(outcome);
            if (!is_ready()){
                declare_failed();
            }
            talk.reset();
            const bool unlikely =
                outcome.problem == SwitchPi::Problem::WRONG_TOKEN ||
                outcome.problem == SwitchPi::Problem::VERSION;
            wait_for(unlikely ? m_times.retry_unlikely : m_times.retry);
            continue;
        }

        m_problem = SwitchPi::Problem::NONE;
        m_logger.log(
            LOG_NAME + std::string("logged in at ") + m_address->to_string() + ", version " + talk->version() + ".",
            COLOR_BLUE
        );
        {
            std::lock_guard<Mutex> lg(m_lock);
            m_talk = talk;
            m_console = SwitchPi::Console::STARTING;
            m_away_since = steady_clock::now();
            m_sent = 0;
            m_done = 0;
            m_dropped = 0;
        }

        try{
            listen(*talk);
        }catch (OperationCancelledException&){}

        {
            std::lock_guard<Mutex> lg(m_lock);
            m_talk.reset();
            //  Gone twice before the program heard of the first time: that one
            //  still counts.
            m_lost_some = m_lost_some || on_their_way() > 0;
        }
        m_cv.notify_all();
        if (cancelled()){
            //  The Pi lets go of everything. (Without this too, but later.)
            talk->say_goodbye(m_times.goodbye);
            return;
        }
        show_problem({SwitchPi::Problem::LOST, talk->why_closed()});
    }
}

void SwitchPi_Connection::listen(SwitchPi::Talk& talk){
    steady_clock::time_point heard = steady_clock::now();
    steady_clock::time_point asked = heard;
    uint64_t pings = 0;
    while (true){
        const std::optional<std::string> line = talk.next_line(this, LOOK);
        const steady_clock::time_point now = steady_clock::now();
        if (line){
            heard = now;
            if (const std::optional<uint64_t> done = SwitchPi::read_done(*line)){
                {
                    std::lock_guard<Mutex> lg(m_lock);
                    if (*done <= m_sent){
                        m_done = std::max(m_done, *done);
                    }
                }
                m_cv.notify_all();
            }else if (const std::optional<SwitchPi::Console> console = SwitchPi::read_console(*line)){
                if (*console == SwitchPi::Console::FAILED){
                    m_logger.log(LOG_NAME + *line, COLOR_RED);
                }
                show_console(*console);
            }else if (line->starts_with("ERR ")){
                m_logger.log(LOG_NAME + *line, COLOR_RED);
            }
        }else if (!talk.is_open()){
            return;
        }
        if (now - heard > m_times.silence){
            m_logger.log(LOG_NAME + std::string("it says nothing any more."), COLOR_RED);
            return;
        }
        if (now - asked > PING){
            asked = now;
            pings++;
            talk.send("PING " + std::to_string(pings));
        }
    }
}

void SwitchPi_Connection::show_console(SwitchPi::Console console){
    const bool there = console == SwitchPi::Console::CONNECTED;
    {
        std::lock_guard<Mutex> lg(m_lock);
        if (!there && m_console == SwitchPi::Console::CONNECTED){
            m_away_since = steady_clock::now();
        }
        m_console = console;
    }
    m_cv.notify_all();

    const SwitchPi::ProblemText text = SwitchPi::console_text(console);
    const Color color = there
        ? COLOR_BLUE
        : console == SwitchPi::Console::FAILED ? COLOR_RED : COLOR_DARKGREEN;
    m_logger.log(
        LOG_NAME + std::string(there ? "the Switch is connected." : "the Switch is not connected now."), color
    );
    set_status_line0(text.what.toStdString(), color);
    set_status_line1(
        there
            ? tr_ui("Raspberry Pi at %1 (experimental)").arg(QString::fromStdString(m_address->to_string())).toStdString()
            : text.advice.toStdString(),
        color
    );
    if (there && !is_ready()){
        declare_ready();
    }
}

void SwitchPi_Connection::show_problem(const SwitchPi::Outcome& outcome){
    //  It tries again every few seconds: once is enough.
    if (m_problem == outcome.problem){
        return;
    }
    m_problem = outcome.problem;

    const SwitchPi::ProblemText text = SwitchPi::problem_text(outcome, m_address.value_or(SwitchPi::Address()));
    m_logger.log(LOG_NAME + text.what.toStdString() + " (" + outcome.text + ")", COLOR_RED);
    set_status_line0(text.what.toStdString(), COLOR_RED);
    set_status_line1(text.advice.toStdString(), COLOR_RED);
}



ProController_SwitchPi::ProController_SwitchPi(Logger& logger, SwitchPi_Connection& connection)
    : ProController(logger)
    , ControllerWithScheduler(logger, logging_throttler())
    , m_connection(connection)
{}
ProController_SwitchPi::~ProController_SwitchPi(){
    try{
        m_connection.cancel_all();
    }catch (...){}
}

void ProController_SwitchPi::cancel_all_commands(){
    std::lock_guard<Mutex> lg(m_state_lock);
    m_scheduler.clear_on_next();
    m_connection.cancel_all();
    m_logger.log("cancel_all_commands()", COLOR_DARKGREEN);
}
void ProController_SwitchPi::replace_on_next_command(){
    std::lock_guard<Mutex> lg(m_state_lock);
    m_scheduler.clear_on_next();
    m_connection.replace_on_next();
    m_logger.log("replace_on_next_command()", COLOR_DARKGREEN);
}
bool ProController_SwitchPi::cancel_all_and_wait(Milliseconds timeout){
    cancel_all_commands();
    return m_connection.wait_until_released(timeout);
}
void ProController_SwitchPi::wait_for_all(Cancellable* cancellable){
    SuperscalarScheduler::Schedule schedule;
    std::lock_guard<Mutex> lg0(m_issue_lock);
    {
        std::lock_guard<Mutex> lg1(m_state_lock);
        m_scheduler.issue_wait_for_all(schedule);
    }
    execute_schedule(cancellable, schedule);
    m_connection.wait_for_all(cancellable);
}

void ProController_SwitchPi::execute_state(
    Cancellable* cancellable,
    const SuperscalarScheduler::ScheduleEntry& entry
){
    SwitchControllerState controller_state;
    for (auto& item : entry.state){
        static_cast<const SwitchCommand&>(*item).apply(controller_state);
    }
    m_connection.push(
        cancellable,
        SwitchPi::pad_state(controller_state),
        std::chrono::duration_cast<Milliseconds>(entry.duration)
    );
}



}
}
