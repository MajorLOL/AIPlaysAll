/*  Update Needed Detector
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cmath>
#include "CommonFramework/ImageTools/ImageStats.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "CommonFramework/VideoPipeline/VideoOverlayScopes.h"
#include "CommonTools/Images/SolidColorTest.h"
#include "Tests/ImageUnitTest.h"
#include "GameConsole/Framework/ConsoleSystemSession.h"
#include "NintendoSwitch_CheckOnlineDetector.h"
#include "NintendoSwitch_FailedToConnectDetector.h"
#include "NintendoSwitch_UpdatePopupDetector.h"
#include "NintendoSwitch_UpdateNeededDetector.h"

namespace PokemonAutomation{
namespace NintendoSwitch{

namespace{


//  The home menu behind the window: its background, and the game on the left.
const ImageFloatBox BACKGROUND_TOP      (0.10, 0.16, 0.80, 0.02);
const ImageFloatBox BACKGROUND_BOTTOM   (0.10, 0.86, 0.80, 0.02);
const ImageFloatBox GAMES               (0.08, 0.25, 0.10, 0.38);

//  The window with one row of buttons.
const ImageFloatBox NOTICE_ABOVE_TEXT   (0.25, 0.32, 0.50, 0.02);
const ImageFloatBox NOTICE_BELOW_TEXT   (0.25, 0.555, 0.50, 0.02);
//  Left of all text. The line above "Start Software" goes through it, in the
//  windows that have that button.
const ImageFloatBox NOTICE_MARGIN       (0.235, 0.48, 0.012, 0.095);
//  The edge between two buttons, above and below the height of their text.
const ImageFloatBox NOTICE_BETWEEN_TOP  (0.488, 0.610, 0.024, 0.014);
const ImageFloatBox NOTICE_BETWEEN_LOW  (0.488, 0.676, 0.024, 0.014);
//  The line above the buttons.
const ImageFloatBox NOTICE_LINE_LEFT    (0.23, 0.583, 0.24, 0.030);
const ImageFloatBox NOTICE_LINE_RIGHT   (0.53, 0.583, 0.24, 0.030);

//  "Downloading data..."
const ImageFloatBox DATA_ABOVE_TEXT     (0.25, 0.222, 0.50, 0.02);
const ImageFloatBox DATA_LEFT_OF_BUTTON (0.235, 0.60, 0.085, 0.04);
const ImageFloatBox DATA_RIGHT_OF_BUTTON(0.68, 0.60, 0.085, 0.04);
const ImageFloatBox DATA_BELOW_BUTTON   (0.25, 0.666, 0.50, 0.011);
//  The two sides of "Download Options".
const ImageFloatBox DATA_BUTTON_LEFT    (0.33, 0.60, 0.03, 0.04);
const ImageFloatBox DATA_BUTTON_RIGHT   (0.64, 0.60, 0.03, 0.04);
const ImageFloatBox DATA_BETWEEN_TOP    (0.488, 0.703, 0.024, 0.012);
const ImageFloatBox DATA_BETWEEN_LOW    (0.488, 0.764, 0.024, 0.012);
const ImageFloatBox DATA_LINE_RIGHT     (0.53, 0.675, 0.24, 0.027);


bool is_flat(const ImageStats& stats){
    return stats.stddev.sum() <= 10;
}
//  The most that the averages of two columns of pixels differ, in one of the colors.
double column_contrast(const ImageViewRGB32& image){
    FloatPixel low(255, 255, 255);
    FloatPixel high(0, 0, 0);
    for (size_t x = 0; x < image.width(); x++){
        const FloatPixel column = image_stats(image.sub_image(x, 0, 1, image.height())).average;
        low = FloatPixel(std::min(low.r, column.r), std::min(low.g, column.g), std::min(low.b, column.b));
        high = FloatPixel(std::max(high.r, column.r), std::max(high.g, column.g), std::max(high.b, column.b));
    }
    return std::max({high.r - low.r, high.g - low.g, high.b - low.b});
}
//  Whether an upright line goes through the box: the side of a button, or of the frame of
//  the cursor. The light part of that frame is nearly as white as the window on a capture
//  card that burns light colors out. Then only its columns still differ.
bool has_edge(const ImageViewRGB32& screen, const ImageFloatBox& box){
    const ImageViewRGB32 image = extract_box_reference(screen, box);
    return image_stats(image).stddev.sum() >= 12 || column_contrast(image) >= 8;
}
bool is_flat_like(const ImageViewRGB32& screen, const ImageFloatBox& box, const ImageStats& window){
    const ImageStats stats = image_stats(extract_box_reference(screen, box));
    return is_flat(stats) && euclidean_distance(stats.average, window.average) <= 10;
}

bool home_menu_is_behind(const ImageViewRGB32& screen){
    const ImageStats top = image_stats(extract_box_reference(screen, BACKGROUND_TOP));
    return is_flat(top) &&
        is_flat_like(screen, BACKGROUND_BOTTOM, top) &&
        image_stats(extract_box_reference(screen, GAMES)).stddev.sum() >= 30;
}

//  Whether the frame of the cursor goes through the box from the left to the right. The
//  frame has a color that changes with the time and with the console. The line that is
//  there without a frame is only lighter or darker than the window.
bool has_frame_line(const ImageViewRGB32& screen, const ImageFloatBox& box, const ImageStats& window){
    const ImageViewRGB32 line = extract_box_reference(screen, box);
    size_t framed = 0;
    for (size_t x = 0; x < line.width(); x++){
        for (size_t y = 0; y < line.height(); y++){
            const Color pixel(line.pixel(x, y));
            const double r = pixel.red() - window.average.r;
            const double g = pixel.green() - window.average.g;
            const double b = pixel.blue() - window.average.b;
            const double grey = (r + g + b) / 3;
            const double distance = std::sqrt(
                (r - grey) * (r - grey) + (g - grey) * (g - grey) + (b - grey) * (b - grey)
            );
            if (distance >= 25){
                framed++;
                break;
            }
        }
    }
    return framed * 100 >= line.width() * 95;
}

//  The window with one row of buttons, and no line in its text.
bool is_notice(const ImageViewRGB32& screen, ImageStats& window){
    window = image_stats(extract_box_reference(screen, NOTICE_ABOVE_TEXT));
    return is_flat(window) &&
        is_flat_like(screen, NOTICE_BELOW_TEXT, window) &&
        is_flat_like(screen, NOTICE_MARGIN, window);
}


}


bool notice_has_two_buttons(const ImageViewRGB32& screen){
    return has_edge(screen, NOTICE_BETWEEN_TOP) && has_edge(screen, NOTICE_BETWEEN_LOW);
}



void UpdateNeededDetector::make_overlays(VideoOverlaySet& items) const{
    items.add(m_color, NOTICE_ABOVE_TEXT);
    items.add(m_color, NOTICE_BELOW_TEXT);
    items.add(m_color, NOTICE_MARGIN);
    items.add(m_color, NOTICE_BETWEEN_TOP);
    items.add(m_color, NOTICE_BETWEEN_LOW);
    items.add(m_color, GAMES);
    items.add(m_color, BACKGROUND_TOP);
    items.add(m_color, BACKGROUND_BOTTOM);
}
bool UpdateNeededDetector::detect(const ImageViewRGB32& screen){
    //  First what the other screens do not have, since this runs on every frame.
    ImageStats window;
    return notice_has_two_buttons(screen) && is_notice(screen, window) && home_menu_is_behind(screen);
}



void OneButtonNoticeDetector::make_overlays(VideoOverlaySet& items) const{
    items.add(m_color, NOTICE_ABOVE_TEXT);
    items.add(m_color, NOTICE_BELOW_TEXT);
    items.add(m_color, NOTICE_MARGIN);
    items.add(m_color, NOTICE_LINE_LEFT);
    items.add(m_color, NOTICE_LINE_RIGHT);
    items.add(m_color, GAMES);
    items.add(m_color, BACKGROUND_TOP);
    items.add(m_color, BACKGROUND_BOTTOM);
}
bool OneButtonNoticeDetector::detect(const ImageViewRGB32& screen){
    ImageStats window;
    return is_notice(screen, window) &&
        !has_edge(screen, NOTICE_BETWEEN_TOP) &&
        !has_edge(screen, NOTICE_BETWEEN_LOW) &&
        has_frame_line(screen, NOTICE_LINE_LEFT, window) &&
        has_frame_line(screen, NOTICE_LINE_RIGHT, window) &&
        home_menu_is_behind(screen);
}



void DownloadingDataDetector::make_overlays(VideoOverlaySet& items) const{
    items.add(m_color, DATA_ABOVE_TEXT);
    items.add(m_color, DATA_LEFT_OF_BUTTON);
    items.add(m_color, DATA_RIGHT_OF_BUTTON);
    items.add(m_color, DATA_BELOW_BUTTON);
    items.add(m_color, DATA_BUTTON_LEFT);
    items.add(m_color, DATA_BUTTON_RIGHT);
    items.add(m_color, DATA_LINE_RIGHT);
    items.add(m_color, GAMES);
    items.add(m_color, BACKGROUND_TOP);
    items.add(m_color, BACKGROUND_BOTTOM);
}
bool DownloadingDataDetector::detect(const ImageViewRGB32& screen){
    const ImageStats window = image_stats(extract_box_reference(screen, DATA_ABOVE_TEXT));
    return is_flat(window) &&
        is_flat_like(screen, DATA_LEFT_OF_BUTTON, window) &&
        is_flat_like(screen, DATA_RIGHT_OF_BUTTON, window) &&
        is_flat_like(screen, DATA_BELOW_BUTTON, window) &&
        has_edge(screen, DATA_BUTTON_LEFT) &&
        has_edge(screen, DATA_BUTTON_RIGHT) &&
        home_menu_is_behind(screen);
}
bool DownloadingDataDetector::can_start_software(const ImageViewRGB32& screen){
    return has_edge(screen, DATA_BETWEEN_TOP) && has_edge(screen, DATA_BETWEEN_LOW);
}
bool DownloadingDataDetector::start_software_is_chosen(const ImageViewRGB32& screen){
    return can_start_software(screen) && has_frame_line(
        screen, DATA_LINE_RIGHT,
        image_stats(extract_box_reference(screen, DATA_ABOVE_TEXT))
    );
}



namespace{


//  What is drawn in the tests below, in parts of the screen.
void fill_part(ImageRGB32& screen, const ImageFloatBox& box, uint32_t color){
    const size_t left = (size_t)(box.x * (double)screen.width() + 0.5);
    const size_t right = std::min(screen.width(), (size_t)((box.x + box.width) * (double)screen.width() + 0.5));
    const size_t top = (size_t)(box.y * (double)screen.height() + 0.5);
    const size_t bottom = std::min(screen.height(), (size_t)((box.y + box.height) * (double)screen.height() + 0.5));
    for (size_t y = top; y < bottom; y++){
        for (size_t x = left; x < right; x++){
            screen.pixel(x, y) = color;
        }
    }
}
//  "thick" is a part of the height of the screen. The middle of the line is on the box.
void frame_part(ImageRGB32& screen, const ImageFloatBox& box, double thick, uint32_t color){
    const double thick_x = thick * 9 / 16;
    const ImageFloatBox outside(
        box.x - thick_x / 2, box.y - thick / 2,
        box.width + thick_x, box.height + thick
    );
    fill_part(screen, {outside.x, outside.y, outside.width, thick}, color);
    fill_part(screen, {outside.x, box.y + box.height - thick / 2, outside.width, thick}, color);
    fill_part(screen, {outside.x, outside.y, thick_x, outside.height}, color);
    fill_part(screen, {box.x + box.width - thick_x / 2, outside.y, thick_x, outside.height}, color);
}

//  The cursor of a Switch 1 goes from the one to the other.
const uint32_t CURSOR_COLORS[] = {0xff1991d6, 0xff20d0e0, 0xff5ddcf5};


enum class Window{
    NONE,
    CHECKING,
    UPDATE_NEEDED,
    ONE_BUTTON,
    DOWNLOADING,
};

//  Every window may be seen by its own detector alone.
UnitTestResult check_window(const ImageViewRGB32& screen, Window expected){
    if (UpdateNeededDetector().detect(screen) != (expected == Window::UPDATE_NEEDED)){
        return std::string("UpdateNeededDetector is wrong.");
    }
    if (OneButtonNoticeDetector().detect(screen) != (expected == Window::ONE_BUTTON)){
        return std::string("OneButtonNoticeDetector is wrong.");
    }
    if (DownloadingDataDetector().detect(screen) != (expected == Window::DOWNLOADING)){
        return std::string("DownloadingDataDetector is wrong.");
    }
    if (expected == Window::NONE){
        return true;
    }
    if (CheckOnlineDetector().detect(screen) != (expected == Window::CHECKING)){
        return std::string("CheckOnlineDetector is wrong.");
    }
    GameConsole::ConsoleSystemOption option(1);
    GameConsole::ConsoleSystemSession session(option, false, 0, {});
    ConsoleHandle console(session);
    if (UpdatePopupDetector(console).detect(screen)){
        return std::string("It is taken for the window with \"Start Software\" and \"Update\".");
    }
    if (FailedToConnectDetector().detect(screen)){
        return std::string("It is taken for a failed connection.");
    }
    return true;
}


class Test_UpdateWindow : public ImageUnitTest{
public:
    Test_UpdateWindow(const std::string& image, Window expected)
        : ImageUnitTest("NintendoSwitch::UpdateNeededDetector - " + image, {image})
        , m_expected(expected)
    {}

    virtual UnitTestResult run_on_images(
        Logger& logger, CancellableScope& scope,
        const std::vector<ImageRGB32>& images
    ) const override{
        UnitTestResult result = check_window(images[0], m_expected);
        if (result.result == UnitTestResult::PASSED && m_expected == Window::DOWNLOADING){
            //  These pictures only have "Close".
            return !DownloadingDataDetector::can_start_software(images[0]) &&
                !DownloadingDataDetector::start_software_is_chosen(images[0]);
        }
        return result;
    }

private:
    const Window m_expected;
};


//  The windows of a Switch 1. There are no pictures of them, so they are made from the one
//  of "Checking...": with the frame of the cursor around the button of one or two buttons,
//  or with the window of "Downloading data..." drawn over it. The sizes are those of the
//  windows of a real Switch 1.
class Test_UpdateWindow_Switch1 : public ImageUnitTest{
public:
    Test_UpdateWindow_Switch1(const std::string& image, bool dark)
        : ImageUnitTest("NintendoSwitch::UpdateNeededDetector - drawn on " + image, {image})
        , m_window(dark ? 0xff464646 : 0xffffffff)
        , m_line(dark ? 0xff6f6f6f : 0xffdcdcdc)
        , m_text(dark ? 0xffffffff : 0xff2d2d2d)
        , m_button(dark ? 0xff00ffcc : 0xff3250f0)
    {}

    virtual UnitTestResult run_on_images(
        Logger& logger, CancellableScope& scope,
        const std::vector<ImageRGB32>& images
    ) const override{
        UnitTestResult result = check_window(images[0], Window::CHECKING);
        if (result.result != UnitTestResult::PASSED){
            return result;
        }
        for (uint32_t cursor : CURSOR_COLORS){
            {
                ImageRGB32 screen = images[0].copy();
                frame_part(screen, {0.1995, 0.5995, 0.6010, 0.1035}, 0.012, cursor);
                result = check_window(screen, Window::ONE_BUTTON);
                if (result.result != UnitTestResult::PASSED || notice_has_two_buttons(screen)){
                    return "One button: " + result.message;
                }
            }
            {
                ImageRGB32 screen = images[0].copy();
                frame_part(screen, {0.4975, 0.5995, 0.3030, 0.1035}, 0.012, cursor);
                result = check_window(screen, Window::UPDATE_NEEDED);
                if (result.result != UnitTestResult::PASSED || !notice_has_two_buttons(screen)){
                    return "Two buttons: " + result.message;
                }
            }

            ImageRGB32 downloading = images[0].copy();
            fill_part(downloading, {0.200, 0.207, 0.600, 0.583}, m_window);
            fill_part(downloading, {0.250, 0.287, 0.300, 0.022}, m_text);
            fill_part(downloading, {0.250, 0.342, 0.460, 0.018}, m_line);
            fill_part(downloading, {0.250, 0.384, 0.300, 0.018}, m_line);
            fill_part(downloading, {0.330, 0.480, 0.310, 0.012}, m_line);
            fill_part(downloading, {0.440, 0.515, 0.090, 0.018}, m_text);
            frame_part(downloading, {0.352, 0.573, 0.297, 0.075}, 0.004, m_button);
            fill_part(downloading, {0.430, 0.598, 0.140, 0.025}, m_button);
            fill_part(downloading, {0.200, 0.688, 0.600, 0.004}, m_line);
            fill_part(downloading, {0.4975, 0.688, 0.0015, 0.102}, m_line);
            fill_part(downloading, {0.300, 0.728, 0.080, 0.025}, m_button);
            fill_part(downloading, {0.550, 0.728, 0.190, 0.025}, m_button);
            {
                ImageRGB32 screen = downloading.copy();
                frame_part(screen, {0.4975, 0.688, 0.3030, 0.1025}, 0.012, cursor);
                result = check_window(screen, Window::DOWNLOADING);
                if (result.result != UnitTestResult::PASSED ||
                    !DownloadingDataDetector::start_software_is_chosen(screen)
                ){
                    return "Downloading, on \"Start Software\": " + result.message;
                }
            }
            {
                ImageRGB32 screen = downloading.copy();
                frame_part(screen, {0.1995, 0.688, 0.2980, 0.1025}, 0.012, cursor);
                result = check_window(screen, Window::DOWNLOADING);
                if (result.result != UnitTestResult::PASSED ||
                    !DownloadingDataDetector::can_start_software(screen) ||
                    DownloadingDataDetector::start_software_is_chosen(screen)
                ){
                    return "Downloading, on \"Close\": " + result.message;
                }
            }
        }
        return true;
    }

private:
    const uint32_t m_window;
    const uint32_t m_line;
    const uint32_t m_text;
    const uint32_t m_button;
};


}


void add_tests_UpdateNeededDetector(UnitTestDatabase& database){
    const std::string SWITCH2 = "NintendoSwitch/Switch2/kichi_elgato_4k60_mk2/";
    for (const char* hdr : {"hdr_off/", "hdr_on/"}){
        for (const char* theme : {"light", "light_inverted", "dark", "dark_inverted"}){
            database.add<Test_UpdateWindow>(SWITCH2 + hdr + "software_update_" + theme + ".png", Window::UPDATE_NEEDED);
            database.add<Test_UpdateWindow>(SWITCH2 + hdr + "downloading_data_" + theme + ".png", Window::DOWNLOADING);
        }
        database.add<Test_UpdateWindow>(SWITCH2 + hdr + "system_settings_display_light.png", Window::NONE);
    }
    //  "You're using the latest version of this software." and "Insert the game card".
    database.add<Test_UpdateWindow>(SWITCH2 + "hdr_off/latest_software_light.png", Window::ONE_BUTTON);
    database.add<Test_UpdateWindow>(SWITCH2 + "hdr_off/insert_card_dark_inverted.png", Window::ONE_BUTTON);

    database.add<Test_UpdateWindow>("NintendoSwitch/Switch2.png", Window::NONE);
    database.add<Test_UpdateWindow>("NintendoSwitch/Switch2_CheckOnline.png", Window::CHECKING);
    for (const char* theme : {"black", "white"}){
        const std::string image = std::string("French_") + theme + "Background_True.png";
        database.add<Test_UpdateWindow_Switch1>("NintendoSwitch/CheckOnlineDetector/" + image, theme == std::string("black"));
        database.add<Test_UpdateWindow>("NintendoSwitch/FailedToConnectDetector/" + image, Window::NONE);
    }
    for (const char* image : {
        "English_1_True.png", "English_2_True.png",
        "English_White_1_True.png", "English_White_2_True.png",
        "German_1_True.jpg", "German_2_True.png",
        "Home_False.png",
    }){
        database.add<Test_UpdateWindow>(std::string("NintendoSwitch/UpdateMenuDetector/") + image, Window::NONE);
    }
}


}
}
