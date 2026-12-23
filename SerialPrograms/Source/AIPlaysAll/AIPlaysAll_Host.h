/*  AIPlaysAll Main Window (the host)
 *
 *  Part of AIPlaysAll (AIPlaysAll before), which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The program is one window: the overview of the installations. An
 *  installation is a process of its own (see AIPlaysAll_Instances.h: its folder,
 *  its capture card, its microcontroller) but it has no window of its own: it is
 *  started with
 *
 *      AIPlaysAll.exe --installation <id> --embed-in <window>
 *
 *  and its windows (the intro and the setup, the games, the main window) are
 *  children of a window of this one (see AIPlaysAll_Embed.h). This window shows
 *  the one that is opened and hides the others; the way back to the overview
 *  is the button "Installations" in every installation. There is one
 *  button on the taskbar, and closing this window closes the installations
 *  that are in it.
 *
 *  Its window is gone at once, and its process when the installations have
 *  ended: one stops its program first and says so on Discord, and is ended when
 *  that takes too long. The program that is started meanwhile (by the updater,
 *  or by a person) waits for it, and opens then. While it closes it opens and
 *  shows nothing any more, and it ends after a minute, whatever hangs.
 *
 *  Windows only (a window of another process can only be a child of a window
 *  here); elsewhere, and with --standalone, installation 1 is a window of its
 *  own, as before. Starting the program with no option, or with --host, makes
 *  this the main window.
 *
 *  An installation that is started on its own, with only
 *
 *      AIPlaysAll.exe --installation <id>
 *
 *  (how an update starts the program again, and what the overview of a window of
 *  its own did) makes no window: it asks the main window to open it ("open <id>"
 *  on its connection), or starts the main window with --open-installation <id>,
 *  and ends. In build 0.2.0.167 an update in installation 2 started it again as
 *  a window of its own, next to a second window for the installations.
 *
 *  The workflow runs
 *
 *      AIPlaysAll.exe --host-test <folder>
 *
 *  that opens installations in this window, as a person would: first a window
 *  that is only a colour (the probe of AIPlaysAll_Embed.h) as an installation, to
 *  check what Windows says about the windows, then the program itself as two
 *  installations (its setup, and its main window). Pictures go to the folder.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_Host_H
#define PokemonAutomation_AIPlaysAll_Host_H

#include <QString>
#include <QStringList>

class QApplication;

namespace PokemonAutomation{
namespace AIPlaysAll{


extern const char* const HOST_OPTION;           //  --host
extern const char* const STANDALONE_OPTION;     //  --standalone
extern const char* const HOST_TEST_OPTION;      //  --host-test <folder>
extern const char* const OPEN_INSTALLATION_OPTION;  //  --open-installation <id>

//  Reads what the program was started with (first thing in main()). Without an
//  option at all, on Windows, this process is the main window.
void read_host_options(int argc, char* argv[]);

//  This process is the main window (the overview, with the installations in it).
bool is_host();

//  The main window, until it is closed. 0 when it ends well.
int run_host(QApplication& application);

//  The command line of the main window that opens installation "id" first (on
//  Windows; elsewhere the installation's own command line).
QStringList host_arguments(const QString& id);
//  The installation that a start with this command line (without the program)
//  should give to the main window: its id when the command line is only
//  "--installation <id>", on Windows; empty when the process goes on itself.
QString installation_for_host(const QStringList& arguments);
//  Gives this installation to the main window when it was started on its own
//  (see above). True: it was given, this process ends without a window.
bool hand_installation_to_host(int argc, char* argv[]);

//  The test (see above).
int run_host_test(QApplication& application, const QString& folder);


}
}
#endif
