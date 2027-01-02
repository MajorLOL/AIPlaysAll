/*  Mining Play
 *
 *  From: AIPlaysAll
 *
 *  Ported from dayfine/GamePilot (MIT).
 *
 */

#include <algorithm>
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "CommonTools/OCR/OCR_Routines.h"
#include "CommonTools/VisualDetectors/BlackScreenDetector.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "PokemonBDSP/Inference/PokemonBDSP_DialogDetector.h"
#include "PokemonBDSP/Inference/Underground/PokemonBDSP_MiningGrid.h"
#include "PokemonBDSP_UndergroundNavigation.h"
#include "PokemonBDSP_MiningPlay.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{


namespace{


const int MAX_HITS = 65;
//  The panel with the tools can be hidden for a moment at the start.
const int MIN_HITS_BEFORE_END = 3;
const int LOG_WALL_EVERY = 8;

const ImageFloatBox DIALOG_TEXT_BOX(0.21, 0.835, 0.57, 0.13);


BlackScreenWatcher black_watcher(BlackScreenWatcher::FinderType type, Milliseconds hold){
    return BlackScreenWatcher(COLOR_RED, {0.1, 0.1, 0.8, 0.8}, 100, 10, type, hold);
}

int read_announced_items(VideoStream& stream, ProControllerContext& context){
    if (!OCR::ocr_language_available(Language::English)){
        return DEFAULT_ANNOUNCED_ITEMS;
    }
    const VideoSnapshot screen = underground_snapshot(stream, context);
    //  Digits look the same in every language of the game.
    std::string text = OCR::ocr_read(
        Language::English, extract_box_reference(screen, DIALOG_TEXT_BOX), OCR::PageSegMode::SINGLE_BLOCK
    );
    const int ret = announced_items_from_text(text);
    std::replace(text.begin(), text.end(), '\n', '|');
    stream.log("Dialog before the dig: \"" + text + "\". Items: " + std::to_string(ret));
    return ret;
}

void choose_tool(ProControllerContext& context, MiningTool current, MiningTool wanted){
    if (current != wanted){
        pbf_press_button(context, BUTTON_R, 104ms, 256ms);
    }
}
void move_cursor(ProControllerContext& context, const MiningTile& from, const MiningTile& to){
    for (int col = from.col; col != to.col;){
        const bool right = col < to.col;
        pbf_press_dpad(context, right ? DPAD_RIGHT : DPAD_LEFT, 64ms, 80ms);
        col += right ? 1 : -1;
    }
    for (int row = from.row; row != to.row;){
        const bool down = row < to.row;
        pbf_press_dpad(context, down ? DPAD_DOWN : DPAD_UP, 64ms, 80ms);
        row += down ? 1 : -1;
    }
}


}  //  namespace



int announced_items_from_text(const std::string& text){
    //  A wall has 2 to 4 items. A digit next to another one is something else.
    const auto is_digit = [&](size_t index){
        return index < text.size() && text[index] >= '0' && text[index] <= '9';
    };
    for (size_t c = 0; c < text.size(); c++){
        const bool alone = is_digit(c) && !is_digit(c + 1) && (c == 0 || !is_digit(c - 1));
        if (alone && text[c] >= '2' && text[c] <= '4'){
            return text[c] - '0';
        }
    }
    return DEFAULT_ANNOUNCED_ITEMS;
}


std::vector<DugItem> collect_dug_items(VideoStream& stream, ProControllerContext& context){
    const auto is_faded = [](const ImageViewRGB32& screen){
        return BlackScreenDetector().detect(screen) || WhiteScreenDetector().detect(screen);
    };

    //  Something has to show up first: a dialog, a fade or an item.
    for (size_t c = 0; c < 20; c++){
        const VideoSnapshot screen = underground_snapshot(stream, context);
        if (ShortDialogDetector().detect(screen) || is_faded(screen) || read_dug_item(screen)){
            break;
        }
        context.wait_for(250ms);
    }

    std::vector<DugItem> ret;
    bool was_item = false;
    int quiet = 0;
    for (size_t c = 0; c < 20 && quiet < 3; c++){
        const VideoSnapshot screen = underground_snapshot(stream, context);
        const std::optional<DugItem> item = read_dug_item(screen);
        const bool dialog = ShortDialogDetector().detect(screen);
        if (item && !was_item){
            stream.log(std::string("Dug up: ") + to_string(*item) + ".", COLOR_GREEN);
            ret.push_back(*item);
        }
        was_item = item.has_value();
        quiet = item || dialog || is_faded(screen) ? 0 : quiet + 1;
        if (item || dialog){
            pbf_press_button(context, BUTTON_A, 104ms, 256ms);
        }
        context.wait_for_all_requests();
        context.wait_for(752ms);
    }
    return ret;
}


