/*  Own HP Reader
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <algorithm>
#include <memory>
#include <tuple>
#include <utility>
#include <vector>
#include "Common/Cpp/Logging/AbstractLogger.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "CommonFramework/VideoPipeline/VideoOverlayScopes.h"
#include "CommonTools/Images/BinaryImage_FilterRgb32.h"
#include "CommonTools/OCR/OCR_NumberReader.h"
#include "Kernels/Waterfill/Kernels_Waterfill_Session.h"
#include "Tests/ImageUnitTest.h"
#include "Tests/TestUtils.h"
#include "PokemonSV_OwnHpReader.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSV{


namespace{

using Kernels::Waterfill::WaterfillObject;

//  From the place of the bar in a menu to its place during a turn.
const double MESSAGE_SHIFT_X = -0.0106;
const double MESSAGE_SHIFT_Y = +0.0520;


//  The bar is read many times per second. Not every digit has to be in the log.
class SilentLogger final : public Logger{
public:
    using Logger::log;
    virtual void log(const std::string&, Color, LogLevel) override{}
};


//  A slash has nothing in its top left corner and nothing in its bottom right corner.
bool is_slash(const WaterfillObject& object){
    const std::unique_ptr<Kernels::PackedBinaryMatrix_IB> matrix = object.packed_matrix();
    const size_t width = object.width();
    const size_t height = object.height();
    if (width * 4 < height){
        return false;
    }
    for (size_t y = 0; y < height * 2 / 5; y++){
        for (size_t x = 0; x < width * 2 / 5; x++){
            if (matrix->get(x, y) || matrix->get(width - 1 - x, height - 1 - y)){
                return false;
            }
        }
    }
    return true;
}

}


struct OwnHpReader::KnownDigit{
    size_t width;
    size_t height;
    std::vector<bool> pixels;
    int digit;
};


std::string OwnHp::to_str() const{
    return std::to_string(current) + "/" + std::to_string(max);
}


OwnHpReader::~OwnHpReader() = default;

//  Measured on the pictures of TerastallizingDetector (menu) and on a video of a battle with a
//  wild Pokemon (during a turn). The white frame of the bar is just outside the box.
OwnHpReader::OwnHpReader(Color color)
    : m_color(color)
    , m_box_menu(0.1100, 0.8776, 0.0870, 0.0290)
    , m_box_message(
        m_box_menu.x + MESSAGE_SHIFT_X, m_box_menu.y + MESSAGE_SHIFT_Y,
        m_box_menu.width, m_box_menu.height
    )
{}
void OwnHpReader::make_overlays(VideoOverlaySet& items) const{
    items.add(m_color, m_box_menu);
    items.add(m_color, m_box_message);
}
std::optional<OwnHp> OwnHpReader::read(const ImageViewRGB32& screen){
    for (const OwnHpPlace place : {OwnHpPlace::MENU, OwnHpPlace::MESSAGE}){
        const ImageViewRGB32 bar = extract_box_reference(
            screen, place == OwnHpPlace::MENU ? m_box_menu : m_box_message
        );
        //  The digits are white on green, orange, red or dark blue: the lowest of the three
        //  colors is high only in the digits.
        for (const uint8_t min_channel : {uint8_t(0xb0), uint8_t(0x90), uint8_t(0xd0)}){
            std::optional<OwnHp> hp = read_bar(bar, min_channel);
            if (hp){
                hp->place = place;
                return hp;
            }
        }
    }
    return std::nullopt;
}
std::optional<OwnHp> OwnHpReader::read_bar(const ImageViewRGB32& bar, uint8_t min_channel){
    PackedBinaryMatrix matrix = compress_rgb32_to_binary_min(bar, min_channel, min_channel, min_channel);

    //  The box is a bit higher than the digits.
    const size_t min_height = bar.height() * 13 / 20;

    std::vector<WaterfillObject> objects;
    {
        const auto session = Kernels::Waterfill::make_WaterfillSession(matrix);
        const auto iter = session->make_iterator(3);
        WaterfillObject object;
        while (iter->find_next(object, true)){
            //  A small piece is a digit that fell apart, so don't leave it out.
            if (object.height() < min_height || object.width() > object.height()){
                return std::nullopt;
            }
            objects.emplace_back(std::move(object));
        }
    }
    std::sort(
        objects.begin(), objects.end(),
        [](const WaterfillObject& a, const WaterfillObject& b){ return a.min_x < b.min_x; }
    );

    //  A gap is a digit that was not bright enough. The space between two 1s is just over half of
    //  this height, and a lost digit leaves more than the whole of it.
    for (size_t c = 1; c < objects.size(); c++){
        if (objects[c].min_x > objects[c - 1].max_x + min_height * 3 / 4){
            return std::nullopt;
        }
    }

    //  One slash, with 1 to 3 digits on each side.
    size_t slashes = 0;
    size_t slash = 0;
    for (size_t c = 0; c < objects.size(); c++){
        if (is_slash(objects[c])){
            slashes++;
            slash = c;
        }
    }
    if (slashes != 1 || slash < 1 || slash > 3 || objects.size() < slash + 2 || objects.size() > slash + 4){
        return std::nullopt;
    }

    int current = 0;
    int max = 0;
    for (size_t c = 0; c < objects.size(); c++){
        if (c == slash){
            continue;
        }
        const int digit = read_digit(bar, min_channel, objects[c]);
        if (digit < 0){
            return std::nullopt;
        }
        int& number = c < slash ? current : max;
        number = number * 10 + digit;
    }
    if (max == 0 || current > max){
        return std::nullopt;
    }
    return OwnHp{uint16_t(current), uint16_t(max), OwnHpPlace::MENU};
}
int OwnHpReader::read_digit(
    const ImageViewRGB32& bar, uint8_t min_channel,
    const WaterfillObject& object
){
    const size_t width = object.width();
    const size_t height = object.height();
    const std::unique_ptr<Kernels::PackedBinaryMatrix_IB> matrix = object.packed_matrix();

    std::vector<bool> pixels;
    pixels.reserve(width * height);
    for (size_t y = 0; y < height; y++){
        for (size_t x = 0; x < width; x++){
            pixels.push_back(matrix->get(x, y));
        }
    }

    //  The same digit in the same place gives almost the same pixels. Two digits that look alike
    //  (3 and 8, 5 and 6) differ by a lot more than this.
    for (const KnownDigit& known : m_known_digits){
        if (known.width != width || known.height != height){
            continue;
        }
        size_t different = 0;
        for (size_t c = 0; c < pixels.size(); c++){
            different += pixels[c] != known.pixels[c];
        }
        if (different * 25 <= object.area){
            return known.digit;
        }
    }

    SilentLogger logger;
    const int digit = OCR::read_number_waterfill(
        logger,
        bar.sub_image(object.min_x, object.min_y, width, height),
        0xff000000 | (uint32_t(min_channel) * 0x010101), 0xffffffff
    );
    if (digit < 0 || digit > 9){
        return -1;
    }
    if (m_known_digits.size() < 100){
        m_known_digits.emplace_back(KnownDigit{width, height, std::move(pixels), digit});
    }
    return digit;
}


namespace{

class Test_OwnHpReader : public ImageUnitTest{
public:
    //  With MESSAGE, the bar of the picture is moved to where it stands during a turn: there is
    //  no test picture of that.
    Test_OwnHpReader(const std::string& image, OwnHp expected)
        : ImageUnitTest(
            std::string("PokemonSV::OwnHpReader - ") +
            (expected.place == OwnHpPlace::MENU ? "menu - " : "message - ") + image,
            {image}
        )
        , m_expected(expected)
    {}

    virtual UnitTestResult run_on_images(
        Logger&, CancellableScope&, const std::vector<ImageRGB32>& images
    ) const override{
        ImageRGB32 screen = images[0].copy();
        if (m_expected.place == OwnHpPlace::MESSAGE){
            move_bar(screen);
        }
        const std::optional<OwnHp> actual = OwnHpReader().read(screen);
        TEST_RESULT_COMPONENT_EQUAL_STR(
            actual ? actual->to_str() : std::string("nothing"), m_expected.to_str(), "HP"
        );
        TEST_RESULT_COMPONENT_EQUAL_STR(int(actual->place), int(m_expected.place), "place");
        return true;
    }

private:
    static void move_bar(ImageRGB32& screen){
        const size_t width = screen.width();
        const size_t height = screen.height();
        const size_t start_x = size_t(0.040 * double(width));
        const size_t end_x = size_t(0.210 * double(width));
        const size_t start_y = size_t(0.870 * double(height));
        const size_t bar_height = size_t(0.045 * double(height));
        const size_t left = size_t(-MESSAGE_SHIFT_X * double(width) + 0.5);
        const size_t down = size_t(MESSAGE_SHIFT_Y * double(height) + 0.5);
        for (size_t y = start_y; y < start_y + bar_height; y++){
            for (size_t x = start_x; x < end_x; x++){
                screen.pixel(x - left, y + down) = screen.pixel(x, y);
                screen.pixel(x, y) = 0xff202030;
            }
        }
    }

    OwnHp m_expected;
};

//  One reader for a row of pictures: the digits that it knows from one must not give a wrong
//  number in the next.
class Test_OwnHpReader_OneReader : public ImageUnitTest{
public:
    Test_OwnHpReader_OneReader(std::vector<std::string> images, std::vector<std::string> expected)
        : ImageUnitTest("PokemonSV::OwnHpReader - one reader for all pictures", std::move(images))
        , m_expected(std::move(expected))
    {}

    virtual UnitTestResult run_on_images(
        Logger&, CancellableScope&, const std::vector<ImageRGB32>& images
    ) const override{
        OwnHpReader reader;
        for (size_t round = 0; round < 2; round++){
            for (size_t c = 0; c < images.size(); c++){
                const std::optional<OwnHp> actual = reader.read(images[c]);
                TEST_RESULT_COMPONENT_EQUAL_STR(
                    actual ? actual->to_str() : std::string("nothing"), m_expected[c],
                    "picture " + std::to_string(c + 1)
                );
            }
        }
        return true;
    }

private:
    std::vector<std::string> m_expected;
};

//  405/422 with a 0 that is not there, or that fell apart: this must not be 45/422.
class Test_OwnHpReader_LostDigit : public ImageUnitTest{
public:
    Test_OwnHpReader_LostDigit(const std::string& image)
        : ImageUnitTest("PokemonSV::OwnHpReader - lost digit - " + image, {image})
    {}

    virtual UnitTestResult run_on_images(
        Logger&, CancellableScope&, const std::vector<ImageRGB32>& images
    ) const override{
        for (const size_t keep : {size_t(0), size_t(3)}){
            ImageRGB32 screen = images[0].copy();
            for (size_t y = 948; y < 980; y++){
                for (size_t x = 267; x < 285; x++){
                    if (y % 6 >= keep){
                        screen.pixel(x, y) = 0xff09bd14;
                    }
                }
            }
            const std::optional<OwnHp> actual = OwnHpReader().read(screen);
            TEST_RESULT_COMPONENT_EQUAL_STR(
                actual ? actual->to_str() : std::string("nothing"), std::string("nothing"),
                "rows of the digit that are left: " + std::to_string(keep)
            );
        }
        return true;
    }
};

//  319/422 with a second 1 over the 9: two 1s have the widest space between them.
class Test_OwnHpReader_TwoOnes : public ImageUnitTest{
public:
    Test_OwnHpReader_TwoOnes(const std::string& image)
        : ImageUnitTest("PokemonSV::OwnHpReader - two ones - " + image, {image})
    {}

    virtual UnitTestResult run_on_images(
        Logger&, CancellableScope&, const std::vector<ImageRGB32>& images
    ) const override{
        ImageRGB32 screen = images[0].copy();
        for (size_t y = 948; y < 980; y++){
            for (size_t x = 267; x < 285; x++){
                screen.pixel(x + 18, y) = screen.pixel(x, y);
            }
        }
        const std::optional<OwnHp> actual = OwnHpReader().read(screen);
        TEST_RESULT_COMPONENT_EQUAL_STR(
            actual ? actual->to_str() : std::string("nothing"), std::string("311/422"), "HP"
        );
        return true;
    }
};

class Test_NoOwnHp : public ImageUnitTest{
public:
    Test_NoOwnHp(const std::string& image)
        : ImageUnitTest("PokemonSV::OwnHpReader - no bar - " + image, {image})
    {}

    virtual UnitTestResult run_on_images(
        Logger&, CancellableScope&, const std::vector<ImageRGB32>& images
    ) const override{
        const std::optional<OwnHp> actual = OwnHpReader().read(images[0]);
        TEST_RESULT_COMPONENT_EQUAL_STR(
            actual ? actual->to_str() : std::string("nothing"), std::string("nothing"), "HP"
        );
        return true;
    }
};

}


void add_tests_OwnHpReader(UnitTestDatabase& database){
    const std::string RAID = "PokemonSV/TerastallizingDetector/";
    std::vector<std::string> images;
    std::vector<std::string> expected;
    for (const auto& [name, current, max] : std::vector<std::tuple<std::string, uint16_t, uint16_t>>{
        {"720p_tera_eleTerrainOverlap2_True.png", uint16_t(388), uint16_t(422)},
        {"French_Already_Did_False.jpg", uint16_t(305), uint16_t(342)},
        {"French_Not_Ready_False.jpg", uint16_t(294), uint16_t(342)},
        {"French_True.jpg", uint16_t(330), uint16_t(342)},
        {"tera_eleTerrainOverlap1_False.png", uint16_t(382), uint16_t(422)},
        {"tera_eleTerrainOverlap2_False.png", uint16_t(405), uint16_t(422)},
        {"tera_eleTerrainOverlap_Sandstorm_True.png", uint16_t(319), uint16_t(422)},
    }){
        database.add<Test_OwnHpReader>(RAID + name, OwnHp{current, max, OwnHpPlace::MENU});
        database.add<Test_OwnHpReader>(RAID + name, OwnHp{current, max, OwnHpPlace::MESSAGE});
        images.emplace_back(RAID + name);
        expected.emplace_back(OwnHp{current, max, OwnHpPlace::MENU}.to_str());
    }
    database.add<Test_OwnHpReader_OneReader>(std::move(images), std::move(expected));
    database.add<Test_OwnHpReader_LostDigit>(RAID + "tera_eleTerrainOverlap2_False.png");
    database.add<Test_OwnHpReader_TwoOnes>(RAID + "tera_eleTerrainOverlap_Sandstorm_True.png");
    database.add<Test_NoOwnHp>("PokemonSV/OverworldDetector/ZeroGateDay_True.png");
    database.add<Test_NoOwnHp>("PokemonSV/OverworldDetector/ZeroGateNight_True.png");
    database.add<Test_NoOwnHp>("PokemonSV/MapDetector/ZeroGate_True_True.png");
}


}
}
}
