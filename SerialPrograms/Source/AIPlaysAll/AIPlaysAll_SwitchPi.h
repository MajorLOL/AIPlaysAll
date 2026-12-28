/*  AIPlaysAll Switch Pi: what goes over the network
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  A Raspberry Pi as the controller of a Switch, instead of a board
 *  (experimental). On the Pi runs SwitchPi/aiplaysall_switch_pi.py: to the
 *  Switch it is a Pro Controller over Bluetooth, which is the work of NXBT or
 *  NUXBT. This is the program's side of the connection to it.
 *
 *  Lines of text over TCP; SwitchPi/README.md has all of them. Each state is
 *  the whole controller and for how long, and the Pi keeps the time: the
 *  network only has to be faster than the buttons, not steady. The token never
 *  goes over the network, only a proof of it that is worth nothing the next
 *  time.
 *
 *  The controller itself: AIPlaysAll_SwitchPiController.h.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_SwitchPi_H
#define PokemonAutomation_AIPlaysAll_SwitchPi_H

#include <stdint.h>
#include <chrono>
#include <deque>
#include <optional>
#include <string>
#include <QString>
#include "Common/Cpp/Concurrency/ConditionVariable.h"
#include "Common/Cpp/Concurrency/Mutex.h"
#include "Common/Cpp/Sockets/ClientSocket.h"

namespace PokemonAutomation{

class Cancellable;
class ThreadPool;
class UnitTestDatabase;

namespace NintendoSwitch{
    struct SwitchControllerState;
}

namespace AIPlaysAll{
namespace SwitchPi{


//  Both are also in aiplaysall_switch_pi.py.
constexpr int PROTOCOL = 1;
constexpr uint16_t DEFAULT_PORT = 51220;


struct Address{
    std::string ip;     //  In numbers: the sockets do not look up names.
    uint16_t port = DEFAULT_PORT;

    bool operator==(const Address&) const = default;
    std::string to_string() const;
};
//  "192.168.1.90", or with a port behind it. Nothing: it is something else.
std::optional<Address> read_address(const std::string& text);


//  ---- the token

//  Without how it was written: capitals, dashes and spaces.
std::string plain_token(const std::string& token);
//  What is sent instead of the token. "nonce" is what the Pi said this time.
std::string proof(const std::string& token, const std::string& nonce);

//  The token is kept once for each Pi, in the user's settings of this program
//  and not in those of each game, which go along with a report of a problem.
//  An address without a token of its own gets the last one that was kept: the
//  address of a Pi changes sometimes.
std::string kept_token(const Address& address);
void keep_token(const Address& address, const std::string& token);


//  ---- the states

//  The whole controller, as the Pi reads it. Up and right are positive.
struct PadState{
    uint32_t buttons = 0;
    int16_t left_x = 0;
    int16_t left_y = 0;
    int16_t right_x = 0;
    int16_t right_y = 0;

    bool operator==(const PadState&) const = default;
};
PadState pad_state(const NintendoSwitch::SwitchControllerState& state);

//  "now": instead of all that the Pi still has, and without a gap.
std::string state_line(bool now, uint64_t seq, std::chrono::milliseconds duration, const PadState& state);


//  ---- the connection

//  How it goes between the Pi and the Switch.
enum class Console{
    STARTING,
    LOOKING,    //  It waits for a Switch: open "Change Grip/Order".
    CALLING,    //  It calls the Switch that it knows.
    CONNECTED,
    FAILED,     //  It tries again by itself.
};

enum class Problem{
    NONE,
    ADDRESS,        //  Not an address.
    NO_TOKEN,       //  None was typed.
    NOT_FOUND,      //  Nobody answers there.
    NOT_THE_PI,     //  Somebody does, who is not the program on the Pi.
    VERSION,        //  The two programs are too far apart.
    WRONG_TOKEN,
    BUSY,           //  Another program plays on it.
    LOST,           //  It was connected.
};
struct Outcome{
    Problem problem = Problem::NONE;
    std::string text;   //  What was said, for the log.

    bool ok() const{ return problem == Problem::NONE; }
};

//  In words for the user: what it is, and what to do about it.
struct ProblemText{
    QString what;
    QString advice;
};
ProblemText problem_text(const Outcome& outcome, const Address& address);
//  The same for how it goes with the Switch.
ProblemText console_text(Console console);


//  One connection to the Pi. Lines may go out from any thread.
class Talk final : private AbstractClientSocket::Listener{
public:
    //  A Pi that is there needs a few milliseconds. One that is just gone does
    //  not hold up the page that closes for long.
    static constexpr std::chrono::milliseconds GOODBYE_TIMEOUT{500};

public:
    explicit Talk(ThreadPool& thread_pool);
    ~Talk();

    //  Connects, and shows that it knows the token. Throws
    //  OperationCancelledException.
    Outcome login(Cancellable* cancellable, const Address& address, const std::string& token);
    //  The version of the program on the Pi, after that.
    const std::string& version() const{ return m_version; }

    //  False: it did not go out. (The connection is closed then: half a line
    //  would spoil the next one.)
    bool send(const std::string& line);
    //  The end: says so, and waits until the Pi closes the connection, but not
    //  longer than this. It has let go of everything then, and is free for the
    //  next one. (Do not close at once instead: an answer that still comes in
    //  breaks the connection off then, and the Pi may never read the goodbye.)
    void say_goodbye(std::chrono::milliseconds timeout = GOODBYE_TIMEOUT);

    //  The next line that came in. Nothing: none in that time, or it is over.
    std::optional<std::string> next_line(Cancellable* cancellable, std::chrono::milliseconds timeout);
    bool is_open() const;
    std::string why_closed() const;

private:
    virtual void on_connect_finished(const std::string& error_message) override;
    virtual void on_receive_data(const void* data, size_t bytes) override;
    virtual void on_disconnect(const std::string& error_message) override;

    template <typename Predicate>
    bool wait_for(
        std::unique_lock<Mutex>& lock, Cancellable* cancellable,
        std::chrono::milliseconds timeout, Predicate done
    );
    void close(const std::string& why);

private:
    std::string m_version;

    Mutex m_send_lock;

    mutable Mutex m_lock;
    ConditionVariable m_cv;
    std::optional<std::string> m_connect_error;
    std::optional<std::string> m_closed;
    std::string m_received;
    std::deque<std::string> m_lines;

    //  There until the end.
    std::optional<ClientSocket> m_socket;
};

//  "CONSOLE looking". Nothing: another line.
std::optional<Console> read_console(const std::string& line);
//  "DONE 12": this one and all before it are over.
std::optional<uint64_t> read_done(const std::string& line);


//  Asks the Pi once how it goes. For the setup.
struct Answer{
    Outcome outcome;
    std::string version;
    Console console = Console::STARTING;
};
Answer ask(ThreadPool& thread_pool, Cancellable* cancellable, const Address& address, const std::string& token);


}

//  Against a made-up Pi (AIPlaysAll_SwitchPi_Tests.cpp).
void add_tests_SwitchPi(UnitTestDatabase& database);

}
}
#endif
