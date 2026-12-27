/*  Box Navigation
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  AIPlaysAll: walks through the boxes and looks after every step where the cursor really is.
 */

#include <algorithm>
#include <cmath>
#include <utility>
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/ImageTools/ImageStats.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/VideoPipeline/VideoOverlay.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "Pokemon/Pokemon_Strings.h"
#include "Tests/ImageUnitTest.h"
#include "Tests/TestUtils.h"
#include "VideoGames/PokemonSwSh/PokemonSwSh_Settings.h"
#include "VideoGames/PokemonSwSh/Inference/PokemonSwSh_BoxEmptySlotDetector.h"
#include "VideoGames/PokemonSwSh/Inference/PokemonSwSh_BoxScreenReader.h"
#include "VideoGames/PokemonSwSh/Inference/PokemonSwSh_DialogTriangleDetector.h"
#include "VideoGames/PokemonSwSh/Inference/PokemonSwSh_SelectionArrowFinder.h"
#include "VideoGames/PokemonSwSh/Resources/PokemonSwSh_PokemonSprites.h"
#include "PokemonSwSh_BoxNavigation.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{

using namespace Pokemon;


std::vector<BoxPlace> places_to_visit(const BoxContent& content){
    std::vector<BoxPlace> ret;
    for (uint8_t row = 0; row < BOX_ROWS; row++){
        for (uint8_t c = 0; c < BOX_COLUMNS; c++){
            uint8_t column = row % 2 == 0 ? c : (uint8_t)(BOX_COLUMNS - 1 - c);
            if (content[box_index(row, column)]){
                ret.emplace_back(BoxPlace{SlotLocation::BOX, row, column});
            }
        }
    }
    return ret;
}

BoxStep next_box_step(const BoxPlace& from, const BoxPlace& to){
    BoxPlace next = from;
    if (from.side == SlotLocation::PARTY && to.side == SlotLocation::BOX){
        next.side = SlotLocation::BOX;
        next.row = std::min<uint8_t>(from.row, BOX_ROWS - 1);
        next.column = 0;
        return {DPAD_RIGHT, next};
    }
    if (from.row < to.row){
        next.row++;
        return {DPAD_DOWN, next};
    }
    if (from.row > to.row){
        next.row--;
        return {DPAD_UP, next};
    }
    if (from.column < to.column){
        next.column++;
        return {DPAD_RIGHT, next};
    }
    next.column = from.column == 0 ? 0 : (uint8_t)(from.column - 1);
    return {DPAD_LEFT, next};
}

BoxContent read_box_content(const ImageViewRGB32& screen){
    BoxContent ret;
    for (size_t c = 0; c < BOX_SIZE; c++){
        BoxPlace place = box_place(c);
        ret[c] = !BoxEmptySlotDetector(SlotLocation::BOX, place.row, place.column).detect(screen);
    }
    return ret;
}

BoxContent read_box_empty_slots(const ImageViewRGB32& screen, const BoxPlace& cursor){
    BoxContent content = read_box_content(screen);
    BoxContent ret;
    for (size_t c = 0; c < BOX_SIZE; c++){
        BoxPlace place = box_place(c);
        bool covered = false;
        if (cursor.side == SlotLocation::BOX){
            //  The label of the cursor, and the picture of the Pokemon in the hand.
            covered |= place.row + 1 == cursor.row;
            covered |= place.row == cursor.row && std::abs((int)place.column - (int)cursor.column) <= 1;
        }
        ret[c] = !covered && !content[c];
    }
    return ret;
}

bool is_another_box(const ImageViewRGB32& before, const ImageViewRGB32& after){
    TextShape name = read_box_name_shape(after);
    if (name.width() > 0 && !name.same_as(read_box_name_shape(before))){
        return true;
    }
    for (size_t c = 0; c < BOX_SIZE; c++){
        BoxPlace place = box_place(c);
        //  The same part of a slot as in BoxEmptySlotDetector.
        ImageFloatBox box(0.0705 * place.column + 0.265, 0.1255 * place.row + 0.260700, 0.043, 0.023346);
        ImageStats x = image_stats(extract_box_reference(before, box));
        ImageStats y = image_stats(extract_box_reference(after, box));
        if (euclidean_distance(x.average, y.average) > 20 || std::abs(x.stddev.sum() - y.stddev.sum()) > 30){
            return true;
        }
    }
    return false;
}



BoxNavigator::BoxNavigator(VideoStream& stream, ProControllerContext& context)
    : m_stream(stream)
    , m_context(context)
{}

void BoxNavigator::fail(ErrorReportMode mode, std::string message){
    if (m_holding){
        message += " A " + STRING_POKEMON + " may still be in the hand of the cursor. Look where it is before you go on. Nothing was released.";
    }
    OperationFailedExceptionWithScreenshot::fire(mode, std::move(message), m_stream);
}

