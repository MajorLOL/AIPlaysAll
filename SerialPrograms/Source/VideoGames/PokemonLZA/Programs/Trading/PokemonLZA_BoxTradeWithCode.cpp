/*  Pokemon LZA - Box Trade With a Link Code
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 */

#include "Pokemon/Pokemon_Strings.h"
#include "PokemonLZA_LinkTrade.h"
#include "PokemonLZA_BoxTradeWithCode.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{

using namespace Pokemon;


BoxTradeWithCode_Descriptor::BoxTradeWithCode_Descriptor()
    : SingleSwitchProgramDescriptor(
        "PokemonLZA:BoxTradeWithCode",
        STRING_POKEMON + " LZA", BOX_TRADE_WITH_CODE_NAME,
        "",
        BOX_TRADE_WITH_CODE_DESCRIPTION,
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_NoRestrictions,
        FeedbackType::REQUIRED,
        AllowCommandsWhenRunning::DISABLE_COMMANDS
    )
{}
std::unique_ptr<StatsTracker> BoxTradeWithCode_Descriptor::make_stats() const{
    return std::make_unique<LinkTradeStats>();
}


BoxTradeWithCode::BoxTradeWithCode()
    : BoxTradeWithCodeProgram(link_trade_game(), BUTTON_L)
{}



}
}
}
