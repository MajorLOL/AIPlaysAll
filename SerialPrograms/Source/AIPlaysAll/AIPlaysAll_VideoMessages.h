/*  AIPlaysAll Video Messages
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The messages of a program in the log on the video (the one that "Log" in
 *  the menu "Overlays" of a console shows), for every program with a video,
 *  with a level that the player chooses. Before, only what a program put there
 *  itself with add_log() came on the video, and most programs do that for a
 *  few lines only.
 *
 *  Nothing in a program changes: what it writes in the log goes to the global
 *  logger as always, and this listens there while a program runs. A line of
 *  "[Console 0]" goes to the video of that console, a line of "[Program]" (the
 *  program as a whole) to the videos of all its consoles, as Pokemon
 *  Automation does with "- Starting Program -". Other lines (the program's
 *  window, downloads, Discord, Twitch) are not of the program, and stay away.
 *
 *  What a line is worth goes by its level and its color, because that is how
 *  the programs mark their lines (kind_of()):
 *
 *    - Error: the level Error or Critical, or red;
 *    - Warning: the level Warning, or orange;
 *    - Main: a color that makes it stand out (blue, green, yellow, cyan,
 *      magenta). Purple is not one: the detectors use it for each thing that
 *      they see, 17 lines a minute in a shiny hunt;
 *    - Stats: the counts of the program ("Current Stats: Encounters: 12"),
 *      which nearly every program writes after each result, in no color;
 *    - Detail: the rest;
 *    - Never: not on the video at any level: the levels Debug and Verbose, the presses of
 *      the controller, the measurements of how long the detectors take.
 *
 *  A line is made fit for the picture first: its first line only, without tags,
 *  with keys, passwords and the name of the Windows account taken out
 *  (AIPlaysAll_Scrub.h: the video can be on a stream), and cut in rows that fit
 *  in the box of that log. The same line again is counted ("(x13)"), a flood is
 *  held back and counted, and what the program puts on the video itself at the
 *  same moment is not said twice (MessageFilter).
 *
 *  Threads: a line of the log comes from any thread, and that thread may hold
 *  any lock. So all that happens there is a look at the level and the color,
 *  and a copy into a short queue; its lock is held for nothing else. A thread
 *  of its own per console does the rest four times a second, only when there is
 *  something. It writes nothing in the log itself.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_VideoMessages_H
#define PokemonAutomation_AIPlaysAll_VideoMessages_H

#include <stddef.h>
#include <deque>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <thread>
#include <vector>
#include "Common/Cpp/Color.h"
#include "Common/Cpp/Time.h"
#include "Common/Cpp/Concurrency/AsyncTask.h"
#include "Common/Cpp/Concurrency/ConditionVariable.h"
#include "Common/Cpp/Concurrency/Mutex.h"
#include "Common/Cpp/Logging/LogLevel.h"
#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/VideoPipeline/VideoOverlaySession.h"
#include "CommonFramework/VideoPipeline/VideoOverlayTypes.h"

namespace PokemonAutomation{

class CheckboxDropdown;

namespace AIPlaysAll{


//  From few lines to many: each has those of the one before it.
enum class VideoMessageLevel{
    Off,
    Errors,
    Important,
    Everything,
};

//  The setting, one for all programs (Settings, and the menu "Overlays" of a
//  console). A change counts at once, also for a program that runs.
EnumDropdownOption<VideoMessageLevel>& VIDEO_MESSAGES();


namespace VideoMessages{


enum class Kind{
    Never,
    Detail,
    Stats,
    Main,
    Warning,
    Error,
};

//  A line as the global logger gets it (TaggedLogger.cpp):
//  "I2026-12-27 10:30:45.123 - [Console 0]: text". "text" points into it.
struct TaggedLine{
    enum class From{
        Other,
        Console,
        Program,
    };
    From from = From::Other;
    size_t console = 0;
    std::string_view text;
};
TaggedLine read_tags(std::string_view line);

Kind kind_of(std::string_view text, Color color, LogLevel level);
bool is_shown(VideoMessageLevel level, Kind kind);

//  The text for the picture: see above. Empty: nothing to show.
std::string clean_text(const std::string& text, Kind kind);

//  The rows for the box of the log on the video, which is about 22 letters
//  wide; the last one ends with "..." when there was more.
std::vector<std::string> make_rows(const std::string& text, size_t max_rows);


//  Which lines come on the video, and when. Apart from the clock, the threads
//  and the video.
class MessageFilter{
public:
    //  "text": of clean_text().
    std::vector<OverlayLogLine> add(Kind kind, Color color, const std::string& text, WallClock now);

    //  What is due without a new line: how often a line came again, the
    //  newest counts, how many lines were held back. "last": the program ends.
    std::vector<OverlayLogLine> poll(WallClock now, bool last = false);
    //  There is something that poll() will give later.
    bool waiting() const;

    //  The program put this on the video itself.
    void own_line(const std::string& text, WallClock now);
    //  Lines that were lost before they came here.
    void held_back(size_t lines, WallClock now);

private:
    struct Seen{
        Kind kind;
        Color color;
        std::string text;
        WallClock shown;
        WallClock last;
        WallDuration pause;     //  until it is shown again
        size_t times;
        bool again;             //  it came again since it was shown
    };
    struct OwnLine{
        std::string text;
        WallClock time;
    };
    //  How many messages of a sort may come at once, and how fast more may.
    struct Budget{
        double room;
        double most;
        double a_second;
        std::optional<WallClock> time;
        bool take(WallClock now);
    };
    bool said_by_program(Kind kind, const std::string& text, WallClock now) const;
    void show(std::vector<OverlayLogLine>& rows, Kind kind, Color color, const std::string& text);

    std::vector<Seen> m_seen;
    std::deque<OwnLine> m_own;

    std::string m_stats;        //  not shown yet
    std::string m_stats_shown;
    std::optional<WallClock> m_stats_time;

    Budget m_details = {8, 8, 0.7};
    Budget m_messages = {12, 12, 1};
    Budget m_errors = {12, 12, 1};
    size_t m_held_back = 0;
    std::optional<WallClock> m_held_back_time;
};


//  The messages of the program that runs, on the video of one console, for as
//  long as this lives (GameConsole::ConsoleHandle).
class ConsoleMessages final
    : private VideoOverlaySession::ContentListener
    , private ConfigOption::Listener
{
public:
    ConsoleMessages(size_t console_number, VideoOverlaySession& overlay);
    ~ConsoleMessages();
    ConsoleMessages(const ConsoleMessages&) = delete;
    void operator=(const ConsoleMessages&) = delete;

    size_t console_number() const{ return m_console_number; }

    //  From any thread, with any lock: it only puts the line in the queue.
    void push(Kind kind, Color color, std::string_view text);

private:
    virtual void on_overlay_update_log(const std::shared_ptr<const std::vector<OverlayLogLine>>& lines) override;
    virtual void on_config_value_changed(void* object) override;

    void turn_log_on();
    void stop();
    void run() noexcept;
    void deliver(std::unique_lock<Mutex>& lock, bool last);

private:
    struct Line{
        Kind kind;
        Color color;
        std::string text;
    };
    struct OwnLine{
        std::string text;
        WallClock time;
    };

    const size_t m_console_number;
    VideoOverlaySession& m_overlay;

    //  Only for the thread below.
    MessageFilter m_filter;

    Mutex m_lock;
    ConditionVariable m_cv;
    bool m_stopping = false;
    //  The thread that puts our own lines on the video now.
    std::thread::id m_delivering;
    std::deque<Line> m_queue;
    size_t m_lost = 0;          //  did not fit in the queue
    std::deque<OwnLine> m_own_lines;

    AsyncTask m_thread;
};


//  The levels in the menu "Overlays" of a console, under "Log": one tick at
//  most. A level that is picked there also turns "Log" of that console on.
void add_levels(CheckboxDropdown& menu, VideoOverlaySession& overlay);


//  Why the program stops (ProgramSession::report_error()): an exception that is
//  thrown without its log() is on the page, but not in the log.
void program_error(const std::string& message);


}


void add_tests_VideoMessages(UnitTestDatabase& database);



}
}
#endif
