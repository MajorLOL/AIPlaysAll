/*  PABotBase2 Device Handle Tests
 *
 *  AIPlaysAll: the messages of a board and the controllers that take them,
 *  with a board that is not there: what the program sends is answered here,
 *  from another thread, as the thread of the serial port does.
 *
 */

#include <string.h>
#include <atomic>
#include <chrono>
#include <cmath>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Concurrency/ConditionVariable.h"
#include "Common/Cpp/Concurrency/Mutex.h"
#include "Common/Cpp/PrettyPrint.h"
#include "Common/Cpp/StreamConnections/PushingStreamConnections.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "Common/PABotBase2/Controllers/PABotBase2_Controller_NS1_OemController.h"
#include "Common/PABotBase2/Controllers/PABotBase2_Controller_NS2_OemController.h"
#include "Common/PABotBase2/PABotBase2_MessageProtocol.h"
#include "Common/PABotBase2/ReliableConnectionLayer/PABotBase2CC_ReliableStreamConnection.h"
#include "Common/SerialPABotBase/SerialPABotBase_Protocol_IDs.h"
#include "AIPlaysAll/AIPlaysAll_ButtonWatch.h"
#include "AIPlaysAll/AIPlaysAll_PoolThread.h"
#include "CommonFramework/Tools/GlobalThreadPools.h"
#include "Controllers/ControllerSession.h"
#include "Controllers/PABotBase2/PABotBase2_Connection.h"
#include "Controllers/PABotBase2/PABotBase2_DeviceHandle.h"
#include "Controllers/PABotBase2/SerialPABotBase2_Descriptor.h"
#include "Controllers/RumbleListener.h"
#include "Controllers/SerialPort/SerialPABotBase.h"
#include "NintendoSwitch/Controllers/PABotBase2/NintendoSwitch2_PABotBase2_Joycon.h"
#include "NintendoSwitch/Controllers/PABotBase2/NintendoSwitch2_PABotBase2_ProController.h"
#include "NintendoSwitch/Controllers/PABotBase2/NintendoSwitch_PABotBase2_ProController.h"
#include "NintendoSwitch/Programs/NintendoSwitch_GameEntry.h"
#include "PABotBase2_DeviceHandle_Tests.h"

