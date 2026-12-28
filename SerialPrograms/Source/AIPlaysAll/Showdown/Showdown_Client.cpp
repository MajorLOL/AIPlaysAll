/*  AIPlaysAll Pokemon Showdown: the client
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The messages are described in Pokemon Showdown's PROTOCOL.md and sim/SIM-PROTOCOL.md
 *  (https://github.com/smogon/pokemon-showdown).
 *
 */

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <deque>
#include <exception>
#include <map>
#include <optional>
#include <set>
#include <utility>
#include <QByteArray>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QString>
#include <QTimer>
#include <QUrl>
#include "Common/Cpp/CancellableScope.h"
#include "CommonFramework/Exceptions/OperationFailedException.h"
#include "Showdown_Client.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace Showdown{


namespace{

const std::string BATTLE = "battle-";
//  What the server does not take is chosen again this often, and then the server chooses.
constexpr int MOST_REFUSALS = 4;
constexpr int MOST_CONNECTIONS = 8;

[[noreturn]] void fail(const std::string& message){
    throw OperationFailedException(ErrorReportMode::NO_ERROR_REPORT, message);
}

std::vector<std::string> split(const std::string& text, char at){
    std::vector<std::string> out;
    size_t start = 0;
    while (true){
        const size_t end = text.find(at, start);
        out.emplace_back(text.substr(start, end == std::string::npos ? end : end - start));
        if (end == std::string::npos){
            return out;
        }
        start = end + 1;
    }
}
//  "|pm| Ann|~Bob|/challenge a|b" with 4 -> "/challenge a|b"
std::string rest_of(const std::string& line, size_t field){
    size_t at = 0;
    for (size_t c = 0; c < field; c++){
        at = line.find('|', at);
        if (at == std::string::npos){
            return "";
        }
        at++;
    }
    return line.substr(at);
}
std::string trimmed(const std::string& text){
    return QString::fromStdString(text).trimmed().toStdString();
}
std::string one_line(const std::string& text, int most = 400){
    return QString::fromStdString(text).simplified().left(most).toStdString();
}
//  " Ann@!" -> "Ann": the first mark is the rank.
std::string name_of(const std::string& identity){
    const size_t end = identity.find('@');
    return identity.empty() ? identity : trimmed(identity.substr(1, end == std::string::npos ? end : end - 1));
}
//  A battle's format: "battle-gen9randombattle-123" -> "gen9randombattle"
std::string format_of(const std::string& room){
    const std::vector<std::string> parts = split(room, '-');
    return parts.size() > 1 ? parts[1] : std::string();
}
std::string percent(double part){
    return std::to_string(std::lround(std::clamp(part, 0., 1.) * 100)) + "%";
}
std::string without_tags(const std::string& html){
    std::string out;
    bool tag = false;
    for (const char c : html){
        if (c == '<'){
            tag = true;
            out += ' ';
        }else if (c == '>'){
            tag = false;
        }else if (!tag){
            out += c;
        }
    }
    return one_line(QString::fromStdString(out).replace("&rarr;", "to").replace("&amp;", "&").toStdString());
}

//  Ends the thinking of a player when the program is stopped.
class StopThinking final : public Cancellable::CancelListener{
public:
    explicit StopThinking(CancellableScope& scope)
        : m_scope(scope)
        , m_stop(false)
    {
        scope.add_cancel_listener(*this);
        if (scope.cancelled()){
            m_stop.store(true);
        }
    }
    ~StopThinking(){
        m_scope.remove_cancel_listener(*this);
    }
    StopThinking(const StopThinking&) = delete;
    void operator=(const StopThinking&) = delete;

    virtual void on_cancellable_cancel(Cancellable&, std::exception_ptr) override{
        m_stop.store(true);
    }
    const std::atomic<bool>* flag() const{ return &m_stop; }

private:
    CancellableScope& m_scope;
    std::atomic<bool> m_stop;
};

}   //  namespace


