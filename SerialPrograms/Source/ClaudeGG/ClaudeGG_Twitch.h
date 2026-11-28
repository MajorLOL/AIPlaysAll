/*  Claude GG Twitch: what the chat may do
 *
 *  Part of Claude GG, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  A stream that plays a game by a program that already plays it by itself
 *  (an auto play: AutoStory of FireRed/LeafGreen, the Pokemon GO bot), and
 *  whose chat may ask for something else now and then: "catch that shiny",
 *  "go into the house". The chat proposes, the chat votes, and the winner is
 *  played by Claude (Claude Plays) for at most 10 minutes. After that the
 *  program always goes back to its own path, which costs no tokens.
 *
 *  This file is the part without Qt and without a connection, so that it can
 *  be tested on its own:
 *
 *    - The lines of Twitch's chat (IRC with Twitch's tags) and who wrote them.
 *    - The commands: !detour <idea> (or !deviate, !afwijk), !1 !2 !3 to vote, !no
 *      (or !nee, !veto) for a moderator to strike a proposal or end the
 *      deviation, !status, !help (or !how: what the stream is, for the chat).
 *    - The filter on a proposal: length, links, words of the streamer's own
 *      list, spam, and what is not about playing the game.
 *    - The vote: the first proposal opens it, others join it (at most 3),
 *      it closes after a minute, most votes wins. A cooldown per viewer and
 *      one between two deviations.
 *    - The clock of a deviation, never longer than 10 minutes.
 *    - The status that the overlay for OBS shows.
 *
 *  Times are milliseconds on a steady clock, given by the caller.
 *
 */

#ifndef PokemonAutomation_ClaudeGG_Twitch_H
#define PokemonAutomation_ClaudeGG_Twitch_H

#include <stdint.h>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace PokemonAutomation{
class UnitTestDatabase;
namespace ClaudeGG{
namespace Twitch{


//  The hard limit of a deviation: 10 minutes. No setting goes beyond it.
constexpr int64_t MAX_DEVIATION_MS = 10 * 60 * 1000;


//  A line of Twitch's chat: "@tags :prefix COMMAND param param :trailing".
struct IrcLine{
    std::map<std::string, std::string> tags;    //  unescaped
    std::string prefix;
    std::string command;
    std::vector<std::string> params;            //  the trailing one last
};
//  False for an empty line or one without a command.
bool parse_irc_line(const std::string& line, IrcLine& out);
//  "\s" is a space, "\:" a ";", and so on.
std::string unescape_tag_value(const std::string& value);


//  A message in the chat, and who wrote it.
struct ChatMessage{
    std::string login;          //  lower case, as Twitch knows the account
    std::string name;           //  as it is shown
    std::string text;
    bool broadcaster = false;
    bool moderator = false;
    bool vip = false;
    bool subscriber = false;

