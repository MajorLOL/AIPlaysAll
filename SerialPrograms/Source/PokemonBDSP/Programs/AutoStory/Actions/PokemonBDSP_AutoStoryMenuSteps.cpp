/*  BDSP AutoStory - Menu steps
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <cmath>
#include <format>
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "PokemonBDSP/Inference/PokemonBDSP_DialogDetector.h"
#include "PokemonBDSP_AutoStoryMenuSteps.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{

using namespace std::chrono_literals;
using Pokemon::StoryFailure;


namespace{

std::optional<ChoiceMenu> menu_now(VideoStream& stream, ProControllerContext& context, Milliseconds limit){
    context.wait_for_all_requests();
    const WallClock deadline = current_time() + limit;
    while (true){
        const VideoSnapshot frame = stream.video().snapshot();
        if (frame){
            if (std::optional<ChoiceMenu> menu = read_choice_menu(*frame.frame)){
                return menu;
            }
        }
        if (current_time() >= deadline){
            return std::nullopt;
        }
        context.wait_for(100ms);
    }
}

//  Whether these are the same menu with the arrow at the same entry.
bool same_menu(const ChoiceMenu& a, const ChoiceMenu& b){
    return a.selected == b.selected &&
        std::abs(a.arrow.x - b.arrow.x) < 0.02 && std::abs(a.top - b.top) < 0.02;
}

//  Whether the menu goes away, or makes place for another, within 3 s.
bool menu_leaves(VideoStream& stream, ProControllerContext& context, const ChoiceMenu& menu){
    context.wait_for_all_requests();
    const WallClock deadline = current_time() + 3s;
    size_t gone = 0;
    while (current_time() < deadline){
        const VideoSnapshot frame = stream.video().snapshot();
        if (frame){
            const std::optional<ChoiceMenu> now = read_choice_menu(*frame.frame);
            gone = now && same_menu(*now, menu) ? 0 : gone + 1;
            if (gone >= 3){
                return true;
            }
        }
        context.wait_for(100ms);
    }
    return false;
}

}


MenuPress menu_press(size_t selected, size_t index){
    return selected == index ? MenuPress::A : selected < index ? MenuPress::DOWN : MenuPress::UP;
}

bool wait_for_choice_menu(VideoStream& stream, ProControllerContext& context, const std::string& label, const MenuWait& wait){
    const WallClock deadline = current_time() + wait.limit;
    size_t lines = 0;
    while (current_time() < deadline){
        ChoiceMenuWatcher menu;
        context.wait_for_all_requests();
        if (wait_until(stream, context, 1500ms, {{menu}}) == 0){
            return true;
        }
        //  A line that is on the screen without a menu waits for its A.
        const VideoSnapshot frame = stream.video().snapshot();
        if (lines < wait.lines && frame && ShortDialogDetector().detect(*frame.frame)){
            lines++;
            pbf_press_button(context, BUTTON_A, 80ms, 200ms);
        }
    }
    stream.log(std::format("[Menu] {}: no menu after {} lines.", label, lines), COLOR_ORANGE);
    return false;
}

std::optional<StoryFailure> choose_entry(
    VideoStream& stream, ProControllerContext& context, const std::string& label, size_t index
){
    //  A press can be lost, and longer menus than this are not in the story.
    constexpr size_t MAX_PRESSES = 16;
    std::optional<size_t> before;
    size_t stuck = 0;
    size_t confirmed = 0;
    for (size_t press = 0; press < MAX_PRESSES; press++){
        const std::optional<ChoiceMenu> menu = menu_now(stream, context, 2000ms);
        if (!menu){
            return StoryFailure{.code = "menu_not_read", .detail = std::format("{}: the menu is not on the screen", label)};
        }
        stream.log(std::format("[Menu] {}: at entry {}, to entry {}.", label, menu->selected + 1, index + 1));
        const MenuPress next = menu_press(menu->selected, index);
        if (next == MenuPress::A){
            pbf_press_button(context, BUTTON_A, 80ms, 200ms);
            if (menu_leaves(stream, context, *menu)){
                return std::nullopt;
            }
            if (++confirmed >= 2){
                return StoryFailure{.code = "menu_stayed", .detail = std::format("{}: the menu stays after A", label)};
            }
            continue;
        }
        stuck = before == menu->selected ? stuck + 1 : 0;
        before = menu->selected;
        if (stuck >= 3){
            break;
        }
        pbf_press_dpad(context, next == MenuPress::DOWN ? DPAD_DOWN : DPAD_UP, 80ms, 300ms);
    }
    return StoryFailure{.code = "no_such_entry", .detail = std::format("{}: the arrow does not get to entry {}", label, index + 1)};
}



}
}
}
