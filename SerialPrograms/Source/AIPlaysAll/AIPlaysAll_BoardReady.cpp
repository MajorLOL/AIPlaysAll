/*  AIPlaysAll Board Ready
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <chrono>
#include <memory>
#include <thread>
#include <QSerialPortInfo>
#include "CommonFramework/Logging/Logger.h"
#include "Controllers/ControllerConnection.h"
#include "Controllers/SerialPort/SerialPortPollerQt.h"
#include "Controllers/PABotBase2/SerialPABotBase2_Connection.h"
#include "AIPlaysAll_Brownout.h"
#include "AIPlaysAll_Firmware.h"
#include "AIPlaysAll_BoardReady.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


bool board_fits_console(const QString& console, const std::vector<ControllerType>& controllers){
    const bool switch2 = console == "switch2";
    if (console != "switch" && !switch2){
        return false;
    }
    for (ControllerType type : controllers){
        switch (type){
        case ControllerType::NintendoSwitch_WiredController:
        case ControllerType::NintendoSwitch_WiredProController:
        case ControllerType::NintendoSwitch_WiredLeftJoycon:
        case ControllerType::NintendoSwitch_WiredRightJoycon:
        case ControllerType::NintendoSwitch_WirelessProController:
        case ControllerType::NintendoSwitch_WirelessLeftJoycon:
        case ControllerType::NintendoSwitch_WirelessRightJoycon:
            return true;
        case ControllerType::NintendoSwitch2_WiredController:
        case ControllerType::NintendoSwitch2_WiredProController:
        case ControllerType::NintendoSwitch2_WiredLeftJoycon:
        case ControllerType::NintendoSwitch2_WiredRightJoycon:
        case ControllerType::NintendoSwitch2_WirelessProController:
        case ControllerType::NintendoSwitch2_WirelessLeftJoycon:
        case ControllerType::NintendoSwitch2_WirelessRightJoycon:
            if (switch2){
                return true;
            }
            break;
        default:
            break;
        }
    }
    return false;
}


namespace{

void log_line(const QString& text){
    global_logger_tagged().log("Setup: " + text.toStdString());
}

//  Asks one board. True: it works and fits the console.
bool ask_board(const QString& console, const QString& port, QString& device){
    using namespace std::chrono_literals;
    //  The connection looks the port up in the list of the poller, which may
    //  not have looked yet this early in the start.
    SerialPortPoller& poller = SerialPortPoller::instance();
    const std::string name = port.toStdString();
    for (int c = 0; c < 40 && poller.get_port(name).isNull(); c++){
        if (c % 10 == 0){
            poller.begin_refresh_now();
        }
        std::this_thread::sleep_for(100ms);
    }
    if (poller.get_port(name).isNull()){
        device = "the port " + port + " is not listed";
        return false;
    }

    log_line("is the board on " + port + " a working controller already?");
    //  A board that restarts from too little power says so in the log while
    //  it is asked (AIPlaysAll_Brownout.h).
    watch_for_brownout();
    const uint64_t brownouts = brownouts_seen();
    std::unique_ptr<SerialPABotBase::SerialPABotBase2_Connection> connection =
        std::make_unique<SerialPABotBase::SerialPABotBase2_Connection>(global_logger_tagged(), name);
    //  The connection tries for about five seconds (two baud rates, then the
    //  way out of the ESP32's bootloader); then it asks the device.
    const auto deadline = std::chrono::steady_clock::now() + 15s;
    while (connection->status() == ControllerConnection::Status::NOT_CONNECTED &&
        std::chrono::steady_clock::now() < deadline
    ){
        std::this_thread::sleep_for(100ms);
    }
    bool ok = false;
    if (connection->is_ready()){
        const std::string status = connection->raw_status_text();
        device = QString::fromStdString(status.substr(0, status.find('\n')));
        ok = board_fits_console(console, connection->controller_list());
        if (!ok){
            device += ": it cannot be a controller of this console";
        }
        //  The board that answers in this installation is its board.
        remember_board_port(name);
    }else if (brownouts_seen() != brownouts){
        device = "the board on " + port + " restarted from too little power (brownout)";
    }else if (connection->port_refused()){
        //  (Another program has it, say: the connection wrote it in the log.)
        device = "the port " + port + " does not open";
    }else{
        device = "no answer from the board on " + port;
    }
    //  Let go of the port: the program that comes next opens it.
    connection.reset();
    return ok;
}

}


bool check_board_ready(const QString& console, QString& port, QString& device){
    port.clear();
    device.clear();
    if (console != "switch" && console != "switch2"){
        device = "this console has no board of Pokemon Automation";
        return false;
    }
    //  The boards as the page of the boards finds them: a known USB chip, or a
    //  Raspberry Pi Pico. Prolific chips do not work for these boards (the
    //  connection would say so in a message box).
    QStringList ports;
    QStringList elsewhere;
    for (const PortInfo& info : find_ports()){
        if (info.description.contains("Prolific", Qt::CaseInsensitive)){
            continue;
        }
        if (!is_board_port(info)){
            continue;
        }
        const QString name = QSerialPortInfo(info.name).portName();
        //  A board that another installation has open is that one's: it is not
        //  asked (Windows would not let it be opened), and not taken here.
        const QString holder = board_port_holder(name);
        if (!holder.isEmpty()){
            elsewhere << name + " (in use in " + holder + ")";
            continue;
        }
        ports << name;
        if (ports.size() >= 3){
            break;
        }
    }
    if (!elsewhere.isEmpty()){
        log_line("left out, open in another installation: " + elsewhere.join(", ") + ".");
    }
    if (ports.isEmpty() && !elsewhere.isEmpty()){
        device = "every board is in use in another installation: " + elsewhere.join(", ");
        log_line("no free board: the steps of the board follow (plug in a second board for this installation).");
        return false;
    }
    if (ports.isEmpty()){
        device = "no board is plugged in";
        log_line("no board is plugged in that could work already: the steps of the board follow.");
        return false;
    }
    QStringList why;
    for (const QString& one : ports){
        QString found;
        if (ask_board(console, one, found)){
            port = one;
            device = found;
            log_line("the board on " + one + " works already (" + found + "): the steps of the board are left out.");
            return true;
        }
        why << found;
    }
    device = why.join("; ");
    log_line("no board works already (" + device + "): the steps of the board follow.");
    return false;
}


}
}