namespace PokemonAutomation{
namespace PABotBase2{


namespace{


//  An opcode that nobody knows.
constexpr uint8_t UNKNOWN_OPCODE = 0xe7;


std::string make_message(uint8_t opcode, const std::string& body = "", uint8_t id = 0){
    MessageHeader header;
    header.message_bytes = (uint16_t)(sizeof(MessageHeader) + body.size());
    header.opcode = opcode;
    header.id = id;
    return std::string((const char*)&header, sizeof(header)) + body;
}
std::string make_message_u32(uint8_t opcode, uint32_t data, const std::string& body = "", uint8_t id = 0){
    return make_message(opcode, std::string((const char*)&data, sizeof(data)) + body, id);
}

template <typename Condition>
bool wait_until_true(Condition&& condition){
    for (int c = 0; c < 2000; c++){
        if (condition()){
            return true;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    return false;
}



class FakeBoard final : public ReliableStreamConnectionPushing{
public:
    FakeBoard()
        : m_thread([this]{ thread_loop(); })
    {}
    ~FakeBoard(){
        {
            std::lock_guard<Mutex> lg(m_lock);
            m_stopping = true;
        }
        m_cv.notify_all();
        m_thread.join();
    }

    //  What it says when it is asked for its status.
    void set_status(uint32_t controller_id, bool ready, uint8_t player_lights){
        std::lock_guard<Mutex> lg(m_lock);
        m_controller_id = controller_id;
        m_ready = ready;
        m_player_lights = player_lights;
    }
    //  Once: the next status says ready, but in front of it, in the same
    //  block, is this message. From then on the board is not ready.
    void set_message_before_ready(std::string message){
        std::lock_guard<Mutex> lg(m_lock);
        m_message_before_ready = std::move(message);
    }
    //  The console makes the controller Player 1 after this many commands. (The
    //  board says of each that it is done, also while the console takes none.)
    void set_player_after(size_t commands){
        std::lock_guard<Mutex> lg(m_lock);
        m_player_after = commands;
    }

    size_t listeners() const{
        return m_listeners.count_unique();
    }

    //  Whether it confirms what is sent to it.
    void set_confirms(bool confirms){
        m_confirms.store(confirms);
    }

    //  Something the board says by itself.
    void say(std::string messages){
        {
            std::lock_guard<Mutex> lg(m_lock);
            m_say.emplace_back(std::move(messages));
        }
        m_cv.notify_all();
    }

    size_t sent(uint8_t opcode) const{
        std::lock_guard<Mutex> lg(m_lock);
        size_t count = 0;
        for (uint8_t item : m_sent){
            count += item == opcode ? 1 : 0;
        }
        return count;
    }

    //  The last message with this opcode, with its header. Empty: none.
    std::string last(uint8_t opcode) const{
        std::lock_guard<Mutex> lg(m_lock);
        auto iter = m_last.find(opcode);
        return iter == m_last.end() ? "" : iter->second;
    }


public:
    virtual void reliable_send_all_or_nothing(
        Cancellable*, const void* data, size_t bytes
    ) override{
        receive(data, bytes);
    }
    virtual bool reliable_send_all_or_nothing(
        Cancellable*, const void* data, size_t bytes, WallClock
    ) override{
        receive(data, bytes);
        return true;
    }
    virtual bool wait_for_pending(WallDuration) override{
        return m_confirms.load();
    }


private:
    void receive(const void* data, size_t bytes){
        MessageHeader header;
        if (bytes < sizeof(header)){
            return;
        }
        memcpy(&header, data, sizeof(header));
        {
            std::lock_guard<Mutex> lg(m_lock);
            m_sent.emplace_back(header.opcode);
            m_last[header.opcode] = std::string((const char*)data, bytes);
            if (header.opcode == PABB2_MESSAGE_OPCODE_REQUEST_STATUS){
                m_say.emplace_back(status_answer(header.id));
            }else if (header.opcode == PABB2_MESSAGE_REQ_NS1_OEM_CONTROLLER_READ_SPI){
                m_say.emplace_back(make_message(
                    PABB2_MESSAGE_OPCODE_RET_DATA,
                    std::string(sizeof(PABB_NintendoSwitch_ControllerColors), 0x20),
                    header.id
                ));
            }else if (
                header.opcode == PABB2_MESSAGE_CMD_NS1_OEM_CONTROLLER_BUTTONS ||
                header.opcode == PABB2_MESSAGE_CMD_NS1_OEM_CONTROLLER_FULL_STATE ||
                header.opcode == PABB2_MESSAGE_CMD_NS2_OEM_CONTROLLER_BUTTONS_0X07 ||
                header.opcode == PABB2_MESSAGE_CMD_NS2_OEM_CONTROLLER_BUTTONS_0X08
            ){
                m_commands++;
                if (m_player_after && m_commands >= *m_player_after){
                    m_player_lights = 1;
                }
                m_say.emplace_back(make_message_u32(PABB2_MESSAGE_OPCODE_CQ_COMMAND_FINISHED, 0, "", header.id));
            }
        }
        m_cv.notify_all();
    }
    std::string status_answer(uint8_t id){
        const bool once = !m_message_before_ready.empty();
        const bool ready = m_ready || once;
        //  Connected, ready, paired; the lights; the paired address.
        std::string status;
        status += (char)(ready ? 7 : 4);
        status += (char)(once ? 1 : m_player_lights);
        status += std::string(6, 0x11);
        std::string ret = m_message_before_ready + make_message_u32(
            PABB2_MESSAGE_OPCODE_RET_U32_DATA, m_controller_id,
            m_controller_id == PABB_CID_NONE ? "" : status,
            id
        );
        if (once){
            m_message_before_ready.clear();
            m_ready = false;
            m_player_lights = 0;
        }
        return ret;
    }
    void thread_loop(){
        std::unique_lock<Mutex> lg(m_lock);
        while (!m_stopping){
            if (m_say.empty()){
                m_cv.wait(lg);
                continue;
            }
            std::string messages = std::move(m_say.front());
            m_say.pop_front();
            lg.unlock();
            on_reliable_recv(messages.data(), messages.size());
            lg.lock();
        }
    }


private:
    mutable Mutex m_lock;
    ConditionVariable m_cv;
    bool m_stopping = false;
    uint32_t m_controller_id = PABB_CID_NONE;
    bool m_ready = false;
    uint8_t m_player_lights = 0;
    std::string m_message_before_ready;
    std::optional<size_t> m_player_after;
    size_t m_commands = 0;
    std::deque<std::string> m_say;
    std::vector<uint8_t> m_sent;
    std::map<uint8_t, std::string> m_last;
    std::atomic<bool> m_confirms{true};
    AIPlaysAll::PoolThread m_thread;
};


class FakeConnection final : public Connection{
public:
    FakeConnection(Logger& logger, FakeBoard& board, ControllerType type){
        set_status_line0("Fake board");
        m_device = std::make_unique<DeviceHandle>(this, logger, board);
        m_current_controller.store(type);
        declare_ready();
    }
    ~FakeConnection(){
        FakeConnection::cancel(nullptr);
        m_device.reset();
    }
    virtual bool cancel(std::exception_ptr exception = nullptr) noexcept override{
        if (Connection::cancel(std::move(exception))){
            return true;
        }
        m_status.store(Status::NOT_CONNECTED);
        return false;
    }
};




class Test_DeviceHandle_Messages : public UnitTest{
public:
    Test_DeviceHandle_Messages()
        : UnitTest("PABotBase2::DeviceHandle: messages and their handlers")
    {}

    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        const uint8_t FIRST = PABB2_MESSAGE_OPCODE_CONSOLE_DISCONNECT;
        const uint8_t THIRD = PABB2_MESSAGE_INFO_NS1_OEM_CONTROLLER_USB_DISALLOWED;

        FakeBoard board;
        DeviceHandle device(&scope, logger, board);

        size_t first = 0;
        uint32_t first_data = 0;
        size_t third = 0;
        device.add_message_handler(FIRST, [&](const MessageHeader* header){
            first++;
            first_data = ((const Message_u32*)header)->data;
        });
        device.add_message_handler(THIRD, [&](const MessageHeader*){
            third++;
            //  A handler may send (not wait for the answer).
            MessageHeader request;
            request.message_bytes = sizeof(request);
            request.opcode = UNKNOWN_OPCODE;
            device.send_request_with_no_response(request);
        });

        //  Three messages in one block. Nobody takes the one in the middle.
        const std::string block =
            make_message_u32(FIRST, 1234) +
            make_message(UNKNOWN_OPCODE, "who knows") +
            make_message(THIRD);
        device.on_recv(block.data(), block.size());
        if (first != 1 || first_data != 1234){
            return "The first message of the block was not handled.";
        }
        if (third != 1){
            return "The message behind an unknown one was not handled.";
        }
        if (board.sent(UNKNOWN_OPCODE) != 1){
            return "A handler could not send.";
        }

        //  The same block, cut in the middle of the unknown message.
        const size_t cut = sizeof(Message_u32) + 6;
        device.on_recv(block.data(), cut);
        if (first != 2 || third != 1){
            return "A block with a part of a message was not handled well.";
        }
        device.on_recv(block.data() + cut, block.size() - cut);
        if (first != 2 || third != 2){
            return "The second part of a message was not handled well.";
        }

        //  Without handlers the messages go by, and new ones can be added.
        device.clear_message_handlers();
        device.on_recv(block.data(), block.size());
        if (first != 2 || third != 2){
            return "A handler ran after it was cleared.";
        }

        //  Clearing waits for the handler that is running.
        std::atomic<bool> inside{false};
        std::atomic<bool> go_on{false};
        std::atomic<bool> done{false};
        std::atomic<bool> cleared{false};
        device.add_message_handler(FIRST, [&](const MessageHeader*){
            inside.store(true);
            wait_until_true([&]{ return go_on.load(); });
            done.store(true);
        });
        AIPlaysAll::PoolThread receiver([&]{ device.on_recv(block.data(), block.size()); });
        const bool entered = wait_until_true([&]{ return inside.load(); });
        bool done_when_cleared = false;
        AIPlaysAll::PoolThread closer([&]{
            device.clear_message_handlers();
            done_when_cleared = done.load();
            cleared.store(true);
        });
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        const bool too_early = cleared.load();
        go_on.store(true);
        receiver.join();
        closer.join();
        if (!entered){
            return "The new handler did not run.";
        }
        if (too_early || !done_when_cleared){
            return "Clearing the handlers did not wait for the one that was running.";
        }
        return true;
    }
};



//  A connection is cancelled first and then taken apart, from the top: nothing
//  may stay a listener of the part below it, which still receives.
class Test_DeviceHandle_Closing : public UnitTest{
public:
    Test_DeviceHandle_Closing()
        : UnitTest("PABotBase2::DeviceHandle: closing leaves no listener behind")
    {}

    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        struct FakePort : public UnreliableStreamConnectionPushing{
            virtual size_t unreliable_send(const void*, size_t bytes) noexcept override{
                return bytes;
            }
            size_t listeners() const{
                return m_listeners.count_unique();
            }
        };

        CancellableHolder<CancellableScope> parent;
        FakePort port;
        FakeBoard board;
        {
            ReliableStreamConnection stream(
                &parent, logger, false,
                GlobalThreadPools::unlimited_realtime(), port
            );
            DeviceHandle device(&parent, logger, board);
            if (port.listeners() != 1 || board.listeners() != 1){
                return "Nothing listens to the connection.";
            }
            parent.cancel(nullptr);
        }
        if (port.listeners() != 0){
            return "The stream is gone, but the port still calls it.";
        }
        if (board.listeners() != 0){
            return "The device handle is gone, but the stream still calls it.";
        }

        //  Closed while it was being opened.
        try{
            DeviceHandle device(&parent, logger, board);
            return "A device handle in a scope that was cancelled.";
        }catch (OperationCancelledException&){}
        if (board.listeners() != 0){
            return "The device handle was never made, but the stream calls it.";
        }
        return true;
    }
};



//  The cable of the board to the computer came out: it says nothing, and does
//  not confirm what is sent to it.
class Test_Connection_LostBoard : public UnitTest{
public:
    Test_Connection_LostBoard()
        : UnitTest("PABotBase2: a board that is gone")
    {}

    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        {
            FakeBoard board;
            FakeConnection connection(logger, board, ControllerType::NintendoSwitch_WiredProController);
            board.say(make_message(UNKNOWN_OPCODE));
            if (!wait_until_true([&]{ return connection.button_progress().answers; })){
                return "It does not answer.";
            }
            board.set_confirms(false);
            if (connection.button_progress().silent){
                return "Gone, while it said something just now.";
            }
            if (!wait_until_true([&]{ return connection.button_progress().silent; })){
                return "It is not seen that it is gone.";
            }
            board.set_confirms(true);
            const ControllerConnection::ButtonProgress quiet = connection.button_progress();
            if (quiet.answers || quiet.silent){
                return "A board that has nothing to say, but confirms what it gets, is there.";
            }
        }

