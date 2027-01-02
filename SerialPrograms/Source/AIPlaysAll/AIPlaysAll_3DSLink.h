/*  AIPlaysAll Nintendo 3DS and DS: how the buttons and the picture get there
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Two routes, and the programs do not see the difference:
 *
 *    WIFI    A 3DS with Luma3DS: the buttons over UDP to its InputRedirection,
 *            the picture from NTR-HR (AIPlaysAll_3DS.h) or, on a 3DS or 2DS that
 *            is not a New one, from ChirunoMod (AIPlaysAll_3DSChiruno.h):
 *            whichever answers. No board and no capture card, but only the 3DS's
 *            own games: none of them runs while the 3DS plays a game of the DS or
 *            the GBA.
 *    BOARD   A 3DS or a DS that was opened, with a control board on its buttons
 *            and a capture board on its screens, both on USB. No change to the
 *            software of the console, and it plays games of the DS and GBA too.
 *            The buttons go to the control board over its COM port. The picture
 *            is taken from the window of the program that shows the capture
 *            board, such as cc3dsfs (AIPlaysAll_WindowVideo.h).
 *
 *  The 11 bytes that the control boards take are what Poke-Controller Modified
 *  Extension sends them (MIT, see CREDITS.md).
 *
 *  Experimental: neither route was tried on a console yet.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_3DSLink_H
#define PokemonAutomation_AIPlaysAll_3DSLink_H

#include <stddef.h>
#include <stdint.h>
#include <array>
#include <atomic>
#include <chrono>
#include <memory>
#include <mutex>
#include <string>
#include <QImage>
#include <QSize>
#include <QString>
#include <QStringList>
#include "Common/Cpp/Options/BatchOption.h"
#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/StringOption.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "AIPlaysAll_3DS.h"

namespace PokemonAutomation{
    class CancellableScope;
    class Logger;
namespace AIPlaysAll{
namespace ThreeDS{


//  ---- The control boards

enum class ControlBoard{
    //  "3DS Controller" (3dscontroller.com): for the 3DS, the 3DS XL, the New
    //  3DS XL and the first DS. Its firmware from x.4 on, and the older one,
    //  which takes the circle pad in another way.
    CONTROLLER,
    CONTROLLER_OLD,
    //  "Qingpi": for the 3DS XL.
    QINGPI,
};

uint32_t control_board_baud_rate(ControlBoard board);

//  What is held, as this board takes it. What a board does not have is left out
//  (ZL, ZR on the 3DS Controller; the C-stick on both).
using BoardPacket = std::array<uint8_t, 11>;
BoardPacket control_board_packet(ControlBoard board, const PadState& state);


//  ---- The picture of a window with both screens

//  How the window shows them: the one above the other, without a gap.
enum class WindowLayout{
    //  As a 3DS has them: 400 x 240 above 320 x 240.
    SCREENS_3DS,
    //  Both of the same size, as a DS has them: 256 x 192 each (or 320 x 240, as
    //  a 3DS shows a game of the DS).
    SCREENS_DS,
};

//  The two screens in a picture of the window, on a canvas on which the window
//  is as large as it fits, in the middle. "top" gets 400 x 240 and "bottom" 320 x
//  240, whatever plays: a DS game has black left and right on the top screen, as
//  on a 3DS. False: the canvas is too small.
bool cut_window(const QImage& canvas, WindowLayout layout, QImage& top, QImage& bottom);

//  The window that is meant by "wanted": the one with that title, or else the
//  only one that begins with it ("cc3dsfs" finds "cc3dsfs - 3DS XL"). -1: none.
int find_screens_window(const QStringList& titles, const QString& wanted);


//  ---- What the programs work with

//  A clock for the age of the pictures.
int64_t clock_ms();
//  How long ago, -1 for never.
int64_t age_of(int64_t when_ms);


//  The buttons.
class Pad{
public:
    virtual ~Pad() = default;

    //  From now on this is held.
    virtual void send(const PadState& state) = 0;

    //  Holds "state" for "duration", sent again every 50 ms (one of them can get
    //  lost), then lets go.
    void hold(CancellableScope& scope, const PadState& state, std::chrono::milliseconds duration);
    void release();
};


//  The latest pictures (upright), when each of them came (clock_ms(), -1 for
//  none yet), and how many have come. The picture of an older 3DS comes in
//  strips, one after the other: "..._ms" is when its first one came, and
//  "..._last_ms" its last one.
struct Pictures{
    QImage top;
    QImage bottom;
    int64_t top_ms = -1;
    int64_t bottom_ms = -1;
    int64_t top_last_ms = -1;
    int64_t bottom_last_ms = -1;
    uint64_t count = 0;

    QImage both() const{
        return both_screens(top, bottom);
    }
};

//  The pictures, as they come.
class Stream{
public:
    virtual ~Stream();

    virtual void start() = 0;
    virtual void stop() = 0;

    Pictures latest() const;
    //  How long no new picture came: of either screen, and of the lower one.
    int64_t without_ms() const;
    int64_t without_bottom_ms() const;
    //  Waits up to "msec" for a picture after "count".
    bool wait_newer(uint64_t count, int msec) const;
    QString error() const;

    //  Before the game is reset: no pictures for "msec" from a stream that the 3DS
    //  can freeze on while it starts a game (ChirunoMod on an older 3DS). Comes back
    //  once the stream has stopped. It goes on by itself.
    virtual void rest(int msec){ (void)msec; }

    //  What to look at when no picture comes, for a message.
    virtual std::string advice() const = 0;
    virtual std::string first_advice() const{ return advice(); }

protected:
    //  "behind": the page shows it only while no program has a picture of its own.
    void begin(bool behind = false);
    void set_error(const QString& error);
    void publish(bool top, const QImage& picture);
    //  A picture that took a while to come: from "first_ms" on, until now.
    void publish(bool top, const QImage& picture, int64_t first_ms);
    void publish(const QImage& top, const QImage& bottom);

private:
    int64_t m_started_ms = 0;
    mutable std::mutex m_lock;
    Pictures m_pictures;
    QString m_error;
};

//  For the page that a program runs on: the two screens of the program that plays
//  a 3DS in this window, when there is a newer picture than the last time. (These
//  programs have no capture card.) "fps": the pictures a second of each screen, and
//  -1 when no picture came yet: then the page has nothing to show. "width": as wide
//  as the page draws it, "full": the size of the two screens. Without a picture of
//  the program, the one of make_live_stream() when that comes.
QImage page_picture(double& fps, int width, QSize& full);

//  The newest pictures that come in at the moment, whoever asked for them: for a
//  program that only looks along. It makes no connection. "count" 0: none come.
Pictures pictures_now();

//  What is said when the pictures stopped coming.
std::string no_picture_text(const Stream& stream, const char* what);
//  Waits for the first pictures of both screens, or throws.
void wait_for_pictures(CancellableScope& scope, const Stream& stream, int msec);

//  How long the games get for a reset before the picture of an older 3DS goes on.
constexpr int RESET_REST_MS = 5000;


//  The address of the 3DS on the network, as it was given in the setup. (A
//  UserSetupError says what to do without one.)
QString wifi_host(Logger& logger);
//  The buttons over Wi-Fi.
std::unique_ptr<Pad> open_wifi_pad(Logger& logger);

//  The buttons through a control board. Opens the port (a UserSetupError says
//  what to do when it cannot), and lets go of everything at the end.
std::unique_ptr<Pad> open_control_board(Logger& logger, ControlBoard board, const std::string& port);

//  The picture over Wi-Fi, from the 3DS at "host": from ChirunoMod or NTR-HR,
//  whichever runs there. All streams of one 3DS that are started at the same time
//  share one connection: these programs take one only, and ChirunoMod can hang on
//  one that is over too soon.
std::unique_ptr<Stream> make_wifi_stream(QString host, int quality, bool top_first);

//  The same for the page while no program asks for a picture (AIPlaysAll_3DSLive.h):
//  it takes what the program that plays asked for, and the page shows the picture
//  of that program first.
std::unique_ptr<Stream> make_live_stream(QString host);

//  The picture that a program takes at the moment (not the one of make_live_stream()):
//  none, over Wi-Fi from the 3DS at "host" (it did not come yet, or it comes), or
//  another way, such as the window of another program.
enum class ProgramPicture{ NONE, LOOKS, COMES, OTHER_WAY };
ProgramPicture program_picture_now(const QString& host);

//  Stream::rest() for a program that has no stream of its own, before it resets the
//  game: the page can show the picture all the same.
void rest_wifi_picture(int msec);

//  Tries ChirunoMod on the 3DS at "host", with one connection: whether anything
//  takes it, and whether the lower screen comes. (Never only connect to see
//  whether it answers: that makes it hang, see CHIRUNO_STAY_MS.)
enum class ChirunoTest{ NO_ANSWER, NO_PICTURE, PICTURES };
ChirunoTest test_chiruno(const QString& host, int connect_ms, int picture_ms);

//  The picture of a window.
std::unique_ptr<Stream> make_window_stream(std::string title, WindowLayout layout);


//  ---- The options of a program: which route, and what it needs

class LinkOption : public BatchOption, public ConfigOption::Listener{
public:
    ~LinkOption();
    //  "ds_only": for the games of the DS, which only the board can play. The
    //  route is not asked then.
    explicit LinkOption(bool ds_only = false);

    enum class Route{ WIFI, BOARD };

    Route route() const;
    //  The console plays a game of the DS: no HOME button for a program there.
    bool ds_game() const;

    std::unique_ptr<Pad> open_pad(Logger& logger, CancellableScope& scope) const;
    //  "quality" is for the picture over Wi-Fi, and "top_first" for NTR-HR.
    std::unique_ptr<Stream> make_stream(Logger& logger, int quality, bool top_first) const;

private:
    virtual void on_config_value_changed(void* object) override;

    const bool m_ds_only;

public:
    EnumDropdownOption<Route> ROUTE;
    EnumDropdownOption<ControlBoard> BOARD;
    StringOption PORT;
    StringOption WINDOW;
    EnumDropdownOption<WindowLayout> LAYOUT;
};

//  What the route with the boards needs, for the text above the options.
extern const char* const BOARD_NEEDS;


void add_tests_ThreeDSLink(UnitTestDatabase& database);


}
}
}
#endif
