/*  AIPlaysAll AI Plays: measuring the timing of a console
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cmath>
#include "ClaudePlays_Calibrate.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace ClaudePlays{


namespace{

//  A press that surely arrives on every console (the longest press of a
//  direction in the table is shorter).
const int SURE_PRESS_MS = 150;
//  How long the picture may take to show a press before it is taken for
//  missed.
const double LONGEST_DELAY_MS = 1500;
//  The tries for the delay, and for each short press.
const int DELAY_TRIES = 5;
const int PRESS_TRIES = 3;
//  The short presses tried, shortest first: 2 to 6 frames at 60 a second.
const int SHORT_PRESSES_MS[] = {34, 50, 67, 84, 100};
//  How often the picture is looked at while waiting for it to change. The
//  strict test looks more often: it has to tell two boards apart. (On Windows
//  a wait ends on the tick of its clock, up to 15.6 ms later; that is the same
//  for each board, and the median of 100 presses evens it out.)
const int POLL_MS = 10;
const int STEADY_POLL_MS = 4;
//  The part of the picture that has to change for a press to count, at
//  least, and at least three times what changes by itself.
const double LEAST_CHANGE = 0.006;
const double STILL = 0.005;

//  Waits until the picture is still, and marks it. The noise of the still
//  picture in "noise". False: it does not get still, or no video.
bool mark_still(CalibrationProbe& probe, double& noise){
    for (int attempt = 0; attempt < 10; attempt++){
        if (!probe.mark()){
            return false;
        }
        probe.wait(200);
        const double moved = probe.changed();
        if (moved < 0){
            return false;
        }
        if (moved < STILL){
            noise = moved;
            return probe.mark();
        }
    }
    return false;
}

//  The time from "start" (probe.now_ms()) until the picture changed, looked
//  at every "poll_ms". -1 if it did not within "limit_ms", -2 if the video
//  stopped.
double time_to_change(CalibrationProbe& probe, double start, double noise, double limit_ms, int poll_ms){
    const double threshold = std::max(LEAST_CHANGE, noise * 3);
    while (probe.now_ms() - start <= limit_ms){
        const double moved = probe.changed();
        if (moved < 0){
            return -2;
        }
        if (moved >= threshold){
            return probe.now_ms() - start;
        }
        probe.pause(poll_ms);
    }
    return -1;
}

}   //  namespace


Calibration calibrate(CalibrationProbe& probe){
    Calibration result;
    //  How late the picture comes.
    for (int attempt = 0; attempt < DELAY_TRIES; attempt++){
        double noise = 0;
        if (!mark_still(probe, noise)){
            result.report = "The picture does not get still (or no video comes in): nothing was measured.";
            return result;
        }
        probe.press(true, SURE_PRESS_MS);
        //  From the end of the press: what calibrated_timing() needs.
        const double took = time_to_change(probe, probe.now_ms(), noise, LONGEST_DELAY_MS, POLL_MS);
        if (took == -2){
            result.report = "The video stopped while measuring.";
            return result;
        }
        if (took < 0){
            //  DOWN did nothing: no menu, or the end of one.
            result.report = result.delays_ms.empty()
                ? "DOWN did not change the picture: open a menu with a few entries and start again."
                : "DOWN stopped changing the picture (the end of the menu?): measured " +
                  std::to_string(result.delays_ms.size()) + " times.";
            break;
        }
        result.delays_ms.push_back((int)(took + 0.5));
        //  Back where it was.
        probe.press(false, SURE_PRESS_MS);
        probe.wait(300);
    }
    if (result.delays_ms.size() < 3){
        if (result.report.empty()){
            result.report = "Too few measurements.";
        }
        return result;
    }
    std::vector<int> sorted = result.delays_ms;
    std::sort(sorted.begin(), sorted.end());
    result.delay_ms = sorted[sorted.size() / 2];
    result.measured = true;

    //  The shortest press that arrives every time.
    const double limit = std::min(LONGEST_DELAY_MS, (double)result.delay_ms * 2 + 300);
    for (int press : SHORT_PRESSES_MS){
        int arrived = 0;
        for (int attempt = 0; attempt < PRESS_TRIES; attempt++){
            double noise = 0;
            if (!mark_still(probe, noise)){
                break;
            }
            probe.press(true, press);
            if (time_to_change(probe, probe.now_ms(), noise, limit, POLL_MS) < 0){
                continue;
            }
            arrived++;
            probe.press(false, SURE_PRESS_MS);
            probe.wait(300);
        }
        if (arrived == PRESS_TRIES){
            result.shortest_press_ms = press;
            break;
        }
    }

    std::string each;
    for (int delay : result.delays_ms){
        each += (each.empty() ? "" : ", ") + std::to_string(delay);
    }
    result.report =
        "The picture showed a press " + std::to_string(result.delay_ms) + " ms after its end (each time: " + each +
        " ms; a press lasts " + std::to_string(SURE_PRESS_MS) + " ms). " + (result.shortest_press_ms > 0
            ? "The shortest press that arrived every time: " + std::to_string(result.shortest_press_ms) + " ms."
            : std::string("None of the short presses arrived every time: the console's own presses stay."));
    return result;
}

InputTiming calibrated_timing(const InputTiming& base, const Calibration& measured){
    InputTiming timing = base;
    if (!measured.measured){
        return timing;
    }
    if (measured.shortest_press_ms > 0){
        //  Two frames more than the shortest that arrived.
        timing.direction_ms = std::clamp(measured.shortest_press_ms + 33, 50, 300);
        timing.press_ms = std::clamp(timing.direction_ms + 30, 80, 400);
    }
    //  The program looks whether an action changed the picture after the
    //  wait that follows it (the gap of "press", the settle of "hold"), and
    //  after the delay: together they have to be longer than the picture
    //  takes, by a margin. The delay was measured after a press of
    //  SURE_PRESS_MS, and the game reacts when the button goes down: after
    //  the end of a shorter press the picture takes that much longer.
    const int shorter = std::max(0, SURE_PRESS_MS - timing.direction_ms);
    const int already = std::min(timing.gap_ms, timing.settle_ms);
    timing.video_delay_ms = std::clamp(measured.delay_ms + shorter + 50 - already, 0, 1000);
    return timing;
}


const int STEADY_SPREAD_MS = 50;
const int STEADY_PRESS_MS = InputTiming().direction_ms;

Steadiness judge_steadiness(const std::vector<int>& times_ms){
    Steadiness result;
    result.presses = (int)times_ms.size();
    std::vector<int> seen;
    for (int time : times_ms){
        if (time < 0){
            result.missed++;
        }else{
            seen.push_back(time);
        }
    }
    if (seen.empty()){
        result.report = "Not one of " + std::to_string(result.presses) + " presses changed the picture.";
        return result;
    }
    result.tested = true;
    std::sort(seen.begin(), seen.end());
    result.median_ms = seen[seen.size() / 2];
    //  The nearest rank: of 100, the 99th; of fewer, the same share.
    const size_t rank = (size_t)std::ceil(0.99 * (double)seen.size());
    result.p99_ms = seen[std::min(seen.size(), std::max<size_t>(rank, 1)) - 1];
    result.slowest_ms = seen.back();
    const int spread = result.p99_ms - result.median_ms;
    result.passed = result.missed == 0 && spread < STEADY_SPREAD_MS;
    result.report =
        std::string(result.passed ? "Passed" : "Failed") + ": " +
        std::to_string(result.presses - result.missed) + " of " + std::to_string(result.presses) +
        " presses seen. From the button going down to the picture: median " + std::to_string(result.median_ms) +
        " ms, p99 " + std::to_string(result.p99_ms) + " ms (" + std::to_string(spread) +
        " ms after the median, at most " + std::to_string(STEADY_SPREAD_MS - 1) + " passes), slowest " +
        std::to_string(result.slowest_ms) + " ms.";
    if (result.missed > 0){
        result.report += " " + std::to_string(result.missed) +
            " missed: a wireless board, a loose cable or a busy USB port loses presses.";
    }else if (!result.passed){
        result.report += " The picture comes at uneven times: try a lower resolution or a higher frame rate of the capture card, or a cable instead of Wi-Fi.";
    }
    return result;
}

Steadiness steadiness(CalibrationProbe& probe, int presses, int press_ms){
    std::vector<int> times;
    bool down = true;
    for (int press = 0; press < presses; press++){
        double noise = 0;
        if (!mark_still(probe, noise)){
            Steadiness result = judge_steadiness(times);
            result.tested = false;
            result.passed = false;
            result.report = "The picture does not get still (or no video comes in) after " +
                std::to_string(press) + " presses: the test stopped.";
            return result;
        }
        //  The clock starts when the button goes down, and the picture is
        //  looked at while it is still held: the game does not wait for the
        //  release.
        const double start = probe.now_ms();
        probe.start_press(down, press_ms);
        const double took = time_to_change(probe, start, noise, LONGEST_DELAY_MS, STEADY_POLL_MS);
        if (took == -2){
            Steadiness result = judge_steadiness(times);
            result.tested = false;
            result.passed = false;
            result.report = "The video stopped during the test.";
            return result;
        }
        if (took < 0){
            //  Missed. If DOWN never moved anything, there is no menu.
            if (press == 0){
                Steadiness result;
                result.report = "DOWN did not change the picture: open a menu with a few entries and start again.";
                return result;
            }
            times.push_back(-1);
            //  The cursor stays: press the same way again.
            continue;
        }
        times.push_back((int)(took + 0.5));
        down = !down;
    }
    return judge_steadiness(times);
}


int calibration_tests(std::string& report){
    int wrong = 0;
    auto fail = [&](const std::string& what){
        wrong++;
        report += (report.empty() ? "" : "\n") + what;
    };

    //  A made-up console with a menu: a press of DOWN of at least
    //  "min_press" moves the cursor, and the picture shows it "delay" after
    //  the button went down, as a game does it, whether or not the button is
    //  still down then.
    class MadeUp : public CalibrationProbe{
    public:
        double delay = 120;
        int min_press = 50;
        //  Of every ten presses one takes this long. 0: none.
        double tenth_delay = 0;
        //  The cursor does not move: no menu.
        bool menu = true;
        //  The picture changes by itself all the time.
        bool restless = false;

        virtual void press(bool down, int ms) override{
            start_press(down, ms);
            clock = std::max(clock, released);
        }
        virtual void start_press(bool down, int ms) override{
            pressed++;
            released = clock + ms;
            if (menu && ms >= min_press){
                cursor += down ? 1 : -1;
                changes.push_back({clock + (tenth_delay > 0 && pressed % 10 == 0 ? tenth_delay : delay), cursor});
            }
        }
        virtual void wait(int ms) override{
            clock = std::max(clock, released) + ms;
        }
        virtual void pause(int ms) override{
            clock += ms;
        }
        virtual bool mark() override{
            clock = std::max(clock, released);
            marked = shown();
            return true;
        }
        virtual double changed() override{
            clock += 1;
            if (restless){
                return 0.02;
            }
            return shown() != marked ? 0.03 : 0.001;
        }
        virtual double now_ms() override{
            return clock;
        }

    private:
        struct Change{
            double at;
            int cursor;
        };
        double clock = 0;
        double released = 0;
        int pressed = 0;
        int cursor = 0;
        int marked = 0;
        std::vector<Change> changes;

        int shown() const{
            int value = 0;
            for (const Change& change : changes){
                if (change.at <= clock){
                    value = change.cursor;
                }
            }
            return value;
        }
    };

    for (double delay : {40.0, 120.0, 300.0, 600.0}){
        for (int min_press : {30, 60, 90}){
            //  Counted from the end of a press of SURE_PRESS_MS.
            const int after = std::max(0, (int)delay - SURE_PRESS_MS);
            MadeUp console;
            console.delay = delay;
            console.min_press = min_press;
            const Calibration measured = calibrate(console);
            const int expected_press = min_press <= 34 ? 34 : min_press <= 50 ? 50 : min_press <= 67 ? 67 : min_press <= 84 ? 84 : 100;
            if (!measured.measured || std::abs(measured.delay_ms - after) > 2 * POLL_MS ||
                measured.shortest_press_ms != expected_press || measured.report.empty()
            ){
                fail(
                    "measured " + std::to_string(measured.delay_ms) + " ms and " +
                    std::to_string(measured.shortest_press_ms) + " ms for a delay of " +
                    std::to_string((int)delay) + " ms and presses of " + std::to_string(min_press) + " ms"
                );
            }
            const InputTiming base = console_traits("switch").timing;
            const InputTiming timing = calibrated_timing(base, measured);
            //  From the moment the button goes down until the program looks.
            const int looked = timing.direction_ms + std::min(timing.gap_ms, timing.settle_ms) + timing.video_delay_ms;
            if (looked < (int)delay || timing.direction_ms < min_press || timing.press_ms < timing.direction_ms){
                fail("the timing from a measurement of " + std::to_string((int)delay) + " ms is too short");
            }
        }
    }
    //  No menu: nothing is measured, and the timing stays.
    {
        MadeUp console;
        console.menu = false;
        const Calibration measured = calibrate(console);
        const InputTiming base = console_traits("retro").timing;
        const InputTiming timing = calibrated_timing(base, measured);
        if (measured.measured || measured.report.find("open a menu") == std::string::npos ||
            timing.press_ms != base.press_ms || timing.video_delay_ms != base.video_delay_ms
        ){
            fail("a screen without a menu is measured");
        }
    }
    //  A picture that never gets still: nothing is measured.
    {
        MadeUp console;
        console.restless = true;
        const Calibration measured = calibrate(console);
        if (measured.measured || measured.report.find("does not get still") == std::string::npos){
            fail("a restless picture is measured");
        }
    }
    //  Presses that never arrive short: the console's own stay, the delay
    //  is still used.
    {
        MadeUp console;
        console.min_press = 120;
        const Calibration measured = calibrate(console);
        const InputTiming base = console_traits("psremote").timing;
        const InputTiming timing = calibrated_timing(base, measured);
        if (!measured.measured || measured.shortest_press_ms != 0 ||
            timing.press_ms != base.press_ms || timing.direction_ms != base.direction_ms
        ){
            fail("presses that arrive only long are shortened");
        }
    }

    //  The stricter test: an even chain passes, the measured times come out.
    {
        MadeUp console;
        console.delay = 80;
        const Steadiness tested = steadiness(console, 100);
        if (!tested.tested || !tested.passed || tested.missed != 0 || tested.presses != 100 ||
            std::abs(tested.median_ms - 80) > 2 * POLL_MS
        ){
            fail("an even console fails the steadiness test: " + tested.report);
        }
    }
    //  It counts from the moment the button goes down: the times of two
    //  boards that differ by 20 ms can be told apart, also when the picture
    //  comes before the button is let go.
    {
        int before = 0;
        for (double delay : {25.0, 70.0, 90.0, 110.0, 130.0, 170.0, 300.0}){
            MadeUp console;
            console.delay = delay;
            const Steadiness tested = steadiness(console, 100);
            if (!tested.passed || std::abs(tested.median_ms - (int)delay) > 2 * STEADY_POLL_MS || tested.median_ms <= before){
                fail("a picture " + std::to_string((int)delay) + " ms after the press is not measured as that: " + tested.report);
            }
            before = tested.median_ms;
        }
    }
    //  A picture that comes at uneven times fails, also when every one of
    //  them comes before the end of a long press.
    {
        MadeUp console;
        console.delay = 40;
        console.tenth_delay = 120;
        const Steadiness tested = steadiness(console, 100);
        if (!tested.tested || tested.passed || tested.missed != 0 || std::abs(tested.p99_ms - 120) > 2 * STEADY_POLL_MS){
            fail("a picture at uneven times passes the steadiness test: " + tested.report);
        }
    }
    //  No menu: not tested.
    {
        MadeUp console;
        console.menu = false;
        const Steadiness tested = steadiness(console, 100);
        if (tested.tested || tested.passed || tested.report.find("open a menu") == std::string::npos){
            fail("a screen without a menu passes the steadiness test");
        }
    }
    //  The judgement: one missed press fails; a spread of 49 passes, 50 not;
    //  p99 of 100 is the 99th.
    {
        std::vector<int> times(100, 100);
        Steadiness judged = judge_steadiness(times);
        if (!judged.passed || judged.p99_ms != 100){
            fail("100 even presses fail");
        }
        times[3] = -1;
        judged = judge_steadiness(times);
        if (judged.passed || judged.missed != 1){
            fail("a missed press passes");
        }
        times[3] = 100;
        times[98] = 149;
        times[99] = 400;
        judged = judge_steadiness(times);
        if (!judged.passed || judged.p99_ms != 149 || judged.slowest_ms != 400){
            fail("a spread of 49 ms fails (p99 " + std::to_string(judged.p99_ms) + ")");
        }
        times[98] = 150;
        judged = judge_steadiness(times);
        if (judged.passed){
            fail("a spread of 50 ms passes");
        }
        if (judge_steadiness(std::vector<int>(5, -1)).tested){
            fail("only missed presses count as tested");
        }
    }
    return wrong;
}



}
}
}
