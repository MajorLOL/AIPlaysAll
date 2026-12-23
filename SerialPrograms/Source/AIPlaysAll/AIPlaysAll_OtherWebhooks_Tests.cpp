/*  AIPlaysAll Other Webhooks Tests
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The messages to a phone (ntfy) and to other addresses: how they look, and
 *  what happens at a made-up server on this computer. Nothing leaves it.
 *
 */

#include <atomic>
#include <chrono>
#include <map>
#include <optional>
#include <random>
#include <string>
#include <vector>
#include <QEventLoop>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QUrl>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/Concurrency/ConditionVariable.h"
#include "Common/Cpp/Concurrency/Mutex.h"
#include "Common/Cpp/Json/JsonArray.h"
#include "Common/Cpp/Json/JsonObject.h"
#include "Common/Cpp/Json/JsonValue.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#ifdef _WIN32
#include "Common/Cpp/Sockets/ServerSocket_WinSocket.h"
#else
#include "Common/Cpp/Sockets/ServerSocket_POSIX.h"
#endif
#include "CommonFramework/Tools/GlobalThreadPools.h"
#include "AIPlaysAll_OtherWebhooks.h"
#include "AIPlaysAll_Scrub.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace OtherWebhooks{

namespace{

#ifdef _WIN32
using ServerSocket = ServerSocket_WinSocket;
#else
using ServerSocket = ServerSocket_POSIX;
#endif


//  A message as send_embed() makes it (Integrations/DiscordWebhook.cpp).
JsonValue made_for_discord(
    const std::string& title,
    const std::vector<std::pair<std::string, std::string>>& fields,
    bool ping = false
){
    JsonArray list;
    for (const auto& [name, value] : fields){
        JsonObject field;
        field["name"] = name;
        field["value"] = value;
        list.push_back(std::move(field));
    }
    JsonObject embed;
    embed["title"] = title;
    embed["color"] = 0x123456;
    embed["fields"] = std::move(list);
    JsonArray embeds;
    embeds.push_back(std::move(embed));
    JsonObject json;
    json["content"] = "<@123>";
    json["embeds"] = std::move(embeds);
    json["ping"] = ping;
    return JsonValue(std::move(json));
}
const std::vector<std::pair<std::string, std::string>> FIELDS{
    {"Message:", "Found a shiny!"},
    {"Species:", ":purple_square: Pok\u00e9mon"},
    {"Current Session:", "FRLG AutoStory\nUp Time: 2:13:45"},
    {"Powered By:", "AIPlaysAll build 1 ([GitHub](https://github.com))"},
};
const std::string TEXT = "Found a shiny!\nSpecies: \U0001f7ea Pok\u00e9mon\nCurrent Session:\nFRLG AutoStory\nUp Time: 2:13:45";


//  What ntfy makes of a header (RFC 2047).
std::string header(const Message& message, const char* name){
    const QByteArray value = message.request.rawHeader(name);
    const QByteArray start = "=?UTF-8?B?";
    return (value.startsWith(start) && value.endsWith("?=")
        ? QByteArray::fromBase64(value.mid(start.size(), value.size() - start.size() - 2))
        : value).toStdString();
}
//  One line of ASCII.
bool can_be_sent(const Message& message){
    for (const QByteArray& name : message.request.rawHeaderList()){
        for (char c : message.request.rawHeader(name)){
            if (c < 0x20 || c > 0x7e){
                return false;
            }
        }
    }
    return true;
}
std::string differs(const std::string& what, const std::string& is, const std::string& expected){
    return is == expected ? "" : what + " is <" + is + ">, not <" + expected + ">";
}

//  A screenshot of a capture card.
std::string make_picture(const QTemporaryDir& folder, int width, int height, const char* name){
    QImage picture(width, height, QImage::Format_RGB32);
    for (int y = 0; y < height; y++){
        for (int x = 0; x < width; x++){
            picture.setPixel(x, y, qRgb(x % 256, y % 256, (x + y) % 256));
        }
    }
    const QString path = folder.filePath(name);
    return picture.save(path) ? path.toStdString() : "";
}



class Test_Addresses : public UnitTest{
public:
    Test_Addresses()
        : UnitTest("AIPlaysAll::OtherWebhooks - addresses")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        struct Case{
            const char* address;
            Kind kind;
            const char* topic;
            //  Where the message goes.
            const char* url;
        };
        const std::vector<Case> cases{
            {"https://discord.com/api/webhooks/1/abc", Kind::DISCORD, "", ""},
            {"https://ptb.discord.com/api/webhooks/1/abc", Kind::DISCORD, "", ""},
            {"https://a.server.of.somebody/api/webhooks/1/abc", Kind::DISCORD, "", ""},
            {"https://discord.com/channels/1", Kind::DISCORD, "", ""},
            {"", Kind::DISCORD, "", ""},
            {"my server", Kind::DISCORD, "", ""},
            {"C:/a/file", Kind::DISCORD, "", ""},
            {"https://ntfy.sh/My_topic-1", Kind::NTFY, "My_topic-1", "https://ntfy.sh/My_topic-1"},
            {" https://ntfy.sh/pasted\n", Kind::NTFY, "pasted", "https://ntfy.sh/pasted"},
            {"https://NTFY.sh/topic/", Kind::NTFY, "topic", "https://ntfy.sh/topic"},
            {"https://ntfy.sh", Kind::NTFY, "", "https://ntfy.sh"},
            {"https://ntfy.sh/two/parts", Kind::NTFY, "", "https://ntfy.sh/two/parts"},
            {"http://ntfy.home.lan:8080/topic?auth=QmVh", Kind::NTFY, "topic", "http://ntfy.home.lan:8080/topic?auth=QmVh"},
            {"ntfy://home.lan/topic", Kind::NTFY, "topic", "https://home.lan/topic"},
            {"ntfy://10.0.0.2:81/topic?secure=false&display=PC&auth=QmVh", Kind::NTFY, "topic", "http://10.0.0.2:81/topic?auth=QmVh"},
            {"http://homeassistant.local:8123/api/webhook/abc", Kind::JSON, "", "http://homeassistant.local:8123/api/webhook/abc"},
            {"https://n8n.example/webhook/abc?x=1", Kind::JSON, "", "https://n8n.example/webhook/abc?x=1"},
        };
        for (const Case& test : cases){
            const QUrl url = address_of(test.address);
            if (kind_of(url) != test.kind){
                return std::string(test.address) + ": the wrong kind (" + std::to_string((int)kind_of(url)) + ")";
            }
            if (topic_of(url) != test.topic){
                return std::string(test.address) + ": the topic is <" + topic_of(url).toStdString() + ">";
            }
            if (test.kind == Kind::DISCORD){
                continue;
            }
            const std::string wrong = differs(
                "the address", make_messages(url, made_for_discord("Test", FIELDS), "").front().request.url().toString().toStdString(), test.url
            );
            if (!wrong.empty()){
                return std::string(test.address) + ": " + wrong;
            }
        }

