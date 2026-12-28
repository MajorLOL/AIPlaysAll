/*  AIPlaysAll Switch Pi: what goes over the network
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <format>
#include <mutex>
#include <sstream>
#include <vector>
#include <QByteArray>
#include <QCryptographicHash>
#include <QMessageAuthenticationCode>
#include <QSettings>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/Concurrency/ThreadPool.h"
#include "Controllers/JoystickTools.h"
#include "NintendoSwitch/Controllers/NintendoSwitch_ControllerButtons.h"
#include "NintendoSwitch/Controllers/NintendoSwitch_ControllerWithScheduler.h"
#include "AIPlaysAll_Language.h"
#include "AIPlaysAll_OldSettings.h"
#include "AIPlaysAll_SwitchPi.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace SwitchPi{

using namespace NintendoSwitch;

namespace{

constexpr const char* NAME = "aiplaysall-switch-pi";

//  The Pi is in the same house. One that is off does not say so.
constexpr std::chrono::milliseconds CONNECT_TIMEOUT(5000);
//  A wrong token takes the Pi a second, to slow down who guesses.
constexpr std::chrono::milliseconds ANSWER_TIMEOUT(4000);
constexpr std::chrono::milliseconds SEND_TIMEOUT(1000);
//  How long a wait goes on before it looks at its Cancellable again.
constexpr std::chrono::milliseconds CANCEL_CHECK(20);
//  No line of the Pi comes close to this.
constexpr size_t MAX_LINE = 1000;

std::vector<std::string> words_of(const std::string& line){
    std::istringstream stream(line);
    std::vector<std::string> words;
    std::string word;
    while (stream >> word){
        words.emplace_back(std::move(word));
    }
    return words;
}
//  Digits only, and not too many of them.
std::optional<uint64_t> read_number(const std::string& text){
    if (text.empty() || text.size() > 18 || text.find_first_not_of("0123456789") != std::string::npos){
        return std::nullopt;
    }
    return std::stoull(text);
}

}


std::string Address::to_string() const{
    return ip + ":" + std::to_string(port);
}
std::optional<Address> read_address(const std::string& text){
    std::string ip = QString::fromStdString(text).trimmed().toStdString();
    Address address;
    const size_t colon = ip.find(':');
    if (colon != std::string::npos){
        const std::optional<uint64_t> port = read_number(ip.substr(colon + 1));
        if (!port || *port == 0 || *port > 65535){
            return std::nullopt;
        }
        address.port = (uint16_t)*port;
        ip.resize(colon);
    }
    size_t parts = 0;
    size_t start = 0;
    while (true){
        const size_t dot = std::min(ip.find('.', start), ip.size());
        const std::optional<uint64_t> part = read_number(ip.substr(start, dot - start));
        if (!part || *part > 255){
            return std::nullopt;
        }
        address.ip += (parts == 0 ? "" : ".") + std::to_string(*part);
        parts++;
        if (dot == ip.size()){
            break;
        }
        start = dot + 1;
    }
    if (parts != 4){
        return std::nullopt;
    }
    return address;
}



//  ---- the token

std::string plain_token(const std::string& token){
    QString plain;
    for (const QChar ch : QString::fromStdString(token).toLower()){
        if (!ch.isSpace() && ch != '-'){
            plain += ch;
        }
    }
    return plain.toStdString();
}
std::string proof(const std::string& token, const std::string& nonce){
    return QMessageAuthenticationCode::hash(
        QByteArray::fromStdString(std::string(NAME) + " " + nonce),
        QByteArray::fromStdString(plain_token(token)),
        QCryptographicHash::Sha256
    ).toHex().toStdString();
}

std::string kept_token(const Address& address){
    const QSettings settings(QString::fromStdString(settings_store("SwitchPi")), QSettings::IniFormat);
    const QString last = settings.value("token/last").toString();
    return settings.value("token/" + QString::fromStdString(address.ip), last).toString().toStdString();
}
void keep_token(const Address& address, const std::string& token){
    QSettings settings(QString::fromStdString(settings_store("SwitchPi")), QSettings::IniFormat);
    const QString text = QString::fromStdString(token).trimmed();
    settings.setValue("token/" + QString::fromStdString(address.ip), text);
    settings.setValue("token/last", text);
}



//  ---- the states

PadState pad_state(const SwitchControllerState& state){
    //  The Pi's bits (SwitchPi/README.md) are those of our own buttons, up to
    //  the four of the d-pad.
    static_assert(BUTTON_Y == 0x1 && BUTTON_CAPTURE == 0x2000);
    static_assert(BUTTON_UP == 0x10000 && BUTTON_RIGHT == 0x20000 && BUTTON_DOWN == 0x40000 && BUTTON_LEFT == 0x80000);
    //  A Pro Controller of the first Switch has no GL, GR and C, and no SL and SR.
    constexpr uint32_t ON_A_PRO_CONTROLLER = 0xf3fff;

    PadState pad;
    pad.buttons = (uint32_t)state.buttons & ON_A_PRO_CONTROLLER;
    const SplitDpad dpad = convert_unified_to_split_dpad(state.dpad);
    if (dpad.up)    pad.buttons |= BUTTON_UP;
    if (dpad.right) pad.buttons |= BUTTON_RIGHT;
    if (dpad.down)  pad.buttons |= BUTTON_DOWN;
    if (dpad.left)  pad.buttons |= BUTTON_LEFT;

    //  The edge is 32767 on both sides.
    const auto stick = [](const JoystickPosition& position, int16_t& x, int16_t& y){
        double fx = position.x;
        double fy = position.y;
        JoystickTools::clip_magnitude(fx, fy);
        x = std::max<int16_t>(JoystickTools::linear_float_to_s16(fx), -32767);
        y = std::max<int16_t>(JoystickTools::linear_float_to_s16(fy), -32767);
    };
    stick(state.left_joystick, pad.left_x, pad.left_y);
    stick(state.right_joystick, pad.right_x, pad.right_y);
    return pad;
}

std::string state_line(bool now, uint64_t seq, std::chrono::milliseconds duration, const PadState& state){
    return std::format(
        "{} {} {} {:x} {} {} {} {}",
        now ? "NOW" : "STATE", seq, (int64_t)duration.count(), state.buttons,
        state.left_x, state.left_y, state.right_x, state.right_y
    );
}



//  ---- in words

ProblemText problem_text(const Outcome& outcome, const Address& address){
    const QString where = QString::fromStdString(address.to_string());
    switch (outcome.problem){
    case Problem::NONE:
        break;
    case Problem::ADDRESS:
        return {
            tr_ui("Type the address of the Raspberry Pi in numbers."),
            tr_ui("On the Pi, hostname -I shows it."),
        };
    case Problem::NO_TOKEN:
        return {
            tr_ui("Type the token of the Raspberry Pi."),
            tr_ui("The installation on the Pi shows it at its end."),
        };
    case Problem::NOT_FOUND:
        return {
            tr_ui("No answer from a Raspberry Pi at %1.").arg(where),
            tr_ui("Is the Pi on, and on the same network?"),
        };
    case Problem::NOT_THE_PI:
        return {
            tr_ui("Something answers at %1, but it is not SwitchPi.").arg(where),
            tr_ui("Check the address."),
        };
    case Problem::VERSION:
        return {
            tr_ui("The Raspberry Pi has another version of SwitchPi."),
            tr_ui("Install the newest SwitchPi on the Pi."),
        };
    case Problem::WRONG_TOKEN:
        return {
            tr_ui("The Raspberry Pi has another token."),
            tr_ui("Type it over again: the installation on the Pi shows it."),
        };
    case Problem::BUSY:
        return {
            tr_ui("Another program is playing on the Raspberry Pi."),
            tr_ui("Close the other program that uses it."),
        };
    case Problem::LOST:
        return {
            tr_ui("The Raspberry Pi is gone. Connecting again..."),
            QString(),
        };
    }
    return {};
}

ProblemText console_text(Console console){
    switch (console){
    case Console::STARTING:
        return {tr_ui("The Raspberry Pi is starting its controller..."), QString()};
    case Console::LOOKING:
        return {
            tr_ui("The Raspberry Pi waits for the Switch."),
            tr_ui("On the Switch, open Controllers and then Change Grip/Order."),
        };
    case Console::CALLING:
        return {
            tr_ui("The Raspberry Pi calls the Switch..."),
            tr_ui("The Switch has to be on and awake."),
        };
    case Console::CONNECTED:
        return {tr_ui("Raspberry Pi: connected to the Switch."), QString()};
    case Console::FAILED:
        return {
            tr_ui("The Pi has a problem with Bluetooth. Trying again..."),
            tr_ui("Its log says why: journalctl -u aiplaysall-switch-pi"),
        };
    }
    return {};
}



//  ---- the connection

Talk::Talk(ThreadPool& thread_pool){
    m_socket.emplace(thread_pool);
    m_socket->add_listener(*this);
}
Talk::~Talk(){
    //  With its thread: nothing is heard after this.
    m_socket.reset();
}

template <typename Predicate>
bool Talk::wait_for(
    std::unique_lock<Mutex>& lock, Cancellable* cancellable,
    std::chrono::milliseconds timeout, Predicate done
){
    const auto deadline = std::chrono::steady_clock::now() + timeout;
    while (true){
        if (cancellable != nullptr){
            cancellable->throw_if_cancelled();
        }
        if (done()){
            return true;
        }
        const auto left = deadline - std::chrono::steady_clock::now();
        if (left <= std::chrono::steady_clock::duration::zero()){
            return false;
        }
        m_cv.wait_for(lock, std::min<std::chrono::steady_clock::duration>(left, CANCEL_CHECK));
    }
}

Outcome Talk::login(Cancellable* cancellable, const Address& address, const std::string& token){
    m_socket->connect(address.ip, address.port);
    {
        std::unique_lock<Mutex> lg(m_lock);
        if (!wait_for(lg, cancellable, CONNECT_TIMEOUT, [this]{ return m_connect_error.has_value(); })){
            return {Problem::NOT_FOUND, "no connection in time"};
        }
        if (!m_connect_error->empty()){
            return {Problem::NOT_FOUND, *m_connect_error};
        }
    }

    //  HELLO aiplaysall-switch-pi 1 <nonce> <version>
    const std::string hello = next_line(cancellable, ANSWER_TIMEOUT).value_or("");
    const std::vector<std::string> words = words_of(hello);
    if (words.size() < 5 || words[0] != "HELLO" || words[1] != NAME){
        return {Problem::NOT_THE_PI, hello.empty() ? "it says nothing" : hello.substr(0, 100)};
    }
    if (words[2] != std::to_string(PROTOCOL)){
        return {Problem::VERSION, hello.substr(0, 100)};
    }
    m_version = words[4].substr(0, 20);

    if (plain_token(token).empty()){
        return {Problem::NO_TOKEN, "no token"};
    }
    if (!send(std::format("AUTH {} {}", PROTOCOL, proof(token, words[3])))){
        return {Problem::LOST, why_closed()};
    }
    const std::string answer = next_line(cancellable, ANSWER_TIMEOUT).value_or("");
    if (answer == "OK"){
        return {};
    }
    if (answer == "NO token"){
        return {Problem::WRONG_TOKEN, answer};
    }
    if (answer == "NO busy"){
        return {Problem::BUSY, answer};
    }
    if (answer == "NO version"){
        return {Problem::VERSION, answer};
    }
    return {Problem::LOST, answer.empty() ? "no answer to the token" : answer.substr(0, 100)};
}

bool Talk::send(const std::string& line){
    std::lock_guard<Mutex> lg(m_send_lock);
    if (!is_open()){
        return false;
    }
    const std::string data = line + "\n";
    if (m_socket->send(data.data(), data.size(), SEND_TIMEOUT) != data.size()){
        close("a line did not go out");
        return false;
    }
    return true;
}
void Talk::say_goodbye(std::chrono::milliseconds timeout){
    if (!send("BYE")){
        return;
    }
    std::unique_lock<Mutex> lg(m_lock);
    wait_for(lg, nullptr, timeout, [this]{ return m_closed.has_value(); });
}
std::optional<std::string> Talk::next_line(Cancellable* cancellable, std::chrono::milliseconds timeout){
    std::unique_lock<Mutex> lg(m_lock);
    wait_for(lg, cancellable, timeout, [this]{ return !m_lines.empty() || m_closed; });
    if (m_lines.empty()){
        return std::nullopt;
    }
    std::string line = std::move(m_lines.front());
    m_lines.pop_front();
    return line;
}
bool Talk::is_open() const{
    std::lock_guard<Mutex> lg(m_lock);
    return m_connect_error && m_connect_error->empty() && !m_closed;
}
std::string Talk::why_closed() const{
    std::lock_guard<Mutex> lg(m_lock);
    return m_closed.value_or("");
}
void Talk::close(const std::string& why){
    {
        std::lock_guard<Mutex> lg(m_lock);
        if (!m_closed){
            m_closed = why;
        }
    }
    m_cv.notify_all();
    m_socket->close();
}

void Talk::on_connect_finished(const std::string& error_message){
    {
        std::lock_guard<Mutex> lg(m_lock);
        m_connect_error = error_message;
    }
    m_cv.notify_all();
}
void Talk::on_receive_data(const void* data, size_t bytes){
    {
        std::lock_guard<Mutex> lg(m_lock);
        m_received.append((const char*)data, bytes);
        size_t start = 0;
        size_t end = 0;
        while ((end = m_received.find('\n', start)) != std::string::npos){
            std::string line = m_received.substr(start, end - start);
            if (!line.empty() && line.back() == '\r'){
                line.pop_back();
            }
            m_lines.emplace_back(std::move(line));
            start = end + 1;
        }
        m_received.erase(0, start);
        //  Whoever sends this is not the Pi: do not keep all of it.
        if (m_received.size() > MAX_LINE){
            m_received.resize(MAX_LINE);
        }
        while (m_lines.size() > MAX_LINE){
            m_lines.pop_front();
        }
    }
    m_cv.notify_all();
}
void Talk::on_disconnect(const std::string& error_message){
    {
        std::lock_guard<Mutex> lg(m_lock);
        if (!m_closed){
            m_closed = error_message;
        }
    }
    m_cv.notify_all();
}


std::optional<Console> read_console(const std::string& line){
    const std::vector<std::string> words = words_of(line);
    if (words.size() < 2 || words[0] != "CONSOLE"){
        return std::nullopt;
    }
    if (words[1] == "looking"){
        return Console::LOOKING;
    }
    if (words[1] == "calling"){
        return Console::CALLING;
    }
    if (words[1] == "connected"){
        return Console::CONNECTED;
    }
    if (words[1] == "failed"){
        return Console::FAILED;
    }
    return Console::STARTING;
}
std::optional<uint64_t> read_done(const std::string& line){
    return line.starts_with("DONE ") ? read_number(line.substr(5)) : std::nullopt;
}


Answer ask(ThreadPool& thread_pool, Cancellable* cancellable, const Address& address, const std::string& token){
    Answer answer;
    Talk talk(thread_pool);
    answer.outcome = talk.login(cancellable, address, token);
    answer.version = talk.version();
    if (answer.outcome.ok()){
        //  The Pi says this at once.
        const std::optional<std::string> line = talk.next_line(cancellable, ANSWER_TIMEOUT);
        answer.console = read_console(line.value_or("")).value_or(Console::STARTING);
        talk.say_goodbye();
    }
    return answer;
}


}
}
}
