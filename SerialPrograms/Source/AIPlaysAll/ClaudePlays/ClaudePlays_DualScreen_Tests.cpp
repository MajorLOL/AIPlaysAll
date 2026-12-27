/*  AIPlaysAll AI Plays: tests of a game with two screens in a window
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  With windows that are drawn here, as an emulator would (a menu bar, two
 *  screens, black around them), and a made-up desktop with a mouse. No emulator
 *  and no game is needed.
 *
 */

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <format>
#include <string>
#include <vector>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "AIPlaysAll/AIPlaysAll_WindowPicture.h"
#include "ClaudePlays_DualScreen.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace ClaudePlays{

namespace{

using Box = AIPlaysAll::PictureBox;
using std::chrono::milliseconds;


enum class Scene{
    COLORS,     //  blocks of color, another for each screen
    TOP_BLACK,
    ALL_BLACK,
    WHITE,
    BAR,        //  a flat bar over the top of a dark top screen
};
const char* scene_name(Scene scene){
    switch (scene){
    case Scene::COLORS:     return "colors";
    case Scene::TOP_BLACK:  return "a black top screen";
    case Scene::ALL_BLACK:  return "two black screens";
    case Scene::WHITE:      return "two white screens";
    case Scene::BAR:        return "a bar on a dark screen";
    }
    return "";
}

struct TestWindow{
    int width;
    int height;
    int strip;
    uint32_t strip_color;
    bool beside;
    bool touch_first;
};

//  What an emulator does with this window. The screens are where it says, in
//  pixels of the window, and "pixels" is what it draws.
struct DrawnWindow{
    double scale = 1;
    double left = 0;
    double top = 0;
    std::vector<uint32_t> pixels;
};
DrawnWindow draw_window(const TestWindow& window, Scene scene){
    DrawnWindow drawn;
    const int columns = window.beside ? 2 * DS_WIDTH : DS_WIDTH;
    const int rows = window.beside ? DS_HEIGHT : 2 * DS_HEIGHT;
    drawn.scale = std::min((double)window.width / columns, (double)(window.height - window.strip) / rows);
    drawn.left = (window.width - drawn.scale * columns) / 2;
    drawn.top = window.strip + (window.height - window.strip - drawn.scale * rows) / 2;
    drawn.pixels.assign((size_t)window.width * (size_t)window.height, 0xff000000);
    for (int y = 0; y < window.height; y++){
        for (int x = 0; x < window.width; x++){
            uint32_t& pixel = drawn.pixels[(size_t)y * (size_t)window.width + (size_t)x];
            if (y < window.strip){
                //  Its words, on the left.
                const bool word = x > 6 && x < std::min(200, window.width * 8 / 10) && y > window.strip / 3 && y < window.strip * 2 / 3 && x % 7 < 3;
                pixel = word ? 0xff808080 : window.strip_color;
                continue;
            }
            const double column = (x + 0.5 - drawn.left) / drawn.scale;
            const double row = (y + 0.5 - drawn.top) / drawn.scale;
            if (column < 0 || column >= columns || row < 0 || row >= rows){
                continue;
            }
            const bool second = window.beside ? column >= DS_WIDTH : row >= DS_HEIGHT;
            const bool touch = second != window.touch_first;
            const int own_x = (int)column % DS_WIDTH;
            const int own_y = (int)row % DS_HEIGHT;
            switch (scene){
            case Scene::COLORS:
                pixel = (own_x / 32 + own_y / 32) % 4 == 0 ? 0xff101010 : touch ? 0xffd04030 : 0xff3060d0;
                break;
            case Scene::TOP_BLACK:
                pixel = touch ? 0xffd04030 : 0xff000000;
                break;
            case Scene::ALL_BLACK:
                break;
            case Scene::WHITE:
                pixel = 0xffffffff;
                break;
            case Scene::BAR:
                pixel = touch ? 0xffd04030 : own_y < 20 ? 0xff50a0c0 : 0xff080808;
                break;
            }
        }
    }
    return drawn;
}
ImageRGB32 canvas_of(const TestWindow& window, const DrawnWindow& drawn, int width, int height){
    RawPicture raw;
    raw.data = (const uint8_t*)drawn.pixels.data();
    raw.bytes_per_row = (size_t)window.width * 4;
    raw.width = window.width;
    raw.height = window.height;
    return put_on_canvas(raw, {0, 0, window.width, window.height}, (size_t)width, (size_t)height);
}

//  Where the screens really are on the canvas.
ScreenPair truth(const TestWindow& window, const DrawnWindow& drawn, int width, int height){
    const Box on = place_on_canvas(window.width, window.height, width, height);
    const double grow_x = (double)on.width / window.width;
    const double grow_y = (double)on.height / window.height;
    const auto box = [&](bool second){
        const double x = drawn.left + (second && window.beside ? drawn.scale * DS_WIDTH : 0);
        const double y = drawn.top + (second && !window.beside ? drawn.scale * DS_HEIGHT : 0);
        return Box{
            (int)std::lround(on.x + grow_x * x), (int)std::lround(on.y + grow_y * y),
            (int)std::lround(grow_x * drawn.scale * DS_WIDTH), (int)std::lround(grow_y * drawn.scale * DS_HEIGHT)
        };
    };
    ScreenPair pair;
    pair.top = box(window.touch_first);
    pair.touch = box(!window.touch_first);
    return pair;
}
//  How far off, in pixels of a DS.
double off_by(const Box& found, const Box& wanted){
    if (found.empty() || wanted.empty()){
        return 1000;
    }
    const double scale = (double)wanted.width / DS_WIDTH;
    return std::max({
        std::abs(found.x - wanted.x), std::abs(found.y - wanted.y),
        std::abs(found.x + found.width - wanted.x - wanted.width), std::abs(found.y + found.height - wanted.y - wanted.height)
    }) / scale;
}
std::string box_text(const Box& box){
    return std::format("{} x {} at ({}, {})", box.width, box.height, box.x, box.y);
}


class Test_FindScreens : public UnitTest{
public:
    Test_FindScreens()
        : UnitTest("AIPlaysAll::DualScreen - the screens in a window")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        constexpr uint32_t LIGHT = 0xfff0f0f0;
        constexpr uint32_t WHITE = 0xffffffff;
        constexpr uint32_t DARK = 0xff2c2c2c;
        const std::vector<TestWindow> windows{
            //  As large as the emulator opens it, and larger.
            {256, 406, 22, LIGHT, false, false},
            {512, 790, 22, WHITE, false, false},
            {768, 1174, 22, DARK, false, false},
            //  Large letters; a bar with pictures.
            {256, 417, 33, LIGHT, false, false},
            {512, 812, 44, DARK, false, false},
            {256, 412, 28, LIGHT, false, false},
            //  A window of another shape: black beside, or above and below.
            {300, 440, 22, LIGHT, false, false},
            {256, 440, 22, LIGHT, false, false},
            {512, 850, 22, DARK, false, false},
            {900, 700, 22, WHITE, false, false},
            {1920, 1017, 22, LIGHT, false, false},
            {2560, 1377, 33, DARK, false, false},
            //  The whole screen.
            {1920, 1080, 0, LIGHT, false, false},
            {2560, 1440, 0, LIGHT, false, false},
            {512, 768, 0, LIGHT, false, false},
            //  Side by side.
            {512, 214, 22, LIGHT, true, false},
            {1024, 406, 22, DARK, true, false},
            {512, 236, 44, LIGHT, true, false},
            {1920, 1017, 22, WHITE, true, false},
            {1100, 600, 22, LIGHT, true, false},
            {1920, 1080, 0, LIGHT, true, false},
            //  The other way round.
            {256, 406, 22, LIGHT, false, true},
            {1920, 1017, 22, DARK, false, true},
            {512, 214, 22, LIGHT, true, true},
            {1920, 1080, 0, LIGHT, true, true},
        };
        for (const TestWindow& window : windows){
            const ScreensLayout choice = window.beside
                ? window.touch_first ? ScreensLayout::TOUCH_LEFT : ScreensLayout::TOP_LEFT
                : window.touch_first ? ScreensLayout::TOUCH_ABOVE : ScreensLayout::TOP_ABOVE;
            for (int canvas_height : {720, 1080}){
                const int canvas_width = canvas_height * 16 / 9;
                std::optional<ScreenPair> before;
                for (Scene scene : {Scene::COLORS, Scene::TOP_BLACK, Scene::ALL_BLACK, Scene::WHITE, Scene::BAR}){
                    const DrawnWindow drawn = draw_window(window, scene);
                    const ImageRGB32 canvas = canvas_of(window, drawn, canvas_width, canvas_height);
                    const ScreenPair wanted = truth(window, drawn, canvas_width, canvas_height);
                    const Box place = place_on_canvas(window.width, window.height, canvas_width, canvas_height);
                    const auto check = [&](const Box& given, ScreensLayout layout, const char* how) -> std::string{
                        const ScreenPair found = find_screens(canvas, given, layout, before);
                        const double off = std::max(off_by(found.top, wanted.top), off_by(found.touch, wanted.touch));
                        if (off <= 2.5){
                            return "";
                        }
                        return std::format(
                            "a window of {} x {} with a bar of {} ({}) at {} lines, {}: the touch screen is {}, not {} (off by {:.1f})",
                            window.width, window.height, window.strip, scene_name(scene), canvas_height, how,
                            box_text(found.touch), box_text(wanted.touch), off
                        );
                    };
                    std::string error = check(place, choice, "as chosen");
                    if (error.empty() && !window.touch_first){
                        error = check(place, ScreensLayout::AUTO, "found by itself");
                    }
                    //  Where the system does not say how large the window is.
                    if (error.empty() && scene == Scene::COLORS){
                        error = check(Box(), choice, "without the size of the window");
                    }
                    if (!error.empty()){
                        return error;
                    }
                    if (!before){
                        before = wanted;
                    }
                }
            }
        }
        //  Nothing to find.
        if (!find_screens(ImageRGB32(), Box(), ScreensLayout::AUTO, std::nullopt).empty()){
            return "screens in no picture";
        }
        return true;
    }
};

