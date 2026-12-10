/*  AIPlaysAll Phone Feed: the picture of the phone (Raspberry Pi) for OBS
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  A phone has no capture card: its picture comes from the agent on the
 *  Raspberry Pi (/v1/video of Mobile/agent, JPEG pictures). To stream it,
 *  OBS shows it as a "Browser" source, straight from AIPlaysAll and without
 *  a Window Capture, so the overlay of the Twitch stream stays on top of it
 *  and the window of AIPlaysAll may be covered or small.
 *
 *  AIPlaysAll passes the pictures of the agent on as they came (no second
 *  JPEG), on a small web server of its own:
 *
 *    - /phone        the page for the Browser source: the phone in the
 *                    middle, as big as fits, on a transparent background.
 *    - /phone.mjpg   the pictures as a stream (multipart/x-mixed-replace).
 *    - /phone.jpg    the newest picture.
 *    - /phone.pcm    the sound of the phone (raw PCM, 16-bit little-endian,
 *                    48000 Hz, two channels, as the agent gives it: agent
 *                    0.4.0, Android 11+). The page plays it with Web Audio,
 *                    a tenth of a second behind; OBS hears it through the
 *                    source ("Control audio via OBS").
 *    - /status       {"ok": ..., "text": ..., "lost": ...}: why there is no
 *                    picture, and whether it was there and is gone (the page
 *                    then says so over the last picture, so the stream is not
 *                    a frozen or black phone without a word).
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

#ifndef PokemonAutomation_AIPlaysAll_PhoneFeed_H
#define PokemonAutomation_AIPlaysAll_PhoneFeed_H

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
namespace AIPlaysAll{

class MobileVideo;
class MobileAudio;

namespace PhoneFeed{


//  The standard port: http://127.0.0.1:8766/phone
constexpr uint16_t PHONE_PORT_DEFAULT = 8766;

//  The page for the Browser source.
const QByteArray& phone_page();

//  What a request asks for.
enum class Route{
    PAGE,
    STREAM,
    SOUND,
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

//  The key for the home network that builds before the key of its own made
//  from the token of the agent. Used once, as the first key of its own, so
//  that the address in OBS keeps working after an update.
QString key_of(const QString& token);
//  A new key: 24 hex digits (96 random bits of the system).
QString random_key();

//  The key that OBS on another computer gives ("?key=" in its address). Its
//  own, saved like the other keys (Assistant::Secret::PHONE_FEED_KEY): made
//  once (from the token of an older build, else at random) and kept until
//  new_feed_key(). Not the token of the agent, and nothing to get it from.
QString feed_key();
//  Makes a new key and saves it: an address with the old one (an OBS
//  source, a link that leaked) stops working at once, and who looks with it
//  now is dropped. False: it could not be saved ("error" says why); the new
//  key holds until the program closes.
bool new_feed_key(QString& error);

//  An address of this computer that "other" (OBS on another computer) can
//  reach: one in the same network when there is one. Empty: none.
QString address_for(const QString& other);


//  Who holds a port of this computer that AIPlaysAll could not listen on.
enum class Holder{
    AIPLAYSALL,     //  another AIPlaysAll that answers on /status: it serves there
    OTHER,          //  something that answers, but not as AIPlaysAll
    SILENT,         //  no answer in time: most often an old AIPlaysAll that hangs
    CHECKING,       //  (asked again while asking: not known yet)
};
//  What an answer to "GET /status" says about who gave it.
Holder holder_of_reply(const QByteArray& reply);
//  Asks 127.0.0.1:"port" for /status and waits at most "timeout_ms" (an
//  event loop without user input, in the thread of the window).
Holder ask_holder(uint16_t port, int timeout_ms = 1000);
//  What to do about it, translated or in English (for the log). Empty for
//  AIPLAYSALL and CHECKING.
QString holder_advice(uint16_t port, Holder holder, bool translated);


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
    //  Not listening, because another AIPlaysAll that answers serves the
    //  phone's picture on this port already: OBS gets it from there.
    bool shared() const;
    //  Why the port cannot be had, and what to do (translated); empty when
    //  listening or shared.
    QString port_problem() const;

    //  The address of the page for OBS on "obs_host" (127.0.0.1: this
    //  computer). Empty: OBS on another computer cannot reach this one.
    QString page_url(const QString& obs_host) const;

    //  The key changed (new_feed_key()): who looks now is dropped, and only
    //  the new key lets another computer in.
    void key_changed();

    //  How many look at the stream now, and listen to the sound.
    int viewers() const;
    int listeners() const;
    //  Why there is no picture, or that there is one (translated).
    QString status_text(bool* ok = nullptr) const;
    //  Somebody looks, and the picture stopped coming (for a few seconds, or
    //  none came since the stream of the Pi was opened). "since_ms": since
    //  when (ms since epoch).
    bool picture_lost(qint64* since_ms = nullptr) const;

private:
    struct Client{
        QByteArray head;
        bool streaming = false;
        quint64 sent = 0;
        qint64 sent_ms = 0;
        //  The sound: where it is in the sound of the phone (MobileAudio::total()).
        bool sound = false;
        quint64 sound_at = 0;
    };

    void on_connection();
    void on_read(QTcpSocket* socket);
    void on_tick();
    void reply(QTcpSocket* socket, int status, const char* type, const QByteArray& body);
    void start_video();
    void stop_video();
    void start_audio();
    void stop_audio();
    void drop_all();
    //  Who holds "port" (asked again after a while), logged when it changes.
    Holder holder_now(uint16_t port);

private:
    QTcpServer m_server;
    uint16_t m_port = 0;
    //  The last answer of holder_now(): for which port and when (0: none).
    Holder m_holder = Holder::SILENT;
    uint16_t m_holder_port = 0;
    qint64 m_holder_ms = 0;
    bool m_home_network = false;
    QString m_key;
    std::map<QTcpSocket*, Client> m_clients;
    QTimer m_tick;
    std::unique_ptr<MobileVideo> m_video;
    std::unique_ptr<MobileAudio> m_audio;
    //  When the stream of the Pi was opened, and when its newest picture came
    //  (ms since epoch; 0: none yet).
    qint64 m_video_opened_ms = 0;
    quint64 m_last_serial = 0;
    qint64 m_last_picture_ms = 0;
    //  The phone of the settings when the stream of the Pi was opened (empty: none).
    QString m_host;
    //  When the last viewer or listener went away (0: somebody looks or listens).
    qint64 m_idle_since = 0;
    qint64 m_quiet_since = 0;
};

//  The program's server (made at the first call, in the thread of the window).
Server& server();


//  0: all is well; otherwise how many checks failed (written to "log").
int run_phone_feed_self_check(QString& log);


}
}
}
#endif
