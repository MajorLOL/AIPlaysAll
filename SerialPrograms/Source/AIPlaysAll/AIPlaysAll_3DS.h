/*  AIPlaysAll Nintendo 3DS (Luma3DS InputRedirection and NTR-HR over Wi-Fi)
 *
 *  Part of AIPlaysAll (AIPlaysAll before), which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  A 3DS with Luma3DS is worked over the home network, without a board or a
 *  capture card:
 *
 *  - The buttons go to Luma3DS's own InputRedirection (Rosalina menu, Misc.
 *    settings): UDP to port 4950 of the 3DS, 20 bytes of state each time.
 *  - The picture comes from NTR-HR (GPL-2.0, a separate project, a New 3DS
 *    recommended): a command over TCP to port 8000 of the 3DS starts the
 *    stream, and the 3DS sends both screens as JPEG to UDP port 8001 of the
 *    computer. Or from ChirunoMod or HzMod, for a 3DS or 2DS that is not a New
 *    one (AIPlaysAll_3DSHzMod.h).
 *
 *  Both protocols are written here from what their open clients do
 *  (InputRedirectionClient-Qt, Snickerstream, Chokistream); no code of
 *  theirs is in it.
 *
 *  The console's list ("Nintendo 2DS/3DS") has two programs: one that starts the
 *  stream and tests the buttons with HOME, and AI Plays, with the tools of
 *  ClaudePlays_AnyGame.h and a touch on the lower screen.
 *
 *  A 3DS or a DS with a control board and a capture board built in works with
 *  the same programs: AIPlaysAll_3DSLink.h has both routes.
 *
 *  Experimental: not tried on a 3DS yet.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_3DS_H
#define PokemonAutomation_AIPlaysAll_3DS_H

#include <stddef.h>
#include <stdint.h>
#include <string>
#include <vector>
#include <QByteArray>
#include <QImage>
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/Panels/PanelList.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace ClaudePlays{
    struct ScreenThumb;
}
namespace ThreeDS{


//  The name of the list, as the page with the games shows it (and as
//  consoles_of_game() knows it).
extern const char* const LIST_NAME;

//  The ports: InputRedirection and NTR on the 3DS, the stream on the computer.
constexpr int INPUT_PORT = 4950;
constexpr int NTR_PORT = 8000;
constexpr int STREAM_PORT = 8001;

//  The screens.
constexpr int TOP_WIDTH = 400;
constexpr int TOP_HEIGHT = 240;
constexpr int BOTTOM_WIDTH = 320;
constexpr int BOTTOM_HEIGHT = 240;


class ThreeDSList : public PanelListDescriptor{
public:
    ThreeDSList();

protected:
    virtual std::vector<PanelEntry> make_panels() const override;
};

//  How many programs the list has (for the test).
size_t program_count();

//  AI Plays for a game of the DS on a real DS or 3DS with the boards built in, for
//  the tile of those games (ClaudePlays/ClaudePlays_DualScreen.h).
std::unique_ptr<PanelDescriptor> make_ds_play();


//  Pokémon Ultra Sun and Ultra Moon on the 3DS, a list of its own (shown for
//  the 3DS only): a shiny hunt by soft resets, timed by when the battle menu
//  shows on the lower screen (a shiny sparkles first). Nothing that needs the
//  internet: Nintendo ended online play on the 3DS on 8 April 2024.
extern const char* const USUM_LIST_NAME;

class UsumList : public PanelListDescriptor{
public:
    UsumList();

protected:
    virtual std::vector<PanelEntry> make_panels() const override;
};

size_t usum_program_count();

//  The median of the times, in milliseconds (0 for none).
int64_t median_ms(std::vector<int64_t> times);
//  A shiny: its battle takes "margin_ms" or more longer than the normal ones.
bool shiny_by_timing(const std::vector<int64_t>& normal, int64_t ms, int64_t margin_ms);


//  ---- What the programs decide (pure, for the unit tests)

//  A picture this old is not gone by. NTR-HR leaves out a picture that is the
//  same as the one before it, but still sends one of each screen every second:
//  a screen that stands still is not a stream that stopped.
constexpr int64_t PICTURE_OLD_MS = 3000;
//  Without a new picture for this long, a program stops with an error.
constexpr int64_t NO_PICTURE_MS = 60000;
//  "age_ms": how long ago the picture came, -1 for none.
bool picture_too_old(int64_t age_ms);
//  Both screens are as the pictures show them: the one a second of each still
//  comes in. (Else nobody can tell whether an action changed anything.)
constexpr int64_t PICTURE_NEW_MS = 1500;
bool pictures_are_new(int64_t top_age_ms, int64_t bottom_age_ms);

//  NTR is asked for its stream again: after 3 seconds without a picture (some
//  versions start only then), and from then on every 5 seconds, 12 times at
//  most. "tries": how often that was done since the last picture.
bool ask_stream_again(int64_t no_picture_ms, int64_t since_last_try_ms, int tries);

//  What the AI is told with a picture of which a screen is old. Empty: both
//  are new.
std::string old_picture_note(int64_t top_age_ms, int64_t bottom_age_ms);

struct Pictures;
//  When the lower screen became what "now" shows (clock_ms()); "before" is the
//  picture of it before that one. An older 3DS sends one or two pictures a second,
//  in strips from left to right, each as the screen was at that moment: the
//  strips at the right of "before" that are as in "now" came after the change.
int64_t lower_screen_since(const Pictures& before, const Pictures& now);

//  Two pictures of the lower screen show the same screen.
bool same_screen(const ClaudePlays::ScreenThumb& first, const ClaudePlays::ScreenThumb& second);
//  The picture at the end of the first battle can be the battle's menu: it is
//  not black, and not the screen from before the battle.
bool can_be_menu(const ClaudePlays::ScreenThumb& picture, const ClaudePlays::ScreenThumb& before_battle);

//  What the time of a battle says.
enum class BattleTime{
    NORMAL,
    LONGER,     //  by the margin or more: a shiny
    TOO_SHORT,  //  by more than the margin: that was not the menu, or the normal time is wrong
};
BattleTime judge_time(const std::vector<int64_t>& normal, int64_t ms, int64_t margin_ms);

//  What comes after a battle that could not be judged, by how many of them
//  came in a row (that one included).
enum class AfterMiss{ GO_ON, LEARN_AGAIN, STOP };
AfterMiss after_miss(int in_a_row);

//  What pressing HOME twice (there and back) says about the buttons, from one
//  screen: how much of it moved by itself before (0 to 1), how much it differed
//  after the first HOME, and how much after the second one.
enum class ButtonTest{
    NOTHING,    //  no more than it moves by itself
    UNSURE,     //  something changed, but not clearly there and back
    WORKS,
};
ButtonTest button_test(double moved, double changed, double back);


void add_tests_ThreeDS(UnitTestDatabase& database);


//  What is held on the 3DS, as InputRedirection takes it.
struct PadState{
    //  By the names Claude uses: A, B, X, Y, L, R, ZL, ZR, START, SELECT, UP,
    //  DOWN, LEFT, RIGHT, HOME. Other names are left out.
    std::vector<std::string> buttons;
    //  The circle pad and the C-stick (New 3DS), -1 to 1, y up.
    double circle_x = 0;
    double circle_y = 0;
    double cstick_x = 0;
    double cstick_y = 0;
    //  A touch on the lower screen, in its pixels (320 x 240). -1: none.
    int touch_x = -1;
    int touch_y = -1;
};

//  The 20 bytes of InputRedirection for "state".
QByteArray input_packet(const PadState& state);

//  The 84 bytes of NTR's command 901, which starts the stream: "top" first
//  (or the lower screen), "priority" 1 to 255 (how many pictures of that
//  screen for one of the other), "quality" 10 to 100 (of the JPEG), "qos"
//  the bandwidth NTR may use (its own unit; 105 and above: no limit).
QByteArray ntr_start_packet(bool top, int priority, int quality, int qos);
//  The 84 bytes of NTR's heartbeat (command 0).
QByteArray ntr_heartbeat_packet(uint32_t sequence);


//  Puts the pictures of NTR's stream together: each UDP packet is a header
//  of 4 bytes (the picture's number; its screen in the low four bits of the
//  second byte, 1 in its high four bits on the last packet; the format; the
//  packet's place, from 0) and a piece of the JPEG.
class FrameAssembler{
public:
    //  One packet. True when it ends a picture: "top" says of which screen,
    //  and "jpeg" has the picture's bytes (whole, ending in FF D9).
    bool add(const char* data, size_t size, bool& top, QByteArray& jpeg);

private:
    struct Partial{
        bool active = false;
        uint8_t frame = 0;
        uint8_t next = 0;
        QByteArray bytes;
    };
    Partial m_screens[2];   //  0: the lower screen, 1: the top
};

//  A picture of a screen as NTR sends it (turned on its side: 240 wide)
//  the right way round.
QImage upright(const QImage& raw);

//  Both screens in one picture as Claude sees it: the top screen (400 x 240)
//  above the lower one (320 x 240), centered, on black. A screen that has
//  not come yet is black.
QImage both_screens(const QImage& top, const QImage& bottom);

//  A point of that picture of "width" x "height" on the lower screen (320 x
//  240). False: the point is not on the lower screen.
bool touch_point(int x, int y, int width, int height, int& screen_x, int& screen_y);


}
}
}
#endif
