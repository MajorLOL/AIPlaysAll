/*  AIPlaysAll AI Plays: tests of the tools for Brilliant Diamond and Shining Pearl
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Without the game: what the tools take and refuse, and what the readers of
 *  their own make of stored pictures. (The routines themselves need the game.)
 *
 */

#include <stddef.h>
#include <stdint.h>
#include <algorithm>
#include <iterator>
#include <optional>
#include <string>
#include <vector>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/GlobalAutoPaths.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "Pokemon/Resources/Pokemon_PokeballNames.h"
#include "PokemonBDSP/Inference/PokemonBDSP_TileGrid.h"
#include "Tests/ImageUnitTest.h"
#include "ClaudePlays_BrilliantDiamond.h"
#include "ClaudePlays_RoutineHelp.h"
#include "ClaudePlays_ToolTests.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace ClaudePlays{


namespace{

const GameId BDSP = GameId::BRILLIANT_DIAMOND_SHINING_PEARL;


class Test_BrilliantDiamondTools : public UnitTest{
public:
    Test_BrilliantDiamondTools()
        : UnitTest("AIPlaysAll::ClaudePlays Brilliant Diamond and Shining Pearl - what the tools take")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        using namespace BrilliantDiamond;
        using RoutineHelp::is_about_evolving;
        const std::vector<std::string>& known = Pokemon::POKEBALL_SLUGS();
        for (const std::string& ball : balls()){
            if (ball == "master-ball" || std::find(known.begin(), known.end(), ball) == known.end()){
                return "the ball " + ball;
            }
        }
        for (const char* text : {
            "What? Bidoof is evolving!", "What? Bldoof Is evoiving!", "Congratulations! Your Bidoof evolved into Bibarel!",
            "Hein? Keunotor \xc3\xa9volue!", "Nanu? Bidiza entwickelt sich!",
        }){
            if (!is_about_evolving(text)){
                return std::string("a text about evolving: ") + text;
            }
        }
        for (const char* text : {"", "Barry, is it?", "Bidoof grew to Lv. 15!"}){
            if (is_about_evolving(text)){
                return std::string("not a text about evolving: ") + text;
            }
        }
        for (const char* text : {
            "Would you like to rest your Pok\xc3\xa9mon?", "We've restored your Pok\xc3\xa9mon to full health.", "to fu1l heaIth, restored",
        }){
            if (!is_about_healing(text)){
                return std::string("a text of the nurse: ") + text;
            }
        }
        for (const char* text : {"", "Take one of these, will you?", "Which PC would you like to access?"}){
            if (is_about_healing(text)){
                return std::string("not a text of the nurse: ") + text;
            }
        }

        const ToolCase cases[] = {
            {"fight", R"({"moves":[1]})", true},
            {"fight", R"({"moves":[4,2,1]})", true},
            {"fight", R"({"moves":[5]})", false},
            {"fight", R"({"moves":[0]})", false},
            {"fight", R"({"moves":[]})", false},
            {"fight", "{}", false},
            {"run_away", "{}", true},
            {"catch_pokemon", R"({"ball":"quick-ball","max_balls":3})", true},
            {"catch_pokemon", R"({"ball":"master-ball"})", false},
            {"catch_pokemon", R"({"ball":"Master Ball"})", false},
            {"catch_pokemon", "{}", false},
            {"next_text", "{}", true},
            {"next_text", R"({"max_texts":3})", true},
            {"close_menus", "{}", true},
            {"where_to_go", "{}", true},
            {"open_menu", R"({"entry":"town-map"})", true},
            {"open_menu", R"({"entry":"bag"})", true},
            {"open_menu", R"({"entry":"bag","pocket":"key-items"})", true},
            {"open_menu", R"({"entry":"bag","pocket":"trash"})", false},
            {"open_menu", R"({"entry":"pokemon","pocket":"balls"})", false},
            {"open_menu", R"({"entry":"options"})", false},
            {"open_menu", R"({"entry":"save"})", false},
            {"open_menu", "{}", false},
            {"heal_at_pokemon_center", "{}", true},
            {"walk", R"({"direction":"up","tiles":5})", true},
            {"walk", R"({"direction":"left","tiles":100000})", true},
            {"walk", R"({"direction":"north","tiles":5})", false},
            {"walk", R"({"direction":"up"})", false},
            {"walk", R"({"direction":"up","tiles":0})", false},
        };
        const std::string failure = tool_cases_failure(BDSP, std::vector<ToolCase>(std::begin(cases), std::end(cases)));
        if (!failure.empty()){
            return failure;
        }
        return true;
    }
};


