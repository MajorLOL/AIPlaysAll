/*  Failed To Connect Detector
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include "CommonFramework/VideoPipeline/VideoOverlayScopes.h"
#include "CommonTools/Images/SolidColorTest.h"
#include "Tests/ImageUnitTest.h"
#include "NintendoSwitch_FailedToConnectDetector.h"

//#include <iostream>
//using std::cout;
//using std::endl;

namespace PokemonAutomation{
namespace NintendoSwitch{



FailedToConnectDetector::FailedToConnectDetector(Color color)
    : m_color(color)
    , m_close_button(0.215, 0.679, 0.071, 0.031)
    , m_top(0.10, 0.15, 0.80, 0.03)
    , m_bottom(0.10, 0.84, 0.80, 0.04)
{}
void FailedToConnectDetector::make_overlays(VideoOverlaySet& items) const{
    items.add(m_color, m_close_button);
    items.add(m_color, m_top);
    items.add(m_color, m_bottom);
}
bool FailedToConnectDetector::detect(const ImageViewRGB32& screen){
    //  The selected close button is almost black, but it lets some of the background through.
    //  On a white background, its RGB sum goes up to 125 on capture cards that brighten dark colors.
    //  We need to differentiate the button from any other popup window on a dark theme, which has at
    //  least 170 RGB sum.
    constexpr double MAX_CLOSE_BUTTON_RGB_SUM = 140;
    ImageStats stats_close_button = image_stats(extract_box_reference(screen, m_close_button));
    if (!is_black(stats_close_button, MAX_CLOSE_BUTTON_RGB_SUM)){
        return false;
    }

    ImageStats stats_top = image_stats(extract_box_reference(screen, m_top));
    ImageStats bottom_solid = image_stats(extract_box_reference(screen, m_bottom));

    if (euclidean_distance(stats_top.average, bottom_solid.average) > 10){
        return false;
    }

    //  AIPlaysAll: the home menu behind the window has one color there. A screen of a game
    //  with a dark part on the left ("Remember Moves" of Scarlet and Violet) has more, and
    //  only their averages are the same.
    constexpr double MAX_BACKGROUND_STDDEV_SUM = 30;
    if (stats_top.stddev.sum() > MAX_BACKGROUND_STDDEV_SUM || bottom_solid.stddev.sum() > MAX_BACKGROUND_STDDEV_SUM){
        return false;
    }

    bool top_dark_grey = is_grey(stats_top, 0, 100);
    bool bottom_dark_grey = is_grey(bottom_solid, 0, 100);
    if (top_dark_grey != bottom_dark_grey){
        return false;
    }

    bool top_light_grey = is_grey(stats_top, 100, 300);
    bool bottom_light_grey = is_grey(bottom_solid, 100, 300);
    if (top_light_grey != bottom_light_grey){
        return false;
    }

    return true;
}


class Test_FailedToConnectDetector : public ImageUnitTest{
public:
    Test_FailedToConnectDetector(const std::string& image, bool expected)
        : ImageUnitTest("NintendoSwitch::FailedToConnectDetector - " + image, {image})
        , m_expected(expected)
    {}

    virtual UnitTestResult run_on_images(
        Logger& logger, CancellableScope& scope,
        const std::vector<ImageRGB32>& images
    ) const override{
        FailedToConnectDetector detector{};
        const ImageRGB32& image = images[0];
        return detector.detect(image) == m_expected;
    }

private:
    bool m_expected;
};

//  Drawn: the black "Close" button on a background of one color, and the dark blue panel of
//  "Remember Moves" on a light screen, which is as dark there.
class Test_FailedToConnectDetector_GameScreen : public UnitTest{
public:
    Test_FailedToConnectDetector_GameScreen()
        : UnitTest("NintendoSwitch::FailedToConnectDetector - a screen of a game")
    {}

    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        ImageRGB32 screen(1920, 1080);
        auto fill = [&](size_t left, size_t top, size_t width, size_t height, uint32_t color){
            for (size_t y = top; y < top + height; y++){
                for (size_t x = left; x < left + width; x++){
                    screen.pixel(x, y) = color;
                }
            }
        };
        FailedToConnectDetector detector;
        fill(0, 0, 1920, 1080, 0xffebebeb);
        fill(300, 690, 660, 120, 0xff141414);
        if (!detector.detect(screen)){
            return std::string("The window is not recognized.");
        }
        fill(0, 0, 1920, 1080, 0xffebebeb);
        fill(60, 120, 930, 840, 0xff002252);
        return !detector.detect(screen);
    }
};


void add_tests_FailedToConnectDetector(UnitTestDatabase& database){
    database.add<Test_FailedToConnectDetector>("NintendoSwitch/FailedToConnectDetector/French_blackBackground_False.png", false);
    database.add<Test_FailedToConnectDetector>("NintendoSwitch/FailedToConnectDetector/French_blackBackground_True.png", true);
    database.add<Test_FailedToConnectDetector>("NintendoSwitch/FailedToConnectDetector/French_whiteBackground_False.png", false);
    database.add<Test_FailedToConnectDetector>("NintendoSwitch/FailedToConnectDetector/French_whiteBackground_True.png", true);
    database.add<Test_FailedToConnectDetector_GameScreen>();
}



}
}
