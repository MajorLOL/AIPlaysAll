/*  AIPlaysAll Switch Pi Tests
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The Raspberry Pi as a controller, against a made-up Pi on this computer:
 *  which lines go out, and what happens when something is wrong. No Pi, Switch
 *  or Bluetooth is needed. The program on the Pi has tests of its own, with the
 *  same lines and the same proof of the token
 *  (SwitchPi/test_aiplaysall_switch_pi.py). A busy computer may be slow: every
 *  wait in here ends as soon as it can, and has a lot of time before it fails.
 *
 */

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <format>
#include <map>
#include <optional>
#include <random>
#include <string>
#include <thread>
#include <tuple>
#include <vector>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Concurrency/ConditionVariable.h"
#include "Common/Cpp/Concurrency/Mutex.h"
#include "Common/Cpp/Concurrency/ThreadPool.h"
#include "Common/Cpp/Json/JsonValue.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#ifdef _WIN32
#include "Common/Cpp/Sockets/ServerSocket_WinSocket.h"
#else
#include "Common/Cpp/Sockets/ServerSocket_POSIX.h"
#endif
#include "CommonFramework/Tools/GlobalThreadPools.h"
#include "CommonTools/StartupChecks/StartProgramChecks.h"
#include "Controllers/ControllerOption.h"
#include "Controllers/ControllerSession.h"
#include "AIPlaysAll_PoolThread.h"
#include "AIPlaysAll_SwitchPi.h"
#include "AIPlaysAll_SwitchPiController.h"

namespace PokemonAutomation{
namespace AIPlaysAll{

using namespace NintendoSwitch;

namespace{

#ifdef _WIN32
using ServerSocket = ServerSocket_WinSocket;
#else
using ServerSocket = ServerSocket_POSIX;
#endif

using std::chrono::milliseconds;
using std::chrono::seconds;
using SwitchPi::Console;
using SwitchPi::Problem;

//  How long a test waits for something that should come at once.
constexpr seconds PATIENCE(20);

constexpr const char* TOKEN = "abcd-efgh-jkmn-pqrs-tuvw";
constexpr const char* NONCE = "00112233445566778899aabbccddeeff";
constexpr const char* NO_PORT = "No port is free on this computer.";

ThreadPool& thread_pool(){
    return GlobalThreadPools::unlimited_realtime();
}

std::string joined(const std::vector<std::string>& lines){
    std::string text;
    for (const std::string& line : lines){
        text += (text.empty() ? "[" : ", ") + line;
    }
    return text.empty() ? "nothing" : text + "]";
}

template <typename Predicate>
bool wait_until_true(Predicate predicate){
    const auto deadline = std::chrono::steady_clock::now() + PATIENCE;
    while (!predicate()){
        if (std::chrono::steady_clock::now() > deadline){
            return false;
        }
        std::this_thread::sleep_for(milliseconds(5));
    }
    return true;
}



//  ---- the lines

class Test_Lines : public UnitTest{
public:
    Test_Lines()
        : UnitTest("AIPlaysAll::SwitchPi - the lines")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        SwitchControllerState state;
        state.buttons = BUTTON_A | BUTTON_ZL;
        state.dpad = DPAD_UP;
        state.left_joystick = {-1, 0};
        state.right_joystick = {0.5, 1};
        const SwitchPi::PadState pad = SwitchPi::pad_state(state);
        if (pad.buttons != 0x10044 || pad.left_x != -32767 || pad.left_y != 0){
            return "A, ZL, up and the left stick are " + SwitchPi::state_line(false, 1, milliseconds(1), pad);
        }
        //  Beyond the edge: back to it, in the same direction.
        if (std::abs(pad.right_x - 14654) > 2 || std::abs(pad.right_y - 29308) > 2){
            return "the right stick is " + SwitchPi::state_line(false, 1, milliseconds(1), pad);
        }

        //  The same as in the tests of the program on the Pi.
        std::string line = SwitchPi::state_line(false, 7, milliseconds(120), {0x10044, -32767, 0, 16384, 32767});
        if (line != "STATE 7 120 10044 -32767 0 16384 32767"){
            return line;
        }
        line = SwitchPi::state_line(true, 8, seconds(1), {});
        if (line != "NOW 8 1000 0 0 0 0 0"){
            return line;
        }

