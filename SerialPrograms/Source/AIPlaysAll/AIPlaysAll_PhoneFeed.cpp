/*  AIPlaysAll Phone Feed: the picture of the phone (Raspberry Pi) for OBS
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <thread>
#include <utility>
#include <vector>
#include <QAbstractSocket>
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDateTime>
#include <QEventLoop>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkInterface>
#include <QPointer>
#include <QRandomGenerator>
#include <QTcpSocket>
#include <QUrlQuery>
#include "Common/Cpp/Color.h"
#include "CommonFramework/GlobalAutoPaths.h"
#include "CommonFramework/GlobalSettingsPanel.h"
#include "CommonFramework/Logging/Logger.h"
#include "AIPlaysAll/Assistant/Assistant_Settings.h"
#include "AIPlaysAll_Language.h"
#include "AIPlaysAll_Mobile.h"
#include "AIPlaysAll_PhoneFeed.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace PhoneFeed{

namespace{

//  What is asked of the agent. A pipeline that runs already (a program of the
//  phone) keeps what it was started with.
const int VIDEO_FPS = 15;
const int VIDEO_WIDTH = 720;
//  The stream of the Pi is closed this long after the last viewer left.
const qint64 IDLE_MS = 5000;
//  The picture is gone when none came for this long (the agent sends one at
//  least every second, also of a screen that does not change), or none came
//  this long after the stream of the Pi was opened.
const qint64 LOST_MS = 3500;
const qint64 FIRST_PICTURE_MS = 15000;
//  A picture is sent again after this long (a still screen gives no new one),
//  so OBS sees the connection is alive.
const qint64 REPEAT_MS = 1000;
//  A viewer that has this much waiting gets no new pictures until it took them.
const qint64 MAX_WAITING = 2 * 1024 * 1024;
const qsizetype MAX_HEAD = 8192;
const size_t MAX_CLIENTS = 16;

qint64 now_ms(){
    return QDateTime::currentMSecsSinceEpoch();
}

bool is_local(const QHostAddress& address){
    if (address.isLoopback()){
        return true;
    }
    bool ok = false;
    const quint32 v4 = address.toIPv4Address(&ok);
    return ok && (v4 >> 24) == 127;
}

QString phone_host(){
    return QString::fromStdString(std::string(GlobalSettings::instance().MOBILE_HOST)).trimmed();
}

}



const QByteArray& phone_page(){
    static const QByteArray page = R"PAGE(<!doctype html>
<html><head><meta charset="utf-8"><title>AIPlaysAll: the phone</title>
<style>
html,body{margin:0;height:100%;overflow:hidden;background:transparent;}
#phone{position:absolute;left:0;top:0;width:100%;height:100%;object-fit:contain;visibility:hidden;transition:opacity .3s;}
#hint{position:absolute;left:0;top:0;right:0;bottom:0;display:flex;align-items:center;justify-content:center;
  padding:40px;text-align:center;color:#fff;font:600 28px "Segoe UI",Arial,sans-serif;text-shadow:0 2px 6px #000;}
#gone{position:absolute;left:50%;top:50%;transform:translate(-50%,-50%);max-width:70%;display:none;
  padding:18px 26px;border-radius:14px;background:rgba(20,20,28,.85);color:#fff;text-align:center;
  font:600 26px "Segoe UI",Arial,sans-serif;box-shadow:0 6px 24px rgba(0,0,0,.5);}
</style></head>
<body><div id="hint">AIPlaysAll</div><img id="phone" alt=""><div id="gone"></div>
<script>
(function(){
  var q = location.search || "";
  var img = document.getElementById("phone");
  var hint = document.getElementById("hint");
  var gone = document.getElementById("gone");
  var lost = false;
  function start(){
    img.src = "/phone.mjpg" + q + (q ? "&" : "?") + "n=" + Date.now();
  }
  img.onerror = function(){ img.style.visibility = "hidden"; setTimeout(start, 2000); };
  function check(){
    var showing = img.naturalWidth > 0 && !lost;
    img.style.visibility = showing ? "visible" : "hidden";
    hint.style.display = showing ? "none" : "flex";
    fetch("/status" + q, {cache: "no-store"}).then(function(r){ return r.json(); }).then(function(s){
      if (lost){ lost = false; start(); }
      if (!s.ok){ hint.textContent = s.text; }
      //  The picture was there and is gone: said over the last one, which is dimmed.
      gone.style.display = s.lost && showing ? "block" : "none";
      if (s.lost){ gone.textContent = s.text; }
      img.style.opacity = s.lost ? "0.45" : "1";
    }).catch(function(){
      lost = true;
      gone.style.display = "none";
      hint.textContent = "AIPlaysAll does not answer.";
    });
  }
  start();
  check();
  setInterval(check, 2000);

  //  The sound: raw PCM (16-bit, 48000 Hz, stereo), played a tenth of a second behind.
  var ctx = null, next = 0, rest = null;
  function play(bytes){
    if (rest){
      var joined = new Uint8Array(rest.length + bytes.length);
      joined.set(rest); joined.set(bytes, rest.length); bytes = joined; rest = null;
    }
    var frames = Math.floor(bytes.length / 4);
    if (bytes.length % 4){ rest = bytes.slice(frames * 4); }
    if (!frames){ return; }
    var view = new DataView(bytes.buffer, bytes.byteOffset, frames * 4);
    var buffer = ctx.createBuffer(2, frames, 48000);
    var left = buffer.getChannelData(0), right = buffer.getChannelData(1);
    for (var i = 0; i < frames; i++){
      left[i] = view.getInt16(i * 4, true) / 32768;
      right[i] = view.getInt16(i * 4 + 2, true) / 32768;
    }
    var now = ctx.currentTime;
    //  Too late, or too far behind: back to a tenth of a second behind.
    if (next < now + 0.02 || next > now + 0.4){ next = now + 0.1; }
    var source = ctx.createBufferSource();
    source.buffer = buffer;
    source.connect(ctx.destination);
    source.start(next);
    next += buffer.duration;
  }
  function sound(){
    if (!window.AudioContext || !window.fetch){ return; }
    fetch("/phone.pcm" + q, {cache: "no-store"}).then(function(r){
      if (!r.ok || !r.body){ throw new Error("no sound"); }
      if (!ctx){ ctx = new AudioContext({sampleRate: 48000, latencyHint: "interactive"}); }
      var reader = r.body.getReader();
      function pump(){
        return reader.read().then(function(d){
          if (d.done){ throw new Error("ended"); }
          if (ctx.state === "running"){ play(d.value); } else { ctx.resume(); }
          return pump();
        });
      }
      return pump();
    }).catch(function(){ rest = null; setTimeout(sound, 3000); });
  }
  //  (A browser that is not OBS plays sound only after a click.)
  document.addEventListener("click", function(){ if (ctx){ ctx.resume(); } });
  sound();
})();
</script></body></html>
)PAGE";
    return page;
}


Route route_of(const QByteArray& head, bool local, const QString& key){
    const qsizetype end = head.indexOf("\r\n");
    const QList<QByteArray> parts = head.left(end < 0 ? head.size() : end).split(' ');
    if (parts.size() < 3 || !parts[2].startsWith("HTTP/")){
        return Route::BAD;
    }
    if (parts[0] != "GET"){
        return Route::BAD;
    }
    const QByteArray target = parts[1];
    const qsizetype mark = target.indexOf('?');
    const QByteArray path = mark < 0 ? target : target.left(mark);
    const QUrlQuery query(QString::fromUtf8(mark < 0 ? QByteArray() : target.mid(mark + 1)));
    if (!local && (key.isEmpty() || query.queryItemValue("key") != key)){
        return Route::FORBIDDEN;
    }
    if (path == "/" || path == "/phone"){
        return Route::PAGE;
    }
    if (path == "/phone.mjpg"){
        return Route::STREAM;
    }
    if (path == "/phone.jpg"){
        return Route::PICTURE;
    }
    if (path == "/phone.pcm"){
        return Route::SOUND;
    }
    if (path == "/status"){
        return Route::STATUS;
    }
    return Route::NOT_FOUND;
}

QByteArray stream_part(const QByteArray& jpeg){
    return "--frame\r\nContent-Type: image/jpeg\r\nContent-Length: " + QByteArray::number(jpeg.size()) +
        "\r\n\r\n" + jpeg + "\r\n";
}

QString key_of(const QString& token){
    if (token.trimmed().isEmpty()){
        return QString();
    }
    const QByteArray hash = QCryptographicHash::hash(
        "aiplaysall-phone-feed:" + token.trimmed().toUtf8(), QCryptographicHash::Sha256
    );
    return QString::fromLatin1(hash.toHex().left(24));
}

QString random_key(){
    quint32 words[3];
    QRandomGenerator::system()->fillRange(words, 3);
    return QString::fromLatin1(QByteArray((const char*)words, sizeof(words)).toHex());
}

namespace{

const char* const KEY_FILE = "AIPlaysAll-PhoneFeed-Key.json";

Assistant::SecretStore make_key_store(){
    return Assistant::SecretStore(QString::fromStdString(SETTINGS_PATH()) + KEY_FILE);
}

//  The key as it is now (read once; empty: not read yet).
QString& current_key(){
    static QString key;
    return key;
}

}

QString feed_key(){
    QString& key = current_key();
    if (!key.isEmpty()){
        return key;
    }
    Assistant::SecretStore store = make_key_store();
    key = store.get(Assistant::Secret::PHONE_FEED_KEY);
    if (!key.isEmpty()){
        return key;
    }
    //  The first time: the key of the older builds when there is a token, so
    //  that an OBS on another computer keeps its address; else a new one.
    key = key_of(mobile_token());
    if (key.isEmpty()){
        key = random_key();
    }
    QString error;
    if (!store.set(Assistant::Secret::PHONE_FEED_KEY, key, error)){
        global_logger_tagged().log("Phone for OBS: the key could not be saved: " + error.toStdString(), COLOR_RED);
    }
    return key;
}

bool new_feed_key(QString& error){
    QString& key = current_key();
    key = random_key();
    Assistant::SecretStore store = make_key_store();
    const bool saved = store.set(Assistant::Secret::PHONE_FEED_KEY, key, error);
    global_logger_tagged().log(
        std::string("Phone for OBS: a new key for the home network") + (saved ? "." : " (not saved: " + error.toStdString() + ")."),
        saved ? COLOR_BLUE : COLOR_RED
    );
    server().key_changed();
    return saved;
}

QString address_for(const QString& other){
    QHostAddress target;
    const bool known = target.setAddress(other.trimmed()) && target.protocol() == QAbstractSocket::IPv4Protocol;
    QString first;
    for (const QHostAddress& address : QNetworkInterface::allAddresses()){
        if (address.protocol() != QAbstractSocket::IPv4Protocol || address.isLoopback()){
            continue;
        }
        const quint32 v4 = address.toIPv4Address();
        if ((v4 >> 16) == ((169u << 8) | 254u)){
            continue;       //  (169.254: no network)
        }
        if (known && (v4 >> 8) == (target.toIPv4Address() >> 8)){
            return address.toString();
        }
        if (first.isEmpty()){
            first = address.toString();
        }
    }
    return first;
}

Holder holder_of_reply(const QByteArray& reply){
    const qsizetype end = reply.indexOf("\r\n\r\n");
    if (end < 0){
        return reply.isEmpty() ? Holder::SILENT : Holder::OTHER;
    }
    const QByteArray head = reply.left(end);
    const qsizetype line_end = head.indexOf("\r\n");
    const QByteArray status_line = line_end < 0 ? head : head.left(line_end);
    if (!status_line.startsWith("HTTP/1.") || !status_line.contains(" 200")){
        return Holder::OTHER;
    }
    QJsonParseError parse_error;
    const QJsonDocument document = QJsonDocument::fromJson(reply.mid(end + 4), &parse_error);
    if (parse_error.error != QJsonParseError::NoError || !document.isObject()){
        return Holder::OTHER;
    }
    const QJsonObject object = document.object();
    //  The /status of PhoneFeed and of CardFeed: {"ok": ..., "text": ...}.
    if (object.value("ok").isBool() && object.value("text").isString()){
        return Holder::AIPLAYSALL;
    }
    return Holder::OTHER;
}

Holder ask_holder(uint16_t port, int timeout_ms){
    //  (A timer of the window may ask again while this waits.)
    static bool asking = false;
    if (asking){
        return Holder::CHECKING;
    }
    asking = true;
    QByteArray data;
    QEventLoop loop;
    QTimer timer;
    timer.setSingleShot(true);
    QTcpSocket socket;
    QObject::connect(&timer, &QTimer::timeout, &loop, &QEventLoop::quit);
    QObject::connect(&socket, &QTcpSocket::connected, &loop, [&socket, port]{
        socket.write("GET /status HTTP/1.1\r\nHost: 127.0.0.1:" + QByteArray::number(port) + "\r\nConnection: close\r\n\r\n");
    });
    QObject::connect(&socket, &QTcpSocket::readyRead, &loop, [&socket, &data, &loop]{
        data += socket.readAll();
        if (data.size() > 64 * 1024 || holder_of_reply(data) == Holder::AIPLAYSALL){
            loop.quit();
        }
    });
    QObject::connect(&socket, &QTcpSocket::disconnected, &loop, &QEventLoop::quit);
    QObject::connect(&socket, &QAbstractSocket::errorOccurred, &loop, &QEventLoop::quit);
    socket.connectToHost(QHostAddress(QHostAddress::LocalHost), port);
    timer.start(timeout_ms);
    if (socket.state() != QAbstractSocket::UnconnectedState){
        loop.exec(QEventLoop::ExcludeUserInputEvents);
    }
    timer.stop();
    data += socket.readAll();
    socket.disconnect();
    socket.abort();
    asking = false;
    return holder_of_reply(data);
}

QString holder_advice(uint16_t port, Holder holder, bool translated){
    const char* text = nullptr;
    switch (holder){
    case Holder::SILENT:
        text =
            "Port %1 is held by a program that does not answer, most likely an old AIPlaysAll that hangs. "
            "Close it: open Task Manager (Ctrl+Shift+Esc) and end the AIPlaysAll that says \"Not responding\" "
            "or has no window; or type \"netstat -ano | findstr :%1\" in a command prompt: the last number is "
            "the process id (the PID column of Task Manager). Then try again.";
        break;
    case Holder::OTHER:
        text =
            "Port %1 is held by another program, not by AIPlaysAll. Close that program: "
            "\"netstat -ano | findstr :%1\" in a command prompt shows its process id (the last number, "
            "the PID column of Task Manager). Then try again.";
        break;
    default:
        return QString();
    }
    return (translated ? tr_ui(text) : QString::fromUtf8(text)).arg(port);
}



//  ---------------------------------------------------------------------
//  The server
//  ---------------------------------------------------------------------

Server::Server(QObject* parent)
    : QObject(parent)
    , m_server(this)
    , m_tick(this)
{
    connect(&m_server, &QTcpServer::newConnection, this, [this]{
        on_connection();
    });
    m_tick.setInterval(15);
    connect(&m_tick, &QTimer::timeout, this, [this]{
        on_tick();
    });
}

Server::~Server(){
    m_tick.stop();
    drop_all();
    stop_video();
    stop_audio();
}

bool Server::ensure(uint16_t port, bool home_network, QString& error){
    if (port == 0){
        port = PHONE_PORT_DEFAULT;
    }
    m_key = home_network ? feed_key() : QString();
    if (m_server.isListening() && m_port == port && m_home_network == home_network){
        return true;
    }
    drop_all();
    m_server.close();
    m_port = port;
    m_home_network = home_network;
    if (!m_server.listen(home_network ? QHostAddress(QHostAddress::AnyIPv4) : QHostAddress(QHostAddress::LocalHost), port)){
        if (m_server.serverError() != QAbstractSocket::AddressInUseError){
            error = QString("port %1 cannot be used (%2)").arg(port).arg(m_server.errorString());
            global_logger_tagged().log("Phone for OBS: " + error.toStdString(), COLOR_RED);
            return false;
        }
        //  In use: most often another window of AIPlaysAll (the main window
        //  next to an installation) serves the phone's picture there already.
        //  When it answers, OBS gets the picture from there: nothing to do.
        //  When it does not, it hangs (or is not AIPlaysAll): an error, with
        //  what to do.
        switch (holder_now(port)){
        case Holder::AIPLAYSALL:
            return true;
        case Holder::CHECKING:
            error = tr_ui("Port %1 is in use; AIPlaysAll is still asking who holds it. Try again in a moment.").arg(port);
            return false;
        case Holder::OTHER:
            error = holder_advice(port, Holder::OTHER, true) + " " +
                tr_ui("Or choose another port for the phone in the settings of OBS.");
            return false;
        case Holder::SILENT:
            error = holder_advice(port, Holder::SILENT, true);
            return false;
        }
        return false;
    }
    m_holder_ms = 0;
    global_logger_tagged().log(
        QString("Phone for OBS: the picture of the phone is at http://127.0.0.1:%1/phone%2.")
            .arg(port).arg(home_network ? " (and on the home network)" : "").toStdString(),
        COLOR_BLUE
    );
    return true;
}

bool Server::listening() const{
    return m_server.isListening();
}

bool Server::shared() const{
    return !m_server.isListening() && m_holder_ms != 0 && m_holder_port == m_port && m_holder == Holder::AIPLAYSALL;
}

QString Server::port_problem() const{
    if (m_server.isListening() || m_holder_ms == 0 || m_holder_port != m_port){
        return QString();
    }
    return holder_advice(m_port, m_holder, true);
}

Holder Server::holder_now(uint16_t port){
    //  Asked again after a while: the other window may have closed, or hang now.
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    if (m_holder_ms != 0 && m_holder_port == port && now - m_holder_ms < 10000){
        return m_holder;
    }
    const Holder holder = ask_holder(port);
    if (holder == Holder::CHECKING){
        return holder;
    }
    const bool changed = m_holder_ms == 0 || m_holder_port != port || m_holder != holder;
    m_holder = holder;
    m_holder_port = port;
    m_holder_ms = now;
    if (!changed){
        return holder;
    }
    if (holder == Holder::AIPLAYSALL){
        global_logger_tagged().log(
            "Phone for OBS: port " + std::to_string(port) + " is held by another AIPlaysAll window that answers; "
            "OBS gets the phone's picture from there.",
            COLOR_BLUE
        );
    }else{
        global_logger_tagged().log("Phone for OBS: " + holder_advice(port, holder, false).toStdString(), COLOR_RED);
    }
    return holder;
}

QString Server::page_url(const QString& obs_host) const{
    const QString host = obs_host.trimmed();
    if (host.isEmpty() || host == "127.0.0.1" || host == "localhost" || host == "::1"){
        return QString("http://127.0.0.1:%1/phone").arg(m_port == 0 ? PHONE_PORT_DEFAULT : m_port);
    }
    const QString mine = address_for(host);
    const QString key = feed_key();
    if (mine.isEmpty() || key.isEmpty()){
        return QString();
    }
    return QString("http://%1:%2/phone?key=%3").arg(mine).arg(m_port == 0 ? PHONE_PORT_DEFAULT : m_port).arg(key);
}

void Server::key_changed(){
    if (!m_home_network){
        return;
    }
    m_key = feed_key();
    //  (Who looks with the old key goes; OBS on this computer comes back by itself.)
    drop_all();
}

int Server::viewers() const{
    int count = 0;
    for (const auto& item : m_clients){
        count += item.second.streaming ? 1 : 0;
    }
    return count;
}

int Server::listeners() const{
    int count = 0;
    for (const auto& item : m_clients){
        count += item.second.sound ? 1 : 0;
    }
    return count;
}

bool Server::picture_lost(qint64* since_ms) const{
    if (!m_video || viewers() == 0 || m_host.isEmpty()){
        return false;
    }
    const qint64 now = now_ms();
    qint64 since = 0;
    if (m_last_picture_ms == 0){
        if (now - m_video_opened_ms < FIRST_PICTURE_MS){
            return false;
        }
        since = m_video_opened_ms;
    }else{
        if (now - m_last_picture_ms < LOST_MS){
            return false;
        }
        since = m_last_picture_ms;
    }
    if (since_ms != nullptr){
        *since_ms = since;
    }
    return true;
}

QString Server::status_text(bool* ok) const{
    if (ok != nullptr){
        *ok = false;
    }
    if (picture_lost()){
        const QString error = m_video->error();
        return error.isEmpty()
            ? tr_ui("The picture of the phone is gone. It comes back by itself when the Pi sends it again.")
            : tr_ui("The picture of the phone is gone: %1").arg(error);
    }
    if (!m_video){
        if (phone_host().isEmpty()){
            return tr_ui("No phone is set up in AIPlaysAll (the Raspberry Pi in the setup).");
        }
        return tr_ui("Waiting for the phone...");
    }
    if (m_host.isEmpty()){
        return tr_ui("No phone is set up in AIPlaysAll (the Raspberry Pi in the setup).");
    }
    QByteArray jpeg;
    quint64 serial = 0;
    if (m_video->latest_jpeg(jpeg, &serial)){
        if (ok != nullptr){
            *ok = true;
        }
        return tr_ui("The phone is shown.");
    }
    const QString error = m_video->error();
    if (!error.isEmpty()){
        return tr_ui("Waiting for the phone: %1").arg(error);
    }
    return tr_ui("Waiting for the phone...");
}

void Server::on_connection(){
    while (m_server.hasPendingConnections()){
        QTcpSocket* socket = m_server.nextPendingConnection();
        if (socket == nullptr){
            return;
        }
        if (m_clients.size() >= MAX_CLIENTS){
            socket->abort();
            socket->deleteLater();
            continue;
        }
        m_clients[socket] = Client();
        connect(socket, &QTcpSocket::readyRead, this, [this, socket]{
            on_read(socket);
        });
        connect(socket, &QTcpSocket::disconnected, this, [this, socket]{
            if (m_clients.erase(socket) > 0){
                socket->deleteLater();
            }
        });
    }
}

void Server::reply(QTcpSocket* socket, int status, const char* type, const QByteArray& body){
    const char* reason = status == 200 ? "OK" : status == 403 ? "Forbidden" : status == 404 ? "Not Found" :
        status == 503 ? "Service Unavailable" : "Bad Request";
    QByteArray out = "HTTP/1.1 " + QByteArray::number(status) + " " + reason + "\r\n";
    out += "Content-Type: " + QByteArray(type) + "\r\n";
    out += "Content-Length: " + QByteArray::number(body.size()) + "\r\n";
    out += "Cache-Control: no-store\r\nConnection: close\r\n\r\n";
    out += body;
    socket->write(out);
    socket->disconnectFromHost();
}

void Server::on_read(QTcpSocket* socket){
    auto iter = m_clients.find(socket);
    if (iter == m_clients.end()){
        return;
    }
    Client& client = iter->second;
    if (client.streaming){
        socket->readAll();      //  (nothing more is asked on a stream)
        return;
    }
    client.head += socket->readAll();
    if (client.head.indexOf("\r\n\r\n") < 0){
        if (client.head.size() > MAX_HEAD){
            reply(socket, 400, "text/plain", "Too long.");
        }
        return;
    }
    switch (route_of(client.head, is_local(socket->peerAddress()), m_home_network ? m_key : QString())){
    case Route::PAGE:
        reply(socket, 200, "text/html; charset=utf-8", phone_page());
        return;
    case Route::STATUS:{
        bool ok = false;
        QJsonObject object;
        object["text"] = status_text(&ok);
        object["ok"] = ok;
        object["lost"] = picture_lost();
        reply(socket, 200, "application/json", QJsonDocument(object).toJson(QJsonDocument::Compact));
        return;
    }
    case Route::PICTURE:{
        QByteArray jpeg;
        if (m_video && m_video->latest_jpeg(jpeg)){
            reply(socket, 200, "image/jpeg", jpeg);
        }else{
            start_video();
            reply(socket, 503, "text/plain", status_text().toUtf8());
        }
        return;
    }
    case Route::STREAM:{
        client.streaming = true;
        client.head.clear();
        socket->write(
            "HTTP/1.1 200 OK\r\n"
            "Content-Type: multipart/x-mixed-replace; boundary=frame\r\n"
            "Cache-Control: no-store\r\n"
            "Connection: close\r\n\r\n"
        );
        m_idle_since = 0;
        start_video();
        m_tick.start();
        return;
    }
    case Route::SOUND:{
        client.sound = true;
        client.head.clear();
        //  (From now on: what came before is not played.)
        client.sound_at = UINT64_MAX;
        socket->write(
            "HTTP/1.1 200 OK\r\n"
            "Content-Type: application/octet-stream\r\n"
            "X-Audio-Format: s16le;rate=48000;channels=2\r\n"
            "Cache-Control: no-store\r\n"
            "Connection: close\r\n\r\n"
        );
        m_quiet_since = 0;
        start_audio();
        m_tick.start();
        return;
    }
    case Route::FORBIDDEN:
        reply(socket, 403, "text/plain", "The key in the address is missing or wrong.");
        return;
    case Route::NOT_FOUND:
        reply(socket, 404, "text/plain", "Not here.");
        return;
    case Route::BAD:
        reply(socket, 400, "text/plain", "Only GET.");
        return;
    }
}

void Server::on_tick(){
    const qint64 now = now_ms();
    const int looking = viewers();
    const int listening = listeners();

    //  The sound.
    if (listening == 0){
        if (m_audio){
            if (m_quiet_since == 0){
                m_quiet_since = now;
            }else if (now - m_quiet_since >= IDLE_MS){
                stop_audio();
            }
        }
    }else{
        m_quiet_since = 0;
        if (!m_audio){
            start_audio();
        }
        if (m_audio){
            for (auto& item : m_clients){
                Client& client = item.second;
                if (!client.sound){
                    continue;
                }
                QTcpSocket* socket = item.first;
                if (socket->bytesToWrite() > MAX_WAITING){
                    client.sound_at = UINT64_MAX;       //  (a slow listener goes on from now)
                    continue;
                }
                const QByteArray part = m_audio->read_after(client.sound_at);
                if (!part.isEmpty()){
                    socket->write(part);
                }
            }
        }
    }

    //  The picture.
    if (looking == 0){
        if (m_video){
            if (m_idle_since == 0){
                m_idle_since = now;
            }else if (now - m_idle_since >= IDLE_MS){
                stop_video();
            }
        }
        if (!m_video && !m_audio){
            m_tick.stop();
        }
        return;
    }
    m_idle_since = 0;
    if (!m_video){
        start_video();
        return;
    }
    QByteArray jpeg;
    quint64 serial = 0;
    if (!m_video->latest_jpeg(jpeg, &serial)){
        return;
    }
    if (serial != m_last_serial){
        m_last_serial = serial;
        m_last_picture_ms = now;
    }
    QByteArray part;
    for (auto& item : m_clients){
        Client& client = item.second;
        if (!client.streaming){
            continue;
        }
        if (client.sent == serial && now - client.sent_ms < REPEAT_MS){
            continue;
        }
        QTcpSocket* socket = item.first;
        if (socket->bytesToWrite() > MAX_WAITING){
            continue;       //  (a slow viewer skips pictures; it gets the newest when it can)
        }
        if (part.isEmpty()){
            part = stream_part(jpeg);
        }
        socket->write(part);
        client.sent = serial;
        client.sent_ms = now;
    }
}

void Server::start_video(){
    if (m_video){
        return;
    }
    m_host = phone_host();
    if (m_host.isEmpty()){
        return;
    }
    const int port = (int)GlobalSettings::instance().MOBILE_PORT.current_value();
    global_logger_tagged().log(
        QString("Phone for OBS: opening the picture of the phone at %1:%2.").arg(m_host).arg(port).toStdString(),
        COLOR_BLUE
    );
    //  Only the JPEG, as the agent sends it: OBS unpacks it itself.
    m_video = std::make_unique<MobileVideo>(m_host, port, mobile_token(), VIDEO_FPS, VIDEO_WIDTH, false);
    m_video->start();
    m_video_opened_ms = now_ms();
    m_last_serial = 0;
    m_last_picture_ms = 0;
}

void Server::stop_video(){
    if (!m_video){
        return;
    }
    global_logger_tagged().log("Phone for OBS: nobody looks; the picture of the phone is closed.", COLOR_BLUE);
    //  Ending its thread can take a while (a Pi that does not answer): not in
    //  the thread of the window.
    std::thread([video = std::move(m_video)]() mutable{
        video.reset();
    }).detach();
}

void Server::start_audio(){
    if (m_audio){
        return;
    }
    const QString host = phone_host();
    if (host.isEmpty()){
        return;
    }
    const int port = (int)GlobalSettings::instance().MOBILE_PORT.current_value();
    global_logger_tagged().log(
        QString("Phone for OBS: opening the sound of the phone at %1:%2.").arg(host).arg(port).toStdString(),
        COLOR_BLUE
    );
    m_audio = std::make_unique<MobileAudio>(host, port, mobile_token());
    m_audio->start();
}

void Server::stop_audio(){
    if (!m_audio){
        return;
    }
    global_logger_tagged().log("Phone for OBS: nobody listens; the sound of the phone is closed.", COLOR_BLUE);
    std::thread([audio = std::move(m_audio)]() mutable{
        audio.reset();
    }).detach();
}

void Server::drop_all(){
    std::vector<QTcpSocket*> sockets;
    for (const auto& item : m_clients){
        sockets.push_back(item.first);
    }
    m_clients.clear();
    for (QTcpSocket* socket : sockets){
        socket->disconnect(this);
        socket->abort();
        socket->deleteLater();
    }
}

Server& server(){
    static QPointer<Server> instance;
    if (instance.isNull()){
        instance = new Server(QCoreApplication::instance());
    }
    return *instance;
}



//  ---------------------------------------------------------------------
//  The checks
//  ---------------------------------------------------------------------

int run_phone_feed_self_check(QString& log){
    int failed = 0;
    const auto check = [&](bool ok, const QString& what){
        log += (ok ? "  OK      " : "  FAILED  ") + what + "\n";
        if (!ok){
            failed++;
        }
    };
    check(route_of("GET /phone HTTP/1.1\r\nHost: x\r\n\r\n", true, QString()) == Route::PAGE, "the page of the phone");
    check(route_of("GET / HTTP/1.1\r\n\r\n", true, QString()) == Route::PAGE, "the page at /");
    check(route_of("GET /phone.mjpg?n=5 HTTP/1.1\r\n\r\n", true, QString()) == Route::STREAM, "the stream, with a query");
    check(route_of("GET /phone.jpg HTTP/1.1\r\n\r\n", true, QString()) == Route::PICTURE, "one picture");
    check(route_of("GET /status HTTP/1.1\r\n\r\n", true, QString()) == Route::STATUS, "the status");
    check(route_of("GET /phone.pcm HTTP/1.1\r\n\r\n", true, QString()) == Route::SOUND, "the sound");
    check(route_of("GET /other HTTP/1.1\r\n\r\n", true, QString()) == Route::NOT_FOUND, "another path is not found");
    check(route_of("POST /phone HTTP/1.1\r\n\r\n", true, QString()) == Route::BAD, "only GET");
    check(route_of("nonsense\r\n\r\n", true, QString()) == Route::BAD, "not HTTP");
    //  Another computer: only with the key, and never without one.
    check(route_of("GET /phone HTTP/1.1\r\n\r\n", false, QString()) == Route::FORBIDDEN, "another computer without a key is refused");
    check(route_of("GET /phone?key=abc HTTP/1.1\r\n\r\n", false, QString()) == Route::FORBIDDEN, "another computer is refused when the home network is off");
    check(route_of("GET /phone?key=wrong HTTP/1.1\r\n\r\n", false, "abc") == Route::FORBIDDEN, "a wrong key is refused");
    check(route_of("GET /phone.mjpg?key=abc&n=1 HTTP/1.1\r\n\r\n", false, "abc") == Route::STREAM, "the right key lets another computer look");
    //  The key: the same for the same token, another for another, none without one.
    check(key_of("token-one").size() == 24 && key_of("token-one") == key_of(" token-one ") && key_of("token-one") != key_of("token-two"),
        "the key of the home network follows the token");
    check(key_of("").isEmpty(), "no token, no key");
    {
        const QString one = random_key();
        const QString two = random_key();
        bool hex = one.size() == 24;
        for (QChar ch : one){
            hex = hex && ((ch >= '0' && ch <= '9') || (ch >= 'a' && ch <= 'f'));
        }
        check(hex && one != two, "a new key: 24 hex digits, another each time");
        check(route_of(("GET /phone.mjpg?key=" + one + " HTTP/1.1\r\n\r\n").toLatin1(), false, two) == Route::FORBIDDEN,
            "the old key is refused after a new one");
    }
    //  A picture in the stream, as the agent sends it.
    const QByteArray part = stream_part("JPEG");
    check(part == "--frame\r\nContent-Type: image/jpeg\r\nContent-Length: 4\r\n\r\nJPEG\r\n", "a picture of the stream");
    //  The page asks for the stream and keeps the key of its address.
    check(phone_page().contains("/phone.mjpg") && phone_page().contains("location.search"), "the page shows the stream");
    check(phone_page().contains("/phone.pcm") && phone_page().contains("AudioContext"), "the page plays the sound");
    check(phone_page().contains("s.lost"), "the page says when the picture is gone");
    //  Who holds the port: another AIPlaysAll answers its /status; something else does not.
    check(holder_of_reply("HTTP/1.1 200 OK\r\nContent-Type: application/json\r\n\r\n{\"ok\":true,\"text\":\"x\",\"lost\":false}") == Holder::AIPLAYSALL,
        "the port: another AIPlaysAll answers");
    check(holder_of_reply("HTTP/1.1 200 OK\r\n\r\n<html></html>") == Holder::OTHER, "the port: another program answers");
    check(holder_of_reply("HTTP/1.1 404 Not Found\r\n\r\n{\"ok\":true,\"text\":\"x\"}") == Holder::OTHER, "the port: not found is not AIPlaysAll");
    check(holder_of_reply("") == Holder::SILENT, "the port: no answer");
    check(holder_advice(8766, Holder::SILENT, false).contains("8766") && holder_advice(8766, Holder::AIPLAYSALL, false).isEmpty(),
        "the port: advice when it does not answer, none when it does");
    return failed;
}


}
}
}