        //  Who knows the name can read along: it stays out of a report.
        for (const char* secret : {"https://ntfy.sh/SECRET", "ntfy://home.lan/SECRET?auth=SECRET", "http://homeassistant.local:8123/api/webhook/SECRET"}){
            const QString line = scrub_private_text("Sent to \"" + QString(secret) + "\" at 12:00.");
            if (line.contains("SECRET") || !line.endsWith("\" at 12:00.")){
                return "in a report: " + line.toStdString();
            }
        }

        const QString topic = new_topic();
        if (topic_of(QUrl("https://ntfy.sh/" + topic)) != topic || topic == new_topic()){
            return "not a topic of its own: " + topic.toStdString();
        }
        return true;
    }
};



class Test_Text : public UnitTest{
public:
    Test_Text()
        : UnitTest("AIPlaysAll::OtherWebhooks - text")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        const QUrl url("https://ntfy.sh/topic");
        {
            const std::vector<Message> messages = make_messages(url, made_for_discord("Pok\u00e9mon", FIELDS, true), "");
            const Message& message = messages.front();
            std::string wrong = differs("the text", message.body.toStdString(), TEXT);
            wrong = !wrong.empty() ? wrong : differs("the title", header(message, "X-Title"), "Pok\u00e9mon");
            wrong = !wrong.empty() ? wrong : differs("the priority", header(message, "X-Priority"), "4");
            if (!wrong.empty() || messages.size() != 1 || !can_be_sent(message)){
                return "a message with a ping: " + wrong;
            }
        }
        {
            const Message message = make_messages(url, made_for_discord("Program Finished", {}), "").front();
            std::string wrong = differs("the text", message.body.toStdString(), "Program Finished");
            wrong = !wrong.empty() ? wrong : differs("the title", header(message, "X-Title"), "");
            wrong = !wrong.empty() ? wrong : differs("the priority", header(message, "X-Priority"), "");
            if (!wrong.empty()){
                return "only a title: " + wrong;
            }
        }
        //  Longer than ntfy takes: cut between two characters, wherever that is.
        for (int start = 0; start < 5; start++){
            std::string text(start, 'x');
            while (text.size() < 5000){
                text += "\u00e9\u2728\U0001f7ea";
            }
            const Message message = make_messages(url, made_for_discord(text, {{"Message:", text}}), "").front();
            for (const std::string& part : {message.body.toStdString(), header(message, "X-Title")}){
                const size_t most = part == message.body.toStdString() ? 4000 : 250;
                const std::string more = "\u2026";
                if (part.size() > most || part.size() + 8 < most || !part.ends_with(more)){
                    return "a long text of " + std::to_string(part.size()) + " bytes, for " + std::to_string(most);
                }
                if (!QString::fromStdString(part).toStdString().starts_with(part.substr(0, part.size() - more.size())) || QString::fromStdString(part).contains(QChar(0xfffd))){
                    return "half a character at the end of a long text";
                }
            }
        }
        //  Nothing of a message there: still something to send.
        if (make_messages(url, JsonValue(), "").size() != 1){
            return "no message";
        }
        return true;
    }
};



