/*  AIPlaysAll Virtual Pad
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include "Common/Cpp/Color.h"
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Json/JsonValue.h"
#include "CommonFramework/Tools/GlobalThreadPools.h"
#include "AIPlaysAll_Language.h"
#include "AIPlaysAll_VirtualPad.h"

namespace PokemonAutomation{

template class InterfaceType_t<AIPlaysAll::VirtualPad_Descriptor>;

namespace AIPlaysAll{

using namespace NintendoSwitch;

namespace{

//  VIIPER may be starting with the computer.
constexpr std::chrono::milliseconds RETRY(2000);
//  Longer than VIIPER keeps a controller that nobody uses (five seconds): the
//  one of the last try is gone by then.
constexpr std::chrono::milliseconds RETRY_REFUSED(10000);

//  How often it looks if the controller is still there.
constexpr std::chrono::milliseconds LOOK(100);

}


VirtualPad_Descriptor::VirtualPad_Descriptor(Viiper::Pad pad)
    : UiState<const VirtualPad_Descriptor, ControllerDescriptor>(INTERFACE_NAME)
    , m_pad(pad)
{}
bool VirtualPad_Descriptor::operator==(const ControllerDescriptor& x) const{
    if (typeid(*this) != typeid(x)){
        return false;
    }
    return m_pad == static_cast<const VirtualPad_Descriptor&>(x).m_pad;
}
std::string VirtualPad_Descriptor::display_name() const{
    return Viiper::pad_info(m_pad).name;
}
JsonValue VirtualPad_Descriptor::to_json() const{
    return Viiper::pad_info(m_pad).slug;
}
void VirtualPad_Descriptor::load_json(const JsonValue& json){
    m_pad = Viiper::pad_with_slug(json.to_string_default());
}
std::unique_ptr<ControllerConnection> VirtualPad_Descriptor::open_connection(Logger& logger) const{
    return std::make_unique<VirtualPad_Connection>(logger, m_pad);
}
std::unique_ptr<AbstractController> VirtualPad_Descriptor::make_controller(
    Logger& logger,
    ControllerConnection& connection,
    ControllerType
) const{
    return std::make_unique<ProController_VirtualPad>(logger, static_cast<VirtualPad_Connection&>(connection));
}



VirtualPad_Connection::VirtualPad_Connection(Logger& logger, Viiper::Pad pad, uint16_t port)
    : m_logger(logger)
    , m_pad(pad)
    , m_port(port)
{
    m_controller_list.emplace_back(ControllerType::NintendoSwitch_WiredController);
    m_current_controller = ControllerType::NintendoSwitch_WiredController;
    set_status_line0(tr_ui("Looking for VIIPER...").toStdString(), COLOR_DARKGREEN);
    m_thread = GlobalThreadPools::unlimited_realtime().dispatch_now_blocking([this]{ thread_loop(); });
}
VirtualPad_Connection::~VirtualPad_Connection(){
    cancel(nullptr);
    m_thread.wait_and_ignore_exceptions();
}

bool VirtualPad_Connection::is_open() const{
    std::lock_guard<Mutex> lg(m_lock);
    return m_open && m_open->is_open();
}
void VirtualPad_Connection::send(const std::vector<uint8_t>& packet) noexcept{
    try{
        std::lock_guard<Mutex> lg(m_lock);
        m_held = packet;
        if (m_open){
            m_open->send(packet);
        }
    }catch (...){}
}

void VirtualPad_Connection::thread_loop(){
    while (!cancelled()){
        std::unique_ptr<Viiper::VirtualPad> pad = std::make_unique<Viiper::VirtualPad>(
            GlobalThreadPools::unlimited_realtime(), m_pad, m_port
        );
        Viiper::Outcome outcome = pad->open(this);
        if (!outcome.ok()){
            show_problem(outcome);
            if (!is_ready()){
                declare_failed();
            }
            pad.reset();
            wait_for(outcome.problem == Viiper::Problem::NOT_RUNNING ? RETRY : RETRY_REFUSED);
            continue;
        }

        m_problem = Viiper::Problem::NONE;
        const std::string version = pad->version();
        {
            std::lock_guard<Mutex> lg(m_lock);
            m_open = std::move(pad);
            if (!m_held.empty()){
                m_open->send(m_held);
            }
        }
        m_logger.log(
            std::string("Virtual controller: ") + Viiper::pad_info(m_pad).name + ", VIIPER " + version + ".",
            COLOR_BLUE
        );
        set_status_line0(tr_ui("Virtual controller: connected.").toStdString(), COLOR_BLUE);
        set_status_line1("VIIPER " + version, COLOR_BLUE);
        if (!is_ready()){
            declare_ready();
        }

        while (is_open()){
            wait_for(LOOK);
        }

        std::unique_ptr<Viiper::VirtualPad> gone;
        {
            std::lock_guard<Mutex> lg(m_lock);
            gone = std::move(m_open);
        }
        show_problem({Viiper::Problem::LOST, gone->why_lost()});
    }
}

void VirtualPad_Connection::show_problem(const Viiper::Outcome& outcome){
    //  It tries again every few seconds: once is enough.
    if (m_problem == outcome.problem){
        return;
    }
    m_problem = outcome.problem;

    const ProblemText text = problem_text(outcome, m_port);
    m_logger.log("Virtual controller: " + text.for_log + ". " + outcome.text, COLOR_RED);
    set_status_line0(text.what.toStdString(), COLOR_RED);
    set_status_line1(text.advice.toStdString(), COLOR_RED);
}

ProblemText problem_text(const Viiper::Outcome& outcome, uint16_t port){
    switch (outcome.problem){
    case Viiper::Problem::NONE:
        break;
    case Viiper::Problem::NOT_RUNNING:
        return {
            "VIIPER does not run",
            tr_ui("VIIPER does not run on this computer."),
            tr_ui("Install it once, or start it from the Start menu."),
        };
    case Viiper::Problem::NOT_VIIPER:
        return {
            "another program answers",
            tr_ui("Another program answers where VIIPER should be (port %1).").arg(port),
            QString(),
        };
    case Viiper::Problem::NO_DRIVER:
        return {
            "the driver does not take it",
            tr_ui("This computer does not take the virtual controller yet."),
            tr_ui("Restart the computer once after installing VIIPER."),
        };
    case Viiper::Problem::REFUSED:
        return {
            "VIIPER refused",
            tr_ui("VIIPER did not make the controller:"),
            QString::fromStdString(outcome.text).left(200).remove('<').remove('>'),
        };
    case Viiper::Problem::LOST:
        return {
            "gone",
            tr_ui("The virtual controller is gone. Connecting again..."),
            QString(),
        };
    }
    return {};
}



ProController_VirtualPad::ProController_VirtualPad(Logger& logger, VirtualPad_Connection& connection)
    : ProController(logger)
    , ControllerWithScheduler(logger, logging_throttler())
    , m_connection(connection)
    , m_player(
        GlobalThreadPools::unlimited_realtime(),
        Viiper::make_packet(connection.pad(), {}),
        [this](const std::vector<uint8_t>& packet){ m_connection.send(packet); }
    )
{}
ProController_VirtualPad::~ProController_VirtualPad() = default;

void ProController_VirtualPad::throw_if_gone() const{
    if (!m_connection.is_open()){
        throw InvalidConnectionStateException(
            tr_ui("The virtual controller is gone: VIIPER stopped, or somebody took it away there.").toStdString()
        );
    }
}

void ProController_VirtualPad::cancel_all_commands(){
    std::lock_guard<Mutex> lg(m_state_lock);
    m_scheduler.clear_on_next();
    m_player.cancel();
    m_logger.log("cancel_all_commands()", COLOR_DARKGREEN);
}
void ProController_VirtualPad::replace_on_next_command(){
    std::lock_guard<Mutex> lg(m_state_lock);
    m_scheduler.clear_on_next();
    m_player.replace_on_next();
    m_logger.log("replace_on_next_command()", COLOR_DARKGREEN);
}
bool ProController_VirtualPad::cancel_all_and_wait(Milliseconds timeout){
    cancel_all_commands();
    return m_player.wait_until_released(timeout);
}
void ProController_VirtualPad::wait_for_all(Cancellable* cancellable){
    SuperscalarScheduler::Schedule schedule;
    std::lock_guard<Mutex> lg0(m_issue_lock);
    {
        std::lock_guard<Mutex> lg1(m_state_lock);
        m_scheduler.issue_wait_for_all(schedule);
    }
    execute_schedule(cancellable, schedule);
    m_player.wait_for_all(cancellable);
    throw_if_gone();
}

void ProController_VirtualPad::execute_state(
    Cancellable* cancellable,
    const SuperscalarScheduler::ScheduleEntry& entry
){
    if (cancellable){
        cancellable->throw_if_cancelled();
    }
    throw_if_gone();

    SwitchControllerState controller_state;
    for (auto& item : entry.state){
        static_cast<const SwitchCommand&>(*item).apply(controller_state);
    }
    m_player.push(cancellable, Viiper::make_packet(m_connection.pad(), controller_state), entry.duration);
}



}
}
