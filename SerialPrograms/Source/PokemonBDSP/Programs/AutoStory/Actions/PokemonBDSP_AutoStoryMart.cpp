/*  BDSP AutoStory - Poke Mart
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <format>
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "PokemonBDSP/Inference/PokemonBDSP_DialogDetector.h"
#include "PokemonBDSP/Programs/AutoStory/Detect/PokemonBDSP_AutoStoryJourneyScreens.h"
#include "PokemonBDSP/Programs/AutoStory/Utils/PokemonBDSP_AutoStoryLanguage.h"
#include "PokemonBDSP/Programs/AutoStory/Utils/PokemonBDSP_AutoStoryWalkScreen.h"
#include "PokemonBDSP_AutoStoryBagItemReader.h"
#include "PokemonBDSP_AutoStoryMenuSteps.h"
#include "PokemonBDSP_AutoStoryTalkOver.h"
#include "PokemonBDSP_AutoStoryTalks.h"
#include "PokemonBDSP_AutoStoryMart.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{

using namespace std::chrono_literals;
using Pokemon::StoryFailure;
using Pokemon::StoryItem;


QuantityPicker::QuantityPicker(int wanted)
    : m_wanted(std::max(wanted, 1))
{}
QuantityPicker::Press QuantityPicker::next(std::optional<int> read){
    //  More than one press away from what it was: a misread.
    const bool wrapped = read == 1 && m_at > 1 && m_presses > 0;
    if (wrapped && !m_capped){
        //  One too many for the money: back down to the most there is.
        m_capped = true;
        m_presses++;
        return Press::DOWN;
    }
    if (m_capped){
        m_at = read.value_or(m_at - 1);
        return Press::DONE;
    }
    if (read && *read >= 1 && *read <= m_at + 1 && *read + 2 >= m_at){
        m_at = *read;
    }
    if (m_at == m_wanted || m_presses >= 200){
        return Press::DONE;
    }
    m_presses++;
    if (m_at > m_wanted){
        m_at--;
        return Press::DOWN;
    }
    m_at++;
    return Press::UP;
}


namespace{

VideoSnapshot screen_now(VideoStream& stream, ProControllerContext& context){
    context.wait_for_all_requests();
    return stream.video().snapshot();
}

//  What a line of the list is: its slug ("" for an item that the story does
//  not know), and its picture, to see whether the next one is another.
struct MartLine{
    std::string slug;
    ImageRGB32 name;
};
std::optional<MartLine> read_mart_line(VideoStream& stream, ProControllerContext& context){
    for (size_t attempt = 0; attempt < 5; attempt++){
        const VideoSnapshot frame = screen_now(stream, context);
        const std::optional<ImageFloatBox> cursor = frame ? mart_cursor(*frame.frame) : std::nullopt;
        if (cursor){
            const ImageViewRGB32 name = extract_box_reference(*frame.frame, mart_name_box(*cursor));
            return MartLine{read_bag_item_slug(stream.logger(), story_language(), name), name.scale_to(160, 24)};
        }
        pbf_wait(context, 200ms);
    }
    return std::nullopt;
}

//  The selected line onto the item. The list is looked through down to its
//  end, then up to its start.
bool find_in_mart(VideoStream& stream, ProControllerContext& context, const std::string& slug){
    constexpr size_t LONGEST_LIST = 40;
    //  The name's picture changes by far more from one item to another.
    constexpr double SAME_NAME = 10.0;
    for (const DpadPosition way : {DPAD_DOWN, DPAD_UP}){
        ImageRGB32 first;
        ImageRGB32 last;
        size_t same = 0;
        for (size_t line = 0; line < LONGEST_LIST && same < 2; line++){
            std::optional<MartLine> now = read_mart_line(stream, context);
            if (!now){
                stream.log("[Mart] The list is not on the screen.", COLOR_ORANGE);
                return false;
            }
            stream.log(std::format("[Mart] This line reads \"{}\".", now->slug));
            if (now->slug == slug){
                return true;
            }
            same = last && walk_screen_change(last, now->name) < SAME_NAME ? same + 1 : 0;
            if (same == 0 && line >= 3 && walk_screen_change(first, now->name) < SAME_NAME){
                //  Around the whole list, if it goes on at the top.
                return false;
            }
            if (!first){
                first = now->name.copy();
            }
            last = std::move(now->name);
            pbf_press_dpad(context, way, 80ms, 250ms);
        }
    }
    return false;
}

//  The number of the selected item in the Bag, the same twice.
std::optional<int> owned_now(VideoStream& stream, ProControllerContext& context){
    std::optional<int> last;
    for (size_t attempt = 0; attempt < 4; attempt++){
        const VideoSnapshot frame = screen_now(stream, context);
        const std::optional<int> read = frame ? read_mart_owned(stream.logger(), *frame.frame) : std::nullopt;
        if (read && read == last){
            return read;
        }
        last = read;
        pbf_wait(context, 200ms);
    }
    return std::nullopt;
}

int set_quantity(VideoStream& stream, ProControllerContext& context, int wanted){
    QuantityPicker picker(wanted);
    while (true){
        const VideoSnapshot frame = screen_now(stream, context);
        const std::optional<int> read = frame ? read_mart_quantity(stream.logger(), *frame.frame) : std::nullopt;
        const QuantityPicker::Press press = picker.next(read);
        if (press == QuantityPicker::Press::DONE){
            break;
        }
        pbf_press_dpad(context, press == QuantityPicker::Press::UP ? DPAD_UP : DPAD_DOWN, 80ms, 200ms);
    }
    if (picker.capped()){
        stream.log(std::format("[Mart] The money is enough for {} of the {}.", picker.quantity(), wanted), COLOR_ORANGE);
    }
    return picker.quantity();
}

//  "button" through the clerk's lines until the list is there without one.
bool back_to_list(VideoStream& stream, ProControllerContext& context, Button button){
    for (size_t press = 0; press < 12; press++){
        const VideoSnapshot frame = screen_now(stream, context);
        if (frame && !ShortDialogDetector().detect(*frame.frame) && mart_cursor(*frame.frame)){
            return true;
        }
        pbf_press_button(context, button, 80ms, 900ms);
    }
    return false;
}

enum class Purchase{ BOUGHT, NO_MONEY, FAILED };

//  The selected item, "count" of them.
Purchase buy_selected(VideoStream& stream, ProControllerContext& context, const std::string& slug, int count){
    pbf_press_button(context, BUTTON_A, 80ms, 0ms);
    context.wait_for_all_requests();
    if (!dialogue_opens(stream, context, 3s)){
        return Purchase::FAILED;
    }
    //  "So how many ...?" types itself out first.
    pbf_wait(context, 800ms);
    const int asked = set_quantity(stream, context, count);
    pbf_press_button(context, BUTTON_A, 80ms, 300ms);
    context.wait_for_all_requests();
    //  "So you want ...?" with Yes and No. "You don't have enough money"
    //  has none.
    if (!wait_for_choice_menu(stream, context, slug, {.limit = 4s})){
        return back_to_list(stream, context, BUTTON_B) ? Purchase::NO_MONEY : Purchase::FAILED;
    }
    if (choose_entry(stream, context, slug, 0)){
        return Purchase::FAILED;
    }
    stream.log(std::format("[Mart] Asked for {} of {}.", asked, slug));
    return back_to_list(stream, context, BUTTON_A) ? Purchase::BOUGHT : Purchase::FAILED;
}

struct ItemResult{
    bool in_shop = false;
    std::optional<StoryFailure> failure;
};

ItemResult buy_item(VideoStream& stream, ProControllerContext& context, const StoryItem& item){
    if (!find_in_mart(stream, context, item.item)){
        stream.log(std::format("[Mart] This shop has no {}.", item.item), COLOR_ORANGE);
        return {};
    }
    const std::optional<int> before = owned_now(stream, context);
    const int need = (int)item.quantity - before.value_or(0);
    stream.log(std::format(
        "[Mart] {}: {} in the Bag, {} wanted.",
        item.item, before ? std::to_string(*before) : "an unread number", item.quantity
    ));
    if (need <= 0){
        return {.in_shop = true};
    }
    switch (buy_selected(stream, context, item.item, need)){
    case Purchase::BOUGHT:
        break;
    case Purchase::NO_MONEY:
        stream.log(std::format("[Mart] No money for {}.", item.item), COLOR_ORANGE);
        return {.in_shop = true};
    case Purchase::FAILED:
        return {
            .in_shop = true,
            .failure = StoryFailure{.code = "purchase_failed", .detail = std::format("{}: the shop's screens did not come", item.item)},
        };
    }
    const std::optional<int> after = owned_now(stream, context);
    if (before && after && *after <= *before){
        return {
            .in_shop = true,
            .failure = StoryFailure{.code = "purchase_failed", .detail = std::format("{}: still {} in the Bag", item.item, *after)},
        };
    }
    return {.in_shop = true};
}

//  B out of the list, B for "No, thanks", and "Do come again!". The list
//  has nothing that the overworld's own detector would see.
bool leave_mart(VideoStream& stream, ProControllerContext& context){
    size_t clear = 0;
    for (size_t press = 0; press < 20; press++){
        const VideoSnapshot frame = screen_now(stream, context);
        const bool shop = !frame || mart_cursor(*frame.frame) || read_choice_menu(*frame.frame) ||
            ShortDialogDetector().detect(*frame.frame);
        if (shop){
            clear = 0;
            pbf_press_button(context, BUTTON_B, 80ms, 700ms);
            continue;
        }
        if (++clear >= 3){
            return true;
        }
        pbf_wait(context, 300ms);
    }
    return false;
}

}


std::optional<StoryFailure> buy_items(
    VideoStream& stream, ProControllerContext& context,
    const std::vector<StoryItem>& items
){
    const std::string label = "Poke Mart";
    pbf_press_button(context, BUTTON_A, 80ms, 0ms);
    context.wait_for_all_requests();
    if (!dialogue_opens(stream, context, 3s)){
        return StoryFailure{.code = "clerk_silent", .detail = "nobody at the counter answers to A"};
    }
    //  "I'm here to buy" is the first of the three.
    if (!wait_for_choice_menu(stream, context, label, {.limit = 15s, .lines = 4})){
        return StoryFailure{.code = "clerk_silent", .detail = "the clerk does not ask what we want"};
    }
    if (std::optional<StoryFailure> failure = choose_entry(stream, context, label, 0)){
        return failure;
    }
    MartListWatcher list;
    if (wait_until(stream, context, 8s, {{list, 100ms}}) != 0){
        return StoryFailure{.code = "mart_list_not_read", .detail = "the shop's list is not on the screen"};
    }
    pbf_wait(context, 700ms);

    size_t in_shop = 0;
    for (const StoryItem& item : items){
        ItemResult result = buy_item(stream, context, item);
        if (result.failure){
            return std::move(result.failure);
        }
        in_shop += result.in_shop;
    }

    if (!leave_mart(stream, context)){
        return StoryFailure{.code = "mart_stayed_open", .detail = "the shop's list stays on the screen after B"};
    }
    talk_over(stream, context, label, {.settle = settle_rule(SettleKind::TALK)});
    if (in_shop == 0 && !items.empty()){
        return StoryFailure{.code = "items_not_sold", .detail = "none of the items were read in the shop's list"};
    }
    return std::nullopt;
}



}
}
}