        //  Every button of a Pro Controller, and none of another one.
        const std::vector<std::pair<Button, uint32_t>> BUTTONS{
            {BUTTON_Y, 0x1}, {BUTTON_B, 0x2}, {BUTTON_A, 0x4}, {BUTTON_X, 0x8},
            {BUTTON_L, 0x10}, {BUTTON_R, 0x20}, {BUTTON_ZL, 0x40}, {BUTTON_ZR, 0x80},
            {BUTTON_MINUS, 0x100}, {BUTTON_PLUS, 0x200}, {BUTTON_LCLICK, 0x400}, {BUTTON_RCLICK, 0x800},
            {BUTTON_HOME, 0x1000}, {BUTTON_CAPTURE, 0x2000}, {BUTTON_UP, 0x10000}, {BUTTON_RIGHT, 0x20000},
            {BUTTON_DOWN, 0x40000}, {BUTTON_LEFT, 0x80000},
            {BUTTON_GL, 0}, {BUTTON_GR, 0}, {BUTTON_C, 0}, {BUTTON_LEFT_SL, 0}, {BUTTON_RIGHT_SR, 0},
        };
        for (const auto& [button, bit] : BUTTONS){
            SwitchControllerState one;
            one.buttons = button;
            if (SwitchPi::pad_state(one).buttons != bit){
                return std::format("button {:x} is {:x}", (uint32_t)button, SwitchPi::pad_state(one).buttons);
            }
        }
        SwitchControllerState diagonal;
        diagonal.dpad = DPAD_DOWN_LEFT;
        if (SwitchPi::pad_state(diagonal).buttons != 0xc0000){
            return "down and left are not both pressed";
        }

        if (SwitchPi::read_done("DONE 12") != 12 || SwitchPi::read_done("DONE") || SwitchPi::read_done("DONE x") ||
            SwitchPi::read_done("DONE 99999999999999999999") || SwitchPi::read_done("PONG 1")
        ){
            return "DONE is not read right";
        }
        if (SwitchPi::read_console("CONSOLE connected") != Console::CONNECTED ||
            SwitchPi::read_console("CONSOLE failed OSError: no luck") != Console::FAILED ||
            SwitchPi::read_console("CONSOLE something-new") != Console::STARTING ||
            SwitchPi::read_console("CONSOLE") || SwitchPi::read_console("DONE 1")
        ){
            return "CONSOLE is not read right";
        }
        return true;
    }
};

class Test_Token : public UnitTest{
public:
    Test_Token()
        : UnitTest("AIPlaysAll::SwitchPi - the proof of the token")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        if (SwitchPi::plain_token("ABCD efgh-jkmn-pqrs-tuvw ") != "abcdefghjkmnpqrstuvw"){
            return SwitchPi::plain_token("ABCD efgh-jkmn-pqrs-tuvw ");
        }
        //  The same as in the tests of the program on the Pi.
        const std::string proof = SwitchPi::proof("ABCD efgh-jkmn-pqrs-tuvw ", NONCE);
        if (proof != "1ec55a09d23c0e05857bac1c0662a91ffe6a60018738104799e5ea221e56bc5c"){
            return proof;
        }
        return true;
    }
};

class Test_Address : public UnitTest{
public:
    Test_Address()
        : UnitTest("AIPlaysAll::SwitchPi - the address")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        const std::map<std::string, std::string> GOOD{
            {"192.168.1.90", "192.168.1.90:51220"},
            {" 192.168.1.90:6000 ", "192.168.1.90:6000"},
            {"010.0.0.1", "10.0.0.1:51220"},
        };
        for (const auto& [typed, expected] : GOOD){
            const std::optional<SwitchPi::Address> address = SwitchPi::read_address(typed);
            if (!address || address->to_string() != expected){
                return "\"" + typed + "\" is " + (address ? address->to_string() : "no address");
            }
        }
        for (const std::string typed : {
            "", "raspberrypi.local", "192.168.1", "192.168.1.256", "192.168.1.2.3", "192.168.1.",
            "192.168.1.90:", "192.168.1.90:0", "192.168.1.90:65536", "192.168.1.90:51220:1", "-1.2.3.4",
        }){
            if (SwitchPi::read_address(typed)){
                return "\"" + typed + "\" is " + SwitchPi::read_address(typed)->to_string();
            }
        }
        return true;
    }
};



//  ---- a made-up Pi

//  It keeps to SwitchPi/README.md, without the time: a state is over at once,
//  unless it is told to hold.
class FakePi final : private AbstractServerSocket::Listener{
public:
    FakePi()
        : m_server(thread_pool())
    {
        m_server.add_listener(*this);
    }
    ~FakePi(){
        m_server.remove_listener(*this);
    }

