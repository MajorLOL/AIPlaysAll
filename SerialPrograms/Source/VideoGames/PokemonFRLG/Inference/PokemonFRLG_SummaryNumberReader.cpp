/*  Summary Number Reader
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <string>
#include <tuple>
#include <vector>
#include "Common/Cpp/Logging/AbstractLogger.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "CommonFramework/VideoPipeline/VideoOverlayScopes.h"
#include "Tests/ImageUnitTest.h"
#include "Tests/TestUtils.h"
#include "VideoGames/PokemonFRLG/PokemonFRLG_Settings.h"
#include "PokemonFRLG_DigitReader.h"
#include "PokemonFRLG_SummaryNumberReader.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{


//  Measured on the test pictures of StatsReader (1080p). All languages but Japanese have the
//  numbers in the same place.
SummaryNumberReader::SummaryNumberReader(Color color)
    : m_color(color)
    , m_box_trainer_id(0.688462, 0.506731, 0.157692, 0.071154)
    , m_box_trainer_id_jpn(0.703846, 0.458654, 0.232051, 0.065385)
    , m_box_experience(0.807692, 0.650962, 0.183974, 0.071154)
    , m_box_experience_jpn(0.717949, 0.650962, 0.273718, 0.071154)
{}

void SummaryNumberReader::make_overlays(VideoOverlaySet& items) const{
    const BoxOption& GAME_BOX = GameSettings::instance().GAME_BOX;
    items.add(m_color, GAME_BOX.inner_to_outer(m_box_trainer_id));
    items.add(m_color, GAME_BOX.inner_to_outer(m_box_trainer_id_jpn));
    items.add(m_color, GAME_BOX.inner_to_outer(m_box_experience));
    items.add(m_color, GAME_BOX.inner_to_outer(m_box_experience_jpn));
}

std::optional<uint16_t> SummaryNumberReader::read_trainer_id(
    Logger& logger, Language language, const ImageViewRGB32& frame
) const{
    const ImageViewRGB32 game_screen = extract_box_reference(frame, GameSettings::instance().GAME_BOX);
    const ImageViewRGB32 region = extract_box_reference(
        game_screen, language == Language::Japanese ? m_box_trainer_id_jpn : m_box_trainer_id
    );
    const std::string digits = read_digit_string_waterfill_template(
        logger, region, DigitTemplateType::DialogBox
    );
    if (digits.size() != 5 || std::stoi(digits) > 65535){
        logger.log(
            "SummaryNumberReader: read \"" + digits + "\", but a Trainer ID has five digits and is at most 65535.",
            COLOR_RED
        );
        return std::nullopt;
    }
    return uint16_t(std::stoi(digits));
}

std::optional<uint32_t> SummaryNumberReader::read_experience(
    Logger& logger, Language language, const ImageViewRGB32& frame
) const{
    const ImageViewRGB32 game_screen = extract_box_reference(frame, GameSettings::instance().GAME_BOX);
    const ImageViewRGB32 region = extract_box_reference(
        game_screen, language == Language::Japanese ? m_box_experience_jpn : m_box_experience
    );
    const std::string digits = read_digit_string_waterfill_template(
        logger, region, DigitTemplateType::StatBox
    );
    //  The most that any Pokemon can have is 1,640,000.
    if (digits.empty() || digits.size() > 7){
        logger.log(
            "SummaryNumberReader: read \"" + digits + "\", but experience has 1 to 7 digits.",
            COLOR_RED
        );
        return std::nullopt;
    }
    return uint32_t(std::stoul(digits));
}


namespace{

enum class SummaryNumber{
    TRAINER_ID,
    EXPERIENCE,
};

//  The pictures are those of StatsReader and ShinySymbolDetector, which have the language in
//  their name, but not these numbers.
class Test_SummaryNumberReader : public ImageUnitTest{
public:
    Test_SummaryNumberReader(SummaryNumber number, const std::string& image, Language language, int expected)
        : ImageUnitTest(
            std::string("PokemonFRLG::SummaryNumberReader - ") +
            (number == SummaryNumber::TRAINER_ID ? "trainer ID - " : "experience - ") + image,
            {image}
        )
        , m_number(number)
        , m_language(language)
        , m_expected(expected)
    {}

    virtual UnitTestResult run_on_images(
        Logger& logger, CancellableScope&, const std::vector<ImageRGB32>& images
    ) const override{
        const SummaryNumberReader reader;
        int actual = -1;
        if (m_number == SummaryNumber::TRAINER_ID){
            const std::optional<uint16_t> id = reader.read_trainer_id(logger, m_language, images[0]);
            actual = id ? int(*id) : -1;
        }else{
            const std::optional<uint32_t> experience = reader.read_experience(logger, m_language, images[0]);
            actual = experience ? int(*experience) : -1;
        }
        TEST_RESULT_COMPONENT_EQUAL_STR(actual, m_expected, "number");
        return true;
    }

private:
    SummaryNumber m_number;
    Language m_language;
    int m_expected;
};

}


void add_tests_SummaryNumberReader(UnitTestDatabase& database){
    const std::string PAGE1 = "PokemonFRLG/StatsReader/Page1/";
    const std::string PAGE2 = "PokemonFRLG/StatsReader/Page2/";
    const std::string SHINY = "PokemonFRLG/ShinySymbolDetector/";

    for (const auto& [image, language, id] : std::vector<std::tuple<std::string, Language, int>>{
        {PAGE1 + "abra_1_deu.png", Language::German, 13114},
        {PAGE1 + "arbok_hd60pro_eng.png", Language::English, 40419},
        {PAGE1 + "arcanine_hd60pro_eng.png", Language::English, 40419},
        {PAGE1 + "blastoise_hd60pro_eng.png", Language::English, 40419},
        {PAGE1 + "bulbasaur_1_eng.png", Language::English, 10955},
        {PAGE1 + "bulbasaur_1_fra.png", Language::French, 37872},
        {PAGE1 + "bulbasaur_1_jpn.png", Language::Japanese, 40064},
        {PAGE1 + "bulbasaur_2_eng.png", Language::English, 41873},
        {PAGE1 + "bulbasaur_3_eng.png", Language::English, 41873},
        {PAGE1 + "bulbasaur_4_eng.png", Language::English, 41873},
        {PAGE1 + "butterfree_hd60pro_eng.png", Language::English, 40419},
        {PAGE1 + "deoxys_1_jpn.png", Language::Japanese, 41242},
        {PAGE1 + "diglett_hd60pro_eng.png", Language::English, 40419},
        {PAGE1 + "dragonite_hd60pro_eng.png", Language::English, 40419},
        {PAGE1 + "dragonite_usb3_eng.png", Language::English, 25978},
        {PAGE1 + "ekans_hd60pro_eng.png", Language::English, 40419},
        {PAGE1 + "exeggcute_hd60pro_eng.png", Language::English, 40419},
        {PAGE1 + "fearow_hd60pro_eng.png", Language::English, 40419},
        {PAGE1 + "gengar_usb3_eng.png", Language::English, 25978},
        {PAGE1 + "geodude_usb3_eng.png", Language::English, 25978},
        {PAGE1 + "gloom_hd60pro_eng.png", Language::English, 40419},
        {PAGE1 + "golbat_hd60pro_eng.png", Language::English, 40419},
        {PAGE1 + "horsea_1_deu.png", Language::German, 13114},
        {PAGE1 + "horsea_2_deu.png", Language::German, 13114},
        {PAGE1 + "horsea_3_deu.png", Language::German, 13114},
        {PAGE1 + "machoke_usb3_eng.png", Language::English, 25978},
        {PAGE1 + "magikarp_1_spa.png", Language::Spanish, 20111},
        {PAGE1 + "magmar_usb3_eng.png", Language::English, 25978},
        {PAGE1 + "magnemite_usb3_eng.png", Language::English, 25978},
        {PAGE1 + "magneton_usb3_eng.png", Language::English, 25978},
        {PAGE1 + "mantine_usb3_eng.png", Language::English, 25978},
        {PAGE1 + "mewtwo_usb3_eng.png", Language::English, 25978},
        {PAGE1 + "moltres_1_eng.png", Language::English, 27849},
        {PAGE1 + "mr-mime_hd60pro_eng.png", Language::English, 1985},
        {PAGE1 + "nidoking_hd60pro_eng.png", Language::English, 40419},
        {PAGE1 + "nidoqueen_hd60pro_eng.png", Language::English, 63184},
        {PAGE1 + "nidoran_m_eng.png", Language::English, 25978},
        {PAGE1 + "onix_hd60pro_eng.png", Language::English, 40419},
        {PAGE1 + "parasect_hd60pro_eng.png", Language::English, 40419},
        {PAGE1 + "pidgeotto_hd60pro_eng.png", Language::English, 40419},
        {PAGE1 + "pidgey_1_ita.png", Language::Italian, 63744},
        {PAGE1 + "psyduck_hd60pro_eng.png", Language::English, 40419},
        {PAGE1 + "raichu_hd60pro_eng.png", Language::English, 40419},
        {PAGE1 + "rhydon_usb3_eng.png", Language::English, 25978},
        {PAGE1 + "sneasel_usb3_eng.png", Language::English, 25978},
        {PAGE1 + "snorlax_hd60pro_eng.png", Language::English, 40419},
        {PAGE1 + "swinub_usb3_eng.png", Language::English, 25978},
        {PAGE1 + "unown_c_eng.png", Language::English, 2475},
        {PAGE1 + "unown_ex_eng.png", Language::English, 2475},
        {PAGE1 + "unown_h_eng.png", Language::English, 2475},
        {PAGE1 + "unown_j_eng.png", Language::English, 2475},
        {PAGE1 + "unown_n_eng.png", Language::English, 2475},
        {PAGE1 + "unown_p_eng.png", Language::English, 2475},
        {PAGE1 + "unown_qu_eng.png", Language::English, 2475},
        {PAGE1 + "venonat_4k_eng.png", Language::English, 25978},
        {PAGE1 + "weedle_hd60pro_eng.png", Language::English, 40419},
        {SHINY + "Char_False.png", Language::English, 25920},
    }){
        database.add<Test_SummaryNumberReader>(SummaryNumber::TRAINER_ID, image, language, id);
    }
    for (const auto& [image, language, experience] : std::vector<std::tuple<std::string, Language, int>>{
        {PAGE2 + "abra_1_deu.png", Language::German, 314},
        {PAGE2 + "deoxys_1_jpn.png", Language::Japanese, 33750},
        {PAGE2 + "mewtwo_1_spa.png", Language::Spanish, 428750},
        {PAGE2 + "nidoranf_1_eng.jpg", Language::English, 7577},
        {PAGE2 + "raikou_1_eng.png", Language::English, 156250},
        {PAGE2 + "raikou_2_eng.png", Language::English, 156250},
        {PAGE2 + "scyther_1_eng.png", Language::English, 15625},
        {PAGE2 + "venonat_1_eng.jpg", Language::English, 10648},
        {SHINY + "Karp-coloredited_True.png", Language::English, 156},
        {SHINY + "Karp-snotyak_True.png", Language::English, 156},
    }){
        database.add<Test_SummaryNumberReader>(SummaryNumber::EXPERIENCE, image, language, experience);
    }
}


}
}
}