std::string to_id(const std::string& text){
    std::string out;
    for (const char c : text){
        if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')){
            out += c;
        }else if (c >= 'A' && c <= 'Z'){
            out += static_cast<char>(c - 'A' + 'a');
        }
    }
    return out;
}

bool is_official(const std::string& host){
    const QString name = QString::fromStdString(host).trimmed().toLower();
    for (const char* site : {"psim.us", "pokemonshowdown.com", "smogon.com"}){
        if (name == site || name.endsWith(QString(".") + site)){
            return true;
        }
    }
    return false;
}
ServerAddress official_address(){
    ServerAddress out;
    out.socket = {"sim3.psim.us", 443, true, "/showdown/websocket"};
    out.page = OFFICIAL_SITE;
    return out;
}
ServerAddress parse_address(const std::string& text){
    ServerAddress out;
    const std::string wrong = "\"" + one_line(text, 80) + "\" is not the address of a server. An example: localhost:8000";
    QString address = QString::fromStdString(text).trimmed();
    if (address.isEmpty()){
        out.error = "Fill in the address of the server, for example localhost:8000.";
        return out;
    }
    if (!address.contains("://")){
        address = "http://" + address;
    }
    const QUrl url(address, QUrl::StrictMode);
    const QString scheme = url.scheme().toLower();
    const bool tls = scheme == "https" || scheme == "wss";
    if (!url.isValid() || url.host().isEmpty() || !(tls || scheme == "http" || scheme == "ws")){
        out.error = wrong;
        return out;
    }
    //  (A server of your own is on port 8000, unless its address says so.)
    out.socket.tls = tls;
    out.socket.host = url.host().toStdString();
    out.socket.port = static_cast<uint16_t>(url.port(tls ? 443 : 8000));
    const QString path = url.path();
    out.socket.path = path.endsWith("/websocket") ? path.toStdString() : "/showdown/websocket";
    const bool usual = out.socket.port == (tls ? 443 : 80);
    out.page = (tls ? "https://" : "http://") + out.socket.host + (usual ? std::string() : ":" + std::to_string(out.socket.port));
    return out;
}


std::string why_not_settings(const ClientSettings& settings){
    if (!settings.server.error.empty()){
        return settings.server.error;
    }
    if (to_id(settings.name).empty()){
        return "Fill in the name that the AI plays under.";
    }
    if (to_id(settings.name).size() > 18 || settings.name.find_first_of(",|\r\n") != std::string::npos){
        return "The name has at most 18 letters and digits, and no comma.";
    }
    if (is_official(settings.server.socket.host)){
        if (!settings.registered_bot){
            return std::string(
                "On the official site a bot may only play with an account that is registered as a bot; without that it is "
                "banned. How to register: type /ht in the chat there, and choose \"Something else\" and \"I want to register my bot\". "
                "The rules: ") + BOT_POLICY;
        }
        if (settings.password.empty()){
            return "Fill in the password of the bot's account.";
        }
    }
    if (settings.job == Job::CHALLENGE){
        if (to_id(settings.foe).empty()){
            return "Fill in the name of who is challenged.";
        }
        if (to_id(settings.foe) == to_id(settings.name)){
            return "The AI cannot challenge itself: fill in another name.";
        }
    }
    if (settings.format.empty()){
        return settings.job == Job::WAIT ? "" : "Choose a format.";
    }
    const std::string why = BattlePlayer::why_not(settings.format);
    if (!why.empty()){
        return why;
    }
    if (settings.team.empty() && BattlePlayer::needs_team(settings.format)){
        return "The format \"" + settings.format + "\" needs a team: paste one.";
    }
    return "";
}

