/*  AIPlaysAll Setup
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The menus that come after the intro at the first start, and that can be
 *  opened again from the settings: the language, then the console (one of the
 *  consoles that the program supports now), then the question which
 *  microcontroller is used, then the steps of its setup. Only the intro is a
 *  film; these are screens that wait for the user. With a phone as the console
 *  the phone on this computer's USB is the microcontroller: a page with a test
 *  of the connection comes in place of the boards, and the
 *  same last step ("You are done!") follows it. Each console has its own games
 *  (HomeGame::consoles): the page with the games shows those of the console in
 *  use, the phone's Pokémon GO and not the Switch's games.
 *
 *  The intro and the menus are one screen: the film plays on the window of
 *  the setup, its last picture stays and fades into the first menu, and when
 *  the setup is over the screen stays up (the menu fades out, the background
 *  stays) until the main window is there. Nothing opens or closes in between.
 *
 *  Each screen starts with a short animation (the controllers in the
 *  background, the heading, the bar with the choice) and then waits for the
 *  choice, with the mouse or the keyboard:
 *
 *      Tab, Shift+Tab    the buttons
 *      Enter, Space      press the button, open the list, pick the row
 *      Up, Down          the rows of an open list
 *      Esc               close the list
 *      Left, Right       the steps
 *
 *  The look is that of the setup film: black, with the outlines of
 *  controllers, the headings in Newsreader, the rest in Fredoka, the color of
 *  the Joy-Cons. The screen is drawn at 1920 x 1080 and scaled to the window.
 *
 *  The boards and the steps are those of the Pokemon Automation Setup Guide
 *  (https://pokemonautomation.github.io/SetupGuide/index.html). The steps
 *  are given in the program for the Raspberry Pi Pico W and Pico 2 W and for
 *  the ESP32 and ESP32-S3, and the installation can be done from them (see
 *  AIPlaysAll_Firmware.h): the Pico gets its firmware copied once it is in
 *  flash mode, the ESP32 boards are flashed with esptool. The firmware card
 *  shows the version and its download link. "Open the Setup Guide" opens the
 *  guide inside the program, in the same style, and "Watch the video
 *  tutorial" plays a film of the setup of the board (Resources/tutorial-*.mp4,
 *  made by Tools/TutorialFilms.cpp from these same screens).
 *
 *  After the installation ("You are done!") comes a new screen of its own that
 *  asks which game to start, as cartridges with the logo of each game (the
 *  same games as the page with the games has, see AIPlaysAll_Home.h). It is
 *  no part of the installation. It is also shown alone, at each start, when
 *  the setting "Ask which game to start" is on. The one that is picked is
 *  opened in the main window (see take_chosen_game() in
 *  AIPlaysAll_Language.h).
 *
 *  The same screens are also the main window (see AppView below): the games,
 *  then the programs of one game, then the program itself, with the buttons
 *  of the old top bar (settings, Claude, the output log, the button diagram,
 *  about) along the top. The program's own page (its console, Start and Stop,
 *  its options) is still the old Qt widget, held inside the screen under a
 *  header that has the way back and the state. Nothing in it ends the screen:
 *  "Start" opens the program, it does not leave. (This is the first version
 *  of "one interface"; what each button does is listed in ROADMAP.md.)
 *
 *  More than one installation of the program can run (see
 *  AIPlaysAll_Instances.h). Their overview, as miniatures, is one more page of
 *  these screens, in a window of its own (SetupRequest::overview); every other
 *  window has a button that goes back to it (the one in the corner of the
 *  setup's screens, "Installations" along the top of the main window).
 *
 *  The workflow that makes the builds also runs
 *
 *      SerialPrograms --setup-test <folder>
 *      SerialPrograms --tutorial-test
 *
 *  the first goes through all the screens without a person, with the mouse
 *  and the keyboard, and saves a picture of each in the folder; the second
 *  decodes the three tutorial films.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_Setup_H
#define PokemonAutomation_AIPlaysAll_Setup_H

#include <functional>
#include <memory>
#include <vector>
#include <QImage>
#include <QString>
#include <QStringList>
#include "AIPlaysAll_Home.h"
#include "AIPlaysAll_Instances.h"

class QApplication;
class QKeyEvent;
class QWidget;

namespace PokemonAutomation{
namespace AIPlaysAll{


//  Option on the command line.
extern const char* const SETUP_TEST_OPTION;     //  --setup-test <folder>
extern const char* const TUTORIAL_TEST_OPTION;  //  --tutorial-test

//  One line of the output log of the program, for the log panel of the screen
//  with the programs.
struct SetupLogLine{
    //  Counts up from 1; the panel asks for the lines after the last it has.
    quint64 serial = 0;
    //  When it was written (milliseconds since the epoch).
    qint64 msec = 0;
    //  0 information, 1 warning, 2 error.
    int level = 0;
    //  The line without its time.
    QString text;
};

//  The options of one program as the widgets that its own page has, for the
//  panel that slides open next to the list of programs. The options are those
//  of the program, kept where its page keeps them: what is changed here is
//  what the page shows later. The setup deletes it when another program is
//  picked or the screen goes away (its widget goes with it).
class SetupProgramOptions{
public:
    virtual ~SetupProgramOptions() = default;

    //  The widget with the options, a child of the parent that it was made
    //  for. Null: the program has no options. It lives as long as this does.
    virtual QWidget* widget() = 0;

    //  True while something was changed that is not kept yet.
    virtual bool changed() const = 0;

    //  Keeps the options (and only them: not the console that the page of the
    //  program also keeps).
    virtual void save() = 0;

    //  The picture of the game that these options have a button for (a Game
    //  Boy's, in the built-in emulator: ClaudePlays_EasyStart.h), to show in
    //  place of the capture card's: the newest one, null when there is no new
    //  one, as AppActions::program_picture. Empty: no such game is chosen.
    virtual std::function<QImage(double& fps, int width, QSize& full)> game_picture(){
        return nullptr;
    }
};


struct SetupRequest{
    //  Which questions to ask: the language, the board.
    bool ask_language = false;
    bool ask_board = false;

    //  For a test: the page to start on ("net-wiiu": the page of the Wii U's address, a page with fields), instead of the first question.
    QString start_page;

    //  Ask which console is used: a screen of its own between the language
    //  and the board, in the same style, with the consoles that are supported
    //  now. It belongs to the setup, so it goes with ask_board.
    bool ask_console = false;

    //  Ask which capture card shows the console: a screen of its own, with the
    //  picture of each card, after the board (also when the steps of the board
    //  are left out or skipped). Not for a console without a capture card.
    bool ask_card = false;

    //  The console that was chosen before ("switch", "switch2", "mobile", "ps3", "gamecube", ...: CONSOLES in AIPlaysAll_Setup.cpp),
    //  shown as picked; empty: none yet.
    QString console_code;

    //  ---- the consoles over the network (the Wii U, the Vita and the 3DS, see
    //  AIPlaysAll_NetConsoles.h): instead of the board comes a page with the
    //  steps on the console, its address (and the Vita's token) and a test.
    //  What is kept now: the address of each ("wiiu": its Raspberry Pi).
    QString wiiu_host;
    QString vita_host;
    QString n3ds_host;
    //  The Vita's token is in its file already (it is not shown again).
    bool vita_token_kept = false;
    //  A Switch with custom firmware and sys-botbase ("sysbot", on the page of the boards): its "IP:port".
    QString sysbot_host;
    //  A Raspberry Pi as the controller of a Switch ("switchpi", there too): its
    //  address, and whether its token is kept.
    QString switch_pi_host;
    bool switch_pi_token_kept = false;
    //  "Test the connection": the console is asked whether it answers (one
    //  line, then what to try after a line break). On a thread of its own.
    //  Empty: the button is not offered.
    std::function<bool(const QString& console, const QString& host, const QString& token, QString& message)> net_check;
    //  Continue: what was typed is kept at once. Empty: nothing is kept (a test).
    std::function<bool(const QString& console, const QString& host, const QString& token, QString& error)> net_keep;

    //  ---- a board that works already (the first installation only, see
    //  AIPlaysAll_BoardReady.h): when a console with a board is picked (the
    //  Switch, the Switch 2), the board that is plugged in is asked first. Does
    //  it answer and can it be that console's controller, the page says
    //  "Everything is already set up" and the steps of the board are left out.
    //  Otherwise the page of the boards follows, as always. Called on a thread
    //  of its own; it may take some seconds. "port": where it is ("COM4");
    //  "device": what it says it is ("PABotBase2-ESP32-S3 (2026101400)"), or
    //  why not. Empty: no check, the boards come at once (a second
    //  installation sets its board up itself).
    std::function<bool(const QString& console, QString& port, QString& device)> board_ready_check;
    //  How many times a board restarted from too little power (an ESP32's
    //  brownout, AIPlaysAll_Brownout.h). Grew while the board was asked and
    //  nothing works: the page says to use another USB port or cable, with
    //  "Check again", instead of going on to the boards. Empty: not asked.
    std::function<quint64()> board_brownouts;

    //  ---- the phone (the console "mobile", see AIPlaysAll_Mobile.h): instead of
    //  the board comes the page of the phone on this computer's USB (AIPlaysAll_PhoneUsb).
    //  What was kept: a network address of the phone from before 12 Dec 2026 is no longer used.
    QString mobile_host;
    int mobile_port = 8765;
    QString mobile_token;
    //  "Test the connection" was pressed: asks the agent with what was typed,
    //  and says in one line what it found or why not (see check_mobile()). It is
    //  called on a thread of its own and may take a few seconds. True: it works.
    //  Empty: the button is not offered. "found": when nothing answers there, an
    //  address on this network where the agent does answer (the page offers it).
    std::function<bool(const QString& host, int port, const QString& token, QString& message, QString& found)> mobile_check;
    //  The phone on this computer's USB (see AIPlaysAll_PhoneUsb.h), each may be empty:
    //  "prepare": called when its page opens, gets adb ready on a thread of its own, so that the phone asks
    //  to allow USB debugging early; "status": what that is doing now (empty: nothing), asked while the page
    //  is shown; "choose_adb": adb or a zip with it that was picked by hand, false and "error" when it is not.
    std::function<void()> mobile_usb_prepare;
    std::function<QString()> mobile_usb_status;
    std::function<bool(const QString& path, QString& error)> mobile_usb_choose_adb;

    //  The language that is in use now ("en", "nl", ...).
    QString language_code = "en";

    //  The games to choose from, in the order of the program's list of games
    //  (what the page with the games shows too); of these the page shows the
    //  games of the console in use (HomeGame::consoles). Empty: there is no
    //  choice, "Start" just ends the setup.
    std::vector<HomeGame> games;

    //  The programs of those games (HomeProgram::game is the index into
    //  "games"). When the game that was chosen has some, a screen of its own
    //  follows the choice of the game: which program to start. Empty: none.
    std::vector<HomeProgram> programs;

    //  Lists "games" and "programs" later, when they are first needed and,
    //  with the intro, only once its film is over: listing every game takes
    //  a moment, and the film must start at once and play without a jerk.
    //  Empty: "games" and "programs" are there already.
    std::function<void(std::vector<HomeGame>& games, std::vector<HomeProgram>& programs)> list_games;

    //  Fills "out" with the lines of the output log that came after "after"
    //  (oldest first; the first call, with 0, gets what is kept). Empty: the
    //  log panel stays empty.
    std::function<void(quint64 after, std::vector<SetupLogLine>& out)> log_poll;

    //  The options of a program (an index into "games" and the name of the
    //  program in it), made as children of "parent". Null when it cannot be
    //  made. Empty: the panel with the options is not offered.
    std::function<std::unique_ptr<SetupProgramOptions>(QWidget* parent, int game, const QString& program)> make_options;
    //  The same options as text for the report that "Copy for Claude" makes:
    //  the program's id, then one "NAME: value" a line. Empty: not known.
    std::function<QString(int game, const QString& program)> options_text;

    //  Which program this is ("AIPlaysAll 1.2.3, build 76"), for the report
    //  that "Copy for Claude" makes.
    QString build;

    //  Ask which game to start, as a screen of its own: after the questions
    //  that are asked (the language), or alone. (After the installation of
    //  the board the choice always follows when there are games.)
    bool ask_game = false;

    //  Play the intro film first, on this same screen: its last picture goes
    //  over into the first page, so that no window opens or closes in
    //  between. With no question to ask the screen is just the intro.
    bool play_intro = false;

    //  Keep the screen up when the setup is over (the page fades out) until
    //  release_setup_curtain() is called: the main window is made next, and
    //  the desktop must not show in between.
    bool hold_screen = false;

    //  ---- the installations (see AIPlaysAll_Instances.h)

    //  This screen is the overview of the installations, in a window of its own,
    //  instead of the setup. It needs the four functions that follow.
    bool overview = false;
    //  The overview is the main window of the program, with the installations
    //  shown inside it (AIPlaysAll_Host.h): it is a child of that window, and
    //  there is no other window to put away when one is opened.
    bool host = false;
    //  The installations, with what they tell (called about once a second).
    std::function<std::vector<InstanceInfo>()> instance_list;
    //  A miniature was pressed: open that installation (bring its window
    //  forward, or start it).
    std::function<void(const QString& id)> instance_open;
    //  "New installation" was pressed: makes one and starts it; returns its id
    //  (empty: it could not be made).
    std::function<QString()> instance_create;
    //  "Remove" was pressed twice: deletes the installation's folder. False:
    //  it was not deleted.
    std::function<bool(const QString& id)> instance_remove;
    //  "Rename" was pressed and a name typed: gives the installation that name
    //  (empty: takes its name away, it is called "Installation <id>" again).
    std::function<bool(const QString& id, const QString& name)> instance_rename;
    //  "Open at start" / "Don't open at start" was pressed: whether that
    //  installation is opened when the program starts. False: not written.
    std::function<bool(const QString& id, bool at_start)> instance_set_at_start;
    //  "Close" was pressed twice on an installation that runs: closes its
    //  windows, as if its user had (what is open there is saved the way it is
    //  when its window is closed).
    std::function<void(const QString& id)> instance_close;
    //  AIPlaysAll: the overview is under an installation that the main window
    //  shows (it stays visible there, under the installation's window): it is
    //  then drawn once a second, not sixty times (11 December 2026).
    std::function<bool()> overview_covered;

    //  The button in the corner of every other screen that is a window of its
    //  own: it shows the overview (the screen puts its own window away). Empty:
    //  the button is not drawn. (The games and the programs have the top bar
    //  of the main window instead: see SetupResult::open_panel.)
    std::function<void()> show_overview;
};

struct SetupResult{
    //  The language was chosen: its code ("en", "nl", "de", "fr", "es" or
    //  "custom" for Other). Otherwise language_code stays as it was.
    bool language_chosen = false;
    QString language_code = "en";

    //  The console was chosen: its code ("switch", "switch2", "mobile", "ps3", "gamecube", ...: CONSOLES in AIPlaysAll_Setup.cpp).
    bool console_chosen = false;
    QString console_code;

    //  The page of the phone was answered (the console is a phone): its address ("usb") and the token of its agent.
    bool mobile_done = false;
    QString mobile_host;
    int mobile_port = 8765;
    QString mobile_token;
    //  The phone is straight on this computer's USB (the tile "Android phone"): mobile_host is then
    //  "usb" (AIPlaysAll_PhoneUsb). Always so for a phone since 12 Dec 2026.
    bool mobile_usb = false;

    //  The page of a console over the network was answered (the Wii U, the
    //  Vita or the 3DS): the address that was typed there. "net_console": the
    //  console that it was typed for (also when the page was left with Back).
    bool net_done = false;
    QString net_console;
    QString net_host;

    //  The board question was answered or skipped.
    bool board_done = false;
    //  The board that was chosen: "pico", "pico2", "esp32", "esp32s3", or
    //  "other"; what was picked instead of one: "sysbot", "switchpi" or
    //  "virtualpad"; empty when skipped.
    QString board;
    //  The board that was plugged in works already (SetupRequest::board_ready_check):
    //  its steps were left out. "board_port": where it is.
    bool board_ready = false;
    QString board_port;

    //  The game that was chosen at the end, by its name in the list of games
    //  (HomeGame::name). Empty: none was chosen ("Choose later", the setup
    //  was skipped or closed, or there were no games to choose from).
    QString game;
    //  The program that was chosen in that game, by its name (HomeProgram::name).
    //  Empty: none was ("Choose later", or the game has none to choose from).
    QString program;

    //  How the intro ended ("it played to the end", "it was skipped", or what
    //  went wrong); empty when there was no intro.
    QString intro_note;

    //  A button of the top bar of the games or the programs (a window of its
    //  own) that is the main window's was pressed: the setup ends and the main
    //  window opens it. "settings", "claude", "log", "buttons", "consoles" or
    //  "about"; "room <name>": a room of the new look (AIPlaysAll::show_room());
    //  empty: none was. open_settings: it was "settings".
    QString open_panel;
    bool open_settings = false;
};


//  A controller of the program that is open, for the header of its page: which
//  one it is and whether it is connected (see AppView::set_controllers()).
struct AppController{
    enum class Status{
        NONE,           //  no controller is chosen in the program
        CONNECTING,     //  chosen, not ready yet
        READY,          //  connected: the program can press buttons
        FAILED,         //  it could not connect
    };
    //  The console it belongs to: 1 is the first (programs with one console
    //  only have 1).
    int console = 1;
    //  The device, as the program's own list names it ("COM3", a name that
    //  was given to it, or the address of sys-botbase). Empty: none.
    QString device;
    //  How it is connected ("Serial: PABotBase2", "TCP: sys-botbase").
    QString interface_name;
    //  What it pretends to be ("NS1: Wired Pro Controller"). Empty: not known yet.
    QString type;
    Status status = Status::NONE;
    //  Why it could not connect (FAILED), as the program says it, without
    //  the markup. Empty otherwise.
    QString error;
    //  The place the console gives it, as it last said (the player lights):
    //  1 is player 1, 0 is no place (not asked for one, or refused).
    //  Below 0: not known (this controller does not hear it, or not yet).
    int player = -1;

    bool operator==(const AppController& x) const{
        return console == x.console && device == x.device && interface_name == x.interface_name
            && type == x.type && status == x.status && error == x.error && player == x.player;
    }
    bool operator!=(const AppController& x) const{
        return !(*this == x);
    }
};

//  The video of a console of the program that is open: the capture card or
//  camera that is chosen, and whether pictures come in.
struct AppVideo{
    int console = 1;
    //  The source as the program's own list names it. Empty: none chosen.
    QString source;
    //  Pictures come in (at least one a second).
    bool live = false;

    bool operator==(const AppVideo& x) const{
        return console == x.console && source == x.source && live == x.live;
    }
    bool operator!=(const AppVideo& x) const{
        return !(*this == x);
    }
};

//  What the button "Start stream" of the top bar shows.
struct StreamButtonState{
    enum class Look{
        IDLE,       //  not live: a click starts the stream
        BUSY,       //  starting, stopping, connecting again
        LIVE,
        PROBLEM,    //  something went wrong (no picture, an error): a click opens the panel Twitch
    };
    Look look = Look::IDLE;
    QString text;   //  in the language of the program ("Start stream", "Live 1:02:33")
    qint64 live_since = 0;  //  live: since when (ms since 1970), for the other installations
};

//  What the page with the settings says about a newer build (AIPlaysAll_UpdateDialog.h).
struct UpdateLook{
    enum class State{
        NOT_YET,    //  nothing was asked yet
        LOOKING,
        NEWEST,
        NEWER,      //  "build" is out
        OWN_BUILD,  //  a build without a number: nothing to compare
        FAILED,     //  no answer
    };
    State state = State::NOT_YET;
    QString build;          //  "0.3.0.89"
    bool skipped = false;   //  "Skip this build" was chosen for it
};

//  The picture of a console that sends it to this computer itself (a 3DS), for the page
//  of its games: also while no program plays there.
struct ConsolePicture{
    enum class State{
        WITHOUT_ADDRESS, //  it is not known where the console is
        OFF,        //  the person stopped it
        WAITS,      //  it comes by itself once a game is open
        LOOKS,
        NOTHING,    //  no picture came
        COMES,
        PROGRAM,    //  the program that plays takes the picture itself
    };
    //  Called by the page for as long as it is there. "playing": a program is open on it.
    std::function<State(bool playing)> step;
    //  The newest picture, as AppActions::program_picture.
    std::function<QImage(double& fps, int width, QSize& full)> picture;
    //  The button on the page. It is remembered.
    std::function<void(bool on)> show;
};

//  What the main window does for the screens when they are its own screen.
//  Every action may be empty: the button is drawn, and does nothing.
struct AppActions{
    //  Opens a program of a game (an index into SetupRequest::games and the
    //  name of the program in it). The window answers with AppView::host()
    //  before it returns. False: it could not be opened (a program runs).
    std::function<bool(int game, const QString& program)> open_program;

    //  The program that is open is closed (the way back). False: it cannot
    //  be closed now (a program runs).
    std::function<bool()> close_program;

    //  The program that was just opened is started, as with its own Start
    //  button (Start on the page with the programs). Empty: it is only
    //  opened.
    std::function<void()> start_program;
    //  The program that runs is stopped (Stop on the page with the programs).
    std::function<void()> stop_program;
    //  The newest picture of the program that is open (of its first console),
    //  for the page with the programs while it runs there: null when there is
    //  no new one since the last call. "fps": how many pictures come in a
    //  second, -1 while it has no picture of its own yet (the page then shows
    //  none, not the last one of a capture card). "width": as wide as the page draws it (made smaller in one
    //  step, without a copy of the whole frame first); "full": the size of
    //  the frame itself. Empty: the page keeps its own picture.
    std::function<QImage(double& fps, int width, QSize& full)> program_picture;
    //  For the page of a console that has a picture of its own. Empty: there is none.
    std::function<ConsolePicture(const QString& console)> console_picture;
    //  The keyboard of that page plays the console of the program that is open
    //  there (its first console), as the console's own picture does in a panel:
    //  "on" true gives it the keyboard, false takes it back and lets go of
    //  every key. Then each key that is pressed ("press") or let go. Empty:
    //  the keys stay the page's.
    std::function<void(bool on)> program_keyboard;
    std::function<void(QKeyEvent& event, bool press)> program_key;

    //  The buttons along the top.
    std::function<void()> settings;
    std::function<void()> about;
    std::function<void()> output;       //  the output log
    std::function<void()> buttons;      //  the diagram of the buttons
    std::function<void()> consoles;     //  the guide of the consoles (AIPlaysAll_ConsoleGuide.h)
    std::function<void()> runs;         //  the statistics of the runs (AIPlaysAll_RunStats.h), next to Copy for Claude
    std::function<void()> player2;      //  player 2 over the internet (AIPlaysAll_RemotePlay.h), next to Runs
    //  The stream (AIPlaysAll_StreamPanel.h): the panel "Twitch", with its
    //  logo in the top bar, and "Start stream", that shows how the stream
    //  goes (stream_state) and starts or stops it (stream_pressed).
    //  Empty: not drawn.
    std::function<void()> twitch;
    //  Discord (AIPlaysAll_Discord.h): its logo opens its panel.
    std::function<void()> discord;
    //  The switch behind each of the two logos: a click on the logo turns
    //  it on or off, and a dot on the logo says which (green: on, grey: off).
    //  A right click opens the panel. Twitch: the chat that may deviate;
    //  Discord: the status under your name.
    //  "*_on": 1 on, 0 off, -1 it cannot be switched now (a click opens the
    //  panel then). "*_switch": false when it could not be switched: the
    //  panel is opened. Empty: a click opens the panel, and no dot is drawn.
    std::function<int()> twitch_on;
    std::function<bool()> twitch_switch;
    std::function<int()> discord_on;
    std::function<bool()> discord_switch;
    std::function<StreamButtonState()> stream_state;
    //  Co-op (MajorLOL, 15 December 2026): a light for each of players 2, 3
    //  and 4 next to "Start stream": -1 not used, 0 not active yet (orange),
    //  1 active (green: the board answers and the player is there). Drawn only
    //  while one is used; a click opens the panel Co-op (player2).
    std::function<std::vector<int>()> coop_lights;
    std::function<void()> stream_pressed;
    //  A newer build of AIPlaysAll is out (AIPlaysAll_UpdateDialog.h): its
    //  number ("0.3.0.89"), shown as "Update 0.3.0.89" left of the stream;
    //  empty: nothing is drawn. A click offers it (update_pressed).
    std::function<QString()> update_build;
    std::function<void()> update_pressed;
    //  Its tool tip: what is new in it (newer_build_tip()).
    std::function<QString()> update_tip;
    //  Asks for a newer build now, for the page with the settings: when it
    //  opens, or with its button ("pressed"). And what is known about it.
    std::function<void(bool pressed)> look_for_update;
    std::function<UpdateLook()> update_look;
    //  Claude's panel: shown or hidden (the window calls AppView::show_claude()).
    std::function<void(bool show)> claude;
    //  The new look: the same panel, with these words in its field ("Say what
    //  you want", a line that no program fits).
    std::function<void(const QString& words)> ask_assistant;
    //  The new look, link trade: the picture of the second console, as
    //  program_picture gives that of the first.
    std::function<QImage(double& fps, int width, QSize& full)> second_picture;
    //  Its panel was made wider or narrower with the grip at its left edge:
    //  the width in pixels, to keep (AppView::set_claude_width()).
    std::function<void(int width)> claude_width_changed;

    //  Another console was picked on the screen with the consoles.
    std::function<void(const QString& code)> console_chosen;

    //  The phone was picked there, and the page of the phone on USB was
    //  answered: its address ("usb"), port and token.
    std::function<void(const QString& host, int port, const QString& token)> mobile_kept;

    //  "Keep the screen on" was switched.
    std::function<void(bool on)> keep_screen_on;

    //  "Installations": shows the overview of the installations (the window is
    //  put away by the screen). Empty: the button is not drawn.
    std::function<void()> installations;

    //  The tour of the screen at the start (the first time). It is called
    //  "tour_done" when it ends, by its last step or by Skip.
    bool tour = false;
    std::function<void()> tour_done;
    //  Its second part: the page with the programs, the first time a game's
    //  programs are shown and no program runs (the list, the options, the
    //  capture card, the layouts, Start and Copy for Claude). It is called
    //  "program_tour_done" when that part ends. show_tour() brings it back
    //  for the next game that is opened.
    bool program_tour = false;
    std::function<void()> program_tour_done;
    //  What is new on the page with the programs since an update, pointed
    //  at once (TOUR_NEWS_ID: a new id shows the new steps again). Not for
    //  someone whose part of the programs is still due: that part shows
    //  it all. "news_tour_done" when it ends.
    bool news_tour = false;
    std::function<void()> news_tour_done;
};
//  The id of the steps of "news_tour" (Canvas::tour_steps()): change it with
//  the steps, and the window shows them once more.
constexpr const char* TOUR_NEWS_ID = "2026-12-12";

//  What AppView::start_picked() did.
enum class StartPicked{
    NOTHING,    //  no program is picked on the page that is shown
    BUSY,       //  a program runs there, or is just being closed
    REFUSED,    //  it could not be opened
    STARTED,
};

//  The screens as the main window's own screen: a child of "parent", it stays
//  until the window is closed. The window owns it through its parent, as it
//  owns any widget.
class AppView{
public:
    virtual ~AppView() = default;

    virtual QWidget* widget() = 0;

    //  The games, or the programs of one of them (an index into the games).
    virtual void show_games() = 0;
    virtual void show_programs(int game) = 0;
    //  The programs of a game with one of them picked, and that one started
    //  on that page (the choice of the screen at the start).
    virtual void run_program(int game, const QString& program) = 0;
    //  The programs of a game with one of them picked, its options shown, not
    //  started (the program of the last time, at the start).
    virtual void pick_program(int game, const QString& program) = 0;

    //  A program (or the settings: game -1) is open: its widget goes under a
    //  header with the way back. "content" is the window's own widget; it
    //  stays the window's: unhost() gives it back before it is deleted.
    virtual void host(QWidget* content, int game, const QString& game_name, const QString& title) = 0;
    virtual void unhost(QWidget* content) = 0;
    virtual bool hosting() const = 0;

    //  For an AI agent (AIPlaysAll_PaMcpServer.h). The program that Start on
    //  the page with the programs starts, such as "Pokemon FRLG: Auto Story":
    //  it is not open until then. Empty: none, or one runs there.
    virtual QString picked_program() const = 0;
    //  Presses that Start.
    virtual StartPicked start_picked() = 0;

    //  The program of the last time ("Continue with ..." on the games): the
    //  game's name and the program's. Empty: none.
    virtual void set_resume(const QString& game, const QString& program) = 0;

    //  A program runs (or not): the state in the header, and no way back.
    virtual void set_state(bool busy, const QString& text) = 0;
    //  What is said about the computer's sleep, beside its switch.
    virtual void set_sleep_text(const QString& text) = 0;
    //  The switch "Keep the screen on" is shown as set (or not), without the
    //  action: for the state that was kept from the last time.
    virtual void set_keep_on(bool on) = 0;
    //  The controllers of the program that is open, as they are now: a chip in
    //  the header says whether they are connected, the footer says which they
    //  are. Empty: the program has none (the page of the games, the settings,
    //  a program of the phone), and nothing is shown.
    virtual void set_controllers(const std::vector<AppController>& controllers) = 0;
    //  The videos of its consoles, in the footer after the controllers. Empty:
    //  none (as above).
    virtual void set_videos(const std::vector<AppVideo>& videos) = 0;
    //  Why the program stopped the last time it ran, when that was an error
    //  (or why it could not start): while it does not run, the state in the
    //  header says it instead of "Ready". Empty: no error.
    virtual void set_error(const QString& text) = 0;

    //  Claude's panel, at the right of the window when it is shown. The
    //  panel stays the window's.
    virtual void set_claude(QWidget* panel) = 0;
    virtual void show_claude(bool show) = 0;
    //  How wide Claude's panel is, in pixels (it takes that room at the right
    //  of the window; the screen is drawn left of it).
    virtual void set_claude_width(int width) = 0;
    virtual bool claude_shown() const = 0;

    //  The tour of the screen: a few steps that point at the games, the search
    //  and the buttons along the top, each with a sentence. It is shown on the
    //  games (from a program, it waits until the games are back). The page with
    //  the programs has a part of its own (AppActions::program_tour), shown the
    //  next time a game is opened.
    virtual void show_tour() = 0;
    //  The tour is on the screen, and its step ("2/7"; empty: no tour).
    virtual QString tour_state() const = 0;

    //  ---- for the test, which has no event loop of its own: time passes (with
    //  the pictures drawn), a press on a button by its name, what page it is.
    virtual void wait(double seconds) = 0;
    virtual bool click(const QString& id) = 0;
    virtual bool has_button(const QString& id) const = 0;
    virtual bool scroll(const QString& id, int notches) = 0;
    virtual QString page() const = 0;
    virtual QImage picture() = 0;
};

//  The new look: this room of the main window's screen ("stage", "together"),
//  as another window of AIPlaysAll asks for it ("room stage", Main.cpp).
void show_room(const QString& name);
//  Stop, pressed in another window of AIPlaysAll ("stop-program", Main.cpp).
void stop_room_program();

//  Makes the screens as the main window's own screen. Starts on the games.
//  "test": no clock of its own (time only passes in wait()), and nothing
//  opens outside the program.
AppView* make_app_view(QWidget* parent, const SetupRequest& request, AppActions actions, bool test = false);

//  The overview of the installations as a child of "parent" (the main window
//  that shows them, see AIPlaysAll_Host.h); the request needs the functions of
//  the overview. It fills nothing by itself: the window places it.
AppView* make_overview_view(QWidget* parent, const SetupRequest& request);

//  Shows the screens full screen and returns when they are done or skipped.
//  Needs a QApplication. The language is tried on the screens as it is
//  picked (see preview_language()); making it final is left to the caller.
SetupResult run_setup(const SetupRequest& request);

//  The overview of the installations as a window of its own, full screen
//  (SetupRequest::overview): returns when it is closed. With a folder it makes
//  no window on the screen, goes through the overview with the mouse and the
//  keyboard, saves pictures in the folder and returns 0 when all was well.
int run_instances_overview(const SetupRequest& request, const QString& screenshots_folder);
//  The overview comes forward, also when it was minimized.
void bring_overview_forward();

//  Ends the screen that was kept up with SetupRequest::hold_screen: it fades
//  away, over the window that was made in the meantime. Does nothing when no
//  screen is kept; it also goes by itself after a while.
void release_setup_curtain();

//  The test: all the screens, driven with the mouse and the keyboard. The
//  pictures go in the folder (when it is not empty). Returns the program's
//  exit code: 0 when all is well.
int run_setup_test(QApplication& application, const QString& screenshots_folder);

//  The new look: pictures of every room with sample consoles (night, day and
//  Dutch) in this folder. Nothing is opened: no board, no capture card, no
//  phone. Returns the program's exit code: 0 when all is well.
int run_new_design_pictures(QApplication& application, const QString& folder, const SetupRequest& request);

//  The test of the tutorial films: each is decoded without a window, has its
//  picture size, its sound and its length, and plays to the end. What was found
//  is in the report, a line each; the last line says passed or FAILED.
int run_tutorial_test(QApplication& application, QStringList& report);



}
}
#endif
