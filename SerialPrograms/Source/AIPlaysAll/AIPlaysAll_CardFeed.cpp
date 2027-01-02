/*  AIPlaysAll Card Feed: the picture of the capture card for another installation
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <atomic>
#include <memory>
#include <mutex>
#include <vector>
#include <QCoreApplication>
#include <QDateTime>
#include <QEventLoop>
#include <QHostAddress>
#include <QImage>
#include <QJsonDocument>
#include <QJsonObject>
#include <QList>
#include <QJsonParseError>
#include <QPointer>
#include <QTcpSocket>
#include <QThreadPool>
#include <QVideoFrame>
#include "Common/Cpp/Color.h"
#include "CommonFramework/ImageTypes/ImageRGB32_Qt.h"
#include "CommonFramework/Logging/Logger.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonFramework/VideoPipeline/Backends/VideoFrameConversion.h"
#include "CommonFramework/VideoPipeline/Backends/VideoFrameQt.h"
#include "AIPlaysAll_Language.h"
#include "AIPlaysAll_DirectStream.h"
#include "AIPlaysAll_RemotePlay.h"
#include "AIPlaysAll_CardClaim.h"
#include "AIPlaysAll_FastJpeg.h"
#include "AIPlaysAll_Firmware.h"
#include "AIPlaysAll_ImageShrink.h"
#include "AIPlaysAll_InstancePaths.h"
#include "AIPlaysAll_CardFeed.h"
#include "AIPlaysAll_Usage.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace CardFeed{

namespace{

//  The port is let go when no picture of the card came for this long.
const qint64 RELEASE_MS = 10000;
//  The card is "there" when a picture came in this long.
const qint64 RECENT_MS = 3000;
//  A picture is sent again after this long (a still game), so the viewer sees the
//  connection is alive.
const qint64 REPEAT_MS = 1000;
const qint64 MAX_WAITING = 4 * 1024 * 1024;
const qsizetype MAX_HEAD = 8192;
const size_t MAX_CLIENTS = 16;
const int JPEG_QUALITY = 80;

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

//  What the threads share.
std::atomic<int> g_viewers{0};
std::atomic<qint64> g_last_offer_ms{0};
std::atomic<qint64> g_last_encode_ms{0};
std::atomic<bool> g_busy{false};
std::atomic<int> g_quality{(int)Quality::LIGHT};
std::atomic<bool> g_server_made{false};

std::mutex g_lock;
QByteArray g_jpeg;
quint64 g_serial = 0;

bool latest_jpeg(QByteArray& jpeg, quint64& serial){
    std::lock_guard<std::mutex> lg(g_lock);
    if (g_jpeg.isEmpty()){
        return false;
    }
    jpeg = g_jpeg;
    serial = g_serial;
    return true;
}

//  Not QVideoFrame::toImage(): on some computers the memory of the process
//  grows with each one (VideoFrameConversion.h), and a viewer asks for 30-60
//  pictures a second.
VideoFrameConverter& converter(){
    static VideoFrameConverter converter(global_logger_tagged());
    return converter;
}

void encode(QVideoFrame frame, int width, int height){
    UsageScope usage(UsagePart::CARD_FEED);
    const ImageRGB32 converted = converter().convert(frame);
    frame = QVideoFrame();
    QImage image = converted ? to_QImage_ref(converted) : QImage();
    if (!image.isNull()){
        //  As large as fits. (Not Qt's scaling and JPEG: together they took
        //  most of the time, up to 60 times a second.)
        image = shrink_to_width(image, std::min(width, image.width() * height / image.height()));
        QByteArray jpeg = jpeg_of(image, JPEG_QUALITY);
        if (!jpeg.isEmpty()){
            std::lock_guard<std::mutex> lg(g_lock);
            g_jpeg = std::move(jpeg);
            g_serial++;
        }
    }
    g_busy.store(false);
}

struct Listener : public VideoFrameListener{
    virtual void on_frame(std::shared_ptr<const VideoFrame> frame) override{
        const QVideoFrame* qt_frame = frame ? to_QVideoFrame(*frame) : nullptr;
        if (qt_frame != nullptr && qt_frame->isValid()){
            offer(*qt_frame);
        }
    }
};

Server& server(){
    static QPointer<Server> instance;
    if (instance.isNull()){
        instance = new Server(QCoreApplication::instance());
    }
    return *instance;
}

QString status_text(bool* ok){
    QByteArray jpeg;
    quint64 serial = 0;
    const bool shown = has_card() && latest_jpeg(jpeg, serial);
    if (ok != nullptr){
        *ok = shown;
    }
    if (shown){
        return tr_ui("The capture card is shown.");
    }
    if (has_card()){
        return tr_ui("Waiting for the capture card...");
    }
    return tr_ui("AIPlaysAll has no picture of the capture card now: open a page with the card (the page of a game or a program).");
}

}



namespace{
//  2 for "2", 0 for installation 1, the main window or an id that is not a
//  number from 2 to 99.
int installation_number(const QString& installation){
    bool ok = false;
    const int number = installation.toInt(&ok);
    return ok && number >= 2 && number <= 99 ? number : 0;
}
}

uint16_t card_port_for(const QString& installation){
    const int number = installation_number(installation);
    return number == 0 ? CARD_PORT : (uint16_t)(8770 + number);
}
uint16_t card_port(){
    return card_port_for(QString::fromStdString(current_instance()));
}

QString page_url(){
    return QString("http://127.0.0.1:%1/card").arg(card_port());
}

QByteArray stream_part(const QByteArray& jpeg){
    return "--frame\r\nContent-Type: image/jpeg\r\nContent-Length: " + QByteArray::number(jpeg.size()) +
        "\r\n\r\n" + jpeg + "\r\n";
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
    //  The /status of CardFeed: {"ok": ..., "text": ...}.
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

const QByteArray& card_page(){
    static const QByteArray page = R"PAGE(<!doctype html>
<html><head><meta charset="utf-8"><title>AIPlaysAll: the capture card</title>
<style>
html,body{margin:0;height:100%;overflow:hidden;background:transparent;}
#card{position:absolute;left:0;top:0;width:100%;height:100%;object-fit:contain;visibility:hidden;}
#hint{position:absolute;left:0;top:0;right:0;bottom:0;display:flex;align-items:center;justify-content:center;
  padding:40px;text-align:center;color:#fff;font:600 28px "Segoe UI",Arial,sans-serif;text-shadow:0 2px 6px #000;}
</style></head>
<body><div id="hint">AIPlaysAll</div><img id="card" alt="">
<script>
(function(){
  var img = document.getElementById("card");
  var hint = document.getElementById("hint");
  var lost = false;
  function start(){
    img.src = "/card.mjpg?n=" + Date.now();
  }
  img.onerror = function(){ img.style.visibility = "hidden"; setTimeout(start, 2000); };
  function check(){
    var showing = img.naturalWidth > 0 && !lost;
    img.style.visibility = showing ? "visible" : "hidden";
    hint.style.display = showing ? "none" : "flex";
    fetch("/status", {cache: "no-store"}).then(function(r){ return r.json(); }).then(function(s){
      if (lost){ lost = false; start(); }
      if (!s.ok){ hint.textContent = s.text; }
    }).catch(function(){
      lost = true;
      hint.textContent = "AIPlaysAll does not answer.";
    });
  }
  start();
  check();
  setInterval(check, 2000);
})();
</script></body></html>
)PAGE";
    return page;
}

void set_quality(Quality quality){
    g_quality.store((int)quality);
}

void quality_limits(Quality quality, int& width, int& height, int& interval_ms){
    switch (quality){
    case Quality::FULL_60:
        width = 1920;
        height = 1080;
        interval_ms = 15;
        return;
    case Quality::FULL_30:
        width = 1920;
        height = 1080;
        interval_ms = 32;
        return;
    case Quality::LIGHT:
        break;
    }
    width = 1280;
    height = 720;
    interval_ms = 32;
}

void offer(const QVideoFrame& frame){
    //  The stream to Twitch takes the same pictures, and so does player 2
    //  over the internet (AIPlaysAll_RemotePlay.h).
    DirectStream::offer(frame);
    RemotePlay::offer(frame);
    const qint64 now = now_ms();
    g_last_offer_ms.store(now);
    if (!g_server_made.exchange(true)){
        QCoreApplication* app = QCoreApplication::instance();
        if (app != nullptr){
            QMetaObject::invokeMethod(app, []{ server(); }, Qt::QueuedConnection);
        }
    }
    if (g_viewers.load() <= 0 || !frame.isValid()){
        return;
    }
    int width = 1280;
    int height = 720;
    int interval_ms = 32;
    quality_limits((Quality)g_quality.load(), width, height, interval_ms);
    if (now - g_last_encode_ms.load() < interval_ms){
        return;
    }
    if (g_busy.exchange(true)){
        return;     //  (the last one is still being made: this one is skipped)
    }
    g_last_encode_ms.store(now);
    QVideoFrame copy = frame;
    QThreadPool::globalInstance()->start([copy, width, height]{
        encode(copy, width, height);
    });
}

VideoFrameListener& frame_listener(){
    static Listener listener;
    return listener;
}

bool has_card(){
    const qint64 last = g_last_offer_ms.load();
    return last != 0 && now_ms() - last <= RECENT_MS;
}

void let_port_go(){
    //  As if the last picture came long ago: the server lets the port go at
    //  its next look (within a second), and listens again at a new picture.
    g_last_offer_ms.store(1);
}

Route route_of(const QByteArray& head, bool local){
    const qsizetype end = head.indexOf("\r\n");
    const QList<QByteArray> parts = head.left(end < 0 ? head.size() : end).split(' ');
    if (parts.size() < 3 || !parts[2].startsWith("HTTP/")){
        return Route::BAD;
    }
    if (parts[0] != "GET"){
        return Route::BAD;
    }
    if (!local){
        return Route::FORBIDDEN;
    }
    const QByteArray target = parts[1];
    const qsizetype mark = target.indexOf('?');
    const QByteArray path = mark < 0 ? target : target.left(mark);
    if (path == "/" || path == "/card"){
        return Route::PAGE;
    }
    //  /v1/video: the same stream, at the address the agent of the phone
    //  uses, so that another installation reads it with MobileVideo (the
    //  card is open in one installation, AIPlaysAll_CardClaim.h).
    if (path == "/card.mjpg" || path == "/v1/video"){
        return Route::STREAM;
    }
    if (path == "/card.jpg"){
        return Route::PICTURE;
    }
    if (path == "/status"){
        return Route::STATUS;
    }
    return Route::NOT_FOUND;
}



Server::Server(QObject* parent)
    : QObject(parent)
{
    connect(&m_server, &QTcpServer::newConnection, this, [this]{
        on_connection();
    });
    m_check.setInterval(1000);
    connect(&m_check, &QTimer::timeout, this, [this]{
        on_check();
    });
    m_check.start();
    m_tick.setInterval(15);
    connect(&m_tick, &QTimer::timeout, this, [this]{
        on_tick();
    });
    on_check();
}

Server::~Server(){
    m_tick.stop();
    m_check.stop();
    drop_all();
    g_viewers.store(0);
}

bool Server::listening() const{
    return m_server.isListening();
}

int Server::viewers() const{
    int count = 0;
    for (const auto& item : m_clients){
        count += item.second.streaming ? 1 : 0;
    }
    return count;
}

void Server::on_check(){
    const qint64 last = g_last_offer_ms.load();
    const qint64 now = now_ms();
    if (!m_server.isListening()){
        if (last == 0 || now - last > RECENT_MS){
            return;
        }
        if (!m_server.listen(QHostAddress(QHostAddress::LocalHost), card_port())){
            //  In use: ask who holds it. Another AIPlaysAll that answers had
            //  the card open a moment ago and lets the port go by itself; one
            //  that does not answer hangs (or it is not AIPlaysAll): an error,
            //  with what to do. Asked again every 30 s, said when it changes.
            const bool in_use = m_server.serverError() == QAbstractSocket::AddressInUseError;
            if (m_said_busy && (!in_use || now - m_busy_asked_ms < 30000)){
                return;
            }
            const Holder holder = in_use ? ask_holder(card_port()) : Holder::OTHER;
            if (holder == Holder::CHECKING){
                return;
            }
            m_busy_asked_ms = now_ms();
            const bool changed = !m_said_busy || m_busy_holder != (int)holder;
            m_said_busy = true;
            m_busy_holder = (int)holder;
            if (!changed){
                return;
            }
            if (!in_use){
                global_logger_tagged().log(
                    "Card feed: port " + std::to_string(card_port()) + " cannot be used (" +
                    m_server.errorString().toStdString() + "). Trying again every second.",
                    COLOR_RED
                );
            }else if (holder == Holder::AIPLAYSALL){
                global_logger_tagged().log(
                    "Card feed: port " + std::to_string(card_port()) + " is held by another AIPlaysAll window "
                    "that answers; it had the card open a moment ago and lets the port go " +
                    std::to_string(RELEASE_MS / 1000) + " s after its card is closed. Trying again every second.",
                    COLOR_ORANGE
                );
            }else{
                global_logger_tagged().log(
                    "Card feed: " + holder_advice(card_port(), holder, false).toStdString(),
                    COLOR_RED
                );
            }
            return;
        }
        m_said_busy = false;
        m_busy_holder = -1;
        global_logger_tagged().log(
            "Card feed: the picture of the capture card is at " + page_url().toStdString() + ".",
            COLOR_BLUE
        );
        return;
    }
    if (last != 0 && now - last > RELEASE_MS){
        global_logger_tagged().log(
            "Card feed: no picture of the capture card for " + std::to_string(RELEASE_MS / 1000) +
            " s; port " + std::to_string(card_port()) + " is let go.",
            COLOR_BLUE
        );
        drop_all();
        m_server.close();
        m_tick.stop();
    }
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
            update_viewers();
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
    switch (route_of(client.head, is_local(socket->peerAddress()))){
    case Route::PAGE:
        reply(socket, 200, "text/html; charset=utf-8", card_page());
        return;
    case Route::STATUS:{
        bool ok = false;
        QJsonObject object;
        object["text"] = status_text(&ok);
        object["ok"] = ok;
        reply(socket, 200, "application/json", QJsonDocument(object).toJson(QJsonDocument::Compact));
        return;
    }
    case Route::PICTURE:{
        QByteArray jpeg;
        quint64 serial = 0;
        if (has_card() && latest_jpeg(jpeg, serial)){
            reply(socket, 200, "image/jpeg", jpeg);
        }else{
            reply(socket, 503, "text/plain", status_text(nullptr).toUtf8());
        }
        return;
    }
    case Route::STREAM:
        client.streaming = true;
        client.head.clear();
        socket->write(
            "HTTP/1.1 200 OK\r\n"
            "Content-Type: multipart/x-mixed-replace; boundary=frame\r\n"
            "Cache-Control: no-store\r\n"
            "Connection: close\r\n\r\n"
        );
        update_viewers();
        m_tick.start();
        return;
    case Route::FORBIDDEN:
        reply(socket, 403, "text/plain", "Only this computer may look.");
        return;
    case Route::NOT_FOUND:
        reply(socket, 404, "text/plain", "Not here.");
        return;
    case Route::BAD:
        reply(socket, 400, "text/plain", "Only GET.");
        return;
    }
}

void Server::update_viewers(){
    const int count = viewers();
    const int before = g_viewers.exchange(count);
    if (before == 0 && count > 0){
        global_logger_tagged().log("Card feed: someone looks; the pictures of the card are made for it.", COLOR_BLUE);
    }else if (before > 0 && count == 0){
        global_logger_tagged().log("Card feed: nobody looks; no more pictures are made.", COLOR_BLUE);
        std::lock_guard<std::mutex> lg(g_lock);
        g_jpeg.clear();
    }
}

void Server::on_tick(){
    if (viewers() == 0){
        m_tick.stop();
        return;
    }
    QByteArray jpeg;
    quint64 serial = 0;
    if (!has_card() || !latest_jpeg(jpeg, serial)){
        return;
    }
    const qint64 now = now_ms();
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
    update_viewers();
}



//  ---------------------------------------------------------------------
//  The checks
//  ---------------------------------------------------------------------

int run_card_feed_self_check(QString& log){
    int failed = 0;
    const auto check = [&](bool ok, const QString& what){
        log += (ok ? "  OK      " : "  FAILED  ") + what + "\n";
        if (!ok){
            failed++;
        }
    };
    check(route_of("GET /card HTTP/1.1\r\nHost: x\r\n\r\n", true) == Route::PAGE, "card feed: the page");
    check(route_of("GET / HTTP/1.1\r\n\r\n", true) == Route::PAGE, "card feed: the page at /");
    check(route_of("GET /card.mjpg?n=5 HTTP/1.1\r\n\r\n", true) == Route::STREAM, "card feed: the stream, with a query");
    check(route_of("GET /card.jpg HTTP/1.1\r\n\r\n", true) == Route::PICTURE, "card feed: one picture");
    check(route_of("GET /v1/video?fps=15&width=960 HTTP/1.1\r\n\r\n", true) == Route::STREAM, "card feed: the stream for another installation");
    check(route_of("GET /status HTTP/1.1\r\n\r\n", true) == Route::STATUS, "card feed: the status");
    check(route_of("GET /phone HTTP/1.1\r\n\r\n", true) == Route::NOT_FOUND, "card feed: the phone is not here");
    check(route_of("GET /card HTTP/1.1\r\n\r\n", false) == Route::FORBIDDEN, "card feed: another computer is refused");
    check(route_of("POST /card HTTP/1.1\r\n\r\n", true) == Route::BAD, "card feed: only GET");
    check(card_page().contains("/card.mjpg") && card_page().contains("/status"), "card feed: the page asks for the stream and the status");
    check(page_url() == QString("http://127.0.0.1:%1/card").arg(card_port()) && card_port_for("1") == 8767 &&
          QString("http://127.0.0.1:%1/card").arg(card_port_for("1")) == "http://127.0.0.1:8767/card", "card feed: the address of the page");
    check(card_port_for("2") == 8772 && card_port_for("3") == 8773 && card_port_for("99") == 8869,
          "card feed: each installation has a port of its own (two consoles at once)");
    check(card_port_for("") == 8767 && card_port_for("ci-test") == 8767 && card_port_for("100") == 8767 && card_port_for("0") == 8767,
          "card feed: the main window and other ids take the port of installation 1");
    check(card_port_for("2") != 8765 && card_port_for("2") != 8766 && card_port_for("2") != 8767,
          "card feed: no installation takes the port of installation 1, nor 8765 and 8766");
    //  A picture in the stream, as another installation reads it.
    check(stream_part("JPEG") == "--frame\r\nContent-Type: image/jpeg\r\nContent-Length: 4\r\n\r\nJPEG\r\n", "card feed: a picture of the stream");
    //  Who holds the port: another AIPlaysAll answers its /status; something else does not.
    check(holder_of_reply("HTTP/1.1 200 OK\r\nContent-Type: application/json\r\n\r\n{\"ok\":true,\"text\":\"x\",\"lost\":false}") == Holder::AIPLAYSALL,
        "card feed: the port: another AIPlaysAll answers");
    check(holder_of_reply("HTTP/1.1 200 OK\r\n\r\n<html></html>") == Holder::OTHER, "card feed: the port: another program answers");
    check(holder_of_reply("HTTP/1.1 404 Not Found\r\n\r\n{\"ok\":true,\"text\":\"x\"}") == Holder::OTHER, "card feed: the port: not found is not AIPlaysAll");
    check(holder_of_reply("") == Holder::SILENT, "card feed: the port: no answer");
    check(holder_advice(8767, Holder::SILENT, false).contains("8767") && holder_advice(8767, Holder::AIPLAYSALL, false).isEmpty(),
        "card feed: the port: advice when it does not answer, none when it does");
    int width = 0;
    int height = 0;
    int interval = 0;
    quality_limits(Quality::LIGHT, width, height, interval);
    check(width == 1280 && height == 720 && interval >= 30, "card feed: light is 720p, 30 a second");
    quality_limits(Quality::FULL_60, width, height, interval);
    check(width == 1920 && height == 1080 && interval < 17, "card feed: full is 1080p, 60 a second");
    //  A picture made the way offer() makes it.
    {
        QImage image(1920, 1080, QImage::Format_RGB32);
        image.fill(Qt::darkGreen);
        image = shrink_to_width(image, std::min(1280, image.width() * 720 / image.height()));
        const QByteArray jpeg = jpeg_of(image, JPEG_QUALITY);
        check(jpeg.startsWith("\xFF\xD8"), "card feed: a picture is made JPEG");
        check(QImage::fromData(jpeg, "JPG").size() == QSize(1280, 720), "card feed: and it is 1280 x 720");
    }
    //  Which installation has the card open.
    failed += CardClaim::run_card_claim_self_check(log);
    //  Which installation has a board open (two installations, two boards).
    {
        PortInfo none;
        none.name = "COM1";
        none.description = "Communications Port";
        PortInfo board;
        board.name = "COM7";
        board.chip = "CP210x";
        PortInfo pico;
        pico.name = "COM9";
        pico.vendor = 0x2E8A;
        check(pick_board_port({none}).isEmpty(), "board claim: a port without a board is no board");
        check(pick_board_port({none, board, pico}) == "COM7", "board claim: the first free board is taken");
        const std::string port = "COM" + std::to_string(200 + QDateTime::currentMSecsSinceEpoch() % 50);
        std::string why;
        check(claim_board_port(port, why) && why.empty(), "board claim: a free port is claimed");
        check(board_port_holder(QString::fromStdString(port)).isEmpty(), "board claim: what this installation has is not held by another");
        release_board_port(port);
        check(board_port_holder(QString::fromStdString(port)).isEmpty(), "board claim: free again after the release");

        //  The port of a phone: who uses the phone, not who opened the port.
        PortInfo phone;
        phone.name = "COM6";
        phone.vendor = 0x04E8;
        check(is_phone_port(phone) && !is_board_port(phone) && !is_phone_port(board), "phone port: a phone is no board");
        InstanceInfo first;
        first.id = "test-1";
        first.name = "GO";
        InstanceInfo second;
        second.id = "test-2";
        check(port_user(phone, {first, second}).text.isEmpty(), "phone port: nobody used the phone");
        first.phone_used = 1000;
        second.phone_used = 2000;
        PortUser user = port_user(phone, {first, second});
        check(!user.open && !user.here && user.text.contains("test-2"), "phone port: the one that used it last");
        first.phone_open = true;
        user = port_user(phone, {second, first});
        check(user.open && !user.here && user.text.contains("GO"), "phone port: the one that uses it now goes first");
    }
    return failed;
}


}
}
}
