/*  Pokemon LZA - Trade Helper
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 */

#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "Pokemon/Pokemon_Strings.h"
#include "VideoGames/PokemonLZA/Inference/Boxes/PokemonLZA_BoxDetection.h"
#include "VideoGames/PokemonLZA/Inference/Boxes/PokemonLZA_BoxInfoDetector.h"
#include "VideoGames/PokemonLZA/Resources/PokemonLZA_AvailablePokemon.h"
#include "PokemonLZA_LinkTrade.h"
#include "PokemonLZA_TradeRoutines.h"
#include "PokemonLZA_TradeHelper.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{

using namespace Pokemon;


TradeHelper_Descriptor::TradeHelper_Descriptor()
    : MultiSwitchProgramDescriptor(
        "PokemonLZA:TradeHelper",
        STRING_POKEMON + " LZA", TRADE_HELPER_NAME,
        "",
        TRADE_HELPER_DESCRIPTION,
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_NoRestrictions,
        FeedbackType::REQUIRED,
        AllowCommandsWhenRunning::DISABLE_COMMANDS,
        2, 2, 2
    )
{}
std::unique_ptr<StatsTracker> TradeHelper_Descriptor::make_stats() const{
    return std::make_unique<TradeHelperStats>();
}


namespace{

TradeHelperSlot read_slot(ConsoleHandle& console, ProControllerContext& context, Language, int, int){
    //  The game needs a moment to show what is under the cursor.
    context.wait_for_all_requests();
    context.wait_for(600ms);
    SomethingInBoxCellDetector something(COLOR_BLUE);
    BoxDexNumberDetector number(console);
    TradeHelperSlot ret;
    for (int c = 0; c < 3; c++){
        const VideoSnapshot screen = console.video().snapshot();
        if (screen){
            ret.there = something.detect(screen);
            if (ret.there && number.detect(screen)){
                //  The Pokedex number, so a nickname and the language do not matter.
                const std::vector<std::string>& slugs =
                    number.dex_type() == DexType::HYPERSPACE ? HYPERSPACE_DEX_SLUGS() : LUMIOSE_DEX_SLUGS();
                const size_t index = number.dex_number();
                if (index >= 1 && index <= slugs.size()){
                    ret.slug = slugs[index - 1];
                    return ret;
                }
            }
        }
        context.wait_for(300ms);
    }
    return ret;
}

TradeHelperGame trade_helper_game(){
    return {
        .id = "PokemonLZA",
        .by_name = false,
        .link = link_trade_game,
        .go_to = [](const ProgramInfo& info, ConsoleHandle& console, ProControllerContext& context, int row, int col){
            //  Its row 0 is the party.
            BoxDetector(COLOR_RED, &console.overlay()).move_cursor(info, console, context, (uint8_t)(row + 1), (uint8_t)col);
        },
        .read = read_slot,
        .change_box = [](ProControllerContext& context, bool right){
            pbf_press_button(context, right ? BUTTON_R : BUTTON_L, 480ms, 800ms);
        },
        .trade = [](ConsoleHandle& console, ProControllerContext& context, MultiConsoleErrorState& tracker){
            TradeStats stats;
            trade_current_pokemon(console, context, tracker, stats);
        },
    };
}

}


TradeHelper::TradeHelper()
    : TradeHelperProgram(trade_helper_game(), BUTTON_LCLICK)
{}



}
}
}