class Test_TouchPoints : public UnitTest{
public:
    Test_TouchPoints()
        : UnitTest("AIPlaysAll::DualScreen - points of the pictures")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        const auto near_to = [](const std::optional<DsPoint>& point, double x, double y){
            return point && std::fabs(point->x - x) <= 1 && std::fabs(point->y - y) <= 1;
        };
        if (!near_to(point_on_touch_screen(192, 432, 384, 576, false), 128, 96) ||
            !near_to(point_on_touch_screen(0, 288, 384, 576, false), 0, 0) ||
            !near_to(point_on_touch_screen(383, 575, 384, 576, false), 256, 192) ||
            !near_to(point_on_touch_screen(256, 192, 512, 384, true), 128, 96) ||
            !near_to(point_on_touch_screen(0, 0, 512, 384, true), 0, 0)
        ){
            return "a point of a picture is somewhere else on the touch screen";
        }
        if (point_on_touch_screen(192, 100, 384, 576, false) || point_on_touch_screen(500, 400, 384, 576, false) ||
            point_on_touch_screen(192, 700, 384, 576, false) || point_on_touch_screen(-20, 400, 384, 576, false) ||
            point_on_touch_screen(1, 1, 0, 0, false)
        ){
            return "a point that is not on the touch screen";
        }
        return true;
    }
};


