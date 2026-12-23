/*  AIPlaysAll Virtual Pad Tests
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The virtual controller against a made-up VIIPER on this computer: what is
 *  asked, which packets come in, and what happens when something is wrong. No
 *  VIIPER, driver or game is needed. A busy computer may be slow: every wait
 *  in here ends as soon as it can, and has a lot of time before it fails.
 *
 */

#include <algorithm>
#include <chrono>
#include <format>
#include <functional>
#include <map>
#include <optional>
#include <random>
#include <string>
#include <thread>
#include <vector>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Concurrency/AsyncTask.h"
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
#include "Controllers/ControllerOption.h"
#include "Controllers/ControllerSession.h"
#include "AIPlaysAll_Language.h"
#include "AIPlaysAll_StatePlayer.h"
#include "AIPlaysAll_Viiper.h"
#include "AIPlaysAll_VirtualPad.h"

namespace PokemonAutomation{
namespace AIPlaysAll{

using namespace NintendoSwitch;

namespace{

#ifdef _WIN32
using ServerSocket = ServerSocket_WinSocket;
#else
using ServerSocket = ServerSocket_POSIX;
#endif

using Packet = std::vector<uint8_t>;
using std::chrono::milliseconds;
using std::chrono::seconds;

//  How long a test waits for something that should come at once.
constexpr seconds PATIENCE(20);
//  A state that lasts longer than any test: it only ends when it is made to.
constexpr std::chrono::minutes ENDLESS(10);


ThreadPool& thread_pool(){
    return GlobalThreadPools::unlimited_realtime();
}

std::string hex(const Packet& packet){
    std::string text;
    for (uint8_t byte : packet){
        text += std::format("{}{:02x}", text.empty() ? "" : " ", byte);
    }
    return "[" + text + "]";
}
std::string hex(const std::vector<Packet>& packets){
    std::string text;
    for (const Packet& packet : packets){
        text += (text.empty() ? "" : ", ") + hex(packet);
    }
    return text.empty() ? "nothing" : text;
}
std::string joined(const std::vector<std::string>& lines){
    std::string text;
    for (const std::string& line : lines){
        text += (text.empty() ? "<" : ", <") + line + ">";
    }
    return text.empty() ? "nothing" : text;
}



//  ---- the packets

SwitchControllerState holding(Button buttons, DpadPosition dpad = DPAD_NONE){
    SwitchControllerState state;
    state.buttons = buttons;
    state.dpad = dpad;
    return state;
}
SwitchControllerState sticks(JoystickPosition left, JoystickPosition right){
    SwitchControllerState state;
    state.left_joystick = left;
    state.right_joystick = right;
    return state;
}

//  Bytes of a packet that are something else than in the packet with nothing
//  held down: from the first number on.
struct Bytes{
    size_t at;
    Packet bytes;
};
struct PacketCase{
    std::string name;
    SwitchControllerState state;
    std::vector<Bytes> xbox_360;
    std::vector<Bytes> dualshock_4;
};

class Test_Packets : public UnitTest{
public:
    Test_Packets()
        : UnitTest("AIPlaysAll::VirtualPad - packets")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        //  Nothing held down: zeros, and the DualShock 4 lies flat (gravity).
        const Packet xbox_360(20, 0);
        Packet dualshock_4(31, 0);
        dualshock_4[30] = 0xe0;