    //  Listens on this port, or on one that is free. False if it can not.
    bool start(uint16_t port = 0){
        std::mt19937 random{std::random_device{}()};
        for (int attempt = 0; attempt < 20; attempt++){
            m_port = port != 0 ? port : (uint16_t)(40000 + random() % 20000);
            {
                std::lock_guard<Mutex> lg(m_lock);
                m_listen_error.reset();
            }
            m_server.start("127.0.0.1", m_port);
            std::unique_lock<Mutex> lg(m_lock);
            m_cv.wait_for(lg, PATIENCE, [this]{ return m_listen_error.has_value(); });
            if (m_listen_error && m_listen_error->empty()){
                return true;
            }
        }
        return false;
    }
    uint16_t port() const{
        return m_port;
    }
    std::string address() const{
        return std::format("127.0.0.1:{}", m_port);
    }

    //  From now on: what it says first, what it says to the token (empty: it
    //  looks at the token), and whether it says anything to a PING.
    void set_hello(const std::string& hello){
        std::lock_guard<Mutex> lg(m_lock);
        m_hello = hello;
    }
    void set_answer(const std::string& answer){
        std::lock_guard<Mutex> lg(m_lock);
        m_answer = answer;
    }
    void set_silent(bool silent){
        std::lock_guard<Mutex> lg(m_lock);
        m_silent = silent;
    }
    //  A state lasts until play_on().
    void hold(){
        std::lock_guard<Mutex> lg(m_lock);
        m_hold = true;
    }
    void play_on(){
        std::vector<AbstractServerSocket::ConnectionPtr> clients;
        uint64_t last;
        {
            std::lock_guard<Mutex> lg(m_lock);
            m_hold = false;
            clients = m_clients;
            last = m_last;
        }
        say_to(clients, std::format("DONE {}", last));
    }
    //  How it goes with the Switch.
    void console(const std::string& state){
        std::vector<AbstractServerSocket::ConnectionPtr> clients;
        {
            std::lock_guard<Mutex> lg(m_lock);
            m_console = state;
            clients = m_clients;
        }
        say_to(clients, "CONSOLE " + state);
    }
    //  The Pi restarts, say.
    void drop(){
        std::vector<AbstractServerSocket::ConnectionPtr> clients;
        {
            std::lock_guard<Mutex> lg(m_lock);
            clients = std::move(m_clients);
            m_clients.clear();
        }
        for (const AbstractServerSocket::ConnectionPtr& client : clients){
            client->close();
        }
    }

    //  How often somebody logged in, and what was said after that, without the
    //  PINGs. "|" is a new login.
    size_t logins() const{
        std::lock_guard<Mutex> lg(m_lock);
        return m_logins;
    }
    std::vector<std::string> lines() const{
        std::lock_guard<Mutex> lg(m_lock);
        return m_lines;
    }
    void forget(){
        std::lock_guard<Mutex> lg(m_lock);
        m_lines.clear();
    }
    //  Empty: exactly these lines, in this order. Else what is different.
    std::string check(const std::vector<std::string>& expected){
        std::unique_lock<Mutex> lg(m_lock);
        m_cv.wait_for(lg, PATIENCE, [&]{ return m_lines.size() >= expected.size(); });
        return m_lines == expected ? "" : "got " + joined(m_lines) + ", not " + joined(expected);
    }

private:
    static void say_to(const std::vector<AbstractServerSocket::ConnectionPtr>& clients, const std::string& line){
        const std::string data = line + "\n";
        for (const AbstractServerSocket::ConnectionPtr& client : clients){
            client->send(data.data(), data.size());
        }
    }

    //  Under the lock. "close": and nothing more after this.
    std::vector<std::string> answers(const AbstractServerSocket::ConnectionPtr& from, const std::string& line, bool& close){
        if (line.starts_with("AUTH ")){
            const std::string answer = !m_answer.empty() ? m_answer
                : line == std::string("AUTH 1 ") + SwitchPi::proof(TOKEN, NONCE) ? "OK" : "NO token";
            if (answer != "OK"){
                close = true;
                return {answer};
            }
            m_logins++;
            m_last = 0;
            m_clients.emplace_back(from);
            m_lines.emplace_back("|");
            return {answer, "CONSOLE " + m_console};
        }
        if (line.starts_with("PING ")){
            return m_silent ? std::vector<std::string>{} : std::vector<std::string>{"PONG " + line.substr(5)};
        }
        m_lines.emplace_back(line);
        if (line == "BYE"){
            close = true;
        }
        const bool now = line.starts_with("NOW ");
        if (now || line.starts_with("STATE ")){
            m_last = std::stoull(line.substr(line.find(' ')));
            if (!m_hold){
                return {std::format("DONE {}", m_last)};
            }
            if (now){
                return {std::format("DONE {}", m_last - 1)};
            }
        }
        if (line == "CANCEL"){
            return {std::format("DONE {}", m_last)};
        }
        return {};
    }

