/*  AIPlaysAll Pokemon Showdown: a WebSocket
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  A small client for WebSockets (RFC 6455): text messages, pings, messages in
 *  parts and the goodbye. The builds have Qt's Network module and not its
 *  WebSockets module.
 *
 *  The connection belongs to the thread that made it, and every wait ends
 *  within a tenth of a second when its scope is cancelled.
 *
 *  No Qt in this header.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_Showdown_WebSocket_H
#define PokemonAutomation_AIPlaysAll_Showdown_WebSocket_H

#include <stddef.h>
#include <stdint.h>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>

namespace PokemonAutomation{
    class CancellableScope;
namespace AIPlaysAll{
namespace Showdown{


//  The connection could not be made, or was lost: why, for the user.
class ConnectionLost : public std::runtime_error{
public:
    using std::runtime_error::runtime_error;
};


//  ---- Without a connection (also for the tests)

enum class WebSocketOpcode : uint8_t{
    CONTINUATION    = 0x0,
    TEXT            = 0x1,
    BINARY          = 0x2,
    CLOSE           = 0x8,
    PING            = 0x9,
    PONG            = 0xa,
};

//  What the server has to answer to "Sec-WebSocket-Key".
std::string websocket_accept_key(const std::string& key);

//  One frame. A client masks what it sends, a server does not.
std::string websocket_frame(WebSocketOpcode opcode, const std::string& payload, std::optional<uint32_t> mask, bool last = true);

struct WebSocketMessage{
    WebSocketOpcode opcode = WebSocketOpcode::TEXT;
    std::string payload;
};

//  Bytes in, whole messages out.
class WebSocketReader{
public:
    //  Longer messages are an error: the log of a long battle is some hundred KB.
    static constexpr size_t MAX_MESSAGE = 32 * 1024 * 1024;

    void add(const char* data, size_t bytes);
    //  Nothing: more bytes are needed. Throws ConnectionLost when the bytes are not a WebSocket's.
    std::optional<WebSocketMessage> next();

private:
    std::string m_bytes;
    size_t m_read = 0;
    //  A message in parts.
    std::optional<WebSocketMessage> m_parts;
};


//  ---- The connection

struct WebSocketAddress{
    std::string host;
    uint16_t port = 0;
    bool tls = false;
    std::string path;

    //  "wss://sim3.psim.us/showdown/websocket"
    std::string text() const;
};

class WebSocket{
public:
    WebSocket(CancellableScope& scope);
    ~WebSocket();
    WebSocket(const WebSocket&) = delete;
    void operator=(const WebSocket&) = delete;

    //  Throws ConnectionLost.
    void connect(const WebSocketAddress& address, int timeout_ms = 15000);
    bool connected() const;

    //  Throws ConnectionLost.
    void send(const std::string& text);

    //  The next text message. Nothing: none came within the time. Throws ConnectionLost.
    std::optional<std::string> receive(int wait_ms);

    //  Says goodbye, when there is somebody to say it to. Does not throw.
    void close() noexcept;

private:
    struct Data;
    std::unique_ptr<Data> m_data;
};


}
}
}
#endif
