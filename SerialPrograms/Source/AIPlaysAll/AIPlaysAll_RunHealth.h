/*  AIPlaysAll Run Health
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Whether nothing strange happens during a run: every 10 seconds a thread of
 *  its own measures the program's memory and the PC's, the processor of the
 *  program and of the PC, the program's threads and handles (and GDI objects
 *  on Windows), the free room on the disk and the frames a second of the
 *  capture card and of the phone's picture. It costs next to nothing: a few
 *  calls to the system, no pictures.
 *
 *  -   The log gets one line every 10 minutes (the memory watch of
 *      AIPlaysAll_MemoryWatch did that for the memory only), and an orange
 *      line as soon as something runs away (the rules: HealthRules), once
 *      for each kind in a run.
 *  -   "Copy for Claude" and the test log zip get a block "## Run health"
 *      (start, highest, now of each, and the warnings); the zip also gets
 *      run-health.csv, one row a minute. A tester sends it along without
 *      doing anything for it.
 *  -   Co-op (AIPlaysAll_RemotePlay.h): the delay of each of players 2, 3
 *      and 4 (the line for a friend over the internet, gamepad to board for
 *      a gamepad here) goes into the samples, the report and the CSV, with a
 *      warning when it stays high for a minute.
 *  -   The programs page shows one quiet line next to the title of the log
 *      ("RAM 812 MB, CPU 23%, 60 fps"), orange while a warning holds, with a
 *      lamp in front of it (HealthLamp): green while the PC keeps up, amber
 *      when it gets close, red when it does not (the processor full, the
 *      card's frames gone down, presses missed). The reaction time of the
 *      last reaction test of AI Plays (ClaudePlays-Steadiness.json: median
 *      and p99) goes into the lamp and the line as well.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_RunHealth_H
#define PokemonAutomation_AIPlaysAll_RunHealth_H

#include <stdint.h>
#include <set>
#include <string>
#include <vector>
#include <QJsonObject>
#include <QString>
#include <QStringList>

namespace PokemonAutomation{

struct VideoFrameListener;

namespace AIPlaysAll{


//  One measurement. -1 (or 0 for the totals): not known on this system.
struct HealthSample{
    double t = 0;                   //  seconds since the watch started
    qint64 msec = 0;                //  the clock (ms since the epoch), for the times shown
    uint64_t program_memory = 0;    //  bytes in RAM (working set)
    uint64_t program_committed = 0; //  bytes committed (what a leak grows)
    uint64_t pc_used = 0;           //  bytes of RAM in use on the PC
    uint64_t pc_total = 0;
    double program_cpu = -1;        //  percent of the whole PC (all cores)
    double pc_cpu = -1;             //  percent
    int64_t threads = -1;
    int64_t handles = -1;           //  Windows: handles; Linux: open files
    int64_t gdi = -1;               //  Windows: GDI objects (at most 10,000 a program)
    int64_t disk_free = -1;         //  bytes free on the disk of the program
    double card_fps = -1;           //  0: no frames now; -1: never had a card
    double phone_fps = -1;          //  pictures of the phone a second; -1: none
    //  Co-op, players 2, 3 and 4: how each plays (0: nobody, 1: a friend over
    //  the internet, 2: a gamepad of this PC) and their delay in ms (-1: not known).
    int coop_kind[3] = {0, 0, 0};
    double coop_ms[3] = {-1, -1, -1};
};

enum class HealthWarning{
    MEMORY_GROWS,       //  the program's memory keeps on growing
    PC_MEMORY_FULL,     //  the PC's memory above 90% for 2 minutes
    PC_CPU_FULL,        //  the PC's processor above 95% for 5 minutes
    THREADS_GROW,       //  the program's threads keep on growing
    HANDLES_GROW,       //  its handles or GDI objects keep on growing (or GDI near the limit)
    DISK_LOW,           //  less than 2 GB free
    CARD_FPS_LOW,       //  the card gives less than half its normal frames for 30 s
    COOP_DELAY_HIGH,    //  a co-op player's delay high for a minute
};

//  "memory_grows", ... (the CSV, the tests).
const char* health_warning_code(HealthWarning warning);

//  The last reaction test of AI Plays (ClaudePlays_Calibrate.h, steadiness):
//  from the moment the button goes down until the picture changed.
struct ReactionTime{
    bool known = false;
    std::string console;    //  the console and the kind of controller: "switch wired"
    std::string date;       //  "2026-12-24 22:51"
    int presses = 0;
    int missed = 0;
    int median_ms = 0;
    int p99_ms = 0;
    bool passed = false;    //  no press missed, and p99 close to the median
};
//  An entry of ClaudePlays-Steadiness.json says from where its times count
//  ("from": "press"). One without that is from before 24 December 2026: its
//  times count from the end of a press of 150 ms, so most say about 1 ms. It
//  cannot be compared and is left out.
extern const char* const REACTION_COUNTS_FROM;
extern const char* const REACTION_FROM_PRESS;
bool reaction_from_press(const QJsonObject& entry);
//  The newest entry of ClaudePlays-Steadiness.json (console and kind of
//  controller -> {passed, presses, missed, median_ms, p99_ms, date, from});
//  not known when it has none that counts from the press.
ReactionTime newest_reaction(const QJsonObject& saved);

//  The lamp in front of the line of the programs page.
enum class HealthLamp{
    NONE,       //  nothing measured yet
    GREEN,      //  the PC keeps up
    AMBER,      //  close: the processor above 85%, the card below 3/4 of its frames, the reaction not steady, a warning
    RED,        //  it does not: the processor full, the card's frames halved, the PC's memory full, presses missed
};
const char* health_lamp_name(HealthLamp lamp);  //  "green", ...


//  The rules and the summary, apart from the clock and the system calls, so
//  that the tests can feed them samples.
class HealthRules{
public:
    //  The warnings that start with this sample (each kind once in a run).
    std::vector<HealthWarning> add(const HealthSample& sample);
    //  A new run: each warning may come again.
    void new_run(const std::string& program);

    //  The English line for the log, with what made "warning" go off.
    std::string warning_text(HealthWarning warning) const;
    //  The line for the log every 10 minutes.
    std::string log_line() const;
    //  The block of the debug report, without its title.
    QStringList summary_lines() const;
    //  One row a minute (the last 48 hours), with a header.
    QString csv() const;
    //  The quiet line of the programs page ("RAM 812 MB, CPU 23%, 60 fps");
    //  empty before the first sample. "warning": something runs away now.
    QString status_text(bool& warning) const;
    //  The lamp, and in "why" what made it so (English, for the report).
    HealthLamp lamp(std::string& why) const;

    void set_reaction(const ReactionTime& reaction){ m_reaction = reaction; }
    const ReactionTime& reaction() const{ return m_reaction; }

    size_t samples() const{ return m_count; }
    const HealthSample& last() const{ return m_last; }

private:
    struct Stat{
        double first = 0;
        double low = 0;
        double high = 0;
        double now = 0;
        double sum = 0;
        size_t count = 0;
        void add(double value);
    };
    //  One point a minute of what can leak, for "keeps on growing".
    struct Minute{
        double t;
        double committed;
        double threads;
        double handles;
        double gdi;
    };
    struct Fired{
        HealthWarning warning;
        qint64 msec;
        std::string text;
    };
    struct Row{
        HealthSample sample;
        double program_cpu_sum = 0;
        double pc_cpu_sum = 0;
        int cpu_count = 0;
    };

    bool minute_ago(double Minute::*field, double minutes_ago, double& value) const;
    bool keeps_growing(double Minute::*field, double at_least, double factor) const;
    static bool held_for(bool now, double& since, double t, double seconds);
    void fire(HealthWarning warning, std::vector<HealthWarning>& out);

    HealthSample m_first;
    HealthSample m_last;
    size_t m_count = 0;
    Stat m_program_memory, m_program_committed, m_pc_memory_pct;
    Stat m_program_cpu, m_pc_cpu;
    Stat m_threads, m_handles, m_gdi, m_disk, m_card, m_phone;
    Stat m_coop[3];
    int m_coop_kind[3] = {0, 0, 0};     //  the last way each player played
    double m_coop_high_since[3] = {-1, -1, -1};
    int m_coop_high_player = -1;        //  the seat of the last warning
    std::vector<Minute> m_minutes;      //  the last 61 minutes
    Minute m_floor{-1, -1, -1, -1, -1}; //  the lowest of each after the warm-up (t < 0: none yet)
    double m_next_minute = 0;
    double m_pc_memory_since = -1;
    double m_pc_cpu_since = -1;
    double m_card_low_since = -1;
    std::vector<double> m_card_recent;  //  the last 10 minutes of frames a second (above 0)
    double m_card_normal = 0;
    std::set<HealthWarning> m_fired_in_run;
    std::set<HealthWarning> m_active;   //  fired, and its cause holds still
    std::vector<Fired> m_fired;         //  all, for the report
    std::vector<std::string> m_runs;    //  "17:46 FRLG AutoStory"
    std::vector<Row> m_rows;
    Row m_row;
    ReactionTime m_reaction;
};


//  The watch of this program: started once by start_memory_watch() (Main.cpp).
void start_run_health();
//  The programs page starts a program.
void run_health_new_run(const std::string& program);
//  For a VideoSession (add_frame_listener): counts the frames of the card.
VideoFrameListener& run_health_frame_listener();
//  A frame of the capture card ("stream_time_us": its time in the stream, -1:
//  none; a frame handed on twice counts once).
void run_health_card_frame(qint64 stream_time_us);
//  A picture of the phone came.
void run_health_phone_frame();

//  The block "## Run health" of a debug report (with the title); empty when
//  nothing was measured (a test run).
QStringList run_health_report_lines();
//  run-health.csv for the test log zip; empty when nothing was measured.
QString run_health_csv();
//  The quiet line of the programs page; empty: nothing to show.
QString run_health_status(bool& warning);
//  The same, with the lamp in front of it and the reaction time (not known:
//  reaction.known is false). One lock for all of it: the page calls it when
//  it paints, which is cheap (no system calls, no file).
QString run_health_status(bool& warning, HealthLamp& lamp, ReactionTime& reaction);
//  A reaction test of AI Plays was just done (ClaudePlays_Measure.cpp).
void run_health_reaction(const ReactionTime& reaction);

//  This process's processor time so far, in seconds (-1: not known), and
//  the logical processors of the PC: for a process without run health (the
//  main window, AIPlaysAll_Host.cpp), whose overview shows what it uses.
double run_health_process_seconds();
size_t run_health_cores();

int run_health_tests(QStringList& report);


}
}
#endif
