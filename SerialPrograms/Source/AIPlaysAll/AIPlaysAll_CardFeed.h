/*  AIPlaysAll Card Feed: the picture of the capture card for another installation
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Windows gives a capture card to one program at a time. The installation
 *  that has the card open passes its picture on, so that another installation
 *  (the same card, 7 December 2026) still shows the game:
 *
 *    - /v1/video     the pictures as a stream (multipart/x-mixed-replace),
 *                    as another installation reads it (MobileVideo); also
 *                    /card.mjpg.
 *    - /card         a page with the game as big as fits (for a browser).
 *    - /card.jpg     the newest picture.
 *    - /status       {"ok": ..., "text": ...}.
 *
 *  (Until 13 December 2026 OBS showed /card as a Browser source; AIPlaysAll
 *  no longer drives OBS: it streams to Twitch itself, AIPlaysAll_DirectStream.)
 *
 *  The pictures come from where the card is open in this process: the
 *  programs page (the setup's own preview) and a program's video (a frame
 *  listener of its VideoSession); offer() also hands each one to the stream.
 *  They are made JPEG only while somebody looks, in a thread of their own, at
 *  most 720p30: the window does not wait.
 *
 *  A card is open in one process at a time (the main window or one
 *  installation), so that process listens on its installation's port (8767
 *  for installation 1, card_port_for()); it lets the port go when no picture
 *  came for a while. Only this computer may look (127.0.0.1).
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_CardFeed_H
#define PokemonAutomation_AIPlaysAll_CardFeed_H

#include <stdint.h>
#include <map>
#include <QByteArray>
#include <QObject>
#include <QString>
#include <QTcpServer>
#include <QTimer>

class QTcpSocket;
class QVideoFrame;

namespace PokemonAutomation{
struct VideoFrameListener;
namespace AIPlaysAll{
namespace CardFeed{


//  The port of installation 1: http://127.0.0.1:8767/card
constexpr uint16_t CARD_PORT = 8767;

//  Each installation has a port of its own, so that two installations with a
//  card each (two consoles at once, MajorLOL 10 December 2026) both serve it:
//  installation 1 (and the main window, or an id that is not a number) 8767,
//  installation N 8770 + N (8772, 8773, ...), up to installation 99.
uint16_t card_port_for(const QString& installation);
//  The port of this process's installation.
uint16_t card_port();

//  The address of the page (on this computer), of this installation.
QString page_url();
//  One picture as a part of the stream (multipart/x-mixed-replace).
QByteArray stream_part(const QByteArray& jpeg);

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

//  The page for the Browser source.
const QByteArray& card_page();

//  How large and how often the pictures are made.
enum class Quality{
    LIGHT,          //  at most 1280 x 720, 30 a second
    FULL_30,        //  at most 1920 x 1080, 30 a second
    FULL_60,        //  at most 1920 x 1080, 60 a second
};
void set_quality(Quality quality);

//  A picture of the capture card. Any thread; it returns at once (with
//  nobody looking it only notes the time).
void offer(const QVideoFrame& frame);

//  For a VideoSession (add_frame_listener): passes each frame to offer().
VideoFrameListener& frame_listener();

//  A picture came from the card in the last few seconds.
bool has_card();

//  This process let go of its card (another installation takes it): the port
//  goes within a second, not 10 s after the last picture, so that the
//  installation that has the card now can listen on it.
void let_port_go();


//  What a request asks for.
enum class Route{
    PAGE,
    STREAM,
    PICTURE,
    STATUS,
    NOT_FOUND,
    FORBIDDEN,      //  from another computer
    BAD,            //  not a GET
};
Route route_of(const QByteArray& head, bool local);

//  The longest side to scale to, and how many ms at least between two pictures.
void quality_limits(Quality quality, int& width, int& height, int& interval_ms);


//  The server, in the thread of the window. Made by offer() at the first
//  picture of a card.
class Server : public QObject{
public:
    explicit Server(QObject* parent);
    ~Server();

    bool listening() const;
    int viewers() const;

private:
    struct Client{
        QByteArray head;
        bool streaming = false;
        quint64 sent = 0;
        qint64 sent_ms = 0;
    };

    void on_check();
    void on_connection();
    void on_read(QTcpSocket* socket);
    void on_tick();
    void reply(QTcpSocket* socket, int status, const char* type, const QByteArray& body);
    void update_viewers();
    void drop_all();

private:
    QTcpServer m_server;
    std::map<QTcpSocket*, Client> m_clients;
    QTimer m_check;
    QTimer m_tick;
    bool m_said_busy = false;
    //  While the port is held by another: who holds it (asked again every
    //  30 s), and when it was asked.
    int m_busy_holder = -1;
    qint64 m_busy_asked_ms = 0;
};


//  0: all is well; otherwise how many checks failed (written to "log").
int run_card_feed_self_check(QString& log);


}
}
}
#endif
