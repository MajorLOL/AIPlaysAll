/*  AIPlaysAll AI Plays: a game with two screens in a window
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The games of a Nintendo DS (Pokemon Platinum, Black 2, ...), played in the
 *  user's own emulator (melonDS, DeSmuME): another program, whose window is the
 *  video input. No emulator is built in, and nothing of one is in here.
 *
 *  -   The window has both screens in it, one above the other or side by side,
 *      with a menu bar over them and black around them. find_screens() finds
 *      them by the size of the window and by what is black, or as the user says
 *      they are.
 *
 *  -   The AI gets one picture of the two, always the same: the top screen above,
 *      the touch screen below it, without the rest of the window.
 *
 *  -   The buttons go through a virtual controller, as for any game of this
 *      computer. The tool "touch" is a press of the mouse on the lower screen
 *      (AIPlaysAll_WindowTouch.h, Windows only).
 *
 *  A real DS or 3DS with a control board built in is played by the AI Plays of
 *  AIPlaysAll_3DS.cpp, with the same tile and the same games.
 *
 *  Experimental: tested with drawn windows and a made-up desktop, not with an
 *  emulator.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_ClaudePlays_DualScreen_H
#define PokemonAutomation_AIPlaysAll_ClaudePlays_DualScreen_H

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>
#include <QImage>
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "AIPlaysAll/AIPlaysAll_WindowTouch.h"
#include "ClaudePlays_AnyGame.h"
#include "ClaudePlays_Expert.h"

namespace PokemonAutomation{

class UnitTestDatabase;
struct PanelEntry;

namespace AIPlaysAll{
namespace ClaudePlays{


//  A screen of a DS, in its own pixels.
constexpr int DS_WIDTH = 256;
constexpr int DS_HEIGHT = 192;


//  ---- Where the two screens are (no window is touched)

//  How the emulator shows them.
enum class ScreensLayout{
    //  The program finds out: the top screen above or on the left.
    AUTO,
    TOP_ABOVE,
    TOUCH_ABOVE,
    TOP_LEFT,
    TOUCH_LEFT,
};

//  The two in a picture, in its pixels.
struct ScreenPair{
    AIPlaysAll::PictureBox top;
    AIPlaysAll::PictureBox touch;

    bool operator==(const ScreenPair& other) const = default;
    bool empty() const{ return top.empty() || touch.empty(); }
    //  Side by side.
    bool beside() const{ return top.x != touch.x; }
};

//  As large as they fit in "window", without a gap between them, in the middle of
//  what is under a strip (a menu bar) of this height.
ScreenPair fit_screens(const AIPlaysAll::PictureBox& window, double strip, bool beside, bool touch_first);

//  Where they are on the canvas, the picture of the video input. "window": what
//  part of the canvas is the window (place_on_canvas()); empty: not known, then
//  the picture has to tell. "before": what was found last on a canvas and a window
//  of this size, for a picture that does not tell (a dark scene).
ScreenPair find_screens(
    const ImageViewRGB32& canvas, const AIPlaysAll::PictureBox& window, ScreensLayout layout,
    const std::optional<ScreenPair>& before
);


//  ---- The picture for the AI

//  Of both screens, twice as large as a DS has them: 512 x 768.
constexpr int BOTH_WIDTH = 2 * DS_WIDTH;
constexpr int BOTH_HEIGHT = 4 * DS_HEIGHT;
QImage both_ds_screens(const ImageViewRGB32& canvas, const ScreenPair& screens);

//  A point of a picture of both screens of this size (or of the touch screen
//  alone) on the touch screen, 0 to 256 and 0 to 192. nullopt: not on it.
struct DsPoint{
    double x = 0;
    double y = 0;
};
std::optional<DsPoint> point_on_touch_screen(double x, double y, int width, int height, bool touch_screen_only);


//  ---- The console

//  The window with a controller: the buttons are those of "pad" (whose picture is
//  the canvas), the picture is of both screens, and it can touch.
class DualScreenConsole : public PlayConsole{
public:
    //  "title": the title of the window that is the video input. Empty: the
    //  picture comes from somewhere else, and nothing can be touched.
    DualScreenConsole(PlayConsole& pad, std::string title, ScreensLayout layout, TouchDesktop& desktop = this_desktop());

    //  "found" is called each time the screens turn out to be somewhere else, with
    //  the size of the canvas.
    void on_found(std::function<void(const ScreenPair& screens, int width, int height)> found){
        m_found = std::move(found);
    }

    //  Empty: it can touch. If not: why, in a sentence for the AI.
    std::string why_no_touch() const;
    //  Presses the touch screen, goes to "to" while it holds, and lets go.
    TouchEnd touch(DsPoint from, DsPoint to, std::chrono::milliseconds duration);

    virtual const PadLayout& layout() const override{
        return m_pad.layout();
    }
    virtual void hold(const PadInput& input, std::chrono::milliseconds duration) override{
        m_pad.hold(input, duration);
    }
    virtual void mash(const std::string& button, std::chrono::milliseconds duration) override{
        m_pad.mash(button, duration);
    }
    virtual void wait(std::chrono::milliseconds duration) override{
        m_pad.wait(duration);
    }
    virtual bool screen(const std::function<void(const ImageViewRGB32&)>& use) override;
    virtual bool picture_is_new() const override{
        return m_pad.picture_is_new();
    }
    virtual bool screen_now(const std::function<void(const ImageViewRGB32&)>& use) override;
    virtual void let_pass(std::chrono::milliseconds duration) override{
        m_pad.let_pass(duration);
    }
    virtual std::string read_text(const ImageViewRGB32& picture) override{
        return m_pad.read_text(picture);
    }
    virtual bool interruptible(const std::function<void()>& action) override{
        return m_pad.interruptible(action);
    }
    virtual void settle() override{
        m_pad.settle();
    }

private:
    void show_both(const ImageViewRGB32& canvas, const std::function<void(const ImageViewRGB32&)>& use);

private:
    PlayConsole& m_pad;
    const std::string m_title;
    const ScreensLayout m_layout;
    TouchDesktop& m_desktop;
    std::function<void(const ScreenPair& screens, int width, int height)> m_found;

    WindowHandle m_window = nullptr;
    //  Of the last picture.
    int m_canvas_width = 0;
    int m_canvas_height = 0;
    AIPlaysAll::PictureBox m_part;
    std::optional<ScreenPair> m_screens;
};

//  What the AI is told of the two screens, and the tool "touch". "options": how
//  large the pictures are that it gets. It keeps "console".
std::unique_ptr<GameExpert> make_touch_expert(DualScreenConsole& console, const AnyGameOptions& options);


//  ---- The page

//  What stands at the top of the page of AI Plays.
std::string dual_screen_setup_text();

//  Next to AI Plays on the tile: "Set the Emulator's Buttons", which presses them
//  one after the other for the emulator to learn, and AI Plays for a real DS or
//  3DS.
void add_dual_screen_programs(std::vector<PanelEntry>& list);


void add_tests_DualScreen(UnitTestDatabase& database);



}
}
}
#endif
