/*  Trainer ID Reader
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <opencv2/imgproc.hpp>
#include "Common/Cpp/Color.h"
#include "Common/Cpp/Filesystem/Filesystem.h"
#include "CommonFramework/GlobalAutoPaths.h"
#include "CommonFramework/GlobalSettingsPanel.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "CommonFramework/VideoPipeline/VideoOverlayScopes.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/ImageTypes/ImageRGB32_OpenCV.h"
#include "CommonTools/Images/ImageFilter.h"
#include "CommonTools/OCR/OCR_NumberReader.h"
#include "CommonTools/OCR/OCR_Routines.h"
#include "Tests/ImageUnitTest.h"
#include "Tests/TestUtils.h"
#include "VideoGames/PokemonFRLG/PokemonFRLG_Settings.h"
#include "Menus/PokemonFRLG_TrainerCardDetector.h"
#include "PokemonFRLG_TrainerIdReader.h"
#include "PokemonFRLG_DigitReader.h"
namespace PokemonAutomation {
namespace NintendoSwitch {
namespace PokemonFRLG {

TrainerIdReader::TrainerIdReader(Color color)
    : m_color(color)
    , m_box_tid(0.742683, 0.117314, 0.129734, 0.076006)
    , m_box_tid_spa(0.766667, 0.112286, 0.129345, 0.076068)
    , m_box_tid_jpn(0.712981, 0.118836, 0.207212, 0.077373)
    , m_box_tid_fra(0.759829, 0.120833, 0.129915, 0.07094)
{}

void TrainerIdReader::make_overlays(VideoOverlaySet &items) const {
    const BoxOption &GAME_BOX = GameSettings::instance().GAME_BOX;
    items.add(m_color, GAME_BOX.inner_to_outer(m_box_tid));
    items.add(m_color, GAME_BOX.inner_to_outer(m_box_tid_spa));
    items.add(m_color, GAME_BOX.inner_to_outer(m_box_tid_jpn));
    items.add(m_color, GAME_BOX.inner_to_outer(m_box_tid_fra));
}

std::optional<uint16_t> TrainerIdReader::read_tid(
    Logger& logger, Language language, const ImageViewRGB32& frame
){
    ImageViewRGB32 game_screen =
            extract_box_reference(frame, GameSettings::instance().GAME_BOX);

    
    ImageViewRGB32 tid_region = extract_box_reference(game_screen, language == Language::Japanese ? m_box_tid_jpn :
                                                                   language == Language::Spanish  ? m_box_tid_spa :
                                                                   language == Language::French   ? m_box_tid_fra :
                                                                   m_box_tid);

    // waterfill segmentation + template matching
    // against the PokemonFRLG/Digits/0-9.png templates.
    const std::string digits =
        read_digit_string_waterfill_template(logger, tid_region, DigitTemplateType::DialogBox);

    // A digit that was missed, or something else that was taken for one, gives another number
    // that looks just as good. Only the number of digits tells.
    if (digits.size() != 5){
        logger.log(
            "TrainerIdReader: read \"" + digits + "\", but a Trainer ID has five digits.",
            COLOR_RED
        );
        return std::nullopt;
    }
    const int tid = std::stoi(digits);
    if (tid > 65535){
        logger.log(
            "TrainerIdReader: read \"" + digits + "\", but the highest Trainer ID is 65535.",
            COLOR_RED
        );
        return std::nullopt;
    }
    return uint16_t(tid);
}


class Test_TrainerIdReader : public ImageUnitTest{
public:
    Test_TrainerIdReader(const std::string& image)
        : ImageUnitTest("PokemonFRLG::TrainerIdReader - " + image, {image})
    {}

    virtual UnitTestResult run_on_images(
        Logger& logger, CancellableScope& scope,
        const std::vector<ImageRGB32>& images
    ) const override{
        const std::vector<std::string> words =
                parse_words(Filesystem::Path(image_paths()[0]).stem().string());
        if (words.size() < 2){
            return "Error: filename must be <anything>_<language code>_<trainer id>.";
        }

        const std::string& language_word = words[words.size() - 2];
        Language language = language_code_to_enum(language_word);
        if (language == Language::None || language == Language::EndOfList){
            return "Error: invalid language word in filename: " + language_word;
        }
        int target_tid = 0;
        if (!parse_int(words.back(), target_tid)){
            return "Error: filename must end with the trainer ID: " + words.back();
        }

        const ImageRGB32& image = images[0];
        TrainerIdReader reader;
        const std::optional<uint16_t> tid = reader.read_tid(logger, language, image);

        TEST_RESULT_COMPONENT_EQUAL_STR(tid ? int(*tid) : -1, target_tid, "trainer id");
        TEST_RESULT_COMPONENT_EQUAL_STR(TrainerCardDetector(COLOR_RED).detect(image), true, "trainer card");
        return true;
    };
};


// Draw the ID of an English Trainer Card on an empty card, `height` pixels high, from the
// digit templates. A space in `digits` leaves the place of that digit empty.
static ImageRGB32 draw_trainer_id(const std::string& digits, size_t height){
    // In the game's own pixels (240 x 160), measured on tom_eng_60895.jpg.
    const double FIRST_DIGIT_X = 179;
    const double FIRST_DIGIT_Y = 20;
    const double DIGIT_DISTANCE = 6;
    // The templates are cut from a 1080p picture, one pixel left of the digit.
    const double scale = double(height) / 1080;

    ImageRGB32 card(height * 16 / 9, height);
    card.fill(0xffe3ffff);
    const ImagePixelBox game = floatbox_to_pixelbox(card, GameSettings::instance().GAME_BOX);

    for (size_t c = 0; c < digits.size(); c++){
        if (digits[c] == ' '){
            continue;
        }
        ImageRGB32 digit(RESOURCE_PATH() + "PokemonFRLG/DialogDigits/" + digits[c] + ".png");
        cv::Mat scaled;
        cv::resize(to_OpenCV_ref(digit), scaled, cv::Size(), scale, scale, cv::INTER_AREA);

        // The 1 is narrower than the other digits and starts one of the game's pixels later.
        const double x = FIRST_DIGIT_X + DIGIT_DISTANCE * double(c) + (digits[c] == '1' ? 1 : 0);
        cv::Rect place(
            int(double(game.min_x) + x * double(game.width()) / 240 - scale + 0.5),
            int(double(game.min_y) + FIRST_DIGIT_Y * double(game.height()) / 160 + 0.5),
            scaled.cols, scaled.rows
        );
        // Multiply, so that the template's white background takes the card's color and doesn't
        // cover the digit next to it.
        cv::Mat target = to_OpenCV_ref(card)(place);
        cv::multiply(target, scaled, target, 1. / 255);
    }
    return card;
}

// The IDs that the pictures don't have: with a 1, with leading zeros, and the ones that must not
// be read. This tests how the digits are found, separated and counted. It doesn't test how well
// the templates match a real picture, because the digits are drawn with these templates.
class Test_TrainerIdReader_DrawnId : public UnitTest{
public:
    Test_TrainerIdReader_DrawnId(std::string digits, std::optional<uint16_t> expected, size_t height)
        : UnitTest(
            "PokemonFRLG::TrainerIdReader - drawn (" + digits + ") at " + std::to_string(height) + "p"
        )
        , m_digits(std::move(digits))
        , m_expected(expected)
        , m_height(height)
    {}

    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        const ImageRGB32 card = draw_trainer_id(m_digits, m_height);
        TrainerIdReader reader;
        const std::optional<uint16_t> tid = reader.read_tid(logger, Language::English, card);

        TEST_RESULT_COMPONENT_EQUAL_STR(
            tid ? int(*tid) : -1, m_expected ? int(*m_expected) : -1, "trainer id"
        );
        return true;
    }

private:
    std::string m_digits;
    std::optional<uint16_t> m_expected;
    size_t m_height;
};


void add_tests_TrainerIdReader(UnitTestDatabase& database){
    database.add<Test_TrainerIdReader>("PokemonFRLG/TrainerIdReader/tom_eng_60895.jpg");
    database.add<Test_TrainerIdReader>("PokemonFRLG/TrainerIdReader/nyash_jpn_45345.png");
    database.add<Test_TrainerIdReader>("PokemonFRLG/TrainerIdReader/alberto_spa_65385.png");
    database.add<Test_TrainerIdReader>("PokemonFRLG/TrainerIdReader/antoine_fra_57574.png");

    const std::pair<std::string, std::optional<uint16_t>> DRAWN_IDS[] = {
        {"00000", uint16_t(0)},
        {"00001", uint16_t(1)},
        {"01234", uint16_t(1234)},
        {"10101", uint16_t(10101)},
        {"11111", uint16_t(11111)},
        {"20609", uint16_t(20609)},
        {"39539", uint16_t(39539)},
        {"58786", uint16_t(58786)},
        {"65535", uint16_t(65535)},
        {"65536", std::nullopt},    // Higher than any ID.
        {"99999", std::nullopt},
        {" 1234", std::nullopt},    // A digit is missing.
        {"6089 ", std::nullopt},
        {"60 95", std::nullopt},
        {"     ", std::nullopt},
    };
    for (size_t height : {size_t(720), size_t(1080)}){
        for (const auto& [digits, expected] : DRAWN_IDS){
            database.add<Test_TrainerIdReader_DrawnId>(digits, expected, height);
        }
    }
}


} // namespace PokemonFRLG
} // namespace NintendoSwitch
} // namespace PokemonAutomation