struct PictureCase{
    const char* picture;
    //  Of asks_nothing() and of more_text_follows().
    bool nothing;
    bool more;
};

class Test_BrilliantDiamondPicture : public ImageUnitTest{
public:
    explicit Test_BrilliantDiamondPicture(const PictureCase& test)
        : ImageUnitTest(
            std::string("AIPlaysAll::ClaudePlays Brilliant Diamond and Shining Pearl - whether it asks something, ") + test.picture,
            {test.picture}
        )
        , m_test(test)
    {}
    virtual UnitTestResult run_on_images(
        Logger&, CancellableScope&, const std::vector<ImageRGB32>& images
    ) const override{
        const bool more = BrilliantDiamond::more_text_follows(images[0]);
        if (m_test.more && !more){
            return "The arrow in the text box was not seen.";
        }
        if (BrilliantDiamond::asks_nothing(images[0]) != m_test.nothing){
            return m_test.nothing ? "It says that this could ask something." : "It says that this asks nothing.";
        }
        return true;
    }

private:
    const PictureCase m_test;
};


//  A list with its arrow painted over a text: whatever the text says, A could
//  now be a yes.
class Test_BrilliantDiamondQuestion : public ImageUnitTest{
public:
    Test_BrilliantDiamondQuestion()
        : ImageUnitTest(
            "AIPlaysAll::ClaudePlays Brilliant Diamond and Shining Pearl - a question over a text",
            {"PokemonBDSP/DialogDetector/IntroRowanNameTab_True.png"}
        )
    {
        m_memory += MAX_TEST_IMAGE_RGB32_BYTES;
    }
    virtual UnitTestResult run_on_images(
        Logger&, CancellableScope&, const std::vector<ImageRGB32>& images
    ) const override{
        ImageRGB32 question = images[0].copy();
        const ImageRGB32 arrow(RESOURCE_PATH() + "PokemonBDSP/SelectionArrow.png");
        const size_t left = question.width() * 58 / 100;
        const size_t top = question.height() * 60 / 100;
        for (size_t y = 0; y < 180; y++){
            for (size_t x = 0; x < 300; x++){
                const bool in_arrow = x >= 20 && x < 20 + arrow.width() && y >= 20 && y < 20 + arrow.height();
                question.pixel(left + x, top + y) = in_arrow ? arrow.pixel(x - 20, y - 20) : 0xffffffff;
            }
        }
        if (!BrilliantDiamond::asks_nothing(images[0]) || BrilliantDiamond::asks_nothing(question)){
            return "The list was not seen.";
        }
        return true;
    }
};


//  "before" as it looks after "tiles" steps to the right: each row of the
//  ground by the size that its tiles have there.
ImageRGB32 walked_right(const ImageViewRGB32& before, int tiles){
    const NintendoSwitch::PokemonBDSP::TileGrid grid;
    ImageRGB32 after(before.width(), before.height());
    for (size_t y = 0; y < before.height(); y++){
        const double row = 1080. * (double)y / (double)before.height();
        //  Which row of tiles that is.
        double low = -12;
        double high = 12;
        for (size_t c = 0; c < 30; c++){
            const double middle = (low + high) / 2;
            double screen_x = 0;
            double screen_y = 0;
            grid.to_screen(0, middle, screen_x, screen_y);
            (screen_y < row ? low : high) = middle;
        }
        double left = 0;
        double right = 0;
        double ignored = 0;
        grid.to_screen(0, low, left, ignored);
        grid.to_screen(tiles, low, right, ignored);
        const int64_t shift = (int64_t)((right - left) * (double)before.width() / 1920. + 0.5);
        for (size_t x = 0; x < before.width(); x++){
            const size_t from = (size_t)std::clamp<int64_t>((int64_t)x + shift, 0, (int64_t)before.width() - 1);
            after.pixel(x, y) = before.pixel(from, y);
        }
    }
    return after;
}