        const std::vector<PacketCase> cases{
            {"nothing", {}, {}, {}},
            //  By their place, not by their letter.
            {"B", holding(BUTTON_B), {{0, {0x00, 0x10}}}, {{4, {0x20}}}},
            {"A", holding(BUTTON_A), {{0, {0x00, 0x20}}}, {{4, {0x40}}}},
            {"Y", holding(BUTTON_Y), {{0, {0x00, 0x40}}}, {{4, {0x10}}}},
            {"X", holding(BUTTON_X), {{0, {0x00, 0x80}}}, {{4, {0x80}}}},
            {"L", holding(BUTTON_L), {{0, {0x00, 0x01}}}, {{4, {0x00, 0x01}}}},
            {"R", holding(BUTTON_R), {{0, {0x00, 0x02}}}, {{4, {0x00, 0x02}}}},
            //  The triggers: a button too on the DualShock 4.
            {"ZL", holding(BUTTON_ZL), {{4, {255}}}, {{4, {0x00, 0x04}}, {7, {255}}}},
            {"ZR", holding(BUTTON_ZR), {{5, {255}}}, {{4, {0x00, 0x08}}, {8, {255}}}},
            {"MINUS", holding(BUTTON_MINUS), {{0, {0x20}}}, {{4, {0x00, 0x10}}}},
            {"PLUS", holding(BUTTON_PLUS), {{0, {0x10}}}, {{4, {0x00, 0x20}}}},
            {"LCLICK", holding(BUTTON_LCLICK), {{0, {0x40}}}, {{4, {0x00, 0x40}}}},
            {"RCLICK", holding(BUTTON_RCLICK), {{0, {0x80}}}, {{4, {0x00, 0x80}}}},
            {"HOME", holding(BUTTON_HOME), {{0, {0x00, 0x04}}}, {{4, {0x01}}}},
            //  A finger in the middle of the touchpad, and pressed.
            {"CAPTURE", holding(BUTTON_CAPTURE), {}, {{4, {0x02}}, {9, {0xc0, 0x03, 0xd7, 0x01, 1}}}},
            {"two buttons", holding(BUTTON_A | BUTTON_L), {{0, {0x00, 0x21}}}, {{4, {0x40, 0x01}}}},
            {"D-pad up", holding(BUTTON_NONE, DPAD_UP), {{0, {1}}}, {{6, {1}}}},
            {"D-pad down", holding(BUTTON_NONE, DPAD_DOWN), {{0, {2}}}, {{6, {2}}}},
            {"D-pad left", holding(BUTTON_NONE, DPAD_LEFT), {{0, {4}}}, {{6, {4}}}},
            {"D-pad right", holding(BUTTON_NONE, DPAD_RIGHT), {{0, {8}}}, {{6, {8}}}},
            {"D-pad up and right", holding(BUTTON_NONE, DPAD_UP_RIGHT), {{0, {9}}}, {{6, {9}}}},
            {"D-pad with a button", holding(BUTTON_B, DPAD_DOWN), {{0, {2, 0x10}}}, {{4, {0x20}}, {6, {2}}}},
            //  Up is above zero on the one, and below it on the other.
            {
                "sticks up and right",
                sticks({0, 1}, {1, 0}),
                {{8, {0xff, 0x7f}}, {10, {0xff, 0x7f}}},
                {{1, {0x80}}, {2, {0x7f}}},
            },
            {
                "sticks down and left",
                sticks({0, -1}, {-1, 0}),
                {{8, {0x00, 0x80}}, {10, {0x00, 0x80}}},
                {{1, {0x7f}}, {2, {0x80}}},
            },
            {
                "a stick half way",
                sticks({0.5, 0}, {}),
                {{6, {0x00, 0x40}}},
                {{0, {0x40}}},
            },
            {
                //  Not a position of a stick: it may not come out on the other side.
                "a stick too far",
                sticks({3, 0}, {0, -3}),
                {{6, {0xff, 0x7f}}, {12, {0x00, 0x80}}},
                {{0, {0x7f}}, {3, {0x7f}}},
            },
        };
        for (const PacketCase& test : cases){
            const std::string xbox = compare(xbox_360, test.xbox_360, Viiper::make_packet(Viiper::Pad::XBOX_360, test.state));
            if (!xbox.empty()){
                return test.name + ", Xbox 360: " + xbox;
            }
            const std::string dualshock = compare(dualshock_4, test.dualshock_4, Viiper::make_packet(Viiper::Pad::DUALSHOCK_4, test.state));
            if (!dualshock.empty()){
                return test.name + ", DualShock 4: " + dualshock;
            }
        }
        return true;
    }

private:
    static std::string compare(Packet expected, const std::vector<Bytes>& changes, const Packet& packet){
        for (const Bytes& change : changes){
            std::copy(change.bytes.begin(), change.bytes.end(), expected.begin() + change.at);
        }
        return packet == expected ? "" : hex(packet) + ", not " + hex(expected);
    }
};



//  ---- the player

//  What the player sent.
class Heard{
public:
    void add(const Packet& packet){
        std::lock_guard<Mutex> lg(m_lock);
        m_packets.emplace_back(packet);
        m_cv.notify_all();
    }
    std::vector<Packet> packets() const{
        std::lock_guard<Mutex> lg(m_lock);
        return m_packets;
    }
    bool wait_for(const Packet& last){
        std::unique_lock<Mutex> lg(m_lock);
        return m_cv.wait_for(lg, PATIENCE, [&]{ return !m_packets.empty() && m_packets.back() == last; });
    }

private:
    mutable Mutex m_lock;
    ConditionVariable m_cv;
    std::vector<Packet> m_packets;
};

const Packet NONE{0};
const Packet A{1};
const Packet B{2};
const Packet C{3};

class Signal{
public:
    void set(){
        std::lock_guard<Mutex> lg(m_lock);
        m_set = true;
        m_cv.notify_all();
    }
    bool wait(std::chrono::milliseconds timeout){
        std::unique_lock<Mutex> lg(m_lock);
        return m_cv.wait_for(lg, timeout, [this]{ return m_set; });
    }

private:
    Mutex m_lock;
    ConditionVariable m_cv;
    bool m_set = false;
};

//  A is playing, and there is no room for more. False if it does not start.
bool fill_the_line(StatePlayer& player, Heard& heard){
    for (size_t c = 0; c < StatePlayer::MAX_WAITING; c++){
        player.push(nullptr, A, ENDLESS);
    }
    if (!heard.wait_for(A)){
        return false;
    }
    player.push(nullptr, A, ENDLESS);
    return true;
}

class Test_Player : public UnitTest{
public:
    //  Returns what is wrong, if anything.
    using Body = std::function<std::string(StatePlayer& player, Heard& heard)>;

