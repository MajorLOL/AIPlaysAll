/*  AIPlaysAll Mobile (an Android phone, through a Raspberry Pi)
 *
 *  Part of AIPlaysAll (AIPlaysAll before), which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  For a Nintendo Switch the picture comes from a capture card and the buttons go
 *  through a board. For a phone the Raspberry Pi is both: it has the phone on its
 *  USB cable and runs the small agent of Mobile/agent (aiplaysall_agent.py), that
 *  gives a picture of the screen and takes taps, swipes and keys. This is the
 *  other side: what a program of AIPlaysAll calls to see and to press.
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
#include <thread>
#include <utility>
#include <vector>
#include <QImage>
#include <QJsonObject>
#include <QString>
#include <QStringList>

class QApplication;

namespace PokemonAutomation{
namespace AIPlaysAll{


extern const char* const MOBILE_TEST_OPTION;    //  --mobile-test <folder of the agent>

//  The phone, as the agent says it.
struct MobileInfo{
    QString model;
    QString android;
    int width = 0;
    int height = 0;
    QString version;            //  of the agent ("0.1.0" did not say what it can do)
    QStringList features;       //  what it can do beyond 0.1.0: "tap_kind", "app", "bot_file", "touch", "app_list", "heat", "power", "display"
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
//  whether the two switch files exist on the Pi, and where the three files are.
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

//  The Pokémon GO bot that runs on the Raspberry Pi (Mobile/gamebot.py, started
//  and stopped by the agent: /v1/bot).
//  One part of the bot that runs on its own (its "test": a GO Battle League set, the
//  scan of the Pokémon, one throw, ...), as the bot's chapters.py names them.
struct MobileBotChapter{
    QString key;
    QString group;
    QString title;
    QString start;              //  the screen the game has to be on
    QString what;
};
//  The test that runs, or the one that ran last.
struct MobileBotTest{
    QString key;                //  empty: none yet since the agent started
    QString title;
    bool running = false;
    bool finished = false;      //  it ended, and "ok" and "result" say how
    bool ok = false;
    QString result;
    int seconds = 0;
};
struct MobileBotState{
    bool installed = false;
    bool running = false;
    QStringList log;            //  the end of its log, the oldest line first
    QString battle_app;         //  GO Battle League: the app ("" is the Play Store one), the league, battles per run
    QString battle_league;
    int battle_count = 0;
    int battles_won = 0;        //  of today
    int battles_lost = 0;
    MobileBotTest test;
};
struct MobileBotStart{
    //  Switches of the bot by name ("spin", "catch", ...): see BOT_SWITCHES in the agent.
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

class MobileAgent{
public:
    //  "host" and "port" of the Pi, and the token the agent made (see its README).
    MobileAgent(const QString& host, int port, const QString& token, int timeout_msec = 15000);

    //  Is the agent there (no token needed)?
    bool ping(QString* error = nullptr) const;
    bool info(MobileInfo& result, QString* error = nullptr) const;
    //  The screen of the phone.
    bool screen(QImage& picture, QString* error = nullptr) const;
    //  The temperatures (/v1/heat, the feature "heat" of agent 0.2.4): °C of the phone's battery and of the processor of the Pi; nothing for
    //  what the agent could not read.  False (and `error`) when the agent could not be asked at all.
    bool heat(std::optional<double>& phone, std::optional<double>& pi, QString* error = nullptr) const;
    //  The power of the phone (/v1/power, the feature "power" of agent 0.2.5): is the screen on (`dumpsys power`), and does the phone show its lock screen
    //  (`dumpsys window`)?  False (and `error`) when the agent or the phone does not answer: that is neither a yes nor a no.
    bool power_awake(bool& awake, QString* error = nullptr) const;
    bool power_locked(bool& locked, QString* error = nullptr) const;
    //  Take the swipe lock screen away (/v1/unlock: `wm dismiss-keyguard`; a PIN or a pattern stays).
    bool unlock(QString* error = nullptr) const;
    //  The display of the phone (/v1/display, the feature "display" of agent 0.2.6): what `wm size` says (the physical size and the override), and the
    //  files of the Pi that go with a change of the display.  False (and `error`) when the agent or the phone does not answer.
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
    bool text(const QString& typed, QString* error = nullptr) const;
    bool wake(QString* error = nullptr) const;
    //  Updates the agent on the Pi from its clone of AIPlaysAll (agent 0.4.0:
    //  feature "update"; git pull and install-agent.sh, in a few minutes, the
    //  agent restarts on its own). False: it could not start ("error" says why).
    bool update_agent(QString* error = nullptr) const;
    //  How the update goes (GET /v1/update): whether it still runs, and the end of its log.
    bool update_state(bool& running, QString& log, QString* error = nullptr) const;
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

    //  The Pokémon GO bot on the Pi. "lines": how much of the end of its log.
    bool bot_state(MobileBotState& state, int lines = 40, QString* error = nullptr) const;
    //  Sets what is asked in the bot's control file and starts it (afresh when it runs).
    bool bot_start(const MobileBotStart& settings, QString* error = nullptr) const;
    bool bot_stop(QString* error = nullptr) const;
    //  The parts of the bot that can be run on their own.
    bool bot_tests(std::vector<MobileBotChapter>& chapters, QString* error = nullptr) const;
    //  Stops the bot, sets what is asked and runs one part of it (what "state.test" then follows).
    bool bot_test(const QString& key, const MobileBotStart& settings, QString* error = nullptr) const;
    bool bot_test_stop(QString* error = nullptr) const;
    //  One of the files the bot keeps of its battles ("battle_team.json", "battle_seen.json", "battle_minigame.json"); "found" is
    //  false (and the call true) when the Pi has no such file.  Needs the feature "bot_file" of the agent.
    bool bot_file(const QString& name, QByteArray& data, bool& found, QString* error = nullptr) const;
    //  The models of the Pokémon GO bot for AIPlaysAll that the Pi has (made there by Mobile/agent/make-models.sh):
    //  their names and sizes, every one or none.  Needs the feature "models" of the agent (0.3.1).
    bool model_list(std::vector<std::pair<QString, qint64>>& files, QString* error = nullptr) const;
    //  One of them, as bytes.
    bool model_file(const QString& name, QByteArray& data, QString* error = nullptr) const;

private:
    struct Reply{
        int status = 0;
        QByteArray body;
    };
    bool app(const char* action, const QString& package, Reply& reply, QString* error) const;
    bool request(const char* method, const QString& path, const QByteArray& body, Reply& reply, QString* error) const;
    bool post(const QString& path, const QByteArray& body, QString* error) const;

    QString m_host;
    int m_port;
    QString m_token;
    int m_timeout;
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
//  30 pictures a second and without the JPEG step on the Pi. All the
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
    //  (std::chrono::steady_clock since its epoch).
    bool latest(QImage& picture, quint64* serial = nullptr, double* when = nullptr) const;
    //  Waits up to "msec" milliseconds for a picture newer than "after". False: none came.
    bool wait_newer(QImage& picture, quint64 after, int msec, quint64* serial = nullptr, double* when = nullptr) const;
    //  The newest picture as the agent sent it (JPEG bytes), for passing it on
    //  without making it again. False: none yet.
    bool latest_jpeg(QByteArray& jpeg, quint64* serial = nullptr) const;
    //  What went wrong the last time, in plain words; empty when the stream is fine.
    QString error() const;
    //  Where the pictures come from now: "H.264" or "JPEG" (empty before the first).
    QString source() const;

private:
    friend struct MobileH264Shared;
    void run();
    //  One connection, until it ends; the reason it ended.
    QString read_stream();
    //  The pictures from the H.264 connection that all MobileVideos of the agent
    //  share, until stop(): true. False when there is none ("why").
    bool run_h264(QString& why);
    //  A picture of that connection (of the widest of them all).
    void h264_picture(const QImage& picture, double when);
    void h264_error(const QString& error);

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
    QImage m_picture;
    QByteArray m_jpeg;
    quint64 m_serial = 0;
    double m_time = 0;
    QString m_error;
    std::atomic<bool> m_stop{false};
    std::thread m_thread;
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
    std::thread m_thread;
};

//  The token of the agent, kept apart from the settings, like the keys of the
//  assistant (encrypted for the Windows account, never in the settings file or
//  the log). The address and the port are in the settings (MOBILE_HOST and
//  MOBILE_PORT of GlobalSettings).
QString mobile_token();

//  The agent of Mobile/agent that this build expects (its VERSION). An older one works, but without
//  what came after it; the self-test and the page of the updates bring the Pi to this one.
extern const char* const NEWEST_AGENT;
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
QString mobile_advice(const QString& error);
//  What went wrong, in one line of plain words, without adb's own talk.
QString mobile_problem(const QString& error);
//  "found": no longer filled in (the agent was looked for on the network for a phone on a Raspberry Pi).
bool check_mobile(const QString& host, int port, const QString& token, QString& message, QString* found = nullptr);

//  The models of the Pokémon GO bot that AIPlaysAll runs (PokemonGo/models), fetched from the agent when "folder" does not
//  have them all: the Pi makes them at its first start, so nobody copies them by hand.  True when the folder has them all
//  afterwards; "message" says what was done or why not, in one line.  "stop": true ends the fetch (between files).
bool fetch_mobile_models(
    const QString& host, int port, const QString& token, const QString& folder, QString& message,
    const std::function<bool()>& stop = {}
);
//  The files of those models (the names the agent gives them).
const QStringList& mobile_model_files();

//  Where the models are on GitHub without a Raspberry Pi: the release "go-models-1" of AIPlaysAll's repository, made once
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
