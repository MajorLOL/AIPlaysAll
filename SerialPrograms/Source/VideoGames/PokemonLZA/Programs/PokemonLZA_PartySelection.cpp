/*  Party Selection
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 */

#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/NintendoSwitch_ConsoleHandle.h"
#include "VideoGames/PokemonLZA/Inference/PokemonLZA_OverworldPartySelectionDetector.h"
#include "PokemonLZA_PartySelection.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{

using namespace std::chrono_literals;


bool select_first_in_party(const PartySelectionHooks& hooks){
    //  Five presses from the right end, and as many again for dropped ones.
    constexpr size_t MOST_PRESSES = 10;
    for (size_t presses = 0;; presses++){
        const std::optional<uint8_t> selected = hooks.selected();
        if (!selected){
            return false;
        }
        if (*selected == 0){
            return true;
        }
        if (presses == MOST_PRESSES){
            return false;
        }
        hooks.press_left();
    }
}

bool select_first_in_party(ConsoleHandle& console, ProControllerContext& context){
    const bool selected = select_first_in_party(PartySelectionHooks{
        .selected = [&]() -> std::optional<uint8_t>{
            OverworldPartySelectionWatcher party(COLOR_WHITE, &console.overlay());
            context.wait_for_all_requests();
            if (wait_until(console, context, 3000ms, {party}) != 0){
                return std::nullopt;
            }
            OverworldPartySelectionDetector detector;
            detector.detect(*party.last_detected_frame());
            return detector.selected_party_idx();
        },
        .press_left = [&]{
            pbf_press_dpad(context, DPAD_LEFT, 80ms, 420ms);
        },
    });
    if (selected){
        console.log_info("The left Pokemon of the party is up next.");
    }else{
        console.log_warning("Could not put the left Pokemon of the party up next.");
    }
    return selected;
}



}
}
}
