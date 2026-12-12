/*  AIPlaysAll Phone USB: the phone on this computer's own USB, without a Raspberry Pi
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  With a Raspberry Pi, the agent of Mobile/agent runs there and has the phone
 *  on its USB cable. Without one, the phone goes into this computer and this
 *  is the agent: the same protocol (Mobile/agent/README.md) on 127.0.0.1, so
 *  every part of AIPlaysAll that talks to "the agent" works as it does with
 *  the Pi. It is used when the address of the phone is "usb".
 *
 *    - adb: the one of Android's platform-tools. Taken from (in this order)
 *      the variable AIPLAYSALL_ADB, the folder PhoneUsb/platform-tools in the
 *      settings folder, the PATH; downloaded from Google into that folder
 *      when there is none (about 7 MB, once).
 *    - scrcpy's server (3.3.3, Apache 2.0, checked by its SHA-256), the same
 *      file the Pi uses: downloaded from scrcpy's release into PhoneUsb.
 *    - The picture: GET /v1/video.h264 straight from scrcpy's server (what
 *      MobileVideo unpacks), GET /v1/video as JPEG (for OBS, made here from
 *      that video), the screenshot (raw screencap made a JPEG, or the PNG).
 *    - The touches: through scrcpy's server with control only, as agent 0.6.0
 *      does; `input` while it starts or when it is not there.
 *    - The sound (GET /v1/audio), the app, the temperature of the phone,
 *      power and lock screen, the display size: as the agent does them.
 *    - Not here (there is no Pi): the Python bot, its files, the models it
 *      makes (fetch them once with a Pi, or copy them into PokemonGo/models),
 *      the update of the agent and the real finger (/v1/finger).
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
//  the port it listens on (127.0.0.1). Waits while adb or scrcpy's server is
//  downloaded. 0 and "error" when it cannot.
int local_port(QString* error = nullptr);

//  The same with given tools (the test). A second call gives the same agent.
int start(const Tools& tools, QString& error);


}
}
}
#endif
