/*  AIPlaysAll: the statistics of the runs
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Every program that ends (ProgramSession::run_program(), next to the
 *  message to Discord) leaves one line in UserSettings/AIPlaysAll-Runs.jsonl
 *  in the folder of installation 1, so that the runs of all installations
 *  are in one list: when it ended, how long it ran, how it ended (done,
 *  stopped, an error and which), the badges a story program won, the
 *  shinies of its counters and the resets back to the save.
 *
 *  The panel "Runs" (the button next to "Copy for Claude" on the programs
 *  page) shows the totals of a day, a week or all runs, the runs
 *  themselves, and what failed in them (AIPlaysAll_PartCounts.h).
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_RunStats_H
#define PokemonAutomation_AIPlaysAll_RunStats_H

#include <stdint.h>
#include <map>
#include <string>
#include <vector>
#include <QJsonObject>
#include <QString>
#include "AIPlaysAll_PartCounts.h"

class QWidget;

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace RunStats{


enum class End{
    FINISHED,   //  done (also "finished early")
    STOPPED,    //  Stop was pressed
    FAILED,     //  stopped by an error
    MISSED,     //  ended by itself, without reaching its goal (AI Plays)
};

struct Run{
    int64_t ended = 0;          //  ms since 1970
    int64_t ran_ms = 0;
    std::string program;        //  "Pokemon FRLG: AutoStory"
    std::string installation;   //  empty: installation 1
    std::string id;             //  "PokemonFRLG:AutoStory"; empty: a run of before January 2027
    std::string settings;       //  the key of its options (AIPlaysAll_TimeLeft.h)
    End end = End::FINISHED;
    std::string reason;         //  the error, why it finished early, or why the goal was not reached
    std::string counters;       //  "Encounters: 120 - Shinies: 1"
    uint64_t shinies = 0;
    int64_t resets = -1;        //  -1: the program has none
    int badges_won = 0;
    int badges_had = -1;        //  -1: not a story program
    std::string where;          //  the part of the story it was in
    std::vector<PartCounts::Part> parts;    //  how its parts went
};

//  "Encounters: 1,234 - Shinies: 2" -> {Encounters: 1234, Shinies: 2}.
std::map<std::string, uint64_t> parse_counters(const std::string& stats);
//  The counters with "shiny"/"shinies" in their name ("Non-Shiny" and
//  "Not Shiny" do not count).
uint64_t shinies_of(const std::map<std::string, uint64_t>& counters);

QJsonObject to_json(const Run& run);
Run from_json(const QJsonObject& json);

struct Totals{
    size_t runs = 0;
    size_t finished = 0;
    size_t stopped = 0;
    size_t failed = 0;
    size_t missed = 0;
    int64_t ran_ms = 0;
    int badges = 0;
    uint64_t shinies = 0;
    uint64_t resets = 0;
};
//  The runs that ended at or after "since" (ms since 1970; 0: all).
Totals totals(const std::vector<Run>& runs, int64_t since);
//  "Runs today: 3 · 5 h 12 min · Badges: 2 · Shinies: 1 · Errors: 1 · Resets: 4"
QString totals_text(const Totals& totals);

//  What failed in the runs that ended at or after "since", the most time lost
//  first: each part of each program (and installation) added up. Its row of
//  failures is that of the last run that had the part.
struct Failing{
    std::string program;
    std::string installation;
    PartCounts::Part part;
};
std::vector<Failing> failing_parts(const std::vector<Run>& runs, int64_t since);

//  "5 h 12 min", "12 min", "40 s"
QString duration_text(int64_t ms);

//  The name of this installation in the list: empty for installation 1.
std::string installation_name();

//  The file of the list.
QString runs_path();
//  Oldest first. Lines that are not a run are skipped.
std::vector<Run> read_runs(const QString& path);
//  Adds the run (the list keeps the last 1000).
bool append_run(const QString& path, const Run& run);

//  A program that ends by itself without having reached what it was started for
//  (AI Plays: the goal) says so just before, from its own thread, with the
//  reason. Its run is then listed as that and not as done.
void goal_was_missed(const std::string& why);
//  For ProgramSession, on that same thread: the reason, once. Empty: nobody
//  said so since the last time.
std::string take_goal_missed();

//  A program ended (ProgramSession::run_program(), from the program's
//  thread). Not in a run of the tests.
void record_program_end(
    const std::string& title, End end, const std::string& reason,
    const std::string& stats, int64_t ran_ms
);

//  The panel "Runs".
QWidget* make_runs_panel(QWidget* parent);

//  The counters, the file and the totals, checked. Returns the failures.
int run_runs_self_check(QString& log);


}
}
}
#endif
