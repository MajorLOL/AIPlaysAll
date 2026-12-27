/*  Link Trade: what the programs of the games share
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 *  - The option of the programs for two consoles to connect them with a code.
 *  - The program for one console: Box Trade With a Link Code.
 *
 *  A game gives its screens and its way to the code, and nothing else.
 *
 */

#ifndef PokemonAutomation_NintendoSwitch_LinkTradePrograms_H
#define PokemonAutomation_NintendoSwitch_LinkTradePrograms_H

#include <atomic>
#include "Common/Cpp/Options/BooleanCheckBoxOption.h"
#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/FixedCodeOption.h"
#include "Common/Cpp/Options/GroupOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"
#include "NintendoSwitch/NintendoSwitch_MultiSwitchProgram.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"
#include "NintendoSwitch_LinkTradeFlow.h"

namespace PokemonAutomation{
    class ImageViewRGB32;
    struct ProgramInfo;
namespace NintendoSwitch{


struct LinkTradeGame{
    LinkScreen (*read)(const ImageViewRGB32& screen);
    //  From the overworld or the main menu, until the boxes of the trade show.
    LinkTradeResult (*connect)(
        const ProgramInfo& info, ConsoleHandle& console, ProControllerContext& context,
        const LinkTradeConsole& trade_console,
        const std::string& code, bool internet, Milliseconds partner_wait
    );
};


//  The flow on a real console. Both must outlive it.
LinkTradeConsole make_link_trade_console(
    ConsoleHandle& console, ProControllerContext& context,
    LinkScreen (*read)(const ImageViewRGB32& screen)
);



enum class LinkTradeWhere{
    INTERNET,
    NEARBY,
};
class LinkTradeWhereOption : public EnumDropdownOption<LinkTradeWhere>{
public:
    LinkTradeWhereOption();
};

class PartnerWaitOption : public SimpleIntegerOption<uint32_t>{
public:
    explicit PartnerWaitOption(std::string label);
    Milliseconds milliseconds() const;
};


//  Off by default: then the consoles must be in a trade with each other already.
class ConnectWithCodeOption : public GroupOption{
public:
    ConnectWithCodeOption();

    StaticTextOption INSTRUCTIONS;
    BooleanCheckBoxOption RANDOM_CODE;
    FixedCodeOption CODE;
    LinkTradeWhereOption WHERE;
    PartnerWaitOption PARTNER_WAIT;
    SimpleIntegerOption<uint8_t> FIRST_BOX_1;
    SimpleIntegerOption<uint8_t> FIRST_BOX_2;
};

//  Both consoles, from the overworld or the main menu to the boxes of a trade
//  with each other. Throws when that fails.
void connect_consoles_with_code(
    MultiSwitchProgramEnvironment& env, CancellableScope& scope,
    const ConnectWithCodeOption& option, const LinkTradeGame& game
);



class LinkTradeStats : public StatsTracker{
public:
    LinkTradeStats();
    std::atomic<uint64_t>& m_trades;
    std::atomic<uint64_t>& m_cancelled;
    std::atomic<uint64_t>& m_empty;
    std::atomic<uint64_t>& m_shinies;
    std::atomic<uint64_t>& m_refused;
    std::atomic<uint64_t>& m_errors;
};

//  The description of the program, the same in every game.
extern const char* const BOX_TRADE_WITH_CODE_NAME;
extern const char* const BOX_TRADE_WITH_CODE_DESCRIPTION;

class BoxTradeWithCodeProgram : public SingleSwitchProgramInstance{
public:
    //  `connect_button`: does nothing where the program starts.
    BoxTradeWithCodeProgram(const LinkTradeGame& game, Button connect_button);

    virtual void program(SingleSwitchProgramEnvironment& env, ProControllerContext& context) override;

private:
    const LinkTradeGame& m_game;
    const Button m_connect_button;

    FixedCodeOption CODE;
    LinkTradeWhereOption WHERE;
    SimpleIntegerOption<uint8_t> FIRST_BOX;
    SimpleIntegerOption<uint8_t> BOXES;
    SimpleIntegerOption<uint32_t> MAX_TRADES;
    PartnerWaitOption PARTNER_WAIT;
    BooleanCheckBoxOption SKIP_SHINIES;

    EventNotificationOption NOTIFICATION_STATUS_UPDATE;
    EventNotificationsOption NOTIFICATIONS;
};



}
}
#endif
