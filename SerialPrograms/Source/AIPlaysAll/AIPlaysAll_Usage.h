/*  AIPlaysAll Usage: where the processor goes
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The run health (AIPlaysAll_RunHealth.h) says how much of the processor the
 *  program takes; this says where it goes, per part and per installation, so
 *  that the heavy part can be made lighter (7 December 2026: two installations
 *  on an i5-9500T, the PC at 45% with peaks of 85%).
 *
 *  Two ways of measuring, side by side:
 *
 *  -   By part. A part of the program that takes time (drawing the window,
 *      the picture of the programs page, the frames made ready for the
 *      program, its checks on the picture, reading text, the video kept for
 *      error reports, the card's picture for another installation ...) has a UsageScope around its
 *      work: two readings of the clock, next to free. Many parts share a
 *      thread (the window's thread above all), so only this tells them apart.
 *  -   By thread. Every 10 seconds the processor time of each thread of the
 *      program (Windows: GetThreadTimes; Linux: /proc). Threads that the
 *      program names (usage_name_thread(), and Windows' own thread names)
 *      have their name; the rest are Qt's and Windows' threads (the video of
 *      the graphics card, the capture card, the sound): together "other
 *      threads". This also catches what has no UsageScope.
 *
 *  The run health's thread takes the sample (usage_sample()), every 10 s.
 *  Where it shows:
 *
 *  -   "Copy for Claude" and the test log zip: a block "## Where the
 *      processor goes" (the last 10 s, the last 10 minutes, since the start;
 *      as a part of the whole PC), with a line for each other installation
 *      that runs.
 *  -   Each installation writes its own numbers to usage.json in its folder
 *      (Installations/<n>/, next to status.json), every 10 s: that is how
 *      the report of one installation knows the others.
 *  -   The log: one line every 10 minutes, with the largest parts.
 *  -   The quiet line of the programs page adds the largest part.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_Usage_H
#define PokemonAutomation_AIPlaysAll_Usage_H

#include <stdint.h>
#include <array>
#include <deque>
#include <map>
#include <string>
#include <vector>
#include <QJsonObject>
#include <QString>
#include <QStringList>

class QWidget;

namespace PokemonAutomation{
namespace AIPlaysAll{


enum class UsagePart : int{
    WINDOW = 0,         //  drawing the window (Canvas::paintEvent)
    PAGE_PICTURE,       //  the picture on the programs page (made ready, made smaller)
    PROGRAM_PICTURE,    //  the card's frames made ready for the program (SnapshotManager)
    CHECKS,             //  the program's checks on the picture (visual inference)
    TEXT,               //  reading text in the program (Tesseract, PaddleOCR)
    TEXT_PHONE,         //  reading text of the phone (tesseract.exe, a process of its own)
    HISTORY,            //  the video kept for error reports and shiny clips (StreamHistory)
    PHONE_PICTURES,     //  the phone's pictures unpacked (JPEG from the agent)
    CARD_FEED,          //  the card's picture for another installation (CardFeed)
    STATUS,             //  the status and the miniature for the installations
    WATCH,              //  the run health and this meter
    //  The stream without OBS (AIPlaysAll_DirectStream.h), in its own thread.
    //  The time in that thread: the encoder may wait for the graphics chip,
    //  and the writing for the network (the thread's own processor time is
    //  in the block "Direct stream").
    STREAM_PICTURE,     //  the game's picture scaled into the stream (swscale)
    STREAM_SCENE,       //  the overlay and the chat column drawn and laid on it
    STREAM_ENCODE,      //  H.264 (h264_mf) and AAC
    STREAM_SEND,        //  FLV over RTMPS to Twitch (av_interleaved_write_frame)
    COUNT
};

//  "Drawing the window", ... (English: the report is for Claude).
const char* usage_part_name(UsagePart part);
//  "window", ... (usage.json, the tests).
const char* usage_part_code(UsagePart part);
//  "drawing", ...: short, for the quiet line of the programs page (translated
//  there: lang/<code>/usage.json).
const char* usage_part_short(UsagePart part);


//  Counts the time from here to the end of the scope for "part". Next to free
//  (two readings of the steady clock and two atomic additions).
class UsageScope{
public:
    explicit UsageScope(UsagePart part) noexcept;
    ~UsageScope();
    UsageScope(const UsageScope&) = delete;
    UsageScope& operator=(const UsageScope&) = delete;

private:
    UsagePart m_part;
    int64_t m_start;
};

//  Time that was measured elsewhere: the processor time of a process that the
//  program started (tesseract.exe), in seconds.
void usage_add(UsagePart part, double seconds, uint64_t calls = 1) noexcept;

//  The name of the calling thread in the report ("Log file", "Serial ports").
//  On Windows also the thread's description (a debugger shows it). Threads
//  with the same name are added up (a pool).
void usage_name_thread(const char* name) noexcept;

//  The processor time of a process that the program started (tesseract.exe):
//  opened while it runs, so that its time can be read after it ended.
//  Windows only; elsewhere seconds() is -1.
class UsageProcess{
public:
    explicit UsageProcess(int64_t pid) noexcept;
    ~UsageProcess();
    UsageProcess(const UsageProcess&) = delete;
    UsageProcess& operator=(const UsageProcess&) = delete;
    //  Seconds of processor so far; -1: not known.
    double seconds() const noexcept;

private:
    void* m_handle = nullptr;
};


//  How many threads this program has now; -1: not known here. Next to free.
int64_t usage_thread_count();


//  The window of "widget" is on the screen: visible, not minimized, and on
//  Windows not in a window that is hidden (the main window hides the
//  installations it does not show). A widget that nobody sees need not be drawn.
bool window_on_screen(QWidget* widget);


//  ---- the book: the numbers apart from the clock, for the tests

struct UsageCounters{
    std::array<double, (size_t)UsagePart::COUNT> busy{};     //  seconds
    std::array<uint64_t, (size_t)UsagePart::COUNT> calls{};
};

//  The stream without OBS at one sample (AIPlaysAll_DirectStream.h): the
//  block "Direct stream" of the report and the line of the room that is left.
struct UsageStream{
    bool on = false;            //  live or reconnecting
    bool live = false;          //  live (not reconnecting)
    double fps = 0;             //  pictures a second that went out (the last few seconds)
    int target_fps = 0;
    double kbps = 0;            //  kilobits a second that went out
    int target_kbps = 0;
    uint64_t frames = 0;        //  pictures given to the encoder since the stream started
    uint64_t late = 0;          //  pictures left out since the stream started
    int64_t live_ms = 0;
    QString encoder;            //  "the graphics chip", "the processor"
};

//  The name of the stream's thread (usage_name_thread).
extern const char* const STREAM_THREAD_NAME;

//  One thread at one moment.
struct UsageThread{
    uint64_t id = 0;
    std::string name;       //  empty: no name
    double cpu = 0;         //  seconds since it started
};

class UsageBook{
public:
    //  One sample: "elapsed" seconds since the last, "cores" logical cores,
    //  "program_cpu"/"pc_cpu" in percent of the whole PC (-1: not known), the
    //  counters since the start, and the threads now.
    void add(
        double elapsed, size_t cores, double program_cpu, double pc_cpu,
        const UsageCounters& counters, const std::vector<UsageThread>& threads
    );

    size_t samples() const{ return m_count; }

    //  The stream at the last sample (call it after add()).
    void add_stream(const UsageStream& stream);
    //  The block "Direct stream" (with its title); empty when the stream did
    //  not run in the last 10 minutes.
    QStringList stream_lines() const;
    //  One line: how much of the PC is left, and whether that is enough.
    QString room_line() const;

    //  The block of the report without its title.
    QStringList report_lines() const;
    //  The line for the log every 10 minutes.
    std::string log_line() const;
    //  The largest part of the last minute ("Drawing the window 6%"); empty: none above 1%.
    QString largest_part() const;
    //  The same as a part and a percent; false: none above 1%.
    bool largest(UsagePart& part, double& percent) const;
    //  What usage.json says of this installation.
    QJsonObject to_json() const;
    //  One line for another installation, from its usage.json.
    static QString other_line(const QString& name, const QJsonObject& usage);

    //  A row: a part or a group of threads, as a percent of the whole PC.
    struct Row{
        QString name;
        double last = 0;    //  the last sample
        double recent = 0;  //  the last 10 minutes
        double all = 0;     //  since the start
        double calls = 0;   //  a second, the last 10 minutes (parts only)
        double ms_each = 0; //  the last 10 minutes (parts only)
    };
    std::vector<Row> part_rows() const;
    std::vector<Row> thread_rows() const;

private:
    struct Sample{
        double elapsed = 0;
        size_t cores = 1;
        double program_cpu = -1;
        double pc_cpu = -1;
        std::array<double, (size_t)UsagePart::COUNT> busy{};
        std::array<uint64_t, (size_t)UsagePart::COUNT> calls{};
        std::map<std::string, double> threads;      //  seconds of each group
        UsageStream stream;
        uint64_t stream_frames = 0;                 //  in these 10 s
        uint64_t stream_late = 0;
    };
    static std::string group_of(const UsageThread& thread);
    double pct(double seconds, double elapsed, size_t cores) const;

    size_t m_count = 0;
    bool m_have_counters = false;
    UsageCounters m_last_counters;
    std::map<uint64_t, double> m_last_threads;      //  id -> seconds at the last sample
    std::deque<Sample> m_recent;                    //  the last 10 minutes
    Sample m_all;                                   //  since the start (elapsed added up)
    double m_program_all = 0;                       //  percent x seconds, for the average
    double m_program_seconds = 0;
    double m_pc_all = 0;
    double m_pc_seconds = 0;
    UsageStream m_last_stream;
};


//  ---- the meter of this program

//  The run health's thread, every 10 s (AIPlaysAll_RunHealth.cpp).
//  The memory too, for usage.json (what the overview of the installations shows).
void usage_sample(
    double elapsed, size_t cores, double program_cpu, double pc_cpu,
    uint64_t program_memory = 0, uint64_t pc_used = 0, uint64_t pc_total = 0
);
//  The block "## Where the processor goes" (with the title), with the other
//  installations; empty when nothing was measured.
QStringList usage_report_lines();
//  The line for the log (every 10 minutes); empty when nothing was measured.
std::string usage_log_line();
//  The largest part of the last minute, for the quiet line of the programs
//  page; false: none above 1%.
bool usage_largest_part(UsagePart& part, double& percent);

int usage_tests(QStringList& report);


}
}
#endif