std::string why_decline(
    const ClientSettings& settings,
    const std::string& from, const std::string& format, bool random_team
){
    if (!settings.allowed.empty() && std::none_of(settings.allowed.begin(), settings.allowed.end(), [&](const std::string& name){
        return to_id(name) == to_id(from);
    })){
        return "this name is not on the list of who may challenge it";
    }
    if (format.find("@@@") != std::string::npos){
        return "it has rules of its own (" + one_line(format, 80) + ")";
    }
    if (!settings.format.empty() && to_id(format) != settings.format){
        return "it is for the format \"" + one_line(format, 60) + "\"";
    }
    std::string why = BattlePlayer::why_not(to_id(format));
    if (!why.empty()){
        if (why.back() == '.'){
            why.pop_back();
        }
        return why;
    }
    if (!random_team && settings.team.empty()){
        return "the format \"" + one_line(format, 60) + "\" needs a team, and there is none";
    }
    return "";
}


size_t ClientHost::pick(const BattlePlayer&, const Decision&){
    return 0;
}
void ClientHost::battle_started(const std::string&, const std::string&){}
void ClientHost::battle_ended(const BattleResult&){}
void ClientHost::battle_lost_sight_of(){}



struct Client::Data{
    CancellableScope& scope;
    ClientHost& host;
    const ClientSettings settings;
    WebSocket socket;

    Data(CancellableScope& p_scope, ClientHost& p_host, ClientSettings p_settings)
        : scope(p_scope)
        , host(p_host)
        , settings(std::move(p_settings))
        , socket(p_scope)
    {}

    //  ---- The connection
    std::deque<std::string> outbox;
    QElapsedTimer last_sent;
    std::string challstr;
    bool named = false;
    //  Has been on the server under its name.
    bool was_there = false;
    int attempts = 0;
    //  What the server said in "|formats|": its marks (1: with a random team, 2: on the ladder, 4: in a challenge).
    std::map<std::string, int> formats;

    //  ---- Getting into a battle
    //  Who challenges it, and for what.
    std::map<std::string, std::string> challenges;
    std::set<std::string> declined;
    //  A battle was asked for, at this moment.
    std::optional<QElapsedTimer> asked;
    //  The one who was challenged gave an answer.
    bool answered = false;
    //  When it may ask (again).
    std::optional<QElapsedTimer> pause;
    int pause_ms = 0;
    std::string last_popup;
    //  Battles of this name that the server knows of and that have not opened here.
    std::map<std::string, QElapsedTimer> games;

    //  ---- The battle
    std::string room;
    std::unique_ptr<BattlePlayer> player;
    bool opened = false;
    bool announced = false;
    std::string foe;
    bool choose = false;
    int refusals = 0;
    std::string last_choice;
    //  The choice was not taken, and the server sends a new request.
    std::optional<QElapsedTimer> new_request;
    std::optional<QElapsedTimer> ended;
    std::optional<QElapsedTimer> joining;
    QElapsedTimer last_line;
    bool timer_on = false;
    size_t battles = 0;


    void log(const std::string& text, Color color = Color()){
        host.log(text, color);
    }

    //  Messages go out one at a time, with some time in between.
    void send(const std::string& where, const std::string& what){
        outbox.emplace_back(where + "|" + what);
    }
    void send_waiting(){
        while (!outbox.empty() && (!last_sent.isValid() || last_sent.elapsed() >= settings.message_gap_ms)){
            socket.send(outbox.front());
            outbox.pop_front();
            last_sent.start();
        }
    }
    void receive(int wait_ms){
        send_waiting();
        if (!outbox.empty()){
            wait_ms = std::min(wait_ms, 50);
        }
        std::optional<std::string> message = socket.receive(wait_ms);
        //  Everything that is here already, before anything is decided.
        while (message){
            read(*message);
            send_waiting();
            message = socket.receive(0);
        }
        send_waiting();
    }
    void read(const std::string& message){
        std::string where;
        for (const std::string& raw : split(message, '\n')){
            std::string line = raw;
            if (!line.empty() && line.back() == '\r'){
                line.pop_back();
            }
            if (!line.empty() && line.front() == '>' && where.empty()){
                where = line.substr(1);
                continue;
            }
            if (where.starts_with(BATTLE)){
                read_battle(where, line);
            }else if (!line.empty() && line.front() == '|'){
                read_global(line);
            }
        }
    }


    //  ---- What is not of a battle