    //  "expected" is all that is heard, up to and with the end of the player.
    //  "gaps": it may let go in between, when a slow computer brings the next
    //  state too late. NONE does not count then.
    Test_Player(std::string name, std::vector<Packet> expected, Body body, bool gaps = false)
        : UnitTest("AIPlaysAll::VirtualPad - player - " + name)
        , m_expected(std::move(expected))
        , m_body(std::move(body))
        , m_gaps(gaps)
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Heard heard;
        std::string error;
        {
            StatePlayer player(thread_pool(), NONE, [&](const Packet& packet){ heard.add(packet); });
            error = m_body(player, heard);
        }
        if (!error.empty()){
            return error + " Heard: " + hex(heard.packets());
        }
        std::vector<Packet> packets = heard.packets();
        if (m_gaps){
            std::erase(packets, NONE);
            packets.erase(std::unique(packets.begin(), packets.end()), packets.end());
        }
        if (packets != m_expected){
            return "heard " + hex(heard.packets()) + ", not " + hex(m_expected);
        }
        return true;
    }

private:
    const std::vector<Packet> m_expected;
    const Body m_body;
    const bool m_gaps;
};

void add_player_tests(UnitTestDatabase& database){
    //  The same state twice is one that lasts longer: heard once.
    database.add<Test_Player>(
        "one after the other", std::vector<Packet>{A, B, NONE, C, NONE},
        [](StatePlayer& player, Heard&) -> std::string{
            const auto start = std::chrono::steady_clock::now();
            player.push(nullptr, A, milliseconds(20));
            player.push(nullptr, A, milliseconds(20));
            player.push(nullptr, B, milliseconds(20));
            player.push(nullptr, NONE, milliseconds(10));
            player.push(nullptr, C, milliseconds(0));       //  No time: not played.
            player.push(nullptr, C, milliseconds(20));
            player.wait_for_all(nullptr);
            if (std::chrono::steady_clock::now() - start < milliseconds(90)){
                return "Over before the states have lasted.";
            }
            return player.wait_until_released(PATIENCE) ? "" : "Not let go at the end.";
        }
    );
    database.add<Test_Player>(
        "more than fit in the line", std::vector<Packet>{A, B, A, B, A, B},
        [](StatePlayer& player, Heard&) -> std::string{
            for (size_t c = 0; c < 6 * StatePlayer::MAX_WAITING; c++){
                player.push(nullptr, c / StatePlayer::MAX_WAITING % 2 == 0 ? A : B, milliseconds(1));
            }
            player.wait_for_all(nullptr);
            return "";
        },
        true
    );
    database.add<Test_Player>(
        "cancel lets go at once", std::vector<Packet>{A, NONE, B, NONE},
        [](StatePlayer& player, Heard& heard) -> std::string{
            player.push(nullptr, A, ENDLESS);
            player.push(nullptr, C, ENDLESS);
            if (!heard.wait_for(A)){
                return "The first one did not start.";
            }
            player.cancel();
            if (!player.wait_until_released(PATIENCE)){
                return "Not let go.";
            }
            player.push(nullptr, B, milliseconds(10));
            player.wait_for_all(nullptr);
            return "";
        }
    );
    database.add<Test_Player>(
        "replace has no gap", std::vector<Packet>{A, B, C, NONE},
        [](StatePlayer& player, Heard& heard) -> std::string{
            player.push(nullptr, A, milliseconds(20));
            player.push(nullptr, B, ENDLESS);
            player.push(nullptr, A, ENDLESS);
            //  What was there goes on until the next one comes.
            player.replace_on_next();
            if (!heard.wait_for(B)){
                return "It did not go on.";
            }
            player.push(nullptr, C, milliseconds(10));
            player.wait_for_all(nullptr);
            return "";
        }
    );
    database.add<Test_Player>(
        "replace does not wait for a full line", std::vector<Packet>{A, C, NONE},
        [](StatePlayer& player, Heard& heard) -> std::string{
            if (!fill_the_line(player, heard)){
                return "The first one did not start.";
            }
            player.replace_on_next();
            player.push(nullptr, C, milliseconds(10));
            player.wait_for_all(nullptr);
            return "";
        }
    );
    //  A program that stops while its controller has a full line.
    database.add<Test_Player>(
        "stop does not wait for a full line", std::vector<Packet>{A, NONE},
        [](StatePlayer& player, Heard& heard) -> std::string{
            if (!fill_the_line(player, heard)){
                return "The first one did not start.";
            }
            CancellableHolder<CancellableScope> program;
            Signal ended;
            AsyncTask task = thread_pool().dispatch_now_blocking([&]{
                try{
                    player.push(&program, B, ENDLESS);
                }catch (OperationCancelledException&){
                    ended.set();
                }
            });
            program.cancel(nullptr);
            const bool ok = ended.wait(PATIENCE);
            player.cancel();
            return ok ? "" : "It goes on after the program has stopped.";
        }
    );
    database.add<Test_Player>(
        "cancel does not wait for a full line", std::vector<Packet>{A, NONE},
        [](StatePlayer& player, Heard& heard) -> std::string{
            if (!fill_the_line(player, heard)){
                return "The first one did not start.";
            }
            Signal ended;
            AsyncTask task = thread_pool().dispatch_now_blocking([&]{
                player.push(nullptr, NONE, ENDLESS);
                ended.set();
            });
            //  It should be waiting by then. If not, there is room when it comes.
            ended.wait(milliseconds(100));
            player.cancel();
            const bool ok = ended.wait(PATIENCE);
            player.cancel();
            return ok ? "" : "It still waits after everything was cancelled.";
        }
    );
    database.add<Test_Player>(
        "lets go when it ends", std::vector<Packet>{A, NONE},
        [](StatePlayer& player, Heard& heard) -> std::string{
            player.push(nullptr, A, ENDLESS);
            return heard.wait_for(A) ? "" : "It did not start.";
        }
    );
}



//  ---- a made-up VIIPER

//  It keeps to VIIPER's documentation (docs/api/overview.md): a question is a
//  connection of its own with a zero byte after the text, and "bus/1/2" is the
//  connection of controller 2 on bus 1.
class FakeViiper final : private AbstractServerSocket::Listener{
public:
    explicit FakeViiper(bool has_bus = true)
        : m_has_bus(has_bus)
        , m_server(thread_pool())
    {
        m_server.add_listener(*this);
    }
    ~FakeViiper(){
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

    //  From now on, what it says to a question that starts like this. Without
    //  an answer it says nothing, and keeps the connection open.
    void answer_with(const std::string& start, std::optional<std::string> answer){
        std::lock_guard<Mutex> lg(m_lock);
        m_answers[start] = std::move(answer);
    }

    //  Ends the connections of the controllers, like a VIIPER that stops.
    void drop_controllers(){
        std::vector<AbstractServerSocket::ConnectionPtr> connections;
        {
            std::lock_guard<Mutex> lg(m_lock);
            for (const Controller& controller : m_controllers){
                connections.emplace_back(controller.connection);
            }
        }
        for (const AbstractServerSocket::ConnectionPtr& connection : connections){
            connection->close();
        }
    }

    //  Every question, the names of the controllers' connections with them.
    std::vector<std::string> questions() const{
        std::lock_guard<Mutex> lg(m_lock);
        return m_questions;
    }
    bool wait_for_question(const std::string& question){
        std::unique_lock<Mutex> lg(m_lock);
        return m_cv.wait_for(lg, PATIENCE, [&]{
            return std::find(m_questions.begin(), m_questions.end(), question) != m_questions.end();
        });
    }
    //  Empty: exactly these questions, in this order. Else what is different.
    std::string check_questions(const std::vector<std::string>& expected){
        std::unique_lock<Mutex> lg(m_lock);
        m_cv.wait_for(lg, PATIENCE, [&]{ return m_questions.size() >= expected.size(); });
        return m_questions == expected ? "" : "asked " + joined(m_questions) + ", not " + joined(expected);
    }
    size_t packet_count(size_t controller) const{
        std::lock_guard<Mutex> lg(m_lock);
        return packets(controller).size();
    }
    //  The same for the packets of a controller, by the order of connecting.
    std::string check_packets(size_t controller, const std::vector<Packet>& expected){
        std::unique_lock<Mutex> lg(m_lock);
        m_cv.wait_for(lg, PATIENCE, [&]{ return packets(controller).size() >= expected.size(); });
        return packets(controller) == expected ? "" : "sent " + hex(packets(controller)) + ", not " + hex(expected);
    }

private:
    struct Controller{
        AbstractServerSocket::ConnectionPtr connection;
        size_t packet_size;
        Packet bytes;
    };

    //  Half a packet at the end is one too.
    std::vector<Packet> packets(size_t controller) const{
        std::vector<Packet> packets;
        if (controller < m_controllers.size()){
            const Controller& from = m_controllers[controller];
            for (size_t c = 0; c < from.bytes.size(); c += from.packet_size){
                packets.emplace_back(
                    from.bytes.begin() + c,
                    from.bytes.begin() + std::min(c + from.packet_size, from.bytes.size())
                );
            }
        }
        return packets;
    }

    //  Under the lock.
    std::optional<std::string> answer(const std::string& question){
        for (const auto& [start, answer] : m_answers){
            if (question.starts_with(start)){
                return answer;
            }
        }
        if (question == "ping"){
            return R"({"server":"VIIPER","version":"0.5.0"})";
        }
        if (question == "bus/list"){
            return m_has_bus ? R"({"buses":[1]})" : R"({"buses":[]})";
        }
        if (question == "bus/create" && !m_has_bus){
            m_has_bus = true;
            return R"({"busId":1})";
        }
        for (Viiper::Pad pad : {Viiper::Pad::XBOX_360, Viiper::Pad::DUALSHOCK_4}){
            const std::string type = Viiper::pad_info(pad).slug;
            if (question == "bus/1/add {\"type\":\"" + type + "\"}"){
                m_devices.emplace_back(Viiper::make_packet(pad, {}).size());
                return std::format(R"({{"busId":1,"devId":"{}","type":"{}"}})", m_devices.size(), type);
            }
        }
        for (size_t c = 1; c <= m_devices.size(); c++){
            if (question == std::format("bus/1/remove {}", c)){
                return std::format(R"({{"busId":1,"devId":"{}"}})", c);
            }
        }
        return R"({"status":404,"title":"Not Found","detail":"unknown"})";
    }

    virtual void on_listen_finished(const std::string& error_message) override{
        std::lock_guard<Mutex> lg(m_lock);
        m_listen_error = error_message;
        m_cv.notify_all();
    }
    virtual void on_receive_data(AbstractServerSocket::ConnectionPtr connection, const void* data, size_t bytes) override{
        std::optional<std::string> reply;
        {
            std::lock_guard<Mutex> lg(m_lock);
            const uint8_t* begin = (const uint8_t*)data;
            const uint8_t* end = begin + bytes;
            for (Controller& controller : m_controllers){
                if (controller.connection == connection){
                    controller.bytes.insert(controller.bytes.end(), begin, end);
                    m_cv.notify_all();
                    return;
                }
            }

            std::string& text = m_texts[connection];
            const uint8_t* zero = std::find(begin, end, (uint8_t)0);
            text.append(begin, zero);
            if (zero == end){
                return;
            }
            m_questions.emplace_back(text);
            for (size_t c = 1; c <= m_devices.size(); c++){
                if (text == std::format("bus/1/{}", c)){
                    //  What comes after the zero byte are packets already.
                    m_controllers.emplace_back(Controller{connection, m_devices[c - 1], Packet(zero + 1, end)});
                    m_cv.notify_all();
                    return;
                }
            }
            reply = answer(text);
            m_cv.notify_all();
        }
        if (reply){
            *reply += "\n";
            connection->send(reply->data(), reply->size());
            connection->close();
        }
    }

private:
    mutable Mutex m_lock;
    ConditionVariable m_cv;
    uint16_t m_port = 0;
    std::optional<std::string> m_listen_error;

    bool m_has_bus;
    std::map<std::string, std::optional<std::string>> m_answers;
    //  The size of the packets of each controller that was added.
    std::vector<size_t> m_devices;

    std::map<AbstractServerSocket::ConnectionPtr, std::string> m_texts;
    std::vector<std::string> m_questions;
    std::vector<Controller> m_controllers;

    //  Last: gone first, with its threads, which use the rest.
    ServerSocket m_server;
};

//  A port where nobody listens. (Somebody else could take it in the meantime,
//  but not one of our tests: they take another one then.)
std::optional<uint16_t> free_port(){
    FakeViiper viiper;
    if (!viiper.start()){
        return std::nullopt;
    }
    return viiper.port();
}

constexpr const char* NO_PORT = "No port is free on this computer.";



//  ---- our side of the connection

class Test_Open : public UnitTest{
public:
    Test_Open(Viiper::Pad pad, bool has_bus)
        : UnitTest(std::format(
            "AIPlaysAll::VirtualPad - VIIPER - {}, {}",
            Viiper::pad_info(pad).name, has_bus ? "on the bus that is there" : "on a new bus"
        ))
        , m_pad(pad)
        , m_has_bus(has_bus)
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        FakeViiper viiper(m_has_bus);
        if (!viiper.start()){
            return NO_PORT;
        }
        const Packet released = Viiper::make_packet(m_pad, {});
        const Packet held = Viiper::make_packet(m_pad, holding(BUTTON_A, DPAD_UP));
        {
            Viiper::VirtualPad pad(thread_pool(), m_pad, viiper.port());
            const Viiper::Outcome outcome = pad.open(nullptr);
            if (!outcome.ok()){
                return "not opened: " + outcome.text;
            }
            if (pad.version() != "0.5.0" || !pad.is_open()){
                return "opened, but the version is \"" + pad.version() + "\" or it is not open";
            }
            if (!pad.send(held) || !pad.send(released)){
                return "could not send: " + pad.why_lost();
            }
            //  Nothing is held down until the first packet of a program.
            const std::string error = viiper.check_packets(0, {released, held, released});
            if (!error.empty()){
                return error;
            }
        }
        std::vector<std::string> expected{"ping", "bus/list"};
        if (!m_has_bus){
            expected.emplace_back("bus/create");
        }
        expected.emplace_back(std::format("bus/1/add {{\"type\":\"{}\"}}", Viiper::pad_info(m_pad).slug));
        expected.emplace_back("bus/1/1");
        expected.emplace_back("bus/1/remove 1");
        const std::string error = viiper.check_questions(expected);
        if (!error.empty()){
            return error;
        }
        return true;
    }

private:
    const Viiper::Pad m_pad;
    const bool m_has_bus;
};


struct ProblemCase{
    std::string name;
    //  What the made-up VIIPER says to a question that starts like this.
    std::string question;
    std::string answer;

