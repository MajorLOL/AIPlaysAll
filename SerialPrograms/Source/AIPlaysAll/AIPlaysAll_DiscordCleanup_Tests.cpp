/*  AIPlaysAll Discord Cleanup: tests
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <QEventLoop>
#include <QHostAddress>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QTimer>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "AIPlaysAll_DiscordCleanup.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace DiscordCleanup{

namespace{

const int64_t HOUR = 60 * 60 * 1000;
const int64_t DAY = 24 * HOUR;

Message posted(const char* webhook, const char* message, int64_t when){
    Message out;
    out.webhook = webhook;
    out.message = message;
    out.posted = when;
    return out;
}
std::string ids(const std::vector<Message>& list){
    std::string out;
    for (const Message& message : list){
        out += (out.empty() ? "" : ",") + message.message.toStdString();
    }
    return out;
}



class Test_List : public UnitTest{
public:
    Test_List()
        : UnitTest("AIPlaysAll::DiscordCleanup - addresses and list")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        const QUrl hook("https://discord.com/api/webhooks/12/to-ken_1?thread_id=5&wait=true");
        if (webhook_id(hook) != "12" || webhook_id(QUrl("https://discord.com/api/v10/webhooks/34/x/")) != "34"){
            return "the ID of a webhook";
        }
        if (!webhook_id(QUrl("https://ntfy.sh/topic")).isEmpty() || !webhook_id(QUrl("https://discord.com/api/webhooks/12")).isEmpty() || !webhook_id(QUrl()).isEmpty()){
            return "an address that is not a whole webhook of Discord";
        }
        if (delete_address(hook, "99").toString() != "https://discord.com/api/webhooks/12/to-ken_1/messages/99?thread_id=5"){
            return "the address to delete a message, in a thread";
        }
        if (delete_address(QUrl("https://discord.com/api/webhooks/12/x"), "99").toString() != "https://discord.com/api/webhooks/12/x/messages/99"){
            return "the address to delete a message";
        }

        Rules rules;
        const QUrl other("https://discord.com/api/webhooks/7/y");
        add_row(rules, hook, 24);
        add_row(rules, other, 0);
        add_row(rules, QUrl("https://ntfy.sh/topic"), 24);
        if (rules.size() != 2 || rules["12"].hours != 24 || rules["7"].hours != 0){
            return "the rules of the rows";
        }
        Rules twice = rules;
        add_row(twice, hook, 48);
        add_row(twice, other, 24);
        if (twice["12"].hours != 48 || twice["7"].hours != 0){
            return "two rows with one webhook: the one that keeps the messages longest";
        }

        const QTemporaryDir folder;
        const QString path = folder.filePath("messages.json");
        MessageList list(path);
        const int64_t now = 1800000000000;
        if (!list.claim(rules, now, 10).empty()){
            return "no file yet: nothing is due";
        }
        list.add(posted("12", "old", now - DAY));
        list.add(posted("12", "older", now - 2 * DAY));
        list.add(posted("12", "new", now - DAY + 1));
        list.add(posted("7", "kept", now - 30 * DAY));
        list.add(posted("55", "row gone", now - 30 * DAY));
        list.add(posted("55", "forgotten", now - 500 * DAY));
        MessageList second(path);
        const std::vector<Message> due = second.claim(rules, now, 10);
        if (ids(due) != "old,older"){
            return "due: " + ids(due);
        }
        if (!list.claim(rules, now, 10).empty()){
            return "another installation got the same messages";
        }
        if (ids(list.read()) != "old,older,new,kept,row gone"){
            return "the list: " + ids(list.read());
        }
        second.remove(due[0]);
        if (ids(list.claim(rules, now + HOUR, 10)) != "older,new"){
            return "what was not deleted has to come again";
        }
        return true;
    }
};



//  A made-up Discord, on the thread of the test.
class FakeDiscord : public QObject{
public:
    explicit FakeDiscord(std::vector<int> statuses){
        connect(&m_server, &QTcpServer::newConnection, this, [this, statuses]{
            while (QTcpSocket* socket = m_server.nextPendingConnection()){
                connect(socket, &QTcpSocket::readyRead, this, [this, socket, statuses]{
                    const QByteArray request = socket->readAll();
                    const size_t c = requests.size();
                    requests.push_back(request.left(request.indexOf("\r\n")).toStdString());
                    const int status = c < statuses.size() ? statuses[c] : 500;
                    socket->write("HTTP/1.1 " + QByteArray::number(status) + " Text\r\nContent-Length: 0\r\nConnection: close\r\n\r\n");
                    socket->disconnectFromHost();
                });
                connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
            }
        });
    }
    bool start(){
        return m_server.listen(QHostAddress::LocalHost);
    }
    QUrl webhook() const{
        return QUrl("http://127.0.0.1:" + QString::number(m_server.serverPort()) + "/api/webhooks/12/token");
    }

    std::vector<std::string> requests;

private:
    QTcpServer m_server;
};

class Test_Delete : public UnitTest{
public:
    Test_Delete()
        : UnitTest("AIPlaysAll::DiscordCleanup - deleting")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        const int64_t now = 1800000000000;
        //  First: without a loop on this thread, Qt does not tell the server that
        //  somebody asks.
        QEventLoop loop;
        struct Case{
            const char* name;
            std::vector<int> statuses;
            size_t requests;
            std::string left;
            size_t said;
        };
        for (const Case& test : std::vector<Case>{
            {"deleted", {204, 204, 204}, 3, "new", 1},
            {"one was gone already", {204, 404, 204}, 3, "new", 1},
            {"one is refused", {204, 403, 204}, 3, "b,new", 2},
            {"Discord asks to wait", {204, 429}, 2, "b,c,new", 2},
            {"Discord is down", {503}, 1, "a,b,c,new", 1},
        }){
            const std::string name = test.name;
            FakeDiscord discord(test.statuses);
            if (!discord.start()){
                return "No port is free on this computer.";
            }
            const QTemporaryDir folder;
            const QString path = folder.filePath("messages.json");
            MessageList list(path);
            list.add(posted("12", "a", now - 3 * DAY));
            list.add(posted("12", "b", now - 2 * DAY));
            list.add(posted("12", "c", now - 1 * DAY));
            list.add(posted("12", "new", now));

            std::vector<std::string> said;
            Cleaner cleaner(
                nullptr, path,
                [&]{
                    Rules rules;
                    add_row(rules, discord.webhook(), 24);
                    return rules;
                },
                [&](const std::string& text, bool){ said.push_back(text); }
            );
            QTimer poll;
            int polls = 0;
            QObject::connect(&poll, &QTimer::timeout, &loop, [&]{
                if (!cleaner.busy() || ++polls > 2000){
                    loop.quit();
                }
            });
            poll.start(10);
            cleaner.look(now);
            loop.exec();

            if (cleaner.busy()){
                return name + ": it does not end";
            }
            if (discord.requests.size() != test.requests){
                return name + ": " + std::to_string(discord.requests.size()) + " requests";
            }
            if (discord.requests[0] != "DELETE /api/webhooks/12/token/messages/a HTTP/1.1"){
                return name + ": asked " + discord.requests[0];
            }
            if (ids(list.read()) != test.left){
                return name + ": left on the list: " + ids(list.read());
            }
            if (said.size() != test.said){
                return name + ": said " + std::to_string(said.size()) + " lines";
            }
        }
        return true;
    }
};

}



void add_tests_DiscordCleanup(UnitTestDatabase& database){
    database.add<Test_List>();
    database.add<Test_Delete>();
}



}
}
}
