/*  PABotBase2 Connection
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

//#include "Common/Cpp/CancellableScope.h"
#include "NintendoSwitch/Controllers/PABotBase2/NintendoSwitch_PABotBase2_OemController.h"
#include "PABotBase2_Connection.h"

//#include <iostream>
//using std::cout;
//using std::endl;

namespace PokemonAutomation{
namespace PABotBase2{



void Connection::run_preconnect_configure(ControllerType controller_type){
    //  If the controller has settings, set them now.
    switch (controller_type){
    case ControllerType::NintendoSwitch_WiredProController:
    case ControllerType::NintendoSwitch_WiredLeftJoycon:
    case ControllerType::NintendoSwitch_WiredRightJoycon:
    case ControllerType::NintendoSwitch_WirelessProController:
    case ControllerType::NintendoSwitch_WirelessLeftJoycon:
    case ControllerType::NintendoSwitch_WirelessRightJoycon:
        NintendoSwitch::PABotBase2_OemController::run_preconnect_configure(
            m_device->logger(), *this, controller_type
        );
        break;
    default:;
    }
}

void Connection::try_set_controller_type(
    ControllerType controller_type,
    bool clear_settings
) noexcept{
    if (!is_ready()){
        return;
    }

    try{
        run_preconnect_configure(controller_type);
    }catch (...){}

    if (!m_device->try_set_controller_type(controller_type, clear_settings)){
        return;
    }

    //  Update the cached mode without querying the device. It handles requests in
    //  order and applies the change immediately. This must not block since callers
    //  may hold (m_state_lock). post_connection_ready() only sends listed modes.
    if (!clear_settings){
        m_current_controller.store(controller_type, std::memory_order_release);
    }
}

//  AIPlaysAll: see ControllerConnection.h.
ControllerConnection::ButtonProgress Connection::button_progress() const{
    ButtonProgress ret;
    if (!is_ready()){
        return ret;
    }
    const CommandQueueManager::Progress progress = m_device->command_queue().progress();
    ret.answers = current_time() - m_device->last_message() < std::chrono::seconds(3);
    if (!ret.answers){
        //  Not by its answers alone: a board that dropped a question has none
        //  to give, but it does confirm (at once) everything that it gets.
        try{
            ret.silent = !m_device->connection().wait_for_pending(WallDuration::zero());
        }catch (OperationCancelledException&){
            //  It is being closed.
        }
    }
    ret.finished = progress.finished;
    ret.overdue = progress.overdue;
    return ret;
}

//  AIPlaysAll: see the header.
bool Connection::let_go() noexcept{
    if (!is_ready() || current_controller() == ControllerType::None){
        return false;
    }
    if (std::find(m_controller_list.begin(), m_controller_list.end(), ControllerType::None) == m_controller_list.end()){
        return false;
    }
    try_set_controller_type(ControllerType::None, false);
    if (current_controller() != ControllerType::None){
        return false;
    }
    //  The connection is closed after this: not before the board has it.
    try{
        m_device->connection().wait_for_pending(std::chrono::milliseconds(200));
    }catch (...){}
    return true;
}
bool Connection::take_back(ControllerType controller_type){
    if (controller_type == ControllerType::None ||
        std::find(m_controller_list.begin(), m_controller_list.end(), controller_type) == m_controller_list.end()
    ){
        return false;
    }
    if (m_device->refresh_controller_type() != ControllerType::None){
        return false;
    }
    run_preconnect_configure(controller_type);
    return m_device->try_set_controller_type(controller_type, false);
}

void Connection::auto_select_controller_from_boot(){
//    cout << "auto_select_controller_from_boot()" << endl;
    ControllerType controller_type = ControllerType::NintendoSwitch_WiredProController;

    //  Already set to a controller.
    if (m_device->refresh_controller_type() != ControllerType::None){
        return;
    }

    //  Does not support the NS1 procon.
    auto iter = std::find(
        m_controller_list.begin(),
        m_controller_list.end(),
        controller_type
    );
    if (iter == m_controller_list.end()){
//        cout << "procon not supported: " << m_controller_list.size() << endl;
        return;
    }

    //  Not the first session.
    uint32_t session_num = m_device->query_u32(PABB2_MESSAGE_OPCODE_REQUEST_SESSION_NUM);
    m_device->logger().log("Session: " + tostr_u_commas(session_num));
    if (session_num != 0){
        return;
    }

    //  Now we can try to set the controller to NS1 procon.
    run_preconnect_configure(controller_type);
    m_device->try_set_controller_type(controller_type, false);
}





}
}
