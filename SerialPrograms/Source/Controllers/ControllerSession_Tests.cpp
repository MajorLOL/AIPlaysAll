/*  Controller Session Tests
 *
 *  AIPlaysAll: a program that starts waits for its board
 *  (ControllerSession::wait_for_connection()), and the message says why there
 *  is no controller when the board does not answer or its port does not open
 *  (the words of the serial port are tested too). No board is needed.
 *
 */

#include <errno.h>
#include <atomic>
#include <chrono>
#include <memory>
#include <string>
#include <thread>
#include <utility>
#include <vector>
#include "AIPlaysAll/AIPlaysAll_PoolThread.h"
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Json/JsonValue.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "Controllers/ControllerConnection.h"
#include "Controllers/ControllerDescriptor.h"
#include "Controllers/ControllerOption.h"
#include "Controllers/ControllerSession.h"
#include "Controllers/NullController.h"
#include "Controllers/StandardHid/StandardHid_Keyboard.h"
#include "ControllerSession_Tests.h"
//  The last one: it brings windows.h.
#include "Common/Cpp/SerialConnection/SerialConnection.h"

namespace PokemonAutomation{


namespace{


//  A board that answers (or gives up) after a while. With "refused": the port
//  does not open, and this is why.
class SlowConnection final : public ControllerConnection{
public:
    SlowConnection(std::chrono::milliseconds delay, bool answers, ControllerType type, const std::string& refused)
        : m_thread([this, delay, answers, type, refused]{
            const WallClock start = current_time();
            while (current_time() - start < delay){
                if (m_stop.load()){
                    return;
                }
                std::this_thread::sleep_for(std::chrono::milliseconds(5));
            }
            if (answers){
                m_current_controller.store(type);
                declare_ready();
            }else if (!refused.empty()){
                m_port_refused.store(true);
                set_status_line0(refused);
                declare_failed();
            }else{
                set_status_line0("Unable to connect.<br>See <a href=\"x\">the page</a>.");
                declare_failed();
            }
        })
    {}
    ~SlowConnection(){
        m_stop.store(true);
        m_thread.join();
    }

private:
    std::atomic<bool> m_stop{false};
    AIPlaysAll::PoolThread m_thread;
};

class SlowDescriptor final : public UiState<SlowDescriptor, ControllerDescriptor>{
public:
    SlowDescriptor(std::chrono::milliseconds delay, bool answers, ControllerType type, std::string refused = "")
        : UiState<SlowDescriptor, ControllerDescriptor>(ControllerInterface::TcpSysbotBase)
        , m_delay(delay)
        , m_answers(answers)
        , m_type(type)
        , m_refused(std::move(refused))
    {}
    virtual bool operator==(const ControllerDescriptor& x) const override{ return this == &x; }
    virtual std::string display_name() const override{ return "COM4"; }
    virtual JsonValue to_json() const override{ return JsonValue(); }
    virtual void load_json(const JsonValue&) override{}
    virtual std::unique_ptr<ControllerConnection> open_connection(Logger&) const override{
        return std::make_unique<SlowConnection>(m_delay, m_answers, m_type, m_refused);
    }
    virtual std::unique_ptr<AbstractController> make_controller(
        Logger& logger, ControllerConnection&, ControllerType
    ) const override{
        //  Any controller will do: the session only holds it here.
        return std::make_unique<NullController>(logger);
    }

private:
    const std::chrono::milliseconds m_delay;
    const bool m_answers;
    const ControllerType m_type;
    const std::string m_refused;
};


//  A connection that is ready as soon as it is made, as mGBA Link is.
class ReadyConnection final : public ControllerConnection{
public:
    ReadyConnection(ControllerType type){
        m_controller_list.emplace_back(type);
        m_current_controller.store(type);
        declare_ready();
    }
};
class ReadyDescriptor final : public UiState<ReadyDescriptor, ControllerDescriptor>{
public:
    ReadyDescriptor()
        : UiState<ReadyDescriptor, ControllerDescriptor>(ControllerInterface::MgbaLink)
    {}
    virtual bool operator==(const ControllerDescriptor& x) const override{ return this == &x; }
    virtual std::string display_name() const override{ return "mGBA"; }
    virtual JsonValue to_json() const override{ return JsonValue(); }
    virtual void load_json(const JsonValue&) override{}
    virtual std::unique_ptr<ControllerConnection> open_connection(Logger&) const override{
        return std::make_unique<ReadyConnection>(ControllerType::NintendoSwitch_WiredController);
    }
    virtual std::unique_ptr<AbstractController> make_controller(
        Logger& logger, ControllerConnection&, ControllerType
    ) const override{
        return std::make_unique<NullController>(logger);
    }
};


//  Choosing a connection that is ready at once, and resetting it. It hung on
//  the session's own lock (24 December 2026), so it runs on a thread that this
//  test does not wait for longer than a while.
class Test_ControllerSession_ReadyAtOnce : public UnitTest{
public:
    Test_ControllerSession_ReadyAtOnce()
        : UnitTest("ControllerSession::set_device - ready at once")
    {}

    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        struct State{
            std::atomic<bool> done{false};
            std::string error;
        };
        std::shared_ptr<State> state = std::make_shared<State>();
        AIPlaysAll::PoolThread thread([state, &logger]{
            ControllerOption option(true);
            option.set_descriptor(std::make_shared<SlowDescriptor>(
                std::chrono::milliseconds(0), true, ControllerType::None
            ));
            ControllerSession session(logger, option, std::nullopt);
            const auto check = [&](const std::string& what){
                if (state->error.empty() && (
                    session.controller() == nullptr ||
                    session.controller_type() != ControllerType::NintendoSwitch_WiredController ||
                    session.available_controllers().size() != 1
                )){
                    state->error = "No controller after " + what + ".";
                }
            };
            session.set_device(std::make_shared<ReadyDescriptor>());
            check("choosing it");
            session.reset(false);
            check("a reset");
            session.set_device(std::make_shared<ReadyDescriptor>());
            check("choosing another one");
            state->done.store(true);
        });
        const WallClock start = current_time();
        while (!state->done.load() && current_time() - start < std::chrono::seconds(20)){
            //  (Not scope.wait_for(): it throws at a stop, with the thread still running.)
            std::this_thread::sleep_for(std::chrono::milliseconds(20));
        }
        if (!state->done.load()){
            thread.detach();
            return "It hangs when a connection is ready at once.";
        }
        thread.join();
        if (!state->error.empty()){
            return state->error;
        }
        return true;
    }
};


class Test_ControllerSession_WaitForConnection : public UnitTest{
public:
    Test_ControllerSession_WaitForConnection()
        : UnitTest("ControllerSession::wait_for_connection")
    {}

    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        using std::chrono::milliseconds;
        const ControllerType PRO = ControllerType::NintendoSwitch_WiredProController;
        {
            //  Start came before the board answered.
            ControllerOption option(true);
            option.set_descriptor(std::make_shared<SlowDescriptor>(milliseconds(300), true, PRO));
            ControllerSession session(logger, option, std::nullopt);
            if (session.controller() != nullptr){
                return "A controller before the board answered.";
            }
            session.wait_for_connection(scope, std::chrono::seconds(10));
            if (session.controller() == nullptr){
                return "The board answered in time, but there is no controller.";
            }
            if (!session.why_no_controller().empty()){
                return "The board is connected, but there is a reason why not.";
            }
        }
        {
            //  The board never answers: the wait ends when the connection gives up.
            ControllerOption option(true);
            option.set_descriptor(std::make_shared<SlowDescriptor>(milliseconds(300), false, PRO));
            ControllerSession session(logger, option, std::nullopt);
            const WallClock start = current_time();
            session.wait_for_connection(scope, std::chrono::seconds(30));
            if (current_time() - start > std::chrono::seconds(20)){
                return "The wait did not end when the board failed.";
            }
            const std::string why = session.why_no_controller();
            if (why.find("does not answer (COM4)") == std::string::npos ||
                why.find("Unable to connect.\nSee the page.") == std::string::npos
            ){
                return "Wrong reason for a board that does not answer: " + why;
            }
            //  And the program's message has it.
            NullController none(logger);
            none.set_reason(why);
            try{
                none.cast_with_exception<StandardHid::Keyboard>();
                return "No exception without a controller.";
            }catch (UserSetupError& e){
                if (e.message().find("does not answer (COM4)") == std::string::npos){
                    return "The message does not say why: " + e.message();
                }
            }
        }
        {
            //  The port does not open: what to do about that, and nothing
            //  about the reset button or the firmware of the board.
            ControllerOption option(true);
            option.set_descriptor(std::make_shared<SlowDescriptor>(
                milliseconds(0), false, PRO, "COM4 is in use.<br>Close it."
            ));
            ControllerSession session(logger, option, std::nullopt);
            session.wait_for_connection(scope, std::chrono::seconds(10));
            const std::string why = session.why_no_controller();
            if (why.find("port of the board does not open (COM4)") == std::string::npos ||
                why.find("COM4 is in use.\nClose it.") == std::string::npos ||
                why.find("Press Start again") == std::string::npos ||
                why.find("firmware") != std::string::npos
            ){
                return "Wrong reason for a port that does not open: " + why;
            }
        }
        {
            //  Connected, but not a controller (the console is off): no wait,
            //  and the message about the console stays.
            ControllerOption option(true);
            option.set_descriptor(std::make_shared<SlowDescriptor>(milliseconds(0), true, ControllerType::None));
            ControllerSession session(logger, option, std::nullopt);
            session.wait_for_connection(scope, std::chrono::seconds(10));
            if (!session.why_no_controller().empty()){
                return "A connected board without a controller is not a connection problem.";
            }
        }
        {
            //  No answer at all: the wait has an end.
            ControllerOption option(true);
            option.set_descriptor(std::make_shared<SlowDescriptor>(std::chrono::minutes(10), true, PRO));
            ControllerSession session(logger, option, std::nullopt);
            session.wait_for_connection(scope, milliseconds(200));
            if (session.why_no_controller().empty()){
                return "No reason while the board is still connecting.";
            }
        }
        return true;
    }
};


