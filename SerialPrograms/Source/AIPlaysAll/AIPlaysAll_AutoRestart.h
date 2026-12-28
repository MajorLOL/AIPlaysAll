/*  AIPlaysAll: start a story program again after it stopped by an error
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  13 December 2026: the stream was live while the FRLG AutoStory stopped
 *  (a rescue that failed at Zapdos, then a walk on Route 10 that failed
 *  four times). Nobody was there to press Start again, and that is all it
 *  needed: after every save the program sets its start to that save.
 *
 *  A program that allows it (the FRLG AutoStory with its option "Start
 *  again by itself after an error", off by default) says so at its start
 *  (allow_restart()). When it ends, ProgramSession tells how
 *  (note_program_end()), and the rules below decide:
 *
 *    - only a failure in the game (an OperationFailedException: a step,
 *      a walk, a battle that went wrong), never Stop, a finished run, a
 *      setup error (no board, a wrong start) or an internal error;
 *    - or a board that came loose from the computer in the middle of the run
 *      (note_board_lost()): the page waits until it is back, as long as it
 *      takes;
 *    - at most RESTARTS_PER_HOUR (3) in the last hour;
 *    - not again when the run that a restart began got no save further
 *      and stopped again from that same save: a restart does not get
 *      past it (the same failure would only repeat). A lost board is no
 *      such failure.
 *
 *  The programs page takes the decision (take_restart()), waits
 *  RESTART_WAIT_MS with a line on its error card (closing the card
 *  cancels it) and presses Start, the same function as the button. The
 *  message to Discord about the stop says what will happen.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_AutoRestart_H
#define PokemonAutomation_AIPlaysAll_AutoRestart_H

#include <stdint.h>
#include <string>
#include <vector>

namespace PokemonAutomation{
namespace AIPlaysAll{


constexpr int RESTARTS_PER_HOUR = 3;
constexpr int64_t RESTART_WAIT_MS = 60 * 1000;

//  How a program ended, as far as a restart is concerned.
enum class RunEnd{
    FINISHED,
    STOPPED,        //  Stop (by a person, the chat's moderator, or the program itself)
    GAME_FAILURE,   //  An OperationFailedException: something in the game went wrong.
    BOARD_LOST,     //  The board does not answer the computer any more (note_board_lost()).
    OTHER_ERROR,    //  Setup, connection, internal: a restart would not help.
};

//  ---- The rules (pure, for the test)

struct RestartInput{
    bool allowed = false;           //  the program allowed it for this run
    std::string not_allowed;        //  ... and if not, why (empty: the option is off)
    RunEnd end = RunEnd::STOPPED;
    int64_t now = 0;                //  ms since 1970
    //  The last save of the run that stopped (empty: none since its start).
    std::string saved_at;
    std::string board;              //  BOARD_LOST: which one ("COM4")
};
struct RestartDecision{
    bool restart = false;
    //  Restart: "restart 1 of 3 in this hour"; else why not, in a sentence
    //  ("" when a restart was never wanted: Stop, finished, option off).
    std::string why;
    int64_t at = 0;                 //  when to press Start (ms since 1970)
    //  ... but not before this board ("COM4") is connected again. Empty: there
    //  is no board to wait for.
    std::string board;
};
class RestartRules{
public:
    RestartDecision decide(const RestartInput& input);
    //  The restarts so far (ms since 1970), the last hour's.
    const std::vector<int64_t>& restarts() const{ return m_restarts; }
    //  The last restart was not done (cancelled): it does not count.
    void forget_last();
private:
    std::vector<int64_t> m_restarts;
    //  The last run was begun by a restart: it must save before the next one.
    bool m_restarted = false;
};


//  ---- The program and the session (any thread)

//  The program, at its start: allowed or not for this run ("why_not": why
//  not, when the option is on but this run must not be started again, as
//  "Start a new game" before its first save).
void allow_restart(bool allowed, const std::string& why_not = std::string());
//  The watch on the boards (AIPlaysAll_ButtonWatch.h), just before it stops
//  the program with an error: this board is lost. The run then ends as
//  BOARD_LOST instead of OTHER_ERROR.
void note_board_lost(const std::string& board);
//  ProgramSession, when a program ended (before its message to Discord):
//  decides, and keeps the decision for the programs page and Discord.
//  "program": its title. A program that did not call allow_restart() in
//  this run is not started again.
RestartDecision note_program_end(const std::string& program, RunEnd end);
//  The decision of the last end (restart false: none).
RestartDecision last_restart_decision();
//  The programs page, after the run ended: the restart to do, once
//  (false: none). "program" is the title the session gave.
bool take_restart(RestartDecision& decision, std::string& program);
//  The page did not do it (closed card, another program started): it does
//  not count for the limit.
void cancel_restart();
//  The page pressed Start for it.
void restart_started();
//  The page presses Start: by itself (a restart, a run that goes on after a
//  crash or once the capture card is back), or a person did.
void note_start(bool by_itself);
//  The program that runs: was it started by itself? Then nobody looked where
//  the game is, so it has to load the save first. False once it has ended.
bool started_by_itself();


}
}
#endif