    Viiper::Problem problem;
    std::string text;
};

class Test_Problem : public UnitTest{
public:
    explicit Test_Problem(ProblemCase test_case)
        : UnitTest("AIPlaysAll::VirtualPad - VIIPER - " + test_case.name)
        , m_case(std::move(test_case))
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        FakeViiper viiper;
        if (!viiper.start()){
            return NO_PORT;
        }
        viiper.answer_with(m_case.question, m_case.answer);
        {
            Viiper::VirtualPad pad(thread_pool(), Viiper::Pad::XBOX_360, viiper.port());
            const Viiper::Outcome outcome = pad.open(nullptr);
            if (outcome.problem != m_case.problem || outcome.text != m_case.text){
                return std::format("problem {}: {}", (int)outcome.problem, outcome.text);
            }
            if (pad.is_open() || pad.send(Viiper::make_packet(Viiper::Pad::XBOX_360, {}))){
                return "there is a problem, but it is open";
            }
        }
        for (const std::string& question : viiper.questions()){
            if (question.find("/remove") != std::string::npos){
                return "asked to remove what is not there: " + question;
            }
        }
        return true;
    }

private:
    const ProblemCase m_case;
};

class Test_NoAnswer : public UnitTest{
public:
    Test_NoAnswer()
        : UnitTest("AIPlaysAll::VirtualPad - VIIPER - nobody there, or no answer")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        const std::optional<uint16_t> port = free_port();
        if (!port){
            return NO_PORT;
        }
        const Viiper::Outcome nobody = Viiper::find_viiper(thread_pool(), nullptr, *port);
        if (nobody.problem != Viiper::Problem::NOT_RUNNING){
            return std::format("nobody there: problem {}: {}", (int)nobody.problem, nobody.text);
        }

