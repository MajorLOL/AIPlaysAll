/*  AIPlaysAll Other Webhooks
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <stdint.h>
#include <algorithm>
#include <memory>
#include <utility>
#include <QBuffer>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <QUrlQuery>
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Json/JsonArray.h"
#include "Common/Cpp/Json/JsonObject.h"
#include "Common/Cpp/Json/JsonValue.h"
#include "Common/Cpp/Logging/AbstractLogger.h"
#include "AIPlaysAll_OtherWebhooks.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace OtherWebhooks{

namespace{

//  What ntfy takes (ntfy.sh/docs/publish, Limitations): a longer message
//  arrives as a file, and a longer title is refused.
constexpr qsizetype MOST_TEXT = 4000;
constexpr qsizetype MOST_TITLE = 250;
//  Beside a picture the text is in a header, where a server in front of ntfy
//  can have a limit of its own (4 KB is the lowest of the usual ones).
constexpr qsizetype MOST_TEXT_IN_HEADER = 2500;
//  A file on ntfy.sh is 2 MB at most.
constexpr qint64 MOST_FILE = 2'000'000;
constexpr int PICTURE_WIDTH = 1280;
constexpr int PICTURE_QUALITY = 85;

constexpr int TIMEOUT_MS = 20'000;


//  At most so many bytes, and no half characters.
QByteArray fit(const QString& text, qsizetype most){
    QByteArray utf8 = text.toUtf8();
    if (utf8.size() <= most){
        return utf8;
    }
    const QByteArray more = QString(QChar(0x2026)).toUtf8();
    utf8.truncate(most - more.size());
    //  A byte 10xxxxxx belongs to the character that starts before it.
    while (!utf8.isEmpty() && ((uint8_t)utf8.back() & 0xc0) == 0x80){
        utf8.chop(1);
    }
    if (!utf8.isEmpty() && (uint8_t)utf8.back() >= 0xc0){
        utf8.chop(1);
    }
    return utf8 + more;
}

//  A header is one line of ASCII. ntfy reads anything else as RFC 2047.
QByteArray header_text(const QByteArray& utf8){
    const bool plain = std::all_of(utf8.begin(), utf8.end(), [](char c){ return c >= 0x20 && c < 0x7f; });
    return plain && !utf8.contains("=?") ? utf8 : "=?UTF-8?B?" + utf8.toBase64() + "?=";
}

//  Discord makes a picture of these names; no one else does.
QString without_names_of_emoji(QString text){
    text.replace(":question:", QString(QChar(0x2753)));
    text.replace(":purple_square:", QString::fromUcs4(U"\U0001f7ea", 1));
    return text;
}

struct Content{
    QString title;
    //  The fields in lines, but not who made the message.
    QString text;
    //  The fields as they are: "name" and "value".
    JsonArray fields;
    bool ping = false;
};
Content read_message(const JsonValue& json){
    Content content;
    const JsonObject* message = json.to_object();
    if (message == nullptr){
        return content;
    }
    message->read_boolean(content.ping, "ping");
    const JsonArray* embeds = message->get_array("embeds");
    const JsonObject* embed = embeds != nullptr && !embeds->empty() ? (*embeds)[0].to_object() : nullptr;
    if (embed == nullptr){
        return content;
    }
    content.title = without_names_of_emoji(QString::fromStdString(embed->get_string_default("title")));

    const JsonArray* fields = embed->get_array("fields");
    if (fields == nullptr){
        return content;
    }
    QStringList lines;
    for (const JsonValue& item : *fields){
        const JsonObject* field = item.to_object();
        if (field == nullptr){
            continue;
        }
        const QString name = QString::fromStdString(field->get_string_default("name")).trimmed();
        const QString value = without_names_of_emoji(QString::fromStdString(field->get_string_default("value")).trimmed());
        if (value.isEmpty() || name == "Powered By:"){
            continue;
        }
        JsonObject kept;
        kept["name"] = name.toStdString();
        kept["value"] = value.toStdString();
        content.fields.push_back(std::move(kept));
        if (name.isEmpty() || name == "Message:"){
            lines << value;
        }else{
            lines << name + (value.contains('\n') ? "\n" : " ") + value;
        }
    }
    content.text = lines.join('\n');
    return content;
}


struct File{
    QByteArray bytes;
    QByteArray type;
    QString name;
};
//  The picture as a phone gets it: a screenshot of a capture card as PNG can be
//  larger than ntfy.sh takes. Without bytes: there is nothing to send.
File read_file(const std::string& path){
    File file;
    if (path.empty()){
        return file;
    }
    const QString from = QString::fromStdString(path);
    const QImage picture(from);
    if (!picture.isNull()){
        QBuffer buffer(&file.bytes);
        const QImage small = picture.width() > PICTURE_WIDTH ? picture.scaledToWidth(PICTURE_WIDTH, Qt::SmoothTransformation) : picture;
        if (!buffer.open(QIODevice::WriteOnly) || !small.save(&buffer, "JPG", PICTURE_QUALITY)){
            file.bytes.clear();
        }
        file.type = "image/jpeg";
        file.name = QFileInfo(from).completeBaseName() + ".jpg";
        return file;
    }
    QFile other(from);
    if (other.size() <= MOST_FILE && other.open(QIODevice::ReadOnly)){
        file.bytes = other.readAll();
        file.type = "application/octet-stream";
        file.name = QFileInfo(from).fileName();
    }
    return file;
}


QNetworkRequest request_to(const QUrl& url, const QByteArray& type){
    QNetworkRequest request(url);
    request.setHeader(QNetworkRequest::ContentTypeHeader, type);
    request.setTransferTimeout(TIMEOUT_MS);
    return request;
}

//  "ntfy://" is https, unless it says that it is not. A topic has no slash at
//  its end.
QUrl ntfy_url(QUrl url){
    QString path = url.path(QUrl::FullyEncoded);
    while (path.endsWith('/')){
        path.chop(1);
    }
    url.setPath(path);
    if (url.scheme() != "ntfy"){
        return url;
    }
    QUrlQuery query(url);
    url.setScheme(query.queryItemValue("secure") == "false" ? "http" : "https");
    query.removeAllQueryItems("secure");
    query.removeAllQueryItems("display");
    url.setQuery(query.isEmpty() ? QString() : query.query(QUrl::FullyEncoded));
    return url;
}

Message ntfy_message(const QUrl& url, const Content& content, const File& file){
    //  Without fields the title is the message.
    const bool only_title = content.text.isEmpty();
    const QString& text = only_title ? content.title : content.text;

    Message message;
    if (file.bytes.isEmpty()){
        message.request = request_to(url, "text/plain; charset=utf-8");
        message.body = fit(text, MOST_TEXT);
    }else{
        message.request = request_to(url, file.type);
        message.request.setRawHeader("X-Filename", header_text(file.name.toUtf8()));
        message.request.setRawHeader("X-Message", header_text(fit(text, MOST_TEXT_IN_HEADER)));
        message.body = file.bytes;
    }
    if (!only_title && !content.title.isEmpty()){
        message.request.setRawHeader("X-Title", header_text(fit(content.title, MOST_TITLE)));
    }
    if (content.ping){
        //  High: a longer buzz, and the message over what is on the screen.
        message.request.setRawHeader("X-Priority", "4");
    }
    return message;
}

Message json_message(const QUrl& url, const Content& content){
    JsonObject json;
    json["title"] = content.title.toStdString();
    json["message"] = content.text.toStdString();
    //  Everything in one: what a chat such as Mattermost shows.
    json["text"] = (content.title + (content.text.isEmpty() ? "" : "\n") + content.text).toStdString();
    json["fields"] = content.fields.clone();
    json["ping"] = content.ping;

    Message message;
    message.request = request_to(url, "application/json");
    message.body = QByteArray::fromStdString(json.dump());
    return message;
}

}



Kind kind_of(const QUrl& url){
    const QString scheme = url.scheme();
    const QString host = url.host();
    if (host.isEmpty() || (scheme != "https" && scheme != "http" && scheme != "ntfy")){
        return Kind::DISCORD;
    }
    if (scheme == "ntfy" || host.startsWith("ntfy.")){
        return Kind::NTFY;
    }
    //  "/webhooks/" at another host: a server that passes it on to Discord.
    const bool discord = url.path().contains("/webhooks/") || host == "discord.com" || host.endsWith(".discord.com") || host == "discordapp.com";
    return discord ? Kind::DISCORD : Kind::JSON;
}

QUrl address_of(const std::string& text){
    return QUrl(QString::fromStdString(text).trimmed());
}

QString new_topic(){
    //  Without the letters and digits that look like another. It is typed on
    //  a phone once.
    const QString letters = "abcdefghjkmnpqrstuvwxyz23456789";
    QString topic = "aiplaysall-";
    for (int c = 0; c < 12; c++){
        topic += letters[QRandomGenerator::system()->bounded((int)letters.size())];
    }
    return topic;
}
QString topic_of(const QUrl& url){
    static const QRegularExpression TOPIC("^/([-_A-Za-z0-9]{1,64})/?$");
    return kind_of(url) == Kind::NTFY ? TOPIC.match(url.path()).captured(1) : QString();
}

std::vector<Message> make_messages(const QUrl& url, const JsonValue& json, const std::string& file){
    const Content content = read_message(json);
    std::vector<Message> messages;
    if (kind_of(url) == Kind::JSON){
        messages.emplace_back(json_message(url, content));
        return messages;
    }
    const QUrl address = ntfy_url(url);
    const File picture = read_file(file);
    if (!picture.bytes.isEmpty()){
        messages.emplace_back(ntfy_message(address, content, picture));
    }
    messages.emplace_back(ntfy_message(address, content, File()));
    return messages;
}

std::string refusal(Kind kind, const QNetworkReply& reply){
    const int status = reply.attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if (status >= 200 && status < 300){
        return "";
    }
    if (status == 0){
        //  (Without the address: who knows it can read along.)
        QString error = reply.errorString();
        return "no answer (" + error.replace(reply.url().toString(), "...").toStdString() + ")";
    }
    std::string why = "HTTP " + std::to_string(status);
    if (kind == Kind::NTFY){
        switch (status){
        case 401:
        case 403:
            why += ": this topic needs a login";
            break;
        case 404:
            why += ": there is no ntfy at this address, or no topic behind it";
            break;
        case 413:
            why += ": too large";
            break;
        case 429:
            why += ": too many messages (ntfy.sh takes 250 a day)";
            break;
        }
    }
    return why;
}

void send(
    Logger& logger, QEventLoop& loop, const std::atomic<bool>& stopping,
    const QUrl& url, const JsonValue& json, const std::string& file
){
    const Kind kind = kind_of(url);
    const std::string to = kind == Kind::NTFY ? "ntfy" : "the address of your own";
    QNetworkAccessManager manager;
    QObject::connect(&manager, &QNetworkAccessManager::finished, &loop, &QEventLoop::quit);
    for (const Message& message : make_messages(url, json, file)){
        if (stopping.load(std::memory_order_acquire)){
            return;
        }
        logger.log("Sending a message to " + to + "...", COLOR_BLUE);
        std::unique_ptr<QNetworkReply> reply(manager.post(message.request, message.body));
        loop.exec();
        if (!reply->isFinished()){
            return;
        }
        const std::string why = refusal(kind, *reply);
        if (why.empty()){
            return;
        }
        logger.log("The message was not taken by " + to + ": " + why, COLOR_RED);
    }
}



}
}
}
