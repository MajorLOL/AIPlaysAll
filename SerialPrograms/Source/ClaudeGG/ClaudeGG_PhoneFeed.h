/*  Claude GG Phone Feed: the picture of the phone (Raspberry Pi) for OBS
 *
 *  Part of Claude GG, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  A phone has no capture card: its picture comes from the agent on the
 *  Raspberry Pi (/v1/video of Mobile/agent, JPEG pictures). To stream it,
 *  OBS shows it as a "Browser" source, straight from Claude GG and without
 *  a Window Capture, so the overlay of the Twitch stream stays on top of it
 *  and the window of Claude GG may be covered or small.
 *
 *  Claude GG passes the pictures of the agent on as they came (no second
 *  JPEG), on a small web server of its own:
 *
 *    - /phone        the page for the Browser source: the phone in the
 *                    middle, as big as fits, on a transparent background.
 *    - /phone.mjpg   the pictures as a stream (multipart/x-mixed-replace).
 *    - /phone.jpg    the newest picture.
 *    - /status       {"ok": ..., "text": ...}: why there is no picture.
 *
 *  The agent has one video pipeline for all who look: while a program of
 *  the phone runs, OBS gets the pictures of that same pipeline, and the Pi
 *  does no more work. With nobody looking, the stream of the Pi is closed
 *  a few seconds later.
 *
 *  Only this computer may look (127.0.0.1), unless OBS runs on another
 *  computer: then the home network may too, with a key in the address
 *  that is made from the token of the agent.
 *
 *  Experimental: not tried with OBS and a real phone yet.
 *
 */

#ifndef PokemonAutomation_ClaudeGG_PhoneFeed_H
#define PokemonAutomation_ClaudeGG_PhoneFeed_H

#include <stdint.h>
#include <map>
#include <memory>
#include <QByteArray>
#include <QHostAddress>
#include <QObject>
#include <QString>
#include <QTcpServer>
#include <QTimer>

class QTcpSocket;

namespace PokemonAutomation{
namespace ClaudeGG{

class MobileVideo;

namespace PhoneFeed{


//  The standard port: http://127.0.0.1:8766/phone
constexpr uint16_t PHONE_PORT_DEFAULT = 8766;

//  The page for the Browser source.
const QByteArray& phone_page();

//  What a request asks for.
enum class Route{
    PAGE,
    STREAM,
    PICTURE,
    STATUS,
    NOT_FOUND,
    FORBIDDEN,      //  from another computer, without the right key
    BAD,            //  not a GET
};
//  The head of a request ("GET /phone?key=... HTTP/1.1\r\n...") to its route.
//  "local": it came from this computer. "key": what another computer must
//  give ("key=" in the address); empty: no other computer may look.
Route route_of(const QByteArray& head, bool local, const QString& key);

//  One picture as a part of the stream.
QByteArray stream_part(const QByteArray& jpeg);

//  The key for the home network, made from the token of the agent (the same
//  token gives the same key, so the address in OBS keeps working).
QString key_of(const QString& token);

//  An address of this computer that "other" (OBS on another computer) can
//  reach: one in the same network when there is one. Empty: none.
QString address_for(const QString& other);


//  The server. One for the program (server()), in the thread of the window.
class Server : public QObject{
public:
    explicit Server(QObject* parent);
    ~Server();

    //  Listens on "port", for this computer only or for the home network too.
    //  Called again with other values, it starts again with those. False:
    //  it cannot listen, and "error" says why (in English).
    bool ensure(uint16_t port, bool home_network, QString& error);
    bool listening() const;
    uint16_t port() const{ return m_port; }

    //  The address of the page for OBS on "obs_host" (127.0.0.1: this
    //  computer). Empty: OBS on another computer cannot reach this one.
    QString page_url(const QString& obs_host) const;

    //  How many look at the stream now.
    int viewers() const;
    //  Why there is no picture, or that there is one (translated).
    QString status_text(bool* ok = nullptr) const;

private:
    struct Client{
        QByteArray head;
        bool streaming = false;
        quint64 sent = 0;
        qint64 sent_ms = 0;
    };

    void on_connection();
    void on_read(QTcpSocket* socket);
    void on_tick();
    void reply(QTcpSocket* socket, int status, const char* type, const QByteArray& body);
    void start_video();
    void stop_video();
    void drop_all();

private:
    QTcpServer m_server;
    uint16_t m_port = 0;
    bool m_home_network = false;
    QString m_key;
    std::map<QTcpSocket*, Client> m_clients;
    QTimer m_tick;
    std::unique_ptr<MobileVideo> m_video;
    //  The phone of the settings when the stream of the Pi was opened (empty: none).
    QString m_host;
    //  When the last viewer went away (0: somebody looks).
    qint64 m_idle_since = 0;
};

//  The program's server (made at the first call, in the thread of the window).
Server& server();


//  0: all is well; otherwise how many checks failed (written to "log").
int run_phone_feed_self_check(QString& log);


}
}
}
#endif
