/*  AIPlaysAll Discord Log
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The live log of the program that runs, in a channel of Discord: the lines
 *  that the Watch page shows, bundled at most once a minute, and the rest when
 *  the program ends. Off until its option is on (the Discord panel, tab
 *  Channels), and only to a webhook with the tag Log: "Notifs" does not get it.
 *
 *    - A message of Discord takes 2000 characters. There are at most
 *      MESSAGES_A_TIME a minute: of a busy minute the newest lines go, with how
 *      many were left out.
 *    - What is private is taken out of every line (AIPlaysAll_Scrub.h).
 *    - It pings nobody, whatever a line says, and comes without a sound.
 *    - The program that runs only puts its line in a list. The window's thread
 *      sends, one message after the other, without waiting for the answer, and
 *      beside the queue of the other messages: a Discord that does not answer
 *      holds up neither. Only the last lines go through that queue: the program
 *      waits for it when it closes.
 *
 *  Experimental: checked against a made-up Discord.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_DiscordLog_H
#define PokemonAutomation_AIPlaysAll_DiscordLog_H

#include <stdint.h>
#include <atomic>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <vector>
#include <QObject>
#include <QString>
#include <QUrl>

class QNetworkAccessManager;

namespace PokemonAutomation{

class JsonObject;
class UnitTestDatabase;

namespace AIPlaysAll{
namespace DiscordLog{


//  ---- From the thread of the program.

//  "title": what stands above the lines.
void program_started(const std::string& title);
//  Sends what is left.
void program_ended();

//  ---- The window's thread.

//  Starts to listen to the log and to send. "say" gets what goes wrong (it must not write that in the log itself).
void start(std::function<void(const std::string& text, bool problem)> say);
//  Would the log go anywhere, if its option is on?
bool has_webhook();



//  ---- The parts, for the tests.

constexpr qsizetype MOST_CHARACTERS = 2000;
constexpr size_t MESSAGES_A_TIME = 3;
constexpr int64_t EVERY_MS = 60 * 1000;

struct LogMessage{
    QString text;
    size_t lines = 0;           //  how many are in it
};
//  A line of the log as it is sent: without what is private, with a short time, and not too long.
QString line_to_send(const std::string& line);
//  The messages for these lines, the oldest first. Too many lines: the newest. "left_out": those that were left out before.
std::vector<LogMessage> make_messages(const QString& title, const std::deque<std::string>& lines, size_t left_out);
//  What Discord gets.
JsonObject message_json(const QString& text);
//  Does this row of the table of webhooks get the log?
bool takes_log(bool enabled, const std::string& address, const std::string& tags);


//  The lines of the run that are not sent yet. From any thread; it never waits for the network.
class LogBundler{
public:
    void started(const std::string& title, int64_t now);
    //  Off: nothing is kept.
    void collect(bool on);
    void add(const std::string& line);
    //  What is to go now. Nothing: no lines, or less than a minute after the last time.
    std::vector<LogMessage> take(int64_t now);
    //  The run is over: the rest.
    std::vector<LogMessage> ended();
    //  Lines that were taken, but nobody got.
    void not_sent(size_t lines);

private:
    void clear();

    std::atomic<bool> m_collect{false};
    std::mutex m_lock;
    bool m_running = false;
    QString m_title;
    std::deque<std::string> m_lines;
    size_t m_left_out = 0;
    int64_t m_last = 0;
};


struct Target{
    QUrl address;
    int64_t delay_ms = 0;       //  the delay of its row
};

class Sender : public QObject{
public:
    Sender(
        QObject* parent, LogBundler& log, std::function<std::vector<Target>()> targets,
        std::function<void(const std::string& text, bool problem)> say
    );
    //  Every few seconds.
    void look(int64_t now);
    //  Is there something that is not sent yet?
    bool busy() const{ return m_sending || !m_waiting.empty(); }

private:
    //  A message to all of the webhooks: did one of them take it?
    struct Bundle{
        size_t lines = 0;
        size_t to_go = 0;
        bool taken = false;
    };
    struct Waiting{
        QUrl address;
        std::string json;
        int64_t due = 0;
        bool second_try = false;
        std::shared_ptr<Bundle> bundle;
    };
    void send_next(int64_t now);
    void answered(Waiting one, int status, int64_t wait_ms);

private:
    LogBundler& m_log;
    std::function<std::vector<Target>()> m_targets;
    std::function<void(const std::string& text, bool problem)> m_say;
    QNetworkAccessManager* m_network;
    std::deque<Waiting> m_waiting;
    bool m_sending = false;
    int64_t m_not_before = 0;
    std::string m_said;
};


void add_tests_DiscordLog(UnitTestDatabase& database);



}
}
}
#endif