    virtual void on_listen_finished(const std::string& error_message) override{
        std::lock_guard<Mutex> lg(m_lock);
        m_listen_error = error_message;
        m_cv.notify_all();
    }
    virtual void on_connect(AbstractServerSocket::ConnectionPtr connection) override{
        std::string hello;
        {
            std::lock_guard<Mutex> lg(m_lock);
            hello = m_hello;
        }
        if (!hello.empty()){
            say_to({connection}, hello);
        }
    }
    virtual void on_receive_data(AbstractServerSocket::ConnectionPtr connection, const void* data, size_t bytes) override{
        std::vector<std::string> reply;
        bool close = false;
        {
            std::lock_guard<Mutex> lg(m_lock);
            std::string& text = m_texts[connection];
            text.append((const char*)data, bytes);
            size_t end;
            while (!close && (end = text.find('\n')) != std::string::npos){
                const std::string line = text.substr(0, end);
                text.erase(0, end + 1);
                for (std::string& answer : answers(connection, line, close)){
                    reply.emplace_back(std::move(answer));
                }
            }
            m_cv.notify_all();
        }
        for (const std::string& line : reply){
            say_to({connection}, line);
        }
        if (close){
            connection->close();
        }
    }

private:
    mutable Mutex m_lock;
    ConditionVariable m_cv;
    uint16_t m_port = 0;
    std::optional<std::string> m_listen_error;

    std::string m_hello = std::string("HELLO aiplaysall-switch-pi 1 ") + NONCE + " 1.0";
    std::string m_answer;
    std::string m_console = "connected";
    bool m_silent = false;
    bool m_hold = false;

    std::map<AbstractServerSocket::ConnectionPtr, std::string> m_texts;
    std::vector<AbstractServerSocket::ConnectionPtr> m_clients;
    std::vector<std::string> m_lines;
    size_t m_logins = 0;
    uint64_t m_last = 0;

    //  Last: gone first, with its threads, which use the rest.
    ServerSocket m_server;
};

//  A port where nobody listens. (Somebody else could take it in the meantime,
//  but not one of our tests: they take another one then.)
std::optional<uint16_t> free_port(){
    FakePi pi;
    if (!pi.start()){
        return std::nullopt;
    }
    return pi.port();
}

//  The tests have less time than a user, and a build server can be so busy that
//  an answer takes seconds.
SwitchPi_Connection::Times quick(){
    SwitchPi_Connection::Times times;
    times.retry = milliseconds(100);
    times.retry_unlikely = milliseconds(100);
    times.silence = PATIENCE;
    times.goodbye = PATIENCE;
    return times;
}



//  ---- the connection

struct ProblemCase{
    std::string name;
    std::string hello;      //  Empty: the usual one.
    std::string answer;
    std::string token;
    Problem problem;
};

class Test_Problem : public UnitTest{
public:
    explicit Test_Problem(ProblemCase test_case)
        : UnitTest("AIPlaysAll::SwitchPi - login - " + test_case.name)
        , m_case(std::move(test_case))
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        FakePi pi;
        if (!pi.start()){
            return NO_PORT;
        }
        if (!m_case.hello.empty()){
            pi.set_hello(m_case.hello);
        }
        pi.set_answer(m_case.answer);

        const SwitchPi::Address address = *SwitchPi::read_address(pi.address());
        const SwitchPi::Answer answer = SwitchPi::ask(thread_pool(), nullptr, address, m_case.token);
        if (answer.outcome.problem != m_case.problem){
            return std::format("problem {}: {}", (int)answer.outcome.problem, answer.outcome.text);
        }
        if (answer.outcome.ok()){
            if (answer.version != "1.0" || answer.console != Console::CONNECTED){
                return "the version is \"" + answer.version + "\", or the Switch is not connected";
            }
            const std::string error = pi.check({"|", "BYE"});
            if (!error.empty()){
                return error;
            }
            return true;
        }

        //  The same in the line below the program.
        SwitchPi_Connection connection(logger, pi.address(), m_case.token, quick());
        //  (Not the first try that fails: a busy computer can stand still for
        //  longer than a try waits for an answer, and then it tries again.)
        const std::string what = SwitchPi::problem_text(answer.outcome, address).what.toStdString();
        if (what.empty() || !wait_until_true([&]{
            return connection.status() == ControllerConnection::Status::FAILED_TO_CONNECT &&
                connection.raw_status_text().starts_with(what);
        })){
            return "it says \"" + connection.raw_status_text() + "\", not \"" + what + "\"";
        }
        if (connection.is_open() || !pi.lines().empty()){
            return "it plays: " + joined(pi.lines());
        }
        return true;
    }