//  A console whose picture is the canvas of a window.
class CanvasPad : public PlayConsole{
public:
    virtual const PadLayout& layout() const override{
        return nintendo_ds_layout();
    }
    virtual void hold(const PadInput& input, milliseconds) override{
        for (const std::string& button : input.buttons){
            held += button + " ";
        }
    }
    virtual void mash(const std::string&, milliseconds) override{}
    virtual void wait(milliseconds duration) override{
        passed += duration;
    }
    virtual bool screen(const std::function<void(const ImageViewRGB32&)>& use) override{
        use(canvas);
        return true;
    }
    virtual std::string read_text(const ImageViewRGB32&) override{
        return "FIGHT";
    }

    ImageRGB32 canvas;
    std::string held;
    milliseconds passed{0};
};

//  A desktop with that window, and a mouse.
class PenDesktop : public TouchDesktop{
public:
    virtual std::string why_not() const override{ return ""; }
    virtual std::vector<std::wstring> titles() override{ return {L"[60/60] Emulator"}; }
    virtual WindowHandle find(const std::wstring&) override{ return this; }
    virtual std::optional<WindowPlace> place(WindowHandle) override{ return window; }
    virtual bool is_at(WindowHandle, ScreenPoint) override{ return !covered; }
    virtual void bring_to_front(WindowHandle) override{}
    virtual void give_back_front() override{}
    virtual std::optional<ScreenPoint> mouse() override{ return at; }
    virtual bool button_held() override{ return false; }
    virtual void move(ScreenPoint point) override{ at = point; }
    virtual void press(ScreenPoint point) override{
        at = point;
        pressed.push_back(point);
    }
    virtual void release() override{ released.push_back(at); }

    WindowPlace window;
    bool covered = false;
    ScreenPoint at{5, 5};
    std::vector<ScreenPoint> pressed;
    std::vector<ScreenPoint> released;
};