    //  The streamer and the moderators.
    bool can_moderate() const{ return broadcaster || moderator; }
};
//  False if the line is not a message in a channel (PRIVMSG).
bool chat_message_of(const IrcLine& line, ChatMessage& out);


enum class CommandKind{
    NONE,       //  not a command of this program
    PROPOSE,    //  !detour <idea>, !deviate <idea>, !afwijk <idea>
    VOTE,       //  !1 ... !9
    VETO,       //  !no [n], !nee [n], !veto [n]: moderators only
    STATUS,     //  !status
    ALARM_GO,   //  !go (go for it) during a shiny alarm
    ALARM_IGNORE,   //  !ignore (or !skip) during a shiny alarm
    MYSTERY,    //  !mystery (or !box): moderators only
    HELP,       //  !help, !how, !uitleg
};
struct Command{
    CommandKind kind = CommandKind::NONE;
    std::string text;           //  the idea of PROPOSE
    int choice = 0;             //  1-9 for VOTE, VETO (0: the whole vote, or the deviation)
};
Command parse_command(const std::string& text);


//  What a proposal may not be.
struct FilterRules{
    size_t min_length = 4;
    size_t max_length = 120;
    //  The streamer's own words (lower case is enough: case is ignored). A
    //  proposal with one of them in it is refused.
    std::vector<std::string> blocked_words;
};
enum class Rejection{
    NONE,
    TOO_SHORT,
    TOO_LONG,
    LINK,
    BLOCKED_WORD,
    SPAM,           //  mostly the same letter, mostly capitals, hardly a letter
    OUTSIDE_GAME,   //  about the program, Claude, the chat or the console, not the game
};
Rejection check_proposal(const std::string& text, const FilterRules& rules);
//  What !help says in the chat.
extern const char* const HELP_TEXT;
//  For the chat, in a few words.
const char* rejection_text(Rejection rejection);
//  The words of a comma-separated list, trimmed and in lower case.
std::vector<std::string> word_list(const std::string& text);
//  The ideas of a list separated by ";", trimmed (case kept).
std::vector<std::string> idea_list(const std::string& text);


//  The vote.
struct PollRules{
    int64_t vote_ms = 60 * 1000;
    size_t max_choices = 3;
    //  How long a viewer waits after a proposal before the next one.
    int64_t viewer_cooldown_ms = 5 * 60 * 1000;
    //  How long after a deviation before the chat can propose again.
    int64_t stream_cooldown_ms = 10 * 60 * 1000;
    FilterRules filter;
    //  The mystery box: detours the streamer wrote down, one of which a
    //  moderator can start at random with !mystery (no vote, no cooldown).
    std::vector<std::string> mystery_box;
};

struct Choice{
    std::string idea;
    std::string by;             //  the name of who proposed it
    size_t votes = 0;
};

enum class Phase{
    AUTO_PLAY,      //  the program plays its own path; proposals are welcome
    COOLDOWN,       //  the same, but the chat waits before it may propose
    VOTING,
    DEVIATION,      //  Claude plays the winner
    RETURNING,      //  back to the path (the save is loaded, say)
};
const char* phase_name(Phase phase);

//  What the program has to do after a message or a tick.
struct PollEvent{
    //  For the chat (empty: say nothing).
    std::string reply;
    //  The vote is over and this won: play it.
    std::optional<Choice> winner;
    //  A moderator ended the deviation that is playing.
    bool stop_deviation = false;
    //  The shiny alarm is over: true for "go for it" (also at a tie, and
    //  when nobody voted: what the program would do by itself).
    std::optional<bool> alarm_go;
};

class Poll{
public:
    explicit Poll(PollRules rules);

    const PollRules& rules() const{ return m_rules; }
    Phase phase(int64_t now) const;
    const std::vector<Choice>& choices() const{ return m_choices; }
    //  When the vote closes (VOTING), or the chat may propose again (COOLDOWN).
    int64_t vote_ends() const{ return m_vote_end; }
    int64_t cooldown_ends() const{ return m_cooldown_end; }

    PollEvent handle(const ChatMessage& message, int64_t now);
    //  Closes the vote when its time is up.
    PollEvent tick(int64_t now);

    //  The shiny alarm: something special is on the screen ("what"), and
    //  the chat has "ms" to vote !go or !ignore. Its end comes from tick().
    void open_alarm(const std::string& what, int64_t now, int64_t ms);
    bool alarm_open() const{ return m_alarm; }
    const std::string& alarm_what() const{ return m_alarm_what; }
    int64_t alarm_ends() const{ return m_alarm_end; }
    size_t alarm_go_votes() const;
    size_t alarm_ignore_votes() const;