private:
    const ProblemCase m_case;
};

class Test_ComesLater : public UnitTest{
public:
    Test_ComesLater()
        : UnitTest("AIPlaysAll::SwitchPi - connection - the Pi comes later, and then the Switch")
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        const std::optional<uint16_t> port = free_port();
        if (!port){
            return NO_PORT;
        }
        SwitchPi_Connection connection(logger, std::format("127.0.0.1:{}", *port), TOKEN, quick());
        if (!wait_until_true([&]{ return connection.status() == ControllerConnection::Status::FAILED_TO_CONNECT; })){
            return "It does not say that the Pi is not there.";
        }
        FakePi pi;
        pi.console("looking");
        if (!pi.start(*port)){
            return UnitTestResult(UnitTestResult::SKIPPED, "Another program took the port.");
        }
        const std::string waits = SwitchPi::console_text(Console::LOOKING).what.toStdString();
        if (!wait_until_true([&]{ return connection.raw_status_text().starts_with(waits); })){
            return "The Pi waits for the Switch, but it says: " + connection.raw_status_text();
        }
        if (connection.is_ready() || connection.is_open()){
            return "It is ready without a Switch.";
        }
        pi.console("connected");
        if (!wait_until_true([&]{ return connection.is_ready() && connection.is_open(); })){
            return "The Switch is there now, but it says: " + connection.raw_status_text();
        }
        return true;
    }
};

class Test_Silence : public UnitTest{
public:
    Test_Silence()
        : UnitTest("AIPlaysAll::SwitchPi - connection - a Pi that says nothing any more")
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        FakePi pi;
        if (!pi.start()){
            return NO_PORT;
        }
        pi.set_silent(true);
        SwitchPi_Connection::Times times = quick();
        times.silence = milliseconds(300);
        SwitchPi_Connection connection(logger, pi.address(), TOKEN, times);
        if (!wait_until_true([&]{ return pi.logins() >= 2; })){
            return "It does not try again: " + connection.raw_status_text();
        }
        return true;
    }
};

class Test_CloseEarly : public UnitTest{
public:
    Test_CloseEarly()
        : UnitTest("AIPlaysAll::SwitchPi - connection - closed before the Pi answers")
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        FakePi pi;
        if (!pi.start()){
            return NO_PORT;
        }
        pi.set_hello("");
        //  A few tries: on a busy computer one of them can take longer. One that
        //  waits for the answer takes longer each time.
        for (int attempt = 0; attempt < 5; attempt++){
            std::chrono::steady_clock::time_point start;
            {
                SwitchPi_Connection connection(logger, pi.address(), TOKEN);
                std::this_thread::sleep_for(milliseconds(50));
                start = std::chrono::steady_clock::now();
            }
            if (std::chrono::steady_clock::now() - start < seconds(2)){
                return true;
            }
        }
        return "The page of the program can not close before the Pi answers.";
    }
};

class Test_Goodbye : public UnitTest{
public:
    Test_Goodbye()
        : UnitTest("AIPlaysAll::SwitchPi - connection - the Pi has heard the goodbye once it is closed")
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        FakePi pi;
        if (!pi.start()){
            return NO_PORT;
        }
        //  A few times: it is about which of the two is first.
        for (int attempt = 0; attempt < 5; attempt++){
            {
                SwitchPi_Connection connection(logger, pi.address(), TOKEN, quick());
                if (!wait_until_true([&]{ return connection.is_ready(); })){
                    return "It does not connect: " + connection.raw_status_text();
                }
                //  The Pi answers this while the page of the program closes.
                connection.cancel_all();
            }
            const std::vector<std::string> lines = pi.lines();
            if (lines != std::vector<std::string>{"|", "CANCEL", "BYE"}){
                return "got " + joined(lines) + ", not [|, CANCEL, BYE]";
            }
            pi.forget();
        }
        return true;
    }
};

class Test_NothingTyped : public UnitTest{
public:
    Test_NothingTyped()
        : UnitTest("AIPlaysAll::SwitchPi - connection - no address, or no token")
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        const std::vector<std::tuple<std::string, std::string, Problem>> CASES{
            {"", TOKEN, Problem::ADDRESS},
            {"raspberrypi", TOKEN, Problem::ADDRESS},
            {"127.0.0.1", " - ", Problem::NO_TOKEN},
        };
        for (const auto& [address, token, problem] : CASES){
            SwitchPi_Connection connection(logger, address, token, quick());
            const std::string what = SwitchPi::problem_text({problem, ""}, {}).what.toStdString();
            if (connection.status() != ControllerConnection::Status::FAILED_TO_CONNECT ||
                !connection.raw_status_text().starts_with(what)
            ){
                return "\"" + address + "\", \"" + token + "\": " + connection.raw_status_text();
            }
        }
        return true;
    }
};



