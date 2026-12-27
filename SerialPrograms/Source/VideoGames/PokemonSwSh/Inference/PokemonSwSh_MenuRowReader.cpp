/*  Menu Row Reader
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  AIPlaysAll: the text beside the arrow of a list, such as the shop, the bag or "Yes / No".
 */

#include <algorithm>
#include "Common/Cpp/Color.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "CommonFramework/VideoPipeline/VideoOverlay.h"
#include "CommonTools/Images/ImageFilter.h"
#include "CommonTools/Images/ImageManip.h"
#include "CommonTools/OCR/OCR_Routines.h"
#include "Tests/ImageUnitTest.h"
#include "Tests/TestUtils.h"
#include "PokemonSwSh_DialogMenuDetector.h"
#include "PokemonSwSh_MenuRowReader.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{


namespace{

//  The black bar behind the chosen row of a talk is 0.062 high. Stay inside it.
constexpr double HALF_HEIGHT = 0.0225;

std::string one_line(const std::string& text){
    std::string ret;
    for (char ch : text){
        if (ch == '\r' || ch == '\n'){
            ch = ' ';
        }
        if (ch == ' ' && (ret.empty() || ret.back() == ' ')){
            continue;
        }
        ret += ch;
    }
    while (!ret.empty() && ret.back() == ' '){
        ret.pop_back();
    }
    return ret;
}

}


ImageFloatBox menu_row_text_box(const ImageFloatBox& arrow, double right, double skip){
    double left = arrow.x + arrow.width + 0.002 + skip;
    double middle = arrow.y + arrow.height * 0.5;
    return ImageFloatBox(left, middle - HALF_HEIGHT, std::max(right - left, 0.01), 2 * HALF_HEIGHT);
}

std::vector<std::string> read_menu_row(
    Logger& logger, Language language,
    const ImageViewRGB32& screen, const ImageFloatBox& arrow, double right, double skip
){
    ImageViewRGB32 row = extract_box_reference(screen, menu_row_text_box(arrow, right, skip));

    std::vector<std::string> ret;
    auto add = [&](const char* name, const ImageViewRGB32& image){
        std::string text = one_line(OCR::ocr_read(language, image));
        logger.log("Text beside the arrow (" + std::string(name) + "): \"" + text + "\"", COLOR_BLUE);
        if (!text.empty() && std::find(ret.begin(), ret.end(), text) == ret.end()){
            ret.emplace_back(std::move(text));
        }
    };
    add("white", pad_image(to_blackwhite_rgb32_range(row, true, 0xffa0a0a0, 0xffffffff), 10, 0xffffffff));
    add("black", pad_image(to_blackwhite_rgb32_range(row, true, 0xff000000, 0xff606060), 10, 0xffffffff));
    add("as it is", row);
    return ret;
}




class Test_MenuRowReader : public ImageUnitTest{
public:
    Test_MenuRowReader(const std::string& image, Language language, std::string expected)
        : ImageUnitTest("PokemonSwSh::MenuRowReader - " + image, {image})
        , m_language(language)
        , m_expected(std::move(expected))
    {
        m_memory += PADDLE_OCR_SINGLE_LINE_MEMORY_ESTIMATE;
    }

    virtual UnitTestResult run_on_images(
        Logger& logger, CancellableScope& scope,
        const std::vector<ImageRGB32>& images
    ) const override{
        DummyVideoOverlay overlay;
        DialogMenuDetector detector(overlay);
        TEST_RESULT_EQUAL_STR(detector.detect(images[0]), true);
        std::vector<std::string> readings = read_menu_row(logger, m_language, images[0], detector.arrow(), 0.815);
        std::string all;
        for (const std::string& text : readings){
            if (text == m_expected){
                return true;
            }
            all += "\"" + text + "\" ";
        }
        return "Read: " + all;
    }

private:
    Language m_language;
    std::string m_expected;
};

void add_tests_MenuRowReader(UnitTestDatabase& database){
    database.add<Test_MenuRowReader>("PokemonSwSh/RetrieveEggArrowFinder/macOS_bright/Take_Egg_True.png", Language::English, "Yes");
    database.add<Test_MenuRowReader>("PokemonSwSh/RetrieveEggArrowFinder/macOS_bright/Take_Back_False.png", Language::English, "I'd like to take my Pok\u00e9mon back");
    database.add<Test_MenuRowReader>("PokemonSwSh/RetrieveEggArrowFinder/German_False.png", Language::German, "Pok\u00e9mon abholen");
    database.add<Test_MenuRowReader>("PokemonSwSh/RetrieveEggArrowFinder/JPN_True.png", Language::Japanese, "\u306f\u3044");
}


}
}
}
