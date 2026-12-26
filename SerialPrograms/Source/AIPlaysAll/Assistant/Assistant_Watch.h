/*  AIPlaysAll Assistant: Claude watches a long run
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  A program that runs for hours (a shiny hunt, the AutoStory, a farmer)
 *  can go on pressing buttons at a screen that is no longer the game: the
 *  capture card lost its signal, the console went to its HOME menu, an
 *  error message is up, the controller was disconnected. Its own detectors
 *  look for what the game should show, not for this.
 *
 *  While a program runs, every so many minutes (a setting of Claude's
 *  panel, off unless set), one picture of its console goes to Claude Haiku,
 *  which says in one word whether it is the game. When it is not, a second
 *  picture is taken half a minute later (a fade to black between two
 *  screens is no problem); only when that one is not the game either is the
 *  user told, in the log and in Claude's panel. Once the game is back, that
 *  is said too. Nothing is pressed and the program is not stopped.
 *
 *  The idea is dayfine's lab (github.com/dayfine/Arduino-Source, branch
 *  agents, lab/scripts/watchdog_shot.py, MIT), which has Haiku sort a
 *  screenshot of the lab's Switch into "in game", "dead feed", "colour
 *  bars" and "HOME" for its night check.
 *
 *  A check costs about a fifth of a cent (a picture of 800 pixels and a
 *  short answer from Haiku), and counts towards the limits per day and per
 *  month (Assistant_Budget.h).
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_Assistant_Watch_H
#define PokemonAutomation_AIPlaysAll_Assistant_Watch_H

#include <functional>
#include <memory>
#include <QByteArray>
#include <QString>
#include "Assistant_Claude.h"

class QTimer;

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace Assistant{

struct AppHooks;


//  What Claude said of one picture.
enum class WatchState{
    GAME,           //  The game, as a program that plays it expects.
    NO_SIGNAL,      //  Black, "no signal", colour bars, a broken picture.
    HOME,           //  The console's own menus, not a game.
    ERROR_MESSAGE,  //  An error, "the software was closed", a lost controller...
    OTHER,          //  Something else a program would not expect.
    UNKNOWN,        //  The answer could not be read.
};

struct WatchVerdict{
    WatchState state = WatchState::UNKNOWN;
    //  Claude's sentence on what it sees.
    QString what;
};

//  The model, the instructions and the picture of one check. "program" is
//  the name of the program that runs. (Also for the tests.)
ClaudeRequest watch_request(const QByteArray& picture, const QString& program);

//  The answer's text, read: one JSON object {"state": ..., "what": ...},
//  also inside other text or a code block. (Also for the tests.)
WatchVerdict parse_watch_answer(const QString& text);

//  "the console's HOME menu"
QString watch_state_text(WatchState state);


class Watcher{
public:
    //  "report": a line for the user, and whether it is a problem (false:
    //  the game is back).
    using Report = std::function<void(const QString& line, bool problem)>;

    Watcher(ClaudeClient& claude, const AppHooks& hooks, Report report);
    ~Watcher();
    Watcher(const Watcher&) = delete;
    void operator=(const Watcher&) = delete;

    //  Every so many minutes; 0 stops the checks.
    void set_minutes(int minutes);
    int minutes() const{ return m_minutes; }

    //  One check now, as the timer would make it. (Also for the tests.)
    void check_now();

    //  Times: 0 for the tests (the second look comes at once).
    void set_recheck_ms(int milliseconds){ m_recheck_ms = milliseconds; }

private:
    void look(bool second);
    void judged(const WatchVerdict& verdict, bool second, const QString& program);

private:
    ClaudeClient& m_claude;
    const AppHooks& m_hooks;
    Report m_report;
    int m_minutes = 0;
    int m_recheck_ms = 30000;
    std::unique_ptr<QTimer> m_timer;
    std::shared_ptr<HttpCall> m_call;
    //  A problem was reported and the game has not been seen since.
    bool m_reported = false;
    //  Why the last look gave no verdict, as the log has it: said once.
    QString m_problem;
    void no_verdict(const QString& why);
    std::shared_ptr<bool> m_alive;
};



}
}
}
#endif
