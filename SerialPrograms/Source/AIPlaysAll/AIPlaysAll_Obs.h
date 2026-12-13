/*  AIPlaysAll OBS: the stream in OBS Studio, from the top bar
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  AIPlaysAll talks to OBS Studio through the WebSocket server that is built
 *  into OBS (version 28 and newer, protocol 5: "obs-websocket"), on this
 *  computer or another one. No plugin, and no Qt module for WebSockets: the
 *  few frames that the protocol needs are written and read here, on a plain
 *  TCP socket of the window's thread.
 *
 *    - Connection: connects, logs in with the password of OBS (kept like the
 *      keys of the panel "Claude": a file of its own, encrypted on Windows),
 *      asks twice a second how the stream goes, and tries again every few
 *      seconds when OBS is closed.
 *    - The button "Start stream" in the top bar starts and stops the stream
 *      of OBS and shows how it goes (live, and for how long).
 *    - "Add the overlay to OBS": a Browser source with the overlay of the
 *      Twitch stream (AIPlaysAll_TwitchOverlay.h) in the scene that is shown.
 *    - "Add the phone to OBS", and Start stream by itself: a Browser source
 *      with the picture of the phone on the Raspberry Pi (AIPlaysAll_PhoneFeed.h)
 *      as big as the scene, under the overlay. Start stream adds it only when
 *      a phone is set up and the scene shows no capture card. Its sound goes
 *      through OBS ("Control audio via OBS"). When its picture is gone while
 *      live, the top bar and the tab Debug say so.
 *    - "Prepare everything": one click makes a scene "AIPlaysAll" with the
 *      picture of the game (the capture card, or the phone), the overlay on
 *      top and, when wanted, the chat of the Twitch channel beside it, each
 *      scaled to the canvas of OBS (scene_layout()), and shows that scene.
 *      Sources of AIPlaysAll that are there already are used again, so a
 *      second click puts everything back in its place; a capture card that
 *      OBS has already (in a scene of the user) is used, not opened twice.
 *    - ObsOption: what the panel "OBS" sets (kept in AIPlaysAll-OBS.json in the
 *      settings folder).
 *    - The OBS logo of the top bar opens OBS (found by find_obs()) and
 *      connects, or closes OBS the way its own close button does. With
 *      "Start OBS in the background" OBS starts in the system tray: no
 *      window, and no preview to draw. "Make OBS lighter" sets what costs
 *      the most (the output size and frame rate, the Browser sources of
 *      AIPlaysAll) and says which encoder OBS uses.
 *    - make_obs_panel(), make_twitch_panel(): the panels behind the buttons
 *      "OBS" and "Twitch" of the top bar.
 *
 *  Experimental: written against the protocol's documentation, not tried
 *  with OBS yet.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_Obs_H
#define PokemonAutomation_AIPlaysAll_Obs_H

#include <stdint.h>
#include <functional>
#include <map>
#include <memory>
#include <QByteArray>
#include <QJsonObject>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QTcpSocket>
#include <QTimer>
#include <QRect>
#include "Common/Cpp/Options/BooleanCheckBoxOption.h"
#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/GroupOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "Common/Cpp/Options/StringOption.h"
#include "AIPlaysAll_CardFeed.h"

class QVBoxLayout;
class QWidget;

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace Obs{


//  The standard port of OBS's WebSocket server.
constexpr uint16_t OBS_PORT_DEFAULT = 4455;


//  The picture of the game in the scene of "Prepare everything".
enum class ScenePicture{
    AUTOMATIC,      //  The capture card when OBS sees one, else the phone when one is set up.
    CAPTURE_CARD,
    PHONE,
    NOTHING,
};

//  Where "Prepare everything" puts each source on a canvas of "width" x
//  "height": the game on the left (all of it without the chat), the chat as
//  a column on the right, the overlay in the top right corner of the game.
struct SceneLayout{
    QRect game;
    QRect chat;         //  Empty without the chat.
    QRect overlay;
};
SceneLayout scene_layout(int width, int height, bool chat);

//  The address of the chat of a Twitch channel for a Browser source (dark).
//  Empty without a channel.
QString chat_url(const QString& channel);


//  What the panel "OBS" sets.
class ObsOption : public GroupOption{
public:
    ObsOption();

    StaticTextOption TEXT;
    BooleanCheckBoxOption CONNECT;
    StringOption HOST;
    SimpleIntegerOption<uint16_t> PORT;
    BooleanCheckBoxOption OPEN_OBS;
    StringOption OBS_PATH;
    BooleanCheckBoxOption IN_BACKGROUND;
    BooleanCheckBoxOption ASK_BEFORE_STOP;
    BooleanCheckBoxOption PHONE_IN_OBS;
    SimpleIntegerOption<uint16_t> PHONE_PORT;
    StringOption SCENE_NAME;
    EnumDropdownOption<ScenePicture> SCENE_PICTURE;
    StringOption CAPTURE_DEVICE;
    BooleanCheckBoxOption GAME_FROM_AIPLAYSALL;
    EnumDropdownOption<CardFeed::Quality> GAME_QUALITY;
    BooleanCheckBoxOption SCENE_CHAT;
};
//  The one of the program, read from its file at the first call.
ObsOption& obs_settings();
//  Writes it to its file.
void save_obs_settings();

//  Where obs64.exe is: the path of the panel when it is there, else the
//  place that the installer of OBS wrote in the registry, Program Files or
//  Steam (that one is then kept in the panel). Empty: OBS is not found.
QString find_obs();
//  OBS runs on this computer (obs64.exe), looked at once a second at most.
//  False on other systems than Windows.
bool obs_running();
//  OBS is on this computer (the panel's "Computer with OBS").
bool obs_is_local();

//  The password of OBS's WebSocket server. Empty: none is saved.
QString obs_password();
//  Saves it (empty: forgets it). False if the file could not be written.
bool set_obs_password(const QString& password, QString& error);

//  The settings of obs-websocket of the OBS on this computer, read from its
//  files, so that the password need not be copied.
struct ObsLocalConfig{
    bool found = false;     //  a settings file was read
    bool enabled = false;   //  "Enable WebSocket server"
    bool auth = true;       //  "Enable Authentication"
    uint16_t port = 0;
    QString password;
    QString file;           //  the file that was read
};
ObsLocalConfig local_obs_config();
//  The tab Settings says OBS is on this computer (127.0.0.1, localhost).
bool obs_is_on_this_computer();
//  The password to log in with: when OBS is on this computer and its own
//  settings have another password than the saved one, that one is saved and
//  used ("taken" true). Otherwise the saved one.
QString password_for_obs(bool& taken);
//  The password as the panel shows it (in "layout"): dots and "Saved" once one
//  is saved, with Change, Test and Forget; Save tests it at once and says
//  whether OBS accepted it. The tab Steps and the tab Settings both use it.
void add_obs_password_box(QWidget* parent, QVBoxLayout* layout);
//  The same for the Twitch token (panel Twitch, tabs Steps and Settings).
void add_twitch_token_box(QWidget* parent, QVBoxLayout* layout);


//  How it goes, for the top bar and the panel.
enum class State{
    OFF,            //  "Connect to OBS" is off
    NO_OBS,         //  OBS does not answer (closed, or its WebSocket server is off)
    CONNECTING,
    OPENING_OBS,    //  OBS was opened by Start stream: it starts once it answers
    NO_PASSWORD,    //  OBS asks for a password, and none is saved
    WRONG_PASSWORD,
    READY,          //  connected, not live
    STARTING,
    LIVE,
    RECONNECTING,   //  live, but OBS lost the connection to the server and tries again
    STOPPING,
};

struct Status{
    State state = State::OFF;
    //  While live: how long, how fast and how much was dropped.
    int64_t live_ms = 0;
    double kbps = 0;
    int64_t skipped_frames = 0;
    int64_t total_frames = 0;
    //  Recording too.
    bool recording = false;
    QString scene;
    QString obs_version;
    //  The last thing that went wrong (a start that OBS refused), in English.
    QString error;
    //  Live, OBS looks at the phone (AIPlaysAll_PhoneFeed), and its picture is
    //  gone: the top bar says so (the page in OBS says it over the picture).
    bool phone_lost = false;
    //  Connecting again on its own, every few seconds, after OBS did not
    //  answer: the top bar keeps saying "Start stream" instead of flipping to
    //  "Connecting to OBS..." and back while OBS is closed.
    bool quiet_retry = false;
    //  The game through AIPlaysAll ("AIPlaysAll game", AIPlaysAll_CardFeed) in
    //  the scene that is shown: 1 shown, 0 hidden, -1 not there (or not
    //  connected). The OBS logo of the top bar switches it (switch_game()).
    int game_shown = -1;
};

//  "Live", "Starting...", for the top bar and the panel (translated).
QString state_text(State state);
//  "1:02:33" or "2:05".
QString duration_text(int64_t ms);


//  What "Prepare everything" has done so far (AIPlaysAll_Obs.cpp).
struct PrepareJob;

//  The connection. One for the program, on the window's thread (obs()).
class Connection : public QObject{
public:
    explicit Connection(QObject* parent);
    ~Connection();

    const Status& status() const{ return m_status; }
    bool connected() const;

    //  Connects again with what the panel set now (or disconnects).
    void reconnect();

    //  Starts or stops the stream of OBS. Start while OBS is closed: OBS is
    //  opened (when the panel allows that), and the stream starts once OBS
    //  answers. False: nothing could be done; status().error says why.
    bool start_stream();
    bool stop_stream();

    //  A Browser source "AIPlaysAll overlay" with "url" in the scene that is
    //  shown (made anew or set to "url"). "done" gets a line for the user
    //  (English), once.
    void add_browser_source(const QString& url, int width, int height, std::function<void(bool ok, const QString& text)> done);

    //  A Browser source "AIPlaysAll phone" with the picture of the phone, as big
    //  as the scene that is shown, under the overlay when the scene has it. A
    //  scene that has it already keeps it where it is with Start stream (its
    //  address is set again); by hand it fills the scene again. A Window
    //  Capture of AIPlaysAll in the scene is hidden. "automatic" (Start stream): nothing is added without a phone,
    //  or to a scene with a capture card. "done" gets a line for the user
    //  (translated), once; "added": the source was made or put in the scene.
    void add_phone_source(bool automatic, std::function<void(bool ok, bool added, const QString& text)> done);
    //  The phone's source in OBS gets the address of phone_url() (after a new
    //  key). Nothing when not connected, or when OBS has no such source.
    void set_phone_address();

    //  "Prepare everything": the scene of the panel's SCENE_NAME with the
    //  game, the overlay and (SCENE_CHAT) the chat, laid out by scene_layout()
    //  on OBS's canvas, then shown (not while live: that is left to the user).
    //  "done" gets the lines of what was done, for the user (translated),
    //  once, also when OBS stops answering.
    void prepare_scene(std::function<void(bool ok, const QStringList& lines)> done);

    //  Opens OBS (find_obs()), in the system tray when the panel says so
    //  and OBS was set up once. False: it is not there.
    bool open_obs();

    //  The OBS logo of the top bar: 1 OBS runs (or is being opened), 0 it
    //  does not, -1 OBS is on another computer (a click opens the panel).
    int logo_state();
    //  The OBS logo, when OBS does not run: opens it and connects once it
    //  answers (the stream is not started). False: OBS is not found, or is
    //  on another computer; status().error says why.
    bool open_from_logo();
    //  The OBS logo, when OBS runs: asks OBS to close, as its own close
    //  button does (OBS saves its settings and stops what it does). False:
    //  no window of OBS was found.
    bool close_obs();

    //  "Make OBS lighter": the output of OBS at most 720p and 30 fps (not
    //  while live or recording), the Browser sources of AIPlaysAll at 15 fps
    //  and closed while hidden, and which encoder OBS uses (the processor or
    //  the graphics chip). "done" gets the lines for the user (translated).
    void make_lighter(std::function<void(bool ok, const QStringList& lines)> done);

    //  Shows or hides the game through AIPlaysAll (the OBS logo did this
    //  before it opened and closed OBS; not used now)
    //  in the scene that is shown (status().game_shown), and has OBS load its
    //  page again when it is shown. False: not connected, or the scene has no
    //  "AIPlaysAll game" (Prepare everything puts it there): the panel opens.
    bool switch_game();

private:
    //  The scene item "id" of "scene" as big as the canvas, in the middle.
    void fit_to_canvas(const QString& scene, int id, const QSize& canvas);
    //  Hides the Window and Game Captures of AIPlaysAll's own window in
    //  "scene" (the phone and the capture card come straight from AIPlaysAll).
    void hide_own_window_captures(const QString& scene, std::function<void(const QStringList& hidden)> done);

    void connect_now();
    void on_connected();
    void on_ready_read();
    void on_disconnected();
    void on_frame(int opcode, const QByteArray& payload);
    void on_message(const QJsonObject& message);
    void on_response(const QString& type, const QString& id, bool ok, const QString& comment, const QJsonObject& data);
    void send_frame(int opcode, const QByteArray& payload);
    void send_json(int op, const QJsonObject& data);
    QString request(const QString& type, const QJsonObject& data = QJsonObject());
    //  A request and what to do with its answer.
    void ask(const QString& type, const QJsonObject& data, std::function<void(bool ok, const QString& comment, const QJsonObject& data)> then);
    void poll();
    //  Whether the scene that is shown has the game, and whether it is shown.
    void poll_game();
    //  Whether the page of the card answers (in this process or another
    //  installation): OBS loads it again when it comes, since a Browser source
    //  that found nobody stays black.
    void probe_card_feed();
    void refresh_game();
    void set_state(State state);
    void drop(State state);
    //  OBS took too long at a step of the login: says which, and drops.
    void on_stuck();
    //  A line for the tab Debug.
    void note(const QString& text, bool problem = false);

    //  The steps of prepare_scene(), in this order.
    bool prepare_alive(const std::shared_ptr<PrepareJob>& job);
    void prepare_end(const std::shared_ptr<PrepareJob>& job);
    void prepare_game(const std::shared_ptr<PrepareJob>& job);
    void prepare_capture_look(const std::shared_ptr<PrepareJob>& job, std::shared_ptr<QStringList> inputs, int index);
    void prepare_capture_create(const std::shared_ptr<PrepareJob>& job);
    void prepare_capture_device(const std::shared_ptr<PrepareJob>& job, bool created);
    void prepare_capture_use(const std::shared_ptr<PrepareJob>& job, const QString& input, const QString& device);
    void prepare_phone(const std::shared_ptr<PrepareJob>& job);
    //  The capture card through AIPlaysAll (AIPlaysAll_CardFeed): OBS's own
    //  sources of that card let it go, the page of AIPlaysAll shows it.
    void prepare_card_feed(const std::shared_ptr<PrepareJob>& job);
    void prepare_card_feed_release(const std::shared_ptr<PrepareJob>& job, std::shared_ptr<QStringList> inputs, int index);
    void prepare_card_feed_source(const std::shared_ptr<PrepareJob>& job);
    void prepare_overlay(const std::shared_ptr<PrepareJob>& job);
    void prepare_chat(const std::shared_ptr<PrepareJob>& job);
    void prepare_finish(const std::shared_ptr<PrepareJob>& job);
    void prepare_show(const std::shared_ptr<PrepareJob>& job);
    //  Puts the source "name" in the scene of the job (when it is not there),
    //  shown, scaled into "rect".
    void place_source(const std::shared_ptr<PrepareJob>& job, const QString& name, const QRect& rect, std::function<void(bool ok, const QString& why)> then);
    //  A Browser source "name" with "settings" (made, or set again), placed.
    void browser_source(const std::shared_ptr<PrepareJob>& job, const QString& name, const QJsonObject& settings, const QRect& rect, std::function<void(bool ok, const QString& why)> then);

private:
    QTcpSocket m_socket;
    QTimer m_retry;
    QTimer m_poll;
    //  A login that does not end in time is a failure too (no endless
    //  "Connecting...").
    QTimer m_stuck;
    bool m_hello = false;
    QByteArray m_key;
    QByteArray m_buffer;
    QByteArray m_fragments;
    int m_fragment_opcode = 0;
    bool m_upgraded = false;
    bool m_identified = false;
    //  The close code of OBS (4009: the password is wrong).
    int m_close_code = 0;
    uint64_t m_next_id = 1;
    Status m_status;
    //  Start once OBS answers (after open_obs()), until then (ms since epoch).
    int64_t m_start_when_ready_until = 0;
    //  Opened by Start stream (it starts once OBS answers), or by the logo
    //  (only connected).
    bool m_start_after_open = false;
    //  For kbps.
    int64_t m_last_bytes = -1;
    int64_t m_last_bytes_ms = 0;
    //  The scene and the item of "AIPlaysAll game" there (game_shown).
    QString m_game_scene;
    int m_game_item = -1;
    bool m_game_asked = false;
    //  When the logo switched it last (ms since epoch).
    int64_t m_game_switched_ms = 0;
    //  The page of the card: -1 not known yet, 0 nobody answers, 1 it answers.
    QTcpSocket m_probe;
    int m_feed_up = -1;
    int64_t m_probe_ms = 0;
    //  What waits for an answer, by its id.
    std::map<QString, std::function<void(bool ok, const QString& comment, const QJsonObject& data)>> m_waiting;
};

//  The program's connection (made at the first call, on the window's thread).
Connection& obs();

//  Serves the picture of the phone (PhoneFeed::server()) as the panel OBS
//  says: for this computer, or for the home network when OBS is on another
//  one. False: it cannot, and "error" says why (English).
bool ensure_phone_feed(QString& error);
//  The address of the picture of the phone for OBS. Empty: none can be given.
QString phone_url();


//  The panels behind the buttons "OBS" and "Twitch" of the top bar. The
//  panel deletes them when it is put away; their settings are written then.
//  Each has two tabs: "Settings", and "Debug" (what went wrong with the
//  connection, Twitch::obs_debug() and Twitch::twitch_debug(), and a button
//  that tests the connection step by step and says what to do about it).
//  A third tab, "Steps", comes first: what to do once to connect, step by
//  step, with whether each step is done (AIPlaysAll_StreamSteps.cpp). The panel
//  opens on it until all its steps are done, then on "Settings".
QWidget* make_obs_panel(QWidget* parent);
QWidget* make_twitch_panel(QWidget* parent);

//  The tabs of a panel, for the buttons of the tab Steps.
enum class PanelTab{ STEPS = 0, SETTINGS = 1, DEBUG = 2 };
//  The tab Steps (AIPlaysAll_StreamSteps.cpp). "show_tab" goes to another tab.
QWidget* make_obs_steps(QWidget* parent, std::function<void(PanelTab)> show_tab);
QWidget* make_twitch_steps(QWidget* parent, std::function<void(PanelTab)> show_tab);
//  All the steps that are not optional are done.
bool obs_steps_done();
bool twitch_steps_done();

//  The chat between runs: while the stream is live and no program reads the
//  chat, !help is still answered (BetweenRunsChat in the .cpp). Once, in
//  the main window; nothing in an installation inside it.
void start_between_runs_chat(QObject* parent);

//  The tests of the tab Debug (their steps go to its list). "done" gets
//  whether it passed, also when the panel was put away by then.
void run_obs_test(std::function<void(bool ok)> done);
void run_twitch_test(std::function<void(bool ok)> done);
//  The last test since the program started: -1 none, 0 failed, 1 passed.
int last_obs_test();
int last_twitch_test();
//  What the last test of OBS saw: the service OBS streams to ("Twitch"), or
//  "custom" for a server of its own. Empty: not seen yet.
QString last_obs_service();


//  What a failure means and what to do about it, for the status, the tab
//  Debug and its test (translated).
//  A close code of OBS's WebSocket server (4009: the password is wrong).
QString explain_close_code(int code);
//  A QAbstractSocket::SocketError when connecting to "host":"port".
QString explain_socket_error(int error, const QString& host, uint16_t port, const QString& error_string);


//  The WebSocket bits, for the test (--setup-test does not reach OBS).
QByteArray websocket_accept(const QByteArray& key);
QString obs_authentication(const QString& password, const QString& salt, const QString& challenge);
//  A frame as a client sends it (masked with "mask").
QByteArray client_frame(int opcode, const QByteArray& payload, const QByteArray& mask);
//  Reads one frame from the front of "buffer": false when it is not whole
//  yet. "used" is how many bytes it took.
bool read_frame(const QByteArray& buffer, bool& fin, int& opcode, QByteArray& payload, int& used);
//  0: all is well; otherwise how many checks failed (written to "log").
int run_obs_self_check(QString& log);


}
}
}
#endif