class Test_DualConsole : public UnitTest{
public:
    Test_DualConsole()
        : UnitTest("AIPlaysAll::DualScreen - the console and its pen")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        for (const TestWindow& window : {
            TestWindow{256, 406, 22, 0xfff0f0f0, false, false},
            TestWindow{1920, 1017, 22, 0xff2c2c2c, false, false},
            TestWindow{1100, 600, 22, 0xfff0f0f0, true, false},
            TestWindow{512, 790, 22, 0xfff0f0f0, false, true},
        }){
            const std::string what = std::format("a window of {} x {}: ", window.width, window.height);
            const DrawnWindow drawn = draw_window(window, Scene::COLORS);
            CanvasPad pad;
            pad.canvas = canvas_of(window, drawn, 1280, 720);
            PenDesktop desktop;
            desktop.window = WindowPlace{false, -1500, 40, window.width + 16, window.height + 39, {8, 31, 8, 8}};
            DualScreenConsole console(
                pad, "[59/60] Emulator", window.touch_first ? ScreensLayout::TOUCH_ABOVE : ScreensLayout::AUTO, desktop
            );
            int found = 0;
            console.on_found([&](const ScreenPair&, int, int){ found++; });

            AnyGameOptions options;
            options.picture_width = 384;
            options.picture_height = 576;
            options.timing.press_ms = 60;
            AnyGame game(console, GameFacts(), options, make_touch_expert(console, options));

            //  Always the top screen above, whatever the window does.
            bool right = false;
            console.screen([&](const ImageViewRGB32& picture){
                right = picture.width() == (size_t)BOTH_WIDTH && picture.height() == (size_t)BOTH_HEIGHT &&
                    (picture.pixel(100, 30) & 0xff) > 0xb0 && ((picture.pixel(100, 414) >> 16) & 0xff) > 0xb0;
            });
            if (!right || found != 1){
                return what + "the picture of both screens is wrong";
            }
            bool has_touch = false;
            for (const PlayTool& tool : game.tools()){
                has_touch = has_touch || tool.name == "touch";
            }
            if (!has_touch || game.instructions().find("touch screen") == std::string::npos){
                return what + "the AI has no touch";
            }

            const auto call = [&](const char* input){
                PlayCall one;
                one.name = "touch";
                one.input = input;
                return game.run(one);
            };
            //  The pixel of the DS that a point of the screen is on.
            const auto ds_point = [&](ScreenPoint point){
                const double x = (point.x - (-1500 + 8) + 0.5 - drawn.left) / drawn.scale;
                const double y = (point.y - (40 + 31) + 0.5 - drawn.top) / drawn.scale;
                const bool second = !window.touch_first;
                return DsPoint{x - (second && window.beside ? DS_WIDTH : 0), y - (second && !window.beside ? DS_HEIGHT : 0)};
            };
            const auto is_at = [&](ScreenPoint point, double x, double y){
                const DsPoint on_ds = ds_point(point);
                return std::fabs(on_ds.x - x) <= 3 && std::fabs(on_ds.y - y) <= 3;
            };
            //  A point of the whole picture: (96, 288 + 72) is (64, 48) of the DS.
            PlayResult result = call(R"({"x":96,"y":360,"look":"bottom","read":"bottom"})");
            if (result.is_error || desktop.pressed.size() != 1 || !is_at(desktop.pressed[0], 64, 48) || result.image.empty() ||
                result.text.find("Touched (96, 360)") == std::string::npos || result.text.find("FIGHT") == std::string::npos
            ){
                return what + "a touch: " + result.text;
            }
            //  A line on the picture of the touch screen alone (512 x 384).
            result = call(R"({"x":40,"y":40,"to_x":400,"to_y":300,"ms":300,"area":"bottom"})");
            if (result.is_error || desktop.pressed.size() != 2 || !is_at(desktop.pressed[1], 20, 20) ||
                desktop.released.size() != 2 || !is_at(desktop.released[1], 200, 150) || !(desktop.at == ScreenPoint{5, 5})
            ){
                return what + "a line: " + result.text;
            }
            //  What cannot be touched.
            for (const char* wrong : {
                R"({"x":96,"y":100})", R"({"y":400})", R"({"x":96,"y":360,"to_x":3})", R"({"x":"left","y":3})", R"({"x":96,"y":360,"area":"top"})",
            }){
                result = call(wrong);
                if (!result.is_error || desktop.pressed.size() != 2){
                    return what + "touched with " + wrong;
                }
            }
            desktop.covered = true;
            result = call(R"({"x":96,"y":360})");
            if (!result.is_error || desktop.pressed.size() != 2 || result.text.find("in front of") == std::string::npos){
                return what + "a covered window: " + result.text;
            }
            desktop.covered = false;
        }

        //  Without a window: the buttons only.
        CanvasPad pad;
        pad.canvas = ImageRGB32(1280, 720);
        pad.canvas.fill(0xff3060d0);
        DualScreenConsole console(pad, "", ScreensLayout::AUTO);
        const std::unique_ptr<GameExpert> expert = make_touch_expert(console, AnyGameOptions());
        if (!expert->tools().empty() || expert->instructions().find("cannot be touched") == std::string::npos ||
            console.touch(DsPoint(), DsPoint(), milliseconds(100)) != TouchEnd::NOT_ON_THIS_SYSTEM
        ){
            return "a touch without a window";
        }
        PadInput input;
        input.buttons = {"X"};
        console.hold(input, milliseconds(100));
        if (pad.held != "X "){
            return "the buttons do not get to the controller";
        }
        return true;
    }
};


}   //  namespace

void add_tests_DualScreen(UnitTestDatabase& database){
    database.add<Test_FindScreens>();
    database.add<Test_TouchPoints>();
    database.add<Test_DualConsole>();
}



}
}
}
