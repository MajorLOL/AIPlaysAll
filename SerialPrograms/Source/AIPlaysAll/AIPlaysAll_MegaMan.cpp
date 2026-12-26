/*  AIPlaysAll Mega Man: what the programs of both series share
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <string>
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "CommonFramework/ImageTools/ImageStats.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "CommonFramework/Tools/VideoStream.h"
#include "CommonFramework/VideoPipeline/VideoOverlayScopes.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "AIPlaysAll_MegaMan.h"

namespace PokemonAutomation{
namespace AIPlaysAll{

using namespace NintendoSwitch;


namespace{

//  Not quite black and white: a capture card can give 16 to 235, and the
//  last steps of a fade count too, because the fade itself is short.
constexpr double BLACK_SUM = 110;
constexpr double WHITE_SUM = 640;
constexpr double PLAIN_STDDEV = 20;

//  A plain screen can be gone after a few pictures.
constexpr std::chrono::milliseconds LOOK_EVERY(16);
//  How long the picture may stay plain.
constexpr std::chrono::milliseconds MAX_PLAIN(10000);

}



PadPress pad_button(Button button, uint32_t hold_ms, uint32_t wait_ms){
    PadPress press;
    press.buttons = button;
    press.hold_ms = hold_ms;
    press.wait_ms = wait_ms;
    return press;
}
PadPress pad_dpad(DpadPosition dpad, uint32_t hold_ms, uint32_t wait_ms){
    PadPress press;
    press.dpad = dpad;
    press.hold_ms = hold_ms;
    press.wait_ms = wait_ms;
    return press;
}
PadPress pad_stick(int x, int y, uint32_t hold_ms, uint32_t wait_ms){
    PadPress press;
    press.stick_x = x;
    press.stick_y = y;
    press.hold_ms = hold_ms;
    press.wait_ms = wait_ms;
    return press;
}

PadPlan plan_mash(Button button, uint32_t duration_ms, uint32_t hold_ms, uint32_t wait_ms){
    const uint32_t each = std::max<uint32_t>(hold_ms + wait_ms, 1);
    const uint32_t count = std::max<uint32_t>(duration_ms / each, 1);
    return PadPlan(count, pad_button(button, hold_ms, wait_ms));
}

uint64_t plan_ms(const PadPlan& plan){
    uint64_t total = 0;
    for (const PadPress& press : plan){
        total += (uint64_t)press.hold_ms + press.wait_ms;
    }
    return total;
}

void press_plan(ProControllerContext& context, const PadPlan& plan){
    const JoystickPosition center{0, 0};
    for (const PadPress& press : plan){
        if (press.hold_ms > 0){
            pbf_controller_state(
                context, press.buttons, press.dpad,
                JoystickPosition((double)press.stick_x, (double)press.stick_y), center,
                Milliseconds(press.hold_ms)
            );
        }
        if (press.wait_ms > 0){
            pbf_wait(context, Milliseconds(press.wait_ms));
        }
    }
}



PlainScreen read_plain_screen(const ImageViewRGB32& screen, const ImageFloatBox& box){
    const ImageStats stats = image_stats(extract_box_reference(screen, box));
    if (stats.count == 0 || stats.stddev.sum() > PLAIN_STDDEV){
        return PlainScreen::NO;
    }
    const double sum = stats.average.sum();
    if (sum <= BLACK_SUM){
        return PlainScreen::BLACK;
    }
    if (sum >= WHITE_SUM){
        return PlainScreen::WHITE;
    }
    return PlainScreen::NO;
}

const ImageFloatBox& middle_of_the_screen(){
    static const ImageFloatBox BOX{0.35, 0.30, 0.30, 0.40};
    return BOX;
}


PlainScreenDetector::PlainScreenDetector(const ImageFloatBox& box, bool black, bool white)
    : m_box(box)
    , m_black(black)
    , m_white(white)
{}
void PlainScreenDetector::make_overlays(VideoOverlaySet& items) const{
    items.add(COLOR_RED, m_box);
}
bool PlainScreenDetector::detect(const ImageViewRGB32& screen){
    const PlainScreen plain = read_plain_screen(screen, m_box);
    return (m_black && plain == PlainScreen::BLACK) || (m_white && plain == PlainScreen::WHITE);
}


bool press_until_plain_screen(
    VideoStream& stream, ProControllerContext& context,
    const PadPlan& plan, bool black, bool white
){
    context.wait_for_all_requests();
    PlainScreenWatcher plain(
        "PlainScreen", std::chrono::milliseconds(0), middle_of_the_screen(), black, white
    );
    const int seen = run_until<ProControllerContext>(
        stream, context,
        [&plan](ProControllerContext& scope){
            press_plan(scope, plan);
        },
        {{plain, LOOK_EVERY}}
    );
    if (seen < 0){
        return false;
    }
    PlainScreenWatcher over(
        "PlainScreenOver", PlainScreenWatcher::FinderType::GONE, std::chrono::milliseconds(100),
        middle_of_the_screen(), black, white
    );
    wait_until(stream, context, MAX_PLAIN, {over});
    return true;
}



namespace{

class Test_MegaMan : public UnitTest{
public:
    Test_MegaMan()
        : UnitTest("AIPlaysAll::MegaMan - the presses and the plain screens")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string failures;
        auto check = [&](bool ok, const std::string& what){
            if (!ok){
                failures += what + "\n";
            }
        };

        const PadPlan mash = plan_mash(BUTTON_A, 2000);
        check(mash.size() == 10, "two seconds of A: " + std::to_string(mash.size()));
        check(plan_ms(mash) == 2000, "the time of the presses: " + std::to_string(plan_ms(mash)));
        check(plan_mash(BUTTON_B, 0).size() == 1, "at least one press");
        check(plan_mash(BUTTON_B, 100, 0, 0).size() == 100, "no time a press is no reason to divide by 0");
        check(pad_stick(0, -1, 50, 50).stick_y == -1 && pad_stick(0, -1, 50, 50).buttons == BUTTON_NONE, "the stick down");

        //  The game in the middle, with a wallpaper beside it.
        const ImageFloatBox& box = middle_of_the_screen();
        auto picture = [](uint32_t middle, uint32_t beside){
            ImageRGB32 image(640, 360);
            for (size_t y = 0; y < image.height(); y++){
                for (size_t x = 0; x < image.width(); x++){
                    image.pixel(x, y) = x >= 100 && x < 540 ? middle : beside;
                }
            }
            return image;
        };
        check(read_plain_screen(picture(0xff000000, 0xff3060c0), box) == PlainScreen::BLACK, "black");
        check(read_plain_screen(picture(0xff101010, 0xff3060c0), box) == PlainScreen::BLACK, "the black of 16 to 235");
        check(read_plain_screen(picture(0xffffffff, 0xff3060c0), box) == PlainScreen::WHITE, "white");
        check(read_plain_screen(picture(0xffebebeb, 0xff3060c0), box) == PlainScreen::WHITE, "the white of 16 to 235");
        check(read_plain_screen(picture(0xff808080, 0xff000000), box) == PlainScreen::NO, "grey is a screen like any other");
        check(read_plain_screen(picture(0xffc02020, 0xff000000), box) == PlainScreen::NO, "red too");

        //  A dark game with something in it is not a plain screen.
        ImageRGB32 dark = picture(0xff000000, 0xff000000);
        for (size_t y = 120; y < 200; y++){
            for (size_t x = 300; x < 340; x++){
                dark.pixel(x, y) = 0xffd0d020;
            }
        }
        check(read_plain_screen(dark, box) == PlainScreen::NO, "black with a player in it");

        PlainScreenDetector only_black(box, true, false);
        check(only_black.detect(picture(0xff000000, 0xff3060c0)), "only black: black");
        check(!only_black.detect(picture(0xffffffff, 0xff3060c0)), "only black: white is not it");

        if (failures.empty()){
            return true;
        }
        return failures;
    }
};

}

void add_tests_MegaMan(UnitTestDatabase& database){
    database.add<Test_MegaMan>();
}



}
}
