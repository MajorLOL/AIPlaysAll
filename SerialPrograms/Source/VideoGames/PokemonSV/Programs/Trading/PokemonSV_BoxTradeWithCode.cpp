/*  Pokemon SV - Box Trade With a Link Code
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 */

#include "Pokemon/Pokemon_Strings.h"
#include "PokemonSV_LinkTrade.h"
#include "PokemonSV_BoxTradeWithCode.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSV{

using namespace Pokemon;


BoxTradeWithCode_Descriptor::BoxTradeWithCode_Descriptor()
    : SingleSwitchProgramDescriptor(
        "PokemonSV:BoxTradeWithCode",
        STRING_POKEMON + " SV", BOX_TRADE_WITH_CODE_NAME,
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
    : BoxTradeWithCodeProgram(link_trade_game(), BUTTON_LCLICK)
{}



}
}
}