//  ---- the controller in the program

//  "Raspberry Pi", with this address and token whatever this computer keeps.
class DescriptorOf final : public UiState<DescriptorOf, ControllerDescriptor>{
public:
    DescriptorOf(std::string address, SwitchPi_Connection::Times times)
        : UiState<DescriptorOf, ControllerDescriptor>(ControllerInterface::RaspberryPi)
        , m_real(std::move(address))
        , m_times(times)
    {}
    virtual bool operator==(const ControllerDescriptor& x) const override{ return this == &x; }
    virtual std::string display_name() const override{ return m_real.display_name(); }
    virtual JsonValue to_json() const override{ return JsonValue(); }
    virtual void load_json(const JsonValue&) override{}
    virtual std::unique_ptr<ControllerConnection> open_connection(Logger& logger) const override{
        return std::make_unique<SwitchPi_Connection>(logger, m_real.address(), TOKEN, m_times);
    }
    virtual std::unique_ptr<AbstractController> make_controller(
        Logger& logger, ControllerConnection& connection, ControllerType type
    ) const override{
        return m_real.make_controller(logger, connection, type);
    }

private:
    const SwitchPi_Descriptor m_real;
    const SwitchPi_Connection::Times m_times;
};

//  A program with the made-up Pi as its controller.
struct Program{
    FakePi pi;
    std::optional<ControllerOption> option;
    std::optional<ControllerSession> session;

    //  Empty: it is ready to play.
    std::string start(Logger& logger, CancellableScope& scope, SwitchPi_Connection::Times times = quick()){
        if (!pi.start()){
            return NO_PORT;
        }
        option.emplace(true);
        option->set_descriptor(std::make_shared<DescriptorOf>(pi.address(), times));
        session.emplace(logger, *option, std::nullopt);
        session->wait_for_connection(scope, PATIENCE);
        if (session->controller() == nullptr){
            return "No controller: " + session->why_no_controller();
        }
        const std::string error = pi.check({"|"});
        pi.forget();
        return error;
    }
    ProController& controller(){
        return session->controller()->cast_with_exception<ProController>();
    }
};

class Test_Program : public UnitTest{
public:
    Test_Program()
        : UnitTest("AIPlaysAll::SwitchPi - a program plays on it")
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        Program program;
        std::string error = program.start(logger, scope);
        if (!error.empty()){
            return error;
        }
        FakePi& pi = program.pi;
        ProController& controller = program.controller();
        if (controller.performance_class() != ControllerPerformanceClass::SysbotBase ||
            controller.timing_variation() < milliseconds(30)
        ){
            return "It says that it is precise.";
        }
        try{
            StartProgramChecks::check_performance_class_wired_or_wireless(controller);
            return "A program that needs precise timing starts on it.";
        }catch (UserSetupError& e){
            if (e.message().find("Raspberry Pi") == std::string::npos){
                return "A program that needs precise timing does not say why it does not start: " + e.message();
            }
        }

        controller.issue_buttons(&scope, milliseconds(60), milliseconds(30), milliseconds(30), BUTTON_A);
        //  Two at once: the stick goes on while the button is let go.
        controller.issue_left_joystick(&scope, milliseconds(0), milliseconds(90), milliseconds(0), {0, 1});
        controller.issue_buttons(&scope, milliseconds(90), milliseconds(30), milliseconds(30), BUTTON_B);
        controller.wait_for_all(&scope);
        error = pi.check({
            "STATE 1 30 4 0 0 0 0",
            "STATE 2 30 0 0 0 0 0",
            "STATE 3 30 2 0 32767 0 0",
            "STATE 4 60 0 0 32767 0 0",
        });
        if (!error.empty()){
            return error;
        }
        pi.forget();

        //  A stop in the middle of a long press. Longer than an hour goes in parts.
        pi.hold();
        controller.issue_buttons(&scope, std::chrono::minutes(90), std::chrono::minutes(90), milliseconds(0), BUTTON_X);
        controller.issue_barrier(&scope);
        error = pi.check({"STATE 5 3600000 8 0 0 0 0", "STATE 6 1800000 8 0 0 0 0"});
        if (!error.empty()){
            return error;
        }
        if (!controller.cancel_all_and_wait(PATIENCE)){
            return "The button is not let go.";
        }
        error = pi.check({"STATE 5 3600000 8 0 0 0 0", "STATE 6 1800000 8 0 0 0 0", "CANCEL"});
        if (!error.empty()){
            return error;
        }
        pi.forget();

