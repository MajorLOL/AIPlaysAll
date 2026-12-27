/*  Black Border Detector
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <algorithm>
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


namespace{

//  Looks from one edge of the picture inwards.
struct EdgeLook{
    double black;   //  How much of the picture is black there, before the first line with something on it.
    double line;    //  How much one line is.
    bool sharp;     //  The picture begins there at once, not little by little.
};
enum class Edge{ LEFT, RIGHT, TOP, BOTTOM };

EdgeLook look_from_edge(const ImageViewRGB32& screen, Edge edge, uint32_t black_sum){
    const double FIRST = 0.003;         //  Of the picture. BlackBorderDetector looked at what is before it.
    const double LAST = 0.06;           //  A screen size of 90% has 0.05.
    const double SOMETHING = 0.01;      //  Of the line.
    const double PICTURE = 0.03;        //  Of the line.
    const size_t BLUR = 2;              //  The lines in which the picture may begin.
    //  Room for the noise that a card with MJPEG leaves next to the picture.
    const uint32_t NOISE = 45;

    const bool columns = edge == Edge::LEFT || edge == Edge::RIGHT;
    const bool from_the_end = edge == Edge::RIGHT || edge == Edge::BOTTOM;
    const size_t lines = columns ? screen.width() : screen.height();
    const size_t length = columns ? screen.height() : screen.width();

    //  How much of a line is not black, and how bright that is.
    struct Line{
        double part = 0;
        double light = 0;
    };
    auto look = [&](size_t line){
        const size_t index = from_the_end ? lines - 1 - line : line;
        size_t count = 0;
        uint64_t light = 0;
        for (size_t c = 0; c < length; c++){
            const Color color(columns ? screen.pixel(index, c) : screen.pixel(c, index));
            const uint32_t sum = (uint32_t)color.red() + color.green() + color.blue();
            if (sum > black_sum + NOISE){
                count++;
                light += sum - black_sum;
            }
        }
        return Line{(double)count / (double)length, (double)light / (double)length};
    };

    const size_t end = (size_t)((double)lines * LAST);
    size_t line = (size_t)((double)lines * FIRST);
    while (line < end && look(line).part < SOMETHING){
        line++;
    }
    const Line picture = look(line + BLUR);
    const Line further = look(line + lines / 100);
    return EdgeLook{
        (double)line / (double)lines,
        1. / (double)lines,
        line < end && picture.part >= PICTURE && picture.light >= further.light * 0.7
    };
}

}

bool is_screen_size_border(const ImageViewRGB32& screen){
    if (screen.width() < 640 || screen.height() < 360){
        return false;
    }

    //  What black is depends on the capture card: (0, 0, 0) to (16, 16, 16).
    const double black = image_stats(
        extract_box_reference(screen, ImageFloatBox(0.001, 0.001, 0.997, 0.002))
    ).average.sum();
    if (black > 60){
        return false;
    }
    const uint32_t black_sum = (uint32_t)(black + 0.5);

    const EdgeLook edges[] = {
        look_from_edge(screen, Edge::LEFT, black_sum),
        look_from_edge(screen, Edge::RIGHT, black_sum),
        look_from_edge(screen, Edge::TOP, black_sum),
        look_from_edge(screen, Edge::BOTTOM, black_sum),
    };
    double border = 1;
    for (const EdgeLook& edge : edges){
        border = std::min(border, edge.black);
    }

    //  1% of the screen size is 0.005 on each side: 10 columns and 5 rows at
    //  1080p. One side may have more black: the bar with the buttons at the
    //  bottom of a menu, the sky at night.
    size_t same = 0;
    for (const EdgeLook& edge : edges){
        if (edge.sharp && edge.black <= border + 0.0005 + 2 * edge.line){
            same++;
        }
    }
    return same >= 3 && border > 0.004 && border < 0.053;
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


//  AIPlaysAll: a picture of a game is no screen size below 100%, and the same
//  picture on a console with a smaller screen size is.
class Test_ScreenSizeBorder : public ImageUnitTest{
public:
    Test_ScreenSizeBorder(const std::string& image, bool test_smaller_sizes)
        : ImageUnitTest("CommonFramework::ScreenSizeBorder - " + image, {image})
        , m_test_smaller_sizes(test_smaller_sizes)
    {}

    virtual UnitTestResult run_on_images(
        Logger& logger, CancellableScope& scope,
        const std::vector<ImageRGB32>& images
    ) const override{
        const ImageRGB32& image = images[0];
        BlackBorderDetector detector;
        if (detector.detect(image) && is_screen_size_border(image)){
            return "100%: taken for a smaller screen size";
        }
        if (!m_test_smaller_sizes){
            return true;
        }
        for (size_t percent = 90; percent < 100; percent++){
            const ImageRGB32 smaller = image.scale_to(
                (image.width() * percent + 50) / 100,
                (image.height() * percent + 50) / 100
            );
            //  Also as a card sends it that keeps the range of TV (16 to 235).
            for (bool tv_range : {false, true}){
                ImageRGB32 screen(image.width(), image.height());
                screen.fill(tv_range ? to_tv_range(0xff000000) : 0xff000000);
                const size_t min_x = (image.width() - smaller.width()) / 2;
                const size_t min_y = (image.height() - smaller.height()) / 2;
                for (size_t y = 0; y < smaller.height(); y++){
                    for (size_t x = 0; x < smaller.width(); x++){
                        const uint32_t pixel = smaller.pixel(x, y);
                        screen.pixel(min_x + x, min_y + y) = tv_range ? to_tv_range(pixel) : pixel;
                    }
                }
                if (!detector.detect(screen) || !is_screen_size_border(screen)){
                    return std::to_string(percent) + "%: not recognized";
                }
            }
        }
        return true;
    }

private:
    static uint32_t to_tv_range(uint32_t pixel){
        const Color color(pixel);
        return (uint32_t)Color(
            (uint8_t)(16 + color.red() * 219 / 255),
            (uint8_t)(16 + color.green() * 219 / 255),
            (uint8_t)(16 + color.blue() * 219 / 255)
        );
    }

    bool m_test_smaller_sizes;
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
//  A dark scene with black edges on a TV size of 100%: something is lit in the
//  middle, and it does not come as close to the edge on every side.
ImageRGB32 test_dark_scene_without_border(){
    ImageRGB32 image = test_picture(0);
    test_fill(image, 30, 40, 1240, 560, 60);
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
        const VideoSnapshot dark_scene(test_dark_scene_without_border(), WallClock::min());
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
        {
            Feed feed({dark_scene});
            if (!error_of(logger, feed, short_wait).empty() || feed.looks() < 2){
                return "a dark scene with black edges: looked at again, and the program starts";
            }
        }
        {
            Feed feed({dark_scene, black, black, black, game});
            if (!error_of(logger, feed, long_wait).empty()){
                return "a dark scene that fades to black and comes back: the program starts";
            }
        }
        {
            Feed feed({dark_scene, border});
            if (!error_of(logger, feed, short_wait).starts_with(border_text)){
                return "a border that shows after a dark scene: said as a border";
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
    database.add<Test_ScreenSizeBorder>("CommonFramework/BlackBorderDetector/Dark_SV_Crystal_False.png", true);
    database.add<Test_ScreenSizeBorder>("PokemonSV/OverworldDetector/ZeroGateDay_2_True.png", true);
    database.add<Test_ScreenSizeBorder>("PokemonSwSh/RotomPhoneMenuArrowFinder/Map_5.png", true);
    database.add<Test_ScreenSizeBorder>("PokemonLA/MMOSpriteMatcher/WinShadowCast/MMO_Region_Fieldlands.png", false);
    database.add<Test_ScreenSizeBorder>("PokemonLA/BlackOutDetector/WinPowcxy/BlackOut_True.png", false);
    database.add<Test_ScreenSizeBorder>("PokemonFRLG/Party/Party_2.png", false);
    database.add<Test_ScreenSizeBorder>("PokemonBDSP/MenuDetector/Synthetic_Black.png", false);
    database.add<Test_CheckBorder>();
}


}
