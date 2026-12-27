/*  Mark Check
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <algorithm>
#include <set>
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "CommonTools/OCR/OCR_PaddleOCR.h"
#include "CommonTools/OCR/OCR_StringNormalization.h"
#include "ML/Inference/ML_PaddleOCRPipeline.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "VideoGames/PokemonSwSh/Inference/PokemonSwSh_MainMenuDetector.h"
#include "VideoGames/PokemonSwSh/Inference/PokemonSwSh_SelectionArrowFinder.h"
#include "PokemonSwSh_MarkCheck.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{


namespace{

//  The summary has fewer pages than this.
const size_t MAX_PAGES = 8;


std::vector<std::string> read_page(
    VideoStream& stream, ProControllerContext& context,
    Language language, const std::string& label
){
    context.wait_for_all_requests();
    std::vector<std::string> lines;
    std::string all;
    for (const ML::PaddleOCRTextResult& item :
        OCR::ensure_paddle_ocr_instance(language).detect_and_recognize(language, stream.video().snapshot())
    ){
        all += (all.empty() ? "" : " | ") + item.text;
        lines.emplace_back(item.text);
    }
    stream.log("Mark: " + label + ": " + all);
    return lines;
}

//  Every page has the name and the level. A few letters are read differently each time.
bool is_same_page(const std::vector<std::string>& x, const std::vector<std::string>& y){
    std::set<std::u32string> a;
    std::set<std::u32string> b;
    for (const std::string& line : x){
        a.insert(OCR::normalize_utf32(line));
    }
    for (const std::string& line : y){
        b.insert(OCR::normalize_utf32(line));
    }
    if (a.empty() || b.empty()){
        return a.empty() && b.empty();
    }
    size_t common = 0;
    for (const std::u32string& line : a){
        common += b.count(line);
    }
    return common * 5 >= std::max(a.size(), b.size()) * 4;
}


void open_summary(VideoStream& stream, ProControllerContext& context){
    for (size_t attempts = 0; attempts < 3; attempts++){
        pbf_press_button(context, BUTTON_A, 160ms, 400ms);
        context.wait_for_all_requests();
        {
            //  "Move", "Check summary", "Check held item", "Change markings", ...
            StoragePokemonMenuArrowFinder menu(stream.overlay());
            if (wait_until(stream, context, 5s, {menu}) < 0){
                stream.log("Mark: The menu of the Pokemon did not open.", COLOR_RED);
                pbf_mash_button(context, BUTTON_B, 1000ms);
                //  Out of the boxes? Then the cursor isn't on the Pokemon anymore.
                BoxMenuWatcher box;
                context.wait_for_all_requests();
                if (wait_until(stream, context, 5s, {box}) < 0){
                    break;
                }
                continue;
            }
        }
        pbf_press_dpad(context, DPAD_DOWN, 160ms, 400ms);
        pbf_press_button(context, BUTTON_A, 160ms, 3000ms);
        context.wait_for_all_requests();
        BoxMenuDetector box;
        if (!box.detect(stream.video().snapshot())){
            return;
        }
        stream.log("Mark: The summary did not open.", COLOR_RED);
        pbf_press_button(context, BUTTON_B, 160ms, 1000ms);
    }
    OperationFailedExceptionWithScreenshot::fire(
        ErrorReportMode::SEND_ERROR_REPORT,
        "Unable to open the summary to look for a mark. Look for yourself: the Pokemon is still there.",
        stream
    );
}

}



void prepare_mark_check(Language language){
    OCR::ensure_paddle_ocr_instance(language).detector();
}


MarkResult check_mark_from_box(
    VideoStream& stream, ProControllerContext& context,
    Language language
){
    open_summary(stream, context);

    const std::vector<std::string> first = read_page(stream, context, language, "page 1");
    std::vector<std::string> last = first;
    bool other_page = false;
    for (size_t page = 2; page <= MAX_PAGES; page++){
        pbf_press_dpad(context, DPAD_RIGHT, 160ms, 1200ms);
        std::vector<std::string> current = read_page(stream, context, language, "page " + std::to_string(page));
        const MarkResult result = find_mark(language, current, false);
        if (result.mark != Mark::NONE){
            stream.log("Mark: " + mark_to_string(result.mark) + ", from \"" + result.text + "\"", COLOR_BLUE);
            return result;
        }
        if (is_same_page(last, current)){
            break;
        }
        if (page > 2 && is_same_page(first, current)){
            //  It started again at the first page.
            pbf_press_dpad(context, DPAD_LEFT, 160ms, 1200ms);
            break;
        }
        last = std::move(current);
        other_page = true;
    }

    //  The page can have only the icon. With A the game shows the name and the title.
    //  What is on every page, such as the name of the Pokemon, is no title.
    pbf_press_button(context, BUTTON_A, 160ms, 1200ms);
    std::vector<std::string> lines = read_page(stream, context, language, "last page after A");
    if (!other_page || lines.empty()){
        stream.log("Mark: The pages of the summary could not be read. Look for yourself.", COLOR_RED);
        return {Mark::UNKNOWN, ""};
    }
    std::erase_if(lines, [&](const std::string& line){
        return std::find(first.begin(), first.end(), line) != first.end();
    });
    const MarkResult result = find_mark(language, lines, true);
    stream.log(
        "Mark: " + mark_to_string(result.mark) + (result.text.empty() ? "" : ", from \"" + result.text + "\""),
        result.mark == Mark::NONE ? COLOR_PURPLE : COLOR_BLUE
    );
    return result;
}



}
}
}