        //  A program that waits for room in the stream to that board is stopped.
        struct DeadPort : public UnreliableStreamConnectionPushing{
            virtual size_t unreliable_send(const void*, size_t bytes) noexcept override{
                return bytes;
            }
        };
        DeadPort port;
        CancellableHolder<CancellableScope> parent(scope);
        ReliableStreamConnection stream(
            &parent, logger, false,
            GlobalThreadPools::unlimited_realtime(), port
        );
        ReliableStreamConnectionPushing& sender = stream;
        CancellableHolder<CancellableScope> program(scope);
        std::atomic<bool> stopped{false};
        AIPlaysAll::PoolThread buttons([&]{
            try{
                while (true){
                    sender.reliable_send_all_or_nothing(&program, "button", 6);
                }
            }catch (...){}
            stopped.store(true);
        });
        std::this_thread::sleep_for(std::chrono::milliseconds(200));
        const bool waits = !stopped.load();
        program.cancel(nullptr);
        const bool ends = wait_until_true([&]{ return stopped.load(); });
        parent.cancel(nullptr);
        buttons.join();
        if (!waits){
            return "The stream to a board that is gone takes everything.";
        }
        if (!ends){
            return "Stop does not end a program that waits for room in the stream.";
        }
        return true;
    }
};



//  The red line of a controller: it comes with the message of the board, and
//  goes when the console has taken the controller again.
template <typename ControllerClassType>
std::string check_error_line(
    Logger& logger, CancellableScope& scope,
    ControllerType type, uint32_t controller_id,
    const std::string& error_message, const std::string& error_text
){
    FakeBoard board;
    board.set_status(controller_id, false, 0);
    FakeConnection connection(logger, board, type);
    auto controller = std::make_unique<ControllerClassType>(logger, connection, type);

    auto line = [&]{
        controller->get_player_number(scope);
        return connection.raw_status_text();
    };
    auto has = [](const std::string& text, const std::string& what){
        return text.find(what) != std::string::npos;
    };

    if (has(line(), error_text)){
        return "An error before there was one.";
    }

    board.say(error_message);
    if (!wait_until_true([&]{ return controller->error_string() == error_text; })){
        return "The error did not arrive: " + error_text;
    }
    std::string text = line();
    if (!has(text, error_text)){
        return "The line does not say the error: " + text;
    }

    //  Ready, but the console gave it no player: not solved.
    board.set_status(controller_id, true, 0);
    text = line();
    if (!has(text, error_text)){
        return "The error went away before the console took the controller: " + text;
    }

    //  Solved.
    board.set_status(controller_id, true, 1);
    text = line();
    if (has(text, error_text) || !has(text, "Connected") || !controller->error_string().empty()){
        return "The error is still there after it was solved: " + text;
    }
    if (controller->get_player_number(scope) != NintendoSwitch::ControllerPlayerNumber::PLAYER1){
        return "The wrong player number.";
    }

    //  The error arrives after the question and before the answer. The answer
    //  says ready, but it is not about this error.
    board.set_message_before_ready(error_message);
    text = line();
    if (!has(text, error_text) || controller->error_string() != error_text){
        return "An error that is newer than the question was cleared: " + text;
    }
    text = line();
    if (!has(text, error_text)){
        return "A new error did not stay: " + text;
    }

    //  Solved again, and the controller goes while the board keeps talking.
    //  The connection is still there: nothing may reach the controller.
    board.set_status(controller_id, true, 1);
    text = line();
    if (has(text, error_text)){
        return "The second error is still there after it was solved: " + text;
    }
    for (int c = 0; c < 200; c++){
        board.say(error_message + make_message(UNKNOWN_OPCODE) + error_message);
    }
    controller.reset();
    std::atomic<size_t> arrived{0};
    try{
        connection.device().add_message_handler(
            ((const MessageHeader*)error_message.data())->opcode,
            [&](const MessageHeader*){ arrived++; }
        );
    }catch (InternalProgramError& e){
        return "The controller is gone, but its handlers are not: " + e.message();
    }
    board.say(error_message);
    if (!wait_until_true([&]{ return arrived.load() > 0; })){
        return "The connection received nothing after the controller was gone.";
    }
    connection.device().clear_message_handlers();
    return "";
}

class Test_OemController_ErrorLine : public UnitTest{
public:
    Test_OemController_ErrorLine()
        : UnitTest("PABotBase2: the error of a controller goes away when it is solved")
    {}

    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        const std::string rejected = make_message_u32(PABB2_MESSAGE_OPCODE_CONSOLE_DISCONNECT, 1);
        const std::string rejected_text = "Rejected by console. Please re-pair the controller.";
        std::string error = check_error_line<NintendoSwitch::PABotBase2_ProController>(
            logger, scope,
            ControllerType::NintendoSwitch_WiredProController, PABB_CID_NintendoSwitch_WiredProController,
            make_message(PABB2_MESSAGE_INFO_NS1_OEM_CONTROLLER_USB_DISALLOWED),
            "Please enable \"Pro Controller Wired Communication\" in the Switch settings."
        );
        if (!error.empty()){
            return "Wired not allowed: " + error;
        }
        error = check_error_line<NintendoSwitch::PABotBase2_ProController>(
            logger, scope,
            ControllerType::NintendoSwitch_WirelessProController, PABB_CID_NintendoSwitch_WirelessProController,
            rejected, rejected_text
        );
        if (!error.empty()){
            return "Rejected (NS1): " + error;
        }
        error = check_error_line<NintendoSwitch2::PABotBase2_ProController>(
            logger, scope,
            ControllerType::NintendoSwitch2_WiredProController, PABB_CID_NintendoSwitch2_WiredProController,
            rejected, rejected_text
        );
        if (!error.empty()){
            return "Rejected (NS2): " + error;
        }
        error = check_error_line<NintendoSwitch2::PABotBase2_RightJoycon>(
            logger, scope,
            ControllerType::NintendoSwitch2_WirelessRightJoycon, PABB_CID_NintendoSwitch2_WirelessRightJoycon,
            rejected, rejected_text
        );
        if (!error.empty()){
            return "Rejected (Joy-Con 2): " + error;
        }
        return true;
    }
};



//  26 December 2026: "Pro Controller Wired Communication" was off. The console
//  says so once, the board says of every button that it is done, and the
//  program said "Please disconnect all other controllers."
class Test_RequirePlayer_NotTaken : public UnitTest{
public:
    Test_RequirePlayer_NotTaken()
        : UnitTest("PABotBase2: a console that does not take the controller says what to do")
    {}

    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        auto error_of = [&](
            ControllerType type, uint32_t controller_id,
            const std::string& said, std::optional<size_t> player_after
        ){
            FakeBoard board;
            board.set_status(controller_id, true, 0);
            if (player_after){
                board.set_player_after(*player_after);
            }
            FakeConnection connection(logger, board, type);
            NintendoSwitch::PABotBase2_ProController controller(logger, connection, type);
            if (!said.empty()){
                board.say(said);
                wait_until_true([&]{ return !controller.error_string().empty(); });
            }
            NintendoSwitch::ProControllerContext context(scope, controller);
            try{
                NintendoSwitch::require_player(logger, context, NintendoSwitch::BUTTON_L);
            }catch (UserSetupError& e){
                return e.message();
            }
            return std::string();
        };
        auto has = [](const std::string& text, const std::string& what){
            return text.find(what) != std::string::npos;
        };
        const ControllerType wired = ControllerType::NintendoSwitch_WiredProController;
        const std::string setting = "turn on Pro Controller Wired Communication";
        const std::string reason = "The controller says:";