class Test_BrilliantDiamondWalk : public ImageUnitTest{
public:
    explicit Test_BrilliantDiamondWalk(const std::string& picture)
        : ImageUnitTest(
            "AIPlaysAll::ClaudePlays Brilliant Diamond and Shining Pearl - how far the player walked, " + picture, {picture}
        )
    {
        m_memory += MAX_TEST_IMAGE_RGB32_BYTES;
    }
    virtual UnitTestResult run_on_images(
        Logger&, CancellableScope&, const std::vector<ImageRGB32>& images
    ) const override{
        using namespace BrilliantDiamond;
        const ImageRGB32& before = images[0];
        if (tiles_walked(before, before, 1, 0) != std::optional<int>(0) || share_changed(before, before) > 0){
            return "standing still";
        }
        for (const int tiles : {1, 3}){
            const ImageRGB32 after = walked_right(before, tiles);
            const std::optional<int> right = tiles_walked(before, after, 1, 0);
            if (right != std::optional<int>(tiles)){
                return std::to_string(tiles) + " to the right: " + (right ? std::to_string(*right) : "not clear");
            }
            const std::optional<int> left = tiles_walked(after, before, -1, 0);
            if (left != std::optional<int>(tiles)){
                return std::to_string(tiles) + " to the left: " + (left ? std::to_string(*left) : "not clear");
            }
            if (tiles_walked(before, after, 0, 1) || share_changed(before, after) < 0.05){
                return std::to_string(tiles) + " to the right, asked for down";
            }
        }
        return true;
    }
};


}   //  namespace


void add_tests_BrilliantDiamond(UnitTestDatabase& database){
    database.add<Test_BrilliantDiamondTools>();

    //  (No stored picture shows a question, a shop or the list of moves of this
    //  game. A text without the arrow could be a question that still prints.)
    const PictureCase PICTURES[] = {
        {"PokemonBDSP/DialogDetector/IntroRowanNameTab_True.png", true, true},
        {"PokemonBDSP/DialogDetector/JubilifeUnknownNameTab_True.png", true, true},
        {"PokemonBDSP/MenuDetector/NotMenu_Battle.png", true, false},
        {"PokemonBDSP/DialogDetector/IntroRowanNoArrow_True.png", false, false},
        {"PokemonBDSP/DialogDetector/IntroRowanShortLine_True.png", false, false},
        {"PokemonBDSP/DialogDetector/FloaromaOldManOneLine_True.png", false, false},
        {"PokemonBDSP/DialogDetector/FloaromaCloudShadows_False.png", false, false},
        {"PokemonBDSP/MenuDetector/IntroBarry_False.png", false, false},
        {"PokemonBDSP/MenuDetector/OverworldSandgemMart_False.png", false, false},
        {"PokemonBDSP/MenuDetector/OverworldOreburghMine_False.png", false, false},
        {"PokemonBDSP/MenuDetector/NewGameBagOptions_True.png", false, false},
        {"PokemonBDSP/MenuDetector/Bag_6_01.png", false, false},
        {"PokemonBDSP/MenuDetector/Options_8_01.png", false, false},
        {"PokemonBDSP/MenuDetector/Town-Map_8_01.png", false, false},
        {"PokemonBDSP/MenuDetector/Mystery-Gift_8_01.png", false, false},
        {"PokemonBDSP/MenuDetector/NotMenu_Bag.png", false, false},
        {"PokemonBDSP/MenuDetector/Home_False.png", false, false},
        {"PokemonBDSP/MenuDetector/Synthetic_White.png", false, false},
        {"PokemonBDSP/MenuDetector/Synthetic_Black.png", false, false},
        {"PokemonBDSP/DexListDetector/Middle_075.png", false, false},
        {"PokemonBDSP/ItemWheelDetector/Route209OnBike_True.png", false, false},
        {"PokemonBDSP/ItemWheelDetector/Surfing_True.png", false, false},
    };
    for (const PictureCase& test : PICTURES){
        database.add<Test_BrilliantDiamondPicture>(test);
    }
    database.add<Test_BrilliantDiamondQuestion>();
    for (const char* picture : {
        "PokemonBDSP/MenuDetector/OverworldSandgemMart_False.png",
        "PokemonBDSP/MenuDetector/OverworldOreburghMine_False.png",
        "PokemonBDSP/DialogDetector/FloaromaCloudShadows_False.png",
    }){
        database.add<Test_BrilliantDiamondWalk>(picture);
    }
}


}
}
}