        FakeViiper viiper;
        if (!viiper.start()){
            return NO_PORT;
        }
        viiper.answer_with("ping", std::nullopt);
        const Viiper::Outcome silent = Viiper::ask(thread_pool(), nullptr, viiper.port(), "ping", milliseconds(200));
        //  On a very slow computer there is no connection yet either.
        if (silent.problem != Viiper::Problem::LOST && silent.problem != Viiper::Problem::NOT_RUNNING){
            return std::format("no answer: problem {}: {}", (int)silent.problem, silent.text);
        }

        CancellableHolder<CancellableScope> closed;
        closed.cancel(nullptr);
        try{
            Viiper::ask(thread_pool(), &closed, viiper.port(), "ping", std::chrono::minutes(10));
            return "It waits for an answer after it was cancelled.";
        }catch (OperationCancelledException&){}
        return true;
    }
};

void add_viiper_tests(UnitTestDatabase& database){
    for (Viiper::Pad pad : {Viiper::Pad::XBOX_360, Viiper::Pad::DUALSHOCK_4}){
        for (bool has_bus : {true, false}){
            database.add<Test_Open>(pad, has_bus);
        }
    }
    const ProblemCase CASES[] = {
        {
            "another program, a web server", "ping",
            "HTTP/1.1 400 Bad Request\r\nContent-Length: 0\r\n\r\n",
            Viiper::Problem::NOT_VIIPER, "HTTP/1.1 400 Bad Request",
        },
        {
            "another program that speaks JSON", "ping",
            R"({"server":"something else","version":"1"})",
            Viiper::Problem::NOT_VIIPER, R"({"server":"something else","version":"1"})",
        },
        {
            "no driver", "bus/1/add",
            R"({"status":409,"title":"Conflict","detail":"Failed to auto-attach device: no driver"})",
            Viiper::Problem::NO_DRIVER, "Failed to auto-attach device: no driver",
        },
        {
            "a controller it does not know", "bus/1/add",
            R"({"status":400,"title":"Bad Request","detail":"unknown device type: xbox360"})",
            Viiper::Problem::REFUSED, "unknown device type: xbox360",
        },
        {
            "an answer without a controller", "bus/1/add",
            R"({"busId":1})",
            Viiper::Problem::REFUSED, R"({"busId":1})",
        },
        {
            "no bus", "bus/list",
            R"({"status":500,"title":"Internal Server Error"})",
            //  It makes one then, which the made-up one refuses: it has a bus.
            Viiper::Problem::REFUSED, "unknown",
        },
    };
    for (const ProblemCase& test_case : CASES){
        database.add<Test_Problem>(test_case);
    }
    database.add<Test_NoAnswer>();
}