        std::string error = error_of(wired, PABB_CID_NintendoSwitch_WiredProController, "", {});
        if (!has(error, AIPlaysAll::NOT_TAKEN_TEXT) || !has(error, setting) || has(error, reason)){
            return "Wired, on a page that opened later: " + error;
        }
        error = error_of(
            wired, PABB_CID_NintendoSwitch_WiredProController,
            make_message(PABB2_MESSAGE_INFO_NS1_OEM_CONTROLLER_USB_DISALLOWED), {}
        );
        if (!has(error, setting) || !has(error, reason)){
            return "Wired, and the console refused it just now: " + error;
        }
        error = error_of(
            ControllerType::NintendoSwitch_WirelessProController, PABB_CID_NintendoSwitch_WirelessProController,
            "", {}
        );
        if (!has(error, AIPlaysAll::NOT_TAKEN_TEXT) || !has(error, "paired") || has(error, setting)){
            return "Wireless: " + error;
        }
        error = error_of(wired, PABB_CID_NintendoSwitch_WiredProController, "", 5);
        if (!error.empty()){
            return "An error for a controller that is Player 1 after some presses: " + error;
        }
        return true;
    }
};



class Test_OemController_Rumble : public UnitTest{
public:
    Test_OemController_Rumble()
        : UnitTest("PABotBase2: the rumble of the console")
    {}

    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        struct Listener : public RumbleListener{
            std::atomic<size_t> count{0};
            std::atomic<double> last{-1};
            virtual void on_rumble(double magnitude) override{
                last.store(magnitude);
                count++;
            }
        };