    void read_global(const std::string& line){
        const std::vector<std::string> parts = split(line, '|');
        const std::string& kind = parts[1];
        const auto part = [&](size_t index){ return index < parts.size() ? parts[index] : std::string(); };
        if (kind == "challstr"){
            challstr = rest_of(line, 2);
        }else if (kind == "formats"){
            for (size_t c = 2; c < parts.size(); c++){
                const size_t comma = parts[c].rfind(',');
                if (comma != std::string::npos && comma > 0){
                    formats[to_id(parts[c].substr(0, comma))] =
                        QString::fromStdString(parts[c].substr(comma + 1)).toInt(nullptr, 16);
                }
            }
        }else if (kind == "updateuser"){
            named = part(3) == "1" && to_id(name_of(part(2))) == to_id(settings.name);
        }else if (kind == "nametaken"){
            read_name_refused(part(3));
        }else if (kind == "pm"){
            read_pm(name_of(part(2)), rest_of(line, 4));
        }else if (kind == "popup"){
            read_popup(rest_of(line, 2));
        }else if (kind == "updatesearch"){
            const QJsonObject search = QJsonDocument::fromJson(QByteArray::fromStdString(rest_of(line, 2))).object();
            std::map<std::string, QElapsedTimer> now;
            const QJsonObject list = search.value("games").toObject();
            for (auto it = list.begin(); it != list.end(); ++it){
                const std::string id = it.key().toStdString();
                if (id.starts_with(BATTLE)){
                    const auto known = games.find(id);
                    if (known != games.end()){
                        now.emplace(id, known->second);
                    }else{
                        now[id].start();
                    }
                }
            }
            games = std::move(now);
        }
    }
    void read_name_refused(const std::string& why){
        if (was_there && why.find("already using") != std::string::npos){
            //  The server has not noticed yet that the last connection is gone.
            throw ConnectionLost("The server still has the last connection.");
        }
        std::string text = "The server does not take the name \"" + settings.name + "\": " + one_line(why);
        if (!is_official(settings.server.socket.host) && why.find("authentication token") != std::string::npos){
            text += " Start your server with --no-security, so that no account is needed.";
        }
        fail(text);
    }
    void read_popup(const std::string& raw){
        const std::string text = one_line(QString::fromStdString(raw).replace("|", " ").toStdString(), 1000);
        if (text.find("Your team was rejected") != std::string::npos){
            fail(text);
        }
        if (text != last_popup){
            log("The server: " + text, COLOR_ORANGE);
            last_popup = text;
        }
        if (asked && !player){
            //  What was asked for is off.
            asked.reset();
            wait_a_bit(settings.job == Job::WAIT ? 2000 : 60000);
        }
    }
    void read_pm(const std::string& from, const std::string& text){
        if (!text.starts_with("/challenge")){
            return;
        }
        const std::vector<std::string> parts = split(text, '|');
        const std::string format = trimmed(parts.front().substr(std::string("/challenge").size()));
        if (settings.job == Job::CHALLENGE){
            //  Its own challenge: open, or (without a format) gone, because of a yes or a no.
            const std::string who = to_id(from);
            if (format.empty() && asked && !answered && (who == to_id(settings.name) || who == to_id(settings.foe))){
                answered = true;
                asked->start();
            }
            return;
        }
        if (settings.job != Job::WAIT || to_id(from) == to_id(settings.name)){
            return;
        }
        if (format.empty()){
            challenges.erase(from);
        }else{
            challenges[from] = format;
        }
    }
    void wait_a_bit(int ms){
        pause.emplace();
        pause->start();
        pause_ms = ms;
    }


    //  ---- Connecting

