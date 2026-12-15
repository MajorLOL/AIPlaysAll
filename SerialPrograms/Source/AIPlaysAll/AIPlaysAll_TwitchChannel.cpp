/*  AIPlaysAll Twitch: the channel itself
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cctype>
#include <chrono>
#include <vector>
#include <QByteArray>
#include <QEventLoop>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QTimer>
#include <QUrl>
#include <QUrlQuery>
#include "Common/Cpp/Color.h"
#include "Common/Cpp/Logging/AbstractLogger.h"
#include "AIPlaysAll_StoryProgress.h"
#include "AIPlaysAll_Twitch.h"
#include "AIPlaysAll_TwitchStream.h"
#include "AIPlaysAll_TwitchChannel.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace Twitch{


//  (user:manage:whispers since 14 December 2026: the link of a viewer's
//  turn in co-op goes by whisper, AIPlaysAll_RemotePlayChat.h.)
const char* const TWITCH_LOGIN_SCOPES = "chat:read chat:edit channel:manage:broadcast clips:edit user:manage:whispers";


namespace{

//  A clip at most this often (Twitch takes a moment to make one, and a
//  stream full of clips helps nobody).
const int64_t CLIP_EVERY_MS = 60 * 1000;
//  A highlight waits for no minute, only for this (two at once are the
//  same moment).
const int64_t HIGHLIGHT_EVERY_MS = 10 * 1000;
//  The length of a clip that is no highlight (a shiny, a detour): Twitch's
//  own default.
const int CLIP_SECONDS = 30;
//  After the token or the account did not do: asked again this much later.
const int64_t RETRY_PREPARE_MS = 10 * 60 * 1000;

int64_t now_ms(){
    return std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now().time_since_epoch()
    ).count();
}

std::string lower_trimmed(const std::string& text){
    std::string out;
    for (char c : text){
        if (c != ' ' && c != '#' && c != '\t'){
            out += (char)std::tolower((unsigned char)c);
        }
    }
    return out;
}

std::string bare(const std::string& token){
    std::string out;
    for (char c : token){
        if (c != ' ' && c != '\t' && c != '\r' && c != '\n'){
            out += c;
        }
    }
    if (out.rfind("oauth:", 0) == 0){
        out = out.substr(6);
    }
    return out;
}

//  What Twitch answered. Waits at most 7 seconds, in an event loop of its
//  own (the thread has none).
struct Answer{
    int status = 0;             //  HTTP; 0: no answer
    QJsonObject json;
    std::string error;

    //  Twitch's own words, or the network's.
    std::string why() const{
        const QString message = json.value("message").toString();
        if (!message.isEmpty()){
            return "HTTP " + std::to_string(status) + ": " + message.toStdString();
        }
        return status == 0 ? error : "HTTP " + std::to_string(status);
    }
};
Answer ask(
    QNetworkAccessManager& network, const QByteArray& verb, const QUrl& url,
    const QByteArray& authorization, const std::string& client_id, const QJsonObject* body
){
    QNetworkRequest request(url);
    request.setRawHeader("Authorization", authorization);
    if (!client_id.empty()){
        request.setRawHeader("Client-Id", QByteArray::fromStdString(client_id));
    }
    request.setTransferTimeout(6000);
    QByteArray data;
    if (body != nullptr){
        request.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
        data = QJsonDocument(*body).toJson(QJsonDocument::Compact);
    }
    QNetworkReply* reply = network.sendCustomRequest(request, verb, data);
    QEventLoop loop;
    QTimer timer;
    timer.setSingleShot(true);
    QObject::connect(&timer, &QTimer::timeout, &loop, &QEventLoop::quit);
    QObject::connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
    if (!reply->isFinished()){
        timer.start(7000);
        loop.exec();
    }
    Answer out;
    if (!reply->isFinished()){
        reply->abort();
        reply->deleteLater();
        out.error = "Twitch did not answer";
        return out;
    }
    out.status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    out.error = reply->errorString().toStdString();
    out.json = QJsonDocument::fromJson(reply->readAll()).object();
    reply->deleteLater();
    return out;
}

std::string one_line(const std::string& text){
    std::string out;
    for (char c : text){
        const char d = c == '\r' || c == '\n' || c == '\t' ? ' ' : c;
        if (d == ' ' && (out.empty() || out.back() == ' ')){
            continue;
        }
        out += d;
    }
    while (!out.empty() && out.back() == ' '){
        out.pop_back();
    }
    return out;
}

//  The ChannelActions that runs now, for channel_marker()/channel_clip().
std::mutex& current_lock(){
    static std::mutex lock;
    return lock;
}
ChannelActions*& current(){
    static ChannelActions* actions = nullptr;
    return actions;
}

}


std::string clip_title(const std::string& what, const std::string& game){
    std::string name = one_line(game);
    //  "Pokemon FireRed: AutoStory" -> "Pokemon FireRed AutoStory".
    for (size_t at = name.find(": "); at != std::string::npos; at = name.find(": ")){
        name.erase(at, 1);
    }
    const std::string text = one_line(what);
    if (name.empty()){
        return cut_utf8(text, 100);
    }
    if (text.empty()){
        return cut_utf8(name, 100);
    }
    return cut_utf8(text + " | " + name, 100);
}

int clip_seconds(int seconds){
    return std::min(60, std::max(5, seconds));
}

std::string clip_chat_line(const std::string& title, const std::string& id){
    return "Clip: " + one_line(title) + " https://clips.twitch.tv/" + id;
}



ChannelActions::ChannelActions(Logger& logger, std::string game)
    : m_logger(logger)
    , m_game(std::move(game))
    , m_channel(lower_trimmed(global_twitch_settings().CHANNEL))
    , m_info(global_twitch_settings().CHANNEL_INFO)
    , m_title(stream_title_of(global_twitch_settings().STREAM_TITLE, m_game))
    , m_markers(global_twitch_settings().MARKERS)
    , m_clips(global_twitch_settings().CLIPS)
    , m_clip_chat(global_twitch_settings().CLIP_CHAT)
{
    if (!m_info && !m_markers && !m_clips){
        return;
    }
    if (m_channel.empty() || bare(twitch_token()).empty()){
        //  (Without a channel or a token there is nothing to do: said
        //  once, quietly, as most people do not stream.)
        twitch_debug().add(
            "Title, markers and clips: " + std::string(m_channel.empty() ? "no channel is set" : "no token is saved") +
            ", so the channel is left alone. Log in with Twitch in the tab Steps of the panel Twitch for them."
        );
        return;
    }
    if (m_info){
        Job job;
        job.info = true;
        m_jobs.push_back(std::move(job));
    }
    {
        std::lock_guard<std::mutex> lg(current_lock());
        current() = this;
    }
    m_thread = std::thread([this]{
        run();
    });
}

ChannelActions::~ChannelActions(){
    {
        std::lock_guard<std::mutex> lg(current_lock());
        if (current() == this){
            current() = nullptr;
        }
    }
    {
        std::lock_guard<std::mutex> lg(m_lock);
        m_stopping = true;
    }
    m_cv.notify_all();
    if (m_thread.joinable()){
        m_thread.join();
    }
}

void ChannelActions::add(Job job){
    if (!m_thread.joinable()){
        return;
    }
    {
        std::lock_guard<std::mutex> lg(m_lock);
        //  (A burst is not kept: Twitch needs no ten markers in a second.)
        if (m_jobs.size() >= 8){
            return;
        }
        m_jobs.push_back(std::move(job));
    }
    m_cv.notify_all();
}

void ChannelActions::marker(const std::string& what){
    if (!m_markers || what.empty()){
        return;
    }
    Job job;
    job.text = what;
    add(std::move(job));
}

void ChannelActions::clip(const std::string& what){
    if ((!m_markers && !m_clips) || what.empty()){
        return;
    }
    Job job;
    job.clip = m_clips;
    job.text = what;
    add(std::move(job));
}

void ChannelActions::highlight(const std::string& what, int seconds){
    if ((!m_markers && !m_clips) || what.empty()){
        return;
    }
    Job job;
    job.clip = m_clips;
    job.highlight = true;
    job.seconds = clip_seconds(seconds);
    job.text = what;
    add(std::move(job));
}

void channel_marker(const std::string& what){
    std::lock_guard<std::mutex> lg(current_lock());
    if (current() != nullptr){
        current()->marker(what);
    }
}
void channel_clip(const std::string& what){
    std::lock_guard<std::mutex> lg(current_lock());
    if (current() != nullptr){
        current()->clip(what);
    }
}
void channel_highlight(const std::string& what, int seconds){
    std::lock_guard<std::mutex> lg(current_lock());
    if (current() != nullptr){
        current()->highlight(what, seconds);
    }
}


void ChannelActions::run(){
    QNetworkAccessManager network;
    const QString helix = "https://api.twitch.tv/helix/";

    //  What the token is (asked of id.twitch.tv before the first job, and
    //  again after Twitch said no to it).
    bool ready = false;
    int64_t prepare_at = 0;
    std::string token;
    std::string client_id;
    std::string user_id;
    bool may_broadcast = false;
    bool may_clip = false;
    auto prepare = [&]() -> bool{
        std::string error;
        if (!refresh_twitch_token(false, error)){
            twitch_debug().add("Title, markers and clips: " + error, true);
        }
        token = bare(twitch_token());
        const Answer check = ask(
            network, "GET", QUrl("https://id.twitch.tv/oauth2/validate"),
            QByteArray("OAuth ") + QByteArray::fromStdString(token), "", nullptr
        );
        if (check.status != 200){
            twitch_debug().add("Title, markers and clips: the token could not be checked (" + check.why() + ").", true);
            return false;
        }
        const std::string login = check.json.value("login").toString().toLower().toStdString();
        client_id = check.json.value("client_id").toString().toStdString();
        user_id = check.json.value("user_id").toString().toStdString();
        may_broadcast = may_clip = false;
        for (const QJsonValue& scope : check.json.value("scopes").toArray()){
            may_broadcast = may_broadcast || scope.toString() == "channel:manage:broadcast";
            may_clip = may_clip || scope.toString() == "clips:edit";
        }
        if (login != m_channel){
            twitch_debug().add(
                "Title, markers and clips need the token of the channel's own account (" + m_channel +
                "), but the saved one is of " + login + ". The chat works as before; these are left out.", true
            );
            return false;
        }
        if ((m_info || m_markers) && !may_broadcast){
            twitch_debug().add(
                "The token may not change the channel (no channel:manage:broadcast): no title, category or "
                "markers. Press Log in with Twitch once more in the tab Steps to allow it.", true
            );
        }
        if (m_clips && !may_clip){
            twitch_debug().add(
                "The token may not make clips (no clips:edit). Press Log in with Twitch once more in the tab "
                "Steps to allow it.", true
            );
        }
        return true;
    };

    BadgeWatch badges;
    int64_t badges_checked = 0;
    int64_t clipped_at = -CLIP_EVERY_MS;
    int64_t highlighted_at = -HIGHLIGHT_EVERY_MS;
    bool offline_said = false;

    while (true){
        Job job;
        {
            std::unique_lock<std::mutex> lg(m_lock);
            m_cv.wait_for(lg, std::chrono::milliseconds(2000), [this]{
                return m_stopping || !m_jobs.empty();
            });
            if (m_stopping){
                break;
            }
            if (!m_jobs.empty()){
                job = std::move(m_jobs.front());
                m_jobs.pop_front();
            }
        }
        const int64_t now = now_ms();

        //  A badge of the story: a marker and a clip.
        if (job.text.empty() && !job.info){
            if ((m_markers || m_clips) && now >= badges_checked + 2000){
                badges_checked = now;
                const StoryProgress story = story_progress();
                if (story.game == m_game){
                    for (size_t i : badges.new_badges(story)){
                        if (i < story.badges.size()){
                            highlight(story.badges[i] + " Badge won!", 60);
                        }
                    }
                }
            }
            continue;
        }

        if (!ready){
            if (now < prepare_at){
                continue;
            }
            ready = prepare();
            if (!ready){
                prepare_at = now + RETRY_PREPARE_MS;
                continue;
            }
        }
        const QByteArray bearer = QByteArray("Bearer ") + QByteArray::fromStdString(token);

        if (job.info){
            if (!may_broadcast){
                continue;
            }
            QJsonObject body;
            const std::string category = twitch_category_of(m_game);
            if (!category.empty()){
                QUrl url(helix + "games");
                QUrlQuery query;
                query.addQueryItem("name", QString::fromStdString(category));
                url.setQuery(query);
                Answer games = ask(network, "GET", url, bearer, client_id, nullptr);
                QJsonArray found = games.json.value("data").toArray();
                if (games.status == 200 && found.isEmpty()){
                    //  Not the exact name: Twitch's search, its first.
                    QUrl search(helix + "search/categories");
                    QUrlQuery words;
                    words.addQueryItem("query", QString::fromStdString(category));
                    words.addQueryItem("first", "1");
                    search.setQuery(words);
                    games = ask(network, "GET", search, bearer, client_id, nullptr);
                    found = games.json.value("data").toArray();
                }
                if (!found.isEmpty()){
                    body.insert("game_id", found.first().toObject().value("id").toString());
                }else{
                    twitch_debug().add(
                        "Twitch has no category \"" + category + "\" (" + games.why() + "): the category is left as it is.", true
                    );
                }
            }
            if (!m_title.empty()){
                body.insert("title", QString::fromStdString(m_title));
            }
            if (body.isEmpty()){
                continue;
            }
            QUrl url(helix + "channels");
            QUrlQuery query;
            query.addQueryItem("broadcaster_id", QString::fromStdString(user_id));
            url.setQuery(query);
            const Answer answer = ask(network, "PATCH", url, bearer, client_id, &body);
            if (answer.status == 204 || answer.status == 200){
                std::string text = "The stream is set to";
                if (body.contains("game_id")){
                    text += " the category " + category;
                }
                if (body.contains("title")){
                    text += std::string(body.contains("game_id") ? " and" : "") + " the title \"" + m_title + "\"";
                }
                twitch_debug().add(text + ".");
                m_logger.log("Twitch: " + text + ".", COLOR_BLUE);
            }else{
                twitch_debug().add("The title and category could not be set (" + answer.why() + ").", true);
                if (answer.status == 401){
                    ready = false;
                }
            }
            continue;
        }

        //  A marker, and a clip when asked.
        const std::string description = marker_description(job.text);
        if (m_markers && may_broadcast){
            QJsonObject body;
            body.insert("user_id", QString::fromStdString(user_id));
            body.insert("description", QString::fromStdString(description));
            const Answer answer = ask(network, "POST", QUrl(helix + "streams/markers"), bearer, client_id, &body);
            if (answer.status == 200){
                offline_said = false;
                twitch_debug().add("Stream marker: " + description + ".");
            }else if (answer.status == 404){
                //  (Twitch's answer while the channel is not live, or has
                //  no videos kept.)
                if (!offline_said){
                    offline_said = true;
                    twitch_debug().add(
                        "No stream marker for \"" + description + "\": the channel is not live, or keeps no "
                        "videos (Twitch: Settings > Stream > Store past broadcasts)."
                    );
                }
            }else{
                twitch_debug().add("The stream marker \"" + description + "\" could not be made (" + answer.why() + ").", true);
                if (answer.status == 401){
                    ready = false;
                }
            }
        }
        const bool clip_now = job.highlight
            ? now >= highlighted_at + HIGHLIGHT_EVERY_MS
            : now >= clipped_at + CLIP_EVERY_MS;
        if (job.clip && may_clip && clip_now){
            //  A title and a length of its own (Twitch's "title" and
            //  "duration", 2025). A title AutoMod does not take (400): once
            //  more without one, as before.
            const std::string title = clip_title(job.text, m_game);
            const int seconds = job.highlight ? job.seconds : CLIP_SECONDS;
            auto make_clip = [&](bool titled){
                QUrl url(helix + "clips");
                QUrlQuery query;
                query.addQueryItem("broadcaster_id", QString::fromStdString(user_id));
                if (titled){
                    query.addQueryItem("title", QString::fromStdString(title));
                }
                query.addQueryItem("duration", QString::number(seconds));
                url.setQuery(query);
                return ask(network, "POST", url, bearer, client_id, nullptr);
            };
            Answer answer = make_clip(true);
            if (answer.status == 400){
                twitch_debug().add("Twitch did not take the title \"" + title + "\" (" + answer.why() + "): the clip without one.");
                answer = make_clip(false);
            }
            const QJsonArray data = answer.json.value("data").toArray();
            if ((answer.status == 202 || answer.status == 200) && !data.isEmpty()){
                clipped_at = now;
                highlighted_at = now;
                const std::string id = data.first().toObject().value("id").toString().toStdString();
                twitch_debug().add("Clip of " + description + " (" + std::to_string(seconds) + " s): https://clips.twitch.tv/" + id);
                m_logger.log("Twitch: clip of " + description + ": https://clips.twitch.tv/" + id, COLOR_BLUE);
                if (m_clip_chat){
                    say_in_program_chat(clip_chat_line(title, id));
                }
            }else if (answer.status == 404){
                if (!offline_said){
                    offline_said = true;
                    twitch_debug().add("No clip of \"" + description + "\": the channel is not live.");
                }
            }else{
                twitch_debug().add("No clip of \"" + description + "\" (" + answer.why() + ").", true);
                if (answer.status == 401){
                    ready = false;
                }
            }
        }
    }
}


WhisperResult send_whisper(const std::string& to_user_id, const std::string& text){
    WhisperResult out;
    if (to_user_id.empty() || text.empty()){
        out.error = "nobody to whisper to";
        return out;
    }
    std::string error;
    if (!refresh_twitch_token(false, error)){
        twitch_debug().add("Whisper: " + error, true);
    }
    const std::string token = bare(twitch_token());
    if (token.empty()){
        out.error = "no Twitch token is saved (Log in with Twitch in the panel Twitch)";
        out.token_problem = true;
        return out;
    }
    QNetworkAccessManager network;
    const Answer check = ask(
        network, "GET", QUrl("https://id.twitch.tv/oauth2/validate"),
        QByteArray("OAuth ") + QByteArray::fromStdString(token), "", nullptr
    );
    if (check.status != 200){
        out.error = "the token could not be checked (" + check.why() + ")";
        out.token_problem = check.status == 401;
        return out;
    }
    bool may_whisper = false;
    for (const QJsonValue& scope : check.json.value("scopes").toArray()){
        may_whisper = may_whisper || scope.toString() == "user:manage:whispers";
    }
    if (!may_whisper){
        out.error = "the token may not whisper (no user:manage:whispers): press Log in with Twitch once more in the panel Twitch";
        out.token_problem = true;
        return out;
    }
    const std::string client_id = check.json.value("client_id").toString().toStdString();
    const std::string from = check.json.value("user_id").toString().toStdString();
    QUrl url("https://api.twitch.tv/helix/whispers");
    url.setQuery(QString("from_user_id=%1&to_user_id=%2").arg(
        QString::fromStdString(from), QString::fromUtf8(QUrl::toPercentEncoding(QString::fromStdString(to_user_id)))
    ));
    const QJsonObject body{{"message", QString::fromStdString(text)}};
    const Answer answer = ask(
        network, "POST", url, QByteArray("Bearer ") + QByteArray::fromStdString(token), client_id, &body
    );
    if (answer.status == 204 || answer.status == 200){
        out.sent = true;
        return out;
    }
    out.error = answer.why();
    //  401: the token; 400 and 403: the phone of the account is not verified,
    //  or the viewer takes no whispers from strangers; 429: too many.
    out.token_problem = answer.status == 401;
    out.viewer_problem = answer.status == 403 || answer.status == 400 || answer.status == 404;
    return out;
}



}
}
}
