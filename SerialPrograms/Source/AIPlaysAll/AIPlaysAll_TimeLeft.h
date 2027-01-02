/*  AIPlaysAll: how long a program still takes
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Learned from the player's own earlier runs (AIPlaysAll_RunStats.h), so it
 *  is the same for every program, also for those of Pokemon Automation that
 *  know nothing of it. What a run can say of its end differs:
 *
 *    - it ends by itself: as long as the earlier ones that ended by
 *      themselves, those with the same options first. Of those that took
 *      longer than this one does by now, the middle of what they still had to
 *      go; when they differ much, from the quarter to the three quarters;
 *    - a story: the time of each of its parts, added up over the parts that
 *      still come. A part that was never played counts as the average one.
 *      The times are in UserSettings/AIPlaysAll-StoryTimes.jsonl, a line for
 *      each piece of a part, so that a part that is played in two evenings
 *      counts as one;
 *    - luck (a shiny hunt, a reset for good stats): what is over does not
 *      count, each try is as good as the last. All the time of the earlier
 *      runs, those that were stopped too, for each time it came;
 *    - a limit of the program itself (Pokemon GO Auto play): at most so long;
 *    - it always went on until Stop: then it says that.
 *
 *  from_runs() and from_story() are the pure part, for the test. Nothing is
 *  written in a run of the tests.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_TimeLeft_H
#define PokemonAutomation_AIPlaysAll_TimeLeft_H

#include <stddef.h>
#include <stdint.h>
#include <optional>
#include <string>
#include <utility>
#include <vector>
#include <QJsonObject>
#include <QString>

namespace PokemonAutomation{

class UnitTestDatabase;

namespace AIPlaysAll{

namespace RunStats{
    struct Run;
}

namespace TimeLeft{


enum class Kind{
    UNKNOWN,        //  nothing to go by yet
    ENDS,           //  by itself, in low_ms to high_ms
    STORY,          //  part_ms for this part, low_ms to high_ms for all that comes
    LUCK,           //  once every low_ms on average
    UNTIL_STOP,     //  the earlier runs all went on until Stop
    LONGER,         //  this run takes longer than all earlier ones, which took about low_ms
};
struct Estimate{
    Kind kind = Kind::UNKNOWN;
    int64_t low_ms = -1;        //  -1: not known
    int64_t high_ms = -1;       //  the same as low_ms: one number
    int64_t part_ms = -1;       //  STORY; 0: this part takes longer than it did before
    bool at_most = false;       //  ENDS: a limit of the program, it can be done sooner
    bool rough = false;         //  STORY: most of what comes was never played, and counts as the average part
    bool story = false;         //  UNKNOWN: of a story
    size_t runs = 0;            //  ENDS, LUCK and LONGER: learned from so many runs

    bool operator==(const Estimate&) const = default;
};


//  ---- From the runs (pure)

struct Asked{
    std::string id;             //  the identifier, "PokemonFRLG:AutoStory"
    std::string title;          //  "Pokemon FRLG: Auto Story"; may be empty when nothing of it runs
    std::string name;           //  "Auto Story"
    std::string installation;   //  as in the list of the runs: empty is installation 1
    std::string settings;       //  settings_key() of its options; empty: not known
    int64_t ran_ms = 0;         //  so far; 0: it does not run
};
//  Is it a run of that program? (The runs of before January 2027 have no
//  identifier: those go by their name.)
bool same_program(const RunStats::Run& run, const Asked& asked);
//  Does a program of this name wait for luck?
bool is_luck(const std::string& name);
Estimate from_runs(const std::vector<RunStats::Run>& runs, const Asked& asked);

//  The options of a program (their JSON) as a short key: without those of the
//  notifications, which do not change how long it takes.
std::string settings_key(const std::string& options_json);


//  ---- From the parts of a story (pure)

//  A stretch of time in one part of a story.
struct Piece{
    int64_t ended = 0;          //  ms since 1970
    std::string game;           //  "Pokemon FireRed: Auto Story"
    std::string installation;
    std::string part;           //  its id, or its title when it has none
    size_t number = 0;          //  1-based, of "count" parts
    size_t count = 0;
    int64_t ms = 0;
    bool from_start = true;     //  it began at the first step of the part
    bool done = false;          //  the part was done at the end of it
};
QJsonObject to_json(const Piece& piece);
Piece piece_from_json(const QJsonObject& json);

struct StoryNow{
    std::string game;
    std::string installation;
    std::string part;
    std::string title;
    size_t number = 0;
    size_t count = 0;
    int64_t ms = 0;             //  in this part, in this run
    double begun_at = 0;        //  how far the part was when this run came to it, 0 to 1
};
//  "runs": for the time of this part in the runs of before the pieces were
//  kept (AIPlaysAll_PartCounts.h has it by its title).
Estimate from_story(const std::vector<Piece>& pieces, const std::vector<RunStats::Run>& runs, const StoryNow& now);


//  ---- The run that goes on (any thread)

//  ProgramSession::run_program(). The end comes after the run is in the list.
void run_started(const std::string& id, const std::string& title, const std::string& options_json);
void run_ended(bool finished);
//  The identifier and the settings_key() of the run that goes on, for the list.
std::pair<std::string, std::string> run_key();

//  AIPlaysAll_StoryProgress.h
void story_started(const std::string& game);
void story_part(const std::string& id, const std::string& title, size_t number, size_t count);
void story_step(size_t step, size_t count);
void story_ended();

//  The program knows it itself: a hunt has a shiny once every so long at this
//  pace (AIPlaysAll_HuntPace.h), or it stops at the latest at this time (ms
//  since 1970). 0: no longer. Ignored while no program runs.
void tell_average(int64_t ms);
void tell_latest_end(int64_t when);

//  Of the program that runs here.
Estimate now();
//  Of a program that does not run: how long it takes. Only ENDS, LUCK or UNKNOWN.
Estimate usual(const std::string& id, const std::string& name);
//  For the pictures of the self-check: now() and usual() say this.
void show_sample(const std::optional<Estimate>& estimate);

//  The list of the runs is cleared: the times of the stories too.
void forget_story_times();


//  ---- In words, in the language of the interface

//  "45 min", "3 h 20 min", "31 h": not more exact than it is.
QString about(int64_t ms);
//  One line while it runs: "About 45 min left, until about 14:20". "now" in ms
//  since 1970.
QString line(const Estimate& estimate, int64_t now);
//  Only how long, where there is little room: "~45 min left". Empty when that
//  is not known.
QString short_line(const Estimate& estimate);
//  Before it starts: "Takes about 45 min, from your last 5 runs". Empty when
//  that is not known.
QString usual_line(const Estimate& estimate);
//  The numbers with their words, "~45 min" and "still to go, until about 14:20": none
//  when there is no number, then line() says why.
std::vector<std::pair<QString, QString>> numbers(const Estimate& estimate, int64_t now);

//  From one installation to another (the report of what plays in it).
QJsonObject to_json(const Estimate& estimate);
Estimate estimate_from_json(const QJsonObject& json);


void add_tests_TimeLeft(UnitTestDatabase& database);


}
}
}
#endif
