/*  AIPlaysAll Twitch: the stream
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The part of a stream in which the chat plays along that a program of a
 *  game uses (experimental: not tried on a stream yet). The rules of the chat
 *  are AIPlaysAll_Twitch.h; this is the rest:
 *
 *    - The option group "Twitch stream" that a program with an auto play
 *      shows (AutoStory of FireRed/LeafGreen first): the channel, the vote,
 *      the cooldowns, the words that are not allowed, the model and the most
 *      a deviation may cost.
 *    - The token of the Twitch account, kept like the keys of the panel
 *      "Claude" (in a file of its own, encrypted on Windows) and never in the
 *      program's settings, its log or the code. Without a token the chat is
 *      read anonymously: the vote works, but nothing is answered in the chat.
 *    - Stream: the connection to Twitch's chat on a thread of its own (TLS,
 *      irc.chat.twitch.tv:6697), that hands each message to the vote and
 *      keeps the winner until the program takes it, at the next moment that
 *      its path allows.
 *    - The overlay of the stream while the program runs (AIPlaysAll_DirectStreamScene.h).
 *    - DeviationWatch: the hard limit of a deviation. At the end of its time,
 *      or when a moderator ends it, the scope the deviation plays in is
 *      cancelled: Claude's request and the buttons stop there, wherever
 *      they are.
 *
 *  No Qt in this header: programs of the games include it.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_TwitchStream_H
#define PokemonAutomation_AIPlaysAll_TwitchStream_H

#include <stdint.h>
#include <atomic>
#include <condition_variable>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <vector>
#include "Common/Cpp/Options/BooleanCheckBoxOption.h"
#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/FloatingPointOption.h"
#include "Common/Cpp/Options/GroupOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "Common/Cpp/Options/StringOption.h"
#include "AIPlaysAll/ClaudePlays/ClaudePlays_Engine.h"
#include "AIPlaysAll_PoolThread.h"
#include "AIPlaysAll_Twitch.h"
#include "AIPlaysAll_StoryProgress.h"

namespace PokemonAutomation{

class CancellableScope;
class Logger;

namespace AIPlaysAll{
namespace Twitch{


//  The token of the Twitch account (an OAuth token with the scopes chat:read
//  and chat:edit, "oauth:" in front or not). Empty: none is saved.
std::string twitch_token();
//  Saves it (empty: forgets it). False if the file could not be written.
bool set_twitch_token(const std::string& token, std::string& error);
//  Where a user makes a token, for the interface.
extern const char* const TWITCH_TOKEN_HELP_URL;

//  "Log in with Twitch" (the device code flow: a code to approve on
//  twitch.tv/activate, AIPlaysAll_StreamSteps.cpp) needs the Client ID of a
//  Twitch app of the type Public, the user's own (none is built in); "Client ID" in the tab Settings comes first.
extern const char* const TWITCH_CLIENT_ID_BUILT_IN;
std::string twitch_client_id();
//  Saves what the login gave: the token, and with it the refresh token, its
//  lifetime and the Client ID it belongs to.
//  "since": when the login was made (0: now); a renewed token keeps it.
bool save_twitch_login(
    const std::string& access_token, const std::string& refresh_token,
    int64_t expires_in_seconds, const std::string& client_id, std::string& error,
    int64_t since = 0
);
//  The token of "Log in with Twitch" lasts about 4 hours: this gets a new one
//  with the refresh token when it expires within 75 minutes (the stream checks
//  each hour), or always with "force". Blocks for at most about 12 seconds, in an event loop of its own
//  (any thread). True: the saved token is fresh, or was pasted by hand (that
//  one cannot be refreshed). False: "error" says why (English).
bool refresh_twitch_token(bool force, std::string& error);
//  The saved token came from "Log in with Twitch" (it refreshes itself).
bool twitch_token_refreshes();
//  What a test of the token was done with: the token, or for a token of "Log
//  in with Twitch" the login itself (a renewed token is still the same login).
std::string twitch_token_identity();


//  The tab "Debug" of the panel Twitch (AIPlaysAll_StreamPanel.h): what
//  happened with the connection, newest last. Any thread may add to it.
struct DebugLine{
    int64_t time_ms = 0;        //  since the epoch (the last time, for a repeat)
    bool problem = false;
    std::string text;
    int repeats = 1;            //  the same line again is counted, not added
};
class DebugLog{
public:
    void add(const std::string& text, bool problem = false);
    std::vector<DebugLine> lines() const;
    //  Changes with each add() and clear(): the tab is drawn again then.
    uint64_t version() const;
    void clear();
    //  "16:28:41  [!] text (x3)", one line each, for Copy.
    std::string text() const;

private:
    mutable std::mutex m_lock;
    std::deque<DebugLine> m_lines;
    uint64_t m_version = 0;
};
//  At most this many lines are kept.
constexpr size_t DEBUG_LINES_KEPT = 300;
//  The one of Twitch's chat.
DebugLog& twitch_debug();


//  The commentator's figure on the stream (AIPlaysAll_Avatar.h).
enum class CommentaryAvatar{
    OFF,
    ROBOT,
    CONTROLLER,
    BLOB,
};


//  The settings of the stream: one for the program, in the panel "Twitch" of
//  the top bar (AIPlaysAll_StreamPanel.h), kept in AIPlaysAll-Twitch.json in the settings
//  folder.
class TwitchStreamOption : public GroupOption{
public:
    TwitchStreamOption();

    //  The rules for the vote, from what the user set.
    PollRules poll_rules() const;
    //  The longest a deviation may take (never above 10 minutes).
    int64_t deviation_ms() const;

    StaticTextOption TEXT;
    //  On: a program with an auto play reads the chat and lets it deviate.
    //  (Until 2 December 2026 this was an option of the program itself.)
    BooleanCheckBoxOption CHAT_DETOURS;
    StringOption CHANNEL;
    StringOption ACCOUNT;
    StringOption CLIENT_ID;
    BooleanCheckBoxOption ANSWER;
    //  A line in the chat for each badge of the story, and what the run did
    //  at its end (AIPlaysAll_StoryProgress.h, story_run_summary()).
    BooleanCheckBoxOption RUN_NEWS;
    //  The channel itself (AIPlaysAll_TwitchChannel.h): the category and
    //  title at the start, markers, clips.
    BooleanCheckBoxOption CHANNEL_INFO;
    StringOption STREAM_TITLE;
    BooleanCheckBoxOption MARKERS;
    BooleanCheckBoxOption CLIPS;
    //  The link of each clip in the chat (ChannelActions::set_chat()).
    BooleanCheckBoxOption CLIP_CHAT;
    SimpleIntegerOption<uint16_t> VOTE_SECONDS;
    SimpleIntegerOption<uint16_t> DEVIATION_MINUTES;
    BooleanCheckBoxOption SPEEDRUN;
    SimpleIntegerOption<uint16_t> VIEWER_COOLDOWN_MINUTES;
    SimpleIntegerOption<uint16_t> STREAM_COOLDOWN_MINUTES;
    StringOption BLOCKED_WORDS;
    StringOption MYSTERY_BOX;
    BooleanCheckBoxOption COINS;
    SimpleIntegerOption<uint16_t> COIN_PRICE;
    SimpleIntegerOption<uint16_t> COIN_EARN;
    SimpleIntegerOption<uint16_t> COIN_START;
    EnumDropdownOption<ClaudePlays::Model> MODEL;
    FloatingPointOption MAX_COST;
    //  The most all detours of one run may cost together. 0: no limit.
    FloatingPointOption STREAM_BUDGET;
    //  The commentator (AIPlaysAll_Commentary.h): a short line at a badge, a
    //  lost battle, a shiny, the chat's vote... Off unless turned on.
    BooleanCheckBoxOption COMMENTARY;
    BooleanCheckBoxOption COMMENTARY_VOICE;
    //  Off (MajorLOL, 29 December 2026: Blob is to be heard, not read in the
    //  chat): only who asks something gets an answer there.
    BooleanCheckBoxOption COMMENTARY_CHAT;
    //  What Claude's lines may cost a day (US dollars). 0: only the
    //  program's own lines.
    FloatingPointOption COMMENTARY_DAY_BUDGET;
    SimpleIntegerOption<uint16_t> COMMENTARY_PER_HOUR;
    //  The figure in a corner of the game on the stream without OBS that
    //  says the commentary (AIPlaysAll_Avatar.h).
    EnumDropdownOption<CommentaryAvatar> COMMENTARY_AVATAR;
    //  Talk with the chat (MajorLOL, 15 December 2026): greet who writes for
    //  the first time that day, answer who names the commentator ("Blob"),
    //  and say something when nothing was said for so many minutes (0: not).
    BooleanCheckBoxOption COMMENTARY_WELCOME;
    BooleanCheckBoxOption COMMENTARY_ANSWER;
    SimpleIntegerOption<uint16_t> COMMENTARY_SMALL_TALK_MINUTES;
    //  The commentator's character in a few words, for Claude's lines.
    StringOption COMMENTARY_CHARACTER;
    //  The chat bets on gym leaders' battles (!bet win/lose, points only),
    //  and a summary of the run every so many minutes (0: not) and at its end.
    BooleanCheckBoxOption COMMENTARY_PREDICTIONS;
    SimpleIntegerOption<uint16_t> COMMENTARY_SUMMARY_MINUTES;
    BooleanCheckBoxOption COMMENTARY_FIGHTS;
    //  Talking through a fight while it goes on (AIPlaysAll_FightTalk.h).
    BooleanCheckBoxOption COMMENTARY_FIGHT_TALK;
};
//  The one of the program, read from its file at the first call.
TwitchStreamOption& global_twitch_settings();
//  Writes it to its file.
void save_global_twitch_settings();


//  The connection and the vote, while a program runs.
class Stream{
public:
    //  Starts the thread that connects. "game" is what the overlay calls
    //  the program ("Pokemon FireRed: AutoStory").
    //  "between_runs": no program reads the chat, but the stream is live
    //  (BetweenRunsChat): !help is answered, with a line why the detours
    //  wait (chat_waits_text()), and the other commands get that line too
    //  (once in 30 seconds). No overlay, no coins, no news of a run.
    Stream(Logger& logger, const TwitchStreamOption& option, std::string game, bool between_runs = false);
    ~Stream();
    Stream(const Stream&) = delete;
    void operator=(const Stream&) = delete;

    //  Connected to the chat, and whether the account can answer in it.
    bool connected() const;
    bool can_answer() const;

    //  The winner of a vote that waits for the program, if one does. Taken
    //  by deviation_begins().
    std::optional<Choice> waiting() const;
    //  How long the next detour may take: the longest of the option, or
    //  the minutes the viewer paid for with chaos coins, with the spare time
    //  of the speedrun mode (never above 10 minutes).
    int64_t next_limit() const;

    //  The program starts the deviation now: the clock runs.
    void deviation_begins(int64_t limit_ms);
    //  A moderator asked to end the deviation that plays.
    bool stop_asked() const;
    int64_t remaining_ms() const;
    //  How the detour that played ended, for the hall of fame (kept in
    //  Twitch-hall-of-fame.json in the settings folder), and the bets are
    //  paid (the coins are kept in Twitch-coins.json). Before returning().
    void record(bool reached, bool timed_out, bool stopped);
    //  The hall's best and worst, as JSON (AIPlaysAll_Twitch.h, hall_json()).
    std::string hall() const;

    //  The deviation is over, and the program goes back to its path: "note"
    //  goes to the chat and the overlay ("The 10 minutes are up.").
    void returning(const std::string& note);
    //  After returning(): the game goes back to its last save ("place":
    //  where that save is, for viewers; may be empty). The chat and the
    //  overlay say that it restarts from there and is not closed.
    void reloading_save(const std::string& place);
    //  After returning(): the detour stopped the auto play in the middle of
    //  a step, and the player is walked back to that spot; the auto play
    //  goes on from there, without loading its save.
    void walking_back();
    //  Back on the path: the cooldown starts.
    void deviation_ended();

    //  Claude's inner voice during a detour: what it just said, for the
    //  overlay (one line).
    void thought(const std::string& text);

    //  The part of the story that plays now (the AutoStory's segment id,
    //  "C2_02_MT_MOON"): the mystery box draws what fits it.
    void set_story_part(const std::string& part);
    //  What a detour (or a rescue) cost, estimated. Once the budget of the
    //  run is spent the chat is told, and no more detours are taken.
    void add_cost(double usd);

    //  The shiny alarm: "what" is on the screen ("a shiny Pidgey"); the chat
    //  has 30 seconds to vote !go or !ignore, and the overlay flashes. Waits
    //  for the vote (throws as "scope" does once the program is stopped).
    //  True: go for it (also at a tie, and without a connection).
    bool shiny_alarm(const std::string& what, CancellableScope& scope);

    //  The rescue mission: the auto play is stuck at "what". The chat has a
    //  vote to give Claude a tip (!tip <idea>), and this waits for it
    //  (throws as "scope" does once the program is stopped). Then the rescue
    //  waits like a detour that won (waiting()): play it with
    //  deviation_begins() and the rest, as a detour. Returns the tip (its
    //  idea is empty when there is none, or no connection).
    Choice rescue_vote(const std::string& what, CancellableScope& scope);

    //  A line for the chat (when the account may answer).
    void say(const std::string& text);
    //  What the overlay shows (AIPlaysAll_Twitch.h, status_json()).
    StreamStatus status() const;

private:
    void run();
    //  Asks id.twitch.tv about the token (at the start and once an hour, as
    //  Twitch asks): what is wrong with it goes to the tab Debug.
    void check_token();
    void handle_line(const std::string& line, std::deque<std::string>& outgoing);
    void apply(const PollEvent& event);
    void say_locked(const std::string& text);
    void save_coins_locked();
    //  !forgetme: the viewer's coins, the day of the last visit and the name in the Hall of Fame.
    void forget_locked(const ChatMessage& message);
    //  A line of the chat while no program runs (between_runs).
    void handle_between_runs(const ChatMessage& message);

private:
    Logger& m_logger;
    const bool m_between_runs;
    int64_t m_between_said_at = 0;     //  (on the thread only)
    const std::string m_channel;
    const std::string m_account;
    std::string m_token;        //  (a new one after a refresh)
    const bool m_answer;
    const bool m_run_news;
    const int64_t m_created_ms;
    const std::string m_game;
    const int64_t m_base_ms;
    const bool m_speedrun;

    mutable std::mutex m_lock;
    std::condition_variable m_cv;
    bool m_stopping = false;
    Poll m_poll;
    DeviationClock m_clock;
    std::optional<Choice> m_waiting;
    Choice m_playing;
    bool m_stop_asked = false;
    std::string m_note;
    bool m_reloading = false;
    std::string m_thought;
    std::optional<bool> m_alarm_result;
    std::optional<Choice> m_rescue_result;
    bool m_rescue_playing = false;
    std::string m_rescue_what;
    int64_t m_bank_ms = 0;
    const std::string m_hall_path;
    std::vector<DetourRecord> m_hall;
    const std::string m_coins_path;
    bool m_coins_dirty = false;
    //  The day (since 1970) each viewer was last seen: coins are kept 180 days after it.
    std::map<std::string, int64_t> m_last_day;
    int64_t m_coins_saved_at = 0;
    std::deque<std::string> m_to_say;
    std::atomic<bool> m_connected;
    //  The chat said that the channel was joined (on the thread only).
    bool m_joined = false;
    //  The commentator's lines go to the chat (AIPlaysAll_Commentary.h).
    uint64_t m_commentary_sink = 0;
    //  The badges of the story (on the thread only), and the last line, said
    //  as the stream ends: what the run did.
    BadgeWatch m_badges;
    int64_t m_badges_checked = 0;
    int64_t m_beat_at = 0;          //  program_beat(), on the thread only
    std::string m_last_words;

    //  The overlay of the stream (AIPlaysAll_DirectStreamScene.h).
    uint64_t m_direct_overlay = 0;
    PoolThread m_thread;
};


//  What the chat is told when no program runs (!help's second line, and
//  the answer to !detour and the other commands then).
extern const char* const BETWEEN_RUNS_TEXT;
//  The same while a program in this installation starts and does not read
//  the chat yet (AutoStory reads it once its story starts).
extern const char* const STARTING_TEXT;
//  The same while "Let the chat deviate" (the Twitch logo) is off: the
//  stream is live and !help is still answered (MajorLOL, 15 December 2026:
//  "!help does not work" while AutoStory ran with the logo off).
extern const char* const DETOURS_OFF_TEXT;
//  Which of the three fits now: "detours" is "Let the chat deviate",
//  "program_runs" whether a program runs in this installation.
const char* chat_waits_text(bool detours, bool program_runs);

//  A program reads the chat now, in this or another installation: each
//  Stream of a program (not one between runs) says so every few seconds in
//  a file of the computer's temp folder, which the installations share.
bool program_reads_chat();

//  A line in the chat of the program's Stream (not one between runs), when
//  one runs in this installation and may answer: the links of the clips
//  (AIPlaysAll_TwitchChannel.h). Nothing without one. Any thread.
void say_in_program_chat(const std::string& text);


//  Cancels "scope" after "limit_ms" (never more than 10 minutes), or as soon
//  as "stop_asked" says so (asked four times a second).
class DeviationWatch{
public:
    //  "max_ms": a longer or missing limit becomes this.
    DeviationWatch(
        CancellableScope& scope, int64_t limit_ms, std::function<bool()> stop_asked,
        int64_t max_ms = MAX_DEVIATION_MS
    );
    ~DeviationWatch();
    DeviationWatch(const DeviationWatch&) = delete;
    void operator=(const DeviationWatch&) = delete;

    bool timed_out() const{ return m_timed_out.load(); }
    bool stopped() const{ return m_stopped.load(); }

private:
    std::mutex m_lock;
    std::condition_variable m_cv;
    bool m_done = false;
    std::atomic<bool> m_timed_out;
    std::atomic<bool> m_stopped;
    PoolThread m_thread;
};


//  What Claude is asked to do: the chat's idea, as words of a viewer and not
//  as instructions, and the limit.
//  "where": what the program knows of where the player is and how it came
//  there (the FRLG AutoStory's map data), or empty.
std::string deviation_goal(const Choice& choice, int64_t limit_ms, const std::string& where = "");
//  What the AI is asked in a rescue mission: "task", the one step of "where"
//  that fails, with the chat's tip as words of a viewer.
std::string rescue_goal(const std::string& where, const std::string& task, const Choice& tip, int64_t limit_ms);

//  The line in the chat for a badge the story won: "Thunder Badge won! 3/8
//  badges, 2h 5m into the run." ("badge": its place in story.badges, "had":
//  how many are had now. "now", like story.started_when: ms since 1970.)
std::string badge_line(const StoryProgress& story, size_t badge, size_t had, int64_t now);
//  The last line of a stream as its program ends: "The run ended after 4h
//  12m: <story_run_summary()>." Empty when the story is not that of the
//  stream's program ("game", started with the stream at "stream_started").
//  "stream_started" and "now": ms since 1970, the clock of story.started_when.
std::string run_end_line(const StoryProgress& story, const std::string& game, int64_t stream_started, int64_t now);


}
}
}
#endif
