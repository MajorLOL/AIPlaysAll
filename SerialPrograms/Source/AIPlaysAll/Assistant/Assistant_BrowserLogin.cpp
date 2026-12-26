/*  AIPlaysAll Assistant: Signing In with the Browser
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <utility>
#include <QByteArray>
#include <QCryptographicHash>
#include <QHostAddress>
#include <QList>
#include <QRandomGenerator>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTimer>
#include <QUrl>
#include "Assistant_BrowserLogin.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace Assistant{


namespace{

//  What a browser asks with is a few kilobytes at most.
const qsizetype MOST_OF_A_REQUEST = 32768;
//  The browser gets its page before the port closes for good.
const int LAST_PAGE_MS = 3000;

void answer_browser(QTcpSocket& socket, const char* status, const QString& text){
    const QByteArray page =
        "<!doctype html><meta charset=\"utf-8\"><title>AIPlaysAll</title>"
        "<body style=\"font:18px sans-serif;margin:15vh auto;max-width:32em;padding:0 1em\"><p>" +
        text.toHtmlEscaped().toUtf8() + "</p></body>";
    socket.write(
        QByteArray("HTTP/1.1 ") + status + "\r\nContent-Type: text/html; charset=utf-8\r\nContent-Length: " +
        QByteArray::number(page.size()) + "\r\nCache-Control: no-store\r\nReferrer-Policy: no-referrer\r\n"
        "Connection: close\r\n\r\n" + page
    );
    socket.flush();
    socket.disconnectFromHost();
}

}


struct BrowserLogin::Shared{
    QByteArray path;
    std::function<QString(const QUrlQuery* brought)> came;
    //  (The sockets are the server's: it goes last.)
    QTcpServer server;
    QTimer limit;

    //  Nobody else is let in, and "came" is not called again.
    void end(){
        limit.stop();
        server.close();
        came = nullptr;
    }
};

BrowserLogin::BrowserLogin()
    : m_shared(std::make_shared<Shared>())
{}

BrowserLogin::~BrowserLogin(){
    m_shared->end();
    if (!m_shared->path.isEmpty()){
        //  Perhaps from a handler of one of its own parts, which have to outlive it.
        QTimer::singleShot(LAST_PAGE_MS, [shared = m_shared]{});
    }
}

QByteArray BrowserLogin::address() const{
    return "http://127.0.0.1:" + QByteArray::number(m_shared->server.serverPort()) + m_shared->path;
}

QByteArray BrowserLogin::random_text(){
    quint32 numbers[8];
    QRandomGenerator::system()->fillRange(numbers);
    return QByteArray((const char*)numbers, sizeof(numbers)).toBase64(
        QByteArray::Base64UrlEncoding | QByteArray::OmitTrailingEquals
    );
}

QByteArray BrowserLogin::challenge_of(const QByteArray& verifier){
    return QCryptographicHash::hash(verifier, QCryptographicHash::Sha256).toBase64(
        QByteArray::Base64UrlEncoding | QByteArray::OmitTrailingEquals
    );
}

bool BrowserLogin::read_request(const QByteArray& request, const QByteArray& path, QUrlQuery& brought){
    const QList<QByteArray> words = request.left(request.indexOf('\r')).split(' ');
    if (words.size() != 3 || words[0] != "GET"){
        return false;
    }
    //  ("+" stands for a space there; Qt leaves it as it is.)
    const QUrl target = QUrl::fromEncoded("http://127.0.0.1" + QByteArray(words[1]).replace('+', "%20"));
    if (path.isEmpty() || target.path().toUtf8() != path){
        return false;
    }
    brought = QUrlQuery(target);
    return true;
}

bool BrowserLogin::wait(const QByteArray& path, int limit_ms, std::function<QString(const QUrlQuery* brought)> came){
    if (!m_shared->server.listen(QHostAddress::LocalHost)){
        return false;
    }
    m_shared->path = path;
    m_shared->came = std::move(came);
    const std::weak_ptr<Shared> weak = m_shared;
    QTcpServer* server = &m_shared->server;
    QObject::connect(server, &QTcpServer::newConnection, server, [weak, server]{
        while (QTcpSocket* socket = server->nextPendingConnection()){
            QObject::connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
            QObject::connect(socket, &QTcpSocket::readyRead, socket, [weak, socket]{
                const std::shared_ptr<Shared> shared = weak.lock();
                const QByteArray request = socket->peek(MOST_OF_A_REQUEST);
                if (!shared || (request.indexOf("\r\n\r\n") < 0 && request.size() < MOST_OF_A_REQUEST)){
                    return;
                }
                socket->readAll();
                QUrlQuery brought;
                QString page;
                if (shared->came && read_request(request, shared->path, brought)){
                    const auto told = shared->came;
                    page = told(&brought);
                }
                if (page.isNull()){
                    //  The icon of the page, or something that is not the
                    //  browser that signed in.
                    answer_browser(*socket, "404 Not Found", QString());
                    return;
                }
                answer_browser(*socket, "200 OK", page);
                shared->end();
            });
        }
    });
    m_shared->limit.setSingleShot(true);
    QObject::connect(&m_shared->limit, &QTimer::timeout, server, [weak]{
        if (const std::shared_ptr<Shared> shared = weak.lock()){
            const auto told = shared->came;
            shared->end();
            if (told){
                told(nullptr);
            }
        }
    });
    m_shared->limit.start(limit_ms);
    return true;
}



}
}
}
