/*  AIPlaysAll AI Plays: measuring the timing on a console of a session
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The measuring itself (ClaudePlays_Calibrate.h) on a PlayConsole, and the
 *  three options of the timing ("Measure the timing first", "Press of a
 *  direction", "Extra wait for the picture"), for AI Plays and for the
 *  consoles over Wi-Fi (Wii U, PlayStation Vita, Nintendo 3DS), which have
 *  their own programs.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_ClaudePlays_Measure_H
#define PokemonAutomation_AIPlaysAll_ClaudePlays_Measure_H

#include <stdint.h>
#include <functional>
#include <string>
#include <vector>
#include "Common/Cpp/Json/JsonObject.h"
#include "Common/Cpp/Options/EnumDropdownDatabase.h"
#include "ClaudePlays_AnyGame.h"
#include "ClaudePlays_Calibrate.h"
#include "ClaudePlays_Consoles.h"
#include "ClaudePlays_KnownGames.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace ClaudePlays{


//  The labels of the three options.
extern const char* const MEASURE_TIMING_LABEL;
extern const char* const STEADINESS_TEST_LABEL;
extern const char* const PRESS_MS_LABEL;
extern const char* const VIDEO_DELAY_MS_LABEL;
//  The option "Which game" (its choices: known_games_database()).
extern const char* const KNOWN_GAME_LABEL;

//  The choices of "Which game": another one (0), then "games" from 1 on.
IntegerEnumDropdownDatabase known_games_database(const std::vector<const KnownGame*>& games);
//  The game of choice "index" of known_games_database(games); nullptr for
//  another one.
const KnownGame* chosen_known_game(const std::vector<const KnownGame*>& games, size_t index);


//  The measuring on a console of a session: DOWN and UP (or the stick, on a
//  pad whose directions are a stick), and the picture of its screen().
class ConsoleProbe : public CalibrationProbe{
public:
    explicit ConsoleProbe(PlayConsole& console);
    virtual void press(bool down, int ms) override;
    virtual void start_press(bool down, int ms) override;
    virtual void wait(int ms) override;
    virtual void pause(int ms) override;
    virtual bool mark() override;
    virtual double changed() override;
    virtual double now_ms() override;

private:
    PlayConsole& m_console;
    ScreenThumb m_marked;
};


//  For the log: "presses of 150 ms (directions 110 ms), 300 ms after each".
std::string timing_text(const InputTiming& timing);

//  The timing with what was set by hand. 0: the timing's own.
InputTiming timing_by_hand(InputTiming timing, uint32_t press_ms, uint32_t video_delay_ms);

//  The name a measurement is kept under: the console, and how the presses
//  reach it when that is known (controller_route()): "switch wired". So what
//  was measured with a wired board and with a wireless one stays side by
//  side.
std::string measured_name(const std::string& console_code, const std::string& route);

//  Measures on the console (a menu that DOWN and UP move in must be on the
//  screen) and returns the timing to use: the measured one, or "timing" if
//  it could not be measured. "log" gets what happened (true: measured).
//  The measurement is kept under "name" (measured_name(); in
//  ClaudePlays-Timing.json in the settings folder).
InputTiming measured_timing(
    PlayConsole& console, const std::string& name, const InputTiming& timing,
    const std::function<void(const std::string& text, bool measured)>& log
);

//  The stricter test of the whole chain (steadiness() in
//  ClaudePlays_Calibrate.h) on the console, with the same menu on the
//  screen and presses of "press_ms". "log" gets the result (true: it
//  passed). The result is kept under "name" (measured_name()) in
//  ClaudePlays-Steadiness.json in the settings folder, which the self-test
//  reads (STEADINESS_FILE).
extern const char* const STEADINESS_FILE;
Steadiness steadiness_test(
    PlayConsole& console, const std::string& name, int press_ms,
    const std::function<void(const std::string& text, bool passed)>& log
);

//  "timing" with the measurement kept under "name" (or, from before 24
//  December 2026, for its console with any controller), if there is one (it
//  is logged); "timing" itself if not.
InputTiming saved_timing(
    const std::string& name, const InputTiming& timing,
    const std::function<void(const std::string& text)>& log
);

//  A measurement as it is kept, and back (false: not a measurement).
JsonObject saved_measurement_json(const Calibration& measured, const std::string& date);
bool saved_measurement_from_json(const JsonObject& entry, Calibration& measured, std::string& date);

//  The same for the strict test, done at "when" ("2026-12-24 22:51"): an
//  entry of STEADINESS_FILE, as newest_reaction() reads it.
JsonObject saved_steadiness_json(const Steadiness& result, const std::string& when);

//  The tests of the above that need no console; adds to "report" and returns
//  how many failed.
int measure_tests(std::string& report);


}
}
}
#endif