        FakeBoard board;
        FakeConnection connection(logger, board, ControllerType::NintendoSwitch_WiredProController);
        NintendoSwitch::PABotBase2_ProController controller(
            logger, connection, ControllerType::NintendoSwitch_WiredProController
        );
        Listener listener;
        controller.add_listener(listener);

        //  The magnitude for the same packet on both sides. -1: no answer.
        auto magnitude = [&](uint32_t bits){
            const size_t before = listener.count.load();
            std::string side;
            for (int c = 0; c < 4; c++){
                side += (char)(uint8_t)(bits >> (8 * c));
            }
            board.say(make_message(PABB2_MESSAGE_INFO_NS1_OEM_CONTROLLER_RUMBLE, side + side));
            if (!wait_until_true([&]{ return listener.count.load() > before; })){
                return -1.;
            }
            return listener.last.load();
        };

        std::string error;
        auto expect = [&](const char* name, uint32_t bits, double expected){
            const double actual = magnitude(bits);
            if (error.empty() && std::abs(actual - expected) > 0.01){
                error = std::string(name) + ": " + tostr_fixed(actual, 3) + " instead of " + tostr_fixed(expected, 3);
            }
        };
        //  One sample of 7-bit values: neutral (00 01 40 40), the full strength
        //  at 320Hz and 160Hz (00 c9 40 72), and the smallest that there is.
        expect("neutral", 0x40400100, 0);
        expect("320Hz and 160Hz", 0x7240c900, std::log10(2 * 1.00276 * (320. * 320 + 160. * 160) + 1));
        expect("81.75Hz only", 0x40400204, std::log10(2 * 0.007843 * 81.75 * 81.75 + 1));
        //  The other forms: one sample of 5-bit values, two samples (silent),
        //  one with the bits of three samples, three samples, and nothing.
        expect("one sample, 5 bits", 0x40000000 | (24u << 25) | (24u << 20), 0);
        expect("two samples", 0x80000000, 0);
        expect("two samples, not silent", 0x80000000 | 0x32640c90, 0);
        expect("three samples in the first form", 0x40000002 | 0x32640c90, 0);
        expect("three samples", 0xc0000000 | 0x32640c90, 0);
        expect("no samples", 0, 0);
        controller.remove_listener(listener);
        if (!error.empty()){
            return error;
        }

