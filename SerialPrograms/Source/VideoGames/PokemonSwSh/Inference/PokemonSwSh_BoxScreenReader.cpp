/*  Box Screen Reader
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  AIPlaysAll: what the boxes say about the box that is open and about the Pokemon under the cursor.
 */

#include <algorithm>
#include <cmath>
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/ImageTools/ImageStats.h"
#include "CommonFramework/ImageTypes/BinaryImage.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "CommonTools/Images/BinaryImage_FilterRgb32.h"
#include "CommonTools/Images/ImageFilter.h"
#include "CommonTools/Images/ImageManip.h"
#include "CommonTools/OCR/OCR_Routines.h"
#include "CommonTools/OCR/OCR_StringMatchResult.h"
#include "Pokemon/Inference/Pokemon_NameReader.h"
#include "Tests/ImageUnitTest.h"
#include "Tests/TestUtils.h"
#include "PokemonSwSh_BoxEggDetector.h"
#include "PokemonSwSh_BoxScreenReader.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{


namespace{

const ImageFloatBox BOX_NAME(0.365, 0.104, 0.220, 0.043);
const ImageFloatBox NAME_BAR(0.690, 0.030, 0.300, 0.050);
const ImageFloatBox SPECIES(0.760, 0.080, 0.150, 0.064);
const ImageFloatBox HELD_ITEM(0.777, 0.613, 0.212, 0.044);
//  The dark side of the first of the three views, left of its icon.
const ImageFloatBox FIRST_VIEW(0.3833, 0.010, 0.0026, 0.030);

constexpr uint8_t MAX_TEXT_COLOR = 110;

std::string read_line(Language language, const ImageViewRGB32& screen, const ImageFloatBox& box){
    std::string text = OCR::ocr_read(language, pad_image(
        to_blackwhite_rgb32_range(
            extract_box_reference(screen, box),
            true,
            0xff000000, 0xff808080
        ),
        10, 0xffffffff
    ));
    while (!text.empty() && (text.back() == '\n' || text.back() == '\r' || text.back() == ' ')){
        text.pop_back();
    }
    return text;
}

}



TextShape::TextShape(const ImageViewRGB32& screen, const ImageFloatBox& box)
    : m_scale((double)screen.height() / 1080.0)
{
    PackedBinaryMatrix matrix = compress_rgb32_to_binary_max(
        extract_box_reference(screen, box), MAX_TEXT_COLOR, MAX_TEXT_COLOR, MAX_TEXT_COLOR
    );
    size_t min_x = SIZE_MAX, max_x = 0, min_y = SIZE_MAX, max_y = 0;
    for (size_t y = 0; y < matrix.height(); y++){
        for (size_t x = 0; x < matrix.width(); x++){
            if (matrix.get(x, y)){
                min_x = std::min(min_x, x);
                max_x = std::max(max_x, x);
                min_y = std::min(min_y, y);
                max_y = std::max(max_y, y);
                m_count++;
            }
        }
    }
    if (m_count == 0){
        return;
    }
    m_width = max_x - min_x + 1;
    m_height = max_y - min_y + 1;
    m_pixels.resize(m_width * m_height);
    for (size_t y = 0; y < m_height; y++){
        for (size_t x = 0; x < m_width; x++){
            m_pixels[y * m_width + x] = matrix.get(min_x + x, min_y + y);
        }
    }
}
bool TextShape::get(ptrdiff_t x, ptrdiff_t y) const{
    if (x < 0 || y < 0 || x >= (ptrdiff_t)m_width || y >= (ptrdiff_t)m_height){
        return false;
    }
    return m_pixels[(size_t)y * m_width + (size_t)x];
}
size_t TextShape::missing_in(const TextShape& other) const{
    size_t missing = 0;
    for (ptrdiff_t y = 0; y < (ptrdiff_t)m_height; y++){
        for (ptrdiff_t x = 0; x < (ptrdiff_t)m_width; x++){
            if (!get(x, y)){
                continue;
            }
            bool found = false;
            for (ptrdiff_t dy = -1; dy <= 1 && !found; dy++){
                for (ptrdiff_t dx = -1; dx <= 1 && !found; dx++){
                    found = other.get(x + dx, y + dy);
                }
            }
            missing += found ? 0 : 1;
        }
    }
    return missing;
}
bool TextShape::same_as(const TextShape& other) const{
    if (m_count == 0 || other.m_count == 0){
        return m_count == other.m_count;
    }
    if (std::abs(width() - other.width()) > 3 || std::abs(height() - other.height()) > 3){
        return false;
    }
    return missing_in(other) * 50 <= m_count && other.missing_in(*this) * 50 <= other.m_count;
}



bool is_sort_pokemon_view(const ImageViewRGB32& screen){
    ImageStats stats = image_stats(extract_box_reference(screen, FIRST_VIEW));
    return stats.average.sum() < 240 && stats.stddev.sum() < 60;
}