    void login(){
        QElapsedTimer timer;
        timer.start();
        named = false;
        challstr.clear();
        outbox.clear();
        while (challstr.empty()){
            receive(250);
            if (timer.elapsed() > 20000){
                throw ConnectionLost("The server does not say hello: is this a Pokemon Showdown server?");
            }
        }
        std::string assertion;
        if (is_official(settings.server.socket.host) || settings.always_log_in){
            assertion = ask_assertion();
        }
        send("", "/trn " + settings.name + ",0," + assertion);
        while (!named){
            receive(250);
            if (timer.elapsed() > 60000){
                throw ConnectionLost("The server does not answer to the name.");
            }
        }
    }
    //  The word of the login server that this name is ours.
    std::string ask_assertion(){
        QNetworkAccessManager network;
        QNetworkRequest request(QUrl(QString::fromStdString(settings.login_url)));
        request.setHeader(QNetworkRequest::ContentTypeHeader, "application/x-www-form-urlencoded");
        request.setHeader(QNetworkRequest::UserAgentHeader, "AIPlaysAll");
        request.setTransferTimeout(20000);
        const auto encoded = [](const std::string& text){ return QUrl::toPercentEncoding(QString::fromStdString(text)); };
        const std::unique_ptr<QNetworkReply> reply(network.post(
            request, "name=" + encoded(settings.name) + "&pass=" + encoded(settings.password) + "&challstr=" + encoded(challstr)
        ));
        while (!reply->isFinished()){
            QEventLoop loop;
            QObject::connect(reply.get(), &QNetworkReply::finished, &loop, &QEventLoop::quit);
            QTimer::singleShot(100, &loop, &QEventLoop::quit);
            loop.exec();
            scope.throw_if_cancelled();
        }
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (reply->error() != QNetworkReply::NoError || status != 200){
            throw ConnectionLost(
                "No login: " + (status == 0 ? reply->errorString().toStdString() : "the login server answers HTTP " + std::to_string(status)) + "."
            );
        }
        QByteArray body = reply->readAll();
        if (body.startsWith(']')){
            body.remove(0, 1);
        }
        const QJsonObject answer = QJsonDocument::fromJson(body).object();
        const std::string assertion = answer.value("assertion").toString().toStdString();
        if (assertion.empty() || assertion.front() == ';' || !answer.value("actionsuccess").toBool(true)){
            const std::string why = assertion.size() > 2 ? one_line(assertion.substr(2)) : std::string("the name or the password is wrong");
            fail("No login as \"" + settings.name + "\": " + why);
        }
        return assertion;
    }

    void session(){
        //  (Before the login: a battle that is still going on opens by itself right after it.)
        opened = false;
        choose = false;
        asked.reset();
        answered = false;
        challenges.clear();
        games.clear();
        socket.connect(settings.server.socket);
        login();
        if (!was_there){
            log("Connected to " + settings.server.page + " as \"" + settings.name + "\".", COLOR_BLUE);
            check_format();
        }else{
            log("Connected again.", COLOR_BLUE);
        }
        was_there = true;
        attempts = 0;
        send("", "/utm " + (settings.team.empty() ? std::string("null") : settings.team));
        if (!room.empty() && !opened){
            join(room);
        }
        if (room.empty() && settings.job == Job::WAIT && !done()){
            log("Waiting for a challenge. Look up \"" + settings.name + "\" at " + settings.server.page + " and choose Challenge.", COLOR_BLUE);
        }
        while (!done() || !room.empty()){
            receive(250);
            if (!room.empty()){
                go_on_with_battle();
            }else if (!done()){
                look_for_battle();
            }
        }
        while (!outbox.empty()){
            receive(50);
        }
    }
    bool done() const{
        return settings.battles > 0 && battles >= settings.battles;
    }
    void check_format(){
        if (settings.format.empty() || formats.empty()){
            return;
        }
        const auto it = formats.find(settings.format);
        if (it == formats.end()){
            fail("This server does not have the format \"" + settings.format + "\".");
        }
        if (settings.job == Job::LADDER && (it->second & 2) == 0){
            fail("The format \"" + settings.format + "\" has no ladder on this server.");
        }
        if ((it->second & 1) == 0 && settings.team.empty()){
            fail("The format \"" + settings.format + "\" needs a team: paste one.");
        }
    }
    bool random_team(const std::string& format) const{
        const auto it = formats.find(to_id(format));
        return it == formats.end() ? !BattlePlayer::needs_team(to_id(format)) : (it->second & 1) != 0;
    }


