/*  AIPlaysAll Nintendo 3DS: reads the memory of a game, through Luma3DS
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Luma3DS has a debugger in its Rosalina menu (L, DOWN and SELECT, then Debugger
 *  options, "Enable debugger"): a server for GDB on TCP port 4000 to 4002 of the
 *  3DS. This is a small client for it that does three things: it lists what runs on
 *  the 3DS, gets into a game, and reads its memory. It writes nothing.
 *
 *  The protocol is that of the GDB manual ("Remote Serial Protocol"). Nothing else
 *  is needed for it: no NTR, no capture card, and it works on every 3DS and 2DS.
 *
 *  Reading while the game runs is tried first (an older 2DS with Luma3DS 13.5 did it, 2
 *  January 2027); if it does not go, the game is held for each reading, and the time
 *  that takes is left out of the clock.
 *
 *  Experimental: tried on one 2DS.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_3DSMemory_H
#define PokemonAutomation_AIPlaysAll_3DSMemory_H

#include <stddef.h>
#include <stdint.h>
#include <memory>
#include <string>
#include <vector>
#include <QByteArray>
#include <QString>
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"

namespace PokemonAutomation{
    class CancellableScope;
    class Logger;
namespace AIPlaysAll{
namespace ThreeDS{


constexpr int DEBUGGER_PORT = 4000;
//  It has three of them, for a client each.
constexpr int DEBUGGER_PORTS = 3;

struct Process{
    uint32_t pid = 0;
    std::string name;
};

//  ---- What goes over the network (pure, for the unit tests)

//  "$" + text + "#" + its checksum.
QByteArray debugger_packet(const QByteArray& text);
//  Takes the first whole packet out of "received" (and what is before it): its text,
//  with what was escaped put back. False: none is whole yet.
bool take_debugger_packet(QByteArray& received, QByteArray& text);
//  The processes in the answer of Luma3DS (XML).
std::vector<Process> processes_of(const QByteArray& xml);
//  Why no port of the debugger let the program in. "anybody": something at that address
//  said at least no. Else nothing there answers at all, which asks for something else.
std::string no_way_in_text(const std::string& host, const std::string& reasons, bool anybody);


class Debugger{
public:
    //  All of this works in the thread of the program that calls it.
    Debugger(Logger& logger, QString host, int first_port = DEBUGGER_PORT);
    //  Lets the game go.
    ~Debugger();

    //  False: error() says why.
    bool connect(CancellableScope& scope);
    bool connected() const;
    const std::string& error() const{ return m_error; }

    //  For the report: what Luma3DS says about itself.
    std::string luma_version(CancellableScope& scope);
    std::vector<Process> processes(CancellableScope& scope);

    //  Into a process, which goes on running. False: error() says why.
    bool attach(CancellableScope& scope, uint32_t pid);
    bool attached() const{ return m_attached; }
    void detach();

    //  At most 512 bytes. "ms": when it was read, on the clock of game_ms(). False:
    //  error() says why; when attached() is false after it, the process is gone.
    bool read(CancellableScope& scope, uint32_t address, size_t size, std::vector<uint8_t>& bytes, double& ms);

    //  Lets Luma3DS look for "what" itself (qSearch:memory). "found": the first place, or 0
    //  when it is not in there. False: it could not look.
    bool search(CancellableScope& scope, uint32_t address, uint32_t length, const QByteArray& what, uint32_t& found);

    //  Milliseconds in which the game ran: a clock that stands still while it is
    //  held.
    double game_ms() const;

    //  The game has to be held for a reading.
    bool holds_the_game() const{ return m_holds; }

private:
    void write(const QByteArray& bytes);
    bool receive(CancellableScope* scope, QByteArray& text, int msec);
    //  Sends it, and waits for an answer that is not about something else.
    bool ask(CancellableScope* scope, const QByteArray& text, QByteArray& answer, int msec);
    //  What Luma3DS says by itself. True: it was that.
    bool about_the_process(const QByteArray& text);
    //  Takes in what it said since the last question.
    void hear();
    std::string document(CancellableScope& scope, const char* name);
    bool read_once(CancellableScope& scope, uint32_t address, size_t size, std::vector<uint8_t>& bytes, double& ms, bool& refused);
    bool hold(CancellableScope& scope);
    void go_on();
    void fail(const std::string& why);
    //  The same, and closes the connection.
    void give_up(const std::string& why);

private:
    struct Socket;

    Logger& m_logger;
    const QString m_host;
    const int m_first_port;
    std::unique_ptr<Socket> m_socket;
    QByteArray m_received;
    std::string m_error;
    bool m_acknowledge = true;
    bool m_attached = false;
    bool m_running = false;
    bool m_holding = false;         //  it was asked to hold it
    bool m_stopped = false;         //  it said by itself that it stopped
    bool m_holds = false;
    bool m_read_running = false;    //  a reading while it ran has worked
    double m_held_ms = 0;
    double m_held_since = 0;
    double m_asked_to_hold = 0;
};


//  Whether the debugger is turned on at "host", with one connection that is over at
//  once. False as well while a Debugger of this program is connecting there.
bool debugger_is_on(const QString& host, int msec, int first_port = DEBUGGER_PORT);
//  How long ago a Debugger of this program read the memory of a game (-1: never).
int64_t since_memory_read_ms();


void add_tests_ThreeDSMemory(UnitTestDatabase& database);


}
}
}
#endif