TextShape read_box_name_shape(const ImageViewRGB32& screen){
    return TextShape(screen, BOX_NAME);
}
std::string read_box_name(Logger& logger, Language language, const ImageViewRGB32& screen){
    std::string name = read_line(language, screen, BOX_NAME);
    logger.log("Name of the box: \"" + name + "\"", COLOR_BLUE);
    return name;
}

bool is_box_panel_visible(const ImageViewRGB32& screen){
    //  The same check as change_view_to_stats_or_judge().
    return image_stats(extract_box_reference(screen, NAME_BAR)).stddev.sum() > 50;
}

std::string read_box_species(Logger& logger, Language language, const ImageViewRGB32& screen){
    using Pokemon::PokemonNameReader;
    OCR::StringMatchResult result = PokemonNameReader::instance().read_substring(
        logger, language,
        extract_box_reference(screen, SPECIES),
        OCR::BLACK_TEXT_FILTERS()
    );
    result.log(logger, PokemonNameReader::MAX_LOG10P);
    if (result.results.size() != 1){
        return "";
    }
    return result.results.begin()->second.token;
}

HeldItem read_held_item(const ImageViewRGB32& screen){
    HeldItem ret;
    ret.text = TextShape(screen, HELD_ITEM);
    double width = ret.text.width();
    double height = ret.text.height();
    if (width >= 8 && width <= 36 && height >= 1 && height <= 10){
        ret.state = HeldItemState::NOTHING;
    }else if (width >= 20 && height >= 17){
        ret.state = HeldItemState::ITEM;
    }
    return ret;
}
std::string read_held_item_name(Logger& logger, Language language, const ImageViewRGB32& screen){
    std::string name = read_line(language, screen, HELD_ITEM);
    logger.log("Held item: \"" + name + "\"", COLOR_BLUE);
    return name;
}




class Test_BoxScreenReader : public ImageUnitTest{
public:
    //  Empty texts are not checked.
    Test_BoxScreenReader(
        const std::string& image, Language language,
        std::string species, HeldItemState held_state, std::string held_item, std::string box_name
    )
        : ImageUnitTest("PokemonSwSh::BoxScreenReader - " + image, {image})
        , m_language(language)
        , m_species(std::move(species))
        , m_held_state(held_state)
        , m_held_item(std::move(held_item))
        , m_box_name(std::move(box_name))
    {
        m_memory += PADDLE_OCR_SINGLE_LINE_MEMORY_ESTIMATE;
    }

    virtual UnitTestResult run_on_images(
        Logger& logger, CancellableScope& scope,
        const std::vector<ImageRGB32>& images
    ) const override{
        const ImageRGB32& screen = images[0];
        TEST_RESULT_COMPONENT_EQUAL_STR(is_box_panel_visible(screen), true, "panel");
        TEST_RESULT_COMPONENT_EQUAL_STR(is_sort_pokemon_view(screen), true, "view");
        TEST_RESULT_COMPONENT_EQUAL_STR((int)read_held_item(screen).state, (int)m_held_state, "held item");
        TEST_RESULT_COMPONENT_EQUAL_STR(read_box_species(logger, m_language, screen), m_species, "species");
        if (!m_held_item.empty()){
            TEST_RESULT_COMPONENT_EQUAL_STR(read_held_item_name(logger, m_language, screen), m_held_item, "held item");
        }
        if (!m_box_name.empty()){
            TEST_RESULT_COMPONENT_EQUAL_STR(read_box_name(logger, m_language, screen), m_box_name, "box name");
        }
        return true;
    }

private:
    Language m_language;
    std::string m_species;
    HeldItemState m_held_state;
    std::string m_held_item;
    std::string m_box_name;
};

class Test_BoxScreenReader_SameText : public ImageUnitTest{
public:
    Test_BoxScreenReader_SameText(const std::string& name, std::vector<std::string> images, bool same_item, bool same_box)
        : ImageUnitTest("PokemonSwSh::BoxScreenReader - same text: " + name, std::move(images))
        , m_same_item(same_item)
        , m_same_box(same_box)
    {
        m_memory += MAX_TEST_IMAGE_RGB32_BYTES;
    }
    virtual UnitTestResult run_on_images(
        Logger& logger, CancellableScope& scope,
        const std::vector<ImageRGB32>& images
    ) const override{
        TEST_RESULT_COMPONENT_EQUAL_STR(
            read_held_item(images[0]).text.same_as(read_held_item(images[1]).text), m_same_item, "same item"
        );
        TEST_RESULT_COMPONENT_EQUAL_STR(
            read_box_name_shape(images[0]).same_as(read_box_name_shape(images[1])), m_same_box, "same box"
        );
        return true;
    }

private:
    bool m_same_item;
    bool m_same_box;
};

