/*  AIPlaysAll Button Watch
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  A board that answers, while the console does not take its buttons; and a
 *  board that does not answer the computer any more.
 *
 *  The board says of each button when it was pressed for as long as it should.
 *  When the console does not listen (the cable between the two is out or in
 *  another console, the console sleeps), the board still answers everything
 *  the computer asks, it even says "Player 1", but no button is ever done. A
 *  program waited for ever then, without a word: 25 December 2026, FireRed,
 *  the first press of HOME, two starts of 47 and 83 seconds.
 *
 *  While a program runs, this looks at its boards four times a second:
 *
 *    - after 5 seconds the light "Board" of the programs page is not green;
 *    - no button was done since the start: after 15 seconds the program stops
 *      with an error that says what to check (a wireless controller may still
 *      have to be paired: a minute);
 *    - it worked before: the program waits, as it always did, and goes on when
 *      the console listens again. The log says so after 15 seconds, and after
 *      a minute the program sends its message for an error that it can get
 *      past;
 *    - the board itself is silent: its cable to the computer came out, or it
 *      restarted. That connection does not come back, also when the board
 *      does, and the program waited for ever for its next button (26 December
 *      2026, FireRed, 9 minutes). After 15 seconds it stops with an error. A
 *      story program that starts again by itself after an error does so when
 *      the board is back (AIPlaysAll_AutoRestart.h).
 *
 *  A board that does not answer at the start has messages of its own
 *  (ControllerSession.h, why_no_controller()).
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_ButtonWatch_H
#define PokemonAutomation_AIPlaysAll_ButtonWatch_H

#include <stdint.h>
#include <functional>
#include <string>
#include <vector>
#include "Common/Cpp/Time.h"
#include "Common/Cpp/Concurrency/AsyncTask.h"
#include "Common/Cpp/Concurrency/ConditionVariable.h"
#include "Common/Cpp/Concurrency/Mutex.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "Controllers/ControllerConnection.h"

namespace PokemonAutomation{

class ControllerSession;

namespace AIPlaysAll{


struct ButtonWatchTimes{
    WallDuration poll = std::chrono::milliseconds(250);
    //  A button that is this much past its time is late.
    WallDuration late = std::chrono::seconds(1);
    //  How long there is a late button:
    WallDuration light = std::chrono::seconds(5);
    WallDuration stop_wired = std::chrono::seconds(15);
    WallDuration stop_wireless = std::chrono::seconds(60);
    WallDuration log = std::chrono::seconds(15);
    WallDuration message = std::chrono::seconds(60);
    //  How long the board itself is silent (after the 3 seconds that it takes
    //  to call it that).
    WallDuration lost = std::chrono::seconds(12);
};

//  The rules for one board, apart from the clock and the board.
class ButtonWatchRules{
public:
    enum class Event{
        NONE,
        STOP,       //  no button was done since the start
        LOG,        //  it worked before, and does not now
        MESSAGE,    //  ... for a long time
        AGAIN,      //  the console takes the buttons again (after LOG)
        LOST,       //  the board does not answer the computer any more
    };

    //  "now": how far the board is when the program starts.
    ButtonWatchRules(
        const ButtonWatchTimes& times, bool wireless,
        const ControllerConnection::ButtonProgress& now
    );

    //  "step": the time since the last call.
    Event poll(WallDuration step, const ControllerConnection::ButtonProgress& now);

    //  How long the console has not taken a button now (after AGAIN: how long
    //  that was).
    WallDuration waited() const{ return m_waited; }
    //  For the light "Board".
    bool light() const{ return !m_over && m_waited >= m_times.light; }

private:
    ButtonWatchTimes m_times;
    WallDuration m_stop_after;
    uint64_t m_finished;
    bool m_worked = false;      //  a button was done since the start
    bool m_over = true;         //  a button was done since the last late one
    bool m_stopped = false;
    bool m_logged = false;
    bool m_sent = false;
    WallDuration m_waited = WallDuration::zero();
    WallDuration m_silent = WallDuration::zero();
};


//  For the time a program runs (ConsoleProgramSession, MultiConsoleProgramSession).
class ButtonWatch{
public:
    //  "scope" is cancelled with the error. "send" sends a message.
    ButtonWatch(
        Logger& logger, CancellableScope& scope,
        const std::vector<const ControllerSession*>& controllers,
        std::function<void(const std::string& message)> send,
        const ButtonWatchTimes& times = ButtonWatchTimes()
    );
    ~ButtonWatch();
    ButtonWatch(const ButtonWatch&) = delete;
    void operator=(const ButtonWatch&) = delete;

private:
    struct Board{
        const ControllerSession* controller;
        bool wireless;
        ButtonWatchRules rules;
    };
    void run() noexcept;
    void say(const Board& board, ButtonWatchRules::Event what);

    Logger& m_logger;
    CancellableScope& m_scope;
    const std::function<void(const std::string& message)> m_send;
    const ButtonWatchTimes m_times;
    std::vector<Board> m_boards;

    Mutex m_lock;
    ConditionVariable m_cv;
    bool m_stopping = false;
    AsyncTask m_thread;
};


//  The console does not take the buttons of the program that runs now, for 5
//  seconds or more.
bool console_takes_no_buttons();

//  The error, in English ("board": "COM4"). The programs page says it in the
//  language of the interface when it has NO_BUTTONS_TEXT in it.
std::string no_buttons_error(const std::string& board, bool wireless);
extern const char* const NO_BUTTONS_TEXT;
//  The same for a board that does not answer the computer any more.
std::string board_lost_error(const std::string& board);
extern const char* const BOARD_LOST_TEXT;

//  The same for a console that greets the board, and then gives it no player
//  number (require_player). The board says that it did every button, so
//  ButtonWatch sees nothing wrong. "reason": what the controller says of it,
//  if it knows (PABotBase2_Controller::error_string()).
std::string not_taken_error(ControllerType type, const std::string& reason);
extern const char* const NOT_TAKEN_TEXT;


void add_tests_ButtonWatch(UnitTestDatabase& database);


}
}
#endif
