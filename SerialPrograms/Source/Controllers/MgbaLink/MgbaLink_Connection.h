/*  MgbaLink Connection
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  One TCP connection to one "bridge.lua" running inside mGBA (MgbaLink v1,
 *  lab/mgba/PROTOCOL.md on the fork's agents branch). Every command is one
 *  line and gets exactly one reply line; commands from several threads are
 *  serialized. The bridge holds one client at a time, so the destructor
 *  says BYE, which also releases every key and grant it holds (unless the
 *  connection was aborted: then it only closes the socket, which the bridge
 *  treats the same way).
 *
 *  Qt-free. The socket's receive thread comes from the thread pool passed in.
 *
 */

#ifndef PokemonAutomation_Controllers_MgbaLink_Connection_H
#define PokemonAutomation_Controllers_MgbaLink_Connection_H

#include <stdint.h>
#include <atomic>
#include <chrono>
#include <deque>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>
#include "Common/Cpp/Concurrency/ConditionVariable.h"
#include "Common/Cpp/Concurrency/Mutex.h"
#include "Common/Cpp/Concurrency/ThreadPool.h"
#include "Common/Cpp/Logging/AbstractLogger.h"
#include "Common/Cpp/Sockets/ClientSocket.h"
#include "MgbaLink_Protocol.h"

namespace PokemonAutomation{
namespace MgbaLink{


//  A synchronous MgbaLink v1 client: open(), then one command at a time.
class Connection final : private AbstractClientSocket::Listener{
public:
    Connection(
        Logger& logger,
        ThreadPool& thread_pool,
        std::string host,
        uint16_t port,
        std::chrono::milliseconds timeout = std::chrono::seconds(5)
    );

    //  AIPlaysAll: to a bridge in this program (AIPlaysAll_MgbaBuiltIn), which
    //  takes each line and returns its reply at once. No socket. "name" is for
    //  the log.
    using LocalBridge = std::function<std::string(std::string_view line)>;
    Connection(
        Logger& logger,
        ThreadPool& thread_pool,
        std::string name,
        LocalBridge bridge
    );
    ~Connection();

    //  Connects and says "HELLO 1". Throws ConnectionException if the bridge
    //  cannot be reached, refuses the client ("ERR busy"), replies with
    //  anything but a v1 HELLO, or the connection is aborted. Call it once
    //  per object (a second call throws InternalProgramError); to reconnect,
    //  make a new Connection.
    HelloReply open();

    //  Sends "BYE" (best effort) and closes. Safe to call more than once.
    void close() noexcept;

    //  Ends the connection without waiting for the bridge: open() or a
    //  command in progress throws ConnectionException at once, as does every
    //  later one, and close() skips BYE. Safe to call from any thread.
    void abort() noexcept;

    //  Sends one command line and returns its reply line. Throws
    //  ConnectionException on a timeout, a lost connection or an "ERR" reply.
    std::string command(std::string_view line);

    //  "FRAME": the bridge writes the last finished frame as a PNG.
    //  AIPlaysAll: in the file "path" (UTF-8, may contain spaces) if one is
    //  given and the bridge knows that (bridge-0.3); the reply says where.
    FrameReply frame(std::string_view path = std::string_view());

    //  "KEYS <frame> <mask>": hold "mask" from "frame" on. Returns how many
    //  frames late the command arrived (0 = on time).
    uint64_t keys(uint64_t frame, uint16_t mask);

    //  AIPlaysAll: "READ": "bytes" bytes of GBA memory from "address", in
    //  as many commands as it takes (READ_MAX_BYTES each). Only reads.
    //  Throws ConnectionException like command(); a bridge older than 0.2
    //  answers "ERR unknown READ".
    std::vector<uint8_t> read_memory(uint32_t address, size_t bytes);

    //  AIPlaysAll: the bridge reads a bank of a Game Boy game by its number
    //  (banked_address(); bridge-0.4, and the built-in mGBA). An older one
    //  would read something else without a word.
    bool reads_banks() const{
        return m_reads_banks.load(std::memory_order_relaxed);
    }

private:
    virtual void on_connect_finished(const std::string& error_message) override;
    virtual void on_receive_data(const void* data, size_t bytes) override;
    virtual void on_disconnect(const std::string& error_message) override;

    void connect_socket();
    std::string wait_for_reply(std::string_view command_name);
    [[noreturn]] void fail(std::string message);

private:
    Logger& m_logger;
    const std::string m_host;
    const uint16_t m_port;
    const std::chrono::milliseconds m_timeout;
    const LocalBridge m_bridge;

    //  Held for a whole command: one request in flight at a time.
    Mutex m_command_lock;

    //  Guards everything below; the socket's receive thread writes it.
    Mutex m_lock;
    ConditionVariable m_cv;
    std::optional<std::string> m_connect_error;
    std::optional<std::string> m_disconnect_error;
    bool m_opened = false;
    bool m_aborted = false;
    bool m_said_bye = false;            //  To the local bridge.
    std::atomic<bool> m_reads_banks = false;
    LineSplitter m_splitter;
    std::deque<std::string> m_replies;

    //  Last member: destroyed first, which joins its receive thread before
    //  the state above goes away.
    ClientSocket m_socket;
};



}  // namespace MgbaLink
}  // namespace PokemonAutomation
#endif