    //  ---- Getting into a battle

    void look_for_battle(){
        //  One that was still going on when the program started.
        for (const auto& [id, since] : games){
            if (since.elapsed() > 3000 && BattlePlayer::why_not(format_of(id)).empty()){
                log("There is still a battle going on: it plays on.", COLOR_BLUE);
                room = id;
                join(id);
                return;
            }
        }
        if (pause && pause->elapsed() < pause_ms){
            return;
        }
        pause.reset();
        if (asked){
            if (settings.job == Job::CHALLENGE && answered && asked->elapsed() > 5000){
                //  The challenge is gone, and no battle came.
                fail("\"" + settings.foe + "\" declined the challenge.");
            }
            if (settings.job == Job::WAIT && asked->elapsed() > 20000){
                asked.reset();
            }
            return;
        }
        switch (settings.job){
        case Job::WAIT:
            take_challenge();
            break;
        case Job::CHALLENGE:
            log("Challenging \"" + settings.foe + "\" (" + settings.format + ").", COLOR_BLUE);
            answered = false;
            send("", "/challenge " + settings.foe + "," + settings.format);
            ask();
            break;
        case Job::LADDER:
            log("Looking for a battle on the ladder (" + settings.format + ").", COLOR_BLUE);
            send("", "/search " + settings.format);
            ask();
            break;
        }
    }
    void ask(){
        asked.emplace();
        asked->start();
    }
    void take_challenge(){
        while (!challenges.empty()){
            const auto [from, format] = *challenges.begin();
            challenges.erase(challenges.begin());
            const std::string why = why_decline(settings, from, format, random_team(format));
            if (why.empty()){
                log("\"" + from + "\" challenges it (" + format + "): accepted.", COLOR_BLUE);
                send("", "/accept " + from);
                ask();
                return;
            }
            //  (Once in the log: somebody may go on asking.)
            if (declined.size() < 1000 && declined.insert(to_id(from) + "|" + format).second){
                log("A challenge of \"" + from + "\" is declined: " + why + ".");
            }
            send("", "/reject " + from);
        }
    }


    //  ---- The battle

