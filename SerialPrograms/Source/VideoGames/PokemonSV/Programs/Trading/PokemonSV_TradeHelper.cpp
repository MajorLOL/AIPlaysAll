/*  Pokemon SV - Trade Helper
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 */

#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonTools/OCR/OCR_Routines.h"
#include "CommonTools/OCR/OCR_StringMatchResult.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "Pokemon/Inference/Pokemon_NameReader.h"
#include "Pokemon/Pokemon_Strings.h"
#include "Tests/ImageUnitTest.h"
#include "Tests/TestUtils.h"
#include "VideoGames/PokemonSV/Inference/Boxes/PokemonSV_BoxDetection.h"
#include "VideoGames/PokemonSV/Inference/Boxes/PokemonSV_BoxInfoReader.h"
#include "VideoGames/PokemonSV/Programs/Boxes/PokemonSV_BoxRoutines.h"
#include "PokemonSV_LinkTrade.h"
#include "PokemonSV_TradeRoutines.h"
#include "PokemonSV_TradeHelper.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSV{

using namespace Pokemon;


TradeHelper_Descriptor::TradeHelper_Descriptor()
    : MultiSwitchProgramDescriptor(
        "PokemonSV:TradeHelper",
        STRING_POKEMON + " SV", TRADE_HELPER_NAME,
        "",
        TRADE_HELPER_DESCRIPTION,
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_NoRestrictions,
        FeedbackType::REQUIRED,
        AllowCommandsWhenRunning::DISABLE_COMMANDS,
        2, 2, 2
    )
{}
std::unique_ptr<StatsTracker> TradeHelper_Descriptor::make_stats() const{
    return std::make_unique<TradeHelperStats>();
}


namespace{

TradeHelperSlot read_slot(ConsoleHandle& console, ProControllerContext& context, Language language, int row, int col){
    //  The game needs a moment to show what is under the cursor.
    context.wait_for_all_requests();
    context.wait_for(600ms);
    const BoxInfoReader reader;
    TradeHelperSlot ret;
    for (int c = 0; c < 6; c++){
        const VideoSnapshot screen = console.video().snapshot();
        if (screen){
            switch (reader.read_kind(screen)){
            case BoxSlotKind::POKEMON:
                ret.there = true;
                ret.slug = read_trade_helper_species(console, language, screen);
                if (!ret.slug.empty() || c >= 2){
                    return ret;
                }
                break;
            case BoxSlotKind::EGG:
                return {};
            case BoxSlotKind::EMPTY:
                //  A picture without its name: the game is not ready yet.
                if (!reader.has_picture(screen, (uint8_t)row, (uint8_t)col)){
                    return {};
                }
                break;
            case BoxSlotKind::UNKNOWN:
                break;
            }
        }
        context.wait_for(300ms);
    }
    return ret;
}

TradeHelperGame trade_helper_game(){
    return {
        .id = "PokemonSV",
        .by_name = true,
        .link = link_trade_game,
        .go_to = [](const ProgramInfo& info, ConsoleHandle& console, ProControllerContext& context, int row, int col){
            move_box_cursor(info, console, context, BoxCursorLocation::SLOTS, (uint8_t)row, (uint8_t)col);
        },
        .read = read_slot,
        .change_box = [](ProControllerContext& context, bool right){
            if (right){
                move_to_right_box(context);
            }else{
                move_to_left_box(context);
            }
        },
        .trade = [](ConsoleHandle& console, ProControllerContext& context, MultiConsoleErrorState& tracker){
            TradeStats stats;
            trade_current_pokemon(console, context, tracker, stats);
        },
    };
}

}

//  The title over what is under the cursor: black on yellow.
static std::string read_title(Logger& logger, Language language, const ImageViewRGB32& screen){
    if (language == Language::None){
        return "";
    }
    static const ImageFloatBox TITLE(0.699, 0.014, 0.193, 0.046);
    const OCR::StringMatchResult result = PokemonNameReader::instance().read_substring(
        logger, language,
        extract_box_reference(screen, TITLE),
        OCR::BLACK_TEXT_FILTERS()
    );
    return result.results.size() == 1 ? result.results.begin()->second.token : std::string();
}
std::string read_trade_helper_species(Logger& logger, Language language, const ImageViewRGB32& screen){
    //  The line "No. 190 Deerling" is there next to the stats only. The title is
    //  always there, with the nickname if it has one.
    std::string slug = BoxInfoReader().read_species(logger, language, screen);
    return slug.empty() ? read_title(logger, language, screen) : slug;
}


TradeHelper::TradeHelper()
    : TradeHelperProgram(trade_helper_game(), BUTTON_LCLICK)
{}


namespace{

//  The species, from the whole screen and from the title alone.
class Test_TradeHelperSpecies : public ImageUnitTest{
public:
    Test_TradeHelperSpecies(const std::string& image, Language language, std::string slug)
        : ImageUnitTest("PokemonSV::TradeHelper (species) - " + image, {image})
        , m_language(language)
        , m_slug(std::move(slug))
    {}

    virtual UnitTestResult run_on_images(
        Logger& logger, CancellableScope& scope,
        const std::vector<ImageRGB32>& images
    ) const override{
        TEST_RESULT_COMPONENT_EQUAL_STR(read_trade_helper_species(logger, m_language, images[0]), m_slug, "the screen");
        TEST_RESULT_COMPONENT_EQUAL_STR(read_title(logger, m_language, images[0]), m_slug, "the title");
        return true;
    }

private:
    const Language m_language;
    const std::string m_slug;
};

}

void add_tests_TradeHelper(UnitTestDatabase& database){
    //  Without the stats, and then without the line "No. 81 Magnemite".
    database.add<Test_TradeHelperSpecies>("PokemonSV/BoxPokemonInfoDetector/Magnemite_False_3.png", Language::English, "magnemite");
    database.add<Test_TradeHelperSpecies>("PokemonSV/BoxPokemonInfoDetector/Deerling_True_1.png", Language::English, "deerling");
    database.add<Test_TradeHelperSpecies>("PokemonSV/BoxPokemonInfoDetector/Salamence_False_2.png", Language::English, "salamence");
    database.add<Test_TradeHelperSpecies>("PokemonSV/BoxPokemonInfoDetector/Tauros_False_1.png", Language::English, "tauros");
    database.add<Test_TradeHelperSpecies>("PokemonSV/BoxPokemonInfoDetector/Dragapult_2_False_2.png", Language::English, "dragapult");
    database.add<Test_TradeHelperSpecies>("PokemonSV/BoxPokemonInfoDetector/Lachonk_Korean_True_2.png", Language::Korean, "lechonk");
    database.add<Test_TradeHelperSpecies>("PokemonSV/BoxBottomButtonDetector/Volcarona_True_True.png", Language::English, "volcarona");
}



}
}
}
