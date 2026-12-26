/*  AIPlaysAll AI Plays: measuring the timing of a console
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The timing of each console (ClaudePlays_Consoles.h) is a guess until it
 *  is measured on the user's own setup: the capture card, the adapter, the
 *  network of Remote Play, the game. Before Claude starts, the program can
 *  measure two things with a menu on the screen:
 *
 *  -   How late the picture comes: DOWN is pressed, and the time from the
 *      end of the press until the picture changes is taken, a few times.
 *      The median is the delay. (From the end, because that is what the
 *      waits after a press need. A picture that comes while the button is
 *      still down counts as 0: to compare two boards there is
 *      steadiness(), which counts from the moment the button goes down.)
 *
 *  -   The shortest press that arrives: DOWN is pressed shorter and shorter
 *      (and each time it arrived, UP puts the cursor back, so nothing
 *      moves in the end). The shortest one that arrived every time, with a
 *      margin, is the press of a direction from then on.
 *
 *  The measuring is behind an interface (Probe) so that it runs in a test
 *  with a made-up console and a made-up clock.
 *
 *  No Qt in this header.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_ClaudePlays_Calibrate_H
#define PokemonAutomation_AIPlaysAll_ClaudePlays_Calibrate_H

#include <string>
#include <vector>
#include "ClaudePlays_Consoles.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace ClaudePlays{


//  What the measuring does on the console.
class CalibrationProbe{
public:
    virtual ~CalibrationProbe() = default;
    //  Presses DOWN ("down") or UP for "ms", and returns once the press is
    //  over.
    virtual void press(bool down, int ms) = 0;
    //  The same, but returns as soon as the press is on its way: the picture
    //  can be looked at while the button is still down. A console that can
    //  only return once the press is over does that (its times are then
    //  never shorter than the press).
    virtual void start_press(bool down, int ms) = 0;
    //  Nothing pressed for "ms", after a press that still lasts.
    virtual void wait(int ms) = 0;
    //  Lets "ms" pass without a word to the console: a press that still
    //  lasts goes on.
    virtual void pause(int ms) = 0;
    //  Takes the picture that the next calls of changed() compare with, once
    //  a press that still lasts is over. False: no video.
    virtual bool mark() = 0;
    //  How much of the picture differs from the marked one right now, 0 to 1,
    //  without waiting for a press that still lasts. Negative: no video.
    virtual double changed() = 0;
    //  A clock, in milliseconds.
    virtual double now_ms() = 0;
};

struct Calibration{
    //  It could be measured: a menu was on the screen and DOWN moved in it.
    bool measured = false;
    //  From the end of a press until the picture changed (the median). 0 or
    //  about 1: it came while the button was still down.
    int delay_ms = 0;
    //  Each try's.
    std::vector<int> delays_ms;
    //  The shortest press of DOWN that arrived every time. 0: none of the
    //  short ones did (the console's own press stays).
    int shortest_press_ms = 0;
    //  For the log.
    std::string report;
};

//  Measures, with a menu on the screen that DOWN and UP move in.
Calibration calibrate(CalibrationProbe& probe);

//  The console's timing with what was measured: the picture is looked at
//  once it can show the press ("gap" and the delay after it, with a margin),
//  and a direction is pressed as short as arrives, with a margin. Without a
//  measurement: "base".
InputTiming calibrated_timing(const InputTiming& base, const Calibration& measured);


//  A stricter test of the whole chain (after GamePilot's, by dayfine, MIT):
//  DOWN and UP in turn, "presses" times, and each time the time from the
//  moment the button goes down until the picture changed: a game reacts when
//  the button goes down, so this is the whole chain, and two boards can be
//  compared. The chain passes when not one press was missed and the slowest
//  1% came less than 50 ms after the median: then the program can count on
//  every press, and on the picture coming at one time.
//  (Until 24 December 2026 the time counted from the end of a press of 150
//  ms: everything the picture showed within those 150 ms read as about 1 ms.)
struct Steadiness{
    //  It could be done: a menu was on the screen and DOWN moved in it.
    bool tested = false;
    int presses = 0;
    int missed = 0;
    int median_ms = 0;
    //  The 99th percentile: the time 99 of 100 presses were seen within.
    int p99_ms = 0;
    int slowest_ms = 0;
    //  No press missed, and p99 - median under STEADY_SPREAD_MS.
    bool passed = false;
    //  For the log.
    std::string report;
};
//  The largest spread between the median and p99 that passes.
extern const int STEADY_SPREAD_MS;

//  How long the test holds a button when nothing else is said: a direction
//  on the Switch (InputTiming::direction_ms).
extern const int STEADY_PRESS_MS;

//  Tests with a menu on the screen that DOWN and UP move in, with presses of
//  "press_ms": short, but long enough to arrive on this console.
Steadiness steadiness(CalibrationProbe& probe, int presses = 100, int press_ms = STEADY_PRESS_MS);
//  What is judged, from the times measured (-1: missed). Apart from the
//  measuring so that it can be checked on its own.
Steadiness judge_steadiness(const std::vector<int>& times_ms);


//  The checks of this file, with a made-up console: the number that failed,
//  and what failed in "report".
int calibration_tests(std::string& report);



}
}
}
#endif
