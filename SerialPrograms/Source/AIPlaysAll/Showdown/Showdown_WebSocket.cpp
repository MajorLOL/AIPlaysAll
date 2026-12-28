/*  AIPlaysAll Pokemon Showdown: a WebSocket
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <utility>
#include <QByteArray>
#include <QCryptographicHash>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QRandomGenerator>
#include <QSslError>
#include <QSslSocket>
#include <QString>
#include <QTimer>
#include "Common/Cpp/CancellableScope.h"
#include "Showdown_WebSocket.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace Showdown{


std::string websocket_accept_key(const std::string& key){
    //  (The text is the one of RFC 6455.)
    const QByteArray all = QByteArray::fromStdString(key + "258EAFA5-E914-47DA-95CA-C5AB0DC85B11");
    return QCryptographicHash::hash(all, QCryptographicHash::Sha1).toBase64().toStdString();
}

namespace{
char to_char(uint64_t byte){
    return static_cast<char>(static_cast<unsigned char>(byte & 0xff));
}
uint8_t to_byte(char c){
    return static_cast<uint8_t>(static_cast<unsigned char>(c));
}
void apply_mask(std::string& payload, const uint8_t (&mask)[4]){
    for (size_t c = 0; c < payload.size(); c++){
        payload[c] = to_char(static_cast<uint64_t>(to_byte(payload[c])) ^ mask[c % 4]);
    }
}
}

std::string websocket_frame(WebSocketOpcode opcode, const std::string& payload, std::optional<uint32_t> mask, bool last){
    std::string out;
    out.reserve(payload.size() + 14);
    out += to_char((last ? 0x80u : 0u) | static_cast<uint8_t>(opcode));
    const uint64_t masked = mask ? 0x80 : 0;
    const uint64_t bytes = payload.size();
    if (bytes < 126){
        out += to_char(masked | bytes);
    }else if (bytes <= 0xffff){
        out += to_char(masked | 126);
        out += to_char(bytes >> 8);
        out += to_char(bytes);
    }else{
        out += to_char(masked | 127);
        for (int shift = 56; shift >= 0; shift -= 8){
            out += to_char(bytes >> shift);
        }
    }
    if (!mask){
        return out + payload;
    }
    const uint8_t key[4] = {
        static_cast<uint8_t>((*mask >> 24) & 0xff), static_cast<uint8_t>((*mask >> 16) & 0xff),
        static_cast<uint8_t>((*mask >> 8) & 0xff), static_cast<uint8_t>(*mask & 0xff),
    };
    for (const uint8_t byte : key){
        out += to_char(byte);
    }
    std::string hidden = payload;
    apply_mask(hidden, key);
    return out + hidden;
}


void WebSocketReader::add(const char* data, size_t bytes){
    if (m_read > 0){
        m_bytes.erase(0, m_read);
        m_read = 0;
    }
    m_bytes.append(data, bytes);
}
std::optional<WebSocketMessage> WebSocketReader::next(){
    while (true){
        const size_t left = m_bytes.size() - m_read;
        if (left < 2){
            return std::nullopt;
        }
        const auto byte = [&](size_t index){ return to_byte(m_bytes[m_read + index]); };
        const bool last = (byte(0) & 0x80) != 0;
        const uint8_t kind = byte(0) & 0x0f;
        if ((byte(0) & 0x70) != 0 || (kind > 0x2 && kind < 0x8) || kind > 0xa){
            throw ConnectionLost("The server sent something that is not a WebSocket message.");
        }
        const bool masked = (byte(1) & 0x80) != 0;
        uint64_t bytes = byte(1) & 0x7f;
        size_t header = 2;
        if (bytes >= 126){
            const size_t extra = bytes == 126 ? 2 : 8;
            if (left < header + extra){
                return std::nullopt;
            }
            bytes = 0;
            for (size_t c = 0; c < extra; c++){
                bytes = bytes << 8 | byte(header + c);
            }
            header += extra;
        }
        const WebSocketOpcode opcode = static_cast<WebSocketOpcode>(kind);
        const bool control = kind >= 0x8;
        if (control && (bytes > 125 || !last)){
            throw ConnectionLost("The server sent something that is not a WebSocket message.");
        }
        if (bytes > MAX_MESSAGE || (m_parts && m_parts->payload.size() + bytes > MAX_MESSAGE)){
            throw ConnectionLost("The server sent a message that is too long.");
        }
        uint8_t key[4] = {};
        if (masked){
            if (left < header + 4){
                return std::nullopt;
            }
            for (size_t c = 0; c < 4; c++){
                key[c] = byte(header + c);
            }
            header += 4;
        }
        const size_t size = static_cast<size_t>(bytes);
        if (left < header + size){
            return std::nullopt;
        }
        WebSocketMessage message{opcode, m_bytes.substr(m_read + header, size)};
        m_read += header + size;
        if (masked){
            apply_mask(message.payload, key);
        }
        if (control){
            //  (May come in between the parts of a message.)
            return message;
        }
        if ((opcode == WebSocketOpcode::CONTINUATION) != m_parts.has_value()){
            throw ConnectionLost("The server sent the parts of a message in a wrong order.");
        }
        if (m_parts){
            m_parts->payload += message.payload;
        }else{
            m_parts = std::move(message);
        }
        if (last){
            std::optional<WebSocketMessage> whole = std::move(m_parts);
            m_parts.reset();
            return whole;
        }
    }
}


std::string WebSocketAddress::text() const{
    const bool usual = port == (tls ? 443 : 80);
    return (tls ? "wss://" : "ws://") + host + (usual ? std::string() : ":" + std::to_string(port)) + path;
}


struct WebSocket::Data{
    CancellableScope& scope;
    //  Before the socket: the thread of a program has no event dispatcher until a loop is made in it, and
    //  a socket that is opened without one never hears of anything.
    QEventLoop first_loop;
    QSslSocket socket;
    WebSocketReader reader;
    //  The handshake is done, and nobody said goodbye.
    bool open = false;

    explicit Data(CancellableScope& p_scope) : scope(p_scope){}

    //  Lets the socket work until something happened, but not longer than this.
    void work(int ms){
        scope.throw_if_cancelled();
        QEventLoop loop;
        QTimer timer;
        timer.setSingleShot(true);
        QObject::connect(&timer, &QTimer::timeout, &loop, &QEventLoop::quit);
        QObject::connect(&socket, &QSslSocket::readyRead, &loop, &QEventLoop::quit);
        QObject::connect(&socket, &QSslSocket::encrypted, &loop, &QEventLoop::quit);
        QObject::connect(&socket, &QSslSocket::stateChanged, &loop, &QEventLoop::quit);
        timer.start(std::clamp(ms, 0, 100));
        loop.exec();
        scope.throw_if_cancelled();
    }
    std::string why() const{
        const QString text = socket.errorString();
        return text.isEmpty() ? std::string("the connection was closed") : text.toStdString();
    }
    void send(WebSocketOpcode opcode, const std::string& payload){
        const std::string frame = websocket_frame(opcode, payload, QRandomGenerator::system()->generate());
        if (socket.write(frame.data(), static_cast<qint64>(frame.size())) < 0){
            throw ConnectionLost("The connection was lost: " + why() + ".");
        }
        (void)socket.flush();
    }
};

WebSocket::WebSocket(CancellableScope& scope)
    : m_data(std::make_unique<Data>(scope))
{}
WebSocket::~WebSocket(){
    close();
}

void WebSocket::connect(const WebSocketAddress& address, int timeout_ms){
    Data& data = *m_data;
    QSslSocket& socket = data.socket;
    data.open = false;
    data.reader = WebSocketReader();
    socket.abort();

    const QString host = QString::fromStdString(address.host);
    const std::string where = address.host + ":" + std::to_string(address.port);
    const std::string not_reached = "No connection to " + where + ": ";
    if (address.tls){
        socket.connectToHostEncrypted(host, address.port);
    }else{
        socket.connectToHost(host, address.port);
    }
    QElapsedTimer timer;
    timer.start();
    while (address.tls ? !socket.isEncrypted() : socket.state() != QAbstractSocket::ConnectedState){
        if (socket.state() == QAbstractSocket::UnconnectedState){
            throw ConnectionLost(not_reached + data.why() + ".");
        }
        if (timer.elapsed() > timeout_ms){
            socket.abort();
            throw ConnectionLost(not_reached + "it does not answer.");
        }
        data.work(100);
    }

    QByteArray random(16, '\0');
    for (qsizetype c = 0; c < random.size(); c++){
        random[c] = to_char(QRandomGenerator::system()->generate());
    }
    const std::string key = random.toBase64().toStdString();
    const bool usual = address.port == (address.tls ? 443 : 80);
    const std::string request =
        "GET " + (address.path.empty() ? std::string("/") : address.path) + " HTTP/1.1\r\n"
        "Host: " + (usual ? address.host : where) + "\r\n"
        "Upgrade: websocket\r\n"
        "Connection: Upgrade\r\n"
        "Sec-WebSocket-Key: " + key + "\r\n"
        "Sec-WebSocket-Version: 13\r\n"
        "User-Agent: AIPlaysAll\r\n"
        "\r\n";
    socket.write(request.data(), static_cast<qint64>(request.size()));
    (void)socket.flush();

    QByteArray answer;
    qsizetype end = -1;
    while (end < 0){
        answer += socket.readAll();
        end = answer.indexOf("\r\n\r\n");
        if (end >= 0){
            break;
        }
        if (answer.size() > 64 * 1024){
            socket.abort();
            throw ConnectionLost(not_reached + "that is not a Pokemon Showdown server.");
        }
        if (socket.state() != QAbstractSocket::ConnectedState){
            throw ConnectionLost(not_reached + data.why() + ".");
        }
        if (timer.elapsed() > timeout_ms){
            socket.abort();
            throw ConnectionLost(not_reached + "it does not answer.");
        }
        data.work(100);
    }

    const QList<QByteArray> lines = answer.left(end).split('\n');
    const QByteArray status = lines.front().trimmed();
    QByteArray accept;
    bool upgrade = false;
    for (const QByteArray& line : lines){
        const qsizetype colon = line.indexOf(':');
        if (colon < 0){
            continue;
        }
        const QByteArray name = line.left(colon).trimmed().toLower();
        const QByteArray value = line.mid(colon + 1).trimmed();
        if (name == "sec-websocket-accept"){
            accept = value;
        }else if (name == "upgrade"){
            upgrade = value.toLower() == "websocket";
        }
    }
    const QList<QByteArray> words = status.split(' ');
    if (words.size() < 2 || words[1] != "101"){
        socket.abort();
        throw ConnectionLost(not_reached + "it answers \"" + status.left(80).toStdString() + "\" instead of opening a WebSocket.");
    }
    if (!upgrade || accept.toStdString() != websocket_accept_key(key)){
        socket.abort();
        throw ConnectionLost(not_reached + "its answer is not the one of a WebSocket.");
    }
    data.reader.add(answer.constData() + end + 4, static_cast<size_t>(answer.size() - end - 4));
    data.open = true;
}
bool WebSocket::connected() const{
    return m_data->open && m_data->socket.state() == QAbstractSocket::ConnectedState;
}

void WebSocket::send(const std::string& text){
    if (!connected()){
        throw ConnectionLost("The connection was lost: " + m_data->why() + ".");
    }
    m_data->send(WebSocketOpcode::TEXT, text);
}

std::optional<std::string> WebSocket::receive(int wait_ms){
    Data& data = *m_data;
    QElapsedTimer timer;
    timer.start();
    while (true){
        const QByteArray bytes = data.socket.readAll();
        if (!bytes.isEmpty()){
            data.reader.add(bytes.constData(), static_cast<size_t>(bytes.size()));
        }
        while (std::optional<WebSocketMessage> message = data.reader.next()){
            switch (message->opcode){
            case WebSocketOpcode::TEXT:
            case WebSocketOpcode::BINARY:
                return std::move(message->payload);
            case WebSocketOpcode::PING:
                if (data.open){
                    data.send(WebSocketOpcode::PONG, message->payload);
                }
                break;
            case WebSocketOpcode::CLOSE:
                if (data.open){
                    data.open = false;
                    data.send(WebSocketOpcode::CLOSE, message->payload.substr(0, 2));
                    data.socket.disconnectFromHost();
                }
                throw ConnectionLost("The server closed the connection.");
            case WebSocketOpcode::PONG:
            case WebSocketOpcode::CONTINUATION:
                break;
            }
        }
        if (!connected()){
            data.open = false;
            throw ConnectionLost("The connection was lost: " + data.why() + ".");
        }
        const qint64 left = wait_ms - timer.elapsed();
        if (left <= 0){
            data.scope.throw_if_cancelled();
            return std::nullopt;
        }
        data.work(static_cast<int>(std::min<qint64>(left, 100)));
    }
}

void WebSocket::close() noexcept{
    Data& data = *m_data;
    try{
        if (connected()){
            data.open = false;
            data.send(WebSocketOpcode::CLOSE, std::string("\x03\xe8", 2));
            data.socket.disconnectFromHost();
            //  (Not through the scope: it may be cancelled already.)
            if (data.socket.state() != QAbstractSocket::UnconnectedState){
                (void)data.socket.waitForDisconnected(500);
            }
        }
    }catch (...){}
    data.open = false;
    data.socket.abort();
}


}
}
}
