/*  Controller Session Tests
 *
 *  AIPlaysAll: a program that starts waits for its board
 *  (ControllerSession::wait_for_connection()), and the message says why there
 *  is no controller when the board does not answer. No board is needed.
 *
 */

#include <atomic>
#include <chrono>
#include <memory>
#include <string>
#include <thread>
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

namespace PokemonAutomation{


namespace{


//  A board that answers (or gives up) after a while.
class SlowConnection final : public ControllerConnection{
public:
    SlowConnection(std::chrono::milliseconds delay, bool answers, ControllerType type)
        : m_thread([this, delay, answers, type]{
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
    std::thread m_thread;
};

class SlowDescriptor final : public UiState<SlowDescriptor, ControllerDescriptor>{
public:
    SlowDescriptor(std::chrono::milliseconds delay, bool answers, ControllerType type)
        : UiState<SlowDescriptor, ControllerDescriptor>(ControllerInterface::TcpSysbotBase)
        , m_delay(delay)
        , m_answers(answers)
        , m_type(type)
    {}
    virtual bool operator==(const ControllerDescriptor& x) const override{ return this == &x; }
    virtual std::string display_name() const override{ return "COM4"; }
    virtual JsonValue to_json() const override{ return JsonValue(); }
    virtual void load_json(const JsonValue&) override{}
    virtual std::unique_ptr<ControllerConnection> open_connection(Logger&) const override{
        return std::make_unique<SlowConnection>(m_delay, m_answers, m_type);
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
        std::thread thread([state, &logger]{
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


}



void add_tests_ControllerSession(UnitTestDatabase& database){
    database.add<Test_ControllerSession_WaitForConnection>();
    database.add<Test_ControllerSession_ReadyAtOnce>();
}



}