DigResult dig_wall(
    VideoStream& stream, ProControllerContext& context, MiningGoal goal, int announced_items,
    const DigForecast& forecast
){
    context.wait_for_all_requests();
    {
        MiningWallWatcher wall;
        if (wait_until(stream, context, 8000ms, {wall}) < 0){
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::SEND_ERROR_REPORT,
                "The wall of the dig was not seen.",
                stream
            );
        }
    }

    DigResult ret;
    MiningMemory memory(goal, announced_items);
    for (; ret.hits < MAX_HITS; ret.hits++){
        MiningView view;
        MiningTool tool;
        {
            const VideoSnapshot screen = underground_snapshot(stream, context);
            if (ShortDialogDetector().detect(screen)){
                stream.log("The dig is over: a dialog shows.");
                break;
            }
            if (ret.hits >= MIN_HITS_BEFORE_END && !is_mining_tool_panel(screen)){
                stream.log("The dig is over: the wall is gone.");
                break;
            }
            view = memory.make_view(
                read_mining_cells(screen, memory.cursor, memory.previous ? &*memory.previous : nullptr),
                read_mining_gauge(screen) == 0
            );
            tool = read_mining_tool(screen);
        }
        if (ret.hits == 0 && forecast.find_items){
            memory.known_items = forecast.find_items(
                view.cells, memory.cursor, announced_items == DEFAULT_ANNOUNCED_ITEMS ? 0 : announced_items
            );
        }
        const MiningAction action = memory.decide(view);

        if (ret.hits % LOG_WALL_EVERY == 0){
            for (const std::string& line : mining_cells_to_lines(view.cells)){
                stream.log("Wall: " + line);
            }
        }
        if (action.bail){
            if (!ret.bailed){
                stream.log("Nothing more to dig for. Bringing the wall down with the hammer.");
            }
            ret.bailed = true;
            choose_tool(context, tool, MiningTool::Hammer);
        }else{
            stream.log(
                "Hit " + std::to_string(ret.hits + 1) + ": " +
                (action.tool == MiningTool::Hammer ? "hammer" : "pickaxe") +
                " at " + std::to_string(action.col) + ", " + std::to_string(action.row) +
                " (the wall has " + std::to_string(view.integrity) + " left)"
            );
            choose_tool(context, tool, action.tool);
            move_cursor(context, memory.cursor, MiningTile{action.col, action.row});
        }
        pbf_press_button(context, BUTTON_A, 80ms, 352ms);
        pbf_wait(context, action.bail || action.tool == MiningTool::Hammer ? 800ms : 424ms);
        memory.remember(view, action);
    }

    context.wait_for_all_requests();
    context.wait_for(1000ms);
    ret.items = collect_dug_items(stream, context);
    {
        BlackScreenWatcher shown = black_watcher(BlackScreenWatcher::FinderType::GONE, 200ms);
        wait_until(stream, context, 8000ms, {shown});
    }
    context.wait_for(1000ms);
    return ret;
}


std::optional<DigResult> dig_from_dialog(
    VideoStream& stream, ProControllerContext& context, MiningGoal goal, const DigForecast& forecast
){
    context.wait_for_all_requests();
    {
        DigPromptWatcher prompt(0ms);
        if (wait_until(stream, context, 1400ms, {prompt}) < 0){
            stream.log("This dialog does not ask whether to dig. Closing it.", COLOR_ORANGE);
            clear_dialog(stream, context, BUTTON_B, 6);
            return std::nullopt;
        }
    }

    if (forecast.press){
        forecast.press();
    }else{
        pbf_press_button(context, BUTTON_A, 104ms, 256ms);
    }
    context.wait_for_all_requests();
    {
        BlackScreenWatcher black = black_watcher(BlackScreenWatcher::FinderType::PRESENT, 80ms);
        if (wait_until(stream, context, 4000ms, {{black, 15ms}}) < 0){
            stream.log("The dig did not start. Closing the dialog.", COLOR_ORANGE);
            clear_dialog(stream, context, BUTTON_B, 6);
            return std::nullopt;
        }
    }
    {
        BlackScreenWatcher shown = black_watcher(BlackScreenWatcher::FinderType::GONE, 200ms);
        wait_until(stream, context, 8000ms, {{shown, 15ms}});
    }

    int announced_items = DEFAULT_ANNOUNCED_ITEMS;
    {
        ShortDialogWatcher dialog;
        if (wait_until(stream, context, 8000ms, {dialog}) >= 0){
            announced_items = read_announced_items(stream, context);
        }
    }
    clear_dialog(stream, context, BUTTON_A, 6);
    context.wait_for(400ms);

    return dig_wall(stream, context, goal, announced_items, forecast);
}


}
}
}
