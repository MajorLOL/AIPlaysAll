/*  AIPlaysAll Discord Cleanup
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Deletes this program's own messages from a channel of Discord once they
 *  are older than the hours of their row in the table of webhooks ("Delete
 *  After (hours)"; 0: never). Discord has no such setting itself.
 *
 *  A webhook can delete the messages that it posted itself, and nothing else.
 *  It cannot list them: Discord's answer to a message says its ID, and that is
 *  kept in UserSettings/AIPlaysAll-Discord-Messages.json of installation 1,
 *  one list for all the installations. The list has no address of a webhook
 *  in it, only the webhook's ID.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_DiscordCleanup_H
#define PokemonAutomation_AIPlaysAll_DiscordCleanup_H

#include <stdint.h>
#include <functional>
#include <map>
#include <string>
#include <vector>
#include <QByteArray>
#include <QObject>
#include <QString>
#include <QUrl>

class QNetworkAccessManager;

namespace PokemonAutomation{

class UnitTestDatabase;

namespace AIPlaysAll{
namespace DiscordCleanup{


//  ---- Any thread: for the ones that send.

//  The address to send a message to: with "wait=true" when its row deletes
//  its messages, for then Discord answers with the message.
QUrl address_to_send(const QUrl& webhook);
//  Discord took a message; "answer" is what it said.
void note_sent(const QUrl& webhook, const QByteArray& answer);

//  ---- The window's thread.

//  Looks every minute for messages that are old enough. "say" gets what was
//  done (and whether it is a problem).
void start(std::function<void(const std::string& text, bool problem)> say);



//  ---- The parts, for the tests.

//  "https://discord.com/api/webhooks/<ID>/<token>": the ID, or empty.
QString webhook_id(const QUrl& webhook);
//  Where a message of this webhook is deleted.
QUrl delete_address(const QUrl& webhook, const QString& message);

struct Message{
    QString webhook;            //  the ID of the webhook
    QString message;            //  the ID of the message
    int64_t posted = 0;         //  ms since 1970
    int64_t not_before = 0;     //  it is being deleted, or was refused: not again before this
};

//  A webhook that deletes its messages.
struct Rule{
    QUrl address;
    uint32_t hours = 0;
};
//  By the ID of the webhook.
using Rules = std::map<QString, Rule>;
//  Adds a row of the table. Two rows with one webhook: its messages stay as
//  long as the row that keeps them longest says.
void add_row(Rules& rules, const QUrl& address, uint32_t hours);

//  The list in the file. Every call reads it and writes it again under a lock:
//  the other installations use it as well.
class MessageList{
public:
    explicit MessageList(QString path);

    bool add(const Message& message);
    //  The oldest messages that are due, at most "limit". Nobody else gets them
    //  for the next minutes; what is not taken off in that time comes again.
    std::vector<Message> claim(const Rules& rules, int64_t now, size_t limit);
    bool remove(const Message& message);
    bool postpone(const std::vector<Message>& messages, int64_t not_before);

    std::vector<Message> read() const;

private:
    bool change(int wait_ms, const std::function<bool(std::vector<Message>& list)>& edit);
    bool write(const std::vector<Message>& list) const;

private:
    QString m_path;
};

//  Deletes what is due, one message after the other.
class Cleaner : public QObject{
public:
    Cleaner(
        QObject* parent, QString path, std::function<Rules()> rules,
        std::function<void(const std::string& text, bool problem)> say
    );
    void look(int64_t now);
    bool busy() const{ return m_busy; }

private:
    void next();
    void finish();

private:
    MessageList m_list;
    std::function<Rules()> m_rules;
    std::function<void(const std::string& text, bool problem)> m_say;
    QNetworkAccessManager* m_network;
    Rules m_now;
    std::vector<Message> m_todo;
    size_t m_deleted = 0;
    std::string m_problem;
    std::string m_said;
    bool m_busy = false;
};


void add_tests_DiscordCleanup(UnitTestDatabase& database);



}
}
}
#endif
