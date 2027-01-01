/*  AIPlaysAll Switch 2 Wireless: an ESP32-S3 as a wireless Pro Controller 2
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <chrono>
#include <optional>
#include <string>
#include <vector>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Logging/AbstractLogger.h"
#include "Common/Cpp/Time.h"
#include "Common/PABotBase2/Controllers/PABotBase2_Controller_NS2_OemController.h"
#include "CommonFramework/Tools/ProgramEnvironment.h"
#include "Controllers/ControllerConnection.h"
#include "Controllers/ControllerTypes.h"
#include "Controllers/PABotBase2/SerialPABotBase2_Connection.h"
#include "Controllers/SerialPort/SerialPortPollerQt.h"
#include "NintendoSwitch/Controllers/PABotBase2/NintendoSwitch2_PABotBase2_OemController.h"
#include "Switch2Wireless/main/BoardCore.h"
#include "AIPlaysAll_BoardFirmware.h"
#include "AIPlaysAll_Switch2Wireless.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


bool put_design_on_board(PABotBase2::DeviceHandle& device, const Switch2Wireless::Design& design){
    using namespace PABotBase2;

    //  This message writes in the memory of a controller. Our own firmware takes
    //  the colors and nothing else. Another one may pass it on to a real
    //  controller, and a wrong byte there can make that useless.
    constexpr uint32_t FIRST_WITH_COLORS = 2027010100;
    if (device.device_name() != Switch2Wireless::DEVICE_NAME || device.device_firmware_version() < FIRST_WITH_COLORS){
        return false;
    }

    NintendoSwitch2::PABotBase2_OemController::add_message_loggers(device.message_logger());

    //  The answer, or an empty string.
    auto ask = [&](MessageHeader& message, uint8_t opcode, size_t bytes) -> std::string{
        const WallClock end = current_time() + std::chrono::seconds(2);
        const std::optional<uint8_t> id = device.try_send_request_with_response(message, end);
        if (!id){
            return "";
        }
        const std::string answer = device.wait_for_request_response(*id, end);
        if (answer.size() != sizeof(MessageHeader) + bytes || (uint8_t)answer[offsetof(MessageHeader, opcode)] != opcode){
            return "";
        }
        return answer;
    };

#pragma pack(push, 1)
    struct{
        Message_NS2_OemController_Flash request;
        Switch2Wireless::Design design;
    } message;
#pragma pack(pop)
    message.request.message_bytes = sizeof(message);
    message.request.opcode = PABB2_MESSAGE_REQ_NS2_OEM_CONTROLLER_WRITE_FLASH;
    message.request.controller_type = Switch2Wireless::CONTROLLER_ID;
    message.request.address = Switch2Wireless::DESIGN_ADDRESS;
    message.request.bytes = sizeof(design.bytes);
    message.design = design;
    if (ask(message.request, PABB2_MESSAGE_OPCODE_RET, 0).empty()){
        return false;
    }

    Message_NS2_OemController_Flash request = message.request;
    request.message_bytes = sizeof(request);
    request.opcode = PABB2_MESSAGE_REQ_NS2_OEM_CONTROLLER_READ_FLASH;
    const std::string answer = ask(request, PABB2_MESSAGE_OPCODE_RET_DATA, sizeof(design.bytes));
    return !answer.empty() && memcmp(answer.data() + sizeof(MessageHeader), design.bytes, sizeof(design.bytes)) == 0;
}


namespace{

struct Answer{
    std::string name;       //  Empty: no answer, or another firmware.
    bool colors = false;    //  It has the colors.
};

//  Asks the board who it is, as a program does that opens it, and gives it the
//  colors.
Answer ask_board(
    Logger& logger, CancellableScope& scope, const std::string& port,
    const Switch2Wireless::Design& design
){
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
        return {};
    }
    SerialPABotBase::SerialPABotBase2_Connection connection(logger, port);
    const WallClock end = current_time() + std::chrono::seconds(15);
    while (connection.status() == ControllerConnection::Status::NOT_CONNECTED && current_time() < end){
        scope.wait_for(std::chrono::milliseconds(100));
    }
    if (!connection.is_ready()){
        return {};
    }
    const std::vector<ControllerType> controllers = connection.controller_list();
    if (std::find(controllers.begin(), controllers.end(), ControllerType::NintendoSwitch2_WirelessProController) == controllers.end()){
        return {};
    }
    const std::string status = connection.raw_status_text();
    return {status.substr(0, status.find('\n')), put_design_on_board(connection.device(), design)};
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
        "<b>Port of the ESP32-S3:</b><br>The firmware that is on this board now is replaced, unless you only "
        "change the colors.",
        LockMode::LOCK_WHILE_RUNNING,
        "",
        "COM7"
    )
    , ONLY_COLORS(
        "<b>Only change the colors</b><br>The board has the firmware of this page already, and stays paired.",
        LockMode::LOCK_WHILE_RUNNING,
        false
    )
    , COLORS(
        "<b>Colors of the controller</b>, as the console shows them. Type each one as six characters, red, green and blue: "
        "<i>FF0000</i> is red, <i>FFFFFF</i> is white. The colors here at first are those of a real Pro Controller 2."
    )
    , BODY("<b>Body:</b>", LockMode::LOCK_WHILE_RUNNING, false, 0x232323, 0x232323)
    , BUTTONS("<b>Buttons:</b>", LockMode::LOCK_WHILE_RUNNING, false, 0xa0a0a0, 0xa0a0a0)
    , ACCENT(
        "<b>Accent:</b><br>Probably the rings around the sticks.",
        LockMode::LOCK_WHILE_RUNNING, false, 0xe6e6e6, 0xe6e6e6
    )
    , GRIPS("<b>Grips:</b>", LockMode::LOCK_WHILE_RUNNING, false, 0x323232, 0x323232)
{
    PA_ADD_STATIC(HOW_TO);
    PA_ADD_OPTION(PORT);
    PA_ADD_OPTION(ONLY_COLORS);
    PA_ADD_STATIC(COLORS);
    PA_ADD_OPTION(BODY);
    PA_ADD_OPTION(BUTTONS);
    PA_ADD_OPTION(ACCENT);
    PA_ADD_OPTION(GRIPS);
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
    const Switch2Wireless::Design design = Switch2Wireless::make_design(BODY, BUTTONS, ACCENT, GRIPS);

    if (ONLY_COLORS){
        env.log("Giving the board its colors...", COLOR_BLUE);
        const Answer answer = ask_board(env.logger(), scope, port, design);
        if (!answer.colors){
            throw UserSetupError(
                env.logger(),
                (answer.name.empty()
                    ? "The board at " + port + " does not answer as a wireless Switch 2 board. "
                    : "The firmware on the board at " + port + " does not know colors yet. ") +
                "Turn off \"Only change the colors\" and press Start again: that puts the firmware of this page on it."
            );
        }
        env.log(
            "The board has the colors. If the console was connected, it was let go: it sees the colors when it is connected "
            "again. Press a button in a program for that.",
            COLOR_GREEN
        );
        return;
    }

    put_firmware_on_board(env, scope, "esp32s3", port, ":/aiplaysall/firmware/switch2-wireless-esp32s3.bin");

    env.log("The firmware is on the board. Asking the board...", COLOR_BLUE);
    const Answer answer = ask_board(env.logger(), scope, port, design);
    if (answer.name.empty()){
        throw UserSetupError(
            env.logger(),
            "The firmware is on the board, but the board at " + port + " does not answer. Unplug it, plug it in again and "
            "choose it in a program: its controller is \"NS2: Wireless Pro Controller\"."
        );
    }
    env.log("The board answers: " + answer.name, COLOR_GREEN);
    if (!answer.colors){
        env.log("It did not take the colors. It works all the same, with those of a real Pro Controller 2.", COLOR_RED);
    }
    env.log(
        "Now open Controllers, Change Grip/Order on the Switch 2. After that, choose " + port +
        " and \"NS2: Wireless Pro Controller\" in the program that you want to run.",
        COLOR_GREEN
    );
}


}
}
