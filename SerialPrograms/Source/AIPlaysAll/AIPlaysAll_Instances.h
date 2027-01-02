/*  AIPlaysAll Installations
 *
 *  Part of AIPlaysAll (AIPlaysAll before), which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  More than one installation of AIPlaysAll can run at the same time, each with
 *  a Switch of its own: its own capture card and its own microcontroller. An
 *  installation is a process of its own with settings of its own; an overview
 *  of all of them, as miniatures, is a window of its own too. (In the code an
 *  installation is called an "instance": "installation" is also the word for
 *  the steps of a microcontroller's setup.)
 *
 *  Where the data is
 *  -----------------
 *  The first installation, number 1, is the one that has always been there: its
 *  settings, logs and pictures are where they were, in the folder of the program
 *  (the folder that it is started in). The others keep all of that in
 *
 *      Installations/<number>/
 *          UserSettings/, Screenshots/, AIPlaysAll.log ...   (not for number 1)
 *          installation.json                                the name, when it was made
 *          status.json                                      "I am here": see below
 *          miniature.jpg                                    the miniature
 *          running.lock                                     held while it runs
 *
 *  next to the program; for number 1 only the last four of these are in that
 *  folder. The custom languages (Languages/) are shared by all installations.
 *  Which installation a process is, is told on the command line:
 *
 *      AIPlaysAll.exe                          installation 1
 *      AIPlaysAll.exe --installation 2         installation 2 (a new one starts with
 *                                            the setup, with no intro film)
 *      AIPlaysAll.exe --installations          the overview of all of them
 *
 *  Starting an installation that already runs shows the overview instead.
 *
 *  What an installation tells the overview
 *  ---------------------------------------
 *  About once a second, while it has a window, it writes status.json (its
 *  process number, the time, what it is doing and what its window shows) and,
 *  every five seconds, miniature.jpg: the picture of its capture card when it has
 *  one that runs, otherwise a picture of its window. It writes over the same two
 *  files (AIPlaysAll_SteadyFile.h). The overview reads them: an installation that
 *  wrote its status in the last few seconds is running.
 *
 *  How the windows talk
 *  --------------------
 *  Each installation, and the overview, listens on a local connection (a named
 *  pipe on Windows) for one-line commands. The only one is "show": bring your
 *  windows to the front. The overview sends it to open an installation that
 *  runs; an installation sends it to the overview (which it starts when it is
 *  not there) to go back to the miniatures.
 *
 *  The workflow that makes the builds also runs
 *
 *      AIPlaysAll --installation ci-test --installation-test
 *      AIPlaysAll --installations-hub-test <folder>
 *
 *  the first is an installation that starts with a folder of its own, reports
 *  itself, answers on its connection, and starts this program a few times more
 *  to see that it ends (--closing-test-child); the second shows the overview
 *  with what the first left behind, and saves a picture of it.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_Instances_H
#define PokemonAutomation_AIPlaysAll_Instances_H

#include <stdint.h>
#include <chrono>
#include <functional>
#include <memory>
#include <string>
#include <vector>
#include <QImage>
#include <QJsonObject>
#include <QObject>
#include <QString>
#include <QStringList>
#include "AIPlaysAll_InstancePaths.h"

class QApplication;
class QLocalServer;
class QLockFile;
class QJsonObject;
class QWidget;

namespace PokemonAutomation{

class Logger;

namespace AIPlaysAll{


//  Options on the command line.
extern const char* const INSTANCE_OPTION;           //  --installation <id>
extern const char* const INSTANCES_OPTION;          //  --installations
extern const char* const INSTANCE_TEST_OPTION;      //  --installation-test
extern const char* const INSTANCES_HUB_TEST_OPTION; //  --installations-hub-test <folder>
extern const char* const CLOSING_TEST_CHILD_OPTION; //  --closing-test-child <port>, "hang" or "hold:<ms>:<ms>"


//  ---------------------------------------------------------------------
//  Which installation this is
//  ---------------------------------------------------------------------

//  An id is made of letters, digits, '-' and '_', at most 32: it is a folder name.
bool valid_instance_id(const QString& id);

//  What the command line says: the id after --installation (empty: it was not
//  given) and whether --installations is there. False: the id is missing or not
//  valid ("error" says what is wrong). Changes nothing of the program.
bool parse_instance_options(int argc, char* argv[], std::string& id, bool& overview, QString* error = nullptr);

//  Reads --installation <id> and --installations from the command line and keeps
//  them. Call it first thing in main(), before any path of the program is used.
//  False: see parse_instance_options(); nothing is kept then.
bool read_instance_options(int argc, char* argv[], QString* error = nullptr);

//  The process is the overview (--installations).
bool is_overview_process();

//  Whether this is a run of the tests: the installation then does not report
//  itself, and a second start of it is not turned into the overview.
void set_test_run(bool test_run);
bool is_test_run();

//  A run of the tests, and a start with --no-devices, opens no board, no
//  capture card, no phone and no controller on the network: on the PC of a
//  user those are connected to consoles and games of their own. A program that
//  such a run starts (a child process) keeps off them too.
extern const char* const NO_DEVICES_OPTION;         //  --no-devices
void set_keep_off_devices();
bool keep_off_devices();
//  The same for an address: one of this computer itself (a server that the
//  test made) is allowed.
bool keep_off_address(const QString& host);
//  Says once per device in the log that it is left alone.
void log_kept_off(const std::string& device);


//  ---------------------------------------------------------------------
//  Where the data is: see AIPlaysAll_InstancePaths.h (shared_base_path(),
//  instance_meta_path(), instance_data_path(), runtime_base_path() ...)
//  ---------------------------------------------------------------------

//  A name for something that each installation keeps for itself in the
//  settings of the user (QSettings): the key for installation 1, a key of its
//  own for the others.
QString instance_setting_key(const QString& key);
QString instance_setting_key_for(const QString& key, const std::string& id);


//  ---------------------------------------------------------------------
//  The list of installations, and what an installation tells about itself
//  ---------------------------------------------------------------------

//  What a name may be: one line, without the characters of a control, no more
//  than INSTANCE_NAME_LENGTH characters. Empty when nothing is left.
constexpr int INSTANCE_NAME_LENGTH = 40;
QString clean_instance_name(const QString& name);

struct InstanceInfo{
    //  The folder name: "1", "2", ...
    QString id;
    //  The name that was given; empty: "Installation <id>" (in the language of the program).
    QString name;
    bool main = false;
    //  Opened when the program starts ("Open at start" on the overview). The
    //  first installation is, unless that was taken away ("off" in its
    //  installation.json); another one only when it was asked ("start").
    bool at_start = false;
    //  It wrote its status in the last few seconds.
    bool running = false;
    //  Made a moment ago, no status yet: the process is starting.
    bool starting = false;
    //  Asked to close, and its process has not ended yet (only the main window
    //  knows this: it started the process).
    bool closing = false;
    //  What it is doing: "setup", "games", "program", "running" (a program runs);
    //  empty when it does not run.
    QString state;
    //  What its window shows ("Pokémon FireRed: AutoStory"); may be empty.
    QString title;
    qint64 pid = 0;
    //  The miniature of the last time; null: there is none yet.
    QImage picture;
    //  What it uses, from its usage.json (AIPlaysAll_Usage.h), when it runs and
    //  wrote that in the last INSTANCE_USAGE_MSEC; -1: not known.
    double cpu = -1;                //  the processor, percent of the whole PC (the last 10 s)
    double memory = -1;             //  bytes in RAM
    double pc_cpu = -1;             //  the whole PC: the processor, percent
    double pc_memory_used = -1;     //  the whole PC: bytes of RAM in use
    double pc_memory_total = -1;
    qint64 usage_updated = 0;       //  when it wrote them (ms since the epoch)
    //  AIPlaysAll (18 December 2026): the COM port of its board, shown on its
    //  tile ("which COM does each installation use?", MajorLOL). Open: the
    //  board is open in it now (its status.json says so). Otherwise the port
    //  it used last ("board_port" in the store Setup), when there is one.
    QString board_port;
    bool board_open = false;
    //  It uses the phone on this computer's USB now (its status.json says so),
    //  and when it did last (ms since the epoch, "phone_used" in the store
    //  Setup; 0: never).
    bool phone_open = false;
    qint64 phone_used = 0;
    //  AIPlaysAll, the new look: what it plays, in more detail than "title"
    //  ("play" in its status.json, see Canvas::play_report()).
    QJsonObject play;
};

//  How old the numbers of usage.json may be (written every 10 s).
constexpr qint64 INSTANCE_USAGE_MSEC = 30000;
//  Fills the numbers of usage.json into "info" (they stay -1 when the file is
//  not there or too old).
void read_instance_usage(InstanceInfo& info, const QJsonObject& usage, qint64 now);

//  What the installations that run use together, for the overview.
struct InstanceUsageTotal{
    int counted = 0;                //  installations with numbers
    double cpu = 0;                 //  percent of the whole PC
    double memory = 0;              //  bytes
    //  The whole PC, from the newest numbers; -1: not known.
    double pc_cpu = -1;
    double pc_memory_used = -1;
    double pc_memory_total = -1;
};
InstanceUsageTotal instance_usage_total(const std::vector<InstanceInfo>& infos);

//  How long a status counts as "it runs".
constexpr qint64 INSTANCE_ALIVE_MSEC = 6000;
//  How long a new installation is "starting".
constexpr qint64 INSTANCE_STARTING_MSEC = 20000;
//  The size of a miniature.
constexpr int MINIATURE_WIDTH = 480;
constexpr int MINIATURE_HEIGHT = 270;

class InstanceRegistry{
public:
    //  "scratch": the folder of the program, with "/" at the end.
    explicit InstanceRegistry(const std::string& scratch);

    const QString& scratch() const{
        return m_scratch;
    }
    //  The folder with a folder for each installation.
    QString root() const;
    //  The folder of one: its status and its miniature.
    QString folder(const QString& id) const;

    //  Installation 1 first, then the others by number. "now": milliseconds
    //  since the epoch (what the status times are compared with).
    std::vector<InstanceInfo> list(qint64 now, bool with_pictures = true) const;

    //  Makes the next installation: a folder and installation.json. Returns its
    //  id; empty when that did not work.
    QString create(qint64 now) const;

    //  Deletes an installation's folder with everything in it (its settings, its
    //  logs and pictures). Not installation 1, and not one that runs. False:
    //  not removed, and nothing of it deleted (a file in it is in use).
    bool remove(const QString& id, qint64 now) const;

    //  Gives an installation a name of its own (into its installation.json; the
    //  rest of that file is kept). An empty name takes the name away. Any
    //  installation, the first too, running or not. False: not written.
    bool rename(const QString& id, const QString& name) const;

    //  Whether an installation is opened when the program starts (into its
    //  installation.json; the rest of that file is kept). Any installation,
    //  the first too. False: not written.
    bool set_at_start(const QString& id, bool at_start) const;

    //  The status of one, without its picture.
    InstanceInfo read(const QString& id, qint64 now, bool with_picture) const;

private:
    //  Deletes what is left of installations that were removed.
    void sweep_removed() const;

    QString m_scratch;
};

//  The main window starts with installation "first" on the screen. These open
//  too, a moment later and out of sight: the ones that are set to "Open at
//  start", and the ones whose program is to start again ("resume",
//  AIPlaysAll_Resume.h). Installation 1 is one like the others here: after an
//  update in another installation that one comes first (until 24 December 2026
//  number 1 stayed closed then, with the program that had run in it).
QStringList others_to_open(
    const std::vector<InstanceInfo>& list, const QString& first,
    const std::function<bool(const QString& id)>& resume
);


//  What this process tells the overview: the status and, when "picture" is not
//  null, the miniature (it is kept as it was otherwise). Does nothing in a run
//  of the tests. "now": 0 is the time of the clock.
void write_instance_report(const QString& state, const QString& title, const QImage& picture, qint64 now = 0);
//  What the next write_instance_report() tells next to that (InstanceInfo::play).
void set_instance_play(const QJsonObject& play);
//  The same into any folder (with "/" at the end), for a process that is "pid" (0: this one).
bool write_instance_report_to(
    const QString& folder, qint64 pid, qint64 now,
    const QString& state, const QString& title, const QImage& picture
);
//  The installation ends: it is no longer "running" for the overview.
void clear_instance_report();

//  The miniature of what an installation shows now, MINIATURE_WIDTH x
//  MINIATURE_HEIGHT: the latest picture of a capture card that runs, otherwise
//  of "window" when it is on the screen (null when there is none).
QImage instance_picture(QWidget* window);
//  AIPlaysAll: the newest picture of the phone (the programs page gives it
//  each time one comes; a QImage shares its pixels, so no copy). The
//  miniature of an installation with a phone is that picture, as a capture
//  card's is its picture, not the whole window drawn again (11 December 2026).
void set_instance_phone_picture(const QImage& picture);
//  The same for a picture that is given (in a black frame of that size).
QImage fit_miniature(const QImage& picture);


//  ---------------------------------------------------------------------
//  One installation runs once
//  ---------------------------------------------------------------------

//  Held while an installation runs: the lock file in its folder (the overview
//  has its own file, hub.lock, in the folder Installations).
class InstanceGuard{
public:
    //  "folder": the installation's folder (with "/"; made when it is not there).
    explicit InstanceGuard(const QString& folder, const QString& file_name = "running.lock");
    ~InstanceGuard();
    //  False: another process holds it, the installation already runs.
    bool acquired() const;

private:
    std::unique_ptr<QLockFile> m_lock;
};


//  ---------------------------------------------------------------------
//  The windows talk
//  ---------------------------------------------------------------------

//  The name of the local connection of "what": "hub" or "i<id>".
QString instance_link_name(const std::string& scratch, const QString& what);

//  Listens on a local connection; every line that comes in is a command, and the
//  handler is called with it, on the thread of the event loop. The answer is "ok".
class InstanceLink{
public:
    InstanceLink(const QString& name, std::function<void(const QString& command)> handler);
    ~InstanceLink();
    //  False: the name is taken (another process listens on it).
    bool listening() const;
    //  From now on the handler is not called and the answer is "closing", which
    //  is no answer to send_instance_command(): for a window that closes.
    void refuse();

private:
    std::unique_ptr<QLocalServer> m_server;
    std::shared_ptr<bool> m_refuses;
};

//  Sends a command; true when somebody listened and answered it.
bool send_instance_command(const QString& name, const QString& command, int timeout_msec = 800);

//  For a program that runs once: its lock ("file_name" in "folder"), or none
//  when the one that has it took "command" (it comes forward itself). One that
//  closes, or hangs, does not take it: its lock is waited for, "wait_msec" at
//  most. Before, a start while the program was still closing did nothing, and
//  after an update that was the start of the new build.
std::unique_ptr<InstanceGuard> take_guard_or_send(
    const QString& folder, const QString& file_name,
    const QString& link_name, const QString& command, int wait_msec
);

//  A process of this program: the main window, or an installation.
class InstanceProcess{
public:
    explicit InstanceProcess(qint64 pid);
    qint64 pid() const{ return m_pid; }
    bool running() const;
    void end();

private:
    qint64 m_pid;
    //  Windows: its handle, with which its number stays its own.
    std::shared_ptr<void> m_process;
};
//  The ones that have their lock in "Installations" now, on this computer; not
//  this process.
std::vector<InstanceProcess> instance_processes(const std::string& scratch);
//  Waits until they have ended, "limit" at most, and ends the ones that are left
//  then. Returns how many those were. For the updater: every window was asked to
//  close, and one that hangs would keep the new build from starting.
size_t wait_for_or_end(std::vector<InstanceProcess> processes, std::chrono::milliseconds limit);

//  The windows of this installation (the setup, the main window) to the front,
//  also when they were minimized.
void bring_instance_forward();
//  Closes the windows of this installation (what its user would do with the
//  close button of the window), which ends the process.
void close_instance_windows();
//  This process ends after "limit", also when something in it still hangs then.
//  For when it has closed its windows and saved everything: an installation
//  that stays in the background keeps its capture card, its board and its lock.
void end_process_after(std::chrono::milliseconds limit, int exit_code);
//  A window of the installation that the overview may bring forward and a
//  miniature may be made of: the setup's, the main window.
void mark_instance_window(QWidget* window);


//  ---------------------------------------------------------------------
//  Starting installations and the overview
//  ---------------------------------------------------------------------

//  Starts an installation as a process of its own. True when the process started.
bool start_instance_process(const QString& id);
//  Opens an installation from the overview: the window of the one that runs
//  comes forward, the one that does not run is started.
bool open_instance(const QString& id);

//  Starts the overview as a process of its own.
bool start_overview_process();
//  The overview to the front: it is started when it is not there. What an
//  installation's button "Installations" does (the caller puts its own windows away).
bool show_instances_overview();
//  Asks the overview, when it runs, to close (an update of the program does,
//  AIPlaysAll_UpdateDialog.h). False: no overview answered.
bool close_instances_overview();

//  Asks an installation that runs to close its windows (the overview's
//  "Close"). False: nobody answered.
bool close_instance(const QString& id);


//  ---------------------------------------------------------------------
//  An installation that does nothing closes when another one starts
//  ---------------------------------------------------------------------
//
//  MajorLOL asked for this (6 December 2026): two installations on one PC, one
//  of them only open, cost a quarter of their i5-9500T for drawing its window;
//  the one that runs then measured "processor 96 % [POOR]" and a wait factor
//  of x1.46. The main window (AIPlaysAll_Host.h) sends CLOSE_IF_IDLE_COMMAND
//  to the other installations when a program starts in the one that is shown:
//  the person works there, not in them. Each decides itself: it closes only
//  when nothing would be lost (see set_idle_check()). It is closed the way its
//  user closes it, so its options are saved and it opens the same program the
//  next time (#391). Never when it is the one that is shown, and never on its
//  own: an installation that is opened again stays open.

extern const char* const CLOSE_IF_IDLE_COMMAND;     //  "close-if-idle"

//  Stop, pressed in the window of another installation (2 January 2027, MajorLOL:
//  it took too long, as an installation had to be opened first): the program
//  that runs in this installation stops, as with its own button Stop, and the
//  installation stays open. False: nobody answered.
extern const char* const STOP_PROGRAM_COMMAND;      //  "stop-program"
bool stop_instance_program(const QString& id);

//  Asks an installation that runs to close when it does nothing. False:
//  nobody answered (that it answered does not mean it closes).
bool close_instance_if_idle(const QString& id);

//  Why this installation may not be closed now, for the log; empty: it may.
//  The main window of the installation sets what is asked (a program runs,
//  options changed and not started, a panel is open, the stream...). With
//  none set (the setup, the intro) it may not, and never in a run of the tests.
void set_idle_check(std::function<QString()> check);
QString instance_not_idle_reason();
//  What an installation does with CLOSE_IF_IDLE_COMMAND: it closes its
//  windows when instance_not_idle_reason() is empty, and logs either way.
void handle_close_if_idle();

//  The command line of the processes that are started.
QStringList instance_arguments(const QString& id);
QStringList overview_arguments();


//  ---------------------------------------------------------------------
//  The test
//  ---------------------------------------------------------------------

//  The checks that need no window: ids, folders, the list, the status and the
//  miniature, the guard, the connection. The log gets a line for each that
//  failed and one with the count; returns how many failed.
int run_instances_checks(Logger& logger);

//  --installation-test: this process is an installation with a folder of its
//  own; it checks that, reports itself, and answers on its connection. 0: well.
int run_instance_test(QApplication& application);

//  --closing-test-child: a process of that test. It sends a message to a server
//  of the test and ends right away, as an installation does whose program says
//  on Discord that it stopped because its window was closed. With "hang" it
//  does not end by itself, and end_process_after() has to end it. With
//  "hold:<ms>:<ms>" it has the lock of its installation for so long, and is
//  there for so long after that: one that closes (or hangs) during an update.
bool is_closing_test_child(int argc, char* argv[]);
int run_closing_test_child(int argc, char* argv[]);

//  The video preview of the overview as a window; see AIPlaysAll_Setup.h
//  (run_instances_overview): what it needs of the program is made here.
int run_instances_hub(QApplication& application, const QString& test_folder);


}
}
#endif
