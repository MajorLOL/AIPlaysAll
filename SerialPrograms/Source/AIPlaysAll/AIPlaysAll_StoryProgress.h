/*  AIPlaysAll: where a story program is, for the stream
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  A program that plays a story (FRLG AutoStory) tells here where it is:
 *  the chapter and the part of the story, the step in it and what that
 *  step does, the last save (the place a failure goes back to), the
 *  badges, and a line when it goes back to that save. The overlay of the
 *  stream (AIPlaysAll_DirectStreamScene.h) shows it at the top of its card, also
 *  without the Twitch chat, so that viewers and the streamer see where the
 *  program is.
 *
 *  One program at a time: the last one that started tells. Thread-safe:
 *  the program writes, the overlay's server reads.
 *
 *  Badges are counted from the story (the parts done in this run and
 *  before its start), not read from the game: a run that starts at a
 *  later part has the badges of the parts before it.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_StoryProgress_H
#define PokemonAutomation_AIPlaysAll_StoryProgress_H

#include <stdint.h>
#include <functional>
#include <string>
#include <vector>

namespace PokemonAutomation{
namespace AIPlaysAll{


struct StoryProgress{
    //  A story program runs (between story_progress_start() and its end).
    bool running = false;
    std::string game;               //  "Pokemon FireRed: AutoStory"
    int chapter = 0;
    std::string part;               //  "Defeat Brock (Boulder Badge)"
    std::string part_id;            //  "C1_05_BROCK"
    size_t part_number = 0;         //  1-based, of all parts of the story
    size_t part_count = 0;
    size_t step = 0;                //  1-based, in the part
    size_t step_count = 0;
    std::string doing;              //  "Battle: Trainer 4 on ViridianForest"
    //  The last save of this run: where it was, and when (ms since 1970,
    //  0 = not saved since the start).
    std::string saved_at;
    int64_t saved_when = 0;
    //  The badges of the whole story in their order, and which are had.
    std::vector<std::string> badges;
    std::vector<bool> badges_had;
    //  How many were had at the first part of this run (-1: no part yet),
    //  for the badges won in a run (AIPlaysAll_RunStats.h).
    int badges_at_start = -1;
    //  A line while something goes wrong ("Back to the last save, try 2"),
    //  empty when all goes well.
    std::string note;
    int64_t started_when = 0;
    //  Where this run began (its first part; 0 = no part yet), for the
    //  summary at its end (the badges then: badges_at_start).
    size_t first_part_number = 0;
    int first_chapter = 0;
    std::string first_part;
    //  When each badge was won in this run (ms since 1970; 0 = not in this
    //  run: not had, or had at the start).
    std::vector<int64_t> badges_won_when;
};


//  The number of badges had.
size_t badges_had_count(const StoryProgress& progress);

//  "4h 12m", "12m 5s", "45s".
std::string short_duration(int64_t ms);

//  What a run of a story program did, in one line, for Discord and the
//  Twitch chat: "Chapter 3: Lt. Surge to Chapter 5: Koga, 2 new badges
//  (Rainbow at 1h 5m, Soul at 3h 40m), 6/8 badges". Empty before its first
//  part.
std::string story_run_summary(const StoryProgress& progress);

//  The badges a running story program wins, for a message on each:
//  new_badges() gives those won since its last call (their places in
//  "badges"). Not the badges it had at its first part: a new run (another
//  started_when) counts from there.
class BadgeWatch{
public:
    std::vector<size_t> new_badges(const StoryProgress& progress);
private:
    int64_t m_started = 0;
    size_t m_seen = 0;
};


//  The program starts: "badges" are the names of all badges of the story,
//  in the order they are won.
void story_progress_start(const std::string& game, const std::vector<std::string>& badges);
//  A part of the story starts. "badges_had" is how many of the badges of
//  story_progress_start() are had (the first ones).
void story_progress_part(
    int chapter, const std::string& id, const std::string& title,
    size_t number, size_t count, size_t badges_had
);
void story_progress_step(size_t step, size_t count, const std::string& doing);
void story_progress_saved(const std::string& where);
void story_progress_note(const std::string& note);
//  The badge "badge" (one of story_progress_start()'s) is won now: the
//  leader hands it over. Counted at once, for the stream and its clip;
//  the next story_progress_part() counts it as before. Nothing for a badge
//  that is had, or is not one of the story.
void story_progress_badge(const std::string& badge);
//  The program ends: the overlay no longer shows it.
void story_progress_end();

//  What is told now.
StoryProgress story_progress();
//  What was told last, also after the end (running is false then): where a
//  story program was when it ended, for the message to Discord.
StoryProgress last_story_progress();


//  Someone who follows a story program from inside it (AIPlaysAll_StoryRun.h):
//  called on the thread of the program, which goes on when the call returns.
struct StoryMoment{
    enum class Kind{
        SAVED,      //  The game was saved, and the program's files are written.
        FAILED,     //  A step failed: the game is still as the failure left it.
    };
    Kind kind = Kind::SAVED;
    std::string part_id;            //  "C1_05_BROCK": where the program goes on from the last save
    size_t step = 0;                //  1-based, in that part
    std::string why;                //  FAILED: the message of the failure
    std::string picture;            //  FAILED: the kept screen, empty if none
};
//  One follower at a time; empty for none. Not while a story program runs.
void set_story_follower(std::function<void(const StoryMoment& moment)> follower);
void story_moment(const StoryMoment& moment);


//  The programs of this process (ProgramSession.cpp tells), for the card of
//  the stream while none plays (AIPlaysAll_DirectStreamScene.h): whether
//  one runs now, and how the last one ended.
enum class ProgramRunEnd{
    FINISHED,
    STOPPED,        //  Stop was pressed
    FAILED,         //  an error
};
struct ProgramRun{
    bool running = false;
    std::string title;              //  of the last one: "Pokemon FRLG: AutoStory"
    int64_t started_when = 0;       //  ms since 1970; 0 = none started yet
    int64_t ended_when = 0;         //  0 = none ended yet
    ProgramRunEnd end = ProgramRunEnd::FINISHED;
    std::string reason;             //  of an error (or an early end)
};
void program_run_started(const std::string& title);
void program_run_ended(ProgramRunEnd end, const std::string& reason);
ProgramRun program_run();
//  A reason as viewers may read it: its first line, without the "(...)"
//  of the program, at most "max" characters (cut at a word, with "...").
std::string reason_for_viewers(const std::string& reason, size_t max = 90);

//  Ends the progress when it goes out of scope (also when the program
//  stops with an exception).
class StoryProgressScope{
public:
    StoryProgressScope(const std::string& game, const std::vector<std::string>& badges){
        story_progress_start(game, badges);
    }
    ~StoryProgressScope(){
        story_progress_end();
    }
    StoryProgressScope(const StoryProgressScope&) = delete;
    void operator=(const StoryProgressScope&) = delete;
};


//  The badge a part of the story wins, from its title: "Defeat Brock
//  (Boulder Badge)" -> "Boulder", "Lt. Surge: ..., Thunder Badge" ->
//  "Thunder"; empty if none ("Boulder Badge + TM39" counts too, "the badge
//  guards" does not).
std::string badge_of_title(const std::string& title);

//  For the overlay: {"running":true,"game":...,"saved_ago_ms":...}. "now"
//  in ms since 1970.
std::string story_progress_json(const StoryProgress& progress, int64_t now);
//  For a text source of OBS: a few lines (empty while nothing runs).
std::string story_progress_text(const StoryProgress& progress, int64_t now);

//  The resets of a program that goes back to its last save when a step fails
//  (the AutoStories of FRLG and Emerald), and its option "Retries": shown on
//  the right of "Copy for Claude" under the log of the programs page, and in
//  the report that button makes. Counted are the resets back to the save
//  after a failure (and after a deviation of the Twitch chat), not the one
//  that loads the save at the start. Kept when the program ends, until such
//  a program starts again: a report after a stop still has them. Each
//  installation is a process of its own, so each counts its own.
struct RunResets{
    bool known = false;     //  such a program ran since AIPlaysAll started
    bool running = false;
    std::string program;    //  its name in the list: "AutoStory"
    uint64_t resets = 0;
    int retries = -1;       //  the option "Retries"; -1: the program has none
};
void run_resets_start(const std::string& program, int retries);
void run_resets_count();
void run_resets_end();
RunResets run_resets();

//  Starts the count, and ends it when it goes out of scope (also when the
//  program stops with an exception).
class RunResetsScope{
public:
    RunResetsScope(const std::string& program, int retries){
        run_resets_start(program, retries);
    }
    ~RunResetsScope(){
        run_resets_end();
    }
    RunResetsScope(const RunResetsScope&) = delete;
    void operator=(const RunResetsScope&) = delete;
};


//  The names of the programs as the list shows them ("Pokemon FRLG:
//  AutoStory"), by their identifier ("PokemonFRLG:AutoStory"), for the
//  Discord status (the program tracker knows only the identifier). Each
//  program session tells its own when it is made (ProgramSession.cpp).
//  program_title() is empty for an identifier that was not told.
void remember_program_title(const std::string& identifier, const std::string& title);
std::string program_title(const std::string& identifier);


//  The checks of this file: empty if all is well, else a line for each that
//  failed. (Part of the Twitch checks: twitch_test_failures().)
std::string story_progress_test_failures();


}
}
#endif
