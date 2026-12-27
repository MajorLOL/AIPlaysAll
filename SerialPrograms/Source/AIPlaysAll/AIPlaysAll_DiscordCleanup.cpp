/*  AIPlaysAll Discord Cleanup
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <QCoreApplication>
#include <QDateTime>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLockFile>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPointer>
#include <QRegularExpression>
#include <QSaveFile>
#include <QTimer>
#include <QUrlQuery>
#include "CommonFramework/GlobalSettingsPanel.h"
#include "CommonFramework/Logging/Logger.h"
#include "Integrations/DiscordSettingsOption.h"
#include "AIPlaysAll_InstancePaths.h"
#include "AIPlaysAll_OtherWebhooks.h"
#include "AIPlaysAll_DiscordCleanup.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace DiscordCleanup{


namespace{

const int LOOK_MS = 60 * 1000;
const size_t MESSAGES_PER_LOOK = 30;
const int64_t HOUR_MS = 60 * 60 * 1000;
//  A message that is being deleted belongs to one installation this long.
const int64_t CLAIM_MS = 10 * 60 * 1000;
//  After an answer that is not yes and not "it is gone".
const int64_t REFUSED_MS = HOUR_MS;
//  A message whose row is gone or keeps its messages now: off the list then.
//  (A row takes 8760 hours at most: 365 days.)
const int64_t FORGET_MS = 400 * 24 * HOUR_MS;

//  The window waits for the file of another installation this long at most;
//  the thread that sends has the time.
const int WINDOW_LOCK_MS = 200;
const int SENDER_LOCK_MS = 5000;

QString messages_file(){
    return QString::fromStdString(path_with_slash(shared_base_path())) + "UserSettings/AIPlaysAll-Discord-Messages.json";
}

Rules rules_of_the_table(){
    Rules rules;
    Integration::DiscordSettingsOption& settings = GlobalSettings::instance().DISCORD;
    if (!settings.webhooks.enabled()){
        return rules;
    }
    for (const auto& row : settings.webhooks.urls.copy_snapshot()){
        add_row(rules, OtherWebhooks::address_of(row->url), row->delete_after_hours);
    }
    return rules;
}
bool deletes(const QUrl& webhook){
    const QString id = webhook_id(webhook);
    if (id.isEmpty()){
        return false;
    }
    const Rules rules = rules_of_the_table();
    const auto iter = rules.find(id);
    return iter != rules.end() && iter->second.hours > 0;
}

bool same(const Message& a, const Message& b){
    return a.webhook == b.webhook && a.message == b.message;
}

}



QUrl address_to_send(const QUrl& webhook){
    if (!deletes(webhook)){
        return webhook;
    }
    QUrl url = webhook;
    QUrlQuery query(url);
    query.removeAllQueryItems("wait");
    query.addQueryItem("wait", "true");
    url.setQuery(query);
    return url;
}
void note_sent(const QUrl& webhook, const QByteArray& answer){
    if (!deletes(webhook)){
        return;
    }
    Message message;
    message.webhook = webhook_id(webhook);
    message.message = QJsonDocument::fromJson(answer).object().value("id").toString();
    message.posted = QDateTime::currentMSecsSinceEpoch();
    if (message.message.isEmpty() || !MessageList(messages_file()).add(message)){
        global_logger_tagged().log("Discord: a message could not be put on the list of messages to delete later. It stays in the channel.", COLOR_ORANGE);
    }
}
void start(std::function<void(const std::string& text, bool problem)> say){
    static QPointer<Cleaner> cleaner;
    if (!cleaner.isNull()){
        return;
    }
    cleaner = new Cleaner(QCoreApplication::instance(), messages_file(), rules_of_the_table, std::move(say));
    QTimer* timer = new QTimer(cleaner);
    timer->setInterval(LOOK_MS);
    QObject::connect(timer, &QTimer::timeout, cleaner, []{
        cleaner->look(QDateTime::currentMSecsSinceEpoch());
    });
    timer->start();
}



QString webhook_id(const QUrl& webhook){
    if (OtherWebhooks::kind_of(webhook) != OtherWebhooks::Kind::DISCORD){
        return QString();
    }
    static const QRegularExpression ID("/webhooks/([0-9]+)/[^/]+/?$");
    return ID.match(webhook.path()).captured(1);
}
QUrl delete_address(const QUrl& webhook, const QString& message){
    QUrl url = webhook;
    QString path = url.path();
    while (path.endsWith('/')){
        path.chop(1);
    }
    url.setPath(path + "/messages/" + message);
    //  ("thread_id" stays: a message in a thread is found with it only.)
    QUrlQuery query(url);
    query.removeAllQueryItems("wait");
    url.setQuery(query.isEmpty() ? QString() : query.toString());
    return url;
}
void add_row(Rules& rules, const QUrl& address, uint32_t hours){
    const QString id = webhook_id(address);
    if (id.isEmpty()){
        return;
    }
    const auto iter = rules.find(id);
    if (iter == rules.end()){
        rules[id] = Rule{address, hours};
        return;
    }
    uint32_t& kept = iter->second.hours;
    kept = kept == 0 || hours == 0 ? 0 : std::max(kept, hours);
}



MessageList::MessageList(QString path)
    : m_path(std::move(path))
{}

std::vector<Message> MessageList::read() const{
    std::vector<Message> list;
    QFile file(m_path);
    if (!file.open(QIODevice::ReadOnly)){
        return list;
    }
    for (const QJsonValue& value : QJsonDocument::fromJson(file.readAll()).array()){
        const QJsonObject item = value.toObject();
        Message message;
        message.webhook = item.value("webhook").toString();
        message.message = item.value("message").toString();
        message.posted = (int64_t)item.value("posted").toDouble();
        message.not_before = (int64_t)item.value("not_before").toDouble();
        if (!message.webhook.isEmpty() && !message.message.isEmpty()){
            list.push_back(std::move(message));
        }
    }
    return list;
}
bool MessageList::write(const std::vector<Message>& list) const{
    QJsonArray array;
    for (const Message& message : list){
        QJsonObject item;
        item["webhook"] = message.webhook;
        item["message"] = message.message;
        item["posted"] = (double)message.posted;
        if (message.not_before > 0){
            item["not_before"] = (double)message.not_before;
        }
        array.append(item);
    }
    QSaveFile file(m_path);
    return file.open(QIODevice::WriteOnly) &&
        file.write(QJsonDocument(array).toJson(QJsonDocument::Compact)) >= 0 &&
        file.commit();
}
//  "edit" says whether it changed the list.
bool MessageList::change(int wait_ms, const std::function<bool(std::vector<Message>& list)>& edit){
    QLockFile lock(m_path + ".lock");
    if (!lock.tryLock(wait_ms)){
        return false;
    }
    std::vector<Message> list = read();
    return !edit(list) || write(list);
}

bool MessageList::add(const Message& message){
    return change(SENDER_LOCK_MS, [&](std::vector<Message>& list){
        list.push_back(message);
        return true;
    });
}
std::vector<Message> MessageList::claim(const Rules& rules, int64_t now, size_t limit){
    std::vector<Message> due;
    //  Nothing to do: no lock, and no write.
    if (!QFile::exists(m_path)){
        return due;
    }
    const bool ok = change(WINDOW_LOCK_MS, [&](std::vector<Message>& list){
        const size_t before = list.size();
        list.erase(
            std::remove_if(list.begin(), list.end(), [&](const Message& message){ return message.posted + FORGET_MS < now; }),
            list.end()
        );
        for (Message& message : list){
            if (due.size() >= limit){
                break;
            }
            const auto rule = rules.find(message.webhook);
            if (rule == rules.end() || rule->second.hours == 0 || message.not_before > now ||
                message.posted + (int64_t)rule->second.hours * HOUR_MS > now
            ){
                continue;
            }
            message.not_before = now + CLAIM_MS;
            due.push_back(message);
        }
        return !due.empty() || list.size() != before;
    });
    return ok ? due : std::vector<Message>();
}
bool MessageList::remove(const Message& message){
    return change(WINDOW_LOCK_MS, [&](std::vector<Message>& list){
        const size_t before = list.size();
        list.erase(
            std::remove_if(list.begin(), list.end(), [&](const Message& item){ return same(item, message); }),
            list.end()
        );
        return list.size() != before;
    });
}
bool MessageList::postpone(const std::vector<Message>& messages, int64_t not_before){
    return change(WINDOW_LOCK_MS, [&](std::vector<Message>& list){
        for (Message& item : list){
            for (const Message& message : messages){
                if (same(item, message)){
                    item.not_before = not_before;
                }
            }
        }
        return true;
    });
}



Cleaner::Cleaner(
    QObject* parent, QString path, std::function<Rules()> rules,
    std::function<void(const std::string& text, bool problem)> say
)
    : QObject(parent)
    , m_list(std::move(path))
    , m_rules(std::move(rules))
    , m_say(std::move(say))
    , m_network(new QNetworkAccessManager(this))
{}

void Cleaner::look(int64_t now){
    if (m_busy){
        return;
    }
    m_now = m_rules();
    m_todo = m_list.claim(m_now, now, MESSAGES_PER_LOOK);
    if (m_todo.empty()){
        return;
    }
    //  The oldest first: next() takes the last one.
    std::reverse(m_todo.begin(), m_todo.end());
    m_busy = true;
    m_deleted = 0;
    m_problem.clear();
    next();
}

void Cleaner::next(){
    if (m_todo.empty()){
        finish();
        return;
    }
    const Message message = m_todo.back();
    QNetworkRequest request(delete_address(m_now[message.webhook].address, message.message));
    request.setTransferTimeout(15000);
    QNetworkReply* reply = m_network->deleteResource(request);
    connect(reply, &QNetworkReply::finished, this, [this, reply, message]{
        reply->deleteLater();
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (status == 0 || status == 429 || status >= 500){
            //  No connection, or Discord asks to wait: the rest comes again
            //  when the claim is over.
            m_problem = status == 429 ? "Discord asks to wait" : "no answer from Discord";
            m_todo.clear();
        }else{
            m_todo.pop_back();
            if (status >= 200 && status < 300){
                m_deleted++;
                m_list.remove(message);
            }else if (status == 404){
                //  Somebody deleted it already, or the webhook is gone.
                m_list.remove(message);
            }else{
                m_problem = "Discord refused it (HTTP " + std::to_string(status) + ")";
                m_list.postpone({message}, QDateTime::currentMSecsSinceEpoch() + REFUSED_MS);
            }
        }
        next();
    });
}

void Cleaner::finish(){
    m_busy = false;
    if (m_deleted > 0){
        m_say("Discord: " + std::to_string(m_deleted) + (m_deleted == 1 ? " old message" : " old messages") + " deleted.", false);
    }
    //  The same problem is said once, until it goes well again.
    if (!m_problem.empty() && m_problem != m_said){
        m_say("Discord: old messages could not be deleted: " + m_problem + ". It is tried again later.", true);
    }
    m_said = m_problem;
}



}
}
}
