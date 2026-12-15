/*  AIPlaysAll Twitch: the connection to the chat
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  A blocking connection to Twitch's chat (TLS, irc.chat.twitch.tv:6697),
 *  for a thread of its own: the one of the chat's game (TwitchStream.cpp)
 *  and the one of co-op's turns (AIPlaysAll_RemotePlayChat.cpp). Taken out
 *  of AIPlaysAll_TwitchStream.cpp as it was, 14 December 2026.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_TwitchIrc_H
#define PokemonAutomation_AIPlaysAll_TwitchIrc_H

#include <stdint.h>
#include <chrono>
#include <memory>
#include <random>
#include <string>
#include <vector>
#include <QSslSocket>
#include "AIPlaysAll_Twitch.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace Twitch{


inline int64_t irc_now_ms(){
    return std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now().time_since_epoch()
    ).count();
}


//  The connection itself: blocking, on the thread of its owner (the Stream,
//  or the chat of co-op, AIPlaysAll_RemotePlayChat.h).
class IrcConnection{
public:
    bool open(
        const std::string& channel, const std::string& account, const std::string& token,
        std::string& error
    ){
        m_socket = std::make_unique<QSslSocket>();
        m_buffer.clear();
        m_socket->connectToHostEncrypted("irc.chat.twitch.tv", 6697);
        if (!m_socket->waitForEncrypted(10000)){
            error = "Twitch's chat could not be reached (" + m_socket->errorString().toStdString() + ").";
            close();
            return false;
        }
        //  (membership: who joins and leaves, for the chaos coins.)
        send("CAP REQ :twitch.tv/tags twitch.tv/commands twitch.tv/membership");
        if (!token.empty()){
            send("PASS oauth:" + token);
            send("NICK " + account);
        }else{
            //  Read only: Twitch lets anyone read a channel's chat under
            //  such a name.
            std::mt19937 random(std::random_device{}());
            send("NICK justinfan" + std::to_string(10000 + random() % 80000));
        }
        //  The welcome (001), or why not.
        const int64_t until = irc_now_ms() + 10000;
        while (irc_now_ms() < until){
            std::vector<std::string> lines;
            if (!read(500, lines)){
                error = "Twitch closed the connection while logging in.";
                close();
                return false;
            }
            for (const std::string& line : lines){
                IrcLine parsed;
                if (!parse_irc_line(line, parsed)){
                    continue;
                }
                if (parsed.command == "001"){
                    send("JOIN #" + channel);
                    return true;
                }
                if (parsed.command == "NOTICE" && !parsed.params.empty()){
                    error = "Twitch refused the login: " + parsed.params.back() +
                        " (Is the token right, not expired, and of the account \"" + account + "\"?"
                        " The tab Debug has \"Test the connection\".)";
                    close();
                    return false;
                }
                if (parsed.command == "PING"){
                    send("PONG :" + (parsed.params.empty() ? std::string("tmi.twitch.tv") : parsed.params.back()));
                }
            }
        }
        error = "Twitch did not answer the login in time.";
        close();
        return false;
    }

    bool is_open() const{
        return m_socket != nullptr && m_socket->state() == QAbstractSocket::ConnectedState;
    }

    //  The whole lines that came within "wait_ms". False: the connection is
    //  gone.
    bool read(int wait_ms, std::vector<std::string>& lines){
        //  (What came just before a close is read still: the NOTICE that
        //  says why.)
        if (m_socket == nullptr || (!is_open() && m_socket->bytesAvailable() == 0)){
            return false;
        }
        if (m_socket->bytesAvailable() == 0){
            m_socket->waitForReadyRead(wait_ms);
        }
        if (!is_open() && m_socket->bytesAvailable() == 0){
            return false;
        }
        m_buffer += m_socket->readAll().toStdString();
        size_t start = 0;
        while (true){
            const size_t end = m_buffer.find('\n', start);
            if (end == std::string::npos){
                break;
            }
            lines.emplace_back(m_buffer.substr(start, end - start));
            start = end + 1;
        }
        m_buffer.erase(0, start);
        //  A line that never ends is not Twitch.
        if (m_buffer.size() > 64 * 1024){
            m_buffer.clear();
        }
        return true;
    }

    void send(const std::string& line){
        if (m_socket == nullptr){
            return;
        }
        const std::string full = line + "\r\n";
        m_socket->write(full.data(), (qint64)full.size());
        m_socket->flush();
    }
    //  Waits until what was sent has left (before close(), which drops it).
    void drain(int wait_ms){
        if (m_socket != nullptr && m_socket->bytesToWrite() > 0){
            m_socket->waitForBytesWritten(wait_ms);
        }
    }

    void close(){
        if (m_socket != nullptr){
            m_socket->abort();
            m_socket.reset();
        }
    }

private:
    std::unique_ptr<QSslSocket> m_socket;
    std::string m_buffer;
};


}
}
}
#endif
