/*  AIPlaysAll Update Window
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The window that offers a newer build: what is new in it, and a button
 *  that installs it (AIPlaysAll_Updater.h), over this copy or next to it.
 *
 *  At the start, installation 1 asks GitHub once whether there is a newer
 *  build (a few seconds after its window is up), unless "Check for updates
 *  when AIPlaysAll starts" is off (in About, and in this window). When there
 *  is one, and it is not the build the user chose to skip, the window opens.
 *  Without an answer (no network, GitHub limits) nothing is shown: the check
 *  only writes to the log.
 *
 *  While the window stays open it asks again every half hour, also while a
 *  program runs. A newer build is then shown in the top bar ("Update
 *  0.3.0.89", newer_build()); a click opens this window in the panel. Nothing
 *  opens over a program on its own, and nothing is stopped until Install.
 *
 *  The page with the settings asks when it opens, in every installation
 *  (look_for_update()): until 29 December 2026 only installation 1 asked, and
 *  the page of the others always said that this is the newest build.
 *
 *  After an update (by the program, or a newer build unpacked by hand), the
 *  first start shows once what is new in the builds since the one that ran
 *  before (the "What's new" of their releases), so testers see what it fixes:
 *  in the installation that the user looks at first (show_whats_new_once()).
 *  Until 1 January 2027 only installation 1 showed it, so it came up when that
 *  one was opened, hours after the update, and seemed to belong to its phone.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_UpdateDialog_H
#define PokemonAutomation_AIPlaysAll_UpdateDialog_H

#include <functional>
#include <memory>
#include <QString>
#include <QStringList>
#include "AIPlaysAll_Update.h"

class QDialog;
class QWidget;

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace Assistant{
    class HttpTransport;
}


//  The settings of the updates (QSettings "AIPlaysAll/Updates", for every copy).
bool update_check_at_start();               //  On unless turned off.
void set_update_check_at_start(bool on);
UpdateChannel update_channel();             //  As chosen; else the stable builds (a new copy) or the betas (a copy updated before).
void set_update_channel(UpdateChannel channel);
QString skipped_update();                   //  "0.2.0.12": not offered at the start.
void set_skipped_update(const QString& build);


struct UpdateLook;       //  AIPlaysAll_Setup.h


//  Where this program is, and how to start it again.
struct UpdateTarget{
    QString program;            //  The folder of AIPlaysAll.exe, with "/".
    QString data;               //  The folder of the data (installation 1's), with "/".
    QStringList restart;        //  The command line for the program after the update.
    //  Only for the tests: the update is downloaded and unpacked, but no
    //  process is started or closed ("next to it" is installed all the same,
    //  next to "program").
    bool dry_run = false;
};
UpdateTarget this_program();


//  The window, not shown yet. "transport" has to stay for as long as the
//  window; nullptr: the window makes a connection of its own. "at_start": it
//  was opened by the check at the start (it then offers to skip the build).
std::unique_ptr<QDialog> make_update_dialog(
    QWidget* parent, const UpdateResult& result, const UpdateTarget& target,
    Assistant::HttpTransport* transport, bool at_start
);

//  The same, shown without waiting, deleted when it is closed.
void show_update_dialog(QWidget* parent, const UpdateResult& result, bool at_start);


//  At the start of an installation, once its window is up: what is new after
//  an update (see above). In installation 1 it also says how the last update
//  went (when one ran), cleans up after it, and checks for a newer build. Does
//  nothing in a test run.
void start_update_check_at_start(QWidget* window, const QString& project_url, const QString& build);

//  What show_whats_new_once() looks at. Only the tests give something else
//  than what is here.
struct WhatsNewSource{
    //  The build that last showed what is new in it (a version_number()), for
    //  all installations together. Both or none.
    std::function<int()> seen;
    std::function<void(int build)> set_seen;
    //  The user can see this window now (window_on_screen()).
    std::function<bool(QWidget* window)> on_screen;
    Assistant::HttpTransport* transport = nullptr;
    int look_ms = 1500;
};
//  Shows what is new in this build in the panel of "window" as soon as the
//  user looks at it, unless another installation showed it before that.
//  "updated": the program was updated just now.
void show_whats_new_once(
    QWidget* window, const QString& project_url, const QString& build, bool updated,
    WhatsNewSource source = WhatsNewSource()
);

//  The newer build that a check found and that is not installed or skipped
//  ("0.3.0.89"), for the top bar; empty when there is none.
QString newer_build();
//  Offers it in the panel of "window" (the button of the top bar, or of the
//  page with the settings: there also a build that was skipped).
void show_newer_build(QWidget* window);
//  The tool tip of that button: the build, the first points of what is new
//  in it, and that nothing installs by itself. Empty when there is none.
QString newer_build_tip();

//  Asks GitHub now whether a newer build is out, for the page with the
//  settings, in any installation. Not again within a minute, unless its
//  button was "pressed" or there was no answer. "transport": only for the
//  tests, which ask nothing without one.
void look_for_update(
    QWidget* window, const QString& project_url, const QString& build, bool pressed,
    Assistant::HttpTransport* transport = nullptr
);
//  What the last check of this installation found.
UpdateLook update_look();

//  Before the intro and the setup, in installation 1: asks GitHub (at most a
//  few seconds) whether a newer build is out, and offers it in a window of its
//  own. So a build whose start is broken (the black screen of build 110) can
//  always be updated. True when the update was started: the program then has
//  to end at once, so that the new files can take the place of the old ones.
//  The check a few seconds after the main window is up is then not done again.
bool update_before_start(const QString& project_url, const QString& build);



}
}
#endif