    //  What the program tells the poll. (The winner of a vote makes the
    //  phase DEVIATION at once: the program starts it at the next safe
    //  moment of its path.)
    void returning();
    void deviation_ended(int64_t now);

private:
    PollEvent propose(const ChatMessage& message, const std::string& idea, int64_t now);
    void vote(const std::string& login, size_t index);

private:
    PollRules m_rules;
    bool m_voting = false;
    bool m_deviation = false;
    bool m_returning = false;
    int64_t m_vote_end = 0;
    int64_t m_cooldown_end = 0;
    std::vector<Choice> m_choices;
    std::map<std::string, size_t> m_votes;          //  login -> index of the choice
    std::map<std::string, int64_t> m_proposed_at;   //  login -> when
    bool m_alarm = false;
    std::string m_alarm_what;
    int64_t m_alarm_end = 0;
    std::map<std::string, bool> m_alarm_votes;      //  login -> go
    uint64_t m_mystery_draws = 0;
};


//  The clock of a deviation.
class DeviationClock{
public:
    //  "limit_ms" above MAX_DEVIATION_MS is MAX_DEVIATION_MS; 0 or less too.
    void start(int64_t now, int64_t limit_ms);
    void stop(){ m_running = false; }

    bool running() const{ return m_running; }
    int64_t limit_ms() const{ return m_limit; }
    int64_t remaining_ms(int64_t now) const;
    bool expired(int64_t now) const{ return m_running && remaining_ms(now) == 0; }

private:
    bool m_running = false;
    int64_t m_start = 0;
    int64_t m_limit = MAX_DEVIATION_MS;
};
//  "9:59"
std::string clock_text(int64_t ms);

//  The speedrun mode: a detour that is done early leaves its spare time to
//  the next one. The next one's limit is "base_ms" and the bank, never
//  above MAX_DEVIATION_MS.
int64_t detour_limit(int64_t base_ms, int64_t bank_ms);
//  The bank after a detour with "limit_ms" that took "used_ms": its spare
//  time if it was done, nothing if not; at most what fits under the limit.
int64_t next_bank(int64_t base_ms, int64_t limit_ms, int64_t used_ms, bool reached);


//  What the overlay shows.
struct StreamStatus{
    Phase phase = Phase::AUTO_PLAY;
    std::string game;               //  "Pokemon FireRed: AutoStory"
    std::string deviation;          //  the idea that is played
    std::string deviation_by;
    int64_t remaining_ms = 0;       //  of the deviation, or of the vote
    int64_t cooldown_ms = 0;
    std::vector<Choice> choices;
    std::string note;               //  a line from the program ("Back on the path.")
    //  Claude's inner voice: what it last said during the detour, in a line.
    std::string thought;
    //  The shiny alarm, while it is open.
    bool alarm = false;
    std::string alarm_what;
    int64_t alarm_ms = 0;
    size_t alarm_go = 0;
    size_t alarm_ignore = 0;
};
StreamStatus status_of(
    const Poll& poll, const DeviationClock& clock, int64_t now,
    const std::string& game, const std::string& deviation, const std::string& deviation_by
);
//  For the overlay page: {"phase":"voting","game":...}.
std::string status_json(const StreamStatus& status);
//  For a text source of OBS: a few lines.
std::string status_text(const StreamStatus& status);
//  "\"" -> "\\\"", control characters as \u00XX.
std::string json_escaped(const std::string& text);


//  The hall of fame: every detour that was played, the best and the worst.
struct DetourRecord{
    std::string idea;
    std::string by;
    size_t votes = 0;
    bool reached = false;       //  Claude said it was done
    bool timed_out = false;     //  the time ran out
    bool stopped = false;       //  a moderator ended it
    int64_t used_ms = 0;
    int64_t when = 0;           //  seconds since 1970
};
//  The best: reached, the fastest first (more votes first at the same time).
//  The worst: not reached, the ones the chat wanted most first, a detour that
//  ran out of time before one a moderator ended. At most "count" each.
std::vector<DetourRecord> best_detours(const std::vector<DetourRecord>& records, size_t count);
std::vector<DetourRecord> worst_detours(const std::vector<DetourRecord>& records, size_t count);
//  {"detours":12,"best":[...],"worst":[...]} for the page of the hall.
std::string hall_json(const std::vector<DetourRecord>& records, size_t count);


//  The checks of this file: empty if all is well, else a line for each that
//  failed. (Also the unit test "ClaudeGG::Twitch".)
std::string twitch_test_failures();
void add_tests_Twitch(UnitTestDatabase& database);


}
}
}
#endif
