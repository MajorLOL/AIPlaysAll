/*  Controller Interface
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <algorithm>
#include <set>
//#include "Common/Cpp/Exceptions.h"
#include "CommonFramework/StaticGlobals.h"
//#include "ControllerTypeStrings.h"
#include "Common/Cpp/ColoredText.h"
#include "Controllers/PABotBase2/SerialPABotBase2_Descriptor.h"
#ifdef QT_CORE_LIB
#include "AIPlaysAll/AIPlaysAll_Firmware.h"
#include "AIPlaysAll/AIPlaysAll_Instances.h"
#include "AIPlaysAll/AIPlaysAll_SwitchPiSetup.h"
#include "AIPlaysAll/AIPlaysAll_VirtualPadSetup.h"
#endif
#include "ControllerSession.h"

//#include <iostream>
//using std::cout;
//using std::endl;

namespace PokemonAutomation{


void ControllerSession::add_listener(Listener& listener){
//    WriteSpinLock lg(m_state_lock);
    m_listeners.add(listener);
//    if (m_connection && m_connection->is_ready()){
//        signal_controller_changed(m_option.m_controller_type, m_available_controllers);
//    }
}
void ControllerSession::remove_listener(Listener& listener){
//    WriteSpinLock lg(m_state_lock);
    m_listeners.remove(listener);
}



ControllerSession::~ControllerSession(){
    std::unique_ptr<AbstractController> controller;
    std::unique_ptr<ControllerConnection> connection;
    {
        WriteSpinLock lg(m_state_lock);
        controller = std::move(m_controller);
        connection = std::move(m_connection);
    }
    controller.reset();
    connection.reset();
}
//  AIPlaysAll: a program whose controller was never chosen (none, and no port
//  in its saved settings, as on a new computer) takes the board that the
//  setup page shows, or the virtual controller or the Raspberry Pi that was
//  picked there instead.
//  Before, every new program started with no controller.
//  (Only in the program with Qt: CoreLib, the core without Qt, has no setup page.)
static std::shared_ptr<ControllerDescriptor> device_or_setup_board(Logger& logger, const ControllerOption& option){
    std::shared_ptr<ControllerDescriptor> descriptor = option.descriptor();
#ifndef QT_CORE_LIB
    (void)logger;
    return descriptor;
#else
    if (descriptor == nullptr || descriptor->interface_type != ControllerInterface::SerialPABotBase2){
        return descriptor;
    }
    if (!option.m_first_console){
        //  Two consoles cannot share that board: this one has none until one is chosen.
        return descriptor;
    }
    if (!static_cast<const SerialPABotBase::SerialPABotBase2_Descriptor&>(*descriptor).name().empty()){
        return descriptor;
    }
    if (AIPlaysAll::keep_off_devices()){
        //  The setup page's board is connected to a console of the user.
        AIPlaysAll::log_kept_off("the controller of the setup page");
        return descriptor;
    }
    std::shared_ptr<ControllerDescriptor> cached = option.get_descriptor_from_cache(ControllerInterface::SerialPABotBase2);
    if (cached && !static_cast<const SerialPABotBase::SerialPABotBase2_Descriptor&>(*cached).name().empty()){
        //  A port was chosen before and "none" after it: keep that.
        return descriptor;
    }
    if (std::shared_ptr<ControllerDescriptor> pad = AIPlaysAll::setup_virtual_pad()){
        logger.log("Controller: none was chosen for this program, so it takes the virtual one of the setup page: " + pad->display_name(), COLOR_BLUE);
        return pad;
    }
    if (std::shared_ptr<ControllerDescriptor> pi = AIPlaysAll::setup_switch_pi()){
        logger.log("Controller: none was chosen for this program, so it takes the Raspberry Pi of the setup page: " + pi->display_name(), COLOR_BLUE);
        return pi;
    }
    const std::string port = AIPlaysAll::setup_board_port().toStdString();
    if (port.empty()){
        return descriptor;
    }
    logger.log("Controller: none was chosen for this program, so it takes the board of the setup page: " + port, COLOR_BLUE);
    return std::make_shared<SerialPABotBase::SerialPABotBase2_Descriptor>(port);
#endif
}


ControllerSession::ControllerSession(
    Logger& logger,
    ControllerOption& option,
    std::optional<size_t> index
)
    : m_logger(logger)
    , m_option(option)
    , m_index(index)
    , m_options_locked(false)
    , m_descriptor(device_or_setup_board(logger, option))
    , m_connection(m_descriptor->open_connection(logger))
{
    if (m_descriptor != option.descriptor()){
        m_option.set_descriptor(m_descriptor);
    }
    if (!m_connection){
        return;
    }

    //  Add listener first so we don't miss the ready signal.
    m_connection->add_status_listener(*this);
    try{
        //  If we already missed it, run it ourselves.
        if (m_connection->is_ready()){
//            cout << "ControllerSession::ControllerSession() - early ready" << endl;
            m_change_controller_on_ready = m_connection->current_controller();
            ControllerSession::post_connection_ready(*m_connection);
        }
    }catch (...){
        m_connection->remove_status_listener(*this);
        throw;
    }
}


std::vector<ControllerType> ControllerSession::filter_controllers_for_display(
    const std::vector<ControllerType>& controllers
){
    //  The controllers shipped in the production builds, in enum
    //  order: always shown. Anything else - the S2 targets and future
    //  additions - is shown only in developer mode, until it is added
    //  here.
    static const std::set<ControllerType> k_released_controllers{
        ControllerType::None,
        ControllerType::HID_Keyboard,
        ControllerType::NintendoSwitch_WiredController,
        ControllerType::NintendoSwitch_WiredProController,
        ControllerType::NintendoSwitch_WiredLeftJoycon,
        ControllerType::NintendoSwitch_WiredRightJoycon,
        ControllerType::NintendoSwitch_WirelessProController,
        ControllerType::NintendoSwitch_WirelessLeftJoycon,
        ControllerType::NintendoSwitch_WirelessRightJoycon,
        //  AIPlaysAll: the Switch 2 controllers stay in the list for everyone.
        //  The setup and the console guide recommend them for a Switch 2,
        //  marked experimental there.
        ControllerType::NintendoSwitch2_WiredController,
        ControllerType::NintendoSwitch2_WiredProController,
        ControllerType::NintendoSwitch2_WiredLeftJoycon,
        ControllerType::NintendoSwitch2_WiredRightJoycon,
        ControllerType::NintendoSwitch2_WirelessProController,
        ControllerType::NintendoSwitch2_WirelessLeftJoycon,
        ControllerType::NintendoSwitch2_WirelessRightJoycon,
    };

    std::vector<ControllerType> ret;
    for (ControllerType controller_type : controllers){
        //  Released controllers are shown unconditionally; new
        //  controller types only in developer mode.
        if (k_released_controllers.find(controller_type) == k_released_controllers.end()
            && !STATIC_GLOBALS.DEVELOPER_MODE
        ){
            continue;
        }
        ret.push_back(controller_type);
    }
    return ret;
}

std::vector<ControllerType> ControllerSession::available_controllers() const{
    ReadSpinLock lg(m_state_lock);
    if (!m_connection || !m_connection->is_ready()){
        return {};
    }
    return filter_controllers_for_display(m_connection->controller_list());
}

void ControllerSession::save(ControllerOption& option) const{
    ReadSpinLock lg(m_state_lock);
    option = m_option;
}
void ControllerSession::load(const ControllerOption& option){
    set_device(device_or_setup_board(m_logger, option));
}


bool ControllerSession::input_enabled() const{
    ReadSpinLock lg(m_state_lock);
    return m_option.m_enable_input;
}
void ControllerSession::set_input_enabled(bool enabled){
    WriteSpinLock lg(m_state_lock);
    m_option.m_enable_input = enabled;
}


bool ControllerSession::ready() const{
    ReadSpinLock lg(m_state_lock);
    if (!m_controller){
        return false;
    }
    return m_controller->is_ready();
}
ControllerConnection::Status ControllerSession::connection_status() const{
    ReadSpinLock lg(m_state_lock);
    if (!m_connection){
        return ControllerConnection::Status::NOT_CONNECTED;
    }
    return m_connection->status();
}
ControllerConnection::ButtonProgress ControllerSession::button_progress() const{
    ReadSpinLock lg(m_state_lock);
    if (!m_connection){
        return ControllerConnection::ButtonProgress();
    }
    return m_connection->button_progress();
}

//  AIPlaysAll: see the header.
bool ControllerSession::still_connecting() const{
    ReadSpinLock lg(m_state_lock);
    if (!m_connection){
        return false;
    }
    switch (m_connection->status()){
    case ControllerConnection::Status::NOT_CONNECTED:
        return true;
    case ControllerConnection::Status::READY:
        //  The controller is made just after the connection is ready.
        return !m_controller && m_connection->current_controller() != ControllerType::None;
    default:
        return false;
    }
}
void ControllerSession::wait_until_connected(CancellableScope& scope, WallDuration timeout){
    const WallClock start = current_time();
    while (still_connecting() && current_time() - start < timeout){
        scope.wait_for(std::chrono::milliseconds(50));
    }
}
void ControllerSession::wait_for_connection(CancellableScope& scope, WallDuration timeout){
    if (!still_connecting()){
        return;
    }
    m_logger.log("Controller: the board is still connecting. The program waits for it...", COLOR_ORANGE);
    const WallClock start = current_time();
    wait_until_connected(scope, timeout);
    const auto waited = std::chrono::duration_cast<std::chrono::milliseconds>(current_time() - start).count();
    const bool ok = controller_type() != ControllerType::None;
    m_logger.log(
        "Controller: waited " + std::to_string(waited) + " ms for the board: " +
        (ok ? "it is connected." : "no controller."),
        ok ? COLOR_BLUE : COLOR_RED
    );
}
//  The status lines have some markup ("<br>", a link): the message box shows
//  plain text.
static std::string without_markup(const std::string& text){
    std::string out;
    for (size_t c = 0; c < text.size(); c++){
        const size_t end = text[c] == '<' ? text.find('>', c) : std::string::npos;
        if (end == std::string::npos){
            out += text[c];
            continue;
        }
        if (text.compare(c, 3, "<br") == 0){
            out += '\n';
        }
        c = end;
    }
    return out;
}
std::string ControllerSession::why_no_controller() const{
    std::shared_ptr<ControllerDescriptor> descriptor;
    ControllerConnection::Status status = ControllerConnection::Status::NOT_CONNECTED;
    std::string status_text;
    bool opened = false;
    bool port_refused = false;
    {
        ReadSpinLock lg(m_state_lock);
        descriptor = m_descriptor;
        if (m_connection){
            opened = true;
            status = m_connection->status();
            status_text = m_connection->raw_status_text();
            port_refused = m_connection->port_refused();
        }
    }
    if (!opened){
        return
            "No board is chosen:\n\n"
            "Plug the board into this computer, choose it in the setup or under \"Everything on one page\", "
            "and press Start again.";
    }
    if (status == ControllerConnection::Status::READY){
        return "";
    }
    if (descriptor->interface_type == ControllerInterface::VirtualPad){
        return
            "There is no virtual controller (" + descriptor->display_name() + "):\n\n" +
            without_markup(status_text) + "\n\n"
            "Open \"Everything on one page\", and press Start again when the line of the controller says that it is connected.";
    }
    if (descriptor->interface_type == ControllerInterface::RaspberryPi){
        return
            "The Raspberry Pi cannot play yet (" + descriptor->display_name() + "):\n\n" +
            without_markup(status_text) + "\n\n"
            "Open \"Everything on one page\", and press Start again when the line of the controller says that it is connected to the Switch.";
    }
    if (port_refused){
        //  The board was not asked anything: its reset button and its firmware
        //  have nothing to do with it.
        return
            "The port of the board does not open (" + descriptor->display_name() + "):\n\n" +
            without_markup(status_text) + "\n\n"
            "Press Start again when that is solved. On a page with the button \"Reset Ctrl.\", press that one first.\n\n"
            "If nothing else uses the board and it keeps happening, unplug all USB cables of the board "
            "(also the one to the console), plug them in again and wait a few seconds.";
    }
    return
        "The board does not answer (" + descriptor->display_name() + "):\n\n" +
        without_markup(status_text) + "\n\n"
        "Press the reset button of the board (RST or EN), or unplug all of its USB cables "
        "(also the one to the console) and plug them in again. Wait a few seconds and press Start again.\n\n"
        "If it keeps happening, put the firmware on the board again (in the setup).";
}

std::shared_ptr<ControllerDescriptor> ControllerSession::descriptor() const{
    ReadSpinLock lg(m_state_lock);
    return m_descriptor;
}
ControllerClass ControllerSession::controller_class() const noexcept{
    ReadSpinLock lg(m_state_lock);
    if (!m_controller){
        return ControllerClass::None;
    }
    return m_controller->controller_class();
}
ControllerType ControllerSession::controller_type() const noexcept{
    ReadSpinLock lg(m_state_lock);
    if (!m_connection){
        return ControllerType::None;
    }
    return m_connection->current_controller();
}
std::string ControllerSession::status_text() const{
    ReadSpinLock lg(m_state_lock);
    if (!m_connection){
        return html_color_text("No controller selected.", COLOR_RED);
    }
    return m_connection->status_text();
}
AbstractController* ControllerSession::controller() const{
    return m_controller.get();
}




std::string ControllerSession::user_input_blocked() const{
    ReadSpinLock lg(m_state_lock);
    if (!m_connection){
        return html_color_text("No controller selected.", COLOR_RED);
    }
    if (!m_connection->is_ready()){
        return html_color_text("Connection is not ready.", COLOR_RED);
    }
    if (!m_controller->is_ready()){
        return html_color_text("Controller is not ready.", COLOR_RED);
    }
    return m_user_input_disallow_reason;
}
void ControllerSession::set_user_input_blocked(std::string disallow_reason){
    WriteSpinLock lg(m_state_lock);
//    cout << "set_user_input_blocked() = " << disallow_reason << endl;
    m_user_input_disallow_reason = std::move(disallow_reason);
}

bool ControllerSession::options_locked() const{
    ReadSpinLock lg(m_state_lock);
    return m_options_locked;
}
void ControllerSession::set_options_locked(bool locked){
    bool original_value;
    {
        WriteSpinLock lg(m_state_lock);
        original_value = m_options_locked;
        m_options_locked = locked;
    }
    if (original_value != locked){
        signal_options_locked(locked);
    }
}


void ControllerSession::make_controller(
    std::optional<ControllerType> change_controller,
    bool clear_settings
){
//    cout << "ControllerSession::make_controller()" << endl;

    //  Must be called under "m_reset_lock".

    ControllerConnection* connection;
    {
        WriteSpinLock lg(m_state_lock);
//        cout << "clear_settings = " << clear_settings << endl;
        m_change_controller_on_ready = change_controller;
        m_connection = m_descriptor->open_connection(m_logger);
        connection = m_connection.get();
    }

    //  AIPlaysAll: add the listener without (m_state_lock). A connection that is
    //  ready at once (mGBA Link) calls post_connection_ready() from here, and
    //  that takes the same lock: the whole window hung (24 December 2026).
    //  "m_reset_lock" keeps the connection alive.
    if (connection != nullptr){
        connection->add_status_listener(*this);

        //  If we already missed it, run it ourselves.
        if (connection->is_ready()){
            ControllerSession::post_connection_ready(*connection);
        }
    }

    signal_descriptor_changed(m_descriptor);
}




bool ControllerSession::set_interface(ControllerInterface controller_interface){
    std::shared_ptr<const ControllerDescriptor> device;
    {
        std::lock_guard<Mutex> lg0(m_reset_lock);

        //  Destroy the current connection+controller.
        std::unique_ptr<AbstractController> controller;
        std::unique_ptr<ControllerConnection> connection;
        {
            WriteSpinLock lg1(m_state_lock);
            if (m_options_locked){
                return false;
            }
            if (controller_interface == m_descriptor->interface_type){
                return true;
            }

            //  Move these out to indicate that we should no longer access them.
            controller = std::move(m_controller);
            connection = std::move(m_connection);

            m_option.set_interface(controller_interface);
            m_descriptor = m_option.descriptor();
        }

        //  With the lock released, it is now safe to destroy them.
        //  We cannot destroy these under (m_state_lock) due to their asynchronous
        //  callbacks into this class which will also acquire the same lock.
        controller.reset();
        connection.reset();

        make_controller({}, false);
        device = m_descriptor;
    }
//    cout << "ControllerSession::set_interface() - signal"<< endl;
    signal_descriptor_changed(device);
    signal_status_text_changed(status_text());
    return true;
}
bool ControllerSession::set_device(const std::shared_ptr<ControllerDescriptor>& device){
//    cout << "ControllerSession::set_device() = " << device->display_name() << endl;
    {
        std::lock_guard<Mutex> lg0(m_reset_lock);

        //  Destroy the current connection+controller.
        std::unique_ptr<AbstractController> controller;
        std::unique_ptr<ControllerConnection> connection;
        {
            WriteSpinLock lg1(m_state_lock);
            if (m_options_locked){
                return false;
            }
            if (*m_descriptor == *device){
                return true;
            }

            //  Move these out to indicate that we should no longer access them.
            controller = std::move(m_controller);
            connection = std::move(m_connection);

//            cout << "setting..." << endl;
            m_option.set_descriptor(device);
            m_descriptor = device;
        }

        //  With the lock released, it is now safe to destroy them.
        //  We cannot destroy these under (m_state_lock) due to their asynchronous
        //  callbacks into this class which will also acquire the same lock.
        controller.reset();
        connection.reset();

        make_controller({}, false);
    }
//    cout << "ControllerSession::set_device() - signal"<< endl;
    signal_descriptor_changed(device);
    signal_status_text_changed(status_text());
    return true;
}
bool ControllerSession::set_controller(ControllerType controller_type){
    return change_controller(controller_type, false);
}
void ControllerSession::set_controller_of_program(ControllerType controller_type){
    change_controller(controller_type, true);
}
//  AIPlaysAll: see the header.
ControllerType ControllerSession::let_go_of_console(){
    //  "m_reset_lock" keeps the connection alive. Not (m_state_lock): this waits
    //  for the board.
    std::lock_guard<Mutex> lg0(m_reset_lock);
    ControllerConnection* connection;
    {
        ReadSpinLock lg1(m_state_lock);
        connection = m_connection.get();
    }
    if (connection == nullptr || !connection->is_ready()){
        return ControllerType::None;
    }
    const ControllerType type = connection->current_controller();
    return connection->let_go() ? type : ControllerType::None;
}
bool ControllerSession::change_controller(ControllerType controller_type, bool even_if_locked){
//    cout << "ControllerSession::set_controller()" << endl;
    std::shared_ptr<const ControllerDescriptor> device;
    {
        std::lock_guard<Mutex> lg0(m_reset_lock);

        //  Destroy the current connection+controller.
        std::unique_ptr<AbstractController> controller;
        std::unique_ptr<ControllerConnection> connection;
        {
            WriteSpinLock lg1(m_state_lock);
            if (m_options_locked && !even_if_locked){
                return false;
            }
            if (m_connection){
//                cout << (int)m_connection->current_controller() << endl;
                //  AIPlaysAll: a board that was given "None" and starts anew when
                //  its port opens is a Pro Controller again, without a controller
                //  here: choosing that one did nothing.
                if (m_connection->current_controller() == controller_type &&
                    (m_controller || controller_type == ControllerType::None)
                ){
                    return true;
                }
                m_connection->try_set_controller_type(controller_type, false);
            }

            //  Move these out to indicate that we should no longer access them.
            controller = std::move(m_controller);
            connection = std::move(m_connection);
        }

        //  With the lock released, it is now safe to destroy them.
        //  We cannot destroy these under (m_state_lock) due to their asynchronous
        //  callbacks into this class which will also acquire the same lock.
        controller.reset();
        connection.reset();

        make_controller(controller_type, false);
        device = m_descriptor;
    }
    signal_descriptor_changed(device);
    signal_status_text_changed(status_text());
    return true;
}



std::string ControllerSession::reset(bool clear_settings){
//    cout << "ControllerSession::reset()" << endl;

    {
        std::lock_guard<Mutex> lg0(m_reset_lock);

//        std::optional<ControllerType> change_controller;

        //  Destroy the current connection+controller.
        std::unique_ptr<AbstractController> controller;
        std::unique_ptr<ControllerConnection> connection;
        {
            WriteSpinLock lg1(m_state_lock);
            if (m_options_locked){
                return "Options are locked.";
            }
//            if (!m_connection){
//                cout << "ControllerSession::reset() - early return" << endl;
//                return "No connection set.";
//            }

//            cout << "Checking readiness... " << (int)m_desired_controller << endl;
            if (m_connection && m_connection->is_ready()){
                m_connection->try_set_controller_type(m_connection->current_controller(), clear_settings);
            }

            //  Move these out to indicate that we should no longer access them.
            controller = std::move(m_controller);
            connection = std::move(m_connection);
        }

        //  With the lock released, it is now safe to destroy them.
        //  We cannot destroy these under (m_state_lock) due to their asynchronous
        //  callbacks into this class which will also acquire the same lock.
        controller.reset();
        connection.reset();

        make_controller({}, clear_settings);
    }
    signal_status_text_changed(status_text());
    return "";
}


//void ControllerSession::pre_connection_not_ready(ControllerConnection& connection){
//    m_listeners.run_method(&Listener::pre_connection_not_ready, connection);
//}
void ControllerSession::post_connection_ready(ControllerConnection& connection){
//    cout << "ControllerSession::post_connection_ready()" << endl;

//    ControllerType current_controller = mode_status.current_controller;

//    cout << "sleeping" << endl;
//    Sleep(10000);

    std::vector<ControllerType> supported_controllers;
    ControllerType current_controller = ControllerType::None;

    ControllerType controller_type;
    bool change_requested = false;
    std::vector<ControllerType> raw_controller_list;

    std::unique_ptr<AbstractController> controller;

    bool ready;
    {
        ReadSpinLock lg(m_state_lock);

        //  Connection has already been closed.
        if (m_connection == nullptr){
            return;
        }

        //  Controller already constructed.
        if (m_controller){
            return;
        }

        if (m_change_controller_on_ready.has_value()){
            controller_type = m_change_controller_on_ready.value();
        }else{
            controller_type = m_connection->current_controller();
        }

        change_requested = m_change_controller_on_ready.has_value();
        raw_controller_list = m_connection->controller_list();
        supported_controllers = filter_controllers_for_display(raw_controller_list);
        current_controller = m_connection->current_controller();
    }

#ifdef QT_CORE_LIB
    //  AIPlaysAll: the board that works in this installation is its board, but
    //  not the one of a second console: the next program would press its
    //  buttons while it looks at the first.
    if (m_option.m_first_console){
        const std::shared_ptr<ControllerDescriptor> board = descriptor();
        if (board != nullptr && board->interface_type == ControllerInterface::SerialPABotBase2){
            AIPlaysAll::remember_board_port(static_cast<const SerialPABotBase::SerialPABotBase2_Descriptor&>(*board).name());
        }
    }
#endif

    //  Reopening the serial port can reset the device (for example the ESP32
    //  DTR/RTS auto-reset on macOS), which loses the mode set in set_controller().
    //  Send it again. This must be done without holding (m_state_lock).
    if (change_requested &&
        controller_type != ControllerType::None &&
        connection.current_controller() != controller_type &&
        std::find(raw_controller_list.begin(), raw_controller_list.end(), controller_type) != raw_controller_list.end()
    ){
        connection.try_set_controller_type(controller_type, false);
    }

    signal_controller_changed(current_controller, supported_controllers);

    //  Construct the controller.
    if (controller_type != ControllerType::None){
        controller = m_descriptor->make_controller(
            m_logger,
            connection,
            controller_type
        );
    }

    {
        WriteSpinLock lg(m_state_lock);

        //  Connection has been wiped. ABA is safe here.
        if (m_connection.get() != &connection){
            return;
        }

        m_controller = std::move(controller);
        m_change_controller_on_ready.reset();

        supported_controllers = filter_controllers_for_display(m_connection->controller_list());
        current_controller = m_connection->current_controller();

        //  Commit all changes.
//        cout << "current_controller = " << CONTROLLER_TYPE_STRINGS.get_string(current_controller) << endl;
        ready = m_controller && m_controller->is_ready();
    }
    signal_controller_changed(current_controller, supported_controllers);
    signal_ready_changed(ready);
    signal_status_text_changed(status_text());
}
void ControllerSession::status_text_changed(
    ControllerConnection& connection,
    const std::string& text
){
//    cout << "ControllerSession::status_text_changed() = " << text << endl;
    std::string controller_error;
    {
        WriteSpinLock lg(m_message_lock);
        controller_error = m_controller_error;
    }
//    cout << "ControllerSession::status_text_changed(): controller_error = " << controller_error << endl;
    if (controller_error.empty()){
        m_listeners.run_method(&Listener::post_status_text_changed, text);
    }else{
        m_listeners.run_method(&Listener::post_status_text_changed, controller_error);
    }
}
void ControllerSession::on_error(
    ControllerConnection& connection,
    const std::string& text
){
    WriteSpinLock lg(m_message_lock);
    m_controller_error = text;
}




void ControllerSession::signal_ready_changed(bool ready){
    m_listeners.run_method(&Listener::ready_changed, ready);
}
void ControllerSession::signal_descriptor_changed(
    const std::shared_ptr<const ControllerDescriptor>& descriptor
){
    m_listeners.run_method(&Listener::descriptor_changed, descriptor);
}
void ControllerSession::signal_controller_changed(
    ControllerType controller_type,
    const std::vector<ControllerType>& available_controllers
){
    m_listeners.run_method(&Listener::controller_changed, controller_type, available_controllers);
}
void ControllerSession::signal_status_text_changed(const std::string& text){
//    cout << text << endl;
    m_listeners.run_method(&Listener::post_status_text_changed, text);
}
void ControllerSession::signal_options_locked(bool locked){
    m_listeners.run_method(&Listener::options_locked, locked);
}


}
