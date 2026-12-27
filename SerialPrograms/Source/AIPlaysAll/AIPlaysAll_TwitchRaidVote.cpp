/*  AIPlaysAll Twitch: the chat chooses the next raid
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cctype>
#include <chrono>
#include <mutex>        //  std::lock_guard, std::unique_lock
#include <vector>
#include "Common/Cpp/Color.h"
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Concurrency/AsyncTask.h"
#include "Common/Cpp/Concurrency/ConditionVariable.h"
#include "Common/Cpp/Concurrency/Mutex.h"
#include "Common/Cpp/Logging/AbstractLogger.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/Tools/GlobalThreadPools.h"
#include "AIPlaysAll_TwitchIrc.h"
#include "AIPlaysAll_TwitchStream.h"
#include "AIPlaysAll_TwitchRaidVote.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace Twitch{


namespace{

//  !dens is answered at most this often.
const int64_t LIST_EVERY_MS = 15 * 1000;
//  Twitch lets an account say 20 lines in 30 seconds.
const int64_t SAY_EVERY_MS = 2000;
//  The votes of more viewers than this are not counted. (Memory, not a rule.)
const size_t MAX_VOTERS = 100000;

//  The name of a channel or an account, as in the panel Twitch.
std::string account_name(const std::string& text){
    std::string out;
    for (char c : text){
        if (c != ' ' && c != '#' && c != '\t'){
            out += (char)std::tolower((unsigned char)c);
        }
    }
    return out;
}

}



RaidVotes::RaidVotes(size_t lines)
    : m_lines(lines)
{}

RaidVotes::Command RaidVotes::parse(const std::string& text, size_t& choice){
    choice = 0;
    std::string word;
    size_t c = 0;
    while (c < text.size() && text[c] == ' '){
        c++;
    }
    while (c < text.size() && text[c] != ' ' && !std::isdigit((unsigned char)text[c])){
        word += (char)std::tolower((unsigned char)text[c]);
        c++;
    }
    if (word == "!dens"){
        return Command::LIST;
    }
    if (word != "!den"){
        return Command::NONE;
    }
    while (c < text.size() && text[c] == ' '){
        c++;
    }
    size_t digits = 0;
    while (c < text.size() && std::isdigit((unsigned char)text[c])){
        if (digits++ >= 3){
            return Command::NONE;
        }
        choice = choice * 10 + (size_t)(text[c] - '0');
        c++;
    }
    if (digits == 0){
        return Command::LIST;
    }
    //  "!den 2nd", "!den 2.5"
    if (c < text.size() && text[c] != ' '){
        return Command::NONE;
    }
    return Command::VOTE;
}

bool RaidVotes::handle(const IrcLine& line){
    if (line.command == "CLEARCHAT"){
        //  A ban or a timeout: the vote of that viewer is gone.
        if (line.params.size() >= 2){
            m_votes.erase(account_name(line.params[1]));
        }
        return false;
    }
    ChatMessage message;
    if (!chat_message_of(line, message)){
        return false;
    }
    size_t choice = 0;
    switch (parse(message.text, choice)){
    case Command::NONE:
        return false;
    case Command::LIST:
        return true;
    case Command::VOTE:
        break;
    }
    if (choice >= 1 && choice <= m_lines && (m_votes.size() < MAX_VOTERS || m_votes.count(message.login) != 0)){
        m_votes[message.login] = choice - 1;
    }
    return false;
}

std::optional<RaidVotes::Winner> RaidVotes::take(size_t next){
    std::vector<size_t> counts(m_lines, 0);
    for (const auto& vote : m_votes){
        counts[vote.second]++;
    }
    m_votes.clear();
    Winner winner;
    for (size_t c = 0; c < m_lines; c++){
        const size_t line = (next + c) % m_lines;
        if (counts[line] > winner.votes){
            winner.line = line;
            winner.votes = counts[line];
        }
    }
    if (winner.votes == 0){
        return std::nullopt;
    }
    return winner;
}



RaidOrder::RaidOrder(size_t lines, size_t ahead)
    : m_lines(lines)
    , m_ahead(ahead)
{
    if (lines == 0){
        throw InternalProgramError(nullptr, PA_CURRENT_FUNCTION, "RaidOrder without lines.");
    }
}
size_t RaidOrder::plan(RaidVotes& votes, size_t& count){
    size_t line = m_next;
    count = 0;
    if (std::optional<RaidVotes::Winner> winner = votes.take(m_next)){
        line = winner->line;
        count = winner->votes;
    }
    if (line == m_next){
        m_next = (m_next + 1) % m_lines;
    }
    return line;
}
RaidOrder::Raid RaidOrder::next(RaidVotes& votes){
    Raid raid;
    //  (The first time there is more than one to plan.)
    while (m_planned.size() <= m_ahead){
        m_planned.push_back(plan(votes, raid.votes));
    }
    raid.line = m_planned.front();
    raid.planned = m_planned.back();
    m_planned.pop_front();
    return raid;
}


std::string raid_vote_text(const RaidOrder::Raid& raid, size_t lines, size_t ahead){
    std::string votes;
    if (raid.votes > 0){
        votes = " (" + std::to_string(raid.votes) + (raid.votes == 1 ? " vote)" : " votes)");
    }
    std::string text = "Now hosting den " + std::to_string(raid.line + 1);
    if (ahead == 0){
        text += votes + ". Vote for the next one: ";
    }else if (ahead == 1){
        text += ", next is den " + std::to_string(raid.planned + 1) + votes + ". Vote for the one after that: ";
    }else{
        text += ". Den " + std::to_string(raid.planned + 1) + votes + " comes " + std::to_string(ahead) +
            " raids later. Vote for the one after that: ";
    }
    text += "!den 1 to !den " + std::to_string(lines) + ". !dens tells what they are.";
    return text;
}
std::string raid_list_text(const std::string& names, size_t lines){
    std::string text;
    for (char c : names){
        text += c == '\r' || c == '\n' ? ' ' : c;
    }
    text = cut_utf8(text, 380);
    if (!text.empty()){
        text += " | ";
    }
    return text + "Vote for a coming raid: !den 1 to !den " + std::to_string(lines) + ".";
}



RaidVoteOption::RaidVoteOption()
    : GroupOption(
        "Let the Twitch Chat Choose the Next Den (experimental)",
        LockMode::LOCK_WHILE_RUNNING,
        GroupOption::EnableMode::DEFAULT_DISABLED
    )
    , TEXT(
        "Viewers type <b>!den 2</b> to vote for line 2 of the game list above. The line with the most votes gets "
        "its turn. Without votes the program follows the list. Viewers can only choose a line of your list. "
        "They cannot press a button or change a setting, and they never get the raid code from the program.<br>"
        "The votes are for the first raid that is not planned yet. With a Forward Friend Accept of 1 that is the "
        "raid after the next one.<br>"
        "Fill in your channel in the panel Twitch first. To tell the chat which den is next, the program also "
        "needs the login and \"Answer in the chat\" there."
    )
    , DENS(
        false,
        "<b>What !dens Answers:</b><br>Tell your viewers what each line of the game list is. Do not put a raid code here.",
        LockMode::LOCK_WHILE_RUNNING,
        "",
        "1 = Gengar, 2 = Snorlax, 3 = Ditto"
    )
{
    PA_ADD_STATIC(TEXT);
    PA_ADD_OPTION(DENS);
}



struct RaidVoteChat::Data{
    Logger& m_logger;
    const std::string m_channel;
    const std::string m_account;
    const std::string m_dens;
    const size_t m_lines;
    const size_t m_ahead;
    const bool m_answer;

    Mutex m_lock;
    ConditionVariable m_cv;
    bool m_stopping = false;
    RaidVotes m_votes;
    RaidOrder m_order;
    std::deque<std::string> m_to_say;
    int64_t m_listed_at = 0;

    AsyncTask m_task;       //  Last: it uses the rest.

    Data(Logger& logger, const RaidVoteOption& option, const TwitchStreamOption& settings, size_t lines, size_t ahead)
        : m_logger(logger)
        , m_channel(account_name(settings.CHANNEL))
        , m_account(account_name(settings.ACCOUNT).empty() ? m_channel : account_name(settings.ACCOUNT))
        , m_dens(option.DENS)
        , m_lines(lines)
        , m_ahead(ahead)
        , m_answer(settings.ANSWER)
        , m_votes(lines)
        , m_order(lines, ahead)
    {
        if (m_channel.empty()){
            throw UserSetupError(
                m_logger,
                "The Twitch chat cannot choose the next den: fill in your channel in the panel Twitch first."
            );
        }
    }

    //  With the lock.
    void say(const std::string& text){
        if (!m_answer){
            return;
        }
        while (m_to_say.size() >= 4){
            m_to_say.pop_front();
        }
        m_to_say.push_back(cut_utf8(text, 450));
    }

    void handle_line(const std::string& raw, IrcConnection& connection, bool can_answer){
        IrcLine line;
        if (!parse_irc_line(raw, line)){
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
        std::lock_guard<Mutex> lg(m_lock);
        const bool asked = m_votes.handle(line);
        const int64_t now = irc_now_ms();
        if (asked && can_answer && (m_listed_at == 0 || now - m_listed_at >= LIST_EVERY_MS)){
            m_listed_at = now;
            say(raid_list_text(m_dens, m_lines));
        }
    }

    //  False: the program stops.
    bool wait(int64_t ms){
        std::unique_lock<Mutex> lg(m_lock);
        m_cv.wait_for(lg, std::chrono::milliseconds(ms), [this]{ return m_stopping; });
        return !m_stopping;
    }

    void run(){
        IrcConnection connection;
        int64_t wait_after_failure = 5000;
        int64_t refreshed_at = 0;
        int64_t heard_at = 0;
        int64_t said_at = 0;
        bool pinged = false;
        bool can_answer = false;
        while (wait(0)){
            const int64_t now = irc_now_ms();
            if (!connection.is_open()){
                //  A token of "Log in with Twitch" lasts about 4 hours.
                std::string error;
                if (refreshed_at == 0 || now - refreshed_at > 60 * 60 * 1000){
                    refreshed_at = now;
                    if (!refresh_twitch_token(false, error)){
                        twitch_debug().add("Raid host: " + error, true);
                    }
                }
                std::string token = twitch_token();
                if (token.rfind("oauth:", 0) == 0){
                    token = token.substr(6);
                }
                //  Without a token the chat is only read.
                if (connection.open(m_channel, m_account, token, error)){
                    can_answer = !token.empty();
                    wait_after_failure = 5000;
                    heard_at = irc_now_ms();
                    pinged = false;
                    m_logger.log("Twitch: reading the votes for the next den in the chat of #" + m_channel + ".", COLOR_BLUE);
                    twitch_debug().add("Raid host: reads the chat of #" + m_channel + " for !den.");
                    continue;
                }
                m_logger.log("Twitch: " + error + " The dens follow the list until the chat can be read.", COLOR_ORANGE);
                twitch_debug().add("Raid host: " + error + " Trying again in " + std::to_string(wait_after_failure / 1000) + " s.", true);
                if (!wait(wait_after_failure)){
                    break;
                }
                wait_after_failure = std::min<int64_t>(wait_after_failure * 2, 120000);
                continue;
            }

            std::vector<std::string> lines;
            if (!connection.read(200, lines)){
                connection.close();
                continue;
            }
            //  Twitch sends a PING about every 5 minutes.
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
                handle_line(line, connection, can_answer);
            }

            std::string to_say;
            if (now - said_at >= SAY_EVERY_MS){
                std::lock_guard<Mutex> lg(m_lock);
                if (!m_to_say.empty()){
                    to_say = m_to_say.front();
                    m_to_say.pop_front();
                }
            }
            if (!to_say.empty() && can_answer && connection.is_open()){
                connection.send("PRIVMSG #" + m_channel + " :" + to_say);
                said_at = now;
            }
        }
        connection.close();
    }
};

RaidVoteChat::RaidVoteChat(Logger& logger, const RaidVoteOption& option, size_t lines, size_t ahead)
    : m_data(std::make_unique<Data>(logger, option, global_twitch_settings(), lines, ahead))
{
    m_data->m_task = GlobalThreadPools::unlimited_normal().dispatch_now_blocking([data = m_data.get()]{
        data->run();
    });
}
RaidVoteChat::~RaidVoteChat(){
    {
        std::lock_guard<Mutex> lg(m_data->m_lock);
        m_data->m_stopping = true;
    }
    m_data->m_cv.notify_all();
    m_data->m_task.wait_and_ignore_exceptions();
}
RaidOrder::Raid RaidVoteChat::next(){
    std::lock_guard<Mutex> lg(m_data->m_lock);
    const RaidOrder::Raid raid = m_data->m_order.next(m_data->m_votes);
    if (raid.votes > 0){
        m_data->m_logger.log(
            "Twitch: the chat chose line " + std::to_string(raid.planned + 1) + " of the game list. Votes: " +
            std::to_string(raid.votes),
            COLOR_BLUE
        );
    }
    //  (What was not said yet is about an earlier raid.)
    m_data->m_to_say.clear();
    m_data->say(raid_vote_text(raid, m_data->m_lines, m_data->m_ahead));
    return raid;
}



namespace{


std::string chat_line(const std::string& login, const std::string& text){
    return
        "@badge-info=;badges=;display-name=" + login + ";mod=0;user-id=1 :" +
        login + "!" + login + "@" + login + ".tmi.twitch.tv PRIVMSG #host :" + text;
}

std::string raid_vote_failures(){
    //  The commands.
    struct Text{
        const char* text;
        RaidVotes::Command command;
        size_t choice;
    };
    using Command = RaidVotes::Command;
    const Text TEXTS[] = {
        {"!den 2",              Command::VOTE,  2},
        {"!DEN 2",              Command::VOTE,  2},
        {"!den2",               Command::VOTE,  2},
        {"  !den   12  please", Command::VOTE,  12},
        {"!den 2 \xf3\xa0\x80\x80", Command::VOTE, 2},   //  What some chat programs put behind a line.
        {"!den 0",              Command::VOTE,  0},
        {"!den",                Command::LIST,  0},
        {"!dens",               Command::LIST,  0},
        {"!den please",         Command::LIST,  0},
        {"!den 2.5",            Command::NONE,  0},
        {"!den 99999999999999999999", Command::NONE, 0},
        {"!dense 2",            Command::NONE,  0},
        {"!detour 2",           Command::NONE,  0},
        {"!2",                  Command::NONE,  0},
        {"den 2",               Command::NONE,  0},
        {"press A",             Command::NONE,  0},
        {"",                    Command::NONE,  0},
        {" ",                   Command::NONE,  0},
    };
    for (const Text& item : TEXTS){
        size_t choice = 0;
        const Command command = RaidVotes::parse(item.text, choice);
        if (command != item.command || (command == Command::VOTE && choice != item.choice)){
            return std::string("command: ") + item.text;
        }
    }

    auto send = [](RaidVotes& votes, const std::string& raw){
        IrcLine line;
        return parse_irc_line(raw, line) && votes.handle(line);
    };

    //  The votes.
    {
        RaidVotes votes(4);
        if (votes.take(0)){
            return "a winner without votes";
        }
        send(votes, chat_line("anna", "!den 3"));
        send(votes, chat_line("bram", "!den 2"));
        send(votes, chat_line("cato", "!den 2"));
        send(votes, chat_line("dirk", "!den 5"));     //  There is no line 5.
        send(votes, chat_line("dirk", "!den 0"));
        for (size_t c = 0; c < 10; c++){
            send(votes, chat_line("anna", "!den 3"));   //  One vote each.
        }
        std::optional<RaidVotes::Winner> winner = votes.take(0);
        if (!winner || winner->line != 1 || winner->votes != 2){
            return "the most votes";
        }
        if (votes.take(0)){
            return "the votes were not cleared";
        }
        //  The last vote of a viewer counts.
        send(votes, chat_line("anna", "!den 1"));
        send(votes, chat_line("anna", "!den 4"));
        winner = votes.take(0);
        if (!winner || winner->line != 3 || winner->votes != 1){
            return "the last vote of a viewer";
        }
        //  The same votes: the first in the order of the table from "next" on.
        send(votes, chat_line("anna", "!den 1"));
        send(votes, chat_line("bram", "!den 4"));
        winner = votes.take(2);
        if (!winner || winner->line != 3){
            return "the same votes";
        }
        //  A viewer who gets a timeout or a ban.
        send(votes, chat_line("anna", "!den 1"));
        send(votes, "@ban-duration=600 :tmi.twitch.tv CLEARCHAT #host :anna");
        if (votes.take(0)){
            return "the vote of a banned viewer";
        }
        //  The whole chat was cleared: nobody was banned.
        send(votes, chat_line("anna", "!den 1"));
        send(votes, ":tmi.twitch.tv CLEARCHAT #host");
        if (!votes.take(0)){
            return "the votes after the chat was cleared";
        }
        if (!send(votes, chat_line("anna", "!dens")) || send(votes, chat_line("anna", "!den 1"))){
            return "who asks for the list";
        }
    }

    //  The order without votes is that of the table, however far the program looks ahead.
    for (size_t lines = 1; lines <= 5; lines++){
        for (size_t ahead = 0; ahead <= 6; ahead++){
            RaidVotes votes(lines);
            RaidOrder order(lines, ahead);
            for (size_t c = 0; c < 20; c++){
                const RaidOrder::Raid raid = order.next(votes);
                if (raid.line != c % lines || raid.planned != (c + ahead) % lines || raid.votes != 0){
                    return "the order without votes";
                }
            }
        }
    }

    //  A raid that was planned is the one that is hosted "ahead" raids later, and a
    //  vote does not make the table lose its place.
    for (size_t ahead = 0; ahead <= 3; ahead++){
        RaidVotes votes(4);
        RaidOrder order(4, ahead);
        std::vector<size_t> planned;
        std::vector<size_t> hosted;
        const size_t VOTES[] = {0, 0, 0, 0, 3, 0, 0, 4, 4, 0, 0, 0};      //  From 1. (0: none)
        for (size_t vote : VOTES){
            if (vote > 0){
                send(votes, chat_line("anna", "!den " + std::to_string(vote)));
            }
            const RaidOrder::Raid raid = order.next(votes);
            if (planned.empty()){
                for (size_t c = 0; c < ahead; c++){
                    planned.push_back(c);
                }
            }
            planned.push_back(raid.planned);
            hosted.push_back(raid.line);
            if (vote > 0 && (raid.planned != vote - 1 || raid.votes != 1)){
                return "the vote of the chat";
            }
        }
        for (size_t c = 0; c < hosted.size(); c++){
            if (hosted[c] != planned[c]){
                return "a raid that was not the planned one";
            }
        }
    }
    {
        //  1 2, the chat takes 2 (again), then 3 4 1.
        RaidVotes votes(4);
        RaidOrder order(4, 0);
        std::string hosted;
        for (size_t c = 0; c < 6; c++){
            if (c == 2){
                send(votes, chat_line("anna", "!den 2"));
            }
            hosted += std::to_string(order.next(votes).line + 1);
        }
        if (hosted != "122341"){
            return "the order after a vote: " + hosted;
        }
    }

    //  What the chat is told.
    RaidOrder::Raid raid;
    raid.line = 0;
    raid.planned = 2;
    raid.votes = 5;
    if (raid_vote_text(raid, 4, 1) !=
        "Now hosting den 1, next is den 3 (5 votes). Vote for the one after that: !den 1 to !den 4. !dens tells what they are."
    ){
        return "the text of a raid: " + raid_vote_text(raid, 4, 1);
    }
    if (raid_list_text("1 = Gengar\n2 = Ditto", 2) != "1 = Gengar 2 = Ditto | Vote for a coming raid: !den 1 to !den 2."){
        return "the text of !dens";
    }
    if (raid_list_text(std::string(1000, 'x'), 2).size() > 450){
        return "the length of !dens";
    }
    return "";
}


class Test_TwitchRaidVote : public UnitTest{
public:
    Test_TwitchRaidVote()
        : UnitTest("AIPlaysAll::TwitchRaidVote - the votes for the next den")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        const std::string failure = raid_vote_failures();
        if (failure.empty()){
            return true;
        }
        return failure;
    }
};


}


void add_tests_TwitchRaidVote(UnitTestDatabase& database){
    database.add<Test_TwitchRaidVote>();
}


}
}
}