void BoxNavigator::start(){
    //  Y goes from "Select" (red) to "Multipurpose" (blue) to "Multiselect" (green). The green cursor
    //  is not known here, so press Y as well if there is none.
    for (size_t c = 0; c < 4; c++){
        BoxCursorWatcher watcher;
        m_context.wait_for_all_requests();
        int ret = wait_until(m_stream, m_context, 3000ms, {watcher});
        if (ret == 0 && watcher.cursor().mode == BoxSelectionMode::SELECT){
            m_place = watcher.cursor().place;
            VideoSnapshot screen = m_stream.video().snapshot();
            if (!is_sort_pokemon_view(screen)){
                fail(
                    ErrorReportMode::NO_ERROR_REPORT,
                    "Press X in the boxes until it says \"Sort " + STRING_POKEMON + "\" at the top, and start again."
                );
            }
            return;
        }
        m_stream.log("The cursor is not the red one. Pressing Y.");
        pbf_press_button(m_context, BUTTON_Y, 120ms, 480ms);
    }
    fail(
        ErrorReportMode::NO_ERROR_REPORT,
        "Can't find the cursor of the boxes. Open the boxes in the game, with the cursor on a " + STRING_POKEMON + ", and start again."
    );
}

BoxCursor BoxNavigator::locate(){
    BoxCursorWatcher watcher;
    m_context.wait_for_all_requests();
    int ret = wait_until(m_stream, m_context, m_holding ? 1000ms : 6000ms, {watcher});
    if (ret == 0){
        m_place = watcher.cursor().place;
        return watcher.cursor();
    }
    if (m_holding){
        return BoxCursor{m_place, BoxSelectionMode::SELECT};
    }
    fail(
        ErrorReportMode::SEND_ERROR_REPORT,
        "The cursor of the boxes is gone. The game shows something that I do not expect."
    );
}

void BoxNavigator::move_to(uint8_t row, uint8_t column){
    const BoxPlace target{SlotLocation::BOX, row, column};
    locate();
    size_t misses = 0;
    while (m_place != target){
        BoxStep step = next_box_step(m_place, target);
        pbf_press_dpad(m_context, step.button, 80ms, m_holding ? 600ms : 120ms);
        m_context.wait_for_all_requests();

        BoxCursorWatcher watcher(step.next);
        int ret = wait_until(m_stream, m_context, m_holding ? 400ms : 1500ms, {watcher});
        if (ret == 0){
            m_place = step.next;
            continue;
        }
        if (m_holding && !find_box_cursor(m_stream.video().snapshot())){
            m_place = step.next;
            continue;
        }

        misses++;
        if (misses >= 10){
            fail(ErrorReportMode::SEND_ERROR_REPORT, "The cursor of the boxes does not go where it should.");
        }
        locate();
        m_stream.log("The cursor is at " + m_place.to_str() + " instead of " + step.next.to_str() + ".", COLOR_RED);
    }
}

void BoxNavigator::change_box(bool to_the_right){
    locate();
    if (m_place.side != SlotLocation::BOX || m_place.row == 0){
        //  The label of the cursor covers the name of the box.
        move_to(2, m_place.side == SlotLocation::BOX ? m_place.column : 0);
    }
    m_context.wait_for_all_requests();
    m_context.wait_for(200ms);
    VideoSnapshot before = m_stream.video().snapshot();
    for (size_t c = 0; c < 3; c++){
        pbf_press_button(m_context, to_the_right ? BUTTON_R : BUTTON_L, 80ms, GameSettings::instance().BOX_CHANGE_DELAY0);
        m_context.wait_for_all_requests();
        for (size_t tries = 0; tries < 4; tries++){
            m_context.wait_for(300ms);
            if (is_another_box(before, m_stream.video().snapshot())){
                m_context.wait_for(300ms);
                return;
            }
        }
        m_stream.log("The box did not change. Trying again.", COLOR_RED);
    }
    fail(
        ErrorReportMode::SEND_ERROR_REPORT,
        "The next box does not come. If two boxes are empty and have the same name, give them different names."
    );
}

VideoSnapshot BoxNavigator::look(){
    m_context.wait_for_all_requests();
    m_context.wait_for(450ms);
    return m_stream.video().snapshot();
}

ImageFloatBox BoxNavigator::choices_box(){
    return ImageFloatBox(0.525, 0.300, 0.440, 0.500);
}

bool BoxNavigator::is_something_open(){
    //  The triangle of a message goes up and down, so look a little longer than one picture.
    SelectionArrowFinder menu(m_stream.overlay(), choices_box());
    DialogTriangleWatcher message;
    m_context.wait_for_all_requests();
    return wait_until(m_stream, m_context, 700ms, {menu, message}) >= 0;
}

