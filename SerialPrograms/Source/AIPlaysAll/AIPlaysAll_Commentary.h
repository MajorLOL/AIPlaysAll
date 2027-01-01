/*  AIPlaysAll: a commentator on the stream
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  A short reaction (one or two sentences, English, no emoji) when something
 *  happens that the program already knows of: a badge is won, a battle is
 *  lost, a shiny shows up, the chat's vote is won, a detour ends, a rescue
 *  mission starts, the Champion is beaten. It is written by Claude (the
 *  smallest model, with the key of the panel "Claude") within a budget a day
 *  and a number of lines an hour; without a key, over the budget, or when
 *  Claude's line does not pass the checks, a line of the program's own is
 *  used instead. (MajorLOL, 14 December 2026.)
 *
 *  Where it goes:
 *    - a card at the bottom of the game on the picture of the stream without
 *      OBS (AIPlaysAll_DirectStream.cpp), for SHOW_MS;
 *    - spoken, when "Speak the commentary" is on: a voice of Windows (SAPI;
 *      an English one if there is any, as the lines are English), mixed into
 *      the sound of the stream without OBS. Not on Linux and Mac;
 *    - the Twitch chat, while the stream is live and a program reads the
 *      chat with a token that may answer (Twitch::Stream adds itself with
 *      add_chat_sink()): the answer to a viewer who asked something, and the
 *      other lines only with "Write the commentary in the chat" on
 *      (MajorLOL, 29 December 2026: to hear, not to read in the chat).
 *
 *  Off unless the option "Commentary" of the panel Twitch is on, and quiet
 *  while the stream is not live: no line, no tokens. (Until 29 December 2026
 *  a program that may answer in the chat was enough, so that the lines went
 *  to the chat of a channel that was offline.)
 *  Everything runs on a thread of its own: a program never waits for it.
 *
 *  What Claude writes is a line for viewers, never an instruction: it is cut
 *  to one line, emoji and links go, and a line with a word of the built-in
 *  list or of "Words that are not allowed" is replaced by the program's own.
 *  What a viewer wrote (the idea of a detour) goes to Claude as data, marked
 *  as such.
 *
 *  No Qt in this header: programs of the games include it.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_Commentary_H
#define PokemonAutomation_AIPlaysAll_Commentary_H

#include <stddef.h>
#include <stdint.h>
#include <deque>
#include <functional>
#include <map>
#include <string>
#include <vector>
#include "AIPlaysAll_FightRecap.h"
#include "AIPlaysAll_FightTalk.h"
#include "AIPlaysAll_StoryProgress.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace Commentary{


enum class Event{
    BADGE,              //  "Boulder Badge": not for comment_on(), see BadgesWon
    BATTLE_LOST,        //  where (may be empty)
    SHINY,              //  "a shiny Pidgey"
    VOTE_WON,           //  the idea that won the chat's vote
    DETOUR_REACHED,     //  the idea, done
    DETOUR_MISSED,      //  the idea, not done in time (or stopped)
    RESCUE,             //  where the program is stuck
    CHAMPION,           //  (nothing)
    //  Talk with the chat and between events (MajorLOL, 15 December 2026:
    //  the commentator said nothing during a run, and new viewers were not
    //  greeted).
    WELCOME,            //  "Anna, Ben and Carl": new in the chat today
    VIEWER_ASKS,        //  what a viewer said to the commentator by its name
    STORY_NOW,          //  "chapter 3, Mt. Moon, 1 of 8 badges, 1h 5m in"
    CHAPTER,            //  the place of the new chapter
    STREAM_START,       //  the game (may be empty): hello at the start of a stream
    //  Part 2 (MajorLOL, 15 December 2026).
    DETOUR_THOUGHT,     //  what the AI tries in a detour now (its own words)
    GYM_AHEAD,          //  the place of a gym leader's part that begins
    THANKS,             //  who subscribed or cheered
    RAID,               //  whose channel raids this one
    //  Part 3 (MajorLOL, 15 December 2026).
    PREDICTION_OPEN,    //  the gym leader's part: the chat may bet
    PREDICTION_RESULT,  //  the line of the result (made by the program)
    SUMMARY,            //  what the run did, every so often and at its end
    LEVEL_UP,           //  (nothing): a level-up window in a battle
    NEXT_GOAL,          //  the next part of the story
    EVOLUTION,          //  "CHARMANDER evolved into CHARMELEON"
    //  The overview of the last fight (MajorLOL, 29 December 2026): not for
    //  comment_on(), see fight_over().
    FIGHT_WON,          //  fight_recap() of a fight that was won, or a catch
    FIGHT_LOST,         //  ... of one that was lost
};
//  "badge won", for the prompt and the log.
const char* event_name(Event event);


//  Something happened: a line about it is made on the commentator's thread,
//  if the option is on and someone can see it. Any thread, returns at once.
void comment_on(Event event, const std::string& what);

//  A battle is over, and this is what the program saw of it. The commentator
//  tells about a big one, a lost one and now and then another trainer's a
//  moment later (option "Fight Recaps"), and about the last one when a viewer
//  asks for it ("!fight"). Any thread, returns at once; also without a stream
//  (a viewer may ask once it is live).
void fight_over(const FightRecap::Fight& fight);

//  What happens in a battle right now, to be said at once (option "Talk through
//  the fights"): only heard on the stream, no card and no chat. Left out when
//  the voice is still busy and it is old news by then. Any thread, returns at
//  once. Not for the end of a battle: that is fight_over(), which has the
//  overview said of every fight that gets no card.
void fight_talk(FightTalk::Moment moment);

//  A message in the chat of the stream (the chat column of the stream
//  without OBS reads it, AIPlaysAll_DirectStreamScene.cpp): its writer is
//  greeted at the first one of the day ("first_ever": Twitch's first-msg,
//  their first message in the channel at all), and a message that names the
//  commentator ("Blob") gets an answer. Any thread, returns at once.
void viewer_message(
    const std::string& login, const std::string& name, const std::string& text,
    bool first_ever, bool broadcaster
);


//  What the AI of a detour thinks now (Twitch::Stream::thought()): the
//  commentator tells the viewers now and then. Any thread.
void detour_thought(const std::string& text);

//  Support in the chat (Twitch's USERNOTICE, or bits): a thank-you line,
//  and the avatar's heart.
enum class Support{
    SUBSCRIPTION,   //  sub, resub, a gifted sub
    BITS,
    RAID,           //  "name": the raider's channel
};
void viewer_support(Support kind, const std::string& login, const std::string& name);

//  A wild Pokemon jumps out: the avatar is startled for STARTLED_MS.
void startle();
constexpr int64_t STARTLED_MS = 1500;
bool startled(int64_t now);

//  How long a line stays on the stream's picture.
constexpr int64_t SHOW_MS = 12000;
//  ... and the overview of a fight: some 200 letters to read.
constexpr int64_t SHOW_FIGHT_MS = 18000;

struct Line{
    std::string text;
    bool from_claude = false;
    Event event = Event::BADGE; //  what it is about (the avatar's face)
    int64_t when = 0;           //  ms since 1970
    int64_t show_ms = SHOW_MS;
    uint64_t serial = 0;        //  counts up with each new line
};
//  The line the stream shows now (said less than its "show_ms" before "now",
//  in ms since 1970). False: none.
bool line_now(Line& out, int64_t now);


//  The spoken commentary for the stream without OBS: up to "count" samples
//  (mono, 48 kHz, -1 to 1) are written to "out"; returns how many. 0: no
//  voice now. Any thread.
size_t take_voice(float* out, size_t count);

//  How loud the spoken commentary is at "now" (ms since 1970), 0 to 1, for
//  the avatar's mouth (AIPlaysAll_Avatar.h); below 0 when no voice was taken
//  in the last 200 ms. Any thread.
double voice_level(int64_t now);


//  The Twitch chat: each line that goes_to_chat() goes to every sink
//  (Twitch::Stream::say()).
uint64_t add_chat_sink(std::function<void(const std::string& line)> sink);
void remove_chat_sink(uint64_t id);

//  Viewers can see a line now: the stream is live. A program that may answer
//  in the chat is not enough. Any thread.
bool has_audience();



//  ---- The parts below are for the tests too. ----

//  The chat's bet on a gym leader's battle: "!bet win" or "!bet lose" while
//  it is open; a right guess is a point (no money, no coins). One at a time.
class Prediction{
public:
    void open(const std::string& about, int64_t now, int64_t window_ms);
    //  Bets are taken.
    bool taking(int64_t now) const{ return m_open && now < m_until; }
    //  Open, the result not known yet.
    bool waiting() const{ return m_open; }
    int64_t opened() const{ return m_opened; }
    const std::string& about() const{ return m_about; }
    //  "!bet win/lose" (also w/l, yes/no): counted (a new one replaces).
    bool bet(const std::string& login, const std::string& text, int64_t now);
    size_t bets() const{ return m_bets.size(); }
    //  Closes it: who guessed right gets a point in "points" (by login).
    //  Returns how many guessed right.
    size_t resolve(bool won, std::map<std::string, int64_t>& points);
    void cancel();
private:
    bool m_open = false;
    int64_t m_opened = 0;
    int64_t m_until = 0;
    std::string m_about;
    std::map<std::string, bool> m_bets;
};
//  "Brock beaten! 5 of 7 called it. Top predictors: Anna 4, Ben 3."
std::string prediction_line(
    const std::string& about, bool won, size_t right, size_t bets,
    const std::map<std::string, int64_t>& points, const std::map<std::string, std::string>& names
);

//  The badges a story program of any game wins (AIPlaysAll_StoryProgress.h):
//  the commentator looks for them himself, so a program only tells its story
//  progress. Each badge comes once, also the one that a run ended with.
class BadgesWon{
public:
    struct Badge{
        std::string name;           //  "Boulder Badge"
        int64_t when = 0;           //  ms since 1970
    };
    //  Those won since the last call. "story": last_story_progress(). Not
    //  the badges from before "since" (another run).
    std::vector<Badge> take(StoryProgress story, int64_t since);
private:
    BadgeWatch m_watch;
};

//  Which fight the commentator tells about, and when.
class FightsToTell{
public:
    //  A big fight and a lost one always, another trainer's when the last
    //  overview was this long ago.
    static constexpr int64_t TRAINER_EVERY_MS = 10 * 60 * 1000;
    //  This long after its end (the game still shows the money, the badge),
    //  and not once it is this old.
    static constexpr int64_t AFTER_MS = 8000;
    static constexpr int64_t STALE_MS = 2 * 60 * 1000;
    //  A viewer who asks gets a trainer's fight before a wild one that came
    //  after it, for this long.
    static constexpr int64_t TRAINER_FIRST_MS = 15 * 60 * 1000;

    void over(const FightRecap::Fight& fight);
    //  The one to tell about at "now", once. "free": from when on the card is
    //  free again (the line before has had its time).
    bool take(FightRecap::Fight& out, int64_t now, int64_t free);
    //  A viewer has just had this one (by its end): not told again by itself.
    void told(int64_t ended, int64_t now);
    //  A lost one is about to be told.
    bool lost_waits(int64_t now) const;
    //  This one (by its end) is about to be told, on the card too.
    bool waits_for(int64_t ended) const{ return m_waits && m_next.ended == ended; }
    //  For a viewer who asks. False: none yet.
    bool last(FightRecap::Fight& out) const;
private:
    bool m_waits = false;
    FightRecap::Fight m_next;
    FightRecap::Fight m_last;       //  (End::NONE: none yet)
    FightRecap::Fight m_last_wild;
    int64_t m_told = 0;
};
//  "!fight" (also !lastfight, !recap, !gevecht), or the commentator's name
//  and a question about the last fight.
bool asks_for_fight(const std::string& text, const std::string& name);
//  "Anna, the last fight (12 min ago): We beat..."; without a fight: that there
//  was none yet.
std::string fight_answer(const std::string& who, const FightRecap::Fight& fight, int64_t now);
//  line_allowed() for an overview: the move WATER GUN has a word of the
//  built-in list in it.
bool recap_allowed(const std::string& line, const std::vector<std::string>& blocked);

//  What a run did, for the summary.
struct RunTally{
    int64_t started = 0;            //  ms since 1970
    int first_chapter = 0;
    int chapter = 0;
    std::vector<std::string> badges;    //  "Boulder Badge"
    size_t battles_lost = 0;
    size_t detours = 0;
    size_t shinies = 0;
    size_t rescues = 0;
};
//  "1h 5m in: chapter 2 to 4, 2 badges (Boulder Badge, Cascade Badge), 1
//  lost battle, 3 detours" ("Run over after 1h 5m: ..." at the end).
std::string summary_text(const RunTally& tally, int64_t now, bool end);

//  The program's own line for an event ("variant": which of a few).
std::string standard_line(Event event, const std::string& what, size_t variant);

//  The line is written in the chat too: with the option, or as the answer to a
//  viewer ("who": who asked for the overview of a fight).
bool goes_to_chat(Event event, const std::string& who, bool option);

//  The line as a voice says it: "1h 5m" -> "1 hour 5 minutes", "12 min" -> "12
//  minutes".
std::string spoken_line(const std::string& line);
//  The languages of a voice of Windows ("409", "409;9": hexadecimal, with a ";"
//  between them): one of them is English, of any country.
bool speaks_english(const std::string& languages);

//  What Claude wrote, made a line for viewers: one line, without quotes
//  around it, markup, emoji or other letters outside plain ASCII (a few are
//  written plainly: an e for an e with an accent, ' for a curly quote), at most "max_bytes" (cut at a word,
//  with "...").
std::string clean_line(const std::string& text, size_t max_bytes = 180);

//  The line may go on the stream: not empty, no link, no @name, and no
//  word of the built-in list or of "blocked" (lower case; as the chat's
//  filter reads them: a word of letters as a whole word).
bool line_allowed(const std::string& line, const std::vector<std::string>& blocked);

//  What Claude is told: the instructions, and the event with where the
//  story is ("story": story_progress(); "now" in ms since 1970).
extern const char* const COMMENTATOR_INSTRUCTIONS;
//  "who": the viewer of VIEWER_ASKS.
std::string commentary_prompt(
    Event event, const std::string& what, const StoryProgress& story, int64_t now,
    const std::string& who = ""
);

//  The commentator's name on the stream: the avatar's ("Blob"), empty
//  without one.
std::string commentator_name();
//  The name of a viewer as the commentary writes it: the shown name when it
//  is plain letters, else the login; at most 25 bytes. Empty: none.
std::string viewer_name(const std::string& login, const std::string& name);
//  "Anna", "Anna and Ben", "Anna, Ben and Carl", "Anna, Ben, Carl and 2 more".
std::string names_together(const std::vector<std::string>& names);
//  The message names "name" (a whole word, any case, "!blob" too).
bool talks_to(const std::string& text, const std::string& name);
//  A bot of the chat (Nightbot, StreamElements...) is never greeted.
bool known_bot(const std::string& login);
//  Where the run is, for viewers: "chapter 3, Mt. Moon, 1 of 8 badges, 1h 5m
//  in". Empty when no story runs.
std::string story_status(const StoryProgress& story, int64_t now);
//  The program has told which part of the story it is at. Not at once: it goes
//  back to the save first, and until then nothing is known of the badges.
bool story_part_known(const StoryProgress& story);
//  The hello at the start of a stream (live since "stream_since") waits a
//  little longer: a program has just started, and how far its game is comes in
//  a moment.
bool hello_waits(const StoryProgress& story, const ProgramRun& run, int64_t stream_since, int64_t now);
//  The first sentence of the AI's thought, cut for a line: "I'll walk into
//  the tall grass. Then..." -> "I'll walk into the tall grass".
std::string thought_for_viewers(const std::string& text);
//  What the game's line of an evolution says for the commentary:
//  "Congratulations! Your CHARMANDER evolved into CHARMELEON!" ->
//  "CHARMANDER evolved into CHARMELEON" (from "your"/"tu" on, without the
//  signs at the end; at most 60 bytes).
std::string evolution_for_viewers(const std::string& text);

//  At most "per_hour" lines in any hour.
class HourLimit{
public:
    //  True (and counted) if a line may be made at "now" (ms).
    bool take(int64_t now, size_t per_hour);
private:
    std::deque<int64_t> m_times;
};

//  Claude may be asked: the budget of the day is above 0, and what was spent
//  today and what a line may cost stay within it.
bool spend_allowed(double spent_today, double day_budget, double estimate);

//  The checks of this file: empty if all is well, else a line for each that
//  failed. (Part of the Twitch checks: twitch_test_failures().)
std::string commentary_test_failures();


}
}
}
#endif