        //  Another one takes over without a gap, and only the first after it.
        controller.issue_buttons(&scope, seconds(60), seconds(60), milliseconds(0), BUTTON_X);
        controller.issue_barrier(&scope);
        controller.replace_on_next_command();
        controller.issue_buttons(&scope, milliseconds(50), milliseconds(50), milliseconds(0), BUTTON_A);
        controller.issue_buttons(&scope, milliseconds(50), milliseconds(50), milliseconds(0), BUTTON_B);
        controller.issue_barrier(&scope);
        error = pi.check({"STATE 7 60000 8 0 0 0 0", "NOW 8 50 4 0 0 0 0", "STATE 9 50 2 0 0 0 0"});
        if (!error.empty()){
            return error;
        }
        pi.play_on();
        controller.wait_for_all(&scope);

        //  The page of the program closes: the Pi hears so.
        pi.forget();
        program.session.reset();
        error = pi.check({"CANCEL", "BYE"});
        if (!error.empty()){
            return error;
        }
        return true;
    }
};

class Test_FullLine : public UnitTest{
public:
    Test_FullLine()
        : UnitTest("AIPlaysAll::SwitchPi - no more than 64 on their way")
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        Program program;
        std::string error = program.start(logger, scope);
        if (!error.empty()){
            return error;
        }
        program.pi.hold();
        ProController& controller = program.controller();

        //  A thread that waits for room, and is let go by a cancel. What it was
        //  about to press is dropped with the rest.
        PoolThread presses([&]{
            for (size_t c = 0; c < 40; c++){
                controller.issue_buttons(nullptr, milliseconds(60), milliseconds(30), milliseconds(30), BUTTON_A);
            }
        });
        const bool full = wait_until_true([&]{ return program.pi.lines().size() >= 64; });
        std::this_thread::sleep_for(milliseconds(100));
        const size_t sent = program.pi.lines().size();
        controller.cancel_all_commands();
        program.pi.play_on();
        presses.join();
        if (!full || sent != 64){
            return std::format("{} were sent before there was room", sent);
        }

        //  And one that waits is let go by the end of its program.
        program.pi.hold();
        CancellableHolder<CancellableScope> other(scope);
        std::string outcome = "it does not end";
        PoolThread more([&]{
            try{
                while (true){
                    controller.issue_buttons(&other, milliseconds(60), milliseconds(30), milliseconds(30), BUTTON_A);
                }
            }catch (OperationCancelledException&){
                outcome.clear();
            }catch (Exception& e){
                outcome = e.message();
            }
        });
        std::this_thread::sleep_for(milliseconds(100));
        other.cancel(nullptr);
        more.join();
        if (!outcome.empty()){
            return outcome;
        }
        return true;
    }
};

class Test_Lost : public UnitTest{
public:
    Test_Lost()
        : UnitTest("AIPlaysAll::SwitchPi - the Pi and the Switch are gone, and come back")
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        SwitchPi_Connection::Times times = quick();
        times.away = milliseconds(300);
        Program program;
        std::string error = program.start(logger, scope, times);
        if (!error.empty()){
            return error;
        }
        FakePi& pi = program.pi;
        ProController& controller = program.controller();
        const auto press = [&]{
            controller.issue_buttons(&scope, milliseconds(60), milliseconds(30), milliseconds(30), BUTTON_A);
            controller.wait_for_all(&scope);
        };
        //  Empty: the program hears that it is gone.
        const auto stops = [&]() -> std::string{
            try{
                press();
                return "the program does not hear about it";
            }catch (InvalidConnectionStateException& e){
                return e.message().empty() ? "without a word" : "";
            }
        };

        //  The Pi goes in the middle of a press, and is back at once: the
        //  program hears about that too, because its press was cut short.
        pi.hold();
        controller.issue_buttons(&scope, seconds(60), seconds(60), milliseconds(0), BUTTON_X);
        controller.issue_barrier(&scope);
        pi.drop();
        if (!wait_until_true([&]{ return pi.logins() >= 2 && controller.is_ready(); })){
            return "Not connected again.";
        }
        error = stops();
        if (!error.empty()){
            return "the Pi was gone: " + error;
        }
        //  Only once: the next program plays, and the numbers begin again.
        pi.play_on();
        pi.forget();
        controller.cancel_all_commands();
        press();
        error = pi.check({"CANCEL", "STATE 1 30 4 0 0 0 0", "STATE 2 30 0 0 0 0 0"});
        if (!error.empty()){
            return error;
        }

