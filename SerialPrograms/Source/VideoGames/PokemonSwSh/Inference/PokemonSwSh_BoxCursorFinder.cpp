/*  Box Cursor Finder
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  AIPlaysAll: where the cursor (the "V" above a Pokemon) is in the boxes.
 */

#include <cmath>
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "Kernels/Waterfill/Kernels_Waterfill_Session.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/ImageTypes/BinaryImage.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "CommonFramework/VideoPipeline/VideoOverlayScopes.h"
#include "CommonTools/Images/BinaryImage_FilterRgb32.h"
#include "Tests/ImageUnitTest.h"
#include "Tests/TestUtils.h"
#include "PokemonSwSh_BoxCursorFinder.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{

using namespace Kernels::Waterfill;


namespace{

//  In pixels of a 1920x1080 picture. Measured on 22 pictures of 6 capture cards: the "V" is 61 to 62
//  wide and 44 to 46 high, fills 0.40 to 0.42 of that and floats 30 to 43 above the middle of the slot.
constexpr double FIRST_X = 545;
constexpr double PARTY_X = 113.5;
constexpr double FIRST_Y = 258;
constexpr double PITCH_X = 135.4;
constexpr double PITCH_Y = 135.5;

//  Down to the last one of the party.
const ImageFloatBox SEARCH_BOX(0.030, 0.150, 0.620, 0.720);

std::optional<BoxPlace> to_place(double x, double y){
    BoxPlace place;
    if (std::abs(x - PARTY_X) < 20){
        place.side = SlotLocation::PARTY;
    }else{
        double column = std::round((x - FIRST_X) / PITCH_X);
        if (column < 0 || column > 5 || std::abs(x - (FIRST_X + column * PITCH_X)) > 20){
            return std::nullopt;
        }
        place.column = (uint8_t)column;
    }
    //  The middle of the slot is below the "V".
    double slot_y = y + 37;
    double row = std::round((slot_y - FIRST_Y) / PITCH_Y);
    double last_row = place.side == SlotLocation::PARTY ? 5 : 4;
    if (row < 0 || row > last_row || std::abs(slot_y - (FIRST_Y + row * PITCH_Y)) > 25){
        return std::nullopt;
    }
    place.row = (uint8_t)row;
    return place;
}

//  Open at the top, filled at the bottom: only the "V" looks like this.
bool is_v_shape(const WaterfillObject& object, double scale){
    double width = (double)object.width() / scale;
    double height = (double)object.height() / scale;
    if (width < 50 || width > 74 || height < 34 || height > 58){
        return false;
    }
    double area_ratio = object.area_ratio();
    if (area_ratio < 0.28 || area_ratio > 0.55){
        return false;
    }

    PackedBinaryMatrix matrix = object.packed_matrix();
    auto filled = [&](double y0, double y1){
        size_t count = 0;
        size_t total = 0;
        for (size_t y = (size_t)((double)matrix.height() * y0); y < (size_t)((double)matrix.height() * y1); y++){
            for (size_t x = (size_t)((double)matrix.width() * 0.42); x < (size_t)((double)matrix.width() * 0.58); x++){
                count += matrix.get(x, y) ? 1 : 0;
                total++;
            }
        }
        return total == 0 ? 0 : (double)count / (double)total;
    };
    return filled(0.00, 0.33) < 0.20 && filled(0.60, 0.85) > 0.70;
}

}


std::string BoxPlace::to_str() const{
    return side == SlotLocation::PARTY
        ? "party, " + std::to_string(row + 1)
        : "row " + std::to_string(row + 1) + ", column " + std::to_string(column + 1);
}


std::optional<BoxCursor> find_box_cursor(const ImageViewRGB32& screen){
    ImageViewRGB32 region = extract_box_reference(screen, SEARCH_BOX);
    const double scale = (double)screen.height() / 1080.0;
    const double offset_x = SEARCH_BOX.x * 1920;
    const double offset_y = SEARCH_BOX.y * 1080;
    const size_t min_area = (size_t)(500 * scale * scale);

    std::optional<BoxCursor> found;
    for (BoxSelectionMode mode : {BoxSelectionMode::SELECT, BoxSelectionMode::MULTIPURPOSE}){
        PackedBinaryMatrix matrix = mode == BoxSelectionMode::SELECT
            ? compress_rgb32_to_binary_range(region, 160, 255, 0, 95, 0, 120)
            : compress_rgb32_to_binary_range(region, 0, 95, 60, 190, 160, 255);
        auto session = make_WaterfillSession(matrix);
        auto finder = session->make_iterator(min_area);
        WaterfillObject object;
        while (finder->find_next(object, true)){
            if (!is_v_shape(object, scale)){
                continue;
            }
            std::optional<BoxPlace> place = to_place(
                offset_x + (double)(object.min_x + object.max_x) * 0.5 / scale,
                offset_y + (double)(object.min_y + object.max_y) * 0.5 / scale
            );
            if (!place){
                continue;
            }
            if (found){
                return std::nullopt;
            }
            found = BoxCursor{*place, mode};
        }
    }
    return found;
}



