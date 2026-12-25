/*  Black Border Detector
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <chrono>
#include <string>
#include <utility>
#include <vector>
#include "Common/Cpp/Color.h"
#include "Common/Cpp/Exceptions.h"
#include "CommonFramework/ImageTools/ImageStats.h"
#include "CommonFramework/Recording/StreamHistorySession.h"
#include "CommonFramework/Tools/VideoStream.h"
#include "CommonFramework/VideoPipeline/VideoOverlayScopes.h"
#include "CommonTools/Images/SolidColorTest.h"
#include "CommonTools/StartupChecks/StartProgramChecks.h"
#include "Tests/ImageUnitTest.h"
#include "Tests/TestUtils.h"
#include "BlackBorderDetector.h"

//#include <iostream>
//using std::cout;
//using std::endl;

namespace PokemonAutomation{


BlackBorderDetector::BlackBorderDetector()
    : m_top(0.001, 0.001, 0.997, 0.002)
    , m_bottom(0.001, 0.997, 0.997, 0.002)
    , m_left(0.001, 0.001, 0.002, 0.997)
    , m_right(0.997, 0.001, 0.002, 0.997)
//    , m_body(0.100, 0.100, 0.800, 0.800)
{}

void BlackBorderDetector::make_overlays(VideoOverlaySet& items) const{
    items.add(COLOR_RED, m_top);
    items.add(COLOR_RED, m_bottom);
    items.add(COLOR_RED, m_left);
    items.add(COLOR_RED, m_right);
//        items.add(COLOR_RED, m_body);
}
bool BlackBorderDetector::detect(const ImageViewRGB32& screen){
    const double MAX_SUM = 50;
    const double MAX_STDDEV = 20;

    ImageStats top = image_stats(extract_box_reference(screen, m_top));
//    cout << "top = " << top.average << top.stddev << endl;
//    extract_box(screen, m_top).save("top.png");
    if (!is_black(top, MAX_SUM, MAX_STDDEV)){
        return false;
    }
    ImageStats bottom = image_stats(extract_box_reference(screen, m_bottom));
//    cout << "bottom = " << bottom.average << bottom.stddev << endl;
    if (!is_black(bottom, MAX_SUM, MAX_STDDEV)){
        return false;
    }
    ImageStats left = image_stats(extract_box_reference(screen, m_left));
//    cout << "left = " << left.average << left.stddev << endl;
    if (!is_black(left, MAX_SUM, MAX_STDDEV)){
        return false;
    }
    ImageStats right = image_stats(extract_box_reference(screen, m_right));
//    cout << "right = " << right.average << right.stddev << endl;
    if (!is_black(right, MAX_SUM, MAX_STDDEV)){
        return false;
    }
//    ImageStats body = image_stats(extract_box_reference(screen, m_body));
//    cout << "body = " << body.average << body.stddev << endl;
//    if (is_black(right, 30, 30)){
//        return false;
//    }


//    for (int c = 0; c < screen.width(); c++){
//        QRgb pixel = screen.pixel(c, 0);
//        cout << "(" << qRed(pixel) << "," << qGreen(pixel) << "," << qBlue(pixel) << ")";
//    }

    return true;
}


bool is_black_all_over(const ImageViewRGB32& screen){
    //  Block by block: in the numbers of the whole picture a small text or a
    //  faint shape is lost, in those of its own block it stands out.
    const size_t COLUMNS = 16;
    const size_t ROWS = 9;
    //  A capture card may send black as (16, 16, 16), a sum of 48.
    const double MAX_SUM = 60;
    const double MAX_STDDEV = 10;

    const size_t width = screen.width();
    const size_t height = screen.height();
    if (width < COLUMNS * 2 || height < ROWS * 2){
        return false;
    }
    for (size_t r = 0; r < ROWS; r++){
        const size_t min_y = height * r / ROWS;
        const size_t max_y = height * (r + 1) / ROWS;
        for (size_t c = 0; c < COLUMNS; c++){
            const size_t min_x = width * c / COLUMNS;
            const size_t max_x = width * (c + 1) / COLUMNS;
            if (!is_black(screen.sub_image(min_x, min_y, max_x - min_x, max_y - min_y), MAX_SUM, MAX_STDDEV)){
                return false;
            }
        }
    }
    return true;
}


class Test_BlackBorderDetector : public ImageUnitTest{
public:
    Test_BlackBorderDetector(const std::string& image, bool expected)
        : ImageUnitTest("CommonFramework::BlackBorderDetector - " + image, {image})
        , m_expected(expected)
    {}

    virtual UnitTestResult run_on_images(
        Logger& logger, CancellableScope& scope,
        const std::vector<ImageRGB32>& images
    ) const override{
        BlackBorderDetector detector;
        const ImageRGB32& image = images[0];
        return detector.detect(image) == m_expected;
    }

private:
    bool m_expected;
};


//  AIPlaysAll: a picture with something on it is not black all over, however
//  dark it is.
class Test_BlackAllOver : public ImageUnitTest{
public:
    Test_BlackAllOver(const std::string& image, bool expected)
        : ImageUnitTest("CommonFramework::BlackAllOver - " + image, {image})
        , m_expected(expected)
    {}

    virtual UnitTestResult run_on_images(
        Logger& logger, CancellableScope& scope,
        const std::vector<ImageRGB32>& images
    ) const override{
        return is_black_all_over(images[0]) == m_expected;
    }

private:
    bool m_expected;
};


namespace{

uint32_t test_grey(uint8_t value){
    return (uint32_t)Color(value, value, value);
}
ImageRGB32 test_picture(uint8_t value){
    ImageRGB32 image(1280, 720);
    image.fill(test_grey(value));
    return image;
}
void test_fill(ImageRGB32& image, size_t min_x, size_t min_y, size_t max_x, size_t max_y, uint8_t value){
    for (size_t y = min_y; y < max_y; y++){
        for (size_t x = min_x; x < max_x; x++){
            image.pixel(x, y) = test_grey(value);
        }
    }
}
//  A TV size of 90%: a scene in dark greys (20 and 32) with black around it.
ImageRGB32 test_dark_scene_with_border(){
    ImageRGB32 image = test_picture(0);
    for (size_t y = 36; y < 684; y += 36){
        for (size_t x = 64; x < 1216; x += 64){
            test_fill(image, x, y, x + 64, y + 36, (x / 64 + y / 36) % 2 == 0 ? 20 : 32);
        }
    }
    return image;
}

}


class Test_BlackAllOverGenerated : public UnitTest{
public:
    Test_BlackAllOverGenerated()
        : UnitTest("CommonFramework::BlackAllOver - generated pictures")
    {}

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        BlackBorderDetector detector;

        if (is_black_all_over(ImageRGB32()) || detector.detect(ImageRGB32())){
            return "no picture: neither black nor a border";
        }

        const ImageRGB32 black = test_picture(0);
        if (!is_black_all_over(black) || !detector.detect(black)){
            return "black (0): black all over";
        }

        //  Black as a card sends it that keeps the range of TV (16 to 235),
        //  with a little noise.
        ImageRGB32 noisy = test_picture(16);
        for (size_t y = 0; y < noisy.height(); y++){
            for (size_t x = 0; x < noisy.width(); x++){
                noisy.pixel(x, y) = test_grey((uint8_t)(15 + (x * 7 + y * 13) % 3));
            }
        }
        if (!is_black_all_over(noisy)){
            return "black (16) with noise: black all over";
        }

        const ImageRGB32 border = test_dark_scene_with_border();
        if (is_black_all_over(border) || !detector.detect(border)){
            return "a dark scene with a black border: a border, not black all over";
        }

        //  A loading icon of 16 x 16 pixels in the corner.
        ImageRGB32 icon = test_picture(0);
        test_fill(icon, 1200, 640, 1216, 656, 200);
        if (is_black_all_over(icon)){
            return "a small icon on black: not black all over";
        }

        const ImageRGB32 dark = test_picture(45);
        if (is_black_all_over(dark) || detector.detect(dark)){
            return "dark grey (45, the dark theme of the HOME menu): neither";
        }
        return true;
    }
};


//  AIPlaysAll: what StartProgramChecks::check_border() does with a picture that
//  changes while it looks.
class Test_CheckBorder : public UnitTest{
    //  Each look at the video gives the next picture; the last one stays.
    class Feed : public DummyVideoFeed{
    public:
        explicit Feed(std::vector<VideoSnapshot> pictures)
            : m_pictures(std::move(pictures))
        {}
        virtual VideoSnapshot snapshot_latest_blocking() override{
            const size_t index = m_looks < m_pictures.size() ? m_looks : m_pictures.size() - 1;
            m_looks++;
            return m_pictures[index];
        }
        size_t looks() const{ return m_looks; }

    private:
        std::vector<VideoSnapshot> m_pictures;
        size_t m_looks = 0;
    };

    //  The text of the error, or "" when the check lets the program start.
    static std::string error_of(Logger& logger, Feed& feed, std::chrono::milliseconds wait){
        DummyAudioFeed audio;
        StreamHistorySession history(logger);
        DummyVideoOverlay overlay;
        VideoStream stream(logger, audio, feed, history, overlay);
        try{
            StartProgramChecks::check_border(stream, wait);
        }catch (UserSetupError& e){
            return e.message();
        }
        return "";
    }

public:
    Test_CheckBorder()
        : UnitTest("CommonFramework::BlackAllOver - StartProgramChecks::check_border()")
    {}

    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        const std::chrono::milliseconds short_wait(300);
        const std::chrono::milliseconds long_wait(60000);   //  Not reached: a picture comes.
        const std::string border_text = "Black border detected!";
        const std::string black_text = "The picture is black all over";

        const VideoSnapshot none;
        const VideoSnapshot black(test_picture(0), WallClock::min());
        const VideoSnapshot border(test_dark_scene_with_border(), WallClock::min());
        const VideoSnapshot game(test_picture(120), WallClock::min());

        {
            Feed feed({game});
            if (!error_of(logger, feed, short_wait).empty() || feed.looks() != 1){
                return "a picture without a border: the program starts at once";
            }
        }
        {
            Feed feed({none});
            if (!error_of(logger, feed, short_wait).empty() || feed.looks() != 1){
                return "no video: not for this check, the program starts at once";
            }
        }
        {
            Feed feed({border});
            if (!error_of(logger, feed, long_wait).starts_with(border_text) || feed.looks() != 1){
                return "a border around a dark scene: said at once, as a border";
            }
        }
        {
            Feed feed({black});
            if (!error_of(logger, feed, short_wait).starts_with(black_text) || feed.looks() < 2){
                return "black that stays: looked at again, and said as black";
            }
        }
        {
            Feed feed({black, none, black, game});
            if (!error_of(logger, feed, long_wait).empty()){
                return "a picture that comes after black: the program starts";
            }
        }
        {
            //  A fade from black: the edges are dark for longer than the middle.
            Feed feed({black, border, border, game});
            if (!error_of(logger, feed, long_wait).empty()){
                return "a fade from black: the program starts";
            }
        }
        {
            Feed feed({black, border});
            if (!error_of(logger, feed, short_wait).starts_with(border_text)){
                return "a border after black: said as a border";
            }
        }
        return true;
    }
};


void add_tests_BlackBorderDetector(UnitTestDatabase& database){
    database.add<Test_BlackBorderDetector>("CommonFramework/BlackBorderDetector/Dark_SV_Crystal_False.png", false);
    database.add<Test_BlackAllOver>("CommonFramework/BlackBorderDetector/Dark_SV_Crystal_False.png", false);
    database.add<Test_BlackAllOver>("PokemonLA/BlackOutDetector/macOS_bright/BlackOut1_True.png", false);
    database.add<Test_BlackAllOver>("PokemonLA/BlackOutDetector/WinPowcxy/BlackOut_True.png", false);
    database.add<Test_BlackAllOver>("PokemonBDSP/MenuDetector/Synthetic_Black.png", true);
    database.add<Test_BlackAllOverGenerated>();
    database.add<Test_CheckBorder>();
}


}
