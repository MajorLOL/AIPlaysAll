/*  AIPlaysAll: start the program that ran again, after a crash, a power cut
 *  or a restart of the computer (Windows Update)
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  14 December 2026: a night run of the FRLG AutoStory only goes on when
 *  somebody presses Start again after Windows restarted the computer for an
 *  update, or after the program crashed. After every save the story program
 *  sets its start to that save, so pressing Start is all it needs.
 *
 *  With "Start again after a crash or a restart" on (in the settings of the
 *  installation, off by default):
 *
 *    - when a program starts on the programs page, a note goes into the
 *      folder of the installation (AIPlaysAll-Running.json: the game, the
 *      program, when it started, and every minute that it still runs). The
 *      note goes away when the program ends (Stop, done or an error) and
 *      when the program is closed normally;
 *    - so a note that is still there at the next start means the program
 *      was ended while it ran: a crash, a power cut, or Windows that shut
 *      down or restarted (the window is closed then too, but Windows says
 *      so first, and the note stays);
 *    - the next start opens the programs page of that game with that
 *      program picked, without the intro, with a card "Starts again by
 *      itself in 60 s. Close this card to prevent it." and then presses
 *      Start: the same function as the button.
 *
 *  Not when the note is older than a day, at most 3 times an hour, and not
 *  again when the program was started again this way and the program ended
 *  again within 3 minutes (a crash at its start would only repeat).
 *
 *  The main window starts an installation again when it ended without being
 *  asked to (it crashed) and its note asks for it, and opens one at its start
 *  when its note asks for it, also when "Open at start" is off.
 *
 *  On Windows the main window also asks Windows to start it again after an
 *  update restart (RegisterApplicationRestart: Windows does that when
 *  "Automatically save my restartable apps" is on in its sign-in options),
 *  and "Start AIPlaysAll when Windows starts" (installation 1, off by
 *  default) puts the program in the list of what Windows starts at sign-in.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_Resume_H
#define PokemonAutomation_AIPlaysAll_Resume_H

#include <stdint.h>
#include <vector>
#include <QString>
#include <QStringList>

namespace PokemonAutomation{
namespace AIPlaysAll{


constexpr int RESUMES_PER_HOUR = 3;
constexpr int64_t RESUME_WAIT_MS = 60 * 1000;
//  A note older than this is not followed (the computer was off for days).
constexpr int64_t RESUME_MAX_AGE_MS = 24 * 60 * 60 * 1000;
//  A run that was itself a resume and ended within this: not again.
constexpr int64_t RESUME_QUICK_END_MS = 3 * 60 * 1000;

//  The option of the command line that sets the folder the program works in
//  (its data), for Windows' list of programs at sign-in and its restart after
//  an update, which start it somewhere else: "--start-in <folder>".
extern const char* const START_IN_OPTION;


//  ---- The note, and the rules (pure, for the test)

struct RunNote{
    QString game;           //  the game's name, as on its tile
    QString program;        //  the program's name, as in the list
    int64_t started = 0;    //  ms since 1970
    int64_t alive = 0;      //  the last time it still ran (ms since 1970)
    bool resume = false;    //  the option was on when it started
    bool resumed = false;   //  this run was itself a resume
    QString build;
};

//  "folder": the folder of the installation's data, with "/".
QString run_note_path(const QString& folder);
bool write_run_note(const QString& folder, const RunNote& note);
bool read_run_note(const QString& folder, RunNote& note);
void remove_run_note(const QString& folder);
//  The resumes of the last hour of this installation (ms since 1970).
std::vector<int64_t> read_resumes(const QString& folder);
void write_resumes(const QString& folder, const std::vector<int64_t>& times);

struct ResumeDecision{
    bool resume = false;
    //  Why not, in a sentence (empty: there was nothing to resume).
    QString why;
};
ResumeDecision decide_resume(
    const RunNote& note, bool option_on, int64_t now, const std::vector<int64_t>& resumes
);


//  ---- This process (an installation)

//  At the start, after the settings were read: reads the note of this
//  installation (and takes it away), decides, and logs it. True: a program
//  is to be started again ("game" and "program").
bool prepare_resume_at_start(bool option_on);
//  The program that is to be started again (false: none).
bool resume_due(QString& game, QString& program);
//  The programs page took it (it counts once).
bool take_resume(const QString& game, const QString& program);
//  The page started it, or the card was closed.
void resume_started();
void resume_cancelled();

//  The programs page: a program started here ("resume_on": the option is on),
//  still runs (written at most once a minute), and ended.
void run_started_here(const QString& game, const QString& program, bool resume_on);
void run_still_running();
void run_ended_here();

//  Windows (or the desktop) is shutting down: the note stays at the end. The
//  main window says so for the installations in it too.
void note_session_ending();
bool session_ending();
//  Connects note_session_ending() to the application's signal of it.
void watch_session_end();
//  The program closes normally: the note goes, unless the session ends.
void closing_normally();


//  ---- The main window, for its installations

//  The installation whose data is in "folder" has a note that asks to start
//  its program again.
bool resume_pending_in(const QString& folder);
//  It was closed or ended on purpose: its note goes (not when the session ends).
void forget_run_in(const QString& folder);


//  ---- Windows

//  "--start-in <folder>": the program works in that folder. Before anything
//  else of the program (main()).
void apply_start_in(int argc, char* argv[]);
//  The command line that starts the main window again in this data folder.
QStringList restart_arguments();
//  Installation 1 only: puts the program in (or takes it out of) the list of
//  what Windows starts at sign-in (HKCU\...\Run, "AIPlaysAll").
void set_start_with_windows(bool on);
bool starts_with_windows();
//  The main window: asks Windows to start it again after an update restart.
void register_restart_with_windows(bool on);


}
}
#endif
