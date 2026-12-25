/*  AIPlaysAll: reading the memory of a modded Switch with sys-botbase
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <QAbstractSocket>
#include <QByteArray>
#include <QElapsedTimer>
#include <QString>
#include <QTcpSocket>
#include "Common/Cpp/CancellableScope.h"
#include "CommonFramework/Exceptions/OperationFailedException.h"
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Logging/AbstractLogger.h"
#include "AIPlaysAll_NetConsoles.h"
#include "AIPlaysAll_SysBot.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace SysBot{



bool split_address(const std::string& text, std::string& host, uint16_t& port){
    const QString trimmed = QString::fromStdString(text).trimmed();
    if (trimmed.isEmpty()){
        return false;
    }
    const qsizetype colon = trimmed.lastIndexOf(':');
    if (colon < 0){
        host = trimmed.toStdString();
        port = 6000;
        return true;
    }
    bool ok = false;
    const uint value = trimmed.mid(colon + 1).toUInt(&ok);
    if (!ok || value == 0 || value > 65535 || colon == 0){
        return false;
    }
    host = trimmed.left(colon).toStdString();
    port = (uint16_t)value;
    return true;
}

bool parse_hex_reply(const std::string& line, std::vector<uint8_t>& bytes){
    bytes.clear();
    if (line.size() % 2 != 0){
        return false;
    }
    auto digit = [](char ch) -> int{
        if ('0' <= ch && ch <= '9') return ch - '0';
        if ('a' <= ch && ch <= 'f') return ch - 'a' + 10;
        if ('A' <= ch && ch <= 'F') return ch - 'A' + 10;
        return -1;
    };
    for (size_t at = 0; at < line.size(); at += 2){
        const int high = digit(line[at]);
        const int low = digit(line[at + 1]);
        if (high < 0 || low < 0){
            bytes.clear();
            return false;
        }
        bytes.push_back((uint8_t)(high * 16 + low));
    }
    return true;
}

void resolve_address(
    Logger& logger, const std::string& typed, const std::string& field,
    std::string& host, uint16_t& port
){
    if (QString::fromStdString(typed).trimmed().isEmpty()){
        //  Nothing typed: the modded Switch of the setup.
        QString kept_host;
        int kept_port = SYSBOT_PORT;
        if (!sysbot_address(kept_host, kept_port) || kept_host.isEmpty() || kept_port <= 0 || kept_port > 65535){
            throw UserSetupError(
                logger,
                "No address of the modded Switch: fill in \"" + field + "\" here, or connect the modded "
                "Switch in the setup (Settings, \"Open the setup\"). This only works on a Switch with custom "
                "firmware and sys-botbase."
            );
        }
        host = kept_host.toStdString();
        port = (uint16_t)kept_port;
        logger.log("The address of the modded Switch from the settings: " + host + ":" + std::to_string(port) + ".");
        return;
    }
    if (!split_address(typed, host, port)){
        throw UserSetupError(
            logger,
            "\"" + field + "\" must be the Switch's IP address, like 192.168.1.90 (or 192.168.1.90:6000)."
        );
    }
}

std::string hex(uint64_t value, int digits){
    return QString("%1").arg((qulonglong)value, digits, 16, QChar('0')).toUpper().toStdString();
}



struct Connection::Data{
    QTcpSocket socket;
    //  Something came back: it is ours, so it is not busy with another program.
    bool answered = false;
};

Connection::Connection(Logger& logger, CancellableScope& scope)
    : m_logger(logger)
    , m_scope(scope)
    , m_data(std::make_unique<Data>())
{}
Connection::~Connection(){
    m_data->socket.abort();
}

void Connection::connect(const std::string& host, uint16_t port){
    QTcpSocket& socket = m_data->socket;
    socket.connectToHost(QString::fromStdString(host), port);
    if (!socket.waitForConnected(5000)){
        throw UserSetupError(
            m_logger,
            "No connection to sys-botbase at " + host + ":" + std::to_string(port) + " (" +
            socket.errorString().toStdString() + "). This only works on a modded Switch (custom firmware "
            "with sys-botbase). Is the Switch on, on the same network, and is sys-botbase running (it "
            "listens on port 6000)?"
        );
    }
    const QByteArray data = QByteArray("configure echoCommands 0\r\n");
    socket.write(data);
    (void)socket.waitForBytesWritten(2000);
}

std::string Connection::ask(const std::string& command, int timeout_ms){
    QTcpSocket& socket = m_data->socket;
    const QByteArray data = QByteArray::fromStdString(command + "\r\n");
    socket.write(data);
    (void)socket.waitForBytesWritten(2000);
    QElapsedTimer timer;
    timer.start();
    while (!socket.canReadLine()){
        m_scope.throw_if_cancelled();
        if (socket.state() != QAbstractSocket::ConnectedState){
            throw OperationFailedException(
                ErrorReportMode::NO_ERROR_REPORT, "sys-botbase closed the connection after \"" + command + "\"."
            );
        }
        if (timer.elapsed() > timeout_ms){
            std::string message = "sys-botbase gave no answer to \"" + command + "\".";
            if (!m_data->answered){
                message += " sys-botbase 3 talks to one program at a time: close the program that uses TCP: "
                    "sys-botbase, and tools such as owoow or SysBot, and start again. Nothing else open? "
                    "Restart the Switch.";
            }
            throw OperationFailedException(ErrorReportMode::NO_ERROR_REPORT, std::move(message));
        }
        (void)socket.waitForReadyRead(100);
    }
    m_data->answered = true;
    return socket.readLine().trimmed().toStdString();
}

std::string Connection::title_id(){
    return QString::fromStdString(ask("getTitleID")).trimmed().toUpper().toStdString();
}
std::string Connection::game_version(){
    return QString::fromStdString(ask("game version")).trimmed().toStdString();
}

std::vector<uint8_t> Connection::peek(const std::string& command, size_t bytes){
    const std::string line = ask(command);
    std::vector<uint8_t> data;
    if (!parse_hex_reply(line, data) || data.size() != bytes){
        throw OperationFailedException(
            ErrorReportMode::NO_ERROR_REPORT,
            "sys-botbase gave no memory for \"" + command + "\" (is the game running, not only the HOME menu?)."
        );
    }
    return data;
}
std::vector<uint8_t> Connection::peek_heap(uint64_t offset, size_t bytes){
    return peek("peek 0x" + hex(offset) + " " + std::to_string(bytes), bytes);
}
std::vector<uint8_t> Connection::peek_main(uint64_t offset, size_t bytes){
    return peek("peekMain 0x" + hex(offset) + " " + std::to_string(bytes), bytes);
}
std::vector<uint8_t> Connection::peek_absolute(uint64_t address, size_t bytes){
    return peek("peekAbsolute 0x" + hex(address) + " " + std::to_string(bytes), bytes);
}

namespace{
uint64_t to_u64(const std::vector<uint8_t>& data){
    uint64_t value = 0;
    for (size_t c = 0; c < 8 && c < data.size(); c++){
        value |= (uint64_t)data[c] << (8 * c);
    }
    return value;
}
}
uint64_t Connection::peek_main_u64(uint64_t offset){
    return to_u64(peek_main(offset, 8));
}
uint64_t Connection::peek_absolute_u64(uint64_t address){
    return to_u64(peek_absolute(address, 8));
}

uint64_t Connection::follow(const PointerChain& chain){
    if (chain.empty()){
        throw OperationFailedException(ErrorReportMode::NO_ERROR_REPORT, "Empty pointer.");
    }
    uint64_t value = peek_main_u64(chain[0]);
    for (size_t c = 1; c < chain.size(); c++){
        if (value == 0){
            throw OperationFailedException(
                ErrorReportMode::NO_ERROR_REPORT,
                "The pointer reads 0 at step " + std::to_string(c) + " (is the game past its title screen?)."
            );
        }
        if (c + 1 == chain.size()){
            return value + chain[c];
        }
        value = peek_absolute_u64(value + chain[c]);
    }
    return value;
}



}
}
}
