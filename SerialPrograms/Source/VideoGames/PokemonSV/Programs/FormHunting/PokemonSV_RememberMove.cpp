/*  Remember Move
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <algorithm>
#include <chrono>
#include <cmath>
#include <vector>
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/ImageTools/ImageStats.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonFramework/VideoPipeline/VideoOverlayScopes.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "CommonTools/Images/SolidColorTest.h"
#include "CommonTools/OCR/OCR_Routines.h"
#include "CommonTools/VisualDetector.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "Pokemon/Pokemon_Strings.h"
#include "VideoGames/PokemonSV/Inference/PokemonSV_MainMenuDetector.h"
#include "VideoGames/PokemonSV/Inference/PokemonSV_PokemonMovesReader.h"
#include "VideoGames/PokemonSV/Inference/PokemonSV_PokemonSummaryReader.h"
#include "VideoGames/PokemonSV/Inference/PokemonSV_WhiteButtonDetector.h"
#include "VideoGames/PokemonSV/Inference/Dialogs/PokemonSV_DialogDetector.h"
#include "VideoGames/PokemonSV/Inference/Dialogs/PokemonSV_GradientArrowDetector.h"
#include "VideoGames/PokemonSV/Programs/PokemonSV_MenuNavigation.h"
#include "VideoGames/PokemonSV/Programs/Boxes/PokemonSV_CandyRoutines.h"
#include "PokemonSV_RememberMove.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSV{

using namespace Pokemon;


namespace{

//  All of these are measured on real screens of the game.

//  "A Change Moves" on the page "Moves and Stats".
const ImageFloatBox CHANGE_MOVES_BUTTON(0.12, 0.67, 0.20, 0.06);

//  The menu after it. "Remember moves" is the first line.
const ImageFloatBox CHANGE_MOVES_MENU(0.515, 0.33, 0.05, 0.09);

//  The cursor beside the five lines of the list "Remember Moves".
const double LIST_TOP = 0.2407;
const double LIST_LINE = 0.0759;
const int LIST_LINES = 5;
const ImageFloatBox LIST_CURSOR(0.05, 0.20, 0.05, 0.42);
const ImageFloatBox LIST_NAMES(0.118, 0.21, 0.255, 0.37);

//  Beside the cursor: the icons and the first letters of the five lines.
const ImageFloatBox LIST_ICONS(0.070, 0.220, 0.110, 0.340);

ImageFloatBox known_move_box(int index){
    return ImageFloatBox(0.147, 0.352 + 0.0741 * index, 0.200, 0.054);
}
ImageFloatBox list_move_box(int line){
    return ImageFloatBox(0.118, LIST_TOP - 0.027 + LIST_LINE * line, 0.255, 0.054);
}

bool is_move(
    Logger& logger, Language language,
    const ImageViewRGB32& screen, const ImageFloatBox& box, const std::string& move_slug
){
    const OCR::StringMatchResult result = PokemonMovesOCR::instance().read_substring(
        logger, language,
        extract_box_reference(screen, box),
        OCR::BLACK_OR_WHITE_TEXT_FILTERS()
    );
    for (const auto& item : result.results){
        if (item.second.token == move_slug){
            return true;
        }
    }
    return false;
}

}


bool knows_move(
    Logger& logger, Language language,
    const ImageViewRGB32& screen, const std::string& move_slug
){
    for (int c = 0; c < 4; c++){
        if (is_move(logger, language, screen, known_move_box(c), move_slug)){
            return true;
        }
    }
    return false;
}
int find_move_to_remember(
    Logger& logger, Language language,
    const ImageViewRGB32& screen, const std::string& move_slug
){
    for (int c = 0; c < LIST_LINES; c++){
        if (is_move(logger, language, screen, list_move_box(c), move_slug)){
            return c;
        }
    }
    return -1;
}


bool is_empty_move_list(const ImageViewRGB32& screen){
    return is_solid(
        image_stats(extract_box_reference(screen, LIST_ICONS)),
        {0.0, 0.293, 0.707}, 0.15, 10
    );
}


namespace{

class EmptyMoveListDetector : public StaticScreenDetector{
public:
    virtual void make_overlays(VideoOverlaySet& items) const override{
        items.add(COLOR_BLUE, LIST_ICONS);
    }
    virtual bool detect(const ImageViewRGB32& screen) override{
        return is_empty_move_list(screen);
    }
};
class EmptyMoveListWatcher : public DetectorToFinder<EmptyMoveListDetector>{
public:
    EmptyMoveListWatcher()
        : DetectorToFinder("EmptyMoveListWatcher", std::chrono::milliseconds(1000))
    {}
};


//  In the list "Remember Moves": put the cursor on the move.
bool select_move_to_remember(
    VideoStream& stream, ProControllerContext& context,
    Language language, const std::string& move_slug
){
    int reached = 0;
    int last_line = -1;
    size_t not_moved = 0;
    ImageRGB32 last_names;
    //  A Pokemon that knows more than 40 other moves would be a lot.
    for (int step = 0; step < 45; step++){
        context.wait_for_all_requests();
        const VideoSnapshot screen = stream.video().snapshot();
        ImageFloatBox cursor;
        if (!GradientArrowDetector(COLOR_YELLOW, GradientArrowType::RIGHT, LIST_CURSOR).detect(cursor, screen)){
            context.wait_for(std::chrono::milliseconds(200));
            continue;
        }
        const int line = (int)std::lround((cursor.y + cursor.height / 2 - LIST_TOP) / LIST_LINE);

        const int target = find_move_to_remember(stream.logger(), language, screen, move_slug);
        if (target == line){
            return true;
        }
        if (target >= 0){
            pbf_press_dpad(context, target > line ? DPAD_DOWN : DPAD_UP, 160ms, 340ms);
            continue;
        }

        //  Further down. Back in the first line, or no longer moving, means
        //  that this was all.
        if (line == 0 && reached > 0){
            return false;
        }
        ImageRGB32 names = extract_box_reference(screen, LIST_NAMES).copy();
        if (line == last_line && item_line_difference(last_names, names) < 0.0015){
            not_moved++;
            if (not_moved >= 2){
                return false;
            }
        }else{
            not_moved = 0;
        }
        last_line = line;
        last_names = std::move(names);
        reached = std::max(reached, line);
        pbf_press_dpad(context, DPAD_DOWN, 160ms, 340ms);
    }
    return false;
}

}


RememberMoveResult remember_move(
    const ProgramInfo& info,
    VideoStream& stream, ProControllerContext& context,
    Language language,
    uint8_t party_slot, const std::string& move_slug
){
    //  The summary. "Check summary" is the first line of the menu.
    {
        MainMenuWatcher main_menu(COLOR_RED);
        context.wait_for_all_requests();
        if (wait_until(stream, context, std::chrono::seconds(10), {main_menu}) < 0 ||
            !main_menu.move_cursor(info, stream, context, MenuSide::LEFT, party_slot)
        ){
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::SEND_ERROR_REPORT,
                "Unable to select a " + STRING_POKEMON + " in the main menu.",
                stream
            );
        }
        pbf_press_button(context, BUTTON_A, 160ms, 840ms);
        pbf_press_button(context, BUTTON_A, 160ms, 840ms);
        context.wait_for_all_requests();
        PokemonSummaryWatcher summary(COLOR_BLUE);
        if (wait_until(stream, context, std::chrono::seconds(10), {summary}) < 0){
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::SEND_ERROR_REPORT,
                "Unable to open the summary of a " + STRING_POKEMON + ".",
                stream
            );
        }
    }

    auto go_back = [&]{
        enter_menu_from_box_system(info, stream, context, -1);
    };

    //  The page "Moves and Stats" is the next one.
    pbf_press_dpad(context, DPAD_RIGHT, 160ms, 840ms);

    bool on_moves_page = false;
    bool list_opens = false;    //  "Remember moves" was just chosen.
    bool chosen = false;
    size_t failures = 0;
    const WallClock deadline = current_time() + std::chrono::minutes(3);
    while (current_time() < deadline){
        WhiteButtonWatcher page(
            COLOR_RED, WhiteButton::ButtonA, CHANGE_MOVES_BUTTON,
            WhiteButtonWatcher::FinderType::PRESENT,
            std::chrono::milliseconds(500)
        );
        AdvanceDialogWatcher dialog(COLOR_RED);
        GradientArrowWatcher menu(COLOR_GREEN, GradientArrowType::RIGHT, CHANGE_MOVES_MENU);
        GradientArrowWatcher list(COLOR_YELLOW, GradientArrowType::RIGHT, LIST_CURSOR);
        EmptyMoveListWatcher empty_list;
        std::vector<PeriodicInferenceCallback> callbacks{page, dialog, menu, list};
        if (list_opens){
            callbacks.emplace_back(empty_list);
        }
        list_opens = false;
        context.wait_for_all_requests();
        const int ret = wait_until(
            stream, context,
            std::chrono::seconds(on_moves_page ? 10 : 4),
            callbacks
        );
        switch (ret){
        case 0:{
            on_moves_page = true;
            const bool known = knows_move(stream.logger(), language, stream.video().snapshot(), move_slug);
            if (known){
                go_back();
                return chosen ? RememberMoveResult::REMEMBERED : RememberMoveResult::ALREADY_KNOWN;
            }
            if (chosen){
                stream.log("The " + STRING_POKEMON + " did not remember the move. Trying again.", COLOR_ORANGE);
                chosen = false;
                failures++;
                if (failures >= 3){
                    OperationFailedExceptionWithScreenshot::fire(
                        ErrorReportMode::SEND_ERROR_REPORT,
                        "The " + STRING_POKEMON + " did not remember the move after 3 attempts. Is the game language right?",
                        stream
                    );
                }
            }
            pbf_press_button(context, BUTTON_A, 160ms, 840ms);
            continue;
        }
        case 1:
            //  Yes is the first answer to every question here.
            pbf_press_button(context, BUTTON_A, 160ms, 840ms);
            continue;
        case 2:
            pbf_press_button(context, BUTTON_A, 160ms, 840ms);
            list_opens = true;
            continue;
        case 3:
            //  The same place for the moves to remember and for the move that
            //  has to make room.
            if (!chosen && !select_move_to_remember(stream, context, language, move_slug)){
                go_back();
                return RememberMoveResult::NOT_IN_LIST;
            }
            chosen = true;
            pbf_press_button(context, BUTTON_A, 160ms, 840ms);
            continue;
        case 4:
            //  "No moves available.": it knows everything that it can.
            stream.log("The list \"Remember Moves\" is empty.", COLOR_ORANGE);
            go_back();
            return RememberMoveResult::NOT_IN_LIST;
        default:
            failures++;
            if (failures >= 4){
                OperationFailedExceptionWithScreenshot::fire(
                    ErrorReportMode::SEND_ERROR_REPORT,
                    "Unable to change the moves of a " + STRING_POKEMON + ".",
                    stream
                );
            }
            if (!on_moves_page){
                pbf_press_dpad(context, DPAD_RIGHT, 160ms, 840ms);
            }
        }
    }
    OperationFailedExceptionWithScreenshot::fire(
        ErrorReportMode::SEND_ERROR_REPORT,
        "Unable to change the moves of a " + STRING_POKEMON + " within 3 minutes.",
        stream
    );
}


namespace{

//  Drawn: the panel of the list with its colors on a real screen, and lines on it.
class Test_EmptyMoveList : public UnitTest{
public:
    Test_EmptyMoveList() : UnitTest("PokemonSV::RememberMove - an empty list") {}

    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        ImageRGB32 screen(1920, 1080);
        auto fill = [&](size_t left, size_t top, size_t width, size_t height, uint32_t color){
            for (size_t y = top; y < top + height; y++){
                for (size_t x = left; x < left + width; x++){
                    screen.pixel(x, y) = color;
                }
            }
        };
        fill(0, 0, 1920, 1080, 0xff8010e0);
        if (is_empty_move_list(screen)){
            return std::string("There is no list.");
        }
        fill(60, 120, 930, 840, 0xff002252);
        fill(370, 405, 310, 35, 0xff8fa3b8);        //  "No moves available."
        if (!is_empty_move_list(screen)){
            return std::string("The empty list is not recognized.");
        }
        fill(370, 405, 310, 35, 0xff002252);
        fill(122, 236, 46, 46, 0xff919191);         //  One move: its icon and its name.
        fill(230, 245, 150, 30, 0xffffffff);
        return !is_empty_move_list(screen);
    }
};

}

void add_tests_RememberMove(UnitTestDatabase& database){
    database.add<Test_EmptyMoveList>();
}


}
}
}
