/*  Synchro Machine Detector
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <algorithm>
#include <string>
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "CommonFramework/VideoPipeline/VideoOverlayScopes.h"
#include "Tests/ImageUnitTest.h"
#include "PokemonSV_SynchroMachineDetector.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSV{


namespace{

//  Box of the green "+ 40" below the BP counter.
const ImageFloatBox REWARD_BOX(0.880, 0.075, 0.064, 0.040);

template <typename Condition>
double ratio_of_pixels(const ImageViewRGB32& image, Condition&& condition){
    size_t total = image.width() * image.height();
    if (total == 0){
        return 0;
    }
    size_t count = 0;
    for (size_t r = 0; r < image.height(); r++){
        for (size_t c = 0; c < image.width(); c++){
            Color pixel(image.pixel(c, r));
            if (condition(pixel.red(), pixel.green(), pixel.blue())){
                count++;
            }
        }
    }
    return (double)count / (double)total;
}

//  The bars are dark blue and let a little of the game through. On the white
//  walls of the Central Plaza they are at most about (70, 87, 127).
double ratio_of_bar(const ImageViewRGB32& image){
    return ratio_of_pixels(image, [](int r, int g, int b){
        return r <= 100 && g <= 110 && b <= 150;
    });
}
double ratio_of_white(const ImageViewRGB32& image, int threshold){
    return ratio_of_pixels(image, [=](int r, int g, int b){
        return std::min({r, g, b}) >= threshold;
    });
}

}



SynchroGuideDetector::SynchroGuideDetector(Color color)
    : m_color(color)
    , m_bar_top     (0.380, 0.9145, 0.240, 0.0030)
    , m_bar_bottom  (0.380, 0.9555, 0.240, 0.0030)
    , m_text        (0.380, 0.9220, 0.240, 0.0300)
{}
void SynchroGuideDetector::make_overlays(VideoOverlaySet& items) const{
    items.add(m_color, m_bar_top);
    items.add(m_color, m_bar_bottom);
    items.add(m_color, m_text);
}
bool SynchroGuideDetector::detect(const ImageViewRGB32& screen){
    //  Just above and below the words there is only the bar.
    if (ratio_of_bar(extract_box_reference(screen, m_bar_top)) < 0.65){
        return false;
    }
    if (ratio_of_bar(extract_box_reference(screen, m_bar_bottom)) < 0.65){
        return false;
    }

    //  The words and the icons are 19 to 31% of the space between them.
    double white = ratio_of_white(extract_box_reference(screen, m_text), 180);
    if (white < 0.14 || white > 0.50){
        return false;
    }

    //  They are everywhere in it. White shoes on dark ground are not.
    const double width = m_text.width / 4;
    for (size_t c = 0; c < 4; c++){
        ImageFloatBox part(m_text.x + width * (double)c, m_text.y, width, m_text.height);
        if (ratio_of_white(extract_box_reference(screen, part), 180) < 0.05){
            return false;
        }
    }
    return true;
}



SynchroRewardWatcher::SynchroRewardWatcher(Color color)
    : VisualInferenceCallback("SynchroRewardWatcher")
    , m_color(color)
{}
void SynchroRewardWatcher::make_overlays(VideoOverlaySet& items) const{
    items.add(m_color, REWARD_BOX);
}
VideoSnapshot SynchroRewardWatcher::last_frame() const{
    ReadSpinLock lg(m_lock, PA_CURRENT_FUNCTION);
    return m_last_frame;
}
bool SynchroRewardWatcher::detect(const ImageViewRGB32& screen){
    //  White digits on bright green. They are thin, so in a video they are more
    //  grey than white.
    ImageViewRGB32 box = extract_box_reference(screen, REWARD_BOX);
    double green = ratio_of_pixels(box, [](int r, int g, int b){
        return g >= 180 && g >= r + 60 && g >= b + 100;
    });
    return green >= 0.55 && ratio_of_white(box, 140) >= 0.015;
}
bool SynchroRewardWatcher::process_frame(const VideoSnapshot& frame){
    if (frame && detect(frame)){
        WriteSpinLock lg(m_lock, PA_CURRENT_FUNCTION);
        m_last_frame = frame;
    }
    return false;
}



namespace{

//  A picture of the game itself can't be in this repository, so these tests draw
//  the bars with the places and the colors that were measured on a 720p picture.
struct SynchroGuideScenario{
    std::string name;
    uint32_t background;
    uint32_t bar;
    std::vector<std::pair<size_t, size_t>> bars;    //  Left and right edge at 720p.
    bool words;
    bool expected;
};

class Test_SynchroGuideDetector : public UnitTest{
public:
    Test_SynchroGuideDetector(SynchroGuideScenario scenario, size_t width, size_t height)
        : UnitTest("PokemonSV::SynchroGuideDetector - " + scenario.name + " - " + std::to_string(height) + "p")
        , m_scenario(std::move(scenario)), m_width(width), m_height(height)
    {}

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        ImageRGB32 screen(m_width, m_height);
        screen.fill(m_scenario.background);
        auto draw = [&](size_t left, size_t right, size_t top, size_t bottom, uint32_t color){
            for (size_t y = top * m_height / 720; y < bottom * m_height / 720; y++){
                for (size_t x = left * m_width / 1280; x < right * m_width / 1280; x++){
                    screen.pixel(x, y) = color;
                }
            }
        };
        for (const std::pair<size_t, size_t>& bar : m_scenario.bars){
            draw(bar.first, bar.second, 656, 694, m_scenario.bar);
            if (!m_scenario.words){
                continue;
            }
            //  Letters: strokes of 3 pixels, with 6 pixels in between.
            for (size_t x = bar.first + 12; x + 12 < bar.second; x += 9){
                draw(x, x + 3, 665, 685, combine_rgb(250, 250, 250));
            }
        }

        return SynchroGuideDetector().detect(screen) == m_scenario.expected;
    }

private:
    const SynchroGuideScenario m_scenario;
    const size_t m_width, m_height;
};

//  White shoes on dark ground, where the middle of the guide would be.
class Test_SynchroGuideShoes : public UnitTest{
public:
    Test_SynchroGuideShoes()
        : UnitTest("PokemonSV::SynchroGuideDetector - White shoes on dark ground")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        ImageRGB32 screen(1280, 720);
        screen.fill(combine_rgb(20, 25, 40));
        for (size_t y = 664; y < 686; y++){
            for (size_t x = 604; x < 632; x++){
                screen.pixel(x, y) = combine_rgb(235, 235, 240);
                screen.pixel(x + 44, y) = combine_rgb(235, 235, 240);
            }
        }
        return !SynchroGuideDetector().detect(screen);
    }
};

//  "+ 40" in the corner: strokes of 2 pixels on a green bar.
class Test_SynchroRewardWatcher : public UnitTest{
public:
    Test_SynchroRewardWatcher(std::string name, uint32_t bar, uint32_t strokes, bool expected)
        : UnitTest("PokemonSV::SynchroRewardWatcher - " + name)
        , m_bar(bar), m_strokes(strokes), m_expected(expected)
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        ImageRGB32 screen(1280, 720);
        screen.fill(combine_rgb(250, 250, 250));
        for (size_t y = 52; y < 86; y++){
            for (size_t x = 1110; x < 1230; x++){
                const bool stroke = 60 <= y && y < 78 && (x == 1150 || x == 1151 || x == 1175 || x == 1176);
                screen.pixel(x, y) = stroke ? m_strokes : m_bar;
            }
        }
        return SynchroRewardWatcher::detect(screen) == m_expected;
    }

private:
    const uint32_t m_bar, m_strokes;
    const bool m_expected;
};

class Test_SynchroMachineOtherScreen : public ImageUnitTest{
public:
    Test_SynchroMachineOtherScreen(const std::string& image)
        : ImageUnitTest("PokemonSV::SynchroGuideDetector - " + image, {image})
    {}

    virtual UnitTestResult run_on_images(
        Logger&, CancellableScope&,
        const std::vector<ImageRGB32>& images
    ) const override{
        if (SynchroGuideDetector().detect(images[0])){
            return "There is no guide of the Synchro Machine here.";
        }
        if (SynchroRewardWatcher::detect(images[0])){
            return "There is no reward here.";
        }
        return true;
    }
};

}


void add_tests_SynchroMachineDetector(UnitTestDatabase& database){
    const std::vector<std::pair<size_t, size_t>> TWO_BARS   = {{398, 568}, {577, 880}};
    const std::vector<std::pair<size_t, size_t>> THREE_BARS = {{310, 481}, {488, 660}, {667, 971}};
    const std::vector<std::pair<size_t, size_t>> SHORT_BARS = {{445, 582}, {589, 834}};

    const SynchroGuideScenario SCENARIOS[] = {
        {"Central Plaza",       combine_rgb(250, 250, 250), combine_rgb(70, 87, 127),   TWO_BARS,   true,   true},
        {"Wild Pokemon",        combine_rgb(90, 80, 70),    combine_rgb(19, 32, 49),    THREE_BARS, true,   true},
        {"Short words",         combine_rgb(60, 90, 60),    combine_rgb(19, 32, 49),    SHORT_BARS, true,   true},
        {"Hidden, light",       combine_rgb(250, 250, 250), 0,                          {},         false,  false},
        {"Hidden, dark",        combine_rgb(20, 20, 40),    0,                          {},         false,  false},
        {"Bars without words",  combine_rgb(250, 250, 250), combine_rgb(70, 87, 127),   TWO_BARS,   false,  false},
    };
    for (const SynchroGuideScenario& scenario : SCENARIOS){
        database.add<Test_SynchroGuideDetector>(scenario, 1280, 720);
        database.add<Test_SynchroGuideDetector>(scenario, 1920, 1080);
    }

    database.add<Test_SynchroGuideShoes>();

    database.add<Test_SynchroRewardWatcher>("Reward",           combine_rgb(105, 251, 12),  combine_rgb(250, 250, 250), true);
    database.add<Test_SynchroRewardWatcher>("Reward, darker",   combine_rgb(85, 222, 8),    combine_rgb(160, 175, 150), true);
    database.add<Test_SynchroRewardWatcher>("No number",        combine_rgb(105, 251, 12),  combine_rgb(105, 251, 12),  false);
    database.add<Test_SynchroRewardWatcher>("No reward",        combine_rgb(250, 250, 250), combine_rgb(250, 250, 250), false);

    //  Pictures with a dark bottom, of screens that this program also meets.
    database.add<Test_SynchroMachineOtherScreen>("PokemonSV/OverworldDetector/ZeroGateNight_True.png");
    database.add<Test_SynchroMachineOtherScreen>("PokemonSV/RecentlyBattledDetector/Complete_True.png");
    database.add<Test_SynchroMachineOtherScreen>("PokemonSV/TerastallizingDetector/French_True.jpg");
}



}
}
}
