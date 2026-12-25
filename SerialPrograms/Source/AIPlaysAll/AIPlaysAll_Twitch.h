/*  AIPlaysAll Twitch: what the chat may do
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  A stream that plays a game by a program that already plays it by itself
 *  (an auto play: AutoStory of FireRed/LeafGreen, the Pokemon GO bot), and
 *  whose chat may ask for something else now and then: "catch that shiny",
 *  "go into the house". The chat proposes, the chat votes, and the winner is
 *  played by Claude (AI Plays) for at most 10 minutes. After that the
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
 *    - The status that the overlay of the stream shows.
 *
 *  Times are milliseconds on a steady clock, given by the caller.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_Twitch_H
#define PokemonAutomation_AIPlaysAll_Twitch_H

#include <stdint.h>
#include <map>
#include <optional>
#include <string>
#include <vector>
#include "Assistant/Assistant_Place.h"

namespace PokemonAutomation{
class UnitTestDatabase;
namespace AIPlaysAll{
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

//  At most "max_bytes" of "text", cut between two letters (never in the
//  middle of one in UTF-8), with "..." at the end when it was cut. Twitch
//  drops a line that is not valid UTF-8.
std::string cut_utf8(const std::string& text, size_t max_bytes);
//  What Twitch's "msg-id" of a NOTICE means for the stream, in a sentence
//  (empty when it is nothing to explain): "msg_followersonly" -> "The chat
//  is in followers-only mode: ...".
std::string notice_explained(const std::string& msg_id);


enum class CommandKind{
    NONE,       //  not a command of this program
    PROPOSE,    //  !detour <idea>, !deviate <idea>, !afwijk <idea>
    VOTE,       //  !1 ... !9
    VETO,       //  !no [n], !nee [n], !veto [n]: moderators only
    STATUS,     //  !status
    ALARM_GO,   //  !go (go for it) during a shiny alarm
    ALARM_IGNORE,   //  !ignore (or !skip) during a shiny alarm
    MYSTERY,    //  !mystery (or !box): moderators only
    COINS,      //  !coins: how many chaos coins the viewer has
    BET,        //  !bet yes 20, !bet no 20: during the first minutes of a detour
    HELP,       //  !help, !how, !uitleg
    PRIVACY,    //  !privacy: what the stream keeps of a viewer
    RULES,      //  !rules, !regels, !forbidden: what a detour may not ask
    FORGET,     //  !forgetme, !vergeetmij: the viewer's coins and name are removed
};
struct Command{
    CommandKind kind = CommandKind::NONE;
    std::string text;           //  the idea of PROPOSE
    int choice = 0;             //  1-9 for VOTE, VETO (0: the whole vote, or the deviation)
    int minutes = 0;            //  PROPOSE: "!detour 3 <idea>" (0: not said)
    bool yes = false;           //  BET: that Claude makes it in time
    int64_t amount = 0;         //  BET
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
    FORBIDDEN,      //  something Claude may not do in the game: release, buy, sell, trade...
    SAVE,           //  saving: the program saves by itself, and a detour is loaded away after it
};
Rejection check_proposal(const std::string& text, const FilterRules& rules);
//  Only what a detour may never ask (SAVE, OUTSIDE_GAME, FORBIDDEN), as
//  check_proposal() reads it: also for a vote's winner, and once more just
//  before Claude is asked, so a forbidden idea costs no tokens.
Rejection rule_rejection(const std::string& idea);
//  What !help says in the chat.
extern const char* const HELP_TEXT;
//  The second line of !help, when chaos coins are on.
extern const char* const HELP_COINS_TEXT;
//  What !privacy says in the chat: also where the ideas of the chat go.
std::string privacy_text(Assistant::AiPlace place);
//  What !rules says in the chat: what the filter refuses.
extern const char* const RULES_TEXT;
//  For the chat, in a few words.
const char* rejection_text(Rejection rejection);
//  Claude calls done in a detour of the chat ("reached", after "actions"
//  actions and "elapsed_ms" of its "limit_ms"). Empty: the detour ends. A
//  text for Claude: it gave up with much of its time left, and is sent on
//  ("sent_on" counts how often; twice at most). Never a rescue mission, an
//  idea refused before any action, or one that is reached.
std::string detour_go_on(bool reached, uint64_t actions, bool rescue, int64_t limit_ms, int64_t elapsed_ms, int& sent_on);
//  The words of a comma-separated list, trimmed and in lower case.
std::vector<std::string> word_list(const std::string& text);
//  The ideas of a list separated by ";", trimmed (case kept).
std::vector<std::string> idea_list(const std::string& text);
//  Two proposals that ask the same ("catch the pidgey!" and "Catch a
//  Pidgey"): the same words, without case, signs and little words.
bool same_idea(const std::string& a, const std::string& b);
//  The ideas of the mystery box for a part of the story. An idea may start
//  with the chapter of the AutoStory it is for ("C2: ..." for the segments
//  C2_01 to C2_07); "part" is the id of the segment that plays now (empty:
//  not known). Returns the ideas without that start: those of this chapter
//  and those without a chapter, or all of them when none fits.
std::vector<std::string> mystery_ideas_for(const std::vector<std::string>& box, const std::string& part);
//  The mystery box of Pokemon FireRed and LeafGreen, for each part of the
//  story, as the option has it when the user has not changed it. Nothing in
//  it needs what Claude may not do (buy, sell, release, trade...).
extern const char* const FRLG_MYSTERY_BOX;


//  Chaos coins: viewers earn them by watching (a coin a minute while they
//  are in the chat: they wrote in the last 10 minutes, or Twitch said they
//  joined), and spend them on detours, a price a minute of the detour.
struct CoinRules{
    bool on = false;
    int64_t price_per_minute = 10;
    int64_t earn_per_minute = 1;
    int64_t start = 20;                     //  what a new viewer has
    int64_t active_ms = 10 * 60 * 1000;
};
class CoinBank{
public:
    explicit CoinBank(CoinRules rules = CoinRules());
    const CoinRules& rules() const{ return m_rules; }

    int64_t balance(const std::string& login) const;
    //  A message, or a JOIN: the viewer is here (and gets the start).
    void seen(const std::string& login, int64_t now);
    void joined(const std::string& login, int64_t now);
    void left(const std::string& login);
    //  Pays every viewer who is here a coin for each whole minute since the
    //  last pay. True if anyone was paid.
    bool tick(int64_t now);
    //  False, and nothing taken, if the viewer has less.
    bool charge(const std::string& login, int64_t amount);
    //  Takes what there is, up to "amount": what was taken.
    int64_t take_up_to(const std::string& login, int64_t amount);
    void give(const std::string& login, int64_t amount);
    //  !forgetme: everything the bank knows of the viewer is gone.
    void forget(const std::string& login);

    const std::map<std::string, int64_t>& balances() const{ return m_balances; }
    void load(std::map<std::string, int64_t> balances){ m_balances = std::move(balances); }

private:
    CoinRules m_rules;
    std::map<std::string, int64_t> m_balances;
    std::map<std::string, int64_t> m_seen;
    std::map<std::string, bool> m_joined;
    int64_t m_last_pay = -1;
};

//  The bets of a detour: whether Claude makes it in time. What the losers
//  bet goes to the winners, by what each bet.
class BetBook{
public:
    void open(int64_t until){ m_open_until = until; m_bets.clear(); }
    bool is_open(int64_t now) const{ return now < m_open_until; }
    //  Takes the coins. False ("why" says why): no bet.
    bool place(CoinBank& bank, const std::string& login, bool yes, int64_t amount, int64_t now, std::string& why);
    int64_t total(bool yes) const;
    size_t count() const{ return m_bets.size(); }
    //  Pays the winners; no winner, or "refund" (a moderator ended it):
    //  everyone gets their coins back. The lines for the chat.
    std::string settle(CoinBank& bank, bool reached, bool refund);

private:
    struct Bet{
        bool yes = false;
        int64_t amount = 0;
    };
    int64_t m_open_until = 0;
    std::map<std::string, Bet> m_bets;
};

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
    //  The longest a detour may take, in minutes, when the viewer does not
    //  say (and the most a viewer may ask for).
    int default_minutes = 10;
    CoinRules coins;
    //  How long the bets of a detour stay open.
    int64_t bets_ms = 90 * 1000;
    //  The most the detours of one run of the program may cost together
    //  (US dollars, estimated). 0: no limit.
    double stream_budget = 0;
};

struct Choice{
    std::string idea;
    std::string by;             //  the name of who proposed it
    size_t votes = 0;
    int minutes = 0;            //  as the viewer asked (0: the longest there is)
    std::string login;          //  who pays for it, with chaos coins
    int64_t cost = 0;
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
    //  A second line for the chat, after "reply".
    std::string more;
    //  The vote is over and this won: play it.
    std::optional<Choice> winner;
    //  A moderator ended the deviation that is playing.
    bool stop_deviation = false;
    //  The shiny alarm is over: true for "go for it" (also at a tie, and
    //  when nobody voted: what the program would do by itself).
    std::optional<bool> alarm_go;
    //  The winner is the tip of a rescue mission (its idea may be empty:
    //  nobody gave one), not a detour.
    bool rescue = false;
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

    //  The rescue mission: the auto play is stuck at "what", and the chat
    //  has a vote (rules().vote_ms) to give Claude a tip with !detour <tip>
    //  or !tip <tip>: no cooldown and no coins. Its end comes from tick(),
    //  with a winner (event.rescue) even when nobody gave a tip. A detour
    //  that was waiting is dropped.
    void open_rescue(const std::string& what, int64_t now);
    bool rescue_open() const{ return m_rescue; }
    const std::string& rescue_what() const{ return m_rescue_what; }
    const std::string& alarm_what() const{ return m_alarm_what; }
    int64_t alarm_ends() const{ return m_alarm_end; }
    size_t alarm_go_votes() const;
    size_t alarm_ignore_votes() const;

    //  The part of the story that plays now (the AutoStory's segment), for
    //  the mystery box.
    void set_story_part(std::string part){ m_story_part = std::move(part); }
    //  What the detours have cost so far: past rules().stream_budget, the
    //  chat cannot propose any more, and the mystery box stays shut.
    void add_cost(double usd){ m_spent += usd; }
    double spent() const{ return m_spent; }
    bool budget_spent() const{ return m_rules.stream_budget > 0 && m_spent >= m_rules.stream_budget; }

    //  The chaos coins and the bets.
    CoinBank& bank(){ return m_bank; }
    const CoinBank& bank() const{ return m_bank; }
    //  A detour starts: bets open for rules().bets_ms.
    void detour_started(int64_t now);
    //  It ended: the bets are paid (or given back). The line for the chat.
    std::string detour_result(bool reached, bool stopped);
    bool bets_open(int64_t now) const{ return m_bets.is_open(now); }
    int64_t bets_total(bool yes) const{ return m_bets.total(yes); }

    //  What the program tells the poll. (The winner of a vote makes the
    //  phase DEVIATION at once: the program starts it at the next safe
    //  moment of its path.)
    void returning();
    void deviation_ended(int64_t now);
    //  The winner of the vote has started (detour_started()), not only won:
    //  before, the phase is DEVIATION but the detour waits for its moment.
    bool detour_playing() const{ return m_detour_playing; }

private:
    PollEvent propose(const ChatMessage& message, const std::string& idea, int minutes, int64_t now);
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
    std::string m_story_part;
    double m_spent = 0;
    bool m_rescue = false;
    std::string m_rescue_what;
    bool m_detour_playing = false;
    std::string m_won;              //  the idea of the winner, while it is on
    CoinBank m_bank;
    BetBook m_bets;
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
//  Where a program is stuck, for viewers: "C11_02_ZAPDOS (Zapdos in the
//  Power Plant (Ultra Balls; ...))" -> "Zapdos in the Power Plant". The id
//  of the story's part and the notes in brackets go; what has neither stays.
std::string place_for_viewers(const std::string& where);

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
    //  Chaos coins are on (the overlay and its /info show them).
    bool coins = false;
    //  The bets of the detour, while they are open.
    bool bets = false;
    int64_t bets_yes = 0;
    int64_t bets_no = 0;
    //  The shiny alarm, while it is open.
    bool alarm = false;
    std::string alarm_what;
    int64_t alarm_ms = 0;
    size_t alarm_go = 0;
    size_t alarm_ignore = 0;
    //  A rescue mission: its vote, or Claude playing it.
    bool rescue = false;
    std::string rescue_what;
    //  The detour that ended last, for a few minutes after it (who had the
    //  idea and how it went), while the auto play runs. Empty: none.
    std::string last_idea;
    std::string last_by;
    std::string last_outcome;       //  detour_outcome(): "made it in 3:12"
    //  The detour won the vote but has not started: the program plays it at
    //  the next moment its path allows (AutoStory: as soon as the player
    //  stands free, in the middle of a step). Its clock has not started, so the overlay shows no time
    //  but when.
    bool queued = false;
    std::string queued_when;        //  "Claude starts it as soon as the player stands free; ..."
    //  Back from a detour, and the game goes back to its last save (a soft
    //  reset: the title screen shows for a moment). Not a stop or a crash:
    //  the overlay says so (MajorLOL, 15 December 2026: "he closes during
    //  the detour").
    bool reloading = false;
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
//  How a detour went, in a few words for the overlay: "made it in 3:12",
//  "ran out of time", "ended by a mod", "did not make it".
std::string detour_outcome(const DetourRecord& record);
//  How long the last detour stays on the overlay after it ended.
constexpr int64_t LAST_DETOUR_SHOWN_MS = 5 * 60 * 1000;


//  The channel itself (AIPlaysAll_TwitchChannel.h).
//  The category on Twitch of what a program plays: "Pokemon FireRed:
//  AutoStory" -> "Pokemon FireRed/LeafGreen" with the accent on the e, as Twitch spells it. Empty:
//  nothing to set (the chat test, or no game).
std::string twitch_category_of(const std::string& game);
//  The title of the stream from the one of the panel Twitch: {game} becomes
//  the game ("Pokemon FireRed"). Twitch takes at most 140 letters. Empty:
//  the title is left as it is.
std::string stream_title_of(const std::string& pattern, const std::string& game);
//  The text of a stream marker: one line, at most 140 bytes.
std::string marker_description(const std::string& text);

//  Whether to ask for a new token: it expires within a day and nothing
//  renews it. The tokens of "Log in with Twitch" last about four hours and
//  are renewed in time by the program itself ("renews"). "expires_in": in
//  seconds, 0 for a token without an end.
bool new_token_needed(int64_t expires_in, bool renews);


//  The checks of this file: empty if all is well, else a line for each that
//  failed. (Also the unit test "AIPlaysAll::Twitch".)
std::string twitch_test_failures();
void add_tests_Twitch(UnitTestDatabase& database);


}
}
}
#endif
