/*  AIPlaysAll Mobile (an Android phone, through the agent of AIPlaysAll_PhoneUsb)
 *
 *  Part of AIPlaysAll (AIPlaysAll before), which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  For a Nintendo Switch the picture comes from a capture card and the buttons go
 *  through a board. For a phone the agent is both: it has the phone on a USB
 *  cable (adb) and gives a picture of the screen and takes taps, swipes and keys.
 *  Since 12 December 2026 that agent is AIPlaysAll itself, with the phone on this
 *  computer's USB (AIPlaysAll_PhoneUsb, the address "usb"); Mobile/agent
 *  (aiplaysall_agent.py) is the same protocol in Python, for the program's own
 *  test. This is the other side: what a program of AIPlaysAll calls to see and
 *  to press.
 *
 *  The calls wait for the answer (a program runs on a thread of its own) and say
 *  what went wrong in plain words. The protocol is in Mobile/agent/README.md.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_Mobile_H
#define PokemonAutomation_AIPlaysAll_Mobile_H

#include <atomic>
#include <condition_variable>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <utility>
#include <vector>
#include <QImage>
#include <QJsonObject>
#include <QString>
#include <QStringList>
#include "AIPlaysAll_PoolThread.h"

class QApplication;

namespace PokemonAutomation{
namespace AIPlaysAll{


class PhoneFrame;               //  AIPlaysAll_PhoneH264.h


extern const char* const MOBILE_TEST_OPTION;    //  --mobile-test <folder of the agent>

//  The phone, as the agent says it.
struct MobileInfo{
    QString model;
    QString android;
    int width = 0;
    int height = 0;
    QString version;            //  of the agent ("0.1.0" did not say what it can do)
    QStringList features;       //  what it can do beyond 0.1.0: "tap_kind", "app", "touch", "app_list", "heat", "power", "display"
    QString video_source;       //  where its live picture comes from now: "scrcpy" or "screenrecord" (empty: an agent before 0.5.3)
};

//  What an agent said the last time any part of the program asked it
//  (MobileAgent::info()), for the debug report ("Copy for Claude"): the phone,
//  the agent's version and the source of the live picture, without fishing
//  them out of the log. False: no agent answered since the start.
struct MobileSeen{
    MobileInfo info;
    QString where;              //  "aiplaysall.local:8765"
    qint64 msec = 0;            //  when (ms since the epoch)
};
bool last_mobile_info(MobileSeen& seen);

//  What the agent keeps for the change of the display (/v1/display?only=files): the record of what was changed (its text; nothing when there is none),
//  whether the two switch files exist, and where the three files are.
struct MobileDisplayFiles{
    std::optional<QString> record;
    bool allow = false;         //  ~/gamebot_allow_unsupported: play on a screen of any shape
    bool no_adapt = false;      //  ~/gamebot_no_display_change: never change the display size
    QString record_path;
    QString allow_path;
    QString no_adapt_path;
};

//  How the start of the Pokémon GO app is going (the command that starts it does not come back while the game starts).
struct MobileLaunch{
    bool running = true;        //  the command has not ended
    int code = 0;               //  its return code when it has
    QString error;              //  what it wrote as an error
};

//  One swipe: from (x1, y1) to (x2, y2) in "ms" milliseconds.
struct MobileStroke{
    int x1 = 0;
    int y1 = 0;
    int x2 = 0;
    int y2 = 0;
    int ms = 300;
};

//  One touch event of /v1/touch (agent 0.2.2): "DOWN", "MOVE" or "UP" at a place of the real screen.
struct MobileTouch{
    QString action;
    int x = 0;
    int y = 0;
};

//  What a program of the game Pokémon GO asks the bot to do (the switches of gamebot.py, ported to C++).
struct MobileBotStart{
    //  Switches of the bot by name ("spin", "catch", ...), as gamebot.py named them.
    std::vector<std::pair<QString, bool>> options;
    QString throw_target;       //  "realistic", "nice", "great", "excellent" or "off"; empty: as it is
    QString daily_time;         //  HH:MM; empty: as it is
    int daily_max_min = 0;      //  minutes; 0: as it is
    bool daily_now = false;     //  the daily run begins at once
    bool battle_app_given = false;  //  false: the app stays as it is
    QString battle_app;         //  the package; empty is the Play Store one ("com.nianticlabs.pokemongo")
    QString battle_league;      //  empty: as it is
    int battle_count = 0;       //  battles per run (1 to 50); 0: as it is
};

//  Does the phone still answer? A MobileAgent that has one (watch()) writes down how each of its requests went, and its copies do
//  too. A cable that is out, a phone that is off and an adb that hangs all look the same here: no request comes through.
class MobileContact{
public:
    //  A request that asks the phone itself came through (now: seconds of a clock that only goes up).
    void answered(double now);
    //  A request did not come through, and why. A failure long after the one before it (nothing was asked in between) starts anew.
    void failed(double now, const QString& why);

    //  What was before does not count any more.
    void start_anew();

    //  For how many seconds, up to the last request, none came through; nothing when the last one did.
    std::optional<double> gone_for() const;
    //  Why the last request did not come through.
    QString why() const;

    //  The phone is there and took a touch, or its Android refused it (phone_refuses_touches()).
    void touched();
    void refused(const QString& why);
    //  How many touches in a row were refused, and what was said of the last one.
    int refusals() const;
    QString refused_why() const;

private:
    mutable std::mutex m_lock;
    std::optional<double> m_since;
    double m_last = 0;
    QString m_why;
    int m_refusals = 0;
    QString m_refused_why;
};

class MobileAgent{
public:
    //  "host" and "port" of the agent ("usb": the one of this computer), and its token.
    MobileAgent(const QString& host, int port, const QString& token, int timeout_msec = 15000);

    //  From now on every request (also those of a copy made after this) is written down in `contact`.
    void watch(const std::shared_ptr<MobileContact>& contact){ m_contact = contact; }

    //  Is the agent there (no token needed)?
    bool ping(QString* error = nullptr) const;
    bool info(MobileInfo& result, QString* error = nullptr) const;
    //  The screen of the phone.
    bool screen(QImage& picture, QString* error = nullptr) const;
    //  The temperature (/v1/heat, the feature "heat" of agent 0.2.4): °C of the phone's battery; nothing when the agent could not
    //  read it.  False (and `error`) when the agent could not be asked at all.
    bool heat(std::optional<double>& phone, QString* error = nullptr) const;
    //  The power of the phone (/v1/power, the feature "power" of agent 0.2.5): is the screen on (`dumpsys power`), and does the phone show its lock screen
    //  (`dumpsys window`)?  False (and `error`) when the agent or the phone does not answer: that is neither a yes nor a no.
    bool power_awake(bool& awake, QString* error = nullptr) const;
    bool power_locked(bool& locked, QString* error = nullptr) const;
    //  What is in front on the phone (/v1/power?only=front, from `dumpsys window`): the windows that have the focus and the apps, one of each per display.
    bool power_front(QStringList& focus, QStringList& app, QString* error = nullptr) const;
    //  Take the swipe lock screen away (/v1/unlock: `wm dismiss-keyguard`; a PIN or a pattern stays).
    bool unlock(QString* error = nullptr) const;
    //  The display of the phone (/v1/display, the feature "display" of agent 0.2.6): what `wm size` says (the physical size and the override), and the
    //  files that go with a change of the display.  False (and `error`) when the agent or the phone does not answer.
    bool display_wm(QString& text, QString* error = nullptr) const;
    bool display_files(MobileDisplayFiles& files, QString* error = nullptr) const;
    //  Write down what is going to be changed (the record: "set" the size, "time", the "model" and "was" the size before), then set the size
    //  ("WxH": the agent only does that when the record names it, and not while the switch file exists), put it back (`wm size reset`) and forget the record.
    bool display_record(const QJsonObject& record, QString* error = nullptr) const;
    bool display_size(const QString& size, QString* error = nullptr) const;
    bool display_reset(QString* error = nullptr) const;
    bool display_forget(QString* error = nullptr) const;

    //  A press of "ms" milliseconds (a very short tap is missed by games made with Unity).
    bool tap(int x, int y, int ms = 120, QString* error = nullptr) const;
    //  A touch of another kind: "press" (as tap()), "tap" (a plain tap, finger down and up at once: some screens of a game
    //  take this and not a press) or "motion" (finger down, "ms", finger up as separate touch events, Android 11 and newer).
    bool touch(const QString& kind, int x, int y, int ms = 120, QString* error = nullptr) const;
    bool swipe(int x1, int y1, int x2, int y2, int ms = 300, QString* error = nullptr) const;
    //  Several swipes one after the other, in one command to the phone.
    bool swipes(const std::vector<MobileStroke>& strokes, QString* error = nullptr) const;
    //  A key by its name ("BACK", "HOME", "APP_SWITCH", "POWER", "ENTER", ...).
    bool key(const QString& name, QString* error = nullptr) const;
    //  A key by its Android number (123 = MOVE_END, 67 = DEL, ...), for the keys the agent has no name for.
    bool keycode(int code, QString* error = nullptr) const;
    bool text(const QString& typed, QString* error = nullptr) const;
    bool wake(QString* error = nullptr) const;
    //  The version and the features of the agent (GET /v1/ping): no token and no phone needed,
    //  so it also answers while the phone is away.
    bool ping_version(QString& version, QStringList& features, QString* error = nullptr) const;
    //  Touch events one after another in one command (/v1/touch, the feature "touch"); `out` is what the phone wrote (an Android that does
    //  not know these events says so there).
    bool touch(const std::vector<MobileTouch>& events, QString& out, QString* error = nullptr) const;

    //  A Pokémon GO app ("package", for instance com.nianticlabs.pokemongo; /v1/app): close it, start it (the call does not wait for the
    //  game to be up), ask how that start is going, and let go of the start command that still runs.
    bool app_stop(const QString& package, QString* error = nullptr) const;
    bool app_start(const QString& package, QString* error = nullptr) const;
    bool app_state(const QString& package, MobileLaunch& launch, QString* error = nullptr) const;
    bool app_end(const QString& package, QString* error = nullptr) const;
    //  The Pokémon GO apps that are installed (/v1/app "list", the feature "app_list" of agent 0.2.3), the Play Store one first.
    bool app_list(QStringList& packages, QString* error = nullptr) const;
    //  Every installed app that these calls take (/v1/app "games", the feature "app_games"): Pokémon GO and the other games that have
    //  programs of their own.
    bool app_games(QStringList& packages, QString* error = nullptr) const;

private:
    struct Reply{
        int status = 0;
        QByteArray body;
    };
    bool app(const char* action, const QString& package, Reply& reply, QString* error) const;
    bool app_packages(const char* action, QStringList& packages, QString* error) const;
    bool request(const char* method, const QString& path, const QByteArray& body, Reply& reply, QString* error) const;
    bool ask(const char* method, const QString& path, const QByteArray& body, Reply& reply, QString& error) const;
    bool post(const QString& path, const QByteArray& body, QString* error) const;

    QString m_host;
    int m_port;
    QString m_token;
    int m_timeout;
    std::shared_ptr<MobileContact> m_contact;
};

//  The live picture of the phone, in place of one screenshot at a time (a
//  screenshot takes one to three seconds; this is about ten pictures a second).
//  A thread of its own holds one connection to the agent (/v1/video), keeps the
//  newest picture and connects again when the stream drops. The agent has one
//  pipeline for all who look; a screen that does not change gives the last
//  picture again about once a second.
//
//  "h264" (the phone's agent 0.6.0 and newer, experimental): the picture comes
//  as H.264 (/v1/video.h264) and is unpacked here (AIPlaysAll_PhoneH264), up to
//  30 pictures a second and without the JPEG step in the agent. All the
//  MobileVideos of one agent share one such connection. "fps" is then not
//  asked: the phone sends a picture whenever its screen changes (and about ten
//  a second when it stands still). An agent without it, or a program without
//  FFmpeg, gives the JPEG pictures as before.
class MobileVideo{
public:
    //  "fps" and "width" are asked of the agent when it starts the pipeline: a
    //  pipeline that is running already keeps the ones it started with.
    //  "pictures" false: only the JPEG is kept (latest_jpeg()), the pictures are
    //  not unpacked; latest() and wait_newer() then give none. For passing the
    //  JPEG on (the phone in OBS): unpacking each one took the processor for nothing.
    MobileVideo(
        const QString& host, int port, const QString& token, int fps = 10, int width = 540, bool pictures = true,
        bool h264 = false
    );
    ~MobileVideo();
    MobileVideo(const MobileVideo&) = delete;
    MobileVideo& operator=(const MobileVideo&) = delete;

    void start();
    //  Ends the thread (it does not take longer than a second).
    void stop();

    //  The newest picture; "serial" counts up with each one that came (0 before the
    //  first). False: none yet.  "when": the moment it came in, in seconds of the steady clock
    //  (std::chrono::steady_clock since its epoch). The pixels of an H.264 picture are made
    //  here, the first time it is asked for: who only wants to know whether there is a
    //  newer one asks newest().
    bool latest(QImage& picture, quint64* serial = nullptr, double* when = nullptr) const;
    //  The serial of the newest picture (0: none yet) and when it came in, without the picture.
    quint64 newest(double* when = nullptr) const;
    //  Waits up to "msec" milliseconds for a picture newer than "after". False: none came.
    bool wait_newer(QImage& picture, quint64 after, int msec, quint64* serial = nullptr, double* when = nullptr) const;
    //  The same for who only wants to know that one came: its picture is not made.
    bool wait_newer(quint64 after, int msec, quint64* serial = nullptr, double* when = nullptr) const;
    //  The newest picture as the agent sent it (JPEG bytes), for passing it on
    //  without making it again. False: none yet.
    bool latest_jpeg(QByteArray& jpeg, quint64* serial = nullptr) const;
    //  What went wrong the last time, in plain words; empty when the stream is fine.
    QString error() const;
    //  Where the pictures come from now: "H.264" or "JPEG" (empty before the first).
    QString source() const;
    //  The H.264 connection is open and gave its first picture. The phone sends
    //  one whenever its screen changes: no newer picture is a screen that stands
    //  still, and latest() is what it shows. False for JPEG (the agent sends one
    //  every second, also of a still screen) and while there is no connection.
    bool follows_screen() const;
    //  latest() is what the phone shows now: as above, or it came in the last
    //  "msec" milliseconds.
    bool live(int msec = 2000) const;

private:
    friend struct MobileH264Shared;
    void run();
    //  One connection, until it ends; the reason it ended.
    QString read_stream();
    //  The pictures from the H.264 connection that all MobileVideos of the agent
    //  share, until stop(): true. False when there is none ("why").
    bool run_h264(QString& why);
    //  A picture of that connection.
    void h264_picture(const std::shared_ptr<const PhoneFrame>& picture, double when);
    void h264_error(const QString& error);
    //  The newest picture, for latest() and wait_newer(). Lets "lock" go while its pixels are made.
    bool take_picture(std::unique_lock<std::mutex>& lock, QImage& picture) const;

    QString m_host;
    int m_port;
    QString m_token;
    int m_fps;
    int m_width;
    bool m_pictures;
    bool m_h264;
    QString m_source;
    bool m_h264_off = false;        //  the shared H.264 connection cannot be (m_h264_why): JPEG
    QString m_h264_why;

    mutable std::mutex m_lock;
    mutable std::condition_variable m_changed;
    std::shared_ptr<const PhoneFrame> m_frame;      //  the newest picture of the H.264 video, else null:
    QImage m_picture;                               //  the newest JPEG, unpacked
    QByteArray m_jpeg;
    quint64 m_serial = 0;
    double m_time = 0;
    bool m_follows = false;         //  see follows_screen()
    QString m_error;
    std::atomic<bool> m_stop{false};
    PoolThread m_thread;
};

//  The sound of the phone (/v1/audio of agent 0.4.0 and newer, from scrcpy's
//  server, Android 11+): raw PCM, 16-bit little-endian, 48000 Hz, two
//  channels. A thread of its own holds the connection, keeps the last second
//  and connects again when it drops (after a few seconds: an agent without
//  sound is not asked again and again). The agent has one listener at a time.
class MobileAudio{
public:
    static constexpr int SAMPLE_RATE = 48000;
    static constexpr int CHANNELS = 2;
    static constexpr int BYTES_PER_FRAME = 4;

    MobileAudio(const QString& host, int port, const QString& token);
    ~MobileAudio();
    MobileAudio(const MobileAudio&) = delete;
    MobileAudio& operator=(const MobileAudio&) = delete;

    //  AIPlaysAll: one listener per agent in this program. The phone for OBS,
    //  the own stream and the setup/programs page share it: the agent of a
    //  phone on USB starts scrcpy's server for each listener, and Android
    //  gives the sound of the phone to one of them. It comes started; it stops
    //  when the last holder lets go.
    static std::shared_ptr<MobileAudio> shared(const QString& host, int port, const QString& token);

    void start();
    //  Ends the thread (it does not take longer than a second).
    void stop();

    //  How many bytes of sound came in all.
    quint64 total() const;
    //  The sound that came after "position" (a count of bytes, as total());
    //  "position" becomes the end of it. A position that is older than what is
    //  kept goes to the last tenth of a second. Whole frames only.
    QByteArray read_after(quint64& position) const;
    //  What went wrong the last time, in plain words; empty when the sound is fine.
    QString error() const;

private:
    void run();
    QString read_stream();
    void add(const QByteArray& data);

    QString m_host;
    int m_port;
    QString m_token;

    mutable std::mutex m_lock;
    QByteArray m_kept;
    quint64 m_total = 0;
    QString m_error;
    std::atomic<bool> m_stop{false};
    PoolThread m_thread;
};

//  The token of the agent, kept apart from the settings, like the keys of the
//  assistant (encrypted for the Windows account, never in the settings file or
//  the log). The address and the port are in the settings (MOBILE_HOST and
//  MOBILE_PORT of GlobalSettings).
QString mobile_token();

//  "0.2.4" before "0.2.6" (a missing part counts as 0).
bool older_agent(const QString& version, const QString& than);
//  False if it could not be saved ("error" says why); it is then kept until
//  the program closes. An empty token forgets it.
bool set_mobile_token(const QString& token, QString& error);

//  "Test the connection" of the setup: asks the agent, in a few seconds at
//  most, and says in one line what it found ("Connected to Pixel 8, Android
//  14, 1080 x 2400.") or why not, in plain words. True when it works. Does
//  not touch the phone.
//  What to do about an error of the agent or the connection, in plain words, one step a line (empty: nothing to say).
//  "plugged_in": the phone is on this computer, also when adb does not see it (phone_plugged_in()).
QString mobile_advice(const QString& error, bool plugged_in = false);
//  Is this the error of a phone that is there, but whose Android takes no touches from a computer?
bool phone_refuses_touches(const QString& error);
//  What went wrong, in one line of plain words, without adb's own talk.
QString mobile_problem(const QString& error, bool plugged_in = false);
//  A program cannot start because the phone does not let this computer in (yet), which only a person can change, on the
//  phone: what to tell them, not an error (MajorLOL, 31 December 2026: after a restart of the computer the phone waited for
//  their permission, and the page showed adb's own words and a test log). Empty: "error" is another one.
//  It ends with what to do: phone_permission_advice().
QString phone_permission_text(const QString& error, bool plugged_in);
QString phone_permission_advice();
//  Is this what phone_permission_text() gave (also on one line)?
bool phone_waits_for_person(const QString& text);
//  The phone is always the one on this computer's USB: "host" and "port" are not used, "found" is not filled in.
bool check_mobile(const QString& host, int port, const QString& token, QString& message, QString* found = nullptr);

//  The models of the Pokémon GO bot that AIPlaysAll runs (PokemonGo/models).
//  The files of those models.
const QStringList& mobile_model_files();

//  Where the models are on GitHub: the release "go-models-1" of AIPlaysAll's repository, made once
//  by the workflow aiplaysall-go-models.yml (RegiBot's networks converted to ONNX and checked against the originals).
extern const char* const MOBILE_MODELS_RELEASE;
//  The models downloaded from that release (or from "release", the answer of GitHub's API for a release: the test gives
//  its own) into "folder" when it does not have them all.  Each file is checked against the SHA-256 that GitHub gives
//  for the asset, and written beside it first, so a file cut short or changed is never taken for a model.  True when
//  the folder has them all afterwards; "message" says what was done or why not, in one line.  "stop" as above.
bool download_mobile_models(
    const QString& folder, QString& message, const std::function<bool()>& stop = {}, const QString& release = {}
);


//  The test of the build: starts the agent of Mobile/agent with a phone that is
//  not there (fake_adb.py) and goes through the whole protocol with the code above.
int run_mobile_test(QApplication& application, const QString& agent_folder);


}
}
#endif
