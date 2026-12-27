/*  Selected Button Detector
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cstdlib>
#include <vector>
#include "Common/Cpp/Color.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "Tests/ImageUnitTest.h"
#include "NintendoSwitch_SelectedButtonDetector.h"

namespace PokemonAutomation{
namespace NintendoSwitch{

namespace{

//  The tint of a pixel: 0 for white, gray and black.
struct Tint{
    int red;
    int blue;

    Tint(uint32_t rgb){
        const Color pixel(rgb);
        red = (int)pixel.red() - (int)pixel.green();
        blue = (int)pixel.blue() - (int)pixel.green();
    }
};

enum class FrameLine{
    NONE,
    PART,       //  A piece of it. The rest is where the card shows only white.
    CLEAR,
};

//  Some capture cards turn everything that is nearly white into white. The
//  frame goes through all colors, so its palest piece is then gone.
bool is_burnt_out(uint32_t rgb){
    const Color pixel(rgb);
    const int brightest = std::max({(int)pixel.red(), (int)pixel.green(), (int)pixel.blue()});
    const int darkest = std::min({(int)pixel.red(), (int)pixel.green(), (int)pixel.blue()});
    return brightest >= 253 && darkest >= 225;
}

//  Goes up or down from the words, in columns over their width, and finds the
//  first line that has another tint than the button and is thick enough. CLEAR
//  if most columns have it at about the same height: a frame is straight,
//  letters are not.
FrameLine find_frame_line(const ImageViewRGB32& screen, const ImagePixelBox& text, bool up){
    const size_t text_height = text.height();
    const size_t thickness = std::max<size_t>(3, text_height * 14 / 100);
    const size_t start = std::max<size_t>(1, text_height * 15 / 100);
    const size_t range = text_height * 22 / 10;

    if (up ? text.min_y < range : text.max_y + range >= screen.height()){
        return FrameLine::NONE;
    }

    const size_t COLUMNS = 40;

    //  The tint of the button itself. Some capture cards don't show white as white.
    std::vector<int> red;
    std::vector<int> blue;
    size_t white_button = 0;
    for (size_t c = 0; c < COLUMNS; c++){
        const size_t x = text.min_x + (text.width() - 1) * c / (COLUMNS - 1);
        const uint32_t pixel = screen.pixel(x, up ? text.min_y - start : text.max_y + start);
        const Tint tint(pixel);
        red.emplace_back(tint.red);
        blue.emplace_back(tint.blue);
        white_button += is_burnt_out(pixel) ? 1 : 0;
    }
    std::sort(red.begin(), red.end());
    std::sort(blue.begin(), blue.end());
    const int button_red = red[COLUMNS / 2];
    const int button_blue = blue[COLUMNS / 2];

    std::vector<size_t> found;
    std::vector<size_t> without;        //  The columns (x) without a line.
    for (size_t c = 0; c < COLUMNS; c++){
        const size_t x = text.min_x + (text.width() - 1) * c / (COLUMNS - 1);
        size_t run = 0;
        bool line_found = false;
        for (size_t distance = start; distance <= range; distance++){
            const Tint tint(screen.pixel(x, up ? text.min_y - distance : text.max_y + distance));
            if (std::abs(tint.red - button_red) + std::abs(tint.blue - button_blue) < 26){
                run = 0;
                continue;
            }
            run++;
            if (run >= thickness){
                found.emplace_back(distance);
                line_found = true;
                break;
            }
        }
        if (!line_found){
            without.emplace_back(x);
        }
    }
    if (found.empty()){
        return FrameLine::NONE;
    }

    std::sort(found.begin(), found.end());
    const size_t middle = found[found.size() / 2];
    const size_t spread = std::max<size_t>(2, text_height / 10);
    size_t straight = 0;
    for (size_t distance : found){
        if (distance + spread >= middle && distance <= middle + spread){
            straight++;
        }
    }
    if (2 * straight > COLUMNS){
        return FrameLine::CLEAR;
    }

    //  Too few columns. That is still a piece of the frame if it is straight,
    //  and the card shows only white where the rest of it should be.
    if (8 * straight < COLUMNS || straight != found.size() || 10 * white_button < 9 * COLUMNS){
        return FrameLine::NONE;
    }
    const size_t line = middle - thickness / 2;
    size_t white = 0;
    for (size_t x : without){
        white += is_burnt_out(screen.pixel(x, up ? text.min_y - line : text.max_y + line)) ? 1 : 0;
    }
    return 10 * white >= 9 * without.size() ? FrameLine::PART : FrameLine::NONE;
}

}


bool is_selected_button(const ImageViewRGB32& screen, const ImagePixelBox& text){
    if (!screen || text.max_x > screen.width() || text.max_y > screen.height()){
        return false;
    }
    if (text.min_x >= text.max_x || text.min_y >= text.max_y || text.width() < 10 || text.height() < 6){
        return false;
    }
    const FrameLine above = find_frame_line(screen, text, true);
    if (above == FrameLine::NONE){
        return false;
    }
    const FrameLine below = find_frame_line(screen, text, false);
    if (below == FrameLine::NONE){
        return false;
    }
    //  One of the two has to be clear.
    return above == FrameLine::CLEAR || below == FrameLine::CLEAR;
}




namespace{

class Test_SelectedButton : public ImageUnitTest{
public:
    Test_SelectedButton(
        const std::string& image, const std::string& button,
        ImageFloatBox text, bool expected
    )
        : ImageUnitTest("NintendoSwitch::SelectedButton - " + image + ": " + button, {image})
        , m_text(text)
        , m_expected(expected)
    {}

    virtual UnitTestResult run_on_images(
        Logger& logger, CancellableScope& scope,
        const std::vector<ImageRGB32>& images
    ) const override{
        const ImageRGB32& image = images[0];
        return is_selected_button(image, floatbox_to_pixelbox(image, m_text)) == m_expected;
    }

private:
    ImageFloatBox m_text;
    bool m_expected;
};

}

void add_tests_SelectedButtonDetector(UnitTestDatabase& database){
    for (const char* image : {
        "NintendoSwitch/UpdateMenuDetector/English_1_True.png",
        "NintendoSwitch/UpdateMenuDetector/English_White_1_True.png",
    }){
        database.add<Test_SelectedButton>(image, "Update",         ImageFloatBox(0.611, 0.681, 0.075, 0.043), true);
        database.add<Test_SelectedButton>(image, "Cancel",         ImageFloatBox(0.312, 0.681, 0.072, 0.043), false);
        database.add<Test_SelectedButton>(image, "Start Software", ImageFloatBox(0.425, 0.582, 0.146, 0.043), false);
    }
    for (const char* setup : {"hdr_off", "hdr_on"}){
        const std::string folder = std::string("NintendoSwitch/Switch2/kichi_elgato_4k60_mk2/") + setup + "/";
        for (const char* image : {
            "software_update_light.png", "software_update_dark.png",
            "software_update_light_inverted.png", "software_update_dark_inverted.png",
        }){
            database.add<Test_SelectedButton>(folder + image, "Download", ImageFloatBox(0.598, 0.624, 0.083, 0.038), true);
            database.add<Test_SelectedButton>(folder + image, "Cancel",   ImageFloatBox(0.332, 0.624, 0.057, 0.038), false);
        }
        for (const char* image : {"downloading_data_light.png", "downloading_data_dark.png"}){
            database.add<Test_SelectedButton>(folder + image, "Close",            ImageFloatBox(0.478, 0.722, 0.045, 0.036), true);
            database.add<Test_SelectedButton>(folder + image, "Download Options", ImageFloatBox(0.431, 0.602, 0.138, 0.036), false);
        }
    }
}


}
}