class Test_Json : public UnitTest{
public:
    Test_Json()
        : UnitTest("AIPlaysAll::OtherWebhooks - JSON")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        const std::vector<Message> messages = make_messages(
            QUrl("http://homeassistant.local:8123/api/webhook/abc"), made_for_discord("Title", FIELDS, true), ""
        );
        const Message& message = messages.front();
        const QJsonObject json = QJsonDocument::fromJson(message.body).object();
        std::string wrong = differs("the title", json["title"].toString().toStdString(), "Title");
        wrong = !wrong.empty() ? wrong : differs("the message", json["message"].toString().toStdString(), TEXT);
        wrong = !wrong.empty() ? wrong : differs("the text", json["text"].toString().toStdString(), "Title\n" + TEXT);
        wrong = !wrong.empty() ? wrong : differs(
            "a field", json["fields"].toArray()[0].toObject()["value"].toString().toStdString(), "Found a shiny!"
        );
        if (!wrong.empty() || json["fields"].toArray().size() != 3 || !json["ping"].toBool()){
            return "not as it should be: " + wrong + " " + message.body.toStdString();
        }
        return true;
    }
};



class Test_Picture : public UnitTest{
public:
    Test_Picture()
        : UnitTest("AIPlaysAll::OtherWebhooks - picture")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        const QTemporaryDir folder;
        const QUrl url("https://ntfy.sh/topic");
        struct Case{
            int width;
            int height;
            int sent_width;
            int sent_height;
        };
        for (const Case& test : {Case{1920, 1080, 1280, 720}, Case{240, 160, 240, 160}}){
            const std::string file = make_picture(folder, test.width, test.height, "20261223-1.png");
            const std::vector<Message> messages = make_messages(url, made_for_discord("Title", FIELDS), file);
            if (file.empty() || messages.size() != 2){
                return "no picture, or no message without it for a server that refuses it";
            }
            const Message& message = messages[0];
            const QImage sent = QImage::fromData(message.body, "JPG");
            if (sent.width() != test.sent_width || sent.height() != test.sent_height){
                return "the picture is " + std::to_string(sent.width()) + " x " + std::to_string(sent.height());
            }
            std::string wrong = differs("the text", header(message, "X-Message"), TEXT);
            wrong = !wrong.empty() ? wrong : differs("the title", header(message, "X-Title"), "Title");
            wrong = !wrong.empty() ? wrong : differs("the name", header(message, "X-Filename"), "20261223-1.jpg");
            wrong = !wrong.empty() ? wrong : differs("the text without the picture", messages[1].body.toStdString(), TEXT);
            wrong = !wrong.empty() ? wrong : differs("the name without the picture", header(messages[1], "X-Filename"), "");
            if (!wrong.empty() || !can_be_sent(message)){
                return wrong;
            }
        }
        //  The picture was gone before it could be sent.
        if (make_messages(url, made_for_discord("Title", FIELDS), folder.filePath("none.png").toStdString()).size() != 1){
            return "a picture that is not there";
        }
        return true;
    }
};



//  ---- a made-up server

//  Takes requests one by one, and answers each with the next status.
class FakeServer final : private AbstractServerSocket::Listener{
public:
    explicit FakeServer(std::vector<int> statuses)
        : m_statuses(std::move(statuses))
        , m_server(GlobalThreadPools::unlimited_realtime())
    {
        m_server.add_listener(*this);
    }
    ~FakeServer(){
        m_server.remove_listener(*this);
    }

