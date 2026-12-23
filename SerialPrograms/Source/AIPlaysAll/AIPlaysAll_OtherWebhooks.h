/*  AIPlaysAll Other Webhooks
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The messages of the programs to another address than a webhook of Discord,
 *  in the same table (the Discord panel, tab Channels):
 *
 *    - ntfy (https://ntfy.sh), a free app that shows the messages of a topic
 *      on a phone, with the picture: "https://ntfy.sh/<topic>", or
 *      "ntfy://<server>/<topic>" for a server of your own, as the links of its
 *      app ("?secure=false": without https; "?auth=...": with a login).
 *    - Every other address gets the message as JSON, without the picture:
 *      Home Assistant, n8n, Node-RED, or a program of your own.
 *
 *  Written from ntfy's documentation (https://ntfy.sh/docs/publish/): nothing
 *  of ntfy is in this program. Experimental.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_OtherWebhooks_H
#define PokemonAutomation_AIPlaysAll_OtherWebhooks_H

#include <atomic>
#include <string>
#include <vector>
#include <QByteArray>
#include <QNetworkRequest>
#include <QString>
#include <QUrl>

class QEventLoop;
class QNetworkReply;

namespace PokemonAutomation{

class JsonValue;
class Logger;
class UnitTestDatabase;

namespace AIPlaysAll{
namespace OtherWebhooks{


enum class Kind{
    DISCORD,    //  And everything that is not an address: as before.
    NTFY,
    JSON,
};
Kind kind_of(const QUrl& url);
//  The address as it was typed or pasted in the table.
QUrl address_of(const std::string& text);


//  A topic of ntfy that nobody can guess: its name is the only lock on it.
QString new_topic();
//  The topic of an address of ntfy; empty when it has none.
QString topic_of(const QUrl& url);


struct Message{
    QNetworkRequest request;
    QByteArray body;
};
//  A message as it was made for Discord (its "embeds"), for this address.
//  "ping": true lets a phone ring louder. "file" is the picture of the message
//  (or a clip), or empty. A second message is for when the first is refused:
//  it is the same one without the picture, which a server can find too large.
std::vector<Message> make_messages(const QUrl& url, const JsonValue& json, const std::string& file);

//  Why the message was not taken, for the log. Empty: it was.
std::string refusal(Kind kind, const QNetworkReply& reply);

//  Sends it and waits for the answer. The one who asks can end that early:
//  set "stopping", and leave the loop. What goes wrong is in the log.
void send(
    Logger& logger, QEventLoop& loop, const std::atomic<bool>& stopping,
    const QUrl& url, const JsonValue& json, const std::string& file
);


//  Against a made-up server (AIPlaysAll_OtherWebhooks_Tests.cpp).
void add_tests_OtherWebhooks(UnitTestDatabase& database);



}
}
}
#endif
