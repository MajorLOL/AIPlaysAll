/*  AIPlaysAll Switch 2 Wireless: an ESP32-S3 as a wireless Pro Controller 2
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <chrono>
#include <string>
#include <vector>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Logging/AbstractLogger.h"
#include "Common/Cpp/ScopeExit.h"
#include "Common/Cpp/Time.h"
#include "CommonFramework/Tools/ProgramEnvironment.h"
#include "Controllers/ControllerConnection.h"
#include "Controllers/ControllerTypes.h"
#include "Controllers/PABotBase2/SerialPABotBase2_Connection.h"
#include "Controllers/SerialPort/SerialPortPollerQt.h"
#include "AIPlaysAll_BoardFirmware.h"
#include "AIPlaysAll_Firmware.h"
#include "AIPlaysAll_Switch2Wireless.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


namespace{

//  Asks the board who it is, as a program does that opens it. Empty: no answer,
//  or another firmware.
std::string ask_board(Logger& logger, CancellableScope& scope, const std::string& port){
    //  The connection only opens a port that the list has. The board just
    //  restarted, and one on its own USB port was gone for a moment.
    SerialPortPoller& poller = SerialPortPoller::instance();
    for (int c = 0; c < 50 && poller.get_port(port).isNull(); c++){
        if (c % 10 == 0){
            poller.begin_refresh_now();
        }
        scope.wait_for(std::chrono::milliseconds(100));
    }
    if (poller.get_port(port).isNull()){
        return "";
    }
    //  A connection that works makes its board the one of this installation.
    //  This one only asks: who has a board already, keeps it.
    const std::string kept = kept_board_port().toStdString();
    ScopeExit keep([&]{ remember_board_port(kept); });
    SerialPABotBase::SerialPABotBase2_Connection connection(logger, port);
    const WallClock end = current_time() + std::chrono::seconds(15);
    while (connection.status() == ControllerConnection::Status::NOT_CONNECTED && current_time() < end){
        scope.wait_for(std::chrono::milliseconds(100));
    }
    if (!connection.is_ready()){
        return "";
    }
    const std::vector<ControllerType> controllers = connection.controller_list();
    if (std::find(controllers.begin(), controllers.end(), ControllerType::NintendoSwitch2_WirelessProController) == controllers.end()){
        return "";
    }
    const std::string status = connection.raw_status_text();
    return status.substr(0, status.find('\n'));
}

}


Switch2Wireless_Descriptor::Switch2Wireless_Descriptor()
    : ComputerProgramDescriptor(
        "NintendoSwitch:Switch2Wireless",
        "Nintendo Switch", "Wireless Switch 2 Board",
        "",
        "Make an ESP32-S3 a wireless controller of the Switch 2, without a cable to the console.",
        PanelQualityStanding::EXPERIMENTAL
    )
{}

Switch2WirelessBoard::Switch2WirelessBoard()
    : HOW_TO(
        "This puts another firmware on an ESP32-S3. The board is then a wireless Pro Controller of the Switch 2: it "
        "needs only the USB cable to this computer, and it can wake the console from sleep.<br><br>"
        "<b>Or the cable?</b> The wired ESP32-S3 is the steadiest: no radio in between that can be disturbed. Which of the "
        "two reacts sooner was not measured yet. Use this when a cable to the console is in the way, or to wake "
        "it.<br><br>"
        "<b>1.</b> Connect the ESP32-S3 to this computer, type its port below and press Start. Only an ESP32-S3 can do "
        "this, not an ESP32 or a Pico.<br>"
        "<b>2.</b> On the Switch 2, go to <i>Controllers</i> on the HOME Menu and open <i>Change Grip/Order</i>. The board "
        "is found by itself and presses L + R. Keep it within 1 m (3 ft) of the console.<br>"
        "<b>3.</b> In the program that you want to run, choose this port and the controller <i>NS2: Wireless Pro "
        "Controller</i>.<br><br>"
        "The board remembers the console. For another console: hold Shift and click <i>Reset Ctrl.</i> on the page "
        "of a program, then do step 2 again. To go back to the cable, put the normal firmware on the board with the "
        "setup.<br><br>"
        "Experimental: not tried on a board or a console yet."
    )
    , PORT(
        false,
        "<b>Port of the ESP32-S3:</b><br>The firmware that is on this board now is replaced.",
        LockMode::LOCK_WHILE_RUNNING,
        "",
        "COM7"
    )
{
    PA_ADD_STATIC(HOW_TO);
    PA_ADD_OPTION(PORT);
}


void Switch2WirelessBoard::program(ProgramEnvironment& env, CancellableScope& scope){
    const std::string typed = PORT;
    if (typed.empty()){
        throw UserSetupError(
            env.logger(),
            "Type the port of the ESP32-S3. Boards on this computer: " + boards_on_this_computer() + "."
        );
    }
    const std::string port = find_typed_port(env.logger(), typed);
    put_firmware_on_board(env, scope, "esp32s3", port, ":/aiplaysall/firmware/switch2-wireless-esp32s3.bin");

    env.log("The firmware is on the board. Asking the board...", COLOR_BLUE);
    const std::string answer = ask_board(env.logger(), scope, port);
    if (answer.empty()){
        throw UserSetupError(
            env.logger(),
            "The firmware is on the board, but the board at " + port + " does not answer. Unplug it, plug it in again and "
            "choose it in a program: its controller is \"NS2: Wireless Pro Controller\"."
        );
    }
    env.log("The board answers: " + answer, COLOR_GREEN);
    env.log(
        "Now open Controllers, Change Grip/Order on the Switch 2. After that, choose " + port +
        " and \"NS2: Wireless Pro Controller\" in the program that you want to run.",
        COLOR_GREEN
    );
}


}
}