//  ---- the controller in the program

template <typename Predicate>
bool wait_until_true(Predicate predicate){
    const auto deadline = std::chrono::steady_clock::now() + PATIENCE;
    while (!predicate()){
        if (std::chrono::steady_clock::now() > deadline){
            return false;
        }
        std::this_thread::sleep_for(milliseconds(10));
    }
    return true;
}

class Test_ComesLater : public UnitTest{
public:
    Test_ComesLater()
        : UnitTest("AIPlaysAll::VirtualPad - connection - VIIPER starts later")
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        const std::optional<uint16_t> port = free_port();
        if (!port){
            return NO_PORT;
        }
        VirtualPad_Connection connection(logger, Viiper::Pad::XBOX_360, *port);
        if (!wait_until_true([&]{ return connection.status() == ControllerConnection::Status::FAILED_TO_CONNECT; })){
            return "It does not say that VIIPER does not run.";
        }
        const std::string text = connection.raw_status_text();
        if (!text.starts_with(tr_ui("VIIPER does not run on this computer.").toStdString()) || connection.is_open()){
            return "VIIPER does not run, but it says: " + text;
        }
        FakeViiper viiper;
        if (!viiper.start(*port)){
            return UnitTestResult(UnitTestResult::SKIPPED, "Another program took the port.");
        }
        if (!wait_until_true([&]{ return connection.is_ready() && connection.is_open(); })){
            return "VIIPER runs now, but it says: " + connection.raw_status_text();
        }
        return true;
    }
};

