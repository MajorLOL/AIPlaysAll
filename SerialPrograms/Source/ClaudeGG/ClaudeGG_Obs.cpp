/*  Claude GG OBS: the stream in OBS Studio, from the top bar
 *
 *  Part of Claude GG, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <memory>
#include <QApplication>
#include <QClipboard>
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDateTime>
#include <QDesktopServices>
#include <QDir>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLabel>
#include <QLineEdit>
#include <QPointer>
#include <QProcess>
#include <QPushButton>
#include <QRandomGenerator>
#include <QScrollArea>
#include <QUrl>
#include <QVBoxLayout>
#include "Common/Cpp/Color.h"
#include "Common/Cpp/Json/JsonValue.h"
#include "Common/Cpp/Logging/AbstractLogger.h"
#include "Common/Qt/Options/ConfigWidget.h"
#include "CommonFramework/GlobalAutoPaths.h"
#include "CommonFramework/Logging/Logger.h"
#include "ClaudeGG/Assistant/Assistant_Settings.h"
#include "ClaudeGG_Language.h"
#include "ClaudeGG_TwitchOverlay.h"
#include "ClaudeGG_TwitchStream.h"
#include "ClaudeGG_Obs.h"

namespace PokemonAutomation{
namespace ClaudeGG{
namespace Obs{

namespace{

const char* const SETTINGS_FILE = "ClaudeGG-OBS.json";
const char* const PASSWORD_FILE = "ClaudeGG-OBS-Password.json";
const char* const WEBSOCKET_GUID = "258EAFA5-E914-47DA-95CA-C5AB0DC85B11";
//  The name of the Browser source that "Add the overlay to OBS" makes.
const char* const OVERLAY_SOURCE = "Claude GG overlay";
//  How long Start stream waits for an OBS that it opened.
const int64_t OPEN_WAIT_MS = 60 * 1000;
//  A message larger than this is not OBS.
const qint64 MAX_MESSAGE = 16 * 1024 * 1024;

//  The protocol's numbers (obs-websocket 5).
const int OP_HELLO = 0;
const int OP_IDENTIFY = 1;
const int OP_IDENTIFIED = 2;
const int OP_EVENT = 5;
const int OP_REQUEST = 6;
const int OP_RESPONSE = 7;
//  The events of the outputs (the stream starts and stops).
const int SUBSCRIBE_OUTPUTS = 1 << 6;
//  Close codes of OBS.
const int CLOSE_AUTHENTICATION_FAILED = 4009;

Assistant::SecretStore make_password_store(){
    return Assistant::SecretStore(QString::fromStdString(SETTINGS_PATH()) + PASSWORD_FILE);
}

int64_t now_ms(){
    return QDateTime::currentMSecsSinceEpoch();
}

QString settings_file(){
    return QString::fromStdString(SETTINGS_PATH()) + SETTINGS_FILE;
}

}



//  ---------------------------------------------------------------------
//  The settings
//  ---------------------------------------------------------------------

ObsOption::ObsOption()
    : GroupOption("OBS Studio", LockMode::UNLOCK_WHILE_RUNNING)
    , TEXT(
        "<b>Once, in OBS:</b> Tools &gt; WebSocket Server Settings &gt; <i>Enable WebSocket server</i>. "
        "<i>Show Connect Info</i> shows the port and the password: save the password above. "
        "OBS itself streams to Twitch: in OBS, Settings &gt; Stream &gt; Service <i>Twitch</i> and "
        "<i>Connect Account</i>."
    )
    , CONNECT(
        "<b>Connect to OBS:</b><br>Claude GG shows how the stream goes in the top bar, and Start stream "
        "starts it.",
        LockMode::UNLOCK_WHILE_RUNNING,
        true
    )
    , HOST(
        false,
        "<b>Computer with OBS:</b><br>127.0.0.1 is this computer.",
        LockMode::UNLOCK_WHILE_RUNNING,
        "127.0.0.1",
        "127.0.0.1"
    )
    , PORT(
        "<b>Port of the WebSocket server:</b>",
        LockMode::UNLOCK_WHILE_RUNNING,
        OBS_PORT_DEFAULT, 1, 65535
    )
    , OPEN_OBS(
        "<b>Open OBS for Start stream:</b><br>When OBS is closed, Start stream opens it and starts the stream "
        "once it is ready.",
        LockMode::UNLOCK_WHILE_RUNNING,
        true
    )
    , OBS_PATH(
        false,
        "<b>Where OBS is:</b><br>obs64.exe.",
        LockMode::UNLOCK_WHILE_RUNNING,
        "C:\\Program Files\\obs-studio\\bin\\64bit\\obs64.exe",
        "C:\\Program Files\\obs-studio\\bin\\64bit\\obs64.exe"
    )
    , ASK_BEFORE_STOP(
        "<b>Ask before the stream stops:</b><br>A click on the live button in the top bar asks first.",
        LockMode::UNLOCK_WHILE_RUNNING,
        true
    )
{
    PA_ADD_OPTION(CONNECT);
    PA_ADD_OPTION(HOST);
    PA_ADD_OPTION(PORT);
    PA_ADD_OPTION(OPEN_OBS);
    PA_ADD_OPTION(OBS_PATH);
    PA_ADD_OPTION(ASK_BEFORE_STOP);
    PA_ADD_STATIC(TEXT);
}

ObsOption& obs_settings(){
    static ObsOption* settings = []{
        ObsOption* option = new ObsOption();
        try{
            const std::string path = settings_file().toStdString();
            if (QFileInfo::exists(settings_file())){
                option->load_json(load_json_file(path));
            }
        }catch (...){
            global_logger_tagged().log("OBS: its settings could not be read; the standard ones are used.", COLOR_ORANGE);
        }
        return option;
    }();
    return *settings;
}

void save_obs_settings(){
    try{
        QDir().mkpath(QString::fromStdString(SETTINGS_PATH()));
        obs_settings().to_json().dump(settings_file().toStdString());
    }catch (...){
        global_logger_tagged().log("OBS: its settings could not be written.", COLOR_RED);
    }
}

QString obs_password(){
    return make_password_store().get(Assistant::Secret::OBS_PASSWORD);
}
bool set_obs_password(const QString& password, QString& error){
    Assistant::SecretStore store = make_password_store();
    return store.set(Assistant::Secret::OBS_PASSWORD, password.trimmed(), error);
}


QString state_text(State state){
    switch (state){
    case State::OFF:            return tr_ui("Not connected to OBS");
    case State::NO_OBS:         return tr_ui("OBS does not answer");
    case State::CONNECTING:     return tr_ui("Connecting to OBS...");
    case State::OPENING_OBS:    return tr_ui("Opening OBS...");
    case State::NO_PASSWORD:    return tr_ui("OBS asks for its password");
    case State::WRONG_PASSWORD: return tr_ui("The password of OBS is wrong");
    case State::READY:          return tr_ui("Ready, not live");
    case State::STARTING:       return tr_ui("Starting...");
    case State::LIVE:           return tr_ui("Live");
    case State::RECONNECTING:   return tr_ui("Reconnecting...");
    case State::STOPPING:       return tr_ui("Stopping...");
    }
    return QString();
}

QString duration_text(int64_t ms){
    const int64_t seconds = std::max<int64_t>(0, ms / 1000);
    const int64_t h = seconds / 3600;
    const int64_t m = seconds / 60 % 60;
    const int64_t s = seconds % 60;
    if (h > 0){
        return QString("%1:%2:%3").arg(h).arg(m, 2, 10, QChar('0')).arg(s, 2, 10, QChar('0'));
    }
    return QString("%1:%2").arg(m).arg(s, 2, 10, QChar('0'));
}



//  ---------------------------------------------------------------------
//  The WebSocket bits
//  ---------------------------------------------------------------------

QByteArray websocket_accept(const QByteArray& key){
    return QCryptographicHash::hash(key + WEBSOCKET_GUID, QCryptographicHash::Sha1).toBase64();
}

QString obs_authentication(const QString& password, const QString& salt, const QString& challenge){
    const QByteArray secret = QCryptographicHash::hash((password + salt).toUtf8(), QCryptographicHash::Sha256).toBase64();
    return QString::fromLatin1(
        QCryptographicHash::hash(secret + challenge.toUtf8(), QCryptographicHash::Sha256).toBase64()
    );
}

namespace{
//  A byte of a frame (not a constant cast: MSVC warns when one is cut).
char frame_byte(qint64 value){
    return static_cast<char>(static_cast<uint8_t>(value & 0xff));
}
}

QByteArray client_frame(int opcode, const QByteArray& payload, const QByteArray& mask){
    QByteArray frame;
    frame.append(frame_byte(0x80 | (opcode & 0x0f)));
    const qint64 size = payload.size();
    if (size < 126){
        frame.append(frame_byte(0x80 | size));
    }else if (size < 65536){
        frame.append(frame_byte(0x80 | 126));
        frame.append(frame_byte(size >> 8));
        frame.append(frame_byte(size));
    }else{
        frame.append(frame_byte(0x80 | 127));
        for (int shift = 56; shift >= 0; shift -= 8){
            frame.append(frame_byte(size >> shift));
        }
    }
    frame.append(mask.left(4));
    QByteArray masked = payload;
    for (qint64 c = 0; c < masked.size(); c++){
        masked[c] = (char)(masked[c] ^ mask[c % 4]);
    }
    frame.append(masked);
    return frame;
}

bool read_frame(const QByteArray& buffer, bool& fin, int& opcode, QByteArray& payload, int& used){
    if (buffer.size() < 2){
        return false;
    }
    const uint8_t b0 = (uint8_t)buffer[0];
    const uint8_t b1 = (uint8_t)buffer[1];
    fin = (b0 & 0x80) != 0;
    opcode = b0 & 0x0f;
    const bool masked = (b1 & 0x80) != 0;
    qint64 size = b1 & 0x7f;
    qint64 pos = 2;
    if (size == 126){
        if (buffer.size() < 4){
            return false;
        }
        size = ((qint64)(uint8_t)buffer[2] << 8) | (uint8_t)buffer[3];
        pos = 4;
    }else if (size == 127){
        if (buffer.size() < 10){
            return false;
        }
        size = 0;
        for (int c = 2; c < 10; c++){
            size = (size << 8) | (uint8_t)buffer[c];
        }
        pos = 10;
    }
    if (size < 0 || size > MAX_MESSAGE){
        //  Not OBS: taken as a close.
        opcode = 8;
        payload.clear();
        used = (int)buffer.size();
        return true;
    }
    QByteArray mask;
    if (masked){
        if (buffer.size() < pos + 4){
            return false;
        }
        mask = buffer.mid(pos, 4);
        pos += 4;
    }
    if (buffer.size() < pos + size){
        return false;
    }
    payload = buffer.mid(pos, size);
    if (masked){
        for (qint64 c = 0; c < payload.size(); c++){
            payload[c] = (char)(payload[c] ^ mask[c % 4]);
        }
    }
    used = (int)(pos + size);
    return true;
}

int run_obs_self_check(QString& log){
    int failed = 0;
    const auto check = [&](bool ok, const QString& what){
        log += (ok ? "  OK      " : "  FAILED  ") + what + "\n";
        if (!ok){
            failed++;
        }
    };
    //  RFC 6455, 1.3.
    check(websocket_accept("dGhlIHNhbXBsZSBub25jZQ==") == "s3pPLMBiTxaQ9kYGzzhZRbK+xOo=", "the answer of the WebSocket handshake");
    //  Two frames, one short and one with a 16-bit length, read back.
    const QByteArray mask("\x01\x02\x03\x04", 4);
    const QByteArray small = client_frame(1, "{\"op\":1}", mask);
    QByteArray big_text(300, 'x');
    const QByteArray big = client_frame(1, big_text, mask);
    bool fin = false;
    int opcode = 0;
    QByteArray payload;
    int used = 0;
    check(read_frame(small, fin, opcode, payload, used) && fin && opcode == 1 && payload == "{\"op\":1}" && used == small.size(),
        "a short masked frame is read back");
    check(read_frame(big, fin, opcode, payload, used) && payload == big_text && used == big.size(),
        "a frame of 300 bytes is read back");
    check(!read_frame(big.left(100), fin, opcode, payload, used), "half a frame waits for the rest");
    //  The same password, salt and challenge give the same answer, and
    //  another password another one.
    const QString a = obs_authentication("secret", "salt", "challenge");
    check(a.size() == 44 && a == obs_authentication("secret", "salt", "challenge") && a != obs_authentication("other", "salt", "challenge"),
        "the answer to OBS's password challenge");
    check(duration_text(3723000) == "1:02:03" && duration_text(65000) == "1:05", "the time of the stream");
    return failed;
}



//  ---------------------------------------------------------------------
//  The connection
//  ---------------------------------------------------------------------

Connection::Connection(QObject* parent)
    : QObject(parent)
    , m_socket(this)
    , m_retry(this)
    , m_poll(this)
{
    m_retry.setSingleShot(true);
    connect(&m_retry, &QTimer::timeout, this, [this]{
        connect_now();
    });
    m_poll.setInterval(500);
    connect(&m_poll, &QTimer::timeout, this, [this]{
        poll();
    });
    connect(&m_socket, &QTcpSocket::connected, this, [this]{
        on_connected();
    });
    connect(&m_socket, &QTcpSocket::readyRead, this, [this]{
        on_ready_read();
    });
    connect(&m_socket, &QTcpSocket::disconnected, this, [this]{
        on_disconnected();
    });
    connect(&m_socket, &QTcpSocket::errorOccurred, this, [this](QAbstractSocket::SocketError){
        if (m_socket.state() != QAbstractSocket::ConnectedState){
            on_disconnected();
        }
    });
    reconnect();
}

Connection::~Connection(){
    m_socket.abort();
}

bool Connection::connected() const{
    return m_identified && m_socket.state() == QAbstractSocket::ConnectedState;
}

void Connection::reconnect(){
    m_retry.stop();
    m_poll.stop();
    m_socket.abort();
    m_waiting.clear();
    m_identified = false;
    m_upgraded = false;
    if (!obs_settings().CONNECT){
        m_start_when_ready_until = 0;
        set_state(State::OFF);
        return;
    }
    connect_now();
}

void Connection::connect_now(){
    if (!obs_settings().CONNECT){
        set_state(State::OFF);
        return;
    }
    if (m_socket.state() != QAbstractSocket::UnconnectedState){
        return;
    }
    m_buffer.clear();
    m_fragments.clear();
    m_upgraded = false;
    m_identified = false;
    m_close_code = 0;
    if (m_status.state != State::OPENING_OBS){
        set_state(State::CONNECTING);
    }
    std::string host = obs_settings().HOST;
    if (host.empty()){
        host = "127.0.0.1";
    }
    m_socket.connectToHost(QString::fromStdString(host), (uint16_t)obs_settings().PORT);
}

void Connection::on_connected(){
    QByteArray random(16, '\0');
    for (int c = 0; c < random.size(); c++){
        random[c] = (char)QRandomGenerator::global()->bounded(256);
    }
    m_key = random.toBase64();
    std::string host = obs_settings().HOST;
    const QByteArray handshake =
        "GET / HTTP/1.1\r\n"
        "Host: " + QByteArray::fromStdString(host.empty() ? std::string("127.0.0.1") : host) + ":" +
        QByteArray::number((uint16_t)obs_settings().PORT) + "\r\n"
        "Upgrade: websocket\r\n"
        "Connection: Upgrade\r\n"
        "Sec-WebSocket-Key: " + m_key + "\r\n"
        "Sec-WebSocket-Version: 13\r\n"
        "Sec-WebSocket-Protocol: obswebsocket.json\r\n"
        "\r\n";
    m_socket.write(handshake);
}

void Connection::on_ready_read(){
    m_buffer += m_socket.readAll();
    if (!m_upgraded){
        const qsizetype end = m_buffer.indexOf("\r\n\r\n");
        if (end < 0){
            if (m_buffer.size() > 64 * 1024){
                drop(State::NO_OBS);
            }
            return;
        }
        const QByteArray head = m_buffer.left(end);
        m_buffer.remove(0, end + 4);
        const QByteArray accept = websocket_accept(m_key);
        if (!head.startsWith("HTTP/1.1 101") || !head.contains(accept)){
            m_status.error = "Something answers at that port, but it is not OBS's WebSocket server.";
            drop(State::NO_OBS);
            return;
        }
        m_upgraded = true;
    }
    while (true){
        bool fin = false;
        int opcode = 0;
        QByteArray payload;
        int used = 0;
        if (!read_frame(m_buffer, fin, opcode, payload, used)){
            return;
        }
        m_buffer.remove(0, used);
        if (opcode == 0){
            m_fragments += payload;
            if (fin){
                on_frame(m_fragment_opcode, m_fragments);
                m_fragments.clear();
            }
        }else if (opcode < 8 && !fin){
            m_fragment_opcode = opcode;
            m_fragments = payload;
        }else{
            on_frame(opcode, payload);
        }
        if (m_socket.state() != QAbstractSocket::ConnectedState){
            return;
        }
    }
}

void Connection::on_frame(int opcode, const QByteArray& payload){
    switch (opcode){
    case 1:{
        const QJsonDocument document = QJsonDocument::fromJson(payload);
        if (document.isObject()){
            on_message(document.object());
        }
        return;
    }
    case 8:
        if (payload.size() >= 2){
            m_close_code = ((uint8_t)payload[0] << 8) | (uint8_t)payload[1];
        }
        send_frame(8, payload.left(2));
        m_socket.disconnectFromHost();
        return;
    case 9:
        send_frame(10, payload);
        return;
    default:
        return;
    }
}

void Connection::on_message(const QJsonObject& message){
    const int op = message.value("op").toInt(-1);
    const QJsonObject d = message.value("d").toObject();
    switch (op){
    case OP_HELLO:{
        QJsonObject identify;
        identify["rpcVersion"] = 1;
        identify["eventSubscriptions"] = SUBSCRIBE_OUTPUTS;
        if (d.contains("authentication")){
            const QString password = obs_password();
            if (password.isEmpty()){
                drop(State::NO_PASSWORD);
                return;
            }
            const QJsonObject challenge = d.value("authentication").toObject();
            identify["authentication"] = obs_authentication(
                password, challenge.value("salt").toString(), challenge.value("challenge").toString()
            );
        }
        m_status.obs_version.clear();
        send_json(OP_IDENTIFY, identify);
        return;
    }
    case OP_IDENTIFIED:{
        m_identified = true;
        m_status.error.clear();
        global_logger_tagged().log("OBS: connected.", COLOR_BLUE);
        set_state(State::READY);
        const QString version = request("GetVersion");
        m_waiting[version] = [this](bool ok, const QString&, const QJsonObject& data){
            if (ok){
                m_status.obs_version = data.value("obsVersion").toString();
            }
        };
        poll();
        m_poll.start();
        //  Start stream was pressed while OBS was closed.
        if (m_start_when_ready_until != 0){
            const bool in_time = now_ms() < m_start_when_ready_until;
            m_start_when_ready_until = 0;
            if (in_time){
                start_stream();
            }
        }
        return;
    }
    case OP_EVENT:{
        if (d.value("eventType").toString() == "StreamStateChanged"){
            const QString state = d.value("eventData").toObject().value("outputState").toString();
            if (state == "OBS_WEBSOCKET_OUTPUT_STARTING"){
                set_state(State::STARTING);
            }else if (state == "OBS_WEBSOCKET_OUTPUT_STARTED" || state == "OBS_WEBSOCKET_OUTPUT_RECONNECTED"){
                set_state(State::LIVE);
            }else if (state == "OBS_WEBSOCKET_OUTPUT_RECONNECTING"){
                set_state(State::RECONNECTING);
            }else if (state == "OBS_WEBSOCKET_OUTPUT_STOPPING"){
                set_state(State::STOPPING);
            }else if (state == "OBS_WEBSOCKET_OUTPUT_STOPPED"){
                set_state(State::READY);
                m_status.live_ms = 0;
                m_status.kbps = 0;
                m_last_bytes = -1;
            }
        }
        return;
    }
    case OP_RESPONSE:{
        const QJsonObject status = d.value("requestStatus").toObject();
        on_response(
            d.value("requestType").toString(), d.value("requestId").toString(),
            status.value("result").toBool(), status.value("comment").toString(),
            d.value("responseData").toObject()
        );
        //  (A code of its own for the callers that want it.)
        return;
    }
    default:
        return;
    }
}

void Connection::on_response(const QString& type, const QString& id, bool ok, const QString& comment, const QJsonObject& data){
    auto iter = m_waiting.find(id);
    if (iter != m_waiting.end()){
        auto callback = std::move(iter->second);
        m_waiting.erase(iter);
        if (callback){
            callback(ok, comment, data);
        }
        return;
    }
    if (type == "GetStreamStatus" && ok){
        const bool active = data.value("outputActive").toBool();
        const bool reconnecting = data.value("outputReconnecting").toBool();
        m_status.live_ms = active ? (int64_t)data.value("outputDuration").toDouble() : 0;
        m_status.skipped_frames = (int64_t)data.value("outputSkippedFrames").toDouble();
        m_status.total_frames = (int64_t)data.value("outputTotalFrames").toDouble();
        const int64_t bytes = (int64_t)data.value("outputBytes").toDouble();
        const int64_t now = now_ms();
        if (active && m_last_bytes >= 0 && bytes >= m_last_bytes && now > m_last_bytes_ms){
            const double kbps = (double)(bytes - m_last_bytes) * 8.0 / (double)(now - m_last_bytes_ms);
            m_status.kbps = m_status.kbps <= 0 ? kbps : m_status.kbps * 0.7 + kbps * 0.3;
        }
        m_last_bytes = active ? bytes : -1;
        m_last_bytes_ms = now;
        if (!active){
            m_status.kbps = 0;
        }
        //  The events say when it starts and stops; this keeps it right when
        //  one was missed (and at the first look).
        if (active){
            if (reconnecting){
                set_state(State::RECONNECTING);
            }else if (m_status.state != State::STOPPING){
                set_state(State::LIVE);
            }
        }else if (m_status.state == State::LIVE || m_status.state == State::RECONNECTING){
            set_state(State::READY);
        }
        return;
    }
    if (type == "GetRecordStatus" && ok){
        m_status.recording = data.value("outputActive").toBool();
        return;
    }
    if (type == "GetCurrentProgramScene" && ok){
        m_status.scene = data.value("currentProgramSceneName").toString();
        return;
    }
    if ((type == "StartStream" || type == "StopStream") && !ok){
        m_status.error = QString(type == "StartStream" ? "OBS did not start the stream" : "OBS did not stop the stream");
        m_status.error += comment.isEmpty() ? QString(".") : ": " + comment;
        global_logger_tagged().log("OBS: " + m_status.error.toStdString(), COLOR_RED);
        set_state(State::READY);
        poll();
    }
}

void Connection::on_disconnected(){
    if (m_socket.state() == QAbstractSocket::ConnectedState){
        return;
    }
    const bool was_connected = m_identified;
    m_identified = false;
    m_upgraded = false;
    m_poll.stop();
    m_waiting.clear();
    State next = State::NO_OBS;
    if (m_close_code == CLOSE_AUTHENTICATION_FAILED){
        next = State::WRONG_PASSWORD;
    }else if (m_status.state == State::NO_PASSWORD || m_status.state == State::WRONG_PASSWORD){
        next = m_status.state;
    }else if (m_start_when_ready_until != 0 && now_ms() < m_start_when_ready_until){
        next = State::OPENING_OBS;
    }else if (m_start_when_ready_until != 0){
        m_start_when_ready_until = 0;
        m_status.error =
            "OBS did not answer in time. Is its WebSocket server on? (In OBS: Tools > WebSocket Server Settings.)";
    }
    if (was_connected){
        global_logger_tagged().log("OBS: the connection is gone.", COLOR_ORANGE);
    }
    m_status.live_ms = 0;
    m_status.kbps = 0;
    m_last_bytes = -1;
    set_state(obs_settings().CONNECT ? next : State::OFF);
    //  A password that is wrong is not tried again and again: the panel
    //  connects again when a new one is saved.
    if (!obs_settings().CONNECT || next == State::NO_PASSWORD || next == State::WRONG_PASSWORD){
        return;
    }
    m_retry.start(next == State::OPENING_OBS ? 1000 : 4000);
}

void Connection::drop(State state){
    set_state(state);
    m_socket.abort();
    on_disconnected();
}

void Connection::send_frame(int opcode, const QByteArray& payload){
    if (m_socket.state() != QAbstractSocket::ConnectedState){
        return;
    }
    QByteArray mask(4, '\0');
    for (int c = 0; c < 4; c++){
        mask[c] = (char)QRandomGenerator::global()->bounded(256);
    }
    m_socket.write(client_frame(opcode, payload, mask));
}

void Connection::send_json(int op, const QJsonObject& data){
    QJsonObject message;
    message["op"] = op;
    message["d"] = data;
    send_frame(1, QJsonDocument(message).toJson(QJsonDocument::Compact));
}

QString Connection::request(const QString& type, const QJsonObject& data){
    const QString id = QString("claudegg-%1").arg(m_next_id++);
    QJsonObject d;
    d["requestType"] = type;
    d["requestId"] = id;
    if (!data.isEmpty()){
        d["requestData"] = data;
    }
    send_json(OP_REQUEST, d);
    return id;
}

void Connection::poll(){
    if (!connected()){
        return;
    }
    request("GetStreamStatus");
    request("GetRecordStatus");
    request("GetCurrentProgramScene");
}

void Connection::set_state(State state){
    m_status.state = state;
}

bool Connection::open_obs(){
    const QString path = QString::fromStdString(obs_settings().OBS_PATH);
    if (path.isEmpty() || !QFileInfo::exists(path)){
        m_status.error = "OBS is not at the place that the panel OBS says (" + path + ").";
        return false;
    }
    //  OBS finds its files only when it starts in its own folder.
    if (!QProcess::startDetached(path, QStringList(), QFileInfo(path).absolutePath())){
        m_status.error = "OBS could not be opened.";
        return false;
    }
    global_logger_tagged().log("OBS: opened " + path.toStdString() + ".", COLOR_BLUE);
    return true;
}

bool Connection::start_stream(){
    m_status.error.clear();
    if (!obs_settings().CONNECT){
        m_status.error = "\"Connect to OBS\" is off, in the panel OBS.";
        return false;
    }
    if (connected()){
        if (m_status.state == State::LIVE || m_status.state == State::STARTING){
            return true;
        }
        global_logger_tagged().log("OBS: starting the stream.", COLOR_BLUE);
        set_state(State::STARTING);
        request("StartStream");
        return true;
    }
    if (m_status.state == State::NO_PASSWORD || m_status.state == State::WRONG_PASSWORD){
        return false;
    }
    //  OBS is closed: open it, and start once it answers.
    if (!obs_settings().OPEN_OBS){
        m_status.error = "OBS does not answer. Open OBS, and turn its WebSocket server on.";
        return false;
    }
    std::string host = obs_settings().HOST;
    if (!host.empty() && host != "127.0.0.1" && host != "localhost"){
        m_status.error = "OBS does not answer on " + QString::fromStdString(host) + ".";
        return false;
    }
    if (!open_obs()){
        return false;
    }
    m_start_when_ready_until = now_ms() + OPEN_WAIT_MS;
    set_state(State::OPENING_OBS);
    m_retry.start(3000);
    return true;
}

bool Connection::stop_stream(){
    m_status.error.clear();
    m_start_when_ready_until = 0;
    if (!connected()){
        return false;
    }
    global_logger_tagged().log("OBS: stopping the stream.", COLOR_BLUE);
    set_state(State::STOPPING);
    request("StopStream");
    return true;
}

void Connection::add_browser_source(const QString& url, int width, int height, std::function<void(bool ok, const QString& text)> done){
    if (!connected()){
        done(false, "Not connected to OBS.");
        return;
    }
    QJsonObject settings;
    settings["url"] = url;
    settings["width"] = width;
    settings["height"] = height;
    const QString scene_id = request("GetCurrentProgramScene");
    m_waiting[scene_id] = [this, settings, done](bool ok, const QString& comment, const QJsonObject& data){
        if (!ok){
            done(false, "OBS did not say which scene is shown: " + comment);
            return;
        }
        const QString scene = data.value("currentProgramSceneName").toString();
        QJsonObject create;
        create["sceneName"] = scene;
        create["inputName"] = OVERLAY_SOURCE;
        create["inputKind"] = "browser_source";
        create["inputSettings"] = settings;
        create["sceneItemEnabled"] = true;
        const QString create_id = request("CreateInput", create);
        m_waiting[create_id] = [this, settings, scene, done](bool created, const QString& why, const QJsonObject&){
            if (created){
                done(true, "Added to the scene \"" + scene + "\" of OBS, as \"" + OVERLAY_SOURCE + "\".");
                return;
            }
            //  There already: its address is set again.
            QJsonObject update;
            update["inputName"] = OVERLAY_SOURCE;
            update["inputSettings"] = settings;
            const QString update_id = request("SetInputSettings", update);
            m_waiting[update_id] = [why, done](bool updated, const QString& reason, const QJsonObject&){
                if (updated){
                    done(true, QString("OBS has \"") + OVERLAY_SOURCE + "\" already: its address is set again.");
                }else{
                    done(false, "OBS did not add it: " + (why.isEmpty() ? reason : why));
                }
            };
        };
    };
}

Connection& obs(){
    static QPointer<Connection> connection;
    if (connection.isNull()){
        connection = new Connection(QCoreApplication::instance());
    }
    return *connection;
}



//  ---------------------------------------------------------------------
//  The panels
//  ---------------------------------------------------------------------

namespace{

QLabel* label(QWidget* parent, const char* object_name, const QString& text, bool rich = false){
    QLabel* out = new QLabel(text, parent);
    out->setObjectName(object_name);
    out->setWordWrap(true);
    out->setTextFormat(rich ? Qt::RichText : Qt::PlainText);
    return out;
}

QPushButton* button(QWidget* parent, const char* object_name, const QString& text){
    QPushButton* out = new QPushButton(text, parent);
    out->setObjectName(object_name);
    out->setCursor(Qt::PointingHandCursor);
    return out;
}

//  A page that scrolls, with a column of its own.
QWidget* scrolling_page(QWidget* parent, QVBoxLayout*& layout){
    QScrollArea* scroll = new QScrollArea(parent);
    scroll->setObjectName("ppStreamPanel");
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setMinimumSize(720, 520);
    QWidget* page = new QWidget(scroll);
    layout = new QVBoxLayout(page);
    layout->setContentsMargins(4, 4, 12, 4);
    layout->setSpacing(10);
    scroll->setWidget(page);
    return scroll;
}

void section(QWidget* page, QVBoxLayout* layout, const char* text){
    layout->addSpacing(6);
    layout->addWidget(label(page, "ppCardTitle", text));
}

//  A password-like field with Save and Forget.
QLineEdit* secret_row(
    QWidget* page, QVBoxLayout* layout, const char* placeholder,
    std::function<void(const QString&)> save, std::function<void()> forget
){
    QLineEdit* field = new QLineEdit(page);
    field->setObjectName("ppAssistantField");
    field->setPlaceholderText(tr_ui(placeholder));
    field->setEchoMode(QLineEdit::Password);
    layout->addWidget(field);
    QHBoxLayout* row = new QHBoxLayout();
    row->setSpacing(8);
    QPushButton* save_button = button(page, "ppSecondary", "Save");
    QPushButton* forget_button = button(page, "ppSecondary", "Forget");
    row->addWidget(save_button);
    row->addWidget(forget_button);
    row->addStretch(1);
    layout->addLayout(row);
    const auto save_now = [field, save]{
        const QString value = field->text().trimmed();
        if (value.isEmpty()){
            return;
        }
        field->clear();
        save(value);
    };
    QObject::connect(save_button, &QPushButton::clicked, field, [save_now](bool){ save_now(); });
    QObject::connect(field, &QLineEdit::returnPressed, field, save_now);
    QObject::connect(forget_button, &QPushButton::clicked, field, [forget](bool){ forget(); });
    return field;
}

QString overlay_url(){
    const uint16_t port = Twitch::global_twitch_settings().OVERLAY_PORT;
    return QString("http://127.0.0.1:%1/overlay").arg(port == 0 ? Twitch::OVERLAY_PORT_DEFAULT : port);
}

//  "Show a sample": the overlay with a vote in it, for two minutes, so OBS
//  can be set up without a program that runs.
std::unique_ptr<Twitch::OverlayServer>& sample_server(){
    static std::unique_ptr<Twitch::OverlayServer> server;
    return server;
}
//  Each sample has a number: the timer of an older one does not end a newer one.
int& sample_number(){
    static int number = 0;
    return number;
}
Twitch::StreamStatus sample_status(){
    Twitch::StreamStatus status;
    status.phase = Twitch::Phase::VOTING;
    status.game = "Pokemon FireRed: AutoStory";
    status.remaining_ms = 42000;
    Twitch::Choice a;
    a.idea = "catch a Pidgey on Route 1";
    a.by = "viewer1";
    a.votes = 4;
    Twitch::Choice b;
    b.idea = "talk to everyone in Viridian City";
    b.by = "viewer2";
    b.votes = 2;
    status.choices = {a, b};
    status.note = "This is a sample of Claude GG's overlay.";
    return status;
}

}


QWidget* make_obs_panel(QWidget* parent){
    QVBoxLayout* layout = nullptr;
    QWidget* root = scrolling_page(parent, layout);
    QWidget* page = static_cast<QScrollArea*>(root)->widget();

    //  How it goes.
    QLabel* state = label(page, "ppAssistantTitle", QString());
    QLabel* details = label(page, "ppCardText", QString());
    QLabel* problem = label(page, "ppAssistantProblem", QString());
    layout->addWidget(state);
    layout->addWidget(details);
    layout->addWidget(problem);
    QHBoxLayout* actions = new QHBoxLayout();
    actions->setSpacing(8);
    QPushButton* start = button(page, "ppPrimary", QString());
    QPushButton* open = button(page, "ppSecondary", "Open OBS");
    QPushButton* again = button(page, "ppSecondary", "Connect again");
    actions->addWidget(start);
    actions->addWidget(open);
    actions->addWidget(again);
    actions->addStretch(1);
    layout->addLayout(actions);

    QObject::connect(start, &QPushButton::clicked, page, [](bool){
        Connection& c = obs();
        const State s = c.status().state;
        if (s == State::LIVE || s == State::RECONNECTING || s == State::STARTING){
            c.stop_stream();
        }else{
            c.start_stream();
        }
    });
    QObject::connect(open, &QPushButton::clicked, page, [](bool){
        obs().open_obs();
    });
    QObject::connect(again, &QPushButton::clicked, page, [](bool){
        save_obs_settings();
        obs().reconnect();
    });

    //  The password.
    section(page, layout, "Password of OBS's WebSocket server");
    QLabel* password_state = label(page, "ppAssistantSmall", QString());
    layout->addWidget(password_state);
    secret_row(page, layout, "The password (OBS: Tools > WebSocket Server Settings > Show Connect Info)",
        [password_state](const QString& value){
            QString error;
            set_obs_password(value, error);
            if (!error.isEmpty()){
                password_state->setText(error);
            }
            obs().reconnect();
        },
        []{
            QString error;
            set_obs_password(QString(), error);
            obs().reconnect();
        }
    );

    //  The overlay.
    section(page, layout, "The overlay of the Twitch stream");
    layout->addWidget(label(page, "ppCardText",
        "While a program with a Twitch stream runs, Claude GG shows the chat's vote and the detour with its "
        "timer on a page for a Browser source of OBS (600 x 300, a transparent background). Its port is in the "
        "panel Twitch."
    ));
    QLabel* address = label(page, "ppAssistantSmall", QString());
    address->setTextInteractionFlags(Qt::TextSelectableByMouse);
    layout->addWidget(address);
    QHBoxLayout* overlay_row = new QHBoxLayout();
    overlay_row->setSpacing(8);
    QPushButton* add = button(page, "ppSecondary", "Add the overlay to OBS");
    QPushButton* copy = button(page, "ppSecondary", "Copy the address");
    QPushButton* sample = button(page, "ppSecondary", "Show a sample for 2 minutes");
    overlay_row->addWidget(add);
    overlay_row->addWidget(copy);
    overlay_row->addWidget(sample);
    overlay_row->addStretch(1);
    layout->addLayout(overlay_row);
    QLabel* overlay_result = label(page, "ppAssistantSmall", QString());
    overlay_result->setVisible(false);
    layout->addWidget(overlay_result);

    QPointer<QLabel> result_ptr(overlay_result);
    QObject::connect(add, &QPushButton::clicked, page, [result_ptr](bool){
        obs().add_browser_source(overlay_url(), 600, 300, [result_ptr](bool, const QString& text){
            if (result_ptr){
                result_ptr->setText(tr_ui(text));
                result_ptr->setVisible(true);
            }
        });
    });
    QObject::connect(copy, &QPushButton::clicked, page, [result_ptr](bool){
        QApplication::clipboard()->setText(overlay_url());
        if (result_ptr){
            result_ptr->setText(tr_ui("Copied."));
            result_ptr->setVisible(true);
        }
    });
    QObject::connect(sample, &QPushButton::clicked, page, [result_ptr](bool){
        const uint16_t port = Twitch::global_twitch_settings().OVERLAY_PORT;
        sample_server().reset();
        sample_server() = std::make_unique<Twitch::OverlayServer>(
            global_logger_tagged(), port == 0 ? Twitch::OVERLAY_PORT_DEFAULT : port,
            []{ return sample_status(); },
            []{ return std::string("{\"best\":[],\"worst\":[]}"); }
        );
        const int number = ++sample_number();
        QTimer::singleShot(120 * 1000, QCoreApplication::instance(), [number]{
            if (number == sample_number()){
                sample_server().reset();
            }
        });
        QDesktopServices::openUrl(QUrl(overlay_url()));
        if (result_ptr){
            result_ptr->setText(tr_ui("The sample is shown for 2 minutes (not while a program with a Twitch stream runs: it has the port then)."));
            result_ptr->setVisible(true);
        }
    });

    //  The settings.
    section(page, layout, "Settings");
    ConfigWidget* options = ConfigWidget::make_from_option(obs_settings(), page);
    layout->addWidget(&options->widget());
    layout->addStretch(1);

    //  Kept, and used, when the panel is put away.
    QObject::connect(root, &QObject::destroyed, []{
        save_obs_settings();
        //  (The connection follows "Connect to OBS", the computer and the port.)
        QTimer::singleShot(0, QCoreApplication::instance(), []{
            obs().reconnect();
        });
    });

    const auto refresh = [state, details, problem, start, open, password_state, address]{
        const Status& s = obs().status();
        QString head = state_text(s.state);
        if (s.state == State::LIVE || s.state == State::RECONNECTING){
            head += "  " + duration_text(s.live_ms);
        }
        state->setText(head);
        QStringList parts;
        if (s.state == State::LIVE || s.state == State::RECONNECTING){
            parts << tr_ui("%1 kb/s").arg((int)s.kbps);
            if (s.total_frames > 0){
                parts << tr_ui("%1 frames dropped (%2%)").arg(s.skipped_frames)
                    .arg(100.0 * (double)s.skipped_frames / (double)s.total_frames, 0, 'f', 1);
            }
        }
        if (s.recording){
            parts << tr_ui("recording");
        }
        if (!s.scene.isEmpty()){
            parts << tr_ui("scene: %1").arg(s.scene);
        }
        if (!s.obs_version.isEmpty()){
            parts << "OBS " + s.obs_version;
        }
        details->setText(parts.join("  \u00b7  "));
        details->setVisible(!parts.isEmpty());
        problem->setText(tr_ui(s.error));
        problem->setVisible(!s.error.isEmpty());
        const bool live = s.state == State::LIVE || s.state == State::RECONNECTING || s.state == State::STARTING;
        start->setText(live ? tr_ui("Stop stream") : tr_ui("Start stream"));
        start->setEnabled(s.state != State::STOPPING && s.state != State::OFF);
        open->setVisible(!obs().connected());
        password_state->setText(obs_password().isEmpty()
            ? tr_ui("No password is saved. (OBS asks for one unless \"Enable Authentication\" is off.)")
            : tr_ui("A password is saved, encrypted for your Windows account."));
        address->setText(overlay_url());
    };
    refresh();
    QTimer* timer = new QTimer(page);
    timer->setInterval(500);
    QObject::connect(timer, &QTimer::timeout, page, refresh);
    timer->start();
    on_language_changed(page, refresh);
    return root;
}


QWidget* make_twitch_panel(QWidget* parent){
    QVBoxLayout* layout = nullptr;
    QWidget* root = scrolling_page(parent, layout);
    QWidget* page = static_cast<QScrollArea*>(root)->widget();

    QLabel* state = label(page, "ppAssistantTitle", QString());
    layout->addWidget(state);
    layout->addWidget(label(page, "ppCardText",
        "Everything of the Twitch stream is here: a program with an auto play (the AutoStory of FireRed and "
        "LeafGreen) uses it when its option \"Twitch stream\" is on. The chat is read while that program runs. "
        "OBS, the overlay and Start stream are in the panel OBS."
    ));
    QLabel* channel_link = label(page, "ppAssistantLink", QString(), true);
    channel_link->setOpenExternalLinks(true);
    layout->addWidget(channel_link);

    //  The token.
    section(page, layout, "The token of the account that answers");
    layout->addWidget(label(page, "ppCardText",
        "The chat is read without a token too; to answer in the chat, the program needs a token of the account "
        "that answers, with the scopes chat:read and chat:edit. It is kept like the keys of the panel Claude, "
        "never in the settings or the log."
    ));
    QLabel* token_state = label(page, "ppAssistantSmall", QString());
    layout->addWidget(token_state);
    secret_row(page, layout, "A Twitch token (oauth:...)",
        [token_state](const QString& value){
            std::string error;
            Twitch::set_twitch_token(value.toStdString(), error);
            if (!error.empty()){
                token_state->setText(QString::fromStdString(error));
            }
        },
        []{
            std::string error;
            Twitch::set_twitch_token(std::string(), error);
        }
    );
    QLabel* help = label(page, "ppAssistantLink", QString(), true);
    help->setOpenExternalLinks(true);
    layout->addWidget(help);

    //  The settings.
    section(page, layout, "Settings");
    ConfigWidget* options = ConfigWidget::make_from_option(Twitch::global_twitch_settings(), page);
    layout->addWidget(&options->widget());
    layout->addStretch(1);

    QObject::connect(root, &QObject::destroyed, []{
        Twitch::save_global_twitch_settings();
    });

    const auto refresh = [state, channel_link, token_state, help]{
        const QString channel = QString::fromStdString((std::string)Twitch::global_twitch_settings().CHANNEL).trimmed().toLower();
        state->setText(channel.isEmpty() ? tr_ui("No channel set yet") : tr_ui("Channel: %1").arg(channel));
        channel_link->setVisible(!channel.isEmpty());
        if (!channel.isEmpty()){
            const QString url = "https://www.twitch.tv/" + QString::fromLatin1(QUrl::toPercentEncoding(channel));
            const QString text = "<a href=\"" + url + "\">" + tr_ui("Open the channel").toHtmlEscaped() + "</a> \u00b7 "
                "<a href=\"https://dashboard.twitch.tv/u/" + QString::fromLatin1(QUrl::toPercentEncoding(channel)) +
                "/stream-manager\">" + tr_ui("Stream manager").toHtmlEscaped() + "</a>";
            if (channel_link->text() != text){
                channel_link->setText(text);
            }
        }
        token_state->setText(Twitch::twitch_token().empty()
            ? tr_ui("No token is saved: the chat is only read.")
            : tr_ui("A token is saved, encrypted for your Windows account."));
        help->setText("<a href=\"" + QString::fromLatin1(Twitch::TWITCH_TOKEN_HELP_URL) + "\">" + tr_ui("How to get a Twitch token").toHtmlEscaped() + "</a>");
    };
    refresh();
    QTimer* timer = new QTimer(page);
    timer->setInterval(1000);
    QObject::connect(timer, &QTimer::timeout, page, refresh);
    timer->start();
    on_language_changed(page, refresh);
    return root;
}



}
}
}
