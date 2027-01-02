/*  AIPlaysAll: a small FTP client
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <utility>
#include <QAbstractSocket>
#include <QByteArray>
#include <QElapsedTimer>
#include <QRegularExpression>
#include <QString>
#include <QStringList>
#include <QTcpSocket>
#include "AIPlaysAll_Ftp.h"

namespace PokemonAutomation{
namespace AIPlaysAll{

namespace{

//  A Switch that reads a save from a slow SD card is silent for a while.
constexpr int CONNECT_MS = 4000;
constexpr int ANSWER_MS = 15000;
constexpr int SILENCE_MS = 20000;
constexpr int STEP_MS = 50;

//  The name or the path goes into a line of the protocol.
bool fits_in_a_line(const std::string& text){
    return text.find('\r') == std::string::npos && text.find('\n') == std::string::npos;
}

}


struct FtpClient::Data{
    QTcpSocket control;
    std::unique_ptr<QTcpSocket> data;
    QElapsedTimer clock;
};


FtpClient::FtpClient(std::function<bool()> give_up)
    : m_give_up(std::move(give_up))
    , m_data(std::make_unique<Data>())
{
    m_data->clock.start();
}
FtpClient::~FtpClient(){
    close();
}

void FtpClient::close(){
    if (m_data->data){
        m_data->data->abort();
        m_data->data.reset();
    }
    m_data->control.abort();
}
bool FtpClient::connected() const{
    return m_data->control.state() == QAbstractSocket::ConnectedState;
}
void FtpClient::fail(const std::string& message){
    close();
    throw FtpError(0, message);
}

void FtpClient::wait_a_bit(int64_t started, int timeout_ms, const char* what){
    if (m_give_up && m_give_up()){
        close();
        throw FtpError(FtpError::GAVE_UP, "stopped");
    }
    if (m_data->clock.elapsed() - started > timeout_ms){
        fail(std::string("no answer (") + what + ")");
    }
}

void FtpClient::connect(const std::string& host, uint16_t port, const std::string& user, const std::string& password){
    close();
    if (!fits_in_a_line(user) || !fits_in_a_line(password)){
        fail("the user or the password has a line break in it");
    }
    QTcpSocket& control = m_data->control;
    const int64_t started = m_data->clock.elapsed();
    control.connectToHost(QString::fromStdString(host), port);
    while (!control.waitForConnected(STEP_MS)){
        if (control.state() == QAbstractSocket::UnconnectedState){
            fail(control.errorString().toStdString());
        }
        wait_a_bit(started, CONNECT_MS, "connecting");
    }
    Reply reply = read_reply();
    if (reply.code != 220){
        fail("it is no FTP server that is ready: " + reply.text);
    }
    reply = command("USER " + (user.empty() ? std::string("anonymous") : user));
    if (reply.code == 331){
        reply = command("PASS " + password);
    }
    if (reply.code != 230){
        close();
        throw FtpError(reply.code, "the user or the password is wrong (" + reply.text + ")");
    }
    reply = command("TYPE I");
    if (reply.code != 200){
        fail("it refuses binary files: " + reply.text);
    }
}

void FtpClient::send(const std::string& line){
    if (!connected()){
        fail("the connection is gone");
    }
    if (!fits_in_a_line(line)){
        fail("a name with a line break in it");
    }
    m_data->control.write(QByteArray::fromStdString(line + "\r\n"));
    m_data->control.flush();
}

FtpClient::Reply FtpClient::read_reply(){
    QTcpSocket& control = m_data->control;
    const int64_t started = m_data->clock.elapsed();
    Reply reply;
    QStringList lines;
    while (true){
        while (!control.canReadLine()){
            if (control.state() != QAbstractSocket::ConnectedState){
                fail("it closed the connection");
            }
            wait_a_bit(started, ANSWER_MS, "waiting for an answer");
            (void)control.waitForReadyRead(STEP_MS);
        }
        const QString line = QString::fromUtf8(control.readLine()).trimmed();
        //  "211-First" ... "211 Last"; what is in between can look like anything.
        bool number = false;
        const int code = line.left(3).toInt(&number);
        number = number && code >= 100 && code <= 599 && (line.size() == 3 || line[3] == ' ' || line[3] == '-');
        if (reply.code == 0){
            if (!number){
                fail("an answer that is not FTP");
            }
            reply.code = code;
        }
        const bool ours = number && code == reply.code;
        lines += ours ? line.mid(4) : line;
        if (ours && (line.size() == 3 || line[3] == ' ')){
            reply.text = lines.join('\n').toStdString();
            return reply;
        }
        if (lines.size() > 2000){
            fail("an answer without an end");
        }
    }
}

FtpClient::Reply FtpClient::command(const std::string& line){
    send(line);
    return read_reply();
}

void FtpClient::open_passive(){
    //  ftpsrv takes a port by chance and refuses when that one is in use: the
    //  next try gets another.
    Reply reply = command("PASV");
    for (int tries = 1; reply.code >= 400 && tries < 5; tries++){
        reply = command("PASV");
    }
    static const QRegularExpression NUMBERS("(\\d+),(\\d+),(\\d+),(\\d+),(\\d+),(\\d+)");
    const QRegularExpressionMatch match = NUMBERS.match(QString::fromStdString(reply.text));
    const int high = match.captured(5).toInt();
    const int low = match.captured(6).toInt();
    if (reply.code != 227 || !match.hasMatch() || high > 255 || low > 255){
        fail("no port for the data: " + reply.text);
    }
    //  To the address that answered, whatever address it names itself.
    m_data->data = std::make_unique<QTcpSocket>();
    QTcpSocket& data = *m_data->data;
    const int64_t started = m_data->clock.elapsed();
    data.connectToHost(m_data->control.peerAddress(), (quint16)(high * 256 + low));
    while (!data.waitForConnected(STEP_MS)){
        if (data.state() == QAbstractSocket::UnconnectedState){
            fail("no connection for the data: " + data.errorString().toStdString());
        }
        wait_a_bit(started, CONNECT_MS, "connecting for the data");
    }
}

std::vector<uint8_t> FtpClient::transfer_in(const std::string& line, size_t most){
    open_passive();
    Reply reply = command(line);
    if (reply.code >= 400){
        m_data->data->abort();
        m_data->data.reset();
        throw FtpError(reply.code, reply.text);
    }
    std::vector<uint8_t> ret;
    QTcpSocket& data = *m_data->data;
    int64_t last = m_data->clock.elapsed();
    while (true){
        const QByteArray bytes = data.readAll();
        if (!bytes.isEmpty()){
            last = m_data->clock.elapsed();
            if (ret.size() + (size_t)bytes.size() > most){
                fail("the file is larger than " + std::to_string(most / 1000000) + " MB");
            }
            ret.insert(ret.end(), bytes.begin(), bytes.end());
            //  (Also while it keeps coming.)
            wait_a_bit(last, SILENCE_MS, "receiving");
            continue;
        }
        if (data.state() == QAbstractSocket::UnconnectedState){
            break;
        }
        wait_a_bit(last, SILENCE_MS, "receiving");
        (void)data.waitForReadyRead(STEP_MS);
    }
    m_data->data.reset();
    //  "150 ..." at the start, "226 ..." at the end.
    if (reply.code < 200){
        reply = read_reply();
    }
    if (reply.code >= 400){
        throw FtpError(reply.code, reply.text);
    }
    return ret;
}

std::vector<std::string> FtpClient::names(const std::string& folder){
    const std::vector<uint8_t> bytes = transfer_in("NLST " + folder, 4000000);
    std::vector<std::string> ret;
    for (const QByteArray& line : QByteArray((const char*)bytes.data(), (qsizetype)bytes.size()).split('\n')){
        const QByteArray name = line.trimmed();
        if (!name.isEmpty()){
            //  Some servers give the whole path.
            ret.push_back(name.mid(name.lastIndexOf('/') + 1).toStdString());
        }
    }
    return ret;
}

std::vector<uint8_t> FtpClient::get(const std::string& path, size_t most){
    return transfer_in("RETR " + path, most);
}

void FtpClient::put(const std::string& path, const std::vector<uint8_t>& bytes){
    open_passive();
    Reply reply = command("STOR " + path);
    if (reply.code >= 400){
        m_data->data->abort();
        m_data->data.reset();
        throw FtpError(reply.code, reply.text);
    }
    QTcpSocket& data = *m_data->data;
    size_t at = 0;
    int64_t last = m_data->clock.elapsed();
    while (at < bytes.size() || data.bytesToWrite() > 0){
        if (data.state() != QAbstractSocket::ConnectedState){
            fail("it closed the connection while it got the file");
        }
        if (at < bytes.size() && data.bytesToWrite() == 0){
            const size_t now = std::min<size_t>(bytes.size() - at, 256 * 1024);
            if (data.write((const char*)bytes.data() + at, (qint64)now) != (qint64)now){
                fail("the file could not be sent: " + data.errorString().toStdString());
            }
            at += now;
        }
        const qint64 before = data.bytesToWrite();
        (void)data.waitForBytesWritten(STEP_MS);
        if (data.bytesToWrite() != before){
            last = m_data->clock.elapsed();
        }
        wait_a_bit(last, SILENCE_MS, "sending");
    }
    data.disconnectFromHost();
    if (data.state() != QAbstractSocket::UnconnectedState){
        (void)data.waitForDisconnected(5000);
    }
    m_data->data.reset();
    if (reply.code < 200){
        reply = read_reply();
    }
    if (reply.code >= 400){
        throw FtpError(reply.code, reply.text);
    }
}


}
}
