/*  AIPlaysAll Window Picture
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  What happens to the picture of a window on this computer
 *  (AIPlaysAll_WindowVideo.h) before a program sees it:
 *
 *    - the title bar and the borders go;
 *    - the black bars go that a 16:9 game has in a window of another shape
 *      (Remote Play on a wide or a 16:10 screen);
 *    - what is left goes on a canvas of 1920x1080 or 1280x720, as large as it
 *      fits, as a capture card would give it.
 *
 *  And how the window that was chosen is found again by its title, and when a
 *  window that stands still is asked to draw itself. Nothing here touches a
 *  window or Qt Multimedia, so all of it is in the tests.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_WindowPicture_H
#define PokemonAutomation_AIPlaysAll_WindowPicture_H

#include <stddef.h>
#include <stdint.h>
#include <optional>
#include <QString>
#include <QStringList>
#include "Common/Cpp/Time.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"

namespace PokemonAutomation{
    class UnitTestDatabase;
namespace AIPlaysAll{


//  A title without what changes while the window stays the same: digits (a
//  counter of frames per second), capitals and double spaces.
QString window_title_key(const QString& title);

//  Which of "titles" is the window "wanted": the first with that title, or else
//  the only one with the same key. -1: it is not there. Never a guess at another
//  window: the picture may go to a stream.
int find_window_title(const QStringList& titles, const QString& wanted);


//  A part of a picture, in pixels.
struct PictureBox{
    int x = 0;
    int y = 0;
    int width = 0;
    int height = 0;

    bool operator==(const PictureBox& other) const = default;
    bool empty() const{ return width <= 0 || height <= 0; }
};

//  The order of the four bytes of a pixel. "A" is not looked at.
enum class PixelBytes{
    BGRA,
    RGBA,
    ARGB,
    ABGR,
};

//  A picture as it was handed over: it does not own its pixels.
struct RawPicture{
    const uint8_t* data = nullptr;
    size_t bytes_per_row = 0;
    int width = 0;
    int height = 0;
    PixelBytes bytes = PixelBytes::BGRA;

    //  The pixel as 0xffRRGGBB.
    uint32_t pixel(int x, int y) const;
};


//  16:9, or so close to it that the difference is not seen (1.5%).
bool is_16_9(int width, int height);
//  The largest part of "box" that is 16:9, in the middle of it.
PictureBox middle_16_9(const PictureBox& box);


//  Looks now and then whether what is left and right of (or above and below)
//  the 16:9 middle of a window is black. A dark moment in a game is no black
//  bar, and a message over a bar is no other game: so it takes a while before
//  the part that is shown changes. The first picture with something on it is
//  believed at once.
class BlackBars{
public:
    static constexpr std::chrono::milliseconds LOOK_EVERY{200};
    static constexpr std::chrono::milliseconds BARS_AFTER{3000};
    static constexpr std::chrono::milliseconds NO_BARS_AFTER{1000};

    //  The part of "window" (a part of "picture") that is the game.
    PictureBox look(const RawPicture& picture, const PictureBox& window, WallClock now);

private:
    //  true: black bars. nullopt: nothing to go by (a black picture).
    static std::optional<bool> has_bars(
        const RawPicture& picture, const PictureBox& window, const PictureBox& middle
    );

    PictureBox m_window;
    bool m_decided = false;
    bool m_bars = false;
    WallClock m_next_look = WallClock::min();
    //  Since when it looks different from "m_bars".
    std::optional<WallClock> m_other_since;
};


//  When to ask a window to draw itself once more. Windows 11 from version 24H2
//  on gives one picture of a window that stands still, and Qt throws away the
//  first picture that has another size than the one before it, or than the
//  window with its unseen borders (QTBUG-135601). There would be no picture of
//  such a window, or the one from before it changed its size, until something
//  moves in it. (Qt 6.12 keeps the very first picture, so only the one after
//  another size is left.)
class StillWindow{
public:
    static constexpr std::chrono::milliseconds ASK_EVERY{500};
    //  That many times. After that it is only asked now and then, and only when
    //  there is no picture at all.
    static constexpr int ASK_TIMES = 6;
    static constexpr std::chrono::milliseconds ASK_LATER{5000};

    //  A new picture is wanted, whatever there was: the window was just found,
    //  or it was minimized.
    void want_picture();
    //  A picture came.
    void picture_came(int width, int height);

    //  Look at the window: it has this size now (0: not known). true: ask it.
    bool look(int width, int height, WallClock now);

private:
    bool m_wanted = false;
    //  Of the last picture.
    int m_width = 0;
    int m_height = 0;
    //  What it is asked for now. "m_next" is empty: nothing.
    std::optional<WallClock> m_next;
    int m_asked = 0;
    int m_asked_width = 0;
    int m_asked_height = 0;
};


//  Where a part of this size goes on a canvas: as large as it fits, in the
//  middle. A part of (about) the shape of the canvas fills it.
PictureBox place_on_canvas(const PictureBox& part, int canvas_width, int canvas_height);

//  "part" of "picture" on a canvas of this size, there, black around it.
ImageRGB32 put_on_canvas(
    const RawPicture& picture, const PictureBox& part,
    size_t canvas_width, size_t canvas_height
);


void add_tests_WindowPicture(UnitTestDatabase& database);


}
}
#endif
