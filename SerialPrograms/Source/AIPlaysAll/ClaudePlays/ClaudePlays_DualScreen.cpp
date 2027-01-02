/*  AIPlaysAll AI Plays: a game with two screens in a window
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <utility>
#include <QByteArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPainter>
#include "Common/Cpp/Exceptions.h"
#include "CommonFramework/ImageTypes/ImageRGB32_Qt.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "ClaudePlays_DualScreen.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace ClaudePlays{

using Box = AIPlaysAll::PictureBox;
using std::chrono::milliseconds;


//  ---- Where the two screens are

ScreenPair fit_screens(const Box& window, double strip, bool beside, bool touch_first){
    ScreenPair pair;
    const double height = window.height - strip;
    if (window.empty() || strip < 0 || height < 8){
        return pair;
    }
    const double all_width = beside ? 2 * DS_WIDTH : DS_WIDTH;
    const double all_height = beside ? DS_HEIGHT : 2 * DS_HEIGHT;
    const double scale = std::min(window.width / all_width, height / all_height);
    const double left = window.x + (window.width - scale * all_width) / 2;
    const double top = window.y + strip + (height - scale * all_height) / 2;
    const auto box = [&](int column, int row){
        const int x0 = (int)std::lround(left + scale * DS_WIDTH * column);
        const int y0 = (int)std::lround(top + scale * DS_HEIGHT * row);
        const int x1 = (int)std::lround(left + scale * DS_WIDTH * (column + 1));
        const int y1 = (int)std::lround(top + scale * DS_HEIGHT * (row + 1));
        return Box{x0, y0, x1 - x0, y1 - y0};
    };
    const Box first = box(0, 0);
    const Box second = beside ? box(1, 0) : box(0, 1);
    pair.top = touch_first ? second : first;
    pair.touch = touch_first ? first : second;
    return pair;
}

namespace{

//  What is around the screens. (A video input keeps it black; the edge of what is
//  next to it is a little lighter where the window was made larger or smaller.)
bool is_black(uint32_t pixel){
    return ((pixel >> 16) & 0xff) <= 24 && ((pixel >> 8) & 0xff) <= 24 && (pixel & 0xff) <= 24;
}
bool black_at(const ImageViewRGB32& canvas, double x, double y){
    const int column = std::clamp((int)x, 0, (int)canvas.width() - 1);
    const int row = std::clamp((int)y, 0, (int)canvas.height() - 1);
    return is_black(canvas.pixel((size_t)column, (size_t)row));
}

//  The words of a menu bar stand on the left. (Only the very edge: the black next to
//  the screens can be a few pixels wide.)
bool right_is_black(const ImageViewRGB32& canvas, const Box& window, double y){
    const double edge = window.x + window.width;
    return black_at(canvas, edge - 3, y) && black_at(canvas, edge - 4, y);
}
bool bottom_is_black(const ImageViewRGB32& canvas, const Box& window){
    for (double part = 0.03; part < 1; part += 0.0588){
        for (int up : {2, 3}){
            if (!black_at(canvas, window.x + part * window.width, window.y + window.height - 1 - up)){
                return false;
            }
        }
    }
    return true;
}

//  How high the strip above the black is. 0: the window begins with black. -1: no
//  black under it.
double strip_over_black(const ImageViewRGB32& canvas, const Box& window){
    const int last = (int)(0.22 * window.height);
    int black = 0;
    for (int y = 1; y <= last; y++){
        black = right_is_black(canvas, window, window.y + y) ? black + 1 : 0;
        if (black == 3){
            return y == 3 ? 0 : y - 2;
        }
    }
    return -1;
}

//  The part of the canvas that is the window, by the picture alone (Linux and
//  macOS do not tell): its menu bar is lit over its whole width. Without one the
//  whole canvas will do: the screens are in the middle of both.
Box window_on_canvas(const ImageViewRGB32& canvas){
    const int width = (int)canvas.width();
    const int height = (int)canvas.height();
    const auto lit_row = [&](int y, int& first, int& last){
        first = -1;
        last = -1;
        int lit = 0;
        for (int x = 0; x < width; x++){
            if (!black_at(canvas, x, y)){
                first = first < 0 ? x : first;
                last = x;
                lit++;
            }
        }
        return first >= 0 && lit >= 0.8 * (last - first + 1);
    };
    int first = 0;
    int last = 0;
    if (lit_row(2, first, last) && last - first > width / 8 && std::abs(first - (width - 1 - last)) <= 0.02 * width){
        return Box{first, 0, last - first + 1, height};
    }
    //  A wide window has black above and below it.
    for (int y = 3; y < height / 3; y++){
        if (!black_at(canvas, width - 3, y)){
            if (lit_row(y + 2, first, last) && last - first > 0.97 * width){
                return Box{0, y, width, height - 2 * y};
            }
            break;
        }
    }
    return Box{0, 0, width, height};
}

struct Fit{
    //  The window is as large as the screens and a strip need.
    bool exact = false;
    ScreenPair screens;
};
Fit fit_window(const ImageViewRGB32& canvas, const Box& window, bool beside, bool touch_first){
    const double needed = (double)window.width * (beside ? DS_HEIGHT / 2 : 2 * DS_HEIGHT) / DS_WIDTH;
    const double over = window.height - needed;
    const double seen = strip_over_black(canvas, window);
    Fit fit;
    double strip = seen > 0 ? seen : 0;
    //  (A menu bar is higher next to a small window, or on a screen with large
    //  letters.)
    if (over >= -0.012 * window.height && over <= (beside ? 0.22 : 0.14) * window.height){
        fit.exact = true;
        //  Unless it is a little larger than that, and has black above and below.
        const bool less = seen >= 0 && seen < over - 0.01 * window.height && bottom_is_black(canvas, window);
        strip = less ? seen : std::max(over, 0.0);
    }
    fit.screens = fit_screens(window, strip, beside, touch_first);
    return fit;
}

bool contains(const Box& box, double x, double y){
    return x >= box.x && x < box.x + box.width && y >= box.y && y < box.y + box.height;
}
bool contains(const ScreenPair& pair, double x, double y){
    return contains(pair.top, x, y) || contains(pair.touch, x, y);
}
//  How much is lit of what is in "pair" and not in "other", 0 to 1.
double lit_outside(const ImageViewRGB32& canvas, const Box& window, const ScreenPair& pair, const ScreenPair& other){
    int lit = 0;
    int all = 0;
    for (double down = 0.01; down < 1; down += 0.02){
        for (double across = 0.01; across < 1; across += 0.02){
            const double x = window.x + across * window.width;
            const double y = window.y + down * window.height;
            if (contains(pair, x, y) && !contains(other, x, y)){
                all++;
                lit += black_at(canvas, x, y) ? 0 : 1;
            }
        }
    }
    return all == 0 ? 0 : (double)lit / all;
}

}   //  namespace

ScreenPair find_screens(
    const ImageViewRGB32& canvas, const Box& given, ScreensLayout layout,
    const std::optional<ScreenPair>& before
){
    if (!canvas || canvas.width() < 64 || canvas.height() < 64){
        return ScreenPair();
    }
    const Box window = given.empty() ? window_on_canvas(canvas) : given;
    const bool touch_first = layout == ScreensLayout::TOUCH_ABOVE || layout == ScreensLayout::TOUCH_LEFT;
    const bool can_above = layout != ScreensLayout::TOP_LEFT && layout != ScreensLayout::TOUCH_LEFT;
    const bool can_beside = layout != ScreensLayout::TOP_ABOVE && layout != ScreensLayout::TOUCH_ABOVE;

    const Fit above = fit_window(canvas, window, false, touch_first);
    const Fit beside = fit_window(canvas, window, true, touch_first);
    if (!can_beside || (can_above && above.exact)){
        return above.screens;
    }
    if (!can_above || beside.exact){
        return beside.screens;
    }
    //  A window of another shape (made larger, or the whole screen): something is
    //  lit where only one of the two has a screen.
    const double lit_beside = lit_outside(canvas, window, beside.screens, above.screens);
    const double lit_above = lit_outside(canvas, window, above.screens, beside.screens);
    constexpr double LIT = 0.02;
    if (lit_beside > LIT || lit_above > LIT){
        return lit_beside > lit_above ? beside.screens : above.screens;
    }
    return before && before->beside() ? beside.screens : above.screens;
}


//  ---- The picture for the AI

QImage both_ds_screens(const ImageViewRGB32& canvas, const ScreenPair& screens){
    QImage both(BOTH_WIDTH, BOTH_HEIGHT, QImage::Format_RGB32);
    both.fill(Qt::black);
    if (!canvas || screens.empty()){
        return both;
    }
    const QImage picture = to_QImage_ref(canvas);
    QPainter painter(&both);
    painter.setRenderHint(QPainter::SmoothPixmapTransform, true);
    const auto draw = [&](const Box& box, int y){
        //  Smaller in steps that leave no pixel out.
        const QImage screen = picture.copy(box.x, box.y, box.width, box.height)
            .scaled(BOTH_WIDTH, BOTH_HEIGHT / 2, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
        painter.drawImage(0, y, screen);
    };
    draw(screens.top, 0);
    draw(screens.touch, BOTH_HEIGHT / 2);
    painter.end();
    return both;
}

std::optional<DsPoint> point_on_touch_screen(double x, double y, int width, int height, bool touch_screen_only){
    if (width <= 0 || height <= 0){
        return std::nullopt;
    }
    const double rows = touch_screen_only ? DS_HEIGHT : 2 * DS_HEIGHT;
    DsPoint point;
    point.x = (x + 0.5) * DS_WIDTH / width;
    point.y = (y + 0.5) * rows / height - (rows - DS_HEIGHT);
    //  (A point on the very edge is meant to be on it. False for no number too.)
    constexpr double EDGE = 2;
    if (!(point.x >= -EDGE && point.x < DS_WIDTH + EDGE && point.y >= -EDGE && point.y < DS_HEIGHT + EDGE)){
        return std::nullopt;
    }
    point.x = std::clamp(point.x, 0.5, DS_WIDTH - 0.5);
    point.y = std::clamp(point.y, 0.5, DS_HEIGHT - 0.5);
    return point;
}


//  ---- The console

DualScreenConsole::DualScreenConsole(PlayConsole& pad, std::string title, ScreensLayout layout, TouchDesktop& desktop)
    : m_pad(pad)
    , m_title(std::move(title))
    , m_layout(layout)
    , m_desktop(desktop)
{}

std::string DualScreenConsole::why_no_touch() const{
    if (m_title.empty()){
        return "The picture does not come from a window of this computer, so there is nothing to touch.";
    }
    return m_desktop.why_not();
}

void DualScreenConsole::show_both(const ImageViewRGB32& canvas, const std::function<void(const ImageViewRGB32&)>& use){
    const int width = (int)canvas.width();
    const int height = (int)canvas.height();

    //  Where the window is on the canvas, by its size now.
    Box inside;
    if (why_no_touch().empty()){
        std::optional<WindowPlace> place = m_window == nullptr ? std::nullopt : m_desktop.place(m_window);
        if (!place){
            m_window = find_titled_window(m_desktop, m_title);
            place = m_window == nullptr ? std::nullopt : m_desktop.place(m_window);
        }
        if (place){
            inside = window_inside(*place);
        }
    }
    if (width != m_canvas_width || height != m_canvas_height || inside.width != m_part.width || inside.height != m_part.height){
        m_screens.reset();
    }
    m_canvas_width = width;
    m_canvas_height = height;
    m_part = inside;

    const Box window = inside.empty() ? Box() : place_on_canvas(inside.width, inside.height, width, height);
    const ScreenPair screens = find_screens(canvas, window, m_layout, m_screens);
    if (screens.empty()){
        use(canvas);
        return;
    }
    if (!m_screens || !(*m_screens == screens)){
        m_screens = screens;
        if (m_found){
            m_found(screens, width, height);
        }
    }
    const ImageRGB32 both = QImage_to_ImageRGB32(both_ds_screens(canvas, screens));
    use(both);
}
bool DualScreenConsole::screen(const std::function<void(const ImageViewRGB32&)>& use){
    return m_pad.screen([&](const ImageViewRGB32& canvas){ show_both(canvas, use); });
}
bool DualScreenConsole::screen_now(const std::function<void(const ImageViewRGB32&)>& use){
    return m_pad.screen_now([&](const ImageViewRGB32& canvas){ show_both(canvas, use); });
}

TouchEnd DualScreenConsole::touch(DsPoint from, DsPoint to, milliseconds duration){
    if (!why_no_touch().empty()){
        return TouchEnd::NOT_ON_THIS_SYSTEM;
    }
    //  What was pressed before is done first.
    m_pad.settle();
    if (!m_screens){
        screen([](const ImageViewRGB32&){});
        if (!m_screens){
            return TouchEnd::NO_WINDOW;
        }
    }
    const Box touch_screen = m_screens->touch;
    const Box part = m_part;
    const int width = m_canvas_width;
    const int height = m_canvas_height;

    WindowTouch touch;
    touch.title = m_title;
    touch.duration = duration;
    touch.path = [=](const Box& inside){
        //  Made larger or smaller since the picture: the screens are elsewhere now.
        if (inside.width != part.width || inside.height != part.height){
            return std::vector<ScreenPoint>();
        }
        const auto on_screen = [&](DsPoint point){
            return canvas_to_screen(
                inside, width, height,
                touch_screen.x + point.x * touch_screen.width / DS_WIDTH,
                touch_screen.y + point.y * touch_screen.height / DS_HEIGHT
            );
        };
        const std::optional<ScreenPoint> first = on_screen(from);
        const std::optional<ScreenPoint> last = on_screen(to);
        if (!first || !last){
            return std::vector<ScreenPoint>();
        }
        return line_points(*first, *last, 60);
    };
    return touch_window(m_desktop, touch, [&](milliseconds time){ m_pad.let_pass(time); });
}


//  ---- For the AI

namespace{

class TouchExpert : public GameExpert{
public:
    TouchExpert(DualScreenConsole& console, const AnyGameOptions& options)
        : m_console(console)
        , m_width(options.picture_width)
        , m_height(options.picture_height)
        , m_part_width(std::min(2 * options.picture_width, BOTH_WIDTH))
        , m_part_height(std::min(2 * options.picture_width, BOTH_WIDTH) * DS_HEIGHT / DS_WIDTH)
    {}

    virtual std::string name() const override{
        return m_console.why_no_touch().empty()
            ? "the two screens of a Nintendo DS, with the touch screen"
            : "the two screens of a Nintendo DS, without touching";
    }
    virtual std::string instructions() const override{
        std::string text =
            "- The pictures show both screens of the Nintendo DS, one above the other: the upper half is the top "
            "screen, the lower half is the touch screen. The part \"top\" is the top screen, and \"bottom\" the touch "
            "screen. (In the user's window they can stand another way: the program puts them like this.)\n";
        const std::string why_not = m_console.why_no_touch();
        if (why_not.empty()){
            text +=
                "- The tool \"touch\" presses the touch screen with the mouse, and draws a line on it. In many games the "
                "buttons do the same (the d-pad moves a cursor in a menu of the touch screen, A picks): use the "
                "buttons where they work, and touch where the game wants the pen.";
        }else{
            text +=
                "- The touch screen cannot be touched in this session (" + why_not + ") Use the buttons: in many "
                "games they work in the menus of the touch screen too. If the goal needs a touch, say so and call done.";
        }
        return text;
    }
    virtual std::vector<PlayTool> tools() const override{
        if (!m_console.why_no_touch().empty()){
            return {};
        }
        const std::string full = std::to_string(m_width) + " x " + std::to_string(m_height);
        const std::string half = std::to_string(m_height / 2);
        const std::string bottom = std::to_string(m_part_width) + " x " + std::to_string(m_part_height);
        PlayTool touch;
        touch.name = "touch";
        touch.description =
            "Presses the touch screen at a point and lets go. x and y are pixels from the top left of a picture that "
            "\"look\" sends: of the whole one (" + full + ": the touch screen is its lower half, y from " + half +
            " on), or with \"area\":\"bottom\" of the picture of the touch screen alone (" + bottom + "). With to_x and "
            "to_y it goes there while it holds: to draw, to drag or to slide. Hit the middle of a button, not its edge.";
        touch.input_schema =
            "{\"type\":\"object\",\"properties\":{"
            "\"x\":{\"type\":\"integer\",\"description\":\"From the left.\"},"
            "\"y\":{\"type\":\"integer\",\"description\":\"From the top.\"},"
            "\"to_x\":{\"type\":\"integer\",\"description\":\"Where the line ends (with to_y).\"},"
            "\"to_y\":{\"type\":\"integer\"},"
            "\"ms\":{\"type\":\"integer\",\"minimum\":50,\"maximum\":5000,\"description\":\"How long it holds: 120 when "
            "left out, 500 for a line.\"},"
            "\"area\":{\"type\":\"string\",\"enum\":[\"full\",\"bottom\"],\"description\":\"The picture that x and y "
            "are of: \\\"full\\\" when left out.\"},"
            "\"look\":{\"type\":\"string\",\"enum\":[\"full\",\"top\",\"bottom\"],\"description\":\"A picture of this part "
            "comes back with the result.\"},"
            "\"read\":{\"type\":\"string\",\"enum\":[\"full\",\"top\",\"bottom\"],\"description\":\"The text the program "
            "reads in this part comes back with the result.\"}"
            "},\"required\":[\"x\",\"y\"]}";
        return {std::move(touch)};
    }
    //  (The picture says it all.)
    virtual std::string sees() override{
        return "";
    }

    virtual PlayResult run(const PlayCall& call, PlayConsole&) override{
        PlayResult result;
        const QJsonObject input = QJsonDocument::fromJson(QByteArray::fromStdString(call.input)).object();
        const auto error = [&](std::string text){
            result.is_error = true;
            result.text = std::move(text);
            return result;
        };
        if (!input.value("x").isDouble() || !input.value("y").isDouble()){
            return error("touch needs x and y, as numbers. Nothing was touched.");
        }
        if (input.value("to_x").isDouble() != input.value("to_y").isDouble()){
            return error("A line needs both to_x and to_y. Nothing was touched.");
        }
        const std::string area = input.value("area").toString("full").toStdString();
        if (area != "full" && area != "bottom"){
            return error("\"area\" is \"full\" or \"bottom\". Nothing was touched.");
        }
        const bool alone = area == "bottom";
        const int width = alone ? m_part_width : m_width;
        const int height = alone ? m_part_height : m_height;

        const bool line = input.value("to_x").isDouble();
        const double x = input.value("x").toDouble();
        const double y = input.value("y").toDouble();
        const double to_x = input.value("to_x").toDouble(x);
        const double to_y = input.value("to_y").toDouble(y);
        const std::optional<DsPoint> from = point_on_touch_screen(x, y, width, height, alone);
        const std::optional<DsPoint> to = point_on_touch_screen(to_x, to_y, width, height, alone);
        if (!from || !to){
            return error(
                "That point is not on the touch screen. In a picture of \"" + area + "\" (" + std::to_string(width) + " x " +
                std::to_string(height) + ") it is from y = " + std::to_string(alone ? 0 : height / 2) + " to " +
                std::to_string(height - 1) + ". Nothing was touched."
            );
        }
        const int ms = std::clamp(
            input.value("ms").toInt(line ? 500 : 120), (int)TOUCH_AT_LEAST.count(), (int)TOUCH_AT_MOST.count()
        );
        const TouchEnd end = m_console.touch(*from, *to, milliseconds(ms));
        if (end != TouchEnd::DONE){
            return error(touch_end_text(end));
        }
        const auto words = [](double first, double second){
            return "(" + std::to_string((int)std::lround(first)) + ", " + std::to_string((int)std::lround(second)) + ")";
        };
        result.text = line
            ? "Drew a line from " + words(x, y) + " to " + words(to_x, to_y) + " in " + std::to_string(ms) + " ms."
            : "Touched " + words(x, y) + " for " + std::to_string(ms) + " ms.";
        return result;
    }

private:
    DualScreenConsole& m_console;
    //  Of a picture of both screens, and of one of the touch screen alone, as
    //  AnyGame sends them (at twice the detail, but not larger than they are).
    const int m_width;
    const int m_height;
    const int m_part_width;
    const int m_part_height;
};

}   //  namespace

std::unique_ptr<GameExpert> make_touch_expert(DualScreenConsole& console, const AnyGameOptions& options){
    return std::make_unique<TouchExpert>(console, options);
}


std::string dual_screen_setup_text(){
    return
        "<b>Experimental:</b> tested with drawn windows and a made-up emulator only. Watch it, and make a save of your "
        "own first: what the AI does in a game can be final.<br>"
        "<b>What it does:</b> your own game runs in your own DS emulator on this computer, such as melonDS or DeSmuME "
        "(none is built in). An AI looks at its window, presses the buttons on a virtual controller, and touches the "
        "lower screen with the mouse, toward the goal below.<br>"
        "<b>1. The window:</b> start the game in the emulator, with both screens as large as each other and no gap "
        "between them (in melonDS under View: Screen sizing \"Even\", Screen gap 0). Then pick \"A window on this "
        "computer\" under Video Input, and the window of the emulator. Do not minimize it.<br>"
        "<b>2. The controller:</b> pick PC: Virtual Controller. It needs the free program VIIPER: the setup shows how, "
        "for the console \"Steam Deck and PC\".<br>"
        "<b>3. The buttons:</b> run \"Set the Emulator's Buttons\" of this list once. It presses them one after the "
        "other, for you to assign them (in melonDS: Config, Input and hotkeys). Let the emulator go on, and take the "
        "controller, while another window is in front.<br>"
        "<b>4. An AI:</b> connect it in the panel \"AI Assistant\" (find it with \"Say what you want\"), or let another AI "
        "program of your own play (see \"Who plays\"). The pictures go to the AI that you chose, and its service bills "
        "you for each request.<br>"
        "<b>The mouse:</b> a touch takes the mouse of this computer for a moment and puts it back. It waits until you "
        "do not move it, and lets go when you do. On Windows only: on Linux and macOS the AI has the buttons and no "
        "touch.<br>"
        "The program frames the two screens it found on the video. When that is wrong, say how they stand under "
        "\"Screens in the window\".";
}



}
}
}