    void join(const std::string& id){
        opened = false;
        joining.emplace();
        joining->start();
        send("", "/join " + id);
    }
    void forget_battle(){
        room.clear();
        player.reset();
        opened = false;
        announced = false;
        foe.clear();
        choose = false;
        refusals = 0;
        last_choice.clear();
        new_request.reset();
        ended.reset();
        joining.reset();
        timer_on = false;
        asked.reset();
        answered = false;
    }
    void read_battle(const std::string& where, const std::string& line){
        if (line.starts_with("|init|battle")){
            open_battle(where);
            return;
        }
        if (where != room){
            return;
        }
        if (line.starts_with("|noinit|")){
            log("The battle is no longer on the server.", COLOR_ORANGE);
            games.erase(where);
            forget_battle();
            host.battle_lost_sight_of();
            return;
        }
        if (!opened){
            return;
        }
        last_line.start();
        if (line.starts_with("|request|") && !new_request){
            //  (The choice for the last one was taken.)
            refusals = 0;
        }
        if (player->line(line) && !ended){
            choose = true;
            new_request.reset();
        }

        const std::vector<std::string> parts = split(line, '|');
        if (parts.size() < 2){
            return;
        }
        const std::string& kind = parts[1];
        const auto part = [&](size_t index){ return index < parts.size() ? parts[index] : std::string(); };
        if (kind == "player"){
            if (!part(3).empty() && to_id(part(3)) != to_id(settings.name)){
                foe = part(3);
                if (!announced){
                    announced = true;
                    const std::string link = settings.server.page + "/" + room;
                    log("Battle " + std::to_string(battles + 1) + " against \"" + foe + "\": " + link, COLOR_BLUE);
                    host.battle_started(foe, link);
                }
            }
        }else if (kind == "sentchoice"){
            //  (After a new connection: the choice of this turn is already there.)
            if (!part(2).empty()){
                choose = false;
            }
        }else if (kind == "error"){
            read_choice_refused(rest_of(line, 2));
        }else if (kind == "win"){
            end_battle(rest_of(line, 2));
        }else if (kind == "tie"){
            end_battle("");
        }else if (kind == "raw" && ended && settings.job == Job::LADDER && line.find("rating:") != std::string::npos){
            log(without_tags(rest_of(line, 2)));
        }else if (kind == "inactive"){
            timer_on = true;
        }else if (kind == "inactiveoff"){
            timer_on = false;
        }
    }
    void open_battle(const std::string& where){
        if (!room.empty() && room != where){
            //  (Only one at a time.)
            return;
        }
        const bool again = room == where;
        const std::string why = BattlePlayer::why_not(format_of(where));
        if (!why.empty()){
            log("This battle cannot be played: " + why, COLOR_ORANGE);
            return;
        }
        room = where;
        //  The whole battle so far comes now, also when it was open before: everything starts from there.
        player = std::make_unique<BattlePlayer>(where, settings.player, [this](const std::string& text){ log(text); });
        opened = true;
        joining.reset();
        choose = false;
        refusals = 0;
        new_request.reset();
        ended.reset();
        timer_on = false;
        asked.reset();
        last_line.start();
        if (!again){
            announced = false;
            const std::string greeting = greeting_line();
            if (!greeting.empty()){
                send(room, greeting);
            }
        }
        if (settings.timer){
            send(room, "/timer on");
        }
    }
    //  (Never a command.)
    std::string greeting_line() const{
        std::string text = one_line(settings.greeting, 250);
        while (!text.empty() && (text.front() == '/' || text.front() == '!' || text.front() == ' ' || text.front() == '>')){
            text.erase(0, 1);
        }
        return text;
    }

    void read_choice_refused(const std::string& why){
        const bool invalid = why.starts_with("[Invalid choice]");
        const bool unavailable = why.starts_with("[Unavailable choice]");
        if (!invalid && !unavailable){
            log("The server: " + one_line(why), COLOR_ORANGE);
            return;
        }
        if (why.find("nothing to choose") != std::string::npos || why.find("too late") != std::string::npos || last_choice.empty()){
            //  (The turn went on in the meantime.)
            return;
        }
        log("The server does not take \"" + last_choice + "\": " + one_line(why), COLOR_ORANGE);
        player->refuse(last_choice);
        last_choice.clear();
        refusals++;
        if (unavailable){
            //  A new request comes, with what this one did not know.
            new_request.emplace();
            new_request->start();
        }else{
            choose = true;
        }
    }
    void end_battle(const std::string& winner){
        if (ended){
            return;
        }
        ended.emplace();
        ended->start();
        choose = false;
        new_request.reset();
        battles++;
        BattleResult result;
        result.ended = true;
        result.winner = winner;
        result.tie = winner.empty();
        result.won = !winner.empty() && to_id(winner) == to_id(settings.name);
        result.turns = player->turn();
        const std::string turns = " after " + std::to_string(result.turns) + (result.turns == 1 ? " turn." : " turns.");
        if (result.tie){
            log("The battle is a tie" + turns, COLOR_BLUE);
        }else if (result.won){
            log("Won against \"" + foe + "\"" + turns, COLOR_BLUE);
        }else{
            log("Lost against \"" + foe + "\"" + turns, COLOR_BLUE);
        }
        host.battle_ended(result);
    }

