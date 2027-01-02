/*  AIPlaysAll Nintendo 3DS: reads the memory of a game, through Luma3DS
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <atomic>
#include <chrono>
#include <mutex>
#include <thread>
#include <QElapsedTimer>
#include <QHostAddress>
#include <QTcpServer>
#include <QTcpSocket>
#include <QXmlStreamReader>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/Color.h"
#include "Common/Cpp/Logging/AbstractLogger.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "AIPlaysAll_3DSMemory.h"
#include "AIPlaysAll_PoolThread.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace ThreeDS{


//  ---- What goes over the network

namespace{

uint8_t checksum_of(const QByteArray& text){
    uint8_t sum = 0;
    for (const char c : text){
        sum = (uint8_t)(sum + (uint8_t)c);
    }
    return sum;
}

double steady_ms(){
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

//  What a reading may ask for at once: its answer has to fit in one packet.
constexpr size_t MOST_BYTES = 512;

constexpr int ANSWER_MS = 5000;
//  The same while it is in a game. A network that is gone for a while comes back by
//  itself, and a second connection could not get into a game that the first is in.
constexpr int PATIENT_MS = 20000;
//  A reading that took longer says too little about when it was.
constexpr double LATE_MS = 1500;
//  Some megabytes of an older 3DS.
constexpr int SEARCH_MS = 60000;

}

QByteArray debugger_packet(const QByteArray& text){
    return "$" + text + "#" + QByteArray::number(checksum_of(text), 16).rightJustified(2, '0');
}

bool take_debugger_packet(QByteArray& received, QByteArray& text){
    const qsizetype start = received.indexOf('$');
    if (start < 0){
        //  (Only the "+" that say that a packet arrived.)
        received.clear();
        return false;
    }
    const qsizetype end = received.indexOf('#', start);
    if (end < 0 || end + 2 >= received.size()){
        return false;
    }
    text.clear();
    for (qsizetype c = start + 1; c < end; c++){
        if (received[c] == '}' && c + 1 < end){
            c++;
            text += (char)(received[c] ^ 0x20);
        }else{
            text += received[c];
        }
    }
    received.remove(0, end + 3);
    return true;
}

std::vector<Process> processes_of(const QByteArray& xml){
    std::vector<Process> ret;
    QXmlStreamReader reader(xml);
    Process process;
    while (!reader.atEnd()){
        (void)reader.readNext();
        if (!reader.isStartElement()){
            continue;
        }
        if (reader.name() == QLatin1String("item")){
            process = Process();
        }else if (reader.name() == QLatin1String("column")){
            const QString name = reader.attributes().value("name").toString();
            const QString value = reader.readElementText().trimmed();
            if (name == "pid"){
                process.pid = value.toUInt();
            }else if (name == "command"){
                process.name = value.toStdString();
                ret.emplace_back(process);
            }
        }
    }
    return ret;
}


//  ---- The client

struct Debugger::Socket{
    QTcpSocket socket;
};

Debugger::Debugger(Logger& logger, QString host, int first_port)
    : m_logger(logger)
    , m_host(std::move(host))
    , m_first_port(first_port)
    , m_socket(std::make_unique<Socket>())
{}
Debugger::~Debugger(){
    //  (Without "D": Luma3DS lets the game go when the connection closes, and "D" just
    //  while a thread of the game says something can make its debugger hang.)
    m_socket->socket.disconnectFromHost();
    if (m_socket->socket.state() != QAbstractSocket::UnconnectedState){
        (void)m_socket->socket.waitForDisconnected(500);
    }
}

void Debugger::fail(const std::string& why){
    m_error = why;
}

bool Debugger::connected() const{
    return m_socket->socket.state() == QAbstractSocket::ConnectedState;
}

std::string no_way_in_text(const std::string& host, const std::string& reasons, bool anybody){
    if (!anybody){
        //  (Luma3DS keeps the Wi-Fi on, and the 3DS awake, only while one of the two is on:
        //  miniSocLockState() in minisoc.c and the sleep query in main.c of its Rosalina.)
        return
            "Nothing answers at " + host + " for the debugger of Luma3DS (" + reasons + "). Open the game on the 3DS first, and then the "
            "Rosalina menu: L, DOWN and SELECT. Turn on \"Start InputRedirection\" under Miscellaneous options and \"Enable debugger\" under "
            "Debugger options: Luma3DS keeps the Wi-Fi on while they are on. The address of the 3DS is then at the top right of that menu. "
            "Is it the same as in the setup?";
    }
    return
        "The debugger of Luma3DS does not let the program in at " + host + " (" + reasons + "). Turn it on in the Rosalina menu of the 3DS: "
        "L, DOWN and SELECT, then Debugger options, \"Enable debugger\". Is it on already? Then choose \"Disable debugger\" and "
        "\"Enable debugger\" again. It is off after a restart, and an older 3DS or 2DS restarts when a big game opens or closes.";
}

namespace{

//  Held by who connects to the debugger.
std::mutex& connecting(){
    static std::mutex lock;
    return lock;
}
std::atomic<int64_t>& memory_read_at(){
    static std::atomic<int64_t> at{-1};
    return at;
}

}

bool debugger_is_on(const QString& host, int msec, int first_port){
    std::unique_lock<std::mutex> lg(connecting(), std::try_to_lock);
    if (!lg.owns_lock()){
        return false;
    }
    QTcpSocket socket;
    socket.connectToHost(host, (quint16)first_port);
    if (!socket.waitForConnected(msec)){
        return false;
    }
    socket.disconnectFromHost();
    if (socket.state() != QAbstractSocket::UnconnectedState){
        (void)socket.waitForDisconnected(msec);
    }
    return true;
}

int64_t since_memory_read_ms(){
    const int64_t at = memory_read_at();
    return at < 0 ? -1 : (int64_t)steady_ms() - at;
}

bool Debugger::connect(CancellableScope& scope){
    std::lock_guard<std::mutex> lg(connecting());
    //  What each of the ports said.
    std::string reasons;
    bool anybody = false;
    QString why;
    for (int port = m_first_port; port < m_first_port + DEBUGGER_PORTS; port++){
        scope.throw_if_cancelled();
        if (!why.isEmpty()){
            reasons += "port " + std::to_string(port - 1) + ": " + why.toStdString() + "; ";
        }
        QTcpSocket& socket = m_socket->socket;
        socket.abort();
        m_received.clear();
        m_acknowledge = true;
        m_attached = false;
        m_running = false;
        socket.connectToHost(m_host, (quint16)port);
        if (!socket.waitForConnected(3000)){
            why = socket.errorString();
            anybody = anybody || socket.error() == QAbstractSocket::ConnectionRefusedError;
            continue;
        }
        anybody = true;
        socket.setSocketOption(QAbstractSocket::LowDelayOption, 1);
        //  "!": it may get into a process that runs already.
        QByteArray answer;
        if (!ask(&scope, "!", answer, ANSWER_MS)){
            //  (Taken by another client: that one is let in, and then sent away.)
            why = "no answer";
            continue;
        }
        if (answer != "OK"){
            why = "it answers \"" + QString::fromLatin1(answer.left(40)) + "\"";
            continue;
        }
        //  Whether it is in a process already: who chooses one in the list of processes
        //  of the Rosalina menu gives it this port. (Closing it lets that go on.)
        if (!ask(&scope, "?", answer, ANSWER_MS)){
            why = "no answer";
            continue;
        }
        //  ("W": in none. "X" as well: the last one that it was in was closed by force, and
        //  Luma3DS says so until it gets into another.)
        if (!answer.startsWith('W') && !answer.startsWith('X')){
            why = "it is in another process";
            continue;
        }
        if (!ask(&scope, "QStartNoAckMode", answer, ANSWER_MS)){
            why = "no answer";
            continue;
        }
        //  (That "OK" got its "+" already. One more, and Luma3DS closes the connection.)
        m_acknowledge = answer != "OK";
        m_error.clear();
        return true;
    }
    reasons += "port " + std::to_string(m_first_port + DEBUGGER_PORTS - 1) + ": " + why.toStdString();
    fail(no_way_in_text(m_host.toStdString(), reasons, anybody));
    m_socket->socket.abort();
    return false;
}

void Debugger::write(const QByteArray& bytes){
    //  (In one piece: Luma3DS takes a packet that comes in two for a broken one.)
    if (!connected()){
        return;
    }
    (void)m_socket->socket.write(bytes);
    (void)m_socket->socket.waitForBytesWritten(ANSWER_MS);
}

bool Debugger::receive(CancellableScope* scope, QByteArray& text, int msec){
    QElapsedTimer timer;
    timer.start();
    for (;;){
        if (take_debugger_packet(m_received, text)){
            if (m_acknowledge){
                write("+");
            }
            return true;
        }
        const qint64 left = msec - timer.elapsed();
        if (left <= 0 || !connected()){
            return false;
        }
        if (scope != nullptr){
            scope->throw_if_cancelled();
        }
        if (m_socket->socket.bytesAvailable() > 0 || m_socket->socket.waitForReadyRead((int)std::min<qint64>(left, 100))){
            m_received += m_socket->socket.readAll();
        }
    }
}

bool Debugger::about_the_process(const QByteArray& text){
    if (text.isEmpty()){
        return false;
    }
    switch (text[0]){
    case 'W':
    case 'X':
        //  It ended (the game was closed, or reset itself).
        m_attached = false;
        m_running = false;
        return true;
    case 'T':
    case 'S':
        if (m_holding){
            m_holding = false;
            m_running = false;
            //  (Not from now: it stopped when that came in, and goes on when the "c"
            //  comes in. The way there is as long both times.)
            m_held_since = m_asked_to_hold;
        }else{
            //  It says that for a thread that starts or ends too, and lets the
            //  game go on by itself then: to be sure it is told to.
            m_stopped = true;
        }
        return true;
    case 'O':
        //  Text of the process itself. ("OK" is an answer.)
        return text != "OK";
    default:
        return false;
    }
}

bool Debugger::ask(CancellableScope* scope, const QByteArray& text, QByteArray& answer, int msec){
    if (!connected()){
        give_up("The connection with the debugger of Luma3DS is gone.");
        return false;
    }
    hear();
    write(debugger_packet(text));
    QElapsedTimer timer;
    timer.start();
    while (receive(scope, answer, msec - (int)timer.elapsed())){
        if (!about_the_process(answer)){
            return true;
        }
        if (text.startsWith("vAttach") || text == "?"){
            //  There it is the answer.
            return true;
        }
    }
    give_up(connected() ? "The debugger of Luma3DS did not answer." : "The connection with the debugger of Luma3DS is gone.");
    return false;
}
void Debugger::hear(){
    if (m_socket->socket.bytesAvailable() > 0 || m_socket->socket.waitForReadyRead(0)){
        m_received += m_socket->socket.readAll();
    }
    QByteArray text;
    while (take_debugger_packet(m_received, text)){
        if (m_acknowledge){
            write("+");
        }
        (void)about_the_process(text);
    }
}

std::string Debugger::document(CancellableScope& scope, const char* name){
    QByteArray ret;
    while (ret.size() < 100000){
        QByteArray answer;
        const QByteArray from = QByteArray::number(ret.size(), 16);
        if (!ask(&scope, "qXfer:osdata:read:" + QByteArray(name) + ":" + from + ",300", answer, ANSWER_MS)){
            //  (Half of it would say that something is not there.)
            return std::string();
        }
        if (answer.isEmpty()){
            break;
        }
        if (answer[0] != 'm' && answer[0] != 'l'){
            break;
        }
        ret += answer.mid(1);
        if (answer[0] == 'l' || answer.size() == 1){
            break;
        }
    }
    return ret.toStdString();
}
std::string Debugger::luma_version(CancellableScope& scope){
    //  (A document too: what is between its tags.)
    QString text;
    QXmlStreamReader reader(QByteArray::fromStdString(document(scope, "cfwversion")));
    while (!reader.atEnd()){
        (void)reader.readNext();
        if (reader.isCharacters() && !reader.isWhitespace()){
            text += (text.isEmpty() ? "" : " ") + reader.text().toString().trimmed();
        }
    }
    return text.left(200).toStdString();
}
std::vector<Process> Debugger::processes(CancellableScope& scope){
    return processes_of(QByteArray::fromStdString(document(scope, "processes")));
}

bool Debugger::attach(CancellableScope& scope, uint32_t pid){
    detach();
    QByteArray answer;
    if (!ask(&scope, "vAttach;" + QByteArray::number(pid, 16), answer, 10000)){
        return false;
    }
    if (answer.isEmpty() || (answer[0] != 'T' && answer[0] != 'S')){
        fail("Luma3DS did not get into the game (\"" + answer.left(40).toStdString() + "\").");
        return false;
    }
    m_attached = true;
    m_running = false;
    m_holding = false;
    m_stopped = false;
    m_held_since = steady_ms();
    //  (Everything that runs goes on, and not only the thread that was looked at.)
    (void)ask(&scope, "Hc0", answer, ANSWER_MS);
    go_on();
    return true;
}
void Debugger::go_on(){
    if (!m_attached || (m_running && !m_stopped)){
        return;
    }
    write(debugger_packet("c"));
    m_stopped = false;
    if (!m_running){
        m_running = true;
        m_held_ms += steady_ms() - m_held_since;
    }
}
void Debugger::detach(){
    if (!m_attached || !connected()){
        m_attached = false;
        return;
    }
    QByteArray answer;
    (void)ask(nullptr, "D", answer, 2000);
    m_attached = false;
    m_running = false;
}

//  Its answer can still come, and would be taken for that of the next question. (Luma3DS
//  lets the game go on when the connection closes.)
void Debugger::give_up(const std::string& why){
    m_socket->socket.abort();
    if (m_attached && !m_running){
        m_held_ms += steady_ms() - m_held_since;
    }
    m_attached = false;
    fail(why);
}

bool Debugger::hold(CancellableScope& scope){
    hear();
    if (!m_attached){
        fail("The game is not there any more.");
        return false;
    }
    go_on();
    m_asked_to_hold = steady_ms();
    write(QByteArray(1, '\x03'));
    m_holding = true;
    QByteArray text;
    QElapsedTimer timer;
    timer.start();
    while (m_attached && m_running && timer.elapsed() < PATIENT_MS && receive(&scope, text, PATIENT_MS - (int)timer.elapsed())){
        (void)about_the_process(text);
    }
    if (!m_attached){
        fail("The game is not there any more.");
        return false;
    }
    if (m_running){
        m_holding = false;
        give_up("The game could not be held to read its memory.");
        return false;
    }
    return true;
}

bool Debugger::read_once(
    CancellableScope& scope, uint32_t address, size_t size, std::vector<uint8_t>& bytes, double& ms, bool& refused
){
    refused = false;
    const double sent = game_ms();
    QByteArray answer;
    if (!ask(&scope, "m" + QByteArray::number(address, 16) + "," + QByteArray::number((qulonglong)size, 16), answer, PATIENT_MS)){
        return false;
    }
    if (!m_attached){
        fail("The game is not there any more.");
        return false;
    }
    ms = (sent + game_ms()) / 2;
    const QByteArray raw = QByteArray::fromHex(answer);
    if (answer.size() != (qsizetype)(2 * size) || raw.size() != (qsizetype)size){
        refused = true;
        fail("Luma3DS could not read the memory at " + QByteArray::number(address, 16).toStdString() + " (\"" + answer.left(16).toStdString() + "\").");
        return false;
    }
    bytes.assign(raw.begin(), raw.end());
    memory_read_at() = (int64_t)steady_ms();
    return true;
}

bool Debugger::read(CancellableScope& scope, uint32_t address, size_t size, std::vector<uint8_t>& bytes, double& ms){
    if (!m_attached){
        fail("The program is not in a game on the 3DS.");
        return false;
    }
    if (size > MOST_BYTES){
        fail("Too much at once.");
        return false;
    }
    bool refused = false;
    if (!m_holds){
        bool ok = false;
        bool stopped = false;
        for (int tries = 0; tries < 3; tries++){
            const double sent = steady_ms();
            ok = read_once(scope, address, size, bytes, ms, refused);
            stopped = m_stopped;
            go_on();
            if (!ok || steady_ms() - sent < LATE_MS){
                break;
            }
        }
        if (ok){
            m_read_running = m_read_running || !stopped;
            return true;
        }
        if (!refused || !m_attached || m_read_running){
            return false;
        }
        //  Not while it runs, then?
    }
    if (!hold(scope)){
        return false;
    }
    const bool ok = read_once(scope, address, size, bytes, ms, refused);
    go_on();
    if (ok && !m_holds){
        m_holds = true;
        m_logger.log("Luma3DS reads the memory only while the game is held: it stands still for a moment at every reading.", COLOR_ORANGE);
    }
    return ok;
}

bool Debugger::search(CancellableScope& scope, uint32_t address, uint32_t length, const QByteArray& what, uint32_t& found){
    found = 0;
    if (!m_attached){
        fail("The program is not in a game on the 3DS.");
        return false;
    }
    //  (Luma3DS takes the bytes as they come, also when they were escaped.)
    for (const char byte : what){
        if (byte == '#' || byte == '$' || byte == '}' || byte == '*'){
            fail("Luma3DS cannot look for these bytes.");
            return false;
        }
    }
    if (m_holds && !hold(scope)){
        return false;
    }
    QByteArray answer;
    const bool ok = ask(
        &scope, "qSearch:memory:" + QByteArray::number(address, 16) + ";" + QByteArray::number(length, 16) + ";" + what, answer, SEARCH_MS
    );
    if (!ok){
        return false;
    }
    if (!m_attached){
        fail("The game is not there any more.");
        return false;
    }
    go_on();
    if (answer == "0"){
        return true;
    }
    bool number = false;
    if (answer.startsWith("1,")){
        found = answer.mid(2).toUInt(&number, 16);
    }
    if (!number){
        found = 0;
        fail("Luma3DS could not search the memory (\"" + answer.left(16).toStdString() + "\").");
        return false;
    }
    return true;
}

double Debugger::game_ms() const{
    return (m_attached && !m_running ? m_held_since : steady_ms()) - m_held_ms;
}


//  ---- The tests

namespace{

//  A made-up Luma3DS, on a port of this computer.
class MadeUpLuma{
public:
    //  "running": it reads while the game runs.
    explicit MadeUpLuma(bool running)
        : m_reads_running(running)
        , m_thread([this]{ serve(); })
    {
        while (m_port == 0){
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
    }
    ~MadeUpLuma(){
        m_stop = true;
        m_thread.join();
    }
    int port() const{ return m_port; }

    //  The game is reset: it ends, and comes back with another number.
    void reset_the_game(bool by_force){
        m_by_force = by_force;
        m_reset = true;
    }
    std::atomic<int> held{0};
    std::atomic<bool> let_go{false};

private:
    void serve(){
        QTcpServer server;
        m_port = server.listen(QHostAddress::LocalHost, 0) ? server.serverPort() : -1;
        while (!m_stop){
            if (!server.waitForNewConnection(20)){
                continue;
            }
            std::unique_ptr<QTcpSocket> client(server.nextPendingConnection());
            talk(*client);
            let_go = true;
        }
    }
    void send(QTcpSocket& client, const QByteArray& text){
        (void)client.write(debugger_packet(text));
        (void)client.waitForBytesWritten(1000);
    }
    void talk(QTcpSocket& client){
        QByteArray received;
        //  As in GDB_ReceivePacket: in the packet after the "OK" the "+" ends, and one
        //  that comes later closes the connection.
        bool acknowledge = true;
        bool soon_without = false;
        bool attached = false;
        bool running = false;
        bool said = false;
        while (!m_stop && client.state() == QAbstractSocket::ConnectedState){
            if (m_reset && attached && running){
                m_reset = false;
                attached = false;
                m_pid++;
                m_ended = m_by_force ? "X0f" : "W00";
                send(client, m_ended);
            }
            if (client.bytesAvailable() == 0 && !client.waitForReadyRead(10)){
                continue;
            }
            received += client.readAll();
            QByteArray text;
            while (!received.isEmpty()){
                if (received[0] == '\x03'){
                    received.remove(0, 1);
                    if (attached && running){
                        running = false;
                        held++;
                        send(client, "T02thread:1;");
                    }
                    continue;
                }
                if (received[0] == '+'){
                    if (!acknowledge || received.startsWith("++")){
                        client.abort();
                        return;
                    }
                    if (received.size() == 1){
                        break;
                    }
                    received.remove(0, 1);
                }
                if (!take_debugger_packet(received, text)){
                    break;
                }
                if (acknowledge){
                    (void)client.write("+");
                }
                if (soon_without){
                    acknowledge = false;
                }
                if (text == "!" || text.startsWith("Hc")){
                    send(client, "OK");
                }else if (text == "?"){
                    //  (How the last one ended: also on another connection.)
                    send(client, attached ? QByteArray("T05thread:1;") : m_ended);
                }else if (text == "QStartNoAckMode"){
                    send(client, "OK");
                    soon_without = true;
                }else if (text.startsWith("qXfer:osdata:read:processes:")){
                    const QByteArray xml =
                        "<?xml version=\"1.0\"?><!DOCTYPE target SYSTEM \"osdata.dtd\"><osdata type=\"processes\">"
                        "<item><column name=\"pid\">12</column><column name=\"command\">menu</column></item>"
                        "<item><column name=\"pid\">" + QByteArray::number(m_pid) + "</column><column name=\"command\">momiji</column></item></osdata>";
                    //  In two pieces, as a long one comes.
                    const int from = text.mid(28, text.indexOf(',') - 28).toInt(nullptr, 16);
                    send(client, from == 0 ? "m" + xml.left(120) : "l" + xml.mid(from));
                }else if (text.startsWith("vAttach;")){
                    attached = text.mid(8).toInt(nullptr, 16) == m_pid;
                    running = false;
                    if (attached){
                        m_ended = "W00";
                    }
                    send(client, attached ? "T05thread:1;" : "E01");
                }else if (text == "c"){
                    running = true;
                    //  The game says something, and a thread of it starts.
                    send(client, "O" + QByteArray("hello").toHex());
                    if (!said){
                        said = true;
                        send(client, "T05thread:2;create:;");
                    }
                }else if (text.startsWith('m')){
                    const qsizetype comma = text.indexOf(',');
                    const uint32_t address = text.mid(1, comma - 1).toUInt(nullptr, 16);
                    const uint32_t size = text.mid(comma + 1).toUInt(nullptr, 16);
                    if (!attached || (running && !m_reads_running) || address < 0x1000){
                        send(client, "E0e");
                        continue;
                    }
                    QByteArray bytes;
                    for (uint32_t c = 0; c < size; c++){
                        bytes += (char)((address + c) & 0xff);
                    }
                    send(client, bytes.toHex());
                }else if (text.startsWith("qSearch:memory:")){
                    //  (What it looks for can have a ";" of its own.)
                    const qsizetype first = text.indexOf(';');
                    const qsizetype second = text.indexOf(';', first + 1);
                    const uint32_t from = text.mid(15, first - 15).toUInt(nullptr, 16);
                    const uint32_t length = text.mid(first + 1, second - first - 1).toUInt(nullptr, 16);
                    const QByteArray what = text.mid(second + 1);
                    QByteArray answer = attached && (!running || m_reads_running) ? "0" : "E0e";
                    for (uint32_t at = from; answer == "0" && at < from + length; at++){
                        bool same = true;
                        for (qsizetype c = 0; c < what.size(); c++){
                            same &= what[c] == (char)((at + (uint32_t)c) & 0xff);
                        }
                        if (same){
                            answer = "1," + QByteArray::number(at, 16);
                        }
                    }
                    send(client, answer);
                }else if (text == "D"){
                    attached = false;
                    send(client, "OK");
                }else{
                    send(client, "");
                }
            }
        }
        client.abort();
    }

    const bool m_reads_running;
    std::atomic<int> m_port{0};
    std::atomic<bool> m_stop{false};
    std::atomic<bool> m_reset{false};
    std::atomic<bool> m_by_force{false};
    //  (Of the thread.)
    int m_pid = 41;
    QByteArray m_ended = "W00";
    PoolThread m_thread;
};

class Test_ThreeDSMemory : public UnitTest{
public:
    Test_ThreeDSMemory()
        : UnitTest("AIPlaysAll::ThreeDS - the debugger of Luma3DS: into a game, and its memory")
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        std::string failures;
        auto check = [&](bool ok, const std::string& what){
            if (!ok){
                failures += what + "\n";
            }
        };

        check(debugger_packet("OK") == "$OK#9a" && debugger_packet("") == "$#00", "the packets");
        QByteArray received = "+$a}\x03" "b#";
        QByteArray text;
        check(!take_debugger_packet(received, text), "not whole yet");
        received += "00$c#63+";
        check(take_debugger_packet(received, text) && text == "a#b", "an escaped character");
        check(take_debugger_packet(received, text) && text == "c" && !take_debugger_packet(received, text), "the next packet");
        check(processes_of("").empty(), "no processes");
        check(no_way_in_text("10.0.0.9", "port 4000: no", false).starts_with("Nothing answers at 10.0.0.9 for the debugger of Luma3DS (port 4000: no)."), "nothing there");
        check(no_way_in_text("10.0.0.9", "port 4000: no", true).starts_with("The debugger of Luma3DS does not let the program in at 10.0.0.9 (port 4000: no)."), "the debugger is off");

        for (const bool running : {true, false}){
            const std::string which = running ? " (reads while it runs)" : " (holds it)";
            MadeUpLuma luma(running);
            {
                Debugger debugger(logger, "127.0.0.1", luma.port());
                check(debugger.connect(scope), "connects" + which + ": " + debugger.error());
                std::vector<Process> processes = debugger.processes(scope);
                check(processes.size() == 2 && processes.back().name == "momiji" && processes.back().pid == 41, "the processes" + which);
                check(!debugger.attach(scope, 99), "there is no such process" + which);
                check(debugger.attach(scope, 41) && debugger.attached(), "into the game" + which + ": " + debugger.error());
                std::vector<uint8_t> bytes;
                double first = 0;
                double second = 0;
                check(
                    debugger.read(scope, 0x32663bf0, 4, bytes, first) && bytes == std::vector<uint8_t>{0xf0, 0xf1, 0xf2, 0xf3},
                    "reads" + which + ": " + debugger.error()
                );
                check(debugger.read(scope, 0x33000000, 512, bytes, second) && bytes.size() == 512, "reads much" + which);
                check(second >= first, "the clock goes on" + which);
                check(debugger.holds_the_game() == !running && (luma.held == 0) == running, "whether it holds the game" + which);
                check(!debugger.read(scope, 0x10, 4, bytes, first) && debugger.attached(), "a place that cannot be read" + which);
                check(debugger.read(scope, 0x33000000, 4, bytes, first), "goes on after that" + which);
                uint32_t found = 0;
                check(
                    debugger.search(scope, 0x33000100, 0x1000, ":;<", found) && found == 0x3300013a,
                    "looks for bytes" + which + ": " + debugger.error()
                );
                check(debugger.search(scope, 0x33000100, 0x1000, ";:", found) && found == 0, "bytes that are nowhere" + which);
                check(!debugger.search(scope, 0x33000100, 0x1000, "#", found), "bytes that Luma3DS cannot look for" + which);
                check(since_memory_read_ms() >= 0 && since_memory_read_ms() < 5000, "a moment ago" + which);

                luma.reset_the_game(false);
                std::this_thread::sleep_for(std::chrono::milliseconds(60));
                check(!debugger.read(scope, 0x33000000, 4, bytes, first) && !debugger.attached(), "the game is gone after a reset" + which);
                processes = debugger.processes(scope);
                check(processes.size() == 2 && processes.back().pid == 42, "it is back with another number" + which);
                check(debugger.attach(scope, 42) && debugger.read(scope, 0x33000000, 4, bytes, first), "into it again" + which);
                luma.reset_the_game(true);
                std::this_thread::sleep_for(std::chrono::milliseconds(60));
                check(!debugger.read(scope, 0x33000000, 4, bytes, first) && !debugger.attached(), "the game was closed by force" + which);
            }
            {
                Debugger debugger(logger, "127.0.0.1", luma.port());
                check(debugger.connect(scope), "connects after a game that was closed by force" + which + ": " + debugger.error());
                check(debugger.attach(scope, 43), "into the next one" + which + ": " + debugger.error());
                luma.let_go = false;
            }
            for (int c = 0; c < 200 && !luma.let_go; c++){
                std::this_thread::sleep_for(std::chrono::milliseconds(10));
            }
            check(luma.let_go, "lets the game go at the end" + which);
        }
        return failures.empty() ? UnitTestResult(true) : UnitTestResult(failures);
    }
};

}


void add_tests_ThreeDSMemory(UnitTestDatabase& database){
    database.add<Test_ThreeDSMemory>();
}


}
}
}