        //  The rumble of a Switch 2 is a known message, that is not logged.
        MessageLogger messages;
        NintendoSwitch2::PABotBase2_OemController::add_message_loggers(messages);
        const std::string rumble = make_message(
            PABB2_MESSAGE_INFO_NS2_OEM_CONTROLLER_RUMBLE,
            std::string(sizeof(NintendoSwitch2::OemController_RumbleState), 0)
        );
        const MessageHeader* header = (const MessageHeader*)rumble.data();
        if (messages.to_str(header).find("Unknown Opcode") != std::string::npos){
            return "The rumble of a Switch 2 is an unknown message.";
        }
        struct CountingLogger : public Logger{
            size_t lines = 0;
            virtual void log(const std::string&, Color, LogLevel) override{ lines++; }
        };
        CountingLogger counter;
        messages.log_recv(counter, false, header);
        if (counter.lines != 0){
            return "The rumble of a Switch 2 is in the log.";
        }
        return true;
    }
};



//  A type that is offered to everyone can be made.
class Test_OfferedControllers : public UnitTest{
public:
    Test_OfferedControllers()
        : UnitTest("PABotBase2: the controllers that are offered can be made")
    {}

    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        const uint32_t MADE[] = {
            PABB_CID_NintendoSwitch_WiredController,
            PABB_CID_NintendoSwitch_WiredProController,
            PABB_CID_NintendoSwitch_WiredLeftJoycon,
            PABB_CID_NintendoSwitch_WiredRightJoycon,
            PABB_CID_NintendoSwitch_WirelessProController,
            PABB_CID_NintendoSwitch_WirelessLeftJoycon,
            PABB_CID_NintendoSwitch_WirelessRightJoycon,
            PABB_CID_NintendoSwitch2_WiredController,
            PABB_CID_NintendoSwitch2_WiredProController,
            PABB_CID_NintendoSwitch2_WiredLeftJoycon,
            PABB_CID_NintendoSwitch2_WiredRightJoycon,
            PABB_CID_NintendoSwitch2_WirelessProController,
            PABB_CID_NintendoSwitch2_WirelessLeftJoycon,
            PABB_CID_NintendoSwitch2_WirelessRightJoycon,
        };
        const SerialPABotBase::SerialPABotBase2_Descriptor descriptor("Fake board");
        for (uint32_t id : MADE){
            const ControllerType type = SerialPABotBase::id_to_controller_type(id);
            if (!SerialPABotBase::controller_is_valid(id) ||
                ControllerSession::filter_controllers_for_display({type}).empty()
            ){
                return "Not offered: 0x" + tostr_hex(id);
            }
            FakeBoard board;
            FakeConnection connection(logger, board, type);
            if (descriptor.make_controller(logger, connection, type) == nullptr){
                return "Offered, but it cannot be made: 0x" + tostr_hex(id);
            }
        }
        return true;
    }
};



