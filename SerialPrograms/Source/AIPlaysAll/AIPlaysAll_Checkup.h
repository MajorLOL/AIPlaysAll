/*  AIPlaysAll Checkup
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The self-test of the user's own setup: one check for each part that a
 *  program needs (the folders, the downloaded resources, the capture card,
 *  the board on its COM port, the measured timing, the Claude API key, the
 *  phone on USB, Tesseract and the models of the Pokemon GO bot,
 *  the updates), each with a state (OK, a warning, FAILED or skipped), what it
 *  found and what to do about it. Nothing is pressed on a console or tapped on
 *  a phone (it gets one key without a meaning, to see that it takes any), and
 *  no setting is changed.
 *
 *  It is made so that Claude can run it without the user:
 *
 *  -   On the command line: "AIPlaysAll.exe --self-test [report.json]" runs it
 *      without a window, writes the report as JSON (and as text next to it)
 *      and ends with an exit code: 0 when nothing FAILED, 1 when something
 *      did, 2 when the report could not be written. Claude Code runs it on
 *      the user's computer, and the workflow of the builds runs it too.
 *  -   In Claude's panel: the tool "run_self_test" (Assistant_ChatTools).
 *  -   At every start, in the background, a while after the window is up: the
 *      report is kept in the settings folder (AIPlaysAll-SelfTest.json), and a
 *      message is shown only when a check FAILED that did not fail the time
 *      before.
 *
 *  The person sees one small window (About, "Run the self-test"): the list,
 *  "Run again" and "Copy the report", a text to hand to Claude.
 *
 *  The way the command line runs (no main window, no settings written, a
 *  report and an exit code that a script can read) follows the headless mode
 *  of Di Fan's (dayfine) fork of Pokemon Automation (MIT,
 *  github.com/dayfine/Arduino-Source, branch lab/headless-run,
 *  docs/design/Headless-CC.md), and the idea of one check of the whole setup
 *  with a verdict per part his "doctor" command of GamePilot. The code is
 *  AIPlaysAll's own: that headless mode runs a program and needs the lab's
 *  profiles, which this fork does not have.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_Checkup_H
#define PokemonAutomation_AIPlaysAll_Checkup_H

#include <functional>
#include <vector>
#include <QJsonObject>
#include <QString>
#include <QStringList>
#include "AIPlaysAll/Assistant/Assistant_Claude.h"

class QApplication;
class QWidget;

namespace PokemonAutomation{
namespace AIPlaysAll{


extern const char* const SELF_TEST_OPTION;      //  --self-test [report.json]


enum class CheckState{
    OK,
    WARNING,    //  It works, but something is worth a look.
    FAILED,     //  It does not work: what is set up for it cannot run.
    SKIPPED,    //  Not set up, or not needed: nothing to check.
};

//  "ok", "warning", "failed", "skipped" (in the report and the JSON).
const char* check_state_code(CheckState state);

struct CheckResult{
    QString id;             //  "resources", "claude_api", ...
    QString name;           //  English, for the report.
    CheckState state = CheckState::SKIPPED;
    QString detail;         //  What was found, in English.
    QString fix;            //  What to do, in English. Empty when nothing is to be done.
    //  The same in the language of the program, for the window.
    QString name_shown;
    QString detail_shown;
    QString fix_shown;
    qint64 ms = 0;          //  How long the check took.
};

struct CheckupReport{
    QString build;
    QString time;           //  ISO 8601, local time.
    QString computer;       //  The system ("Windows 11 Version 24H2"), no name of the user.
    std::vector<CheckResult> checks;
    //  What the hardware measured at the start of the last program ("hardware"
    //  of AIPlaysAll-WaitTimes.json, empty: not measured): the report shows it
    //  as an overview, Good/Fair/Poor per part (AIPlaysAll_HardwareOverview.h).
    QJsonObject hardware;

    int count(CheckState state) const;
    bool any_failed() const{ return count(CheckState::FAILED) > 0; }
    //  The report as text, in English: what the user hands to Claude.
    QString text() const;
    QJsonObject json() const;
    static CheckupReport from_json(const QJsonObject& json);
};


//  What the checks need from the program, read where the settings live (the
//  thread of the interface, or the start of the command line).
struct CheckupInputs{
    QString build;
    QString project_url;
    QString settings_folder;    //  With a slash at the end.
    QString user_folder;
    QString resource_folder;
    QString program_folder;     //  Where AIPlaysAll.exe is.
    //  The folders of OneDrive on this computer (Windows says them in the
    //  environment; empty anywhere else).
    QStringList onedrive_folders;
    QString claude_key;
    bool claude_key_unreadable = false;
    QString claude_workspace;
    //  Who answers (Assistant_Claude.h, OtherModel). Not active: Claude.
    Assistant::OtherModel other_model;
    //  And who plays, when that is at another service.
    bool play_apart = false;
    Assistant::OtherModel play_model;
    //  When the token of the sign-in with ChatGPT ends, in seconds since 1970.
    qint64 chatgpt_expires = 0;
    QString mobile_host;
    int mobile_port = 0;
    QString mobile_token;
    QStringList cameras;        //  The names of the capture devices; empty: asked by the check.
    //  The serial ports: "COM3 (USB VID 303A PID 1001, Espressif)".
    QStringList ports;
    QStringList port_hints;     //  For each port: "esp32", "pico", "usb-serial", "ftdi" or "".
    //  The last time a board restarted from too little power in the last day
    //  ("14:02", see AIPlaysAll_Brownout.h), or empty; and whether no board
    //  connected after it.
    QString brownout_time;
    bool brownout_not_connected_since = false;
    //  The network is asked (the API key, the updates). Off: those checks are skipped.
    bool network = true;
    //  The check for updates (off at the start: the program asks then already).
    bool updates = true;
};
CheckupInputs current_checkup_inputs();


//  Another part of the program can add a check of its own (a thread that
//  builds a new connection: mGBA, Twitch, ...). It runs after the built-in
//  ones, in the thread of the checks: it must not touch a widget.
void add_checkup(std::function<CheckResult(const CheckupInputs& inputs)> check);

//  Runs every check, one after the other, and returns when they are done (at
//  most about a minute: each check that asks the network or the phone has a
//  time limit). "progress" gets each result as it comes. Needs no window; in
//  a thread other than the interface's it must not be given inputs that were
//  not read in that thread.
CheckupReport run_checkups(const CheckupInputs& inputs, const std::function<void(const CheckResult&)>& progress = {});

//  The same in a thread of its own: "done" is called in the thread of the
//  interface, unless "context" is gone by then.
void start_checkups(QObject* context, const CheckupInputs& inputs, std::function<void(const CheckupReport& report)> done);


//  The report of the last run, kept in the settings folder.
QString last_checkup_path();            //  .../AIPlaysAll-SelfTest.json
bool read_last_checkup(CheckupReport& report);
bool write_checkup(const CheckupReport& report, const QString& json_path, QString& error);

//  The checks that FAILED now and did not fail in "before".
QStringList new_failures(const CheckupReport& before, const CheckupReport& now);


//  The command line (see above). "argc"/"argv" as main() has them.
bool is_self_test(int argc, char* argv[]);
int run_self_test(QApplication& application, int argc, char* argv[]);

//  The list of the checks, "Run again", "Copy the report", in the panel of
//  the window that "parent" is in (a window of its own only where there is no
//  panel). "headline": a line over it (what broke), or empty.
void show_checkup_window(QWidget* parent, const QString& headline = QString());

//  At the start, a while after the window is up (not in a test of the build).
void start_checkup_at_start(QWidget* window);

//  The checks of this file that need no setup (the state rules, the report,
//  the JSON there and back): the number that failed, what failed in "report".
int checkup_tests(QStringList& report);



}
}
#endif