class Test_BoxScreenReader_Eggs : public ImageUnitTest{
public:
    //  "eggs": 30 characters, o is an egg.
    Test_BoxScreenReader_Eggs(const std::string& image, std::string eggs)
        : ImageUnitTest("PokemonSwSh::BoxScreenReader - eggs in " + image, {image})
        , m_eggs(std::move(eggs))
    {}
    virtual UnitTestResult run_on_images(
        Logger& logger, CancellableScope& scope,
        const std::vector<ImageRGB32>& images
    ) const override{
        std::string found;
        for (uint8_t row = 0; row < 5; row++){
            for (uint8_t column = 0; column < 6; column++){
                BoxEggDetector egg(SlotLocation::BOX, row, 100, COLOR_BLUE, column);
                found += egg.detect(images[0]) ? 'o' : '.';
            }
        }
        TEST_RESULT_EQUAL_STR(found, m_eggs);
        return true;
    }

private:
    std::string m_eggs;
};

void add_tests_BoxScreenReader(UnitTestDatabase& database){
    const std::string GENDER = "PokemonSwSh/BoxGenderDetector/";
    const std::string SHINY = "PokemonSwSh/BoxShinySymbolDetector/";
    const HeldItemState NOTHING = HeldItemState::NOTHING;
    const HeldItemState ITEM = HeldItemState::ITEM;
    database.add<Test_BoxScreenReader>(GENDER + "Switch/Centiskorch_2.jpg", Language::English, "centiskorch", NOTHING, "", "");
    database.add<Test_BoxScreenReader>(GENDER + "Switch/Claydol_3.jpg", Language::English, "claydol", NOTHING, "", "");
    database.add<Test_BoxScreenReader>(GENDER + "WinMyPin/Gardevoir_2.png", Language::English, "gardevoir", NOTHING, "", "");
    database.add<Test_BoxScreenReader>(GENDER + "WinNoNameBrand/Gardevoir_2.png", Language::English, "gardevoir", ITEM, "Choice Specs", "Box 32");
    database.add<Test_BoxScreenReader>(GENDER + "WinNoNameBrand/Urshifu_1.png", Language::English, "urshifu", NOTHING, "", "Box 32");
    database.add<Test_BoxScreenReader>(GENDER + "WinNoNameBrand/Zigzagoon_2.png", Language::Japanese, "zigzagoon", NOTHING, "", "");
    database.add<Test_BoxScreenReader>(GENDER + "WinNoNameBrand/Thwackey_1.png", Language::Japanese, "thwackey", ITEM, "\u304d\u305b\u304d\u306e\u30bf\u30cd", "");
    database.add<Test_BoxScreenReader>(GENDER + "macOS_bright/Female_2.png", Language::English, "scorbunny", NOTHING, "", "");
    database.add<Test_BoxScreenReader>(SHINY + "macOS_bright/Drifblim_Jpn_False.jpg", Language::English, "drifblim", NOTHING, "", "");
    database.add<Test_BoxScreenReader>(SHINY + "macOS_bright/Nuzleaf_True.jpg", Language::English, "nuzleaf", NOTHING, "", "");
    database.add<Test_BoxScreenReader>(SHINY + "WinMyPin/Lilligant_True.png", Language::English, "lilligant", ITEM, "Choice Specs", "");
    database.add<Test_BoxScreenReader>("PokemonSwSh/StoragePokemonMenuArrowFinder/French_False.png", Language::French, "bounsweet", NOTHING, "", "");

    const std::string EGGS = "o....." "o....." "o....." "o....." "o.....";
    const std::string NO_EGGS(30, '.');
    database.add<Test_BoxScreenReader_Eggs>(SHINY + "macOS_bright/Drifblim_Jpn_False.jpg", EGGS);
    database.add<Test_BoxScreenReader_Eggs>("PokemonSwSh/StoragePokemonMenuArrowFinder/French_False.png", EGGS);
    database.add<Test_BoxScreenReader_Eggs>(GENDER + "Switch/Centiskorch_2.jpg", NO_EGGS);
    database.add<Test_BoxScreenReader_Eggs>(GENDER + "WinMyPin/Gardevoir_2.png", NO_EGGS);
    database.add<Test_BoxScreenReader_Eggs>(GENDER + "WinNoNameBrand/Zigzagoon_2.png", NO_EGGS);

    database.add<Test_BoxScreenReader_SameText>("two of a party", std::vector<std::string>{
        GENDER + "WinNoNameBrand/Gardevoir_2.png", GENDER + "WinNoNameBrand/Urshifu_1.png"
    }, false, true);
    database.add<Test_BoxScreenReader_SameText>("one item on two capture cards", std::vector<std::string>{
        GENDER + "WinNoNameBrand/Gardevoir_2.png", SHINY + "WinMyPin/Lilligant_True.png"
    }, true, false);
    database.add<Test_BoxScreenReader_SameText>("two of one box", std::vector<std::string>{
        GENDER + "WinMyPin/Gardevoir_2.png", SHINY + "WinMyPin/Lilligant_True.png"
    }, false, true);
    database.add<Test_BoxScreenReader_SameText>("two boxes", std::vector<std::string>{
        SHINY + "macOS_bright/Drifblim_Jpn_False.jpg", SHINY + "WinMyPin/Lilligant_True.png"
    }, false, false);
}


}
}
}
