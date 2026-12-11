/*  AIPlaysAll: a warning when a run is stuck
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  A program can run for hours while nothing moves: the player walks into
 *  the same wall, a grind never ends, the bot goes back to its save again
 *  and again. Its end (done, stopped, an error) already sends a message to
 *  Discord (AIPlaysAll_Discord.h, program_ended()); this says it while it
 *  still runs:
 *
 *    - "No progress": nothing that the program tells changed for a number
 *      of minutes: its counters, where a story program is (part, step, what
 *      it does, its note, its last save) and the signs of progress below.
 *      A program that tells none of these is not watched (it would always
 *      look stuck).
 *    - "Keeps going back": a number of recoveries in 30 minutes: a story
 *      program going back to its last save after a failure, Pokemon GO
 *      that has to be started again.
 *    - "Moving again": after "No progress", once something changes.
 *
 *  The programs tell their signs here from any thread; the Discord part
 *  looks every few seconds (on the window's thread) and sends the messages.
 *  StuckRules is the pure part, for the test.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_StuckWatch_H
#define PokemonAutomation_AIPlaysAll_StuckWatch_H

#include <stdint.h>
#include <string>
#include <vector>

namespace PokemonAutomation{
namespace AIPlaysAll{


//  ---- The signs (any thread)

//  Something moved that the counters and the story do not show (a battle
//  of a grind that is won).
void note_run_progress();
//  The program had to recover: "what" says how ("Back to the last save",
//  "Pokemon GO started again").
void note_run_recovery(const std::string& what);

struct RunSigns{
    uint64_t progress = 0;      //  note_run_progress() since AIPlaysAll started
    uint64_t recoveries = 0;    //  note_run_recovery() since AIPlaysAll started
    std::string last_recovery;
};
RunSigns run_signs();


//  ---- The rules (pure)

struct StuckInput{
    bool running = false;
    //  The program that runs ("Pokemon FRLG: AutoStory"): another one is a
    //  new run.
    std::string program;
    //  What the program tells now, in one text (counters, story); empty if
    //  it tells nothing.
    std::string progress;
    RunSigns signs;
};

enum class StuckKind{
    NO_PROGRESS,
    KEEPS_GOING_BACK,
    MOVING_AGAIN,
};
struct StuckAlert{
    StuckKind kind = StuckKind::NO_PROGRESS;
    int64_t quiet_ms = 0;       //  NO_PROGRESS, MOVING_AGAIN: how long nothing changed
    size_t recoveries = 0;      //  KEEPS_GOING_BACK: how many in the window
    std::string last_recovery;  //  KEEPS_GOING_BACK
};

class StuckRules{
public:
    //  The time in ms. "quiet_limit_ms" 0: no "No progress". "recovery_limit"
    //  0: no "Keeps going back". Each kind once until it is over: progress
    //  again for "No progress", "recovery_limit" more recoveries for "Keeps
    //  going back".
    std::vector<StuckAlert> step(
        int64_t now, const StuckInput& input,
        int64_t quiet_limit_ms, size_t recovery_limit, int64_t window_ms
    );

private:
    bool m_running = false;
    std::string m_program;
    std::string m_progress;
    uint64_t m_progress_count = 0;
    uint64_t m_progress_base = 0;   //  the count at the start of the run
    uint64_t m_recoveries = 0;
    int64_t m_last_progress = 0;
    bool m_quiet_told = false;
    std::vector<int64_t> m_recovery_times;
};

//  The window of "Keeps going back".
const int64_t RECOVERY_WINDOW_MS = 30 * 60 * 1000;


}
}
#endif