void BoxNavigator::back_to_box(){
    for (size_t c = 0; c < 8; c++){
        BoxCursorWatcher cursor;
        m_context.wait_for_all_requests();
        int ret = wait_until(m_stream, m_context, 2500ms, {cursor});
        if (ret == 0 && !is_something_open()){
            locate();
            return;
        }
        pbf_press_button(m_context, BUTTON_B, 120ms, 880ms);
    }
    fail(ErrorReportMode::SEND_ERROR_REPORT, "Can't get back to the boxes.");
}




class Test_BoxNavigation_Steps : public UnitTest{
public:
    Test_BoxNavigation_Steps()
        : UnitTest("PokemonSwSh::BoxNavigation - steps")
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        //  From everywhere to everywhere in the box.
        std::vector<BoxPlace> starts;
        for (size_t c = 0; c < BOX_SIZE; c++){
            starts.emplace_back(box_place(c));
            TEST_RESULT_EQUAL_STR(box_index(starts.back().row, starts.back().column), c);
        }
        for (uint8_t row = 0; row < 6; row++){
            starts.emplace_back(BoxPlace{SlotLocation::PARTY, row, 0});
        }
        for (const BoxPlace& start : starts){
            for (size_t c = 0; c < BOX_SIZE; c++){
                const BoxPlace target = box_place(c);
                BoxPlace place = start;
                size_t steps = 0;
                while (place != target && steps < 20){
                    place = next_box_step(place, target).next;
                    steps++;
                    if (place.row >= BOX_ROWS || place.column >= BOX_COLUMNS){
                        return "Out of the box: " + place.to_str();
                    }
                }
                TEST_RESULT_COMPONENT_EQUAL_STR(place.to_str(), target.to_str(), "from " + start.to_str());
            }
        }

        BoxContent content;
        content.fill(true);
        std::vector<BoxPlace> order = places_to_visit(content);
        TEST_RESULT_EQUAL_STR(order.size(), BOX_SIZE);
        for (size_t c = 1; c < order.size(); c++){
            size_t distance = std::abs((int)order[c].row - (int)order[c - 1].row)
                + std::abs((int)order[c].column - (int)order[c - 1].column);
            TEST_RESULT_EQUAL_STR(distance, (size_t)1);
        }
        content.fill(false);
        content[29] = true;
        TEST_RESULT_EQUAL_STR(places_to_visit(content).size(), (size_t)1);
        TEST_RESULT_EQUAL_STR(places_to_visit(content)[0].to_str(), "row 5, column 6");
        return true;
    }
};

//  A shiny is only dropped on a slot that is read as empty. So no Pokemon may be read as empty: put the
//  icon of every one of them in an empty slot.
class Test_BoxNavigation_EveryIcon : public ImageUnitTest{
public:
    Test_BoxNavigation_EveryIcon(const std::string& image)
        : ImageUnitTest("PokemonSwSh::BoxNavigation - every icon is seen", {image})
    {
        m_memory += MAX_TEST_IMAGE_RGB32_BYTES;
    }
    virtual UnitTestResult run_on_images(
        Logger& logger, CancellableScope& scope,
        const std::vector<ImageRGB32>& images
    ) const override{
        //  Measured on this picture: the icons (68x56) are 2.79 times as large and start here.
        const double SCALE = 2.79;
        const ptrdiff_t LEFT = -92;
        const ptrdiff_t TOP = -96;
        const uint8_t ROW = 1;
        const uint8_t COLUMN = 4;
        BoxEmptySlotDetector slot(SlotLocation::BOX, ROW, COLUMN);
        TEST_RESULT_EQUAL_STR(slot.detect(images[0]), true);

        const size_t left = (size_t)(545 + 135.4 * COLUMN + (double)LEFT);
        const size_t top = (size_t)(258 + 135.5 * ROW + (double)TOP);
        size_t count = 0;
        for (const auto& item : ALL_POKEMON_SPRITES()){
            const ImageViewRGB32& icon = item.second.sprite;
            ImageRGB32 screen = images[0].copy();
            const size_t width = (size_t)((double)icon.width() * SCALE);
            const size_t height = (size_t)((double)icon.height() * SCALE);
            for (size_t y = 0; y < height; y++){
                for (size_t x = 0; x < width; x++){
                    uint32_t pixel = icon.pixel((size_t)((double)x / SCALE), (size_t)((double)y / SCALE));
                    if ((pixel >> 24) >= 0x80){
                        screen.pixel(left + x, top + y) = pixel;
                    }
                }
            }
            TEST_RESULT_COMPONENT_EQUAL_STR(slot.detect(screen), false, item.first);
            count++;
        }
        TEST_RESULT_EQUAL_STR(count > 1000, true);
        return true;
    }
};

