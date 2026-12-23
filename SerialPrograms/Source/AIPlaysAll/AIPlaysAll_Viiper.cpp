/*  AIPlaysAll VIIPER: a controller without hardware
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cmath>
#include <mutex>
#include <optional>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Concurrency/ConditionVariable.h"
#include "Common/Cpp/Concurrency/Mutex.h"
#include "Common/Cpp/Concurrency/ThreadPool.h"
#include "Common/Cpp/Json/JsonArray.h"
#include "Common/Cpp/Json/JsonObject.h"
#include "Common/Cpp/Json/JsonValue.h"
#include "Common/Cpp/Sockets/ClientSocket.h"
#include "AIPlaysAll_Viiper.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace Viiper{

using namespace NintendoSwitch;


const std::vector<PadInfo>& all_pads(){
    static const std::vector<PadInfo> PADS{
        {Pad::XBOX_360,     "xbox360",      "Xbox 360 controller"},
        {Pad::DUALSHOCK_4,  "dualshock4",   "DualShock 4"},
    };
    return PADS;
}
const PadInfo& pad_info(Pad pad){
    for (const PadInfo& info : all_pads()){
        if (info.pad == pad){
            return info;
        }
    }
    return all_pads()[0];
}
Pad pad_with_slug(const std::string& slug){
    for (const PadInfo& info : all_pads()){
        if (slug == info.slug){
            return info.pad;
        }
    }
    return Pad::XBOX_360;
}



//  ---- the packets

namespace{

void add_16(std::vector<uint8_t>& packet, uint32_t value){
    packet.push_back((uint8_t)(value & 0xff));
    packet.push_back((uint8_t)((value >> 8) & 0xff));
}
void add_32(std::vector<uint8_t>& packet, uint32_t value){
    add_16(packet, value & 0xffff);
    add_16(packet, value >> 16);
}

//  -1.0 to 1.0 as a whole number, with "largest" for 1.0 and one more below
//  zero, as both controllers have it (127 and -128).
int32_t stick(double value, int32_t largest){
    value = std::clamp(value, -1.0, 1.0);
    return (int32_t)std::lround(value * (value < 0 ? largest + 1.0 : largest));
}

struct ButtonBit{
    Button button;
    uint32_t bit;
};

template <size_t COUNT>
uint32_t bits_of(const ButtonBit (&table)[COUNT], Button buttons){
    uint32_t bits = 0;
    for (const ButtonBit& entry : table){
        if ((buttons & entry.button) != BUTTON_NONE){
            bits |= entry.bit;
        }
    }
    return bits;
}

//  The D-pad of both has the same bits: up 1, down 2, left 4, right 8. A
//  program holds it down as the D-pad, or as the buttons of a left Joy-Con.
uint32_t dpad_bits(const SwitchControllerState& state){
    const SplitDpad dpad = convert_unified_to_split_dpad(state.dpad);
    auto held = [&](Button button){
        return (state.buttons & button) != BUTTON_NONE;
    };
    return
        (dpad.up    || held(BUTTON_UP)    ? 1 : 0) |
        (dpad.down  || held(BUTTON_DOWN)  ? 2 : 0) |
        (dpad.left  || held(BUTTON_LEFT)  ? 4 : 0) |
        (dpad.right || held(BUTTON_RIGHT) ? 8 : 0);
}

//  docs/devices/xbox360.md: 20 bytes. Up is above zero on the sticks.
std::vector<uint8_t> xbox_360_packet(const SwitchControllerState& state){
    static constexpr ButtonBit BUTTONS[] = {
        {BUTTON_PLUS,   0x0010},    //  START
        {BUTTON_MINUS,  0x0020},    //  BACK
        {BUTTON_LCLICK, 0x0040},
        {BUTTON_RCLICK, 0x0080},
        {BUTTON_L,      0x0100},    //  LB
        {BUTTON_R,      0x0200},    //  RB
        {BUTTON_HOME,   0x0400},    //  The Xbox button
        {BUTTON_B,      0x1000},    //  A
        {BUTTON_A,      0x2000},    //  B
        {BUTTON_Y,      0x4000},    //  X
        {BUTTON_X,      0x8000},    //  Y
    };
    std::vector<uint8_t> packet;
    packet.reserve(20);
    add_32(packet, bits_of(BUTTONS, state.buttons) | dpad_bits(state));
    packet.push_back((state.buttons & BUTTON_ZL) != BUTTON_NONE ? 255 : 0);
    packet.push_back((state.buttons & BUTTON_ZR) != BUTTON_NONE ? 255 : 0);
    add_16(packet, (uint32_t)stick(state.left_joystick.x, 32767));
    add_16(packet, (uint32_t)stick(state.left_joystick.y, 32767));
    add_16(packet, (uint32_t)stick(state.right_joystick.x, 32767));
    add_16(packet, (uint32_t)stick(state.right_joystick.y, 32767));
    packet.resize(20, 0);           //  Reserved.
    return packet;
}

//  docs/devices/dualshock4.md: 31 bytes. Up is below zero on the sticks.
std::vector<uint8_t> dualshock_4_packet(const SwitchControllerState& state){
    static constexpr ButtonBit BUTTONS[] = {
        {BUTTON_HOME,       0x0001},    //  PS
        {BUTTON_CAPTURE,    0x0002},    //  The touchpad, pressed
        {BUTTON_Y,          0x0010},    //  SQUARE
        {BUTTON_B,          0x0020},    //  CROSS
        {BUTTON_A,          0x0040},    //  CIRCLE
        {BUTTON_X,          0x0080},    //  TRIANGLE
        {BUTTON_L,          0x0100},    //  L1
        {BUTTON_R,          0x0200},    //  R1
        {BUTTON_ZL,         0x0400},    //  L2
        {BUTTON_ZR,         0x0800},    //  R2
        {BUTTON_MINUS,      0x1000},    //  SHARE
        {BUTTON_PLUS,       0x2000},    //  OPTIONS
        {BUTTON_LCLICK,     0x4000},    //  L3
        {BUTTON_RCLICK,     0x8000},    //  R3
    };
    //  The touchpad is 1920 by 942: a press of it is a finger in the middle.
    const bool touch = (state.buttons & BUTTON_CAPTURE) != BUTTON_NONE;

    std::vector<uint8_t> packet;
    packet.reserve(31);
    packet.push_back((uint8_t)stick(state.left_joystick.x, 127));
    packet.push_back((uint8_t)stick(-state.left_joystick.y, 127));
    packet.push_back((uint8_t)stick(state.right_joystick.x, 127));
    packet.push_back((uint8_t)stick(-state.right_joystick.y, 127));
    add_16(packet, bits_of(BUTTONS, state.buttons));
    packet.push_back((uint8_t)dpad_bits(state));
    packet.push_back((state.buttons & BUTTON_ZL) != BUTTON_NONE ? 255 : 0);
    packet.push_back((state.buttons & BUTTON_ZR) != BUTTON_NONE ? 255 : 0);
    add_16(packet, touch ? 960 : 0);
    add_16(packet, touch ? 471 : 0);
    packet.push_back(touch ? 1 : 0);
    packet.resize(packet.size() + 5, 0);    //  No second finger.
    packet.resize(packet.size() + 6, 0);    //  It does not turn.
    add_16(packet, 0);
    add_16(packet, 0);
    add_16(packet, (uint32_t)-8192);        //  It lies flat: gravity points down.
    return packet;
}

}

std::vector<uint8_t> make_packet(Pad pad, const SwitchControllerState& state){
    return pad == Pad::DUALSHOCK_4
        ? dualshock_4_packet(state)
        : xbox_360_packet(state);
}



//  ---- the connection

namespace{

//  A connection to this computer is there at once, or refused. (Windows tries
//  three times before it says so: two seconds.)
constexpr std::chrono::milliseconds ASK_TIMEOUT(2000);
//  Adding a controller waits for the driver.
constexpr std::chrono::milliseconds ADD_TIMEOUT(15000);
//  The page of a program closes while it waits for this.
constexpr std::chrono::milliseconds REMOVE_TIMEOUT(500);
constexpr std::chrono::milliseconds SEND_TIMEOUT(200);

//  How long a wait goes on before it looks at its Cancellable again.
constexpr std::chrono::milliseconds CANCEL_CHECK(20);

//  VIIPER's answers are a line of a few hundred bytes.
constexpr size_t MAX_ANSWER = 65536;

}

//  One connection: the first line that came in on it, and whether it is still
//  there. (On the connection of a controller come its rumble packets, which
//  nobody reads.)
class Line final : private AbstractClientSocket::Listener{
public:
    explicit Line(ThreadPool& thread_pool){
        m_socket.emplace(thread_pool);
        m_socket->add_listener(*this);
    }
    ~Line(){
        //  With its thread: nothing is heard after this.
        m_socket.reset();
    }

    Outcome connect(Cancellable* cancellable, uint16_t port, std::chrono::milliseconds timeout){
        m_socket->connect("127.0.0.1", port);
        std::unique_lock<Mutex> lg(m_lock);
        if (!wait_for(lg, cancellable, timeout, [this]{ return m_connect_error.has_value(); })){
            return {Problem::NOT_RUNNING, "no connection in time"};
        }
        if (!m_connect_error->empty()){
            return {Problem::NOT_RUNNING, *m_connect_error};
        }
        return {};
    }
    bool send(const void* data, size_t bytes, std::chrono::milliseconds timeout){
        return m_socket->send(data, bytes, timeout) == bytes;
    }
    bool send_question(const std::string& question, std::chrono::milliseconds timeout){
        //  With the zero byte at the end of the text.
        return send(question.c_str(), question.size() + 1, timeout);
    }

    //  The first line that came in. Empty: none in time.
    std::string wait_for_line(Cancellable* cancellable, std::chrono::milliseconds timeout){
        std::unique_lock<Mutex> lg(m_lock);
        wait_for(lg, cancellable, timeout, [this]{
            return m_received.find('\n') != std::string::npos || m_closed.has_value();
        });
        return first_line();
    }

    bool is_open() const{
        return m_socket->state() == AbstractClientSocket::State::CONNECTED;
    }
    std::string why_closed() const{
        std::lock_guard<Mutex> lg(m_lock);
        return m_closed.value_or("");
    }

private:
    template <typename Predicate>
    bool wait_for(
        std::unique_lock<Mutex>& lock, Cancellable* cancellable,
        std::chrono::milliseconds timeout, Predicate done
    ){
        const auto deadline = std::chrono::steady_clock::now() + timeout;
        while (!m_cv.wait_for(lock, CANCEL_CHECK, done)){
            if (cancellable != nullptr){
                cancellable->throw_if_cancelled();
            }
            if (std::chrono::steady_clock::now() >= deadline){
                return false;
            }
        }
        return true;
    }

    std::string first_line() const{
        std::string line = m_received.substr(0, m_received.find('\n'));
        while (!line.empty() && (line.back() == '\r' || line.back() == '\0')){
            line.pop_back();
        }
        return line;
    }

    virtual void on_connect_finished(const std::string& error_message) override{
        std::lock_guard<Mutex> lg(m_lock);
        m_connect_error = error_message;
        m_cv.notify_all();
    }
    virtual void on_receive_data(const void* data, size_t bytes) override{
        std::lock_guard<Mutex> lg(m_lock);
        m_received.append((const char*)data, std::min(bytes, MAX_ANSWER - m_received.size()));
        m_cv.notify_all();
    }
    virtual void on_disconnect(const std::string& error_message) override{
        std::lock_guard<Mutex> lg(m_lock);
        m_closed = error_message;
        m_cv.notify_all();
    }

private:
    mutable Mutex m_lock;
    ConditionVariable m_cv;
    std::optional<std::string> m_connect_error;
    std::optional<std::string> m_closed;
    std::string m_received;

    //  There until the end.
    std::optional<ClientSocket> m_socket;
};


namespace{

//  An answer as an object. Nothing if it is not one.
std::optional<JsonObject> as_object(const std::string& text){
    try{
        JsonValue value = parse_json(text);
        JsonObject* object = value.to_object();
        if (object != nullptr){
            return std::move(*object);
        }
    }catch (Exception&){
    }
    return std::nullopt;
}

//  An error is an object with "status", "title" and "detail".
Outcome checked(std::string answer){
    std::optional<JsonObject> object = as_object(answer);
    if (!object){
        return {Problem::REFUSED, answer.substr(0, 200)};
    }
    if (object->get_integer_default("status") >= 400){
        std::string detail = object->get_string_default("detail");
        return {Problem::REFUSED, detail.empty() ? object->get_string_default("title") : detail};
    }
    return {Problem::NONE, std::move(answer)};
}

}


Outcome ask(
    ThreadPool& thread_pool, Cancellable* cancellable,
    uint16_t port, const std::string& question, std::chrono::milliseconds timeout
){
    Line line(thread_pool);
    Outcome connected = line.connect(cancellable, port, timeout);
    if (!connected.ok()){
        return connected;
    }
    if (!line.send_question(question, SEND_TIMEOUT)){
        return {Problem::LOST, line.why_closed()};
    }
    std::string answer = line.wait_for_line(cancellable, timeout);
    if (answer.empty()){
        const std::string why = line.why_closed();
        return {Problem::LOST, why.empty() ? "no answer in time" : why};
    }
    return checked(std::move(answer));
}

Outcome find_viiper(ThreadPool& thread_pool, Cancellable* cancellable, uint16_t port){
    Outcome outcome = ask(thread_pool, cancellable, port, "ping", ASK_TIMEOUT);
    if (outcome.problem == Problem::NOT_RUNNING){
        return outcome;
    }
    //  Whatever else happened: somebody listens there, who is not VIIPER.
    std::optional<JsonObject> object = outcome.ok() ? as_object(outcome.text) : std::nullopt;
    if (!object || object->get_string_default("server") != "VIIPER"){
        return {Problem::NOT_VIIPER, outcome.text.substr(0, 200)};
    }
    return {Problem::NONE, object->get_string_default("version")};
}



VirtualPad::VirtualPad(ThreadPool& thread_pool, Pad pad, uint16_t port)
    : m_thread_pool(thread_pool)
    , m_pad(pad)
    , m_port(port)
{}
VirtualPad::~VirtualPad(){
    const bool lost = m_line && !m_line->is_open();
    m_line.reset();
    if (m_device.empty() || lost){
        return;
    }
    //  VIIPER takes it away by itself after a while, but the game should see
    //  it go now. The bus stays: another controller may be on it.
    try{
        ask(m_thread_pool, nullptr, m_port, m_bus + "/remove " + m_device, REMOVE_TIMEOUT);
    }catch (...){}
}

Outcome VirtualPad::open(Cancellable* cancellable){
    Outcome outcome = find_viiper(m_thread_pool, cancellable, m_port);
    if (!outcome.ok()){
        return outcome;
    }
    m_version = outcome.text;

    //  The first bus there is, or a new one.
    int64_t bus = 0;
    outcome = ask(m_thread_pool, cancellable, m_port, "bus/list", ASK_TIMEOUT);
    if (outcome.ok()){
        std::optional<JsonObject> object = as_object(outcome.text);
        const JsonArray* buses = object ? object->get_array("buses") : nullptr;
        if (buses != nullptr && buses->size() > 0){
            bus = (*buses)[0].to_integer_default();
        }
    }
    if (bus <= 0){
        outcome = ask(m_thread_pool, cancellable, m_port, "bus/create", ASK_TIMEOUT);
        if (!outcome.ok()){
            return outcome;
        }
        std::optional<JsonObject> object = as_object(outcome.text);
        bus = object ? object->get_integer_default("busId") : 0;
        if (bus <= 0){
            return {Problem::REFUSED, outcome.text};
        }
    }
    m_bus = "bus/" + std::to_string(bus);

    //  The controller. VIIPER hands it to the driver of this computer before
    //  it answers.
    outcome = ask(
        m_thread_pool, cancellable, m_port,
        m_bus + "/add {\"type\":\"" + pad_info(m_pad).slug + "\"}",
        ADD_TIMEOUT
    );
    if (outcome.problem == Problem::REFUSED && outcome.text.find("auto-attach") != std::string::npos){
        return {Problem::NO_DRIVER, outcome.text};
    }
    if (!outcome.ok()){
        return outcome;
    }
    {
        std::optional<JsonObject> object = as_object(outcome.text);
        m_device = object ? object->get_string_default("devId") : "";
        if (m_device.empty()){
            return {Problem::REFUSED, outcome.text};
        }
    }

    //  Its connection. VIIPER does not answer on it, unless it says no.
    m_line = std::make_unique<Line>(m_thread_pool);
    outcome = m_line->connect(cancellable, m_port, ASK_TIMEOUT);
    if (!outcome.ok()){
        return outcome;
    }
    if (!m_line->send_question(m_bus + "/" + m_device, SEND_TIMEOUT) || !send(make_packet(m_pad, {}))){
        return {Problem::LOST, why_lost()};
    }
    return {Problem::NONE, m_version};
}

bool VirtualPad::is_open() const{
    return m_line && m_line->is_open();
}
bool VirtualPad::send(const std::vector<uint8_t>& packet){
    //  Half a packet would shift all that come after it.
    return m_line && m_line->send(packet.data(), packet.size(), SEND_TIMEOUT);
}
std::string VirtualPad::why_lost() const{
    return m_line ? m_line->why_closed() : "";
}



}
}
}
