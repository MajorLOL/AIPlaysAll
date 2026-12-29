/*  AIPlaysAll Direct Stream: to Twitch without OBS
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  OBS is heavy on a small computer: OBS itself, a browser (CEF) for each
 *  Browser source, and the picture of the capture card made JPEG for OBS
 *  (AIPlaysAll_CardFeed) and unpacked again in that browser. AIPlaysAll has
 *  the card open already, so it can send the stream to Twitch itself.
 *
 *  It does that with the FFmpeg that Qt Multimedia already brings along
 *  (avcodec-63.dll, avformat-63.dll, avutil-61.dll, swscale-10.dll and
 *  swresample-7.dll next to the program, FFmpeg 9.0, LGPL): nothing is
 *  added to the release but the headers of those libraries at build time
 *  (3rdParty/FFmpeg-9.0). The libraries are loaded when a stream starts
 *  (QLibrary), so a program without them only says so.
 *
 *    - The picture: each frame of the capture card that CardFeed::offer()
 *      gets (the programs page and a program's video) is kept; a thread of
 *      its own takes the newest one at a fixed rate, scales it (swscale,
 *      from the card's own YUV, never QVideoFrame::toImage()) and gives it
 *      to H.264 of Windows Media Foundation (h264_mf): on the graphics chip
 *      (Intel QuickSync, or NVIDIA / AMD) when there is one, else on the
 *      processor. No new picture: the last one again (black before the
 *      first), so the stream keeps its rate.
 *    - The sound: the audio input of the card (setup_card_audio_id()),
 *      which Windows shares, through a QAudioSource of its own, made AAC.
 *      No sound: silence, so Twitch always has both.
 *    - Out: FLV over RTMPS to Twitch's ingest, with the stream key (kept
 *      like the other secrets: a file of its own, encrypted for the Windows
 *      account). The key is never written to the log.
 *    - Lost connection: it tries again every few seconds until Stop.
 *    - A second destination (YouTube, Kick, or another server): the same
 *      H.264 and AAC go there too, so it takes no processor, only upload. It
 *      has a thread and a connection of its own: when that server is slow or
 *      gone, the stream to Twitch goes on. Off by default, with a key of
 *      its own.
 *    - The button "Start stream" of the top bar starts and stops it (since
 *      13 December 2026 the only way to stream: OBS is no longer driven).
 *    - A program that stops by an error can stop the stream too (option
 *      STOP_AFTER_ERROR, off by default; program_failed()): after
 *      STOP_AFTER_ERROR_WAIT_MS, so viewers see why on the card "PAUSED".
 *      Not while the program starts again by itself (AIPlaysAll_AutoRestart.h).
 *    - Around the game: the overlay
 *      of the chat's game (vote, detour, timer) and the chat as a column on
 *      the right, drawn by AIPlaysAll itself (AIPlaysAll_DirectStreamScene.h).
 *    - The phone instead of the card: its picture and sound come from the
 *      phone's agent on this computer (MobileVideo, MobileAudio), the same
 *      pipeline the program of the phone uses.
 *
 *  Experimental: the encoding and the scene are checked by the program's
 *  own tests (to a file, where Windows has an H.264 encoder); not tried with
 *  Twitch and a real card or phone yet.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_DirectStream_H
#define PokemonAutomation_AIPlaysAll_DirectStream_H

#include <stdint.h>
#include <functional>
#include <QByteArray>
#include <QString>
#include "Common/Cpp/Options/BooleanCheckBoxOption.h"
#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/GroupOption.h"
#include "Common/Cpp/Options/StringOption.h"

class QVideoFrame;

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace Twitch{
    class DebugLog;
}
namespace DirectStream{


//  Twitch's ingest for all of the world (it picks the nearest server).
const char* const TWITCH_SERVER = "rtmps://ingest.global-contribute.live-video.net:443/app";


//  The size, rate and bit rate of the stream.
enum class Quality{
    HD720_30,
    HD720_60,
    HD1080_30,
    HD1080_60,
};
struct QualitySpec{
    int width;
    int height;
    int fps;
    int video_kbps;
    int audio_kbps;
};
QualitySpec quality_spec(Quality quality);

//  What the stream shows as the game.
enum class PictureChoice{
    AUTOMATIC,      //  the capture card while it gives pictures, else the phone (when one is set up)
    CAPTURE_CARD,
    PHONE,
};

//  Where the H.264 is made.
enum class EncoderChoice{
    AUTOMATIC,      //  the graphics chip, else the processor
    PROCESSOR,      //  the processor only (Windows' own encoder)
};


//  Where the same stream goes besides Twitch.
enum class SecondChoice{
    NONE,
    YOUTUBE,
    OTHER,          //  a server that the user fills in (Kick, Facebook, their own)
};
//  YouTube's ingest (RTMPS), the same for every channel.
const char* const YOUTUBE_SERVER = "rtmps://a.rtmps.youtube.com:443/live2";


//  What the panel Twitch sets for it (kept in AIPlaysAll-DirectStream.json
//  in the settings folder).
class DirectStreamOption : public GroupOption, private ConfigOption::Listener{
public:
    ~DirectStreamOption();
    DirectStreamOption();

    StringOption SERVER;
    EnumDropdownOption<Quality> QUALITY;
    EnumDropdownOption<EncoderChoice> ENCODER;
    EnumDropdownOption<PictureChoice> PICTURE;
    BooleanCheckBoxOption SOUND;
    BooleanCheckBoxOption OVERLAY;
    BooleanCheckBoxOption CHAT;
    BooleanCheckBoxOption ASK_BEFORE_STOP;
    BooleanCheckBoxOption STOP_AFTER_ERROR;
    EnumDropdownOption<SecondChoice> SECOND;
    StringOption SECOND_SERVER;

private:
    //  The field of the server is only there for "another server".
    virtual void on_config_value_changed(void* object) override;
};
DirectStreamOption& direct_settings();
void save_direct_settings();


//  The stream key of Twitch (Creator Dashboard > Settings > Stream).
QString stream_key();
bool set_stream_key(const QString& key, QString& error);
//  The one of the second destination (YouTube Studio > Create > Go live >
//  Stream; Kick: Creator Dashboard > Settings > Stream key).
QString second_stream_key();
bool set_second_stream_key(const QString& key, QString& error);

//  The server of the second destination. Empty: there is none (yet).
QString second_server(SecondChoice choice, const QString& other);
//  How it is called (translated): "YouTube", "The other server"; empty: none.
QString second_name(SecondChoice choice);

//  Where FFmpeg sends the stream: the server and the key. Empty when either
//  is missing.
QString ingest_url(const QString& server, const QString& key);
//  The same for the log: the key as "<stream key>".
QString shown_url(const QString& server);


//  What happened, newest last (the tab Debug of the panel Twitch shows it
//  with the chat's lines).
Twitch::DebugLog& direct_debug();


enum class State{
    OFF,
    STARTING,       //  opening the libraries, the encoder and the connection
    LIVE,
    RECONNECTING,   //  the connection was lost: trying again
    STOPPING,
};
struct Status{
    State state = State::OFF;
    //  How long it has been live (since the start, with the retries).
    int64_t live_ms = 0;
    //  Pictures and kilobits a second, over the last few seconds.
    double fps = 0;
    double kbps = 0;
    //  Pictures that were left out because the encoder or the network was late.
    uint64_t late = 0;
    //  Pictures given to the encoder since the start (with the retries).
    uint64_t frames = 0;
    //  What the quality asks: pictures and kilobits (video) a second.
    int target_fps = 0;
    int target_kbps = 0;
    //  "the graphics chip" or "the processor" (English), once known.
    QString encoder;
    //  A picture of the card in the last few seconds, and the sound is open.
    bool picture = false;
    bool sound = false;
    //  The picture is the phone's (not the card's).
    bool phone = false;
    //  The overlay of the chat's game is on the picture now (a program reads the chat).
    bool overlay = false;
    //  The chat column is on, and reads the chat.
    bool chat = false;
    //  The second destination: which one, whether it gets the stream now, and
    //  its last problem (English; empty when there is none).
    SecondChoice second = SecondChoice::NONE;
    bool second_live = false;
    QString second_error;
    //  The last problem (English), empty when there is none.
    QString error;
};
QString state_text(State state);


//  The picture of the capture card: any thread, returns at once.
void offer(const QVideoFrame& frame);

//  In the window's thread. False and "error" (English): it did not start
//  (no key, no libraries); the stream itself starts in a thread of its own.
bool start(QString& error);
void stop();
Status status();
bool running();
//  Viewers can see the stream now: it is live, or was a moment ago and
//  connects again. Not while it starts or stops. Any thread, returns at once.
bool on_air();
//  The same for one state (pure, for the test).
bool is_on_air(State state);

//  Opens a connection to the server with the key, without sending a
//  picture: whether Twitch's server answers. "done" is called in the
//  window's thread.
void test_connection(std::function<void(bool ok)> done);
//  The same for the second destination.
void test_second_connection(std::function<void(bool ok)> done);


//  The parameter sets (SPS and PPS, with their start codes) of an H.264
//  picture in Annex B (start codes), for the header of FLV when the encoder
//  gives none. Empty when there are none.
QByteArray annexb_parameter_sets(const uint8_t* data, size_t size);


//  0: all is well; otherwise how many checks failed (written to "log").
//  Also encodes two seconds to a file, where the libraries and an H.264
//  encoder are there (else that part is skipped, and says so).
int run_direct_stream_self_check(QString& log);


//  How long the stream still shows the card "PAUSED" with the error before
//  it stops (option STOP_AFTER_ERROR).
constexpr int STOP_AFTER_ERROR_WAIT_MS = 30 * 1000;

//  Whether a program's end stops the stream (pure, for the test): the
//  option is on, the stream runs, the program stopped by an error (not
//  Stop, not finished), and it does not start again by itself.
bool stop_after_error(bool option_on, bool stream_running, bool failed, bool restarting);

//  ProgramSession, when a program of this process stopped by an error (after
//  program_run_ended()), any thread. "restarting": the programs page starts
//  it again by itself (AIPlaysAll_AutoRestart.h); then the stream stays, and
//  only the end of the last try that does not start again stops it. The
//  stream stops after STOP_AFTER_ERROR_WAIT_MS, unless a program started (or
//  the stream stopped) in the meantime.
void program_failed(bool restarting);


}
}
}
#endif
