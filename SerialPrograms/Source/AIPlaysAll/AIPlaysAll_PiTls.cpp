/*  AIPlaysAll Pi TLS
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <map>
#include <mutex>
#include <QCryptographicHash>
#include <QDateTime>
#include <QElapsedTimer>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMessageAuthenticationCode>
#include <QRandomGenerator>
#include <QSaveFile>
#include <QSslCertificate>
#include <QSslConfiguration>
#include <QSslSocket>
#include <QTcpSocket>
#include "Common/Cpp/Color.h"
#include "CommonFramework/GlobalAutoPaths.h"
#include "CommonFramework/Logging/Logger.h"
#include "AIPlaysAll_PiTls.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace PiTls{


namespace{

const char* const PIN_FILE = "AIPlaysAll-Pi-Pins.json";
//  An agent without TLS is asked again after this long (it may have been updated).
const qint64 ASK_AGAIN_MSEC = 10 * 60 * 1000;

struct Known{
    Pin pin;                //  port 0: not pinned
    qint64 plain_ms = 0;    //  when it said it has no TLS (0: never)
};

std::mutex g_lock;
bool g_loaded = false;
std::map<QString, Known> g_known;

QString key_of(const QString& host, int port){
    return host.trimmed().toLower() + ":" + QString::number(port);
}

QString file_path(){
    return QString::fromStdString(SETTINGS_PATH()) + PIN_FILE;
}

void load_locked(){
    if (g_loaded){
        return;
    }
    g_loaded = true;
    QFile file(file_path());
    if (!file.open(QIODevice::ReadOnly)){
        return;
    }
    const QJsonObject object = QJsonDocument::fromJson(file.readAll()).object();
    for (auto it = object.begin(); it != object.end(); ++it){
        const QJsonObject entry = it.value().toObject();
        Known known;
        known.pin.port = entry.value("port").toInt();
        known.pin.fingerprint = entry.value("fingerprint").toString();
        if (known.pin.port > 0 && known.pin.port < 65536 && known.pin.fingerprint.size() == 64){
            g_known[it.key()] = known;
        }
    }
}

void save_locked(){
    QJsonObject object;
    for (const auto& item : g_known){
        if (item.second.pin.port <= 0){
            continue;
        }
        QJsonObject entry;
        entry["port"] = item.second.pin.port;
        entry["fingerprint"] = item.second.pin.fingerprint;
        object[item.first] = entry;
    }
    QSaveFile file(file_path());
    if (file.open(QIODevice::WriteOnly)){
        file.write(QJsonDocument(object).toJson(QJsonDocument::Indented));
        if (!file.commit()){
            global_logger_tagged().log("Pi TLS: the pins could not be saved: " + file.errorString().toStdString(), COLOR_RED);
        }
    }
}

enum class Asked{
    PINNED,         //  "pin" holds what the agent proved
    NO_TLS,         //  404: the agent has no TLS port
    REFUSED,        //  an answer that does not prove itself with the token
    FAILED,         //  no answer
};

//  GET /v1/pin on the plain port.
Asked ask_pin(
    const QString& host, int port, const QString& token, int timeout_msec,
    const std::function<bool(QTcpSocket&, int, int)>& connect_plain,
    Pin& pin, QString& error
){
    QByteArray random(16, 0);
    QRandomGenerator::system()->fillRange((quint32*)random.data(), 4);
    const QString nonce = QString::fromLatin1(random.toHex());
    QTcpSocket socket;
    if (!connect_plain(socket, port, timeout_msec)){
        error = QString("cannot reach the Raspberry Pi at %1:%2 (%3)").arg(host).arg(port).arg(socket.errorString());
        return Asked::FAILED;
    }
    QByteArray head = "GET /v1/pin?nonce=" + nonce.toLatin1() + " HTTP/1.1\r\n";
    head += "Host: " + host.toUtf8() + ":" + QByteArray::number(port) + "\r\n";
    head += "Connection: close\r\n\r\n";
    socket.write(head);
    socket.waitForBytesWritten(timeout_msec);
    QByteArray data;
    QElapsedTimer clock;
    clock.start();
    while (clock.elapsed() < timeout_msec){
        data += socket.readAll();
        if (socket.state() != QAbstractSocket::ConnectedState){
            break;
        }
        socket.waitForReadyRead(200);
    }
    data += socket.readAll();
    //  (A port that greets first, like the command port of the Wii U bridge, said its line before the answer.)
    const qsizetype start = data.indexOf("HTTP/1.");
    data = start < 0 ? QByteArray() : data.mid(start);
    const qsizetype split = data.indexOf("\r\n\r\n");
    const QList<QByteArray> status = data.left(data.indexOf("\r\n")).split(' ');
    if (split < 0 || status.size() < 2 || !status[0].startsWith("HTTP/")){
        error = "the Raspberry Pi gave no answer about its certificate";
        return Asked::FAILED;
    }
    const int code = status[1].toInt();
    if (code == 404){
        return Asked::NO_TLS;
    }
    if (code != 200){
        error = QString("the Raspberry Pi answered %1 about its certificate").arg(code);
        return Asked::FAILED;
    }
    //  An answer without a certificate at all comes from something that does not know /v1/pin (an older
    //  agent or bridge that answers every path): the same as a 404. (Not pinned yet, a 404 could be faked
    //  as well; once pinned, both are refused in connect().)
    const QJsonObject object = QJsonDocument::fromJson(data.mid(split + 4)).object();
    if (!object.contains("fingerprint") && !object.contains("proof")){
        return Asked::NO_TLS;
    }
    return check_answer(data.mid(split + 4), token, nonce, pin, error) ? Asked::PINNED : Asked::REFUSED;
}

//  The TLS handshake with the pinned certificate on a socket that is connected to the TLS port.
bool handshake(QSslSocket& socket, const QString& host, const Pin& pin, int timeout_msec, QString& seen, QString& error){
    QSslConfiguration configuration = socket.sslConfiguration();
    //  Not verified by a certificate authority: the certificate is self-signed. It is compared with the
    //  pinned one below instead, before a byte of the request is sent.
    configuration.setPeerVerifyMode(QSslSocket::QueryPeer);
    configuration.setProtocol(QSsl::TlsV1_2OrLater);
    socket.setSslConfiguration(configuration);
    socket.startClientEncryption();
    if (!socket.waitForEncrypted(timeout_msec)){
        error = QString("the encrypted connection to the Raspberry Pi did not start (%1)").arg(socket.errorString());
        return false;
    }
    seen = fingerprint_of(socket.peerCertificate().toDer());
    if (seen != pin.fingerprint){
        error = QString("the Raspberry Pi at %1 has another certificate than the one that was pinned").arg(host);
        socket.abort();
        return false;
    }
    return true;
}

}


QString proof(const QString& token, const QString& nonce, const QString& fingerprint){
    const QByteArray message = "aiplaysall-pin:" + nonce.toLatin1() + ":" + fingerprint.toLatin1();
    return QString::fromLatin1(
        QMessageAuthenticationCode::hash(message, token.toUtf8(), QCryptographicHash::Sha256).toHex()
    );
}

bool check_answer(const QByteArray& body, const QString& token, const QString& nonce, Pin& pin, QString& error){
    const QJsonObject object = QJsonDocument::fromJson(body).object();
    const int port = object.value("port").toInt();
    const QString fingerprint = object.value("fingerprint").toString().toLower();
    const QString given = object.value("proof").toString().toLower();
    bool hex = fingerprint.size() == 64;
    for (QChar ch : fingerprint){
        hex = hex && ((ch >= '0' && ch <= '9') || (ch >= 'a' && ch <= 'f'));
    }
    if (port <= 0 || port > 65535 || !hex){
        error = "the Raspberry Pi's answer about its certificate is not complete";
        return false;
    }
    const QByteArray expected = proof(token, nonce, fingerprint).toLatin1();
    //  (Compared in full, whatever differs first.)
    bool same = given.size() == expected.size();
    unsigned difference = 0;
    for (qsizetype i = 0; same && i < expected.size(); i++){
        difference |= (unsigned)(given[i].unicode() ^ (unsigned char)expected[i]);
    }
    if (!same || difference != 0){
        error = "the Raspberry Pi's certificate is not proved with the token of AIPlaysAll (another token, or not the Pi)";
        return false;
    }
    pin.port = port;
    pin.fingerprint = fingerprint;
    return true;
}

QString fingerprint_of(const QByteArray& der){
    return QString::fromLatin1(QCryptographicHash::hash(der, QCryptographicHash::Sha256).toHex());
}

bool connect(
    QSslSocket& socket, const QString& host, int port, const QString& token, int timeout_msec,
    const std::function<bool(QTcpSocket& socket, int port, int timeout_msec)>& connect_plain,
    QString& error
){
    const QString key = key_of(host, port);
    Known known;
    {
        std::lock_guard<std::mutex> lock(g_lock);
        load_locked();
        known = g_known[key];
    }
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    const bool ask = known.pin.port <= 0 && (known.plain_ms == 0 || now - known.plain_ms > ASK_AGAIN_MSEC);
    //  Asked again once when the pinned certificate changed: a Pi that was set up again proves its new one.
    for (int round = 0; round < 2; round++){
        if (ask || round == 1){
            Pin pin;
            switch (ask_pin(host, port, token, timeout_msec, connect_plain, pin, error)){
            case Asked::PINNED:{
                const bool changed = known.pin.port > 0 && known.pin.fingerprint != pin.fingerprint;
                std::lock_guard<std::mutex> lock(g_lock);
                g_known[key].pin = pin;
                g_known[key].plain_ms = 0;
                save_locked();
                known.pin = pin;
                global_logger_tagged().log(
                    QString("Pi TLS: %1 is %2 now, port %3, certificate %4.")
                        .arg(key, changed ? "pinned again (it was set up again)" : "pinned").arg(pin.port).arg(pin.fingerprint.left(16)).toStdString(),
                    COLOR_BLUE
                );
                break;
            }
            case Asked::NO_TLS:
                if (known.pin.port > 0){
                    error = "the Raspberry Pi no longer offers an encrypted connection: update its agent or bridge, "
                            "or remove its line from AIPlaysAll-Pi-Pins.json";
                    return false;
                }
                {
                    std::lock_guard<std::mutex> lock(g_lock);
                    if (g_known[key].plain_ms == 0){
                        global_logger_tagged().log(
                            QString("Pi TLS: the agent at %1 has no TLS (older than 0.7.0): plain HTTP until it is updated.").arg(key).toStdString(),
                            COLOR_ORANGE
                        );
                    }
                    g_known[key].plain_ms = now;
                }
                known.plain_ms = now;
                break;
            case Asked::REFUSED:
                global_logger_tagged().log("Pi TLS: " + key.toStdString() + ": " + error.toStdString(), COLOR_RED);
                return false;
            case Asked::FAILED:
                if (known.pin.port > 0){
                    return false;
                }
                //  (Not known yet: plain this time, asked again at the next connection.)
                return connect_plain(socket, port, timeout_msec);
            }
        }
        if (known.pin.port <= 0){
            return connect_plain(socket, port, timeout_msec);
        }
        if (!connect_plain(socket, known.pin.port, timeout_msec)){
            error = QString("cannot reach the encrypted port %1 of the Raspberry Pi (%2)").arg(known.pin.port).arg(socket.errorString());
            if (round == 0){
                socket.abort();
                continue;       //  (asked again: the agent may have moved its port)
            }
            return false;
        }
        QString seen;
        if (handshake(socket, host, known.pin, timeout_msec, seen, error)){
            return true;
        }
        socket.abort();
        if (round == 0 && !seen.isEmpty()){
            continue;           //  another certificate: proved again with the token, or refused
        }
        global_logger_tagged().log("Pi TLS: " + key.toStdString() + ": " + error.toStdString(), COLOR_RED);
        return false;
    }
    return false;
}

bool pinned(const QString& host, int port){
    std::lock_guard<std::mutex> lock(g_lock);
    load_locked();
    const auto it = g_known.find(key_of(host, port));
    return it != g_known.end() && it->second.pin.port > 0;
}

void forget(const QString& host, int port){
    std::lock_guard<std::mutex> lock(g_lock);
    load_locked();
    const QString prefix = host.trimmed().toLower() + ":";
    for (auto it = g_known.begin(); it != g_known.end();){
        if (port == 0 ? it->first.startsWith(prefix) : it->first == key_of(host, port)){
            it = g_known.erase(it);
        }else{
            ++it;
        }
    }
    save_locked();
}


int run_self_check(QString& log){
    int failed = 0;
    const auto check = [&](bool ok, const QString& what){
        log += (ok ? "  OK      " : "  FAILED  ") + what + "\n";
        if (!ok){
            failed++;
        }
    };
    //  The same proof as the agent's pin_proof() (Mobile/agent/tests: the same numbers).
    const QString token = "0123456789abcdef0123456789abcdef";
    const QString nonce = QString("ab").repeated(16);
    const QString fingerprint = QString("cd").repeated(32);
    const QString made = proof(token, nonce, fingerprint);
    check(made.size() == 64, "the proof is an HMAC-SHA256");
    check(made == "0c0fa6e8b912de452019b5248311ce69aaeaca39c9c65e2ea81ecc18be098e46", "the proof is the agent's (Mobile/agent pin_proof)");
    const auto answer = [&](const QString& with_proof, int port = 8768){
        QJsonObject object;
        object["ok"] = true;
        object["port"] = port;
        object["fingerprint"] = fingerprint;
        object["proof"] = with_proof;
        return QJsonDocument(object).toJson();
    };
    Pin pin;
    QString error;
    check(check_answer(answer(made), token, nonce, pin, error) && pin.port == 8768 && pin.fingerprint == fingerprint,
        "an answer proved with the token is pinned");
    check(!check_answer(answer(proof("another-token-0000", nonce, fingerprint)), token, nonce, pin, error),
        "an answer proved with another token is refused");
    check(!check_answer(answer(proof(token, QString("ef").repeated(16), fingerprint)), token, nonce, pin, error),
        "an answer for another nonce is refused");
    check(!check_answer(answer(made, 0), token, nonce, pin, error), "an answer without a port is refused");
    check(!check_answer("{}", token, nonce, pin, error), "an empty answer is refused");
    check(fingerprint_of("abc") == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad", "the fingerprint is SHA-256");
    return failed;
}



}
}
}