    bool start(){
        std::mt19937 random{std::random_device{}()};
        for (int attempt = 0; attempt < 20; attempt++){
            m_port = (uint16_t)(40000 + random() % 20000);
            {
                std::lock_guard<Mutex> lg(m_lock);
                m_listen_error.reset();
            }
            m_server.start("127.0.0.1", m_port);
            std::unique_lock<Mutex> lg(m_lock);
            m_cv.wait_for(lg, std::chrono::seconds(20), [this]{ return m_listen_error.has_value(); });
            if (m_listen_error && m_listen_error->empty()){
                return true;
            }
        }
        return false;
    }
    //  As ntfy's own server: "ntfy://127.0.0.1:1234/topic?secure=false".
    QUrl url() const{
        return QUrl("ntfy://127.0.0.1:" + QString::number(m_port) + "/topic?secure=false");
    }
    std::vector<QByteArray> requests() const{
        std::lock_guard<Mutex> lg(m_lock);
        return m_requests;
    }

private:
    virtual void on_listen_finished(const std::string& error_message) override{
        std::lock_guard<Mutex> lg(m_lock);
        m_listen_error = error_message;
        m_cv.notify_all();
    }
    virtual void on_receive_data(AbstractServerSocket::ConnectionPtr connection, const void* data, size_t bytes) override{
        std::string answer;
        {
            std::lock_guard<Mutex> lg(m_lock);
            QByteArray& request = m_open[connection];
            request.append((const char*)data, (qsizetype)bytes);
            const qsizetype end = request.indexOf("\r\n\r\n");
            if (end < 0){
                return;
            }
            const QByteArray headers = request.left(end).toLower();
            const qsizetype at = headers.indexOf("content-length:");
            const qsizetype length = at < 0 ? 0 : headers.mid(at + 15, headers.indexOf('\r', at) < 0 ? -1 : headers.indexOf('\r', at) - at - 15).trimmed().toLongLong();
            if (request.size() < end + 4 + length){
                return;
            }
            const int status = m_requests.size() < m_statuses.size() ? m_statuses[m_requests.size()] : 500;
            m_requests.emplace_back(request);
            m_open.erase(connection);
            answer = "HTTP/1.1 " + std::to_string(status) + " Text\r\nContent-Length: 2\r\nConnection: close\r\n\r\n{}";
        }
        connection->send(answer.data(), answer.size());
        connection->close();
    }

private:
    const std::vector<int> m_statuses;
    mutable Mutex m_lock;
    ConditionVariable m_cv;
    uint16_t m_port = 0;
    std::optional<std::string> m_listen_error;
    std::map<AbstractServerSocket::ConnectionPtr, QByteArray> m_open;
    std::vector<QByteArray> m_requests;

    //  Last: gone first, with its threads, which use the rest.
    ServerSocket m_server;
};

class Test_Send : public UnitTest{
public:
    Test_Send()
        : UnitTest("AIPlaysAll::OtherWebhooks - sending")
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        const QTemporaryDir folder;
        const std::string file = make_picture(folder, 640, 360, "1.png");
        const JsonValue json = made_for_discord("Title", FIELDS);
        std::atomic<bool> stopping(false);
        QEventLoop loop;

        struct Case{
            const char* name;
            std::vector<int> statuses;
            std::string file;
            //  Per request: does it have the picture?
            std::vector<bool> pictures;
        };
        for (const Case& test : std::vector<Case>{
            {"taken", {200}, "", {false}},
            {"taken with its picture", {200}, file, {true}},
            {"the picture is too large", {413, 200}, file, {true, false}},
            {"the text is refused too", {429, 429}, file, {true, false}},
        }){
            FakeServer server(test.statuses);
            if (!server.start()){
                return "No port is free on this computer.";
            }
            send(logger, loop, stopping, server.url(), json, test.file);
            const std::vector<QByteArray> requests = server.requests();
            if (requests.size() != test.pictures.size()){
                return std::string(test.name) + ": " + std::to_string(requests.size()) + " requests";
            }
            for (size_t c = 0; c < requests.size(); c++){
                const QByteArray& request = requests[c];
                if (!request.startsWith("POST /topic HTTP/1.1\r\n")){
                    return std::string(test.name) + ": asked " + request.left(60).toStdString();
                }
                const bool picture = request.toLower().contains("\r\nx-filename: 1.jpg\r\n");
                if (picture != test.pictures[c] || (!picture && !request.endsWith(QByteArray::fromStdString("\r\n\r\n" + TEXT)))){
                    return std::string(test.name) + ": request " + std::to_string(c + 1) + " is not right";
                }
            }
        }

        //  Nobody there, and a program that stops: it comes back, and that is all.
        QUrl nobody;
        {
            FakeServer server({});
            if (!server.start()){
                return "No port is free on this computer.";
            }
            nobody = server.url();
            stopping = true;
            send(logger, loop, stopping, nobody, json, file);
            if (!server.requests().empty()){
                return "sent while the program stops";
            }
            stopping = false;
        }
        send(logger, loop, stopping, nobody, json, file);
        return true;
    }
};

}



void add_tests_OtherWebhooks(UnitTestDatabase& database){
    database.add<Test_Addresses>();
    database.add<Test_Text>();
    database.add<Test_Json>();
    database.add<Test_Picture>();
    database.add<Test_Send>();
}



}
}
}
