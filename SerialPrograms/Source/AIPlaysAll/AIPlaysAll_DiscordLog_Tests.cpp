/*  AIPlaysAll Discord Log: tests
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <map>
#include <QDateTime>
#include <QEventLoop>
#include <QHostAddress>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTimer>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/Json/JsonArray.h"
#include "Common/Cpp/Json/JsonObject.h"
#include "Common/Cpp/Json/JsonValue.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "AIPlaysAll_Discord.h"
#include "AIPlaysAll_DiscordLog.h"
#include "AIPlaysAll_PoolThread.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace DiscordLog{

namespace{

const int64_t MINUTE = 60 * 1000;

std::string text_of(const std::vector<LogMessage>& messages){
    std::string out;
    for (const LogMessage& message : messages){
        out += (out.empty() ? "" : "\n---\n") + message.text.toStdString();
    }
    return out;
}
std::string stamped(const std::string& text){
    return "I2026-12-27 15:50:57.123456 - [Program]: " + text;
}


class Test_Messages : public UnitTest{
public:
    Test_Messages()
        : UnitTest("AIPlaysAll::DiscordLog - the messages")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        //  A few lines.
        {
            const std::vector<LogMessage> messages = make_messages("Switch: Auto Story", {
                stamped("<b>Starting</b>"), "", stamped("One\nTwo"), "without a time",
            }, 0);
            if (text_of(messages) != "**Switch: Auto Story**\n```\n15:50:57 [Program]: Starting\n15:50:57 [Program]: One\nTwo\nwithout a time\n```" || messages[0].lines != 3){
                return "a few lines:\n" + text_of(messages);
            }
            if (text_of(make_messages("X", {"a"}, 1)) != "**X** (1 earlier line left out)\n```\na\n```" ||
                text_of(make_messages("X", {"a"}, 7)) != "**X** (7 earlier lines left out)\n```\na\n```" ||
                !make_messages("X", {}, 7).empty() || !make_messages("X", {"", " "}, 0).empty()
            ){
                return "what was left out before, and nothing to say";
            }
        }
        //  Far too many: the newest, in their order, in a few messages that Discord takes.
        for (const size_t length : {(size_t)1, (size_t)40, (size_t)299, (size_t)5000}){
            std::deque<std::string> lines;
            for (int c = 0; c < 6000; c++){
                lines.push_back(std::to_string(100000 + c) + (length > 6 ? std::string(length - 6, 'x') : std::string()));
            }
            const std::string name = "lines of " + std::to_string(length) + ": ";
            const std::vector<LogMessage> messages = make_messages(QString(500, 'T'), lines, 1000000);
            if (messages.size() != MESSAGES_A_TIME){
                return name + std::to_string(messages.size()) + " messages";
            }
            size_t sent = 0;
            int next = -1;
            for (const LogMessage& message : messages){
                if (message.text.size() > MOST_CHARACTERS || message.text.size() < 1500 || message.text.count("```") != 2 || !message.text.endsWith("\n```")){
                    return name + "a message of " + std::to_string(message.text.size()) + " characters";
                }
                sent += message.lines;
                for (const QString& line : message.text.split('\n')){
                    if (!line.startsWith("10")){
                        continue;
                    }
                    const int number = line.left(6).toInt();
                    if (next >= 0 && number != next){
                        return name + "the order";
                    }
                    next = number + 1;
                }
            }
            if (next != 106000){
                return name + "the newest line is missing";
            }
            if (!messages[0].text.contains("(" + QString::number(1006000 - sent) + " earlier lines left out)") || messages[1].text.contains("left out")){
                return name + "how many were left out: " + messages[0].text.left(200).toStdString();
            }
        }
        //  Nothing private, also where a long line is cut, and nothing that ends the block.
        {
            //  (The key is put together here: GitHub reports one that is written out.)
            const std::string hook = "https://discord.com/api/webhooks/123456789/abcdefghijklmnop";
            const std::string sent = text_of(make_messages("X", {
                "to " + hook, std::string(275, 'y') + " AIza" + std::string(35, 'x'), "C:\\Users\\Someone\\file.png", "password: hunter22", "```@everyone```",
            }, 0));
            for (const char* secret : {"123456789", "abcdef", "Someone", "hunter22", "AIza", "```@"}){
                if (sent.find(secret) != std::string::npos){
                    return std::string("it says ") + secret + ":\n" + sent;
                }
            }
            if (sent.find("'''@everyone'''") == std::string::npos){
                return "the marks of a block:\n" + sent;
            }
        }
        //  Letters of more than one byte are not cut in half.
        {
            std::string smiles;
            for (int c = 0; c < 400; c++){
                smiles += "\xf0\x9f\x98\x80";
            }
            const QString line = line_to_send("a" + smiles);
            const QString other = line_to_send(smiles);
            if (line.size() > 300 || other.size() > 300 || !line.isValidUtf16() || !other.isValidUtf16() || !line.endsWith(QChar(0x2026))){
                return "half a letter";
            }
        }
        //  What Discord gets: it pings nobody and makes no sound.
        {
            const QJsonObject json = QJsonDocument::fromJson(QByteArray::fromStdString(message_json("@everyone \"\u00e9\"").dump())).object();
            const QJsonObject mentions = json["allowed_mentions"].toObject();
            if (json["content"].toString() != QString::fromUtf8("@everyone \"\u00e9\"") || !mentions["parse"].isArray() || !mentions["parse"].toArray().isEmpty() || mentions.size() != 1 || json["flags"].toInt() != 4096){
                return "the JSON: " + message_json("@everyone").dump();
            }
        }
        //  Which rows of the table get it.
        {
            const std::string hook = "https://discord.com/api/webhooks/12/token";
            if (!takes_log(true, hook, "Notifs, Log") || !takes_log(true, " " + hook, "log")){
                return "a webhook with the tag";
            }
            if (takes_log(true, hook, "Notifs, Showcase, Programs") || takes_log(false, hook, "Log") || takes_log(true, "", "Log") || takes_log(true, "https://ntfy.sh/topic", "Log")){
                return "a webhook that must not get it";
            }
        }
        //  Off, also with the settings of a version that did not have it.
        {
            Discord::DiscordOption fresh;
            Discord::DiscordOption on;
            on.MESSAGES.LIVE_LOG = true;
            Discord::DiscordOption back;
            back.load_json(on.to_json());
            if (fresh.MESSAGES.LIVE_LOG || !back.MESSAGES.LIVE_LOG){
                return "the option is off, and kept when it is on";
            }
        }
        return true;
    }
};


class Test_Bundler : public UnitTest{
public:
    Test_Bundler()
        : UnitTest("AIPlaysAll::DiscordLog - once a minute")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        const int64_t now = 1800000000000;
        LogBundler log;
        log.collect(true);
        log.add("before the run");
        log.started("Run", now);
        if (!log.take(now + 2 * MINUTE).empty()){
            return "a line from before the run";
        }
        log.started("Run", now);
        log.add("one");
        if (!log.take(now + MINUTE - 1).empty()){
            return "not within the first minute";
        }
        if (text_of(log.take(now + MINUTE)) != "**Run**\n```\none\n```"){
            return "after a minute";
        }
        log.add("two");
        if (!log.take(now + 2 * MINUTE - 1).empty()){
            return "twice in a minute";
        }
        log.add(stamped("[DiscordWebhookSender]: Sending Webhook Message... (queue = 1)"));
        log.add(stamped("Scheduling Webhook Message... (queue = 1)"));
        log.add(stamped("Discord: 3 old messages deleted."));
        log.add(stamped("Discord: a message could not be put on the list of messages to delete later. It stays in the channel."));
        log.not_sent(5);
        if (text_of(log.take(now + 2 * MINUTE)) != "**Run** (5 earlier lines left out)\n```\ntwo\n```"){
            return "the lines of an answer that did not come, and those about the messages themselves";
        }
        log.add("three");
        if (text_of(log.ended()) != "**Run**\n```\nthree\n```"){
            return "the rest at the end, at once";
        }
        log.add("after the run");
        if (!log.ended().empty() || !log.take(now + 9 * MINUTE).empty()){
            return "a line from after the run";
        }

        //  The clock is set back an hour.
        log.started("Run", now);
        log.add("late");
        if (!log.take(now - 60 * MINUTE).empty() || log.take(now - 59 * MINUTE).size() != 1){
            return "the clock of the computer";
        }

        //  Switched off, and many threads at once.
        log.started("Run", now);
        log.add("kept");
        log.collect(false);
        log.add("not kept");
        log.collect(true);
        if (!log.take(now + MINUTE).empty()){
            return "switched off";
        }
        std::vector<PoolThread> threads;
        for (int t = 0; t < 4; t++){
            threads.emplace_back([&log]{
                for (int c = 0; c < 2000; c++){
                    log.add(std::string(290, 'z'));
                }
            });
        }
        for (PoolThread& thread : threads){
            thread.join();
        }
        size_t sent = 0;
        const std::vector<LogMessage> messages = log.ended();
        for (const LogMessage& message : messages){
            sent += message.lines;
        }
        if (messages.empty() || !messages[0].text.contains("(" + QString::number(8000 - sent) + " earlier lines left out)")){
            return "every line is sent or counted";
        }
        return true;
    }
};


//  A made-up Discord, on the thread of the test: each webhook has its answers.
class FakeDiscord : public QObject{
public:
    explicit FakeDiscord(std::map<QByteArray, std::vector<int>> answers)
        : m_answers(std::move(answers))
    {
        connect(&m_server, &QTcpServer::newConnection, this, [this]{
            while (QTcpSocket* socket = m_server.nextPendingConnection()){
                connect(socket, &QTcpSocket::readyRead, this, [this, socket]{ read(socket); });
                connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
            }
        });
    }
    bool start(){
        return m_server.listen(QHostAddress::LocalHost);
    }
    QUrl webhook(const char* id) const{
        return QUrl("http://127.0.0.1:" + QString::number(m_server.serverPort()) + "/api/webhooks/" + id + "/token");
    }

    //  What each webhook was sent, whatever it answered.
    std::map<QByteArray, QStringList> got;

private:
    void read(QTcpSocket* socket){
        QByteArray& request = m_requests[socket];
        request += socket->readAll();
        const qsizetype head = request.indexOf("\r\n\r\n");
        if (head < 0){
            return;
        }
        const QByteArray headers = request.left(head).toLower();
        const qsizetype length = headers.indexOf("content-length:");
        const qsizetype size = headers.mid(length + 15, headers.indexOf("\r\n", length) < 0 ? -1 : headers.indexOf("\r\n", length) - length - 15).trimmed().toLongLong();
        if (request.size() < head + 4 + size){
            return;
        }
        const QByteArray id = request.split('/')[3];
        QStringList& texts = got[id];
        texts << QJsonDocument::fromJson(request.mid(head + 4)).object()["content"].toString();
        const std::vector<int>& answers = m_answers[id];
        const int status = (size_t)texts.size() <= answers.size() ? answers[(size_t)texts.size() - 1] : 204;
        socket->write("HTTP/1.1 " + QByteArray::number(status) + " Text\r\nRetry-After: 0.02\r\nContent-Length: 0\r\nConnection: close\r\n\r\n");
        m_requests.erase(socket);
        socket->disconnectFromHost();
    }

    std::map<QByteArray, std::vector<int>> m_answers;
    std::map<QTcpSocket*, QByteArray> m_requests;
    QTcpServer m_server;
};

class Test_Sender : public UnitTest{
public:
    Test_Sender()
        : UnitTest("AIPlaysAll::DiscordLog - sending")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        //  First: without a loop on this thread, Qt does not tell the server that somebody asks.
        QEventLoop loop;
        struct Case{
            const char* name;
            std::map<QByteArray, std::vector<int>> answers;
            int first;              //  how often each webhook was asked for the first bundle
            int second;
            bool counted;           //  the next bundle says that the lines of the first one were left out
            size_t said;
        };
        for (const Case& test : std::vector<Case>{
            {"sent", {{"1", {204}}, {"2", {204}}}, 1, 1, false, 0},
            {"Discord asks to wait", {{"1", {429, 204}}, {"2", {204}}}, 2, 1, false, 0},
            {"one webhook is gone", {{"1", {404}}, {"2", {204}}}, 1, 1, false, 2},
            {"both refuse it", {{"1", {404}}, {"2", {404}}}, 1, 1, true, 2},
            {"Discord is down", {{"1", {503, 503}}, {"2", {503, 503}}}, 2, 2, true, 2},
        }){
            const std::string name = test.name;
            FakeDiscord discord(test.answers);
            if (!discord.start()){
                return "No port is free on this computer.";
            }
            LogBundler log;
            std::vector<std::string> said;
            bool on = true;
            Sender sender(
                nullptr, log,
                [&]{ return on ? std::vector<Target>{{discord.webhook("1"), 0}, {discord.webhook("2"), 0}} : std::vector<Target>(); },
                [&](const std::string& text, bool){ said.push_back(text); }
            );
            //  As the program does it: a look every moment, here until all is sent.
            int64_t ahead = 0;
            const auto send = [&]{
                QTimer poll;
                int polls = 0;
                QObject::connect(&poll, &QTimer::timeout, &loop, [&]{
                    sender.look(QDateTime::currentMSecsSinceEpoch() + ahead);
                    if (!sender.busy() || ++polls > 2000){
                        loop.quit();
                    }
                });
                poll.start(5);
                loop.exec();
                return !sender.busy();
            };
            log.started("Run", QDateTime::currentMSecsSinceEpoch());
            sender.look(QDateTime::currentMSecsSinceEpoch());
            log.add("one");
            log.add("two");
            if (!send() || !discord.got.empty()){
                return name + ": sent within a minute";
            }
            ahead = MINUTE;
            if (!send()){
                return name + ": it does not end";
            }
            const QString text = "**Run**\n```\none\ntwo\n```";
            if (discord.got["1"].count(text) != test.first || discord.got["2"].count(text) != test.second){
                return name + ": asked " + std::to_string(discord.got["1"].size()) + " and " + std::to_string(discord.got["2"].size()) + " times";
            }
            log.add("three");
            ahead = 2 * MINUTE;
            const QString next = test.counted ? "**Run** (2 earlier lines left out)\n```\nthree\n```" : "**Run**\n```\nthree\n```";
            if (!send() || discord.got["1"].back() != next || discord.got["2"].back() != next){
                return name + ": then " + discord.got["1"].back().toStdString();
            }
            if (said.size() != test.said){
                return name + ": said " + std::to_string(said.size()) + " times";
            }
            //  Switched off.
            on = false;
            log.add("four");
            ahead = 3 * MINUTE;
            const qsizetype before = discord.got["1"].size();
            if (!send() || discord.got["1"].size() != before){
                return name + ": sent while it is off";
            }
        }
        return true;
    }
};

}



void add_tests_DiscordLog(UnitTestDatabase& database){
    database.add<Test_Messages>();
    database.add<Test_Bundler>();
    database.add<Test_Sender>();
}



}
}
}