//  The Joy-Cons of the Switch 2: what a program gets, and the bytes that leave
//  for each button and the stick.
class Test_Joycon2 : public UnitTest{
public:
    Test_Joycon2()
        : UnitTest("PABotBase2: the Joy-Cons of the Switch 2")
    {}

    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        for (bool wired : {false, true}){
            std::string error = check<NintendoSwitch::LeftJoycon, NintendoSwitch::RightJoycon>(
                logger, scope,
                wired ? ControllerType::NintendoSwitch2_WiredLeftJoycon : ControllerType::NintendoSwitch2_WirelessLeftJoycon,
                PABB2_MESSAGE_CMD_NS2_OEM_CONTROLLER_BUTTONS_0X07,
                {
                    {NintendoSwitch::BUTTON_DOWN,       0x0001},
                    {NintendoSwitch::BUTTON_RIGHT,      0x0002},
                    {NintendoSwitch::BUTTON_LEFT,       0x0004},
                    {NintendoSwitch::BUTTON_UP,         0x0008},
                    {NintendoSwitch::BUTTON_L,          0x0010},
                    {NintendoSwitch::BUTTON_ZL,         0x0020},
                    {NintendoSwitch::BUTTON_MINUS,      0x0040},
                    {NintendoSwitch::BUTTON_LCLICK,     0x0080},
                    {NintendoSwitch::BUTTON_CAPTURE,    0x0100},
                    {NintendoSwitch::BUTTON_LEFT_SR,    0x4000},
                    {NintendoSwitch::BUTTON_LEFT_SL,    0x8000},
                }
            );
            if (!error.empty()){
                return "Left: " + error;
            }
            error = check<NintendoSwitch::RightJoycon, NintendoSwitch::LeftJoycon>(
                logger, scope,
                wired ? ControllerType::NintendoSwitch2_WiredRightJoycon : ControllerType::NintendoSwitch2_WirelessRightJoycon,
                PABB2_MESSAGE_CMD_NS2_OEM_CONTROLLER_BUTTONS_0X08,
                {
                    {NintendoSwitch::BUTTON_B,          0x0001},
                    {NintendoSwitch::BUTTON_A,          0x0002},
                    {NintendoSwitch::BUTTON_Y,          0x0004},
                    {NintendoSwitch::BUTTON_X,          0x0008},
                    {NintendoSwitch::BUTTON_R,          0x0010},
                    {NintendoSwitch::BUTTON_ZR,         0x0020},
                    {NintendoSwitch::BUTTON_PLUS,       0x0040},
                    {NintendoSwitch::BUTTON_RCLICK,     0x0080},
                    {NintendoSwitch::BUTTON_HOME,       0x0100},
                    {NintendoSwitch::BUTTON_C,          0x1000},
                    {NintendoSwitch::BUTTON_RIGHT_SR,   0x4000},
                    {NintendoSwitch::BUTTON_RIGHT_SL,   0x8000},
                }
            );
            if (!error.empty()){
                return "Right: " + error;
            }
        }
        return true;
    }

