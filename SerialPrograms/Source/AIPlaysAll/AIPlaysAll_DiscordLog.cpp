/*  AIPlaysAll Discord Log
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <chrono>
#include <iterator>
#include <QCoreApplication>
#include <QDateTime>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRegularExpression>
#include <QTimer>
#include "Common/Cpp/Json/JsonArray.h"
#include "Common/Cpp/Json/JsonObject.h"
#include "Common/Cpp/Logging/GlobalLogger.h"
#include "Common/Cpp/Logging/MultiOutputLogger.h"
#include "CommonFramework/GlobalSettingsPanel.h"
#include "CommonFramework/Logging/Logger.h"
#include "CommonFramework/Notifications/EventNotificationOption.h"
#include "Integrations/DiscordSettingsOption.h"
#include "Integrations/DiscordWebhook.h"
#include "AIPlaysAll_Discord.h"
#include "AIPlaysAll_DiscordCleanup.h"
#include "AIPlaysAll_Instances.h"
#include "AIPlaysAll_OtherWebhooks.h"
#include "AIPlaysAll_Scrub.h"
#include "AIPlaysAll_DiscordLog.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace DiscordLog{


namespace{

const char* const TAG = "Log";

const int LOOK_MS = 2000;
const int TIMEOUT_MS = 15000;
//  More than ever fit in the messages of a minute.
const size_t MOST_LINES = 1000;
const qsizetype MOST_IN_A_LINE = 300;
const qsizetype MOST_IN_A_TITLE = 120;
//  What a message has beside its lines: the title, how many were left out, and the marks of the block.
const qsizetype BESIDE_THE_LINES = 200;
//  Before the second try, when Discord does not say how long.
const int64_t WAIT_MS = 10 * 1000;
const int64_t MOST_WAIT_MS = 60 * 1000;
//  Discord's SUPPRESS_NOTIFICATIONS: the message comes without a sound.
const int WITHOUT_A_SOUND = 1 << 12;

QString cut(QString text, qsizetype most){
    if (text.size() <= most){
        return text;
    }
    text.truncate(most - 1);
    if (!text.isEmpty() && text.back().isHighSurrogate()){
        text.chop(1);
    }
    return text + QChar(0x2026);
}

//  What the log says about the messages to Discord itself. A line about a message in the next message would go on for ever.
bool is_about_messages(const std::string& line){
    return line.find("[DiscordWebhookSender]") != std::string::npos ||
        line.find("Scheduling Webhook Message...") != std::string::npos ||
        (line.find("Discord: ") != std::string::npos && (
            line.find(" old message") != std::string::npos || line.find("messages to delete later") != std::string::npos
        ));
}

//  Never destroyed: the log is written until the very end.
LogBundler& bundler(){
    static LogBundler* log = new LogBundler();
    return *log;
}

class Listener : public Logger{
public:
    using Logger::log;
    virtual void log(const std::string& msg, Color, LogLevel) override{
        bundler().add(msg);
    }
};

std::vector<Target> webhooks_with_the_tag(){
    std::vector<Target> list;
    Integration::DiscordSettingsOption& settings = GlobalSettings::instance().DISCORD;
    if (!settings.webhooks.enabled()){
        return list;
    }
    for (const auto& row : settings.webhooks.urls.copy_snapshot()){
        if (takes_log(row->enabled, row->url, row->tags_text)){
            list.push_back(Target{OtherWebhooks::address_of(row->url), (int64_t)row->delay * 1000});
        }
    }
    return list;
}
std::vector<Target> targets(){
    return Discord::discord_settings().MESSAGES.LIVE_LOG ? webhooks_with_the_tag() : std::vector<Target>();
}

}



void program_started(const std::string& title){
    if (is_test_run()){
        return;
    }
    bundler().started(title, QDateTime::currentMSecsSinceEpoch());
    bundler().collect(!targets().empty());
}
void program_ended(){
    if (is_test_run()){
        return;
    }
    const std::vector<LogMessage> messages = bundler().ended();
    if (messages.empty()){
        return;
    }
    const std::vector<Target> list = targets();
    for (const LogMessage& message : messages){
        for (const Target& target : list){
            Integration::DiscordWebhook::DiscordWebhookSender::instance().send(
                global_logger_tagged(), target.address, std::chrono::milliseconds(target.delay_ms),
                message_json(message.text), std::shared_ptr<PendingFileSend>()
            );
        }
    }
}

void start(std::function<void(const std::string& text, bool problem)> say){
    static bool started = false;
    if (started){
        return;
    }
    started = true;
    global_multi_logger().add_listener(*new Listener());
    Sender* sender = new Sender(QCoreApplication::instance(), bundler(), targets, std::move(say));
    QTimer* timer = new QTimer(sender);
    timer->setInterval(LOOK_MS);
    QObject::connect(timer, &QTimer::timeout, sender, [sender]{
        sender->look(QDateTime::currentMSecsSinceEpoch());
    });
    timer->start();
}
bool has_webhook(){
    return !webhooks_with_the_tag().empty();
}



QString line_to_send(const std::string& line){
    static const QRegularExpression TIME("^[A-Z]?\\d{4}-\\d\\d-\\d\\d (\\d\\d:\\d\\d:\\d\\d)(?:\\.\\d+)? - ");
    //  First what is private, then what is too long: half a key would not be known as one.
    QString text = scrub_private_text(QString::fromStdString(line).left(20 * MOST_IN_A_LINE));
    text.replace(TIME, "\\1 ");
    text.remove("<b>").remove("</b>").remove('\r');
    //  (It would end the block that the lines stand in.)
    text.replace('`', '\'');
    return cut(text.trimmed(), MOST_IN_A_LINE);
}

std::vector<LogMessage> make_messages(const QString& title, const std::deque<std::string>& lines, size_t left_out){
    //  From the newest line back, until the messages are full.
    std::vector<LogMessage> messages;
    size_t used = 0;
    for (auto line = lines.rbegin(); line != lines.rend(); ++line, used++){
        const QString text = line_to_send(*line);
        if (text.isEmpty()){
            continue;
        }
        if (messages.empty() || messages.back().text.size() + text.size() + 1 > MOST_CHARACTERS - BESIDE_THE_LINES){
            if (messages.size() == MESSAGES_A_TIME){
                break;
            }
            messages.emplace_back();
        }
        LogMessage& message = messages.back();
        message.text = message.lines == 0 ? text : text + "\n" + message.text;
        message.lines++;
    }
    left_out += lines.size() - used;
    std::reverse(messages.begin(), messages.end());
    for (LogMessage& message : messages){
        message.text = "```\n" + message.text + "\n```";
    }
    if (!messages.empty()){
        QString above = "**" + cut(title.simplified(), MOST_IN_A_TITLE) + "**";
        if (left_out > 0){
            above += left_out == 1 ? QString(" (1 earlier line left out)") : QString(" (%1 earlier lines left out)").arg(left_out);
        }
        messages.front().text = above + "\n" + messages.front().text;
    }
    return messages;
}

JsonObject message_json(const QString& text){
    JsonObject json;
    json["content"] = text.toStdString();
    json["flags"] = WITHOUT_A_SOUND;
    //  Nobody, whatever the text says.
    JsonObject mentions;
    mentions["parse"] = JsonArray();
    json["allowed_mentions"] = std::move(mentions);
    return json;
}

bool takes_log(bool enabled, const std::string& address, const std::string& tags){
    const QUrl url = OtherWebhooks::address_of(address);
    if (!enabled || url.host().isEmpty() || OtherWebhooks::kind_of(url) != OtherWebhooks::Kind::DISCORD){
        return false;
    }
    return Integration::MessageBuilder({TAG}).should_send(EventNotificationOption::parse_tags(tags));
}



void LogBundler::clear(){
    m_lines.clear();
    m_left_out = 0;
}
void LogBundler::started(const std::string& title, int64_t now){
    std::lock_guard<std::mutex> lg(m_lock);
    clear();
    m_running = true;
    m_title = QString::fromStdString(title);
    m_last = now;
}
void LogBundler::collect(bool on){
    m_collect.store(on, std::memory_order_relaxed);
    if (!on){
        std::lock_guard<std::mutex> lg(m_lock);
        clear();
    }
}
void LogBundler::add(const std::string& line){
    if (!m_collect.load(std::memory_order_relaxed) || is_about_messages(line)){
        return;
    }
    std::lock_guard<std::mutex> lg(m_lock);
    if (!m_running){
        return;
    }
    m_lines.push_back(line);
    if (m_lines.size() > MOST_LINES){
        m_lines.pop_front();
        m_left_out++;
    }
}
std::vector<LogMessage> LogBundler::take(int64_t now){
    std::deque<std::string> lines;
    size_t left_out = 0;
    QString title;
    {
        std::lock_guard<std::mutex> lg(m_lock);
        //  (The clock of the computer can be set back.)
        m_last = std::min(m_last, now);
        if (!m_running || m_lines.empty() || now - m_last < EVERY_MS){
            return {};
        }
        m_last = now;
        lines = std::move(m_lines);
        left_out = m_left_out;
        title = m_title;
        clear();
    }
    return make_messages(title, lines, left_out);
}
std::vector<LogMessage> LogBundler::ended(){
    std::deque<std::string> lines;
    size_t left_out = 0;
    QString title;
    {
        std::lock_guard<std::mutex> lg(m_lock);
        lines = std::move(m_lines);
        left_out = m_left_out;
        title = m_title;
        clear();
        m_running = false;
    }
    return make_messages(title, lines, left_out);
}
void LogBundler::not_sent(size_t lines){
    std::lock_guard<std::mutex> lg(m_lock);
    if (m_running){
        m_left_out += lines;
    }
}



Sender::Sender(
    QObject* parent, LogBundler& log, std::function<std::vector<Target>()> targets,
    std::function<void(const std::string& text, bool problem)> say
)
    : QObject(parent)
    , m_log(log)
    , m_targets(std::move(targets))
    , m_say(std::move(say))
    , m_network(new QNetworkAccessManager(this))
{}

void Sender::look(int64_t now){
    const std::vector<Target> list = m_targets();
    m_log.collect(!list.empty());
    if (list.empty()){
        m_waiting.clear();
        return;
    }
    //  Something that should be gone already: the lines wait, and the newest of them go then.
    const bool late = m_sending || std::any_of(m_waiting.begin(), m_waiting.end(), [&](const Waiting& one){ return one.due <= now; });
    if (!late){
        for (const LogMessage& message : m_log.take(now)){
            const std::shared_ptr<Bundle> bundle = std::make_shared<Bundle>();
            bundle->lines = message.lines;
            bundle->to_go = list.size();
            const std::string json = message_json(message.text).dump();
            for (const Target& target : list){
                m_waiting.push_back(Waiting{target.address, json, now + target.delay_ms, false, bundle});
            }
        }
    }
    send_next(now);
}

void Sender::send_next(int64_t now){
    if (m_sending || now < m_not_before){
        return;
    }
    const auto next = std::find_if(m_waiting.begin(), m_waiting.end(), [&](const Waiting& one){ return one.due <= now; });
    if (next == m_waiting.end()){
        return;
    }
    Waiting one = std::move(*next);
    m_waiting.erase(next);
    m_sending = true;
    QNetworkRequest request(DiscordCleanup::address_to_send(one.address));
    request.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    request.setTransferTimeout(TIMEOUT_MS);
    QNetworkReply* reply = m_network->post(request, QByteArray::fromStdString(one.json));
    connect(reply, &QNetworkReply::finished, this, [this, reply, one = std::move(one)]{
        reply->deleteLater();
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (status >= 200 && status < 300){
            DiscordCleanup::note_sent(one.address, reply->readAll());
        }
        bool known = false;
        const double seconds = reply->rawHeader("Retry-After").toDouble(&known);
        answered(one, status, known ? std::clamp<int64_t>((int64_t)(seconds * 1000), 0, MOST_WAIT_MS) : WAIT_MS);
    });
}

void Sender::answered(Waiting one, int status, int64_t wait_ms){
    m_sending = false;
    const int64_t now = QDateTime::currentMSecsSinceEpoch();
    const bool ok = status >= 200 && status < 300;
    const bool later = status == 0 || status == 429 || status >= 500;
    if (later && !one.second_try){
        one.second_try = true;
        m_not_before = now + wait_ms;
        m_waiting.push_front(std::move(one));
    }else{
        Bundle& bundle = *one.bundle;
        bundle.taken |= ok;
        bundle.to_go--;
        if (bundle.to_go == 0 && !bundle.taken){
            m_log.not_sent(bundle.lines);
        }
        //  The same problem is said once, until it goes well again.
        std::string problem;
        if (!ok){
            problem = status == 0 ? "no answer from Discord" : status == 429 ? "Discord asks to wait" :
                "Discord refused it (HTTP " + std::to_string(status) + ")";
        }
        if (problem != m_said){
            m_say(ok ? "Discord: the live log arrives again." : "Discord: a part of the live log was not sent: " + problem + ".", !ok);
        }
        m_said = problem;
    }
    send_next(now);
}



}
}
}