class Test_BoxNavigation_Content : public ImageUnitTest{
public:
    //  "content": 30 characters, x is filled, . is empty.
    Test_BoxNavigation_Content(const std::string& image, std::string content)
        : ImageUnitTest("PokemonSwSh::BoxNavigation - content of " + image, {image})
        , m_content(std::move(content))
    {}
    virtual UnitTestResult run_on_images(
        Logger& logger, CancellableScope& scope,
        const std::vector<ImageRGB32>& images
    ) const override{
        std::optional<BoxCursor> cursor = find_box_cursor(images[0]);
        TEST_RESULT_COMPONENT_EQUAL_STR(cursor.has_value(), true, "cursor");
        BoxContent content = read_box_content(images[0]);
        BoxContent empty = read_box_empty_slots(images[0], cursor->place);
        std::string read;
        for (size_t c = 0; c < BOX_SIZE; c++){
            read += content[c] ? 'x' : '.';
            if (empty[c] && m_content[c] != '.'){
                return "Not empty: " + box_place(c).to_str();
            }
        }
        if (cursor->place.side == SlotLocation::PARTY || cursor->place.row == 0){
            TEST_RESULT_EQUAL_STR(read, m_content);
        }
        TEST_RESULT_COMPONENT_EQUAL_STR(is_another_box(images[0], images[0]), false, "another box");
        //  B is pressed when something is in front of the box. In all these pictures nothing is.
        DummyVideoOverlay overlay;
        TEST_RESULT_COMPONENT_EQUAL_STR(SelectionArrowFinder(overlay, BoxNavigator::choices_box()).detect(images[0]), false, "menu");
        TEST_RESULT_COMPONENT_EQUAL_STR(DialogTriangleDetector(COLOR_RED).detect(images[0]), false, "message");
        return true;
    }

private:
    std::string m_content;
};

class Test_BoxNavigation_AnotherBox : public ImageUnitTest{
public:
    Test_BoxNavigation_AnotherBox(std::string name, std::vector<std::string> images)
        : ImageUnitTest("PokemonSwSh::BoxNavigation - another box: " + name, std::move(images))
    {
        m_memory += MAX_TEST_IMAGE_RGB32_BYTES;
    }
    virtual UnitTestResult run_on_images(
        Logger& logger, CancellableScope& scope,
        const std::vector<ImageRGB32>& images
    ) const override{
        return is_another_box(images[0], images[1]);
    }
};

void add_tests_BoxNavigation(UnitTestDatabase& database){
    const std::string GENDER = "PokemonSwSh/BoxGenderDetector/";
    const std::string SHINY = "PokemonSwSh/BoxShinySymbolDetector/";
    database.add<Test_BoxNavigation_Steps>();
    const std::string BOX_32 = "x....." "x....." "xx...." ".xxxx." "xxxxx.";
    database.add<Test_BoxNavigation_Content>(GENDER + "WinNoNameBrand/Gardevoir_2.png", BOX_32);
    database.add<Test_BoxNavigation_Content>(GENDER + "WinNoNameBrand/Urshifu_1.png", BOX_32);
    database.add<Test_BoxNavigation_EveryIcon>(GENDER + "WinNoNameBrand/Gardevoir_2.png");
    database.add<Test_BoxNavigation_Content>(GENDER + "WinNoNameBrand/Zigzagoon_2.png", "x....." "xxx..." "x..x.." "...x.." "xx....");
    database.add<Test_BoxNavigation_Content>(GENDER + "WinMyPin/Gardevoir_2.png", "x...x." "xx...x" "xxx..x" "xxxx.x" "xxxxxx");
    database.add<Test_BoxNavigation_Content>(SHINY + "WinMyPin/Lilligant_True.png", "x...x." "xx...x" "xxx..x" "xxxx.x" "xxxxxx");
    database.add<Test_BoxNavigation_Content>(SHINY + "macOS_bright/Drifblim_Jpn_False.jpg", "x.x.x." "x.x..." "x.x..x" "x.x.xx" "x.xxxx");
    database.add<Test_BoxNavigation_Content>("PokemonSwSh/StoragePokemonMenuArrowFinder/French_False.png", "xxxxxx" "xxxxxx" "xxxxxx" "xxxxxx" "xxxxxx");
    database.add<Test_BoxNavigation_AnotherBox>("English", std::vector<std::string>{
        GENDER + "WinNoNameBrand/Urshifu_1.png", SHINY + "WinMyPin/Lilligant_True.png"
    });
}


}
}
}
