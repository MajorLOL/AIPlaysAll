/*  AIPlaysAll Phone USB: the phone on this computer's own USB
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The phone goes into this computer and this is its agent: the protocol of
 *  Mobile/agent (Mobile/agent/README.md) on 127.0.0.1, so every part of
 *  AIPlaysAll that talks to "the agent" (MobileAgent) works through it. It is
 *  used when the address of the phone is "usb", which it always is since
 *  12 December 2026.
 *
 *    - adb: the one of Android's platform-tools. Taken from (in this order)
 *      the variable AIPLAYSALL_ADB, the one chosen in the setup (PhoneUsb/adb.txt
 *      in the settings folder), one downloaded before into PhoneUsb, the PATH,
 *      the places where Android Studio, scrcpy (zip, winget, Scoop, Chocolatey)
 *      or Homebrew put it, a zip of the platform-tools or of scrcpy for Windows
 *      downloaded by hand into PhoneUsb or Downloads. Else downloaded once
 *      into PhoneUsb: on Windows first scrcpy for Windows from GitHub (7 MB,
 *      checked by its SHA-256, it has adb.exe), then Google's platform-tools.
 *      A download says in the log how far it got, stops after 30 s without
 *      data and is tried twice; a start that failed is not made again by
 *      itself for 2 minutes (the setup's test tries at once).
 *    - scrcpy's server (3.3.3, Apache 2.0, checked by its SHA-256), the same
 *      file Mobile/agent uses: from the zip of scrcpy for Windows when that is
 *      there, else downloaded from scrcpy's release into PhoneUsb.
 *    - The picture: GET /v1/video.h264 straight from scrcpy's server (what
 *      MobileVideo unpacks), GET /v1/video as JPEG (for OBS, made here from
 *      that video), the screenshot (raw screencap made a JPEG, or the PNG).
 *    - The touches: through scrcpy's server with control only, as agent 0.6.0
 *      does; `input` while it starts or when it is not there.
 *    - The sound (GET /v1/audio), the app, the temperature of the phone,
 *      power and lock screen, the display size: as the agent does them.
 *    - Not here: the real finger (/v1/finger). The models of the Pokemon GO
 *      bot come from GitHub (fetch_models in AIPlaysAll_PokemonGo.cpp).
 *
 *  Experimental: checked with a made-up phone (fake_adb.py) by the program's
 *  own test; not yet with a real phone on a computer.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_PhoneUsb_H
#define PokemonAutomation_AIPlaysAll_PhoneUsb_H

#include <QString>
#include <QStringList>

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace PhoneUsb{


//  The address of the phone that means "on this computer's USB".
extern const char* const USB_HOST;
bool is_usb(const QString& host);

//  The token that the agent of this computer asks for when its Tools have none:
//  the one in the settings (mobile_token), or, while there is none, one made
//  for this run (the setup's test comes before the token is kept).
QString agent_token();

//  What the agent of this computer uses. Empty "adb": found or downloaded as
//  above; empty "server": scrcpy's server downloaded as above.
struct Tools{
    QString adb;
    QStringList adb_args;       //  before adb's own arguments (a test puts a script there)
    QString serial;             //  the phone, when more than one is connected
    QString server;             //  the file scrcpy-server
    QString version;            //  its version ("3.3.3")
    QString token;              //  what a request must carry (empty: the token of the settings)
    QString folder;             //  where the display record is kept (empty: the settings folder)
};

//  Starts the agent of this computer the first time (it then stays) and gives
//  the port it listens on (127.0.0.1). 0 and "error" when it cannot.
//  "now" false (the video, the bot): gives 0 at once while another thread gets
//  adb ready, and for 2 minutes after a start that failed. "now" true (the
//  setup's test): waits while adb or scrcpy's server is downloaded.
int local_port(QString* error = nullptr, bool now = false);

//  What the agent of this computer is doing while it gets ready ("downloading
//  adb (scrcpy for Windows): 3.1 MB of 7.0 MB"), or that the phone asks to
//  allow USB debugging; empty: nothing.
QString status();

//  This program uses the phone now: a request to the agent of this computer (a
//  picture stream, a touch) is being answered, or was a moment ago.
bool in_use();

//  Gets everything ready on a thread of its own (the setup's page of the phone
//  on USB calls it when it opens): adb found or downloaded, scrcpy's server,
//  the agent, and then "adb devices", so that the phone asks "Allow USB
//  debugging?" as soon as it can. Does nothing when it runs or gets ready.
void prepare();

//  A download as adb's (HTTPS, redirects, the log says how far it got, stops
//  after 30 s without data, a second try), for other files of the phone's side
//  (the models of the Pokemon GO bot). Not shown in status().
bool download_file(const QString& url, const QString& what, QByteArray& data, QString& error);

//  Where to download adb by hand in a browser when AIPlaysAll cannot (a zip).
QString download_url();

//  adb chosen by hand: adb(.exe) itself, or a zip of the platform-tools or of
//  scrcpy for Windows (unpacked into PhoneUsb). Checked with "adb version" and
//  kept. False and "error" when it is not adb.
bool choose_adb(const QString& path, QString& error);

//  The same with given tools (the test). A second call gives the same agent.
int start(const Tools& tools, QString& error);

//  The test (--mobile-test): several swipes and presses in one command, as
//  they are sent to the phone. What is wrong; empty: nothing.
QString check_strokes();
//  The same for how long a touch lasts on this computer.
QString check_touch_time();


}
}
}
#endif
