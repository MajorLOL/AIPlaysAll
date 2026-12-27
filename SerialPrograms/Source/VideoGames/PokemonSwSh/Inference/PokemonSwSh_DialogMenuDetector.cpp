/*  Dialog Menu Detector
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  AIPlaysAll: the choices ("Yes / No" and longer lists) above the white dialog box of somebody
 *  that you talk to.
 */

#include <cmath>
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/ImageTools/ImageStats.h"
#include "CommonFramework/VideoPipeline/VideoOverlay.h"
#include "CommonFramework/VideoPipeline/VideoOverlayScopes.h"
#include "CommonTools/Images/SolidColorTest.h"
#include "Tests/ImageUnitTest.h"
#include "Tests/TestUtils.h"
#include "PokemonSwSh_SelectionArrowFinder.h"
#include "PokemonSwSh_DialogMenuDetector.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{


namespace{

//  Measured on the pictures of the Nursery: the last choice is always at the same height.
constexpr double LAST_ROW_Y = 0.7315;
constexpr double ROW_HEIGHT = 0.0556;
constexpr size_t MAX_ROWS = 6;

}


DialogMenuDetector::DialogMenuDetector(VideoOverlay& overlay, Color color)
    : m_overlay(overlay)
    , m_color(color)
    , m_box(0.300, 0.420, 0.460, 0.350)
    , m_dialog(0.782, 0.850, 0.030, 0.050)
    , m_arrow(0, 0, 0, 0)
{}
void DialogMenuDetector::make_overlays(VideoOverlaySet& items) const{
    items.add(m_color, m_box);
    items.add(m_color, m_dialog);
}
bool DialogMenuDetector::detect(const ImageViewRGB32& screen){
    //  The same check as WhiteDialogBoxDetector.
    ImageStats dialog = image_stats(extract_box_reference(screen, m_dialog));
    if (!is_grey(dialog, 400, 1000)){
        return false;
    }

    SelectionArrowFinder finder(m_overlay, m_box);
    if (!finder.detect(screen)){
        return false;
    }
    for (const ImageFloatBox& arrow : finder.last_detection()){
        double row = (LAST_ROW_Y - (arrow.y + arrow.height * 0.5)) / ROW_HEIGHT;
        double rounded = std::round(row);
        if (rounded < 0 || rounded >= (double)MAX_ROWS || std::abs(row - rounded) > 0.30){
            continue;
        }
        m_arrow = arrow;
        m_row_from_bottom = (size_t)rounded + 1;
        return true;
    }
    return false;
}




class Test_DialogMenuDetector : public ImageUnitTest{
public:
    Test_DialogMenuDetector(const std::string& image, size_t row_from_bottom)
        : ImageUnitTest("PokemonSwSh::DialogMenuDetector - " + image, {image})
        , m_row_from_bottom(row_from_bottom)
    {}

    virtual UnitTestResult run_on_images(
        Logger& logger, CancellableScope& scope,
        const std::vector<ImageRGB32>& images
    ) const override{
        DummyVideoOverlay overlay;
        DialogMenuDetector detector(overlay);
        size_t row = detector.detect(images[0]) ? detector.row_from_bottom() : 0;
        TEST_RESULT_EQUAL_STR(row, m_row_from_bottom);
        return true;
    }

private:
    size_t m_row_from_bottom;
};

void add_tests_DialogMenuDetector(UnitTestDatabase& database){
    database.add<Test_DialogMenuDetector>("PokemonSwSh/RetrieveEggArrowFinder/JPN_True.png", 2);
    database.add<Test_DialogMenuDetector>("PokemonSwSh/RetrieveEggArrowFinder/macOS_bright/Take_Egg_True.png", 2);
    database.add<Test_DialogMenuDetector>("PokemonSwSh/RetrieveEggArrowFinder/German_False.png", 3);
    database.add<Test_DialogMenuDetector>("PokemonSwSh/RetrieveEggArrowFinder/JPN_False.png", 3);
    database.add<Test_DialogMenuDetector>("PokemonSwSh/RetrieveEggArrowFinder/macOS_bright/Take_Back_False.png", 3);
    database.add<Test_DialogMenuDetector>("PokemonSwSh/RetrieveEggArrowFinder/macOS_bright/No_Dialog_False.png", 0);
    database.add<Test_DialogMenuDetector>("PokemonSwSh/YCommIconDetector/Front_Door_True.png", 0);
    database.add<Test_DialogMenuDetector>("PokemonSwSh/PartyMenuDetector/party-menu-1.png", 0);
    database.add<Test_DialogMenuDetector>("PokemonSwSh/StoragePokemonMenuArrowFinder/French_False.png", 0);
}



}
}
}