//  What is said about a serial port that does not open. No port is opened.
class Test_SerialConnection_OpenError : public UnitTest{
public:
    Test_SerialConnection_OpenError()
        : UnitTest("SerialConnection - why a port does not open")
    {}

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string failures;
        auto check = [&](const std::string& text, const std::vector<std::string>& has, const std::vector<std::string>& has_not){
            for (const std::string& part : has){
                if (text.find(part) == std::string::npos){
                    failures += "\"" + part + "\" is not in: " + text + "\n";
                }
            }
            for (const std::string& part : has_not){
                if (text.find(part) != std::string::npos){
                    failures += "\"" + part + "\" should not be in: " + text + "\n";
                }
            }
        };
        //  In every text: the port and the number. "Error = " also makes the
        //  line an error in the log of the setup. No markup: the status line
        //  is HTML.
        check(serial_open_error_windows("COM4", 5),
            {"COM4 is in use, most likely by another program. (Error = 5)\n", "Arduino IDE", "NZXT CAM", "unplug the board"}, {"<", "&"});
        check(serial_open_error_windows("COM4", 2),
            {"no board on COM4", "(Error = 2)\n", "USB cable"}, {"another program", "<", "&"});
        check(serial_open_error_windows("COM4", 31),
            {"Unable to open serial connection (COM4). Error = 31"}, {"another program", "no board"});
        check(serial_open_error_posix("/dev/ttyUSB0", EBUSY, ""),
            {"/dev/ttyUSB0 is in use, most likely by another program. (Error = " + std::to_string(EBUSY) + ")\n", "Arduino IDE"},
            {"NZXT", "sudo", "<", "&"});
        check(serial_open_error_posix("/dev/ttyUSB0", ENOENT, ""),
            {"no board on /dev/ttyUSB0", "(Error = " + std::to_string(ENOENT) + ")\n", "USB cable"}, {"another program", "sudo"});
        check(serial_open_error_posix("/dev/ttyACM0", EACCES, "uucp"),
            {"may not use /dev/ttyACM0", "(Error = " + std::to_string(EACCES) + ")\n", "sudo usermod -aG uucp $USER\n", "log out"},
            {"dialout", "another program", "<", "&"});
        check(serial_open_error_posix("/dev/cu.usbserial-1", EACCES, ""),
            {"may not use /dev/cu.usbserial-1", "(Error = " + std::to_string(EACCES) + ")"}, {"usermod", "group"});
        check(serial_open_error_posix("/dev/ttyUSB0", EIO, ""),
            {"Unable to open serial connection (/dev/ttyUSB0). Error = " + std::to_string(EIO)}, {"another program"});
        if (!failures.empty()){
            return failures;
        }
        return true;
    }
};


}



void add_tests_ControllerSession(UnitTestDatabase& database){
    database.add<Test_ControllerSession_WaitForConnection>();
    database.add<Test_ControllerSession_ReadyAtOnce>();
    database.add<Test_SerialConnection_OpenError>();
}



}
