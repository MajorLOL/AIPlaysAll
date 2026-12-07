/*  AIPlaysAll Wait Times
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  How long a program waits for what it looks for (a menu, a dialog, the
 *  YES/NO box), fitted to the hardware and the game.
 *
 *  Every program waits with wait_until(stream, scope, timeout, ...) and a
 *  timeout that was written for a fast computer, a capture card at 60 frames
 *  a second and a game with its text speed on Fast. On a slower computer (a
 *  picture that takes 30 ms or more to convert), a card that sends 120 frames
 *  a second, or a game with slow text, what the program waits for can come
 *  after the timeout, and the program gets stuck.
 *
 *  So each timeout of that wait_until is multiplied by one factor, from 1 to 3
 *  (never shorter than written):
 *
 *  -   The hardware: when a program starts, the picture is taken a few times
 *      (about half a second): how long the computer needs to convert it, how
 *      old it is when it can be used, its frames a second and size, and on
 *      Windows how busy the processor is. That gives a factor from 1 to 2,
 *      and the advice what to set better (the log, and the self-test).
 *  -   The game: each wait that saw what it waited for says how much of its
 *      timeout it needed. One that needed more than 70% of it raises the
 *      factor of that program on that console at once, to what it needed with
 *      30% to spare, at most x1.43 (all of the timeout with 30% to spare: a
 *      wait that ran longer than written only could because the factor let
 *      it, so it says nothing about how much longer). What a run needed is
 *      kept (AIPlaysAll-WaitTimes.json in the settings folder) and the next
 *      run starts with it; a run with 30 waits or more keeps only what it
 *      needed itself, so the factor comes down again too.
 *
 *  The larger of the two is used. In the settings, "Wait times" can put it on
 *  a fixed factor instead (or "As written": the timeouts as they are).
 *
 *  This header is small: InferenceRoutines.h (Pokemon Automation's) includes
 *  it for wait_timeout() and wait_ended().
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_WaitTimes_H
#define PokemonAutomation_AIPlaysAll_WaitTimes_H

#include <chrono>
#include <string>
#include <vector>

namespace PokemonAutomation{

class Logger;
class VideoFeed;

namespace AIPlaysAll{


//  The timeout that wait_until() uses for a timeout written in a program: the
//  same when no program runs, otherwise times the factor of this run.
std::chrono::milliseconds wait_timeout(std::chrono::milliseconds timeout);

//  A wait_until() that saw what it waited for, after "took" of the "timeout"
//  written in the program (not the longer one it used).
void wait_ended(std::chrono::milliseconds timeout, std::chrono::milliseconds took);

//  The factor of this run (1.0 when no program runs).
double wait_factor();


//  What the hardware measured when a program started.
struct HardwareMeasurement{
    bool picture = false;       //  A picture came.
    std::string cpu;
    size_t threads = 0;
    double fps = 0;             //  Frames a second that the card sends (each picture once).
    double fps_nominal = 0;     //  Frames a second the card is set to, 0: not known.
    int width = 0;
    int height = 0;
    double convert_ms = 0;      //  Middle of the times to get a new picture.
    double age_ms = 0;          //  Middle of the ages of the picture when it could be used.
    double cpu_busy = -1;       //  Percent of the processor busy, -1: not known.
};

//  The factor for this hardware: 1 to 2.
double hardware_factor(const HardwareMeasurement& measured);

//  What to set better, as codes (the self-test shows them in the language of
//  the program): "no_picture", "above_1080p", "fps_high", "low_fps",
//  "slow_convert", "late_picture", "cpu_busy".
std::vector<std::string> hardware_advice(const HardwareMeasurement& measured);

//  The same as one line of English, for the log.
std::string hardware_advice_text(const std::string& code, const HardwareMeasurement& measured);

//  The factor a game needs, from how much of a timeout a wait used: 1 when it
//  used at most 70%, otherwise what gives it 30% to spare, at most x1.43.
double factor_for_wait(double used_part);


//  For the time a program runs (ConsoleProgramSession, MultiConsoleProgramSession):
//  measures the hardware on "video" (may be null), reads the setting and what
//  was learned for this program on this console, logs it all and sets the
//  factor. At the end, what was learned is kept and the factor is 1 again.
class ProgramWaitTimes{
public:
    ProgramWaitTimes(Logger& logger, const std::string& program_id, VideoFeed* video);
    ~ProgramWaitTimes();
    ProgramWaitTimes(const ProgramWaitTimes&) = delete;
    void operator=(const ProgramWaitTimes&) = delete;

private:
    Logger& m_logger;
    std::string m_key;
    bool m_active = false;
    double m_start_learned = 1.0;
};


//  The unit test of the factors (the self-test's "own checks"). 0: all good.
int wait_times_tests(std::string& report);


}
}
#endif
