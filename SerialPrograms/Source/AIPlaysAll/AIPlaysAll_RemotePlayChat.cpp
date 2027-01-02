/*  AIPlaysAll Remote Play: viewers of the Twitch chat play along
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <stdint.h>
#include <algorithm>
#include <cctype>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <memory>
#include <mutex>
#include <QAbstractItemView>
#include <QCheckBox>
#include <QComboBox>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFrame>
#include <QHBoxLayout>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QPointer>
#include <QPushButton>
#include <QSaveFile>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QTimer>
#include <QVBoxLayout>
#include "Common/Cpp/Color.h"
#include "CommonFramework/GlobalAutoPaths.h"
#include "CommonFramework/Logging/Logger.h"
#include "AIPlaysAll_DirectStreamScene.h"
#include "AIPlaysAll_Language.h"
#include "AIPlaysAll_PoolThread.h"
#include "AIPlaysAll_RemotePlayChat.h"
#include "AIPlaysAll_TwitchChannel.h"
#include "AIPlaysAll_TwitchIrc.h"
#include "AIPlaysAll_TwitchStream.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace RemotePlay{


namespace{

int64_t clock_ms(){
    return std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now().time_since_epoch()
    ).count();
}

void log(const std::string& text, Color color = COLOR_BLUE){
    global_logger_tagged().log("Co-op chat: " + text, color);
}

std::string lower_word(const std::string& text){
    std::string out;
    for (char c : text){
        if (c != ' ' && c != '\t' && c != '@' && c != '#'){
            out += (char)std::tolower((unsigned char)c);
        }
    }
    return out;
}

std::string trim_text(const std::string& text){
    size_t a = 0;
    size_t b = text.size();
    while (a < b && (text[a] == ' ' || text[a] == '\t')){
        a++;
    }
    while (b > a && (text[b - 1] == ' ' || text[b - 1] == '\t' || text[b - 1] == '\r')){
        b--;
    }
    return text.substr(a, b - a);
}

std::string minutes_text(int minutes){
    return std::to_string(minutes) + (minutes == 1 ? " minute" : " minutes");
}

std::string clock_text(int64_t ms){
    const int64_t seconds = std::max<int64_t>(0, (ms + 999) / 1000);
    const int64_t s = seconds % 60;
    return std::to_string(seconds / 60) + ":" + (s < 10 ? "0" : "") + std::to_string(s);
}

enum class ChatCommand{
    NONE,
    JOIN,
    LEAVE,
    QUEUE,
    HELP,
    KICK,
};
ChatCommand chat_command(const std::string& raw, std::string& rest){
    const std::string text = trim_text(raw);
    rest.clear();
    if (text.size() < 2 || text[0] != '!'){
        return ChatCommand::NONE;
    }
    const size_t space = text.find(' ');
    const std::string word = lower_word(text.substr(1, space == std::string::npos ? std::string::npos : space - 1));
    rest = space == std::string::npos ? std::string() : trim_text(text.substr(space + 1));
    if (word == "join" || word == "play" || word == "meedoen"){
        return ChatCommand::JOIN;
    }
    if (word == "leave" || word == "unjoin" || word == "quit"){
        return ChatCommand::LEAVE;
    }
    if (word == "queue" || word == "line"){
        return ChatCommand::QUEUE;
    }
    if (word == "coop" || word == "co-op"){
        return ChatCommand::HELP;
    }
    if (word == "kick"){
        return ChatCommand::KICK;
    }
    return ChatCommand::NONE;
}

TurnAction say(const std::string& text){
    TurnAction action;
    action.kind = TurnAction::Kind::SAY;
    action.text = text;
    return action;
}
TurnAction close_action(int seat){
    TurnAction action;
    action.kind = TurnAction::Kind::CLOSE;
    action.seat = seat;
    return action;
}

//  After the link could not be made or sent: no new turn for a minute.
const int64_t PAUSE_AFTER_FAILURE_MS = 60 * 1000;
//  INVITING this long without an answer about the whisper: it failed.
const int64_t INVITING_MS = 90 * 1000;

}



void ViewerTurns::set_rules(const TurnRules& rules){
    m_rules = rules;
    m_rules.turn_minutes = std::clamp(m_rules.turn_minutes, 1, 30);
    m_rules.join_seconds = std::clamp(m_rules.join_seconds, 30, 600);
    m_rules.lost_seconds = std::clamp(m_rules.lost_seconds, 5, 300);
    m_rules.line_max = std::clamp<size_t>(m_rules.line_max, 1, 100);
}

const SeatTurn& ViewerTurns::seat(int seat) const{
    return m_turns[std::clamp(seat, 0, SEATS - 1)];
}

int ViewerTurns::place_in_line(const std::string& login) const{
    for (size_t c = 0; c < m_line.size(); c++){
        if (m_line[c].login == login){
            return (int)c;
        }
    }
    return -1;
}
int ViewerTurns::seat_of(const std::string& login) const{
    for (int s = 0; s < SEATS; s++){
        if (m_turns[s].phase != TurnPhase::FREE && m_turns[s].viewer.login == login){
            return s;
        }
    }
    return -1;
}

void ViewerTurns::end_turn(int seat, const std::string& line, std::vector<TurnAction>& out){
    if (m_turns[seat].phase == TurnPhase::FREE){
        return;
    }
    out.push_back(close_action(seat));
    m_turns[seat] = SeatTurn();
    if (!line.empty()){
        out.push_back(say(line));
    }
}

std::string ViewerTurns::queue_text(int64_t now) const{
    std::string playing;
    for (int s = 0; s < SEATS; s++){
        const SeatTurn& turn = m_turns[s];
        if (turn.phase == TurnPhase::FREE){
            continue;
        }
        playing += playing.empty() ? "" : ", ";
        playing += turn.viewer.name + " (player " + std::to_string(s + 2);
        playing += turn.phase == TurnPhase::PLAYING
            ? ", " + clock_text(turn.ends_at - now) + " left)"
            : ", joining)";
    }
    std::string waiting;
    const size_t shown = std::min<size_t>(m_line.size(), 8);
    for (size_t c = 0; c < shown; c++){
        waiting += (c == 0 ? "" : ", ") + m_line[c].name;
    }
    if (m_line.size() > shown){
        waiting += ", +" + std::to_string(m_line.size() - shown) + " more";
    }
    if (playing.empty() && waiting.empty()){
        return "Nobody plays along now. Type !join to get in line.";
    }
    std::string out;
    if (!playing.empty()){
        out += "Playing: " + playing + ".";
    }
    out += out.empty() ? "" : " ";
    out += waiting.empty() ? "Nobody waits: type !join." : "In line: " + waiting + ".";
    return out;
}

std::vector<TurnAction> ViewerTurns::handle(const Twitch::ChatMessage& message, const std::string& user_id, int64_t now){
    std::vector<TurnAction> out;
    std::string rest;
    const ChatCommand command = chat_command(message.text, rest);
    const std::string at = "@" + message.name + " ";
    switch (command){
    case ChatCommand::NONE:
        return out;
    case ChatCommand::HELP:
        out.push_back(say(coop_help(m_rules)));
        return out;
    case ChatCommand::QUEUE:
        out.push_back(say(queue_text(now)));
        return out;
    case ChatCommand::LEAVE:{
        const int place = place_in_line(message.login);
        if (place >= 0){
            m_line.erase(m_line.begin() + place);
            out.push_back(say(at + "you left the line."));
            return out;
        }
        const int s = seat_of(message.login);
        if (s >= 0){
            end_turn(s, at + "thanks for playing! Player " + std::to_string(s + 2) + " goes to the next one.", out);
        }
        return out;
    }
    case ChatCommand::KICK:{
        if (!message.can_moderate()){
            return out;
        }
        const std::string login = lower_word(rest);
        if (login.empty() || login == message.login){
            return out;
        }
        return kick(login);
    }
    case ChatCommand::JOIN:
        break;
    }

    //  !join
    if (is_kicked(message.login)){
        out.push_back(say(at + "you cannot play along in this stream."));
        return out;
    }
    if (m_rules.members_only && !(message.subscriber || message.vip || message.can_moderate())){
        out.push_back(say(at + "playing along is for subscribers, VIPs and moderators now."));
        return out;
    }
    const int s = seat_of(message.login);
    if (s >= 0){
        out.push_back(say(at + "you have player " + std::to_string(s + 2) + " already: the link is in your whispers."));
        return out;
    }
    const int place = place_in_line(message.login);
    if (place >= 0){
        out.push_back(say(at + "you are number " + std::to_string(place + 1) + " in line."));
        return out;
    }
    if (user_id.empty()){
        //  (Twitch always sends it; without it nothing can be whispered.)
        return out;
    }
    if (m_line.size() >= m_rules.line_max){
        out.push_back(say(at + "the line is full. Try again in a while."));
        return out;
    }
    ChatViewer viewer;
    viewer.login = message.login;
    viewer.name = message.name.empty() ? message.login : message.name;
    viewer.user_id = user_id;
    m_line.push_back(viewer);
    out.push_back(say(
        at + "you are number " + std::to_string(m_line.size()) + " in line. On your turn the link and a code come "
        "by whisper (allow whispers from strangers in Twitch's settings). !leave to leave."
    ));
    return out;
}

std::vector<TurnAction> ViewerTurns::kick(const std::string& raw){
    std::vector<TurnAction> out;
    const std::string login = lower_word(raw);
    if (login.empty()){
        return out;
    }
    m_kicked.insert(login);
    std::string name = login;
    const int place = place_in_line(login);
    if (place >= 0){
        name = m_line[(size_t)place].name;
        m_line.erase(m_line.begin() + place);
    }
    const int s = seat_of(login);
    if (s >= 0){
        name = m_turns[s].viewer.name;
        end_turn(s, std::string(), out);
    }
    if (place >= 0 || s >= 0){
        out.push_back(say(name + " no longer plays along in this stream."));
    }
    return out;
}

std::vector<TurnAction> ViewerTurns::banned(const std::string& raw){
    std::vector<TurnAction> out;
    const std::string login = lower_word(raw);
    if (login.empty()){
        return out;
    }
    //  The chat saw the ban: no line about it.
    m_kicked.insert(login);
    const int place = place_in_line(login);
    if (place >= 0){
        m_line.erase(m_line.begin() + place);
    }
    const int s = seat_of(login);
    if (s >= 0){
        end_turn(s, std::string(), out);
    }
    return out;
}

std::vector<TurnAction> ViewerTurns::tick(
    int64_t now,
    const std::function<bool(int seat)>& seat_free,
    const std::function<bool(int seat)>& connected
){
    std::vector<TurnAction> out;
    for (int s = 0; s < SEATS; s++){
        SeatTurn& turn = m_turns[s];
        const bool for_chat = ((m_seats >> s) & 1u) != 0;
        const std::string player = "player " + std::to_string(s + 2);
        if (turn.phase != TurnPhase::FREE){
            const std::string at = "@" + turn.viewer.name + " ";
            if (!for_chat || !seat_free(s)){
                end_turn(s, at + "sorry, the streamer needs " + player + " back. !join to get in line again.", out);
                continue;
            }
            switch (turn.phase){
            case TurnPhase::FREE:
                break;
            case TurnPhase::INVITING:
                if (now - turn.since > INVITING_MS){
                    //  (whispered() never came.)
                    m_line.push_front(turn.viewer);
                    end_turn(s, std::string(), out);
                    m_pause_until = now + PAUSE_AFTER_FAILURE_MS;
                }
                break;
            case TurnPhase::INVITED:
                if (connected(s)){
                    turn.phase = TurnPhase::PLAYING;
                    turn.since = now;
                    turn.ends_at = now + (int64_t)m_rules.turn_minutes * 60000;
                    turn.lost_since = 0;
                    out.push_back(say(turn.viewer.name + " plays " + player + " for " + minutes_text(m_rules.turn_minutes) + ". Have fun!"));
                }else if (now >= turn.ends_at){
                    end_turn(s, at + "you did not join in time, so the next one gets the turn. !join to get in line again.", out);
                }
                break;
            case TurnPhase::PLAYING:
                if (connected(s)){
                    turn.lost_since = 0;
                }else if (turn.lost_since == 0){
                    turn.lost_since = now;
                }else if (now - turn.lost_since >= (int64_t)m_rules.lost_seconds * 1000){
                    end_turn(s, at + "your connection was gone, so the next one gets the turn. !join to get in line again.", out);
                    break;
                }
                if (now >= turn.ends_at){
                    end_turn(s, at + "your turn is over, thanks for playing! !join to get in line again.", out);
                }
                break;
            }
            continue;
        }
        if (!for_chat || m_line.empty() || now < m_pause_until || !seat_free(s)){
            continue;
        }
        turn.phase = TurnPhase::INVITING;
        turn.viewer = m_line.front();
        turn.since = now;
        turn.ends_at = 0;
        turn.lost_since = 0;
        m_line.pop_front();
        TurnAction action;
        action.kind = TurnAction::Kind::INVITE;
        action.seat = s;
        action.viewer = turn.viewer;
        out.push_back(action);
    }
    return out;
}

std::vector<TurnAction> ViewerTurns::whispered(int seat, bool sent, bool viewer_problem, int64_t now){
    std::vector<TurnAction> out;
    if (seat < 0 || seat >= SEATS || m_turns[seat].phase != TurnPhase::INVITING){
        return out;
    }
    SeatTurn& turn = m_turns[seat];
    const std::string at = "@" + turn.viewer.name + " ";
    if (sent){
        turn.phase = TurnPhase::INVITED;
        turn.since = now;
        turn.ends_at = now + (int64_t)m_rules.join_seconds * 1000;
        out.push_back(say(
            at + "it is your turn as player " + std::to_string(seat + 2) + ": the link and your code are in your whispers. "
            "Join within " + std::to_string(m_rules.join_seconds / 60) + " min" + (m_rules.join_seconds % 60 ? " " + std::to_string(m_rules.join_seconds % 60) + " s" : "") + "."
        ));
        return out;
    }
    if (viewer_problem){
        end_turn(seat,
            at + "Twitch would not let the link be whispered to you, so the next one gets the turn. Allow whispers "
            "from strangers (Settings > Security and Privacy) and type !join again.", out
        );
        return out;
    }
    //  The link or the token did not work: the viewer stays first.
    const ChatViewer viewer = turn.viewer;
    end_turn(seat, std::string(), out);
    m_line.push_front(viewer);
    m_pause_until = now + PAUSE_AFTER_FAILURE_MS;
    return out;
}

std::vector<TurnAction> ViewerTurns::stop(){
    std::vector<TurnAction> out;
    bool any = !m_line.empty();
    for (int s = 0; s < SEATS; s++){
        any = any || m_turns[s].phase != TurnPhase::FREE;
        end_turn(s, std::string(), out);
    }
    m_line.clear();
    m_pause_until = 0;
    if (any){
        out.push_back(say("Playing along is over for now. Thanks to everyone who played!"));
    }
    return out;
}


std::string turn_whisper(
    const std::string& channel, int player, const std::string& link, const std::string& code,
    const TurnRules& rules
){
    return
        "Your turn to play along on " + channel + "'s stream as player " + std::to_string(player) + "! "
        "Open " + link + " and type the code " + code + " within " + std::to_string(rules.join_seconds / 60) + " min. "
        "The code works once and only for you: do not share it. Your turn lasts " + minutes_text(rules.turn_minutes) + ". "
        "A controller or the keyboard works; HOME is off.";
}

std::string coop_help(const TurnRules& rules){
    return
        "Play along on the console as player 2, 3 or 4: type !join to get in line. On your turn the link and a "
        "code that works once come by whisper; a turn lasts " + minutes_text(rules.turn_minutes) + ". !leave to leave, "
        "!queue to see who plays.";
}



//  ---- the connection to the chat: a thread of its own

namespace{

struct ChatEvent{
    enum class Kind{
        MESSAGE,
        BANNED,
        WHISPERED,
    };
    Kind kind = Kind::MESSAGE;
    Twitch::ChatMessage message;
    std::string user_id;
    std::string login;          //  BANNED; WHISPERED: whom
    int seat = -1;              //  WHISPERED
    Twitch::WhisperResult whisper;
};

class ChatLink{
public:
    ChatLink(std::string channel, std::string account)
        : m_channel(std::move(channel))
        , m_account(std::move(account))
    {
        m_thread = PoolThread([this]{ run(); });
    }
    ~ChatLink(){
        {
            std::lock_guard<std::mutex> lg(m_lock);
            m_stopping = true;
        }
        m_cv.notify_all();
        m_thread.join();
    }
    ChatLink(const ChatLink&) = delete;
    void operator=(const ChatLink&) = delete;

    void say(const std::string& text){
        std::lock_guard<std::mutex> lg(m_lock);
        if (m_to_say.size() >= 8){
            m_to_say.pop_front();
        }
        m_to_say.push_back(Twitch::cut_utf8(text, 480));
    }
    void whisper(int seat, const ChatViewer& viewer, const std::string& text){
        {
            std::lock_guard<std::mutex> lg(m_lock);
            m_whispers.push_back(Whisper{seat, viewer, text});
        }
        m_cv.notify_all();
    }
    std::vector<ChatEvent> take(){
        std::lock_guard<std::mutex> lg(m_lock);
        std::vector<ChatEvent> out(m_events.begin(), m_events.end());
        m_events.clear();
        return out;
    }
    bool connected() const{ return m_connected.load(); }
    std::string problem() const{
        std::lock_guard<std::mutex> lg(m_lock);
        return m_problem;
    }

private:
    struct Whisper{
        int seat = -1;
        ChatViewer viewer;
        std::string text;
    };

    void add(ChatEvent event){
        std::lock_guard<std::mutex> lg(m_lock);
        if (m_events.size() < 500){
            m_events.push_back(std::move(event));
        }
    }
    void set_problem(const std::string& text){
        std::lock_guard<std::mutex> lg(m_lock);
        m_problem = text;
    }

    void handle(const std::string& raw, Twitch::IrcConnection& connection){
        Twitch::IrcLine line;
        if (!Twitch::parse_irc_line(raw, line)){
            return;
        }
        if (line.command == "PING"){
            connection.send("PONG :" + (line.params.empty() ? std::string("tmi.twitch.tv") : line.params.back()));
            return;
        }
        if (line.command == "RECONNECT"){
            connection.close();
            return;
        }
        if (line.command == "CLEARCHAT"){
            //  A timeout or a ban of one viewer (without a name: the whole
            //  chat was cleared, nobody was banned).
            if (line.params.size() >= 2){
                ChatEvent event;
                event.kind = ChatEvent::Kind::BANNED;
                event.login = line.params[1];
                add(std::move(event));
            }
            return;
        }
        ChatEvent event;
        if (!Twitch::chat_message_of(line, event.message)){
            return;
        }
        //  The program's own lines are no commands (unless the account is the channel's).
        if (event.message.login == m_account && m_account != m_channel){
            return;
        }
        if (event.message.text.empty() || event.message.text[0] != '!'){
            return;
        }
        const auto id = line.tags.find("user-id");
        event.user_id = id == line.tags.end() ? std::string() : id->second;
        add(std::move(event));
    }

    void run(){
        Twitch::IrcConnection connection;
        int64_t wait_after_failure = 5000;
        int64_t said_at = 0;
        int64_t heard_at = 0;
        bool pinged = false;
        int64_t refreshed_at = 0;
        std::string token;
        while (true){
            Whisper job;
            bool have_job = false;
            std::string to_say;
            {
                std::lock_guard<std::mutex> lg(m_lock);
                if (m_stopping){
                    //  The last lines (the turns are over) still go out.
                    if (connection.is_open()){
                        for (const std::string& line : m_to_say){
                            connection.send("PRIVMSG #" + m_channel + " :" + line);
                        }
                        connection.drain(1500);
                    }
                    break;
                }
                if (!m_whispers.empty()){
                    job = m_whispers.front();
                    m_whispers.pop_front();
                    have_job = true;
                }
            }
            const int64_t now = Twitch::irc_now_ms();

            //  A whisper (blocks for a few seconds: the chat waits at Twitch).
            if (have_job){
                ChatEvent event;
                event.kind = ChatEvent::Kind::WHISPERED;
                event.seat = job.seat;
                event.login = job.viewer.login;
                event.whisper = Twitch::send_whisper(job.viewer.user_id, job.text);
                if (event.whisper.sent){
                    log("the link and code of player " + std::to_string(job.seat + 2) + " were whispered to " + job.viewer.name + ".", COLOR_DARKGREEN);
                    Twitch::twitch_debug().add("Co-op: whispered the link and code of player " + std::to_string(job.seat + 2) + " to " + job.viewer.name + ".");
                }else{
                    log("no whisper to " + job.viewer.name + ": " + event.whisper.error, COLOR_ORANGE);
                    Twitch::twitch_debug().add("Co-op: no whisper to " + job.viewer.name + ": " + event.whisper.error + ".", true);
                    if (event.whisper.token_problem){
                        set_problem(event.whisper.error);
                    }
                }
                add(std::move(event));
                continue;
            }

            if (!connection.is_open()){
                m_connected.store(false);
                //  (A token of "Log in with Twitch" lasts about 4 hours.)
                if (refreshed_at == 0 || now - refreshed_at > 60 * 60 * 1000){
                    refreshed_at = now;
                    std::string error;
                    if (!Twitch::refresh_twitch_token(false, error)){
                        Twitch::twitch_debug().add("Co-op: " + error, true);
                    }
                }
                token = Twitch::twitch_token();
                if (token.rfind("oauth:", 0) == 0){
                    token = token.substr(6);
                }
                std::string error;
                if (!token.empty() && connection.open(m_channel, m_account, token, error)){
                    m_connected.store(true);
                    set_problem(std::string());
                    wait_after_failure = 5000;
                    heard_at = now;
                    pinged = false;
                    log("reads the chat of #" + m_channel + " for !join.");
                    continue;
                }
                if (token.empty()){
                    error = "no Twitch token is saved (Log in with Twitch in the panel Twitch)";
                }
                set_problem(error);
                Twitch::twitch_debug().add("Co-op: " + error + " Trying again in " + std::to_string(wait_after_failure / 1000) + " s.", true);
                std::unique_lock<std::mutex> lg(m_lock);
                m_cv.wait_for(lg, std::chrono::milliseconds(wait_after_failure), [this]{ return m_stopping || !m_whispers.empty(); });
                wait_after_failure = std::min<int64_t>(wait_after_failure * 2, 120000);
                continue;
            }

            std::vector<std::string> lines;
            if (!connection.read(200, lines)){
                connection.close();
                continue;
            }
            //  Twitch sends a PING about every 5 minutes; nothing for longer:
            //  one of this program, and a new connection when that gets no
            //  answer either.
            if (!lines.empty()){
                heard_at = now;
                pinged = false;
            }else if (now - heard_at > 390 * 1000){
                connection.close();
                continue;
            }else if (now - heard_at > 330 * 1000 && !pinged){
                pinged = true;
                connection.send("PING :aiplaysall");
            }
            for (const std::string& line : lines){
                handle(line, connection);
            }
            if (now - said_at >= 2000){
                std::lock_guard<std::mutex> lg(m_lock);
                if (!m_to_say.empty()){
                    to_say = m_to_say.front();
                    m_to_say.pop_front();
                }
            }
            if (!to_say.empty() && connection.is_open()){
                connection.send("PRIVMSG #" + m_channel + " :" + to_say);
                said_at = now;
            }
        }
        connection.close();
        m_connected.store(false);
    }

private:
    const std::string m_channel;
    const std::string m_account;
    mutable std::mutex m_lock;
    std::condition_variable m_cv;
    bool m_stopping = false;
    std::deque<ChatEvent> m_events;
    std::deque<std::string> m_to_say;
    std::deque<Whisper> m_whispers;
    std::string m_problem;
    std::atomic<bool> m_connected{false};
    PoolThread m_thread;
};


std::string settings_name(const std::string& text){
    std::string out;
    for (char c : text){
        if (c != ' ' && c != '#' && c != '\t'){
            out += (char)std::tolower((unsigned char)c);
        }
    }
    return out;
}



//  ---- the turns, on the window's thread

class ChatTurns : public QObject{
public:
    static QPointer<ChatTurns>& pointer(){
        static QPointer<ChatTurns> turns;
        return turns;
    }
    static ChatTurns& instance(){
        QPointer<ChatTurns>& turns = pointer();
        if (turns.isNull()){
            turns = new ChatTurns();
        }
        return *turns;
    }

    void start_timer(){
        if (m_timer != nullptr){
            return;
        }
        load();
        m_timer = new QTimer(this);
        connect(m_timer, &QTimer::timeout, this, [this]{ tick(); });
        m_timer->start(500);
    }

    bool is_on() const{ return m_on; }
    //  Why it cannot be on (empty: it can).
    QString why_not() const{
        const Twitch::TwitchStreamOption& settings = Twitch::global_twitch_settings();
        if (settings_name(settings.CHANNEL).empty()){
            return tr_ui("Set the channel in the panel Twitch first.");
        }
        if (Twitch::twitch_token().empty()){
            return tr_ui("Log in with Twitch in the panel Twitch first: the link goes to the viewer by whisper.");
        }
        return QString();
    }
    void set_on(bool on){
        if (on == m_on){
            return;
        }
        if (on){
            if (!why_not().isEmpty()){
                return;
            }
            const Twitch::TwitchStreamOption& settings = Twitch::global_twitch_settings();
            const std::string channel = settings_name(settings.CHANNEL);
            const std::string account = settings_name(std::string(settings.ACCOUNT).empty() ? std::string(settings.CHANNEL) : std::string(settings.ACCOUNT));
            m_channel = channel;
            m_link = std::make_unique<ChatLink>(channel, account);
            m_on = true;
            log("on: viewers of #" + channel + " may !join.", COLOR_DARKGREEN);
            Twitch::twitch_debug().add("Co-op: viewers of #" + channel + " may play along with !join.");
            return;
        }
        apply(m_turns.stop());
        m_on = false;
        //  (Ending the connection may wait for Twitch a moment: not on the
        //  window's thread.)
        if (m_link){
            PoolThread([link = std::shared_ptr<ChatLink>(std::move(m_link))]() mutable{
                link.reset();
            }).detach();
        }
        log("off: viewers can no longer join.");
    }
    void stop(){
        set_on(false);
        if (m_wrote){
            DirectStream::write_coop_status(DirectStream::CoopStatus());
            m_wrote = false;
        }
    }

    TurnRules rules() const{ return m_turns.rules(); }
    void set_rules(const TurnRules& rules){
        m_turns.set_rules(rules);
        save();
    }
    uint32_t seats() const{ return m_turns.seats(); }
    void set_seat(int seat, bool on){
        uint32_t mask = m_turns.seats();
        mask = on ? (mask | (1u << seat)) : (mask & ~(1u << seat));
        m_turns.set_seats(mask);
        save();
    }
    const ViewerTurns& turns() const{ return m_turns; }
    bool connected() const{ return m_link && m_link->connected(); }
    QString problem() const{ return m_link ? QString::fromStdString(m_link->problem()) : QString(); }
    void kick(const std::string& login){
        apply(m_turns.kick(login));
        log("kicked " + login + " (until the program is closed).");
    }
    void forgive(const std::string& login){
        m_turns.forgive(login);
    }

private:
    ChatTurns() : QObject(QCoreApplication::instance()) {}

    static QString path(){
        return QString::fromStdString(SETTINGS_PATH()) + "RemotePlay/chat.json";
    }
    void load(){
        QFile file(path());
        TurnRules rules;
        uint32_t seats = 1;
        if (file.open(QIODevice::ReadOnly)){
            const QJsonObject object = QJsonDocument::fromJson(file.readAll()).object();
            rules.turn_minutes = object.value("turn_minutes").toInt(rules.turn_minutes);
            rules.members_only = object.value("members_only").toBool(false);
            seats = (uint32_t)object.value("seats").toInt(1) & 7u;
        }
        m_turns.set_rules(rules);
        m_turns.set_seats(seats);
    }
    void save() const{
        QDir().mkpath(QString::fromStdString(SETTINGS_PATH()) + "RemotePlay");
        QSaveFile file(path());
        if (!file.open(QIODevice::WriteOnly)){
            return;
        }
        QJsonObject object;
        object.insert("turn_minutes", m_turns.rules().turn_minutes);
        object.insert("members_only", m_turns.rules().members_only);
        object.insert("seats", (int)m_turns.seats());
        file.write(QJsonDocument(object).toJson());
        (void)file.commit();
    }

    //  The chat may hand out the seat: in the panel, no gamepad of this
    //  computer on it, and no invitation of the streamer open on it.
    bool seat_free(int seat) const{
        if (!seat_added(seat) || seat_has_gamepad(seat)){
            return false;
        }
        return !seat_invited(seat) || m_turns.seat(seat).phase != TurnPhase::FREE;
    }

    void apply(const std::vector<TurnAction>& actions){
        for (const TurnAction& action : actions){
            switch (action.kind){
            case TurnAction::Kind::SAY:
                if (m_link){
                    m_link->say(action.text);
                }
                break;
            case TurnAction::Kind::INVITE:
                log("player " + std::to_string(action.seat + 2) + " is " + action.viewer.name + "'s turn: the invitation opens.");
                open_seat_once(action.seat);
                m_whisper_due[action.seat] = true;
                break;
            case TurnAction::Kind::CLOSE:
                m_whisper_due[action.seat] = false;
                close_seat(action.seat);
                break;
            }
        }
    }

    void tick(){
        const int64_t now = clock_ms();
        if (m_on && m_link){
            for (ChatEvent& event : m_link->take()){
                switch (event.kind){
                case ChatEvent::Kind::MESSAGE:
                    apply(m_turns.handle(event.message, event.user_id, now));
                    break;
                case ChatEvent::Kind::BANNED:
                    apply(m_turns.banned(event.login));
                    break;
                case ChatEvent::Kind::WHISPERED:
                    if (m_turns.seat(event.seat).viewer.login == event.login){
                        apply(m_turns.whispered(event.seat, event.whisper.sent, event.whisper.viewer_problem, now));
                    }
                    break;
                }
            }
            apply(m_turns.tick(
                now,
                [this](int seat){ return seat_free(seat); },
                [](int seat){ return seat_connected(seat); }
            ));
            //  The link is ready: the whisper of a new turn goes out.
            const std::string link = invitation_link();
            for (int seat = 0; seat < SEATS; seat++){
                if (!m_whisper_due[seat] || m_turns.seat(seat).phase != TurnPhase::INVITING){
                    continue;
                }
                const std::string code = seat_code(seat);
                if (!invitation_error().empty()){
                    m_whisper_due[seat] = false;
                    apply(m_turns.whispered(seat, false, false, now));
                    continue;
                }
                if (link.empty() || code.empty()){
                    continue;
                }
                m_whisper_due[seat] = false;
                m_link->whisper(seat, m_turns.seat(seat).viewer, turn_whisper(m_channel, seat + 2, link, code, m_turns.rules()));
            }
        }
        if (now - m_written_at >= 1000){
            m_written_at = now;
            write_status(now);
        }
    }

    //  Who plays, for the stream's co-op card.
    void write_status(int64_t now){
        DirectStream::CoopStatus status;
        for (int seat = 0; seat < SEATS; seat++){
            if (!seat_added(seat)){
                continue;
            }
            DirectStream::CoopPlayer player;
            player.player = seat + 2;
            const SeatTurn& turn = m_turns.seat(seat);
            if (seat_has_gamepad(seat)){
                player.how = DirectStream::CoopPlayer::How::GAMEPAD;
                player.connected = true;
            }else if (m_on && turn.phase != TurnPhase::FREE){
                player.how = DirectStream::CoopPlayer::How::VIEWER;
                player.name = turn.viewer.name;
                player.connected = turn.phase == TurnPhase::PLAYING && seat_connected(seat);
                player.delay_ms = player.connected ? seat_delay_ms(seat) : -1;
                if (turn.phase == TurnPhase::PLAYING){
                    player.left_ms = std::max<int64_t>(0, turn.ends_at - now);
                }
            }else if (seat_invited(seat)){
                player.how = DirectStream::CoopPlayer::How::FRIEND;
                player.connected = seat_connected(seat);
                player.delay_ms = player.connected ? seat_delay_ms(seat) : -1;
            }else{
                continue;
            }
            status.players.push_back(player);
        }
        status.chat = m_on && m_turns.seats() != 0;
        status.waiting = (int)m_turns.line().size();
        //  Nothing to show: the file goes (and the card with it), but only
        //  when this process wrote it: another installation may have co-op
        //  on (they share the temp folder).
        if (status.empty() && !m_wrote){
            return;
        }
        DirectStream::write_coop_status(status);
        m_wrote = !status.empty();
    }

private:
    QTimer* m_timer = nullptr;
    bool m_on = false;
    std::string m_channel;
    ViewerTurns m_turns;
    std::unique_ptr<ChatLink> m_link;
    bool m_whisper_due[SEATS] = {false, false, false};
    int64_t m_written_at = 0;
    bool m_wrote = false;
};

}



void start_chat_turns_timer(){
    ChatTurns::instance().start_timer();
}
void stop_chat_turns(){
    QPointer<ChatTurns>& turns = ChatTurns::pointer();
    if (!turns.isNull()){
        turns->stop();
    }
}


QWidget* make_chat_turns_box(QWidget* parent){
    ChatTurns& turns = ChatTurns::instance();
    turns.start_timer();

    QFrame* frame = new QFrame(parent);
    frame->setObjectName("ppCard");
    QVBoxLayout* box = new QVBoxLayout(frame);
    box->setContentsMargins(14, 10, 14, 10);
    box->setSpacing(6);
    auto text = [frame](const char* object_name, const QString& value){
        QLabel* label = new QLabel(value, frame);
        label->setObjectName(object_name);
        label->setWordWrap(true);
        label->setTextFormat(Qt::PlainText);
        return label;
    };

    box->addWidget(text("ppCardTitle", tr_ui("Viewers of the Twitch chat play along (!join)")));
    box->addWidget(text("ppCardText", tr_ui(
        "A viewer types !join and gets in line. On their turn they get a whisper with the link and a code that "
        "works once, never in the chat, and play the player you chose for a few minutes; then the next one. "
        "!leave leaves, !queue shows the line, a moderator's !kick <name> or a ban in the chat takes a viewer out "
        "until AIPlaysAll is closed. It is off each time AIPlaysAll starts. Whispers need the Twitch account of "
        "Log in with Twitch to have a verified phone number; Twitch lets it whisper about 40 new people a day. "
        "Like a friend, each viewer who plays sees your public internet address (the connection is peer to peer). "
        "Experimental: not tried on a stream yet."
    )));

    QCheckBox* on = new QCheckBox(tr_ui("Let viewers join from the chat"), frame);
    box->addWidget(on);
    QLabel* why = text("ppCardText", QString());
    box->addWidget(why);

    QHBoxLayout* minutes_line = new QHBoxLayout();
    minutes_line->addWidget(text("ppCardText", tr_ui("Minutes a turn:")));
    QSpinBox* minutes = new QSpinBox(frame);
    minutes->setRange(1, 30);
    minutes->setValue(turns.rules().turn_minutes);
    minutes_line->addWidget(minutes);
    minutes_line->addStretch(1);
    box->addLayout(minutes_line);

    QCheckBox* members = new QCheckBox(tr_ui("Only subscribers, VIPs and moderators"), frame);
    members->setChecked(turns.rules().members_only);
    box->addWidget(members);

    QHBoxLayout* seats_line = new QHBoxLayout();
    seats_line->addWidget(text("ppCardText", tr_ui("The chat plays:")));
    QCheckBox* seat_boxes[SEATS];
    for (int seat = 0; seat < SEATS; seat++){
        seat_boxes[seat] = new QCheckBox(tr_ui("Player %1").arg(seat + 2), frame);
        seat_boxes[seat]->setChecked(((turns.seats() >> seat) & 1u) != 0);
        seats_line->addWidget(seat_boxes[seat]);
        QObject::connect(seat_boxes[seat], &QCheckBox::toggled, frame, [seat](bool checked){
            ChatTurns::instance().set_seat(seat, checked);
        });
    }
    seats_line->addStretch(1);
    box->addLayout(seats_line);

    //  Who plays now, each with Kick.
    QLabel* players[SEATS];
    QPushButton* kicks[SEATS];
    for (int seat = 0; seat < SEATS; seat++){
        QHBoxLayout* line = new QHBoxLayout();
        players[seat] = text("ppCardText", QString());
        kicks[seat] = new QPushButton(tr_ui("Kick"), frame);
        kicks[seat]->setObjectName("ppSecondary");
        line->addWidget(players[seat], 1);
        line->addWidget(kicks[seat]);
        box->addLayout(line);
        QObject::connect(kicks[seat], &QPushButton::clicked, frame, [seat]{
            ChatTurns& t = ChatTurns::instance();
            const std::string login = t.turns().seat(seat).viewer.login;
            if (!login.empty()){
                t.kick(login);
            }
        });
    }

    //  The line, with Kick for whom is chosen.
    QLabel* waiting = text("ppCardText", QString());
    box->addWidget(waiting);
    QHBoxLayout* kick_line = new QHBoxLayout();
    QComboBox* chosen = new QComboBox(frame);
    chosen->setMinimumWidth(200);
    QPushButton* kick = new QPushButton(tr_ui("Kick"), frame);
    kick->setObjectName("ppSecondary");
    QPushButton* forgive = new QPushButton(tr_ui("Let back in"), frame);
    forgive->setObjectName("ppSecondary");
    kick_line->addWidget(chosen);
    kick_line->addWidget(kick);
    kick_line->addWidget(forgive);
    kick_line->addStretch(1);
    box->addLayout(kick_line);
    QObject::connect(kick, &QPushButton::clicked, frame, [chosen]{
        const std::string login = chosen->currentData().toString().toStdString();
        if (!login.empty() && !ChatTurns::instance().turns().is_kicked(login)){
            ChatTurns::instance().kick(login);
        }
    });
    QObject::connect(forgive, &QPushButton::clicked, frame, [chosen]{
        const std::string login = chosen->currentData().toString().toStdString();
        if (!login.empty()){
            ChatTurns::instance().forgive(login);
        }
    });

    QObject::connect(on, &QCheckBox::toggled, frame, [](bool checked){
        ChatTurns::instance().set_on(checked);
    });
    QObject::connect(minutes, QOverload<int>::of(&QSpinBox::valueChanged), frame, [](int value){
        TurnRules rules = ChatTurns::instance().rules();
        rules.turn_minutes = value;
        ChatTurns::instance().set_rules(rules);
    });
    QObject::connect(members, &QCheckBox::toggled, frame, [](bool checked){
        TurnRules rules = ChatTurns::instance().rules();
        rules.members_only = checked;
        ChatTurns::instance().set_rules(rules);
    });

    QTimer* timer = new QTimer(frame);
    auto refresh = [=]{
        ChatTurns& t = ChatTurns::instance();
        const int64_t now = clock_ms();
        const QString reason = t.why_not();
        {
            const QSignalBlocker block(on);
            on->setChecked(t.is_on());
        }
        on->setEnabled(t.is_on() || reason.isEmpty());
        QString state;
        if (!t.is_on()){
            state = reason;
        }else if (!t.problem().isEmpty()){
            state = tr_ui("Twitch: %1").arg(t.problem());
        }else if (!t.connected()){
            state = tr_ui("Connecting to the chat...");
        }else if (t.seats() == 0){
            state = tr_ui("Reads the chat. Choose at least one player for the chat.");
        }else{
            state = tr_ui("Reads the chat: viewers can type !join.");
        }
        why->setText(state);
        why->setVisible(!state.isEmpty());

        for (int seat = 0; seat < SEATS; seat++){
            seat_boxes[seat]->setVisible(seat_added(seat));
            const SeatTurn& turn = t.turns().seat(seat);
            QString line;
            switch (turn.phase){
            case TurnPhase::FREE:
                break;
            case TurnPhase::INVITING:
                line = tr_ui("Player %1: %2, the link is being whispered...").arg(seat + 2).arg(QString::fromStdString(turn.viewer.name));
                break;
            case TurnPhase::INVITED:
                line = tr_ui("Player %1: %2, joining (%3 s left)...").arg(seat + 2).arg(QString::fromStdString(turn.viewer.name))
                    .arg(std::max<int64_t>(0, (turn.ends_at - now) / 1000));
                break;
            case TurnPhase::PLAYING:{
                const int delay = seat_delay_ms(seat);
                line = tr_ui("Player %1: %2 plays, %3 left.").arg(seat + 2).arg(QString::fromStdString(turn.viewer.name))
                    .arg(QString::fromStdString(clock_text(turn.ends_at - now)));
                if (delay >= 0){
                    line += " " + tr_ui("Delay: %1 ms.").arg(delay);
                }
                break;
            }
            }
            players[seat]->setText(line);
            players[seat]->setVisible(!line.isEmpty());
            kicks[seat]->setVisible(!line.isEmpty());
        }

        QStringList names;
        for (const ChatViewer& viewer : t.turns().line()){
            names << QString::fromStdString(viewer.name);
        }
        waiting->setText(t.is_on()
            ? (names.isEmpty() ? tr_ui("Nobody is in line.") : tr_ui("In line: %1").arg(names.join(", ")))
            : QString());
        waiting->setVisible(t.is_on());

        //  The viewers to kick or let back in: the line, and who was kicked.
        if (!chosen->view()->isVisible()){
            QStringList want;
            QStringList labels;
            for (const ChatViewer& viewer : t.turns().line()){
                want << QString::fromStdString(viewer.login);
                labels << QString::fromStdString(viewer.name);
            }
            for (const std::string& login : t.turns().kicked()){
                want << QString::fromStdString(login);
                labels << tr_ui("%1 (kicked)").arg(QString::fromStdString(login));
            }
            QStringList have;
            for (int c = 0; c < chosen->count(); c++){
                have << chosen->itemData(c).toString();
            }
            if (have != want){
                const QString keep = chosen->currentData().toString();
                chosen->clear();
                for (qsizetype c = 0; c < want.size(); c++){
                    chosen->addItem(labels[c], want[c]);
                }
                chosen->setCurrentIndex(std::max(0, chosen->findData(keep)));
            }
        }
        const bool any = chosen->count() > 0;
        chosen->setVisible(any);
        const std::string login = chosen->currentData().toString().toStdString();
        const bool is_kicked = !login.empty() && t.turns().is_kicked(login);
        kick->setVisible(any && !is_kicked);
        forgive->setVisible(any && is_kicked);
    };
    QObject::connect(timer, &QTimer::timeout, frame, refresh);
    timer->start(500);
    refresh();
    return frame;
}



int run_chat_turns_self_check(QString& log){
    int failed = 0;
    const auto check = [&](bool ok, const std::string& what){
        if (!ok){
            failed++;
            log += QString("    FAILED: %1\n").arg(QString::fromStdString(what));
        }
    };
    const auto said = [](const std::vector<TurnAction>& actions, const std::string& words){
        for (const TurnAction& action : actions){
            if (action.kind == TurnAction::Kind::SAY && action.text.find(words) != std::string::npos){
                return true;
            }
        }
        return false;
    };
    const auto has = [](const std::vector<TurnAction>& actions, TurnAction::Kind kind, int seat){
        for (const TurnAction& action : actions){
            if (action.kind == kind && action.seat == seat){
                return true;
            }
        }
        return false;
    };
    const auto message = [](const std::string& login, const std::string& text){
        Twitch::ChatMessage m;
        m.login = login;
        m.name = login;
        m.text = text;
        return m;
    };

    ViewerTurns turns;
    TurnRules rules;
    rules.turn_minutes = 5;
    turns.set_rules(rules);
    turns.set_seats(1);         //  player 2 only
    bool open_now = true;
    bool connected = false;
    const auto is_free = [&](int seat){ return seat == 0 && open_now; };
    const auto is_connected = [&](int){ return connected; };

    check(turns.handle(message("misty", "hello"), "1", 0).empty(), "co-op chat: a plain line is no command");
    std::vector<TurnAction> out = turns.handle(message("misty", "!join"), "1", 0);
    check(turns.line().size() == 1 && said(out, "number 1 in line"), "co-op chat: !join puts the viewer in line");
    out = turns.handle(message("misty", "!JOIN"), "1", 0);
    check(turns.line().size() == 1 && said(out, "number 1 in line"), "co-op chat: !join twice keeps one place");
    turns.handle(message("brock", "!join"), "2", 0);
    turns.handle(message("ash", "!play"), "3", 0);
    check(turns.line().size() == 3, "co-op chat: three in line");
    check(turns.handle(message("nobody", "!join"), "", 0).empty() && turns.line().size() == 3, "co-op chat: no user id, nothing to whisper to");

    //  The turn of the first: the seat opens, the whisper goes out.
    out = turns.tick(1000, is_free, is_connected);
    check(has(out, TurnAction::Kind::INVITE, 0) && turns.seat(0).phase == TurnPhase::INVITING && turns.seat(0).viewer.login == "misty",
        "co-op chat: the first in line gets the free seat");
    check(!said(out, "trycloudflare") && !said(out, "code"), "co-op chat: nothing of the link in the chat");
    out = turns.whispered(0, true, false, 2000);
    check(turns.seat(0).phase == TurnPhase::INVITED && said(out, "in your whispers"), "co-op chat: whispered, the chat is told where to look");
    out = turns.tick(3000, is_free, is_connected);
    check(out.empty() && turns.seat(0).phase == TurnPhase::INVITED, "co-op chat: waiting for the viewer");
    connected = true;
    out = turns.tick(4000, is_free, is_connected);
    check(turns.seat(0).phase == TurnPhase::PLAYING && turns.seat(0).ends_at == 4000 + 5 * 60000 && said(out, "plays player 2"),
        "co-op chat: joined, the turn's clock runs");
    out = turns.handle(message("x", "!queue"), "9", 5000);
    check(said(out, "Playing: misty (player 2") && said(out, "In line: brock, ash"), "co-op chat: !queue shows who plays and waits");

    //  A short loss of the connection is fine, a long one ends the turn.
    connected = false;
    turns.tick(10000, is_free, is_connected);
    connected = true;
    turns.tick(20000, is_free, is_connected);
    check(turns.seat(0).phase == TurnPhase::PLAYING && turns.seat(0).lost_since == 0, "co-op chat: a short loss keeps the turn");

    //  The turn ends after its minutes; the next one gets it.
    out = turns.tick(4000 + 5 * 60000, is_free, is_connected);
    check(has(out, TurnAction::Kind::CLOSE, 0) && said(out, "your turn is over"), "co-op chat: the turn ends after its minutes");
    out = turns.tick(4000 + 5 * 60000 + 500, is_free, is_connected);
    check(has(out, TurnAction::Kind::INVITE, 0) && turns.seat(0).viewer.login == "brock", "co-op chat: the next one in line");

    //  The whisper is refused by the viewer: the turn goes on to the next.
    out = turns.whispered(0, false, true, 400000);
    check(has(out, TurnAction::Kind::CLOSE, 0) && turns.seat(0).phase == TurnPhase::FREE && said(out, "Allow whispers"),
        "co-op chat: no whisper to the viewer, the next one");
    //  The link could not be made: the viewer stays first, a pause.
    out = turns.tick(401000, is_free, is_connected);
    check(turns.seat(0).viewer.login == "ash", "co-op chat: ash's turn");
    out = turns.whispered(0, false, false, 402000);
    check(turns.line().size() == 1 && turns.line().front().login == "ash" && turns.seat(0).phase == TurnPhase::FREE,
        "co-op chat: the link failed, the viewer stays first");
    check(turns.tick(403000, is_free, is_connected).empty(), "co-op chat: a pause after a failure");

    //  Not joined in time.
    out = turns.tick(402000 + 61000, is_free, is_connected);
    turns.whispered(0, true, false, 463000);
    connected = false;
    out = turns.tick(463000 + 121000, is_free, is_connected);
    check(has(out, TurnAction::Kind::CLOSE, 0) && said(out, "did not join in time"), "co-op chat: not joined in time");

    //  The streamer takes the seat back.
    turns.handle(message("gary", "!join"), "4", 600000);
    turns.tick(600000, is_free, is_connected);
    open_now = false;
    out = turns.tick(601000, is_free, is_connected);
    check(has(out, TurnAction::Kind::CLOSE, 0) && said(out, "needs player 2 back"), "co-op chat: the streamer takes the seat back");
    open_now = true;

    //  Kick, ban and the moderators.
    turns.handle(message("erika", "!join"), "5", 700000);
    turns.handle(message("koga", "!join"), "6", 700000);
    out = turns.handle(message("koga", "!kick erika"), "6", 700000);
    check(out.empty() && turns.line().size() == 2, "co-op chat: !kick is for moderators");
    Twitch::ChatMessage mod = message("sabrina", "!kick @Erika");
    mod.moderator = true;
    out = turns.handle(mod, "7", 700000);
    check(turns.is_kicked("erika") && turns.line().size() == 1 && said(out, "no longer plays along"), "co-op chat: a moderator kicks");
    out = turns.handle(message("erika", "!join"), "5", 700000);
    check(turns.line().size() == 1 && said(out, "cannot play along"), "co-op chat: kicked, no way back in");
    turns.tick(700000, is_free, is_connected);
    check(turns.seat(0).viewer.login == "koga", "co-op chat: koga's turn");
    out = turns.banned("Koga");
    check(has(out, TurnAction::Kind::CLOSE, 0) && turns.is_kicked("koga") && turns.seat(0).phase == TurnPhase::FREE,
        "co-op chat: a ban in the chat ends the turn");
    turns.forgive("erika");
    out = turns.handle(message("erika", "!join"), "5", 800000);
    check(turns.line().size() == 1, "co-op chat: let back in");
    out = turns.handle(message("erika", "!leave"), "5", 800000);
    check(turns.line().empty() && said(out, "left the line"), "co-op chat: !leave");

    //  Subscribers only.
    rules.members_only = true;
    turns.set_rules(rules);
    out = turns.handle(message("lance", "!join"), "8", 900000);
    check(turns.line().empty() && said(out, "subscribers"), "co-op chat: only subscribers when chosen");
    Twitch::ChatMessage sub = message("lance", "!join");
    sub.subscriber = true;
    turns.handle(sub, "8", 900000);
    check(turns.line().size() == 1, "co-op chat: a subscriber joins");

    //  Off: all ends.
    turns.tick(900000, is_free, is_connected);
    out = turns.stop();
    check(has(out, TurnAction::Kind::CLOSE, 0) && turns.line().empty() && turns.seat(0).phase == TurnPhase::FREE,
        "co-op chat: off ends every turn");

    //  The whisper and the help.
    const std::string whisper = turn_whisper("aiplaysall", 2, "https://a-b.trycloudflare.com", "ABCDE-FGHJK", rules);
    check(whisper.find("https://a-b.trycloudflare.com") != std::string::npos && whisper.find("ABCDE-FGHJK") != std::string::npos &&
        whisper.find("works once") != std::string::npos && whisper.size() <= 500, "co-op chat: the whisper has the link and the code");
    check(coop_help(rules).size() <= 480 && coop_help(rules).find("!join") != std::string::npos, "co-op chat: !coop explains it");
    return failed;
}



}
}
}