private:
    template <typename Side, typename OtherSide>
    static std::string check(
        Logger& logger, CancellableScope& scope,
        ControllerType type, uint8_t opcode,
        const std::vector<std::pair<NintendoSwitch::Button, uint16_t>>& buttons
    ){
        using namespace std::chrono_literals;

        FakeBoard board;
        FakeConnection connection(logger, board, type);
        const SerialPABotBase::SerialPABotBase2_Descriptor descriptor("Fake board");
        const std::unique_ptr<AbstractController> made = descriptor.make_controller(logger, connection, type);

        //  The programs ask for the one side (Pokemon Let's Go) or for any.
        Side* controller = dynamic_cast<Side*>(made.get());
        if (controller == nullptr || dynamic_cast<NintendoSwitch::JoyconController*>(made.get()) == nullptr){
            return "It is not the Joy-Con that the programs ask for.";
        }
        if (dynamic_cast<OtherSide*>(made.get()) != nullptr){
            return "It is also the other Joy-Con.";
        }

        //  The buttons as one number (byte 1 first), the fixed byte, the stick.
        auto sent = [&]{
            NintendoSwitch2::OemController_State0x07_Buttons state{};
            static_assert(sizeof(state) == sizeof(NintendoSwitch2::OemController_State0x08_Buttons));
            const std::string message = board.last(opcode);
            if (message.size() == sizeof(Message_Command_NS2_OemController_Buttons0x07)){
                memcpy(&state, message.data() + message.size() - sizeof(state), sizeof(state));
            }
            return state;
        };
        auto pressed = [&]{
            const auto state = sent();
            return (uint16_t)(state.buttons[0] | (state.buttons[1] << 8));
        };

        for (const auto& item : buttons){
            //  No wait behind the press: the last message is the press.
            controller->issue_buttons(&scope, 50ms, 50ms, 0ms, item.first);
            controller->wait_for_all(&scope);
            if (pressed() != item.second){
                return
                    NintendoSwitch::button_to_string(item.first) + " is 0x" + tostr_hex(pressed()) +
                    " instead of 0x" + tostr_hex(item.second);
            }
            if (sent().unknown_0x04 != 0x07){
                return "The fixed byte is 0x" + tostr_hex(sent().unknown_0x04);
            }
        }

        //  The stick: two values of 12 bits. Up is more.
        auto stick = [&](const JoystickPosition& position){
            controller->issue_joystick(&scope, 50ms, 50ms, 0ms, position);
            controller->wait_for_all(&scope);
            const auto state = sent();
            return std::pair<int, int>(
                state.stick[0] | ((state.stick[1] & 0x0f) << 8),
                (state.stick[1] >> 4) | (state.stick[2] << 4)
            );
        };
        auto middle = [](int value){
            return value >= 2040 && value <= 2056;
        };
        const std::pair<int, int> up = stick({0, +1});
        if (!middle(up.first) || up.second < 3500){
            return "The stick up is " + std::to_string(up.first) + ", " + std::to_string(up.second);
        }
        const std::pair<int, int> left = stick({-1, 0});
        if (left.first > 600 || !middle(left.second)){
            return "The stick to the left is " + std::to_string(left.first) + ", " + std::to_string(left.second);
        }
        if (pressed() != 0){
            return "A button with the stick.";
        }
        if (board.sent(opcode) == 0 ||
            board.sent(opcode == PABB2_MESSAGE_CMD_NS2_OEM_CONTROLLER_BUTTONS_0X07
                ? PABB2_MESSAGE_CMD_NS2_OEM_CONTROLLER_BUTTONS_0X08
                : PABB2_MESSAGE_CMD_NS2_OEM_CONTROLLER_BUTTONS_0X07
            ) != 0
        ){
            return "It sends the reports of the other side.";
        }
        return "";
    }
};


}



void add_tests_DeviceHandle(UnitTestDatabase& database){
    database.add<Test_DeviceHandle_Messages>();
    database.add<Test_DeviceHandle_Closing>();
    database.add<Test_Connection_LostBoard>();
    database.add<Test_OemController_ErrorLine>();
    database.add<Test_RequirePlayer_NotTaken>();
    database.add<Test_OemController_Rumble>();
    database.add<Test_OfferedControllers>();
    database.add<Test_Joycon2>();
}



}
}