class Test_Lost : public UnitTest{
public:
    Test_Lost()
        : UnitTest("AIPlaysAll::VirtualPad - connection - lost and back")
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        FakeViiper viiper;
        if (!viiper.start()){
            return NO_PORT;
        }
        const Packet released = Viiper::make_packet(Viiper::Pad::XBOX_360, {});
        const Packet held = Viiper::make_packet(Viiper::Pad::XBOX_360, holding(BUTTON_B));
        {
            VirtualPad_Connection connection(logger, Viiper::Pad::XBOX_360, viiper.port());
            if (!wait_until_true([&]{ return connection.is_ready() && connection.is_open(); })){
                return "not connected: " + connection.raw_status_text();
            }
            connection.send(held);
            std::string error = viiper.check_packets(0, {released, held});
            if (!error.empty()){
                return error;
            }
            //  A new controller, which holds down what the old one did.
            viiper.drop_controllers();
            error = viiper.check_packets(1, {released, held});
            if (!error.empty()){
                return "after it was lost: " + error;
            }
            if (!wait_until_true([&]{ return connection.is_open(); })){
                return "not connected again: " + connection.raw_status_text();
            }
        }
        const std::string add = "bus/1/add {\"type\":\"xbox360\"}";
        const std::string error = viiper.check_questions({
            "ping", "bus/list", add, "bus/1/1",
            //  VIIPER takes the lost one away by itself.
            "ping", "bus/list", add, "bus/1/2", "bus/1/remove 2",
        });
        if (!error.empty()){
            return error;
        }
        return true;
    }
};

class Test_CloseEarly : public UnitTest{
public:
    Test_CloseEarly()
        : UnitTest("AIPlaysAll::VirtualPad - connection - closed before VIIPER answers")
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        FakeViiper viiper;
        if (!viiper.start()){
            return NO_PORT;
        }
        //  VIIPER has 15 seconds for this one, because of the driver.
        viiper.answer_with("bus/1/add", std::nullopt);
        std::chrono::steady_clock::time_point start;
        {
            VirtualPad_Connection connection(logger, Viiper::Pad::XBOX_360, viiper.port());
            if (!viiper.wait_for_question("bus/1/add {\"type\":\"xbox360\"}")){
                return "asked only " + joined(viiper.questions());
            }
            start = std::chrono::steady_clock::now();
        }
        if (std::chrono::steady_clock::now() - start > seconds(10)){
            return "The page of the program can not close before VIIPER answers.";
        }
        return true;
    }
};


//  "Virtual controller", with VIIPER on another port. (Not the usual one: the
//  computer that runs this test may have a real VIIPER.)
class DescriptorAtPort final : public UiState<DescriptorAtPort, ControllerDescriptor>{
public:
    explicit DescriptorAtPort(uint16_t port)
        : UiState<DescriptorAtPort, ControllerDescriptor>(ControllerInterface::VirtualPad)
        , m_port(port)
    {}
    virtual bool operator==(const ControllerDescriptor& x) const override{ return this == &x; }
    virtual std::string display_name() const override{ return m_real.display_name(); }
    virtual JsonValue to_json() const override{ return JsonValue(); }
    virtual void load_json(const JsonValue&) override{}
    virtual std::unique_ptr<ControllerConnection> open_connection(Logger& logger) const override{
        return std::make_unique<VirtualPad_Connection>(logger, m_real.pad(), m_port);
    }
    virtual std::unique_ptr<AbstractController> make_controller(
        Logger& logger, ControllerConnection& connection, ControllerType type
    ) const override{
        return m_real.make_controller(logger, connection, type);
    }

private:
    const VirtualPad_Descriptor m_real{Viiper::Pad::DUALSHOCK_4};
    const uint16_t m_port;
};

