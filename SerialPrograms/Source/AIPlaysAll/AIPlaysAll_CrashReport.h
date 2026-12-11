/*  AIPlaysAll Crash Report
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  When the program crashes (an access violation or another Windows
 *  exception, a C++ exception that nobody caught, std::terminate, abort(),
 *  a pure virtual call), it writes a folder Debug/Crash-<time>/ next to
 *  the program (in the folder of its installation):
 *
 *    - Crash.txt     what happened: the kind, the exception and where (the
 *                    module and the offset in it), the message of a C++
 *                    exception, the stack, the build and the time;
 *    - Minidump.dmp  for a developer, with the PDB of the build;
 *    - Log.log       the end of the log file as it was at the crash.
 *
 *  At the next start the main window offers it once: "Copy for Claude"
 *  (as text, or as a file Crash.md when it is too long for a chat message,
 *  like the Copy for Claude of the programs page) or open the folder.
 *
 *  The writing at the crash uses only what Windows offers (no Qt, no heap of
 *  its own where that can be helped): what is needed is put ready when the
 *  handlers are installed.
 *
 *  On Linux and macOS: the same folder from a handler of the fatal signals
 *  (SIGSEGV, SIGBUS, SIGILL, SIGFPE, SIGABRT) and std::terminate, with
 *  Crash.txt (the stack as library + offset, for addr2line) and Log.log;
 *  there is no minidump there.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_CrashReport_H
#define PokemonAutomation_AIPlaysAll_CrashReport_H

#include <string>
#include <QString>
#include <QStringList>

class QWidget;

namespace PokemonAutomation{
namespace AIPlaysAll{


//  The test of it (CI): "--crash-test <folder>" starts the program three
//  times with "--crash-test-child <kind> <folder>", which crashes on
//  purpose, and checks what each crash left behind. Report:
//  <folder>/crash-test.txt; exit code 0 when everything holds.
extern const char* const CRASH_TEST_OPTION;
extern const char* const CRASH_CHILD_OPTION;


//  Installs the handlers of the whole process. "debug_folder": where the
//  folders Crash-<time> go (made when needed). "log_file": the log whose end
//  is copied (may be empty). "build": the build, for Crash.txt. Again: the
//  new folders are used, the handlers stay.
void install_crash_reporting(
    const std::string& debug_folder,
    const std::string& log_file,
    const std::string& build
);


//  The folders Crash-<time> in "debug_folder" that were not offered yet,
//  newest first.
QStringList pending_crashes(const QString& debug_folder);
//  What "Copy for Claude" gives for one of them: Crash.txt and the end of
//  the log, without what is private (AIPlaysAll_Scrub.h).
QString crash_report(const QString& crash_folder);
//  It was offered: not again.
void mark_crash_offered(const QString& crash_folder);

//  At the start, with the main window up: when the last run crashed, a
//  message over "window" with Copy for Claude, Open the folder and Not now.
//  All crashes that were not offered yet are then marked as offered.
void offer_last_crash(QWidget* window, const QString& debug_folder);


bool is_crash_child(int argc, char* argv[]);
int run_crash_child(int argc, char* argv[]);
bool is_crash_test(int argc, char* argv[]);
int run_crash_test(int argc, char* argv[]);


}
}
#endif