    void go_on_with_battle(){
        if (!opened){
            if (joining && joining->elapsed() > 20000){
                log("The server does not open the battle.", COLOR_ORANGE);
                games.erase(room);
                forget_battle();
                host.battle_lost_sight_of();
            }
            return;
        }
        if (ended){
            //  (The ladder says what the battle did to the rating a moment later.)
            if (ended->elapsed() > (settings.job == Job::LADDER ? 3000 : 1000)){
                send("", "/leave " + room);
                games.erase(room);
                forget_battle();
                wait_a_bit(2000);
            }
            return;
        }
        if (new_request && new_request->elapsed() > 1500){
            new_request.reset();
            choose = true;
        }
        if (choose){
            make_choice();
        }else if (!timer_on && last_line.elapsed() > settings.idle_ms){
            log("Nothing happened for some time: the timer of the battle is started.", COLOR_ORANGE);
            send(room, "/timer on");
            last_line.start();
        }
    }
    void make_choice(){
        choose = false;
        const int request = player->request_id();

        std::string choice = "default";
        std::string line;
        if (refusals < MOST_REFUSALS){
            try{
                StopThinking stop(scope);
                const Decision decision = player->decide(stop.flag());
                scope.throw_if_cancelled();
                if (!decision.options.empty()){
                    const size_t index = std::min(host.pick(*player, decision), decision.options.size() - 1);
                    choice = decision.options[index].choice;
                    line = choice_line(decision, index);
                }
            }catch (const std::exception& error){
                log(std::string("The player failed: ") + error.what() + ". The server chooses this turn.", COLOR_RED);
            }
        }
        scope.throw_if_cancelled();
        log(line.empty() ? "Turn " + std::to_string(player->turn()) + ": the server chooses." : line);
        last_choice = choice;
        send(room, "/choose " + choice + (request < 0 ? std::string() : "|" + std::to_string(request)));
        last_line.start();
    }
    std::string choice_line(const Decision& decision, size_t index) const{
        const Option& option = decision.options[index];
        const int turn = player->turn();
        std::string out = (turn > 0 ? "Turn " + std::to_string(turn) : std::string("Start")) + ": " + option.text;
        if (decision.options.size() > 1){
            const Option& other = decision.options[index == 0 ? 1 : 0];
            out += " (chance to win " + percent(option.win_chance) + "; " + other.text + ": " + percent(other.win_chance) + ")";
        }else{
            out += " (chance to win " + percent(option.win_chance) + ")";
        }
        return out + ".";
    }


    //  The program is stopped: nobody is left waiting for an answer.
    void give_up() noexcept{
        try{
            if (!socket.connected()){
                return;
            }
            if (!room.empty() && opened && !ended){
                socket.send(room + "|/forfeit");
                log("The battle that was going on is given up.", COLOR_ORANGE);
            }else if (asked && settings.job == Job::CHALLENGE){
                socket.send("|/cancelchallenge " + settings.foe);
            }else if (asked && settings.job == Job::LADDER){
                socket.send("|/cancelsearch");
            }
        }catch (...){}
    }

    void run(){
        const std::string why = why_not_settings(settings);
        if (!why.empty()){
            fail(why);
        }
        while (true){
            try{
                session();
                socket.close();
                return;
            }catch (const ConnectionLost& error){
                socket.close();
                scope.throw_if_cancelled();
                if (!was_there){
                    fail(error.what() + (
                        is_official(settings.server.socket.host) ? std::string() : std::string(" Is the server running?")
                    ));
                }
                attempts++;
                if (attempts > MOST_CONNECTIONS){
                    fail(std::string(error.what()) + " It tried " + std::to_string(MOST_CONNECTIONS) + " times to connect again.");
                }
                const int wait = std::min(settings.reconnect_ms << std::min(attempts - 1, 5), 120000);
                log(std::string(error.what()) + " It connects again in " + std::to_string((wait + 999) / 1000) + " s.", COLOR_ORANGE);
                scope.wait_for(std::chrono::milliseconds(wait));
            }catch (...){
                give_up();
                socket.close();
                throw;
            }
        }
    }
};


Client::Client(CancellableScope& scope, ClientHost& host, ClientSettings settings)
    : m_data(std::make_unique<Data>(scope, host, std::move(settings)))
{}
Client::~Client() = default;

void Client::run(){
    m_data->run();
}
size_t Client::battles() const{
    return m_data->battles;
}


}
}
}