class Test_Program : public UnitTest{
public:
    Test_Program()
        : UnitTest("AIPlaysAll::VirtualPad - a program plays on it")
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        FakeViiper viiper;
        if (!viiper.start()){
            return NO_PORT;
        }
        ControllerOption option(true);
        option.set_descriptor(std::make_shared<DescriptorAtPort>(viiper.port()));
        ControllerSession session(logger, option, std::nullopt);
        session.wait_for_connection(scope, PATIENCE);
        if (session.controller() == nullptr){
            return "No controller: " + session.why_no_controller();
        }
        if (!session.why_no_controller().empty()){
            return "It is connected, but there is a reason why not: " + session.why_no_controller();
        }

        const auto packet = [](const SwitchControllerState& state){
            return Viiper::make_packet(Viiper::Pad::DUALSHOCK_4, state);
        };
        ProController& controller = session.controller()->cast_with_exception<ProController>();
        controller.issue_buttons(&scope, milliseconds(60), milliseconds(30), milliseconds(30), BUTTON_A);
        //  Two at once: the stick goes on while the button is let go.
        controller.issue_left_joystick(&scope, milliseconds(0), milliseconds(90), milliseconds(0), {0, 1});
        controller.issue_buttons(&scope, milliseconds(90), milliseconds(30), milliseconds(30), BUTTON_B);
        controller.wait_for_all(&scope);

        SwitchControllerState both = sticks({0, 1}, {});
        both.buttons = BUTTON_B;
        std::string error = viiper.check_packets(0, {
            packet({}),
            packet(holding(BUTTON_A)), packet({}),
            packet(both), packet(sticks({0, 1}, {})), packet({}),
        });
        if (!error.empty()){
            return error;
        }

        //  A stop in the middle of a long press.
        controller.issue_buttons(&scope, std::chrono::minutes(10), std::chrono::minutes(10), milliseconds(0), BUTTON_X);
        controller.issue_barrier(&scope);
        if (!wait_until_true([&]{ return viiper.packet_count(0) == 7; })){
            return "The button is not pressed.";
        }
        if (!controller.cancel_all_and_wait(PATIENCE)){
            return "The button is not let go.";
        }
        error = viiper.check_packets(0, {
            packet({}),
            packet(holding(BUTTON_A)), packet({}),
            packet(both), packet(sticks({0, 1}, {})), packet({}),
            packet(holding(BUTTON_X)), packet({}),
        });
        if (!error.empty()){
            return error;
        }

        //  VIIPER stops: the program hears about it at its next button.
        viiper.answer_with("ping", "gone");
        viiper.drop_controllers();
        if (!wait_until_true([&]{ return !controller.is_ready(); })){
            return "The controller is gone, but it says that it is ready.";
        }
        try{
            controller.issue_buttons(&scope, milliseconds(60), milliseconds(30), milliseconds(30), BUTTON_A);
            controller.wait_for_all(&scope);
            return "The controller is gone, and the program does not hear about it.";
        }catch (InvalidConnectionStateException&){}
        return true;
    }
};

class Test_WhyNot : public UnitTest{
public:
    Test_WhyNot()
        : UnitTest("AIPlaysAll::VirtualPad - why there is none")
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        const std::optional<uint16_t> port = free_port();
        if (!port){
            return NO_PORT;
        }
        ControllerOption option(true);
        option.set_descriptor(std::make_shared<DescriptorAtPort>(*port));
        ControllerSession session(logger, option, std::nullopt);
        session.wait_for_connection(scope, PATIENCE);
        const std::string why = session.why_no_controller();
        for (const std::string& part : {
            std::string("no virtual controller (DualShock 4)"),
            tr_ui("VIIPER does not run on this computer.").toStdString(),
        }){
            if (why.find(part) == std::string::npos){
                return "Not \"" + part + "\" but: " + why;
            }
        }
        return true;
    }
};

class Test_Settings : public UnitTest{
public:
    Test_Settings()
        : UnitTest("AIPlaysAll::VirtualPad - the settings keep it")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        for (const Viiper::PadInfo& info : Viiper::all_pads()){
            ControllerOption saved(true);
            saved.set_descriptor(std::make_shared<VirtualPad_Descriptor>(info.pad));
            ControllerOption loaded(true);
            loaded.load_json(saved.to_json());
            if (!(*loaded.descriptor() == *saved.descriptor())){
                return std::string(info.name) + " comes back as " + loaded.descriptor()->display_name();
            }
        }
        //  A controller of a later version.
        VirtualPad_Descriptor unknown(Viiper::Pad::DUALSHOCK_4);
        unknown.load_json(JsonValue("something-new"));
        if (unknown.pad() != Viiper::Pad::XBOX_360){
            return "An unknown controller is not the Xbox 360 controller.";
        }
        return true;
    }
};


}


void add_tests_VirtualPad(UnitTestDatabase& database){
    database.add<Test_Packets>();
    add_player_tests(database);
    add_viiper_tests(database);
    database.add<Test_ComesLater>();
    database.add<Test_Lost>();
    database.add<Test_CloseEarly>();
    database.add<Test_Program>();
    database.add<Test_WhyNot>();
    database.add<Test_Settings>();
}



}
}
