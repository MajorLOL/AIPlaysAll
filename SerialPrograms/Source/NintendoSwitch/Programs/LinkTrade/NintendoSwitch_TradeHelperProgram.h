/*  Trade Helper: what the programs of the games share
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 *  Two consoles of the same player, connected to each other in a trade. Each
 *  shows a few boxes. The program reads them, finds what the other game can
 *  only get by trading (Pokemon_TradePlanner.h), trades that there and back,
 *  and writes it in the collection. The boxes end as they began, but for what
 *  evolved on the way.
 *
 *  What keeps this safe:
 *
 *    - Before every trade both consoles read the Pokemon under the cursor again:
 *      it must be the one that was read before.
 *    - After every trade they read what came, and the program stops when it is
 *      not what the other one gave.
 *
 *  A game gives its boxes and its trade, and nothing else.
 *
 */

#ifndef PokemonAutomation_NintendoSwitch_TradeHelperProgram_H
#define PokemonAutomation_NintendoSwitch_TradeHelperProgram_H

#include <atomic>
#include <string>
#include "Common/Cpp/Options/BooleanCheckBoxOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "CommonFramework/Language.h"
#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonTools/MultiConsoleErrors.h"
#include "CommonTools/Options/LanguageOCROption.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"
#include "NintendoSwitch/NintendoSwitch_MultiSwitchProgram.h"
#include "NintendoSwitch_LinkTradePrograms.h"

namespace PokemonAutomation{
    struct ProgramInfo;
namespace NintendoSwitch{


struct TradeHelperSlot{
    bool there = false;     //  a Pokemon, not an Egg
    std::string slug;       //  empty: a nickname, or it could not be read
};

struct TradeHelperGame{
    std::string id;             //  "PokemonSV"
    //  The species are read by their names: the languages are needed.
    bool by_name = false;
    const LinkTradeGame& (*link)() = nullptr;

    //  All in the boxes of a trade. Rows 0 to 4, columns 0 to 5.
    void (*go_to)(const ProgramInfo& info, ConsoleHandle& console, ProControllerContext& context, int row, int col) = nullptr;
    //  What the cursor is on. It was moved there a moment ago.
    TradeHelperSlot (*read)(ConsoleHandle& console, ProControllerContext& context, Language language, int row, int col) = nullptr;
    void (*change_box)(ProControllerContext& context, bool right) = nullptr;
    //  Offers the Pokemon under the cursor, trades it and comes back to the boxes.
    void (*trade)(ConsoleHandle& console, ProControllerContext& context, MultiConsoleErrorState& tracker) = nullptr;
};


class TradeHelperStats : public StatsTracker{
public:
    TradeHelperStats();
    std::atomic<uint64_t>& m_read;
    std::atomic<uint64_t>& m_trades;
    std::atomic<uint64_t>& m_evolved;
    std::atomic<uint64_t>& m_errors;
};

//  The description of the program, the same in every game.
extern const char* const TRADE_HELPER_NAME;
extern const char* const TRADE_HELPER_DESCRIPTION;

class TradeHelperProgram : public MultiSwitchProgramInstance{
public:
    //  `connect_button`: does nothing where the program starts.
    TradeHelperProgram(const TradeHelperGame& game, Button connect_button);

    virtual void program(MultiSwitchProgramEnvironment& env, CancellableScope& scope) override;

private:
    const TradeHelperGame m_game;
    const Button m_connect_button;

    StaticTextOption INSTRUCTIONS;
    OCR::LanguageOCROption LANGUAGE_0;
    OCR::LanguageOCROption LANGUAGE_1;
    SimpleIntegerOption<uint8_t> BOXES;
    BooleanCheckBoxOption WITH_ITEMS;
    ConnectWithCodeOption CONNECT_WITH_CODE;

    EventNotificationOption NOTIFICATION_STATUS_UPDATE;
    EventNotificationsOption NOTIFICATIONS;
};



}
}
#endif