BoxCursorWatcher::BoxCursorWatcher(std::optional<BoxPlace> target)
    : VisualInferenceCallback("BoxCursorWatcher")
    , m_target(std::move(target))
{}
void BoxCursorWatcher::make_overlays(VideoOverlaySet& items) const{
    items.add(COLOR_CYAN, SEARCH_BOX);
}
bool BoxCursorWatcher::process_frame(const ImageViewRGB32& frame, WallClock timestamp){
    std::optional<BoxCursor> cursor = find_box_cursor(frame);
    if (!cursor || (m_target && cursor->place != *m_target)){
        return false;
    }
    m_cursor = *cursor;
    return true;
}




class Test_BoxCursorFinder : public ImageUnitTest{
public:
    Test_BoxCursorFinder(const std::string& image, std::optional<BoxCursor> expected)
        : ImageUnitTest("PokemonSwSh::BoxCursorFinder - " + image, {image})
        , m_expected(expected)
    {}

    static std::string describe(const std::optional<BoxCursor>& cursor){
        if (!cursor){
            return "none";
        }
        return cursor->place.to_str() + (cursor->mode == BoxSelectionMode::SELECT ? ", red" : ", blue");
    }

    virtual UnitTestResult run_on_images(
        Logger& logger, CancellableScope& scope,
        const std::vector<ImageRGB32>& images
    ) const override{
        TEST_RESULT_EQUAL_STR(describe(find_box_cursor(images[0])), describe(m_expected));

        //  The same picture from a capture card with less resolution.
        ImageRGB32 small = images[0].scale_to(1280, 720);
        TEST_RESULT_EQUAL_STR(describe(find_box_cursor(small)), describe(m_expected));
        return true;
    }

private:
    std::optional<BoxCursor> m_expected;
};

void add_tests_BoxCursorFinder(UnitTestDatabase& database){
    auto add = [&](const std::string& image, SlotLocation side, uint8_t row, uint8_t column, BoxSelectionMode mode){
        database.add<Test_BoxCursorFinder>("PokemonSwSh/" + image, BoxCursor{{side, row, column}, mode});
    };
    const SlotLocation BOX = SlotLocation::BOX;
    const SlotLocation PARTY = SlotLocation::PARTY;
    const BoxSelectionMode RED = BoxSelectionMode::SELECT;
    const BoxSelectionMode BLUE = BoxSelectionMode::MULTIPURPOSE;
    add("BoxGenderDetector/Switch/Centiskorch_2.jpg",           BOX, 1, 2, RED);
    add("BoxGenderDetector/Switch/Claydol_3.jpg",               BOX, 1, 1, RED);
    add("BoxGenderDetector/Switch/Nuzleaf_1.jpg",               BOX, 0, 1, RED);
    add("BoxGenderDetector/WinMyPin/Gardevoir_2.png",           BOX, 2, 5, RED);
    add("BoxGenderDetector/WinNoNameBrand/Gardevoir_2.png",     PARTY, 0, 0, RED);
    add("BoxGenderDetector/WinNoNameBrand/Thwackey_1.png",      PARTY, 0, 0, BLUE);
    add("BoxGenderDetector/WinNoNameBrand/Urshifu_1.png",       BOX, 2, 1, RED);
    add("BoxGenderDetector/WinNoNameBrand/Zigzagoon_2.png",     BOX, 0, 0, BLUE);
    add("BoxGenderDetector/macOS_bright/Female_2.png",          BOX, 0, 1, RED);
    add("BoxGenderDetector/macOS_bright/Genderless_3.png",      BOX, 1, 1, RED);
    add("BoxGenderDetector/macOS_bright/Male_1.png",            BOX, 0, 1, RED);
    add("BoxShinySymbolDetector/WinMyPin/Lilligant_True.png",   PARTY, 1, 0, RED);
    add("BoxShinySymbolDetector/macOS_bright/Drifblim_Jpn_False.jpg",   PARTY, 1, 0, RED);
    add("BoxShinySymbolDetector/macOS_bright/Nuzleaf_True.jpg",         PARTY, 1, 0, RED);
    add("StoragePokemonMenuArrowFinder/French_False.png",       PARTY, 1, 0, RED);
    database.add<Test_BoxCursorFinder>("PokemonSwSh/PartyMenuDetector/party-menu-1.png", std::nullopt);
    database.add<Test_BoxCursorFinder>("PokemonSwSh/RetrieveEggArrowFinder/JPN_True.png", std::nullopt);
    database.add<Test_BoxCursorFinder>("PokemonSwSh/YCommIconDetector/Front_Door_True.png", std::nullopt);
}


}
}
}
