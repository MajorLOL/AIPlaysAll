/*  AIPlaysAll: which parts of a program fail, and what that costs
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  A program can run for days while one part of it never works, without a
 *  sign of it: the rest goes on, so it is not stuck
 *  (AIPlaysAll_StuckWatch.h), and it does not stop. December 2026: the FRLG
 *  AutoStory looked 14.6 hours for a NIDORAN that was caught already; the
 *  Pokemon GO bot tapped its way to Team GO Rocket 87 times without one
 *  fight, and left the GO Battle League without a battle for a week.
 *
 *  The programs tell here, from any thread, how each go at a part went:
 *
 *    - it worked;
 *    - it failed, with why;
 *    - there was nothing to do (every egg is in an incubator already), or
 *      it was cut short: that costs time, and says nothing about whether
 *      the part works.
 *
 *  What comes of it:
 *
 *    - at the end of a run, a block in the log: the parts that failed, the
 *      time that went into it, the reasons, and how often in a row. The
 *      message to Discord about the end has the first of them, the panel
 *      Runs has them per run and per day, week or all (AIPlaysAll_RunStats.h),
 *      and "Copy for Claude" has them too;
 *    - a warning in the log and to Discord when a part failed 5 times in a
 *      row (an option), again at 10, 20, 40 ...; and once when it works
 *      again. The row goes on over the runs, in a file of the installation: a
 *      part that is tried twice a run fails unseen otherwise.
 *
 *  Programs that tell nothing here (those of Pokemon Automation) are
 *  followed by their counters: "Errors" that goes up while nothing else does.
 *
 *  Counts, CounterWatch and the texts are the pure part, for the test.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_PartCounts_H
#define PokemonAutomation_AIPlaysAll_PartCounts_H

#include <stdint.h>
#include <map>
#include <optional>
#include <string>
#include <vector>
#include <QJsonArray>
#include <QJsonObject>
#include <QString>

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace PartCounts{


enum class Outcome{
    WORKED,
    FAILED,
    NOTHING,        //  nothing to do, or cut short: no sign either way
};
enum class Kind{
    NORMAL,         //  should work each time
    LUCK,           //  fails now and then by itself (a ball, a tap on something that moves): told after LUCK_FACTOR times as many, that cost LUCK_LOST_MS
};
const uint64_t LUCK_FACTOR = 4;
const int64_t LUCK_LOST_MS = 10 * 60 * 1000;
//  The option's default: so many failures in a row are told.
const uint16_t STANDARD_LIMIT = 5;


//  ---- The counts (pure)

struct Reason{
    std::string text;
    uint64_t count = 0;
};
struct Part{
    std::string name;               //  "Team GO Rocket battle"
    Kind kind = Kind::NORMAL;
    uint64_t worked = 0;
    uint64_t failed = 0;
    uint64_t nothing = 0;
    int64_t worked_ms = 0;
    int64_t failed_ms = 0;
    int64_t nothing_ms = 0;
    //  The failures since it last worked, those of earlier runs too.
    uint64_t row = 0;
    int64_t row_ms = 0;
    int64_t row_since = 0;          //  ms since 1970; 0: none
    std::vector<Reason> reasons;    //  the most common first
};
//  How many failures in a row are told for this kind (0: never).
uint64_t limit_of(Kind kind, uint64_t limit);
//  Does the part keep failing: so often in a row, and for LUCK at such a cost?
bool keeps_failing(const Part& part, uint64_t limit);

struct Alert{
    bool works_again = false;       //  else: it keeps failing
    std::string program;
    std::string part;
    uint64_t failures = 0;          //  in a row
    int64_t lost_ms = 0;
    int64_t since = 0;              //  the first of them, ms since 1970
    std::string why;                //  the last reason
};

//  A reason as it is kept: one line, not too long.
std::string clean_reason(const std::string& reason);
//  Reasons with the same key are the same one: without numbers, and without
//  what stands between brackets (what was read on the screen).
std::string reason_key(const std::string& reason);

class Counts{
public:
    //  A run starts: the counts are empty, the rows of failures stay.
    void start(const std::string& program);
    //  A go at "part" ended. "now" in ms since 1970; "limit": the option (0:
    //  no alerts).
    std::optional<Alert> note(
        const std::string& part, Outcome outcome, Kind kind,
        const std::string& why, int64_t took_ms, int64_t now, uint64_t limit
    );
    //  The failure that was just noted took a whole run of "ran_ms", and how
    //  long the longest of the row ran (0: no row).
    void failed_after(const std::string& part, int64_t ran_ms);
    int64_t longest_failure(const std::string& part) const;
    const std::string& program() const{ return m_program; }
    //  The parts of this run: the most time lost first, then the most failures.
    std::vector<Part> parts() const;

    //  The rows of failures, for the file. Not those of parts that were not
    //  tried for ROW_DAYS.
    QJsonObject rows_json(int64_t now) const;
    void load_rows(const QJsonObject& json, int64_t now);

private:
    struct Row{
        uint64_t failures = 0;
        int64_t lost_ms = 0;
        int64_t since = 0;
        int64_t last = 0;
        uint64_t told = 0;          //  how many there were at the last alert (0: none yet)
        int64_t longest_ms = 0;     //  failed_after()
    };
    struct Item{
        Part part;
        std::map<std::string, Reason> reasons;  //  by their key
    };
    std::string m_program;
    std::map<std::string, Item> m_items;
    std::map<std::string, std::map<std::string, Row>> m_rows;   //  program -> part
};
const int64_t ROW_DAYS = 30;

//  The most time lost first, then the most failures, then by name; those that
//  never failed last.
bool fails_more(const Part& a, const Part& b);
void sort_parts(std::vector<Part>& parts);
//  Adds the counts of "part" to "total" (the row is not added).
void add_counts(Part& total, const Part& part);

//  Follows the counters of a program that tells nothing itself. It got
//  something done when a counter went up that is not one of its tries, or
//  when it got through so many tries after an error: a program that fails each
//  time makes one new try per error, but many steps (a turn, a press).
class CounterWatch{
public:
    struct Step{
        uint64_t errors = 0;        //  so many more errors
        bool worked = false;        //  and something got done (after them)
    };
    Step step(const std::map<std::string, uint64_t>& counters);
    void reset();
private:
    std::map<std::string, uint64_t> m_last;
    std::map<std::string, uint64_t> m_tries;    //  per counter, since the last error
};
const uint64_t TRIES_THAT_WORK = 2;
const uint64_t STEPS_THAT_WORK = 20;


//  ---- As text and as JSON (pure)

//  "Team GO Rocket battle: failed 7 of 7 times (21 min), 12 in a row since
//  2026-12-21 14:05. Why: ... (6x), ... (1x)"
std::string part_text(const Part& part);
//  The block at the end of a run: empty when no part was told.
std::vector<std::string> block(const std::vector<Part>& parts);
//  The first "most" that failed, one a line, for a message.
std::string short_list(const std::vector<Part>& parts, size_t most = 3);
std::string alert_title(const Alert& alert);
std::vector<std::pair<std::string, std::string>> alert_fields(const Alert& alert, const std::string& installation);

//  The parts of a run in the list of the runs.
QJsonArray to_json(const std::vector<Part>& parts);
std::vector<Part> from_json(const QJsonArray& json);


//  ---- The run that goes on (any thread)

//  A program starts and ends (ProgramSession::run_program()). At the end the
//  block goes to the log; "why": the error it stopped by. "stats": its
//  counters.
enum class End{
    FINISHED,
    STOPPED,        //  by the person: says little when it ran shorter than the runs that failed
    FAILED,
};
void run_started(const std::string& program);
void run_ended(End end, const std::string& why, int64_t ran_ms, const std::string& stats);
//  This program tells its parts itself: its counters are not followed. (Its
//  first note() says so too.)
void tells_its_parts();

//  A go at a part ended. Ignored while no program runs, and in the tests.
void note(
    const std::string& part, Outcome outcome, const std::string& why = std::string(),
    int64_t took_ms = 0, Kind kind = Kind::NORMAL
);

//  Every few seconds: the counters of the program that runs.
void watch_counters(const std::string& stats);
//  What has to be told since the last call.
std::vector<Alert> take_alerts();

//  The run that goes on, or the last one.
struct RunParts{
    bool known = false;             //  a program ran since AIPlaysAll started
    bool running = false;
    std::string program;            //  "Pokemon FRLG: AutoStory"
    std::vector<Part> parts;
};
RunParts run_parts();
//  The part of it that keeps failing: the one that cost the most time. Empty
//  name: none.
Part failing_now(std::string& program);


//  Times one go at a part and tells how it went. Not told how: the go does
//  not count (the program was stopped in the middle of it).
class Go{
public:
    explicit Go(std::string part, Kind kind = Kind::NORMAL);
    ~Go();
    Go(const Go&) = delete;
    void operator=(const Go&) = delete;

    void worked(){ m_outcome = Outcome::WORKED; }
    void failed(const std::string& why){ m_outcome = Outcome::FAILED; m_why = why; }
    //  Failed by Kind::LUCK, whatever the kind of the part (a lost battle).
    void failed_by_luck(const std::string& why){ m_kind = Kind::LUCK; failed(why); }
    void nothing(){ m_outcome = Outcome::NOTHING; }

private:
    std::string m_part;
    Kind m_kind;
    int64_t m_start;
    std::optional<Outcome> m_outcome;
    std::string m_why;
};


//  The rules, the texts and the file, checked. Returns the failures. (Part of
//  the check of the panel Runs.)
int run_self_check(QString& log);


}
}
}
#endif