        //  The Switch goes away for a moment: the program plays on.
        const auto gone = std::chrono::steady_clock::now();
        pi.console("calling");
        if (!wait_until_true([&]{ return !controller.is_ready(); })){
            return "The Switch is gone, but it says that it is ready.";
        }
        try{
            press();
        }catch (InvalidConnectionStateException&){
            //  Unless this computer is so busy that the moment is over.
            if (std::chrono::steady_clock::now() - gone < times.away){
                return "The Switch is gone for a moment, and the program stops.";
            }
        }
        //  And for longer.
        std::this_thread::sleep_for(milliseconds(350));
        error = stops();
        if (!error.empty()){
            return "the Switch was gone: " + error;
        }
        pi.console("connected");
        if (!wait_until_true([&]{ return controller.is_ready(); })){
            return "The Switch is back, but it says that it is not ready.";
        }
        controller.cancel_all_commands();
        press();
        return true;
    }
};

class Test_WhyNot : public UnitTest{
public:
    Test_WhyNot()
        : UnitTest("AIPlaysAll::SwitchPi - why there is none")
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        FakePi pi;
        pi.console("looking");
        if (!pi.start()){
            return NO_PORT;
        }
        ControllerOption option(true);
        option.set_descriptor(std::make_shared<DescriptorOf>(pi.address(), quick()));
        ControllerSession session(logger, option, std::nullopt);
        const std::string waits = SwitchPi::console_text(Console::LOOKING).advice.toStdString();
        if (!wait_until_true([&]{ return session.why_no_controller().find(waits) != std::string::npos; })){
            return "It does not say \"" + waits + "\" but: " + session.why_no_controller();
        }
        const std::string why = session.why_no_controller();
        if (why.find("The Raspberry Pi cannot play yet (" + pi.address() + ")") == std::string::npos ||
            why.find("reset button") != std::string::npos
        ){
            return why;
        }
        return true;
    }
};

class Test_Settings : public UnitTest{
public:
    Test_Settings()
        : UnitTest("AIPlaysAll::SwitchPi - the settings keep the address, and not the token")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        for (const std::string address : {"192.168.1.90:51220", "not an address", ""}){
            ControllerOption saved(true);
            saved.set_descriptor(std::make_shared<SwitchPi_Descriptor>(address));
            ControllerOption loaded(true);
            loaded.load_json(saved.to_json());
            if (!(*loaded.descriptor() == *saved.descriptor())){
                return "\"" + address + "\" comes back as \"" + loaded.descriptor()->display_name() + "\"";
            }
            if (SwitchPi_Descriptor(address).to_json().dump() != "\"" + address + "\""){
                return "it keeps " + SwitchPi_Descriptor(address).to_json().dump();
            }
        }
        return true;
    }
};


}


void add_tests_SwitchPi(UnitTestDatabase& database){
    database.add<Test_Lines>();
    database.add<Test_Token>();
    database.add<Test_Address>();
    const ProblemCase CASES[] = {
        {"a good one", "", "", "ABCD EFGH JKMN PQRS TUVW", Problem::NONE},
        {"a wrong token", "", "", "abcd-efgh-jkmn-pqrs-tuvx", Problem::WRONG_TOKEN},
        {"another program plays on it", "", "NO busy", TOKEN, Problem::BUSY},
        {"a Pi that does not know our version", "", "NO version", TOKEN, Problem::VERSION},
        {"a newer Pi", std::string("HELLO aiplaysall-switch-pi 2 ") + NONCE + " 2.0", "", TOKEN, Problem::VERSION},
        {"the bridge of the Wii U", "HELLO aiplaysall-wiiu-bridge 3", "", TOKEN, Problem::NOT_THE_PI},
        {"a web server", "HTTP/1.1 400 Bad Request", "", TOKEN, Problem::NOT_THE_PI},
    };
    for (const ProblemCase& test_case : CASES){
        database.add<Test_Problem>(test_case);
    }
    database.add<Test_NothingTyped>();
    database.add<Test_ComesLater>();
    database.add<Test_Silence>();
    database.add<Test_CloseEarly>();
    database.add<Test_Goodbye>();
    database.add<Test_Program>();
    database.add<Test_FullLine>();
    database.add<Test_Lost>();
    database.add<Test_WhyNot>();
    database.add<Test_Settings>();
}



}
}
