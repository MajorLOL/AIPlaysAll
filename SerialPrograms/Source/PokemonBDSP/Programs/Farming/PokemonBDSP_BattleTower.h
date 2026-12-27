/*  Battle Tower
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 *  Plays single battles in the Battle Tower for BP, with a team that the player brings.
 *
 */

#ifndef PokemonAutomation_PokemonBDSP_BattleTower_H
#define PokemonAutomation_PokemonBDSP_BattleTower_H

#include "Common/Cpp/Options/BooleanCheckBoxOption.h"
#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "CommonTools/Options/LanguageOCROption.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"
#include "NintendoSwitch/Options/NintendoSwitch_GoHomeWhenDoneOption.h"
#include "PokemonBDSP_BattleTowerLogic.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{


class BattleTower_Descriptor : public SingleSwitchProgramDescriptor{
public:
    BattleTower_Descriptor();

    class Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
};


class BattleTower : public SingleSwitchProgramInstance{
public:
    using Descriptor = BattleTower_Descriptor;
    BattleTower();

    virtual void program(SingleSwitchProgramEnvironment& env, ProControllerContext& context) override;

private:
    class Run;

    enum class Start{
        AT_THE_COUNTER,
        IN_A_BATTLE,
    };

    StaticTextOption HOW_TO;

    GoHomeWhenDoneOption GO_HOME_WHEN_DONE;

    OCR::LanguageOCROption LANGUAGE;
    EnumDropdownOption<Start> START;
    SimpleIntegerOption<uint8_t> WON_IN_SET;

    IntegerEnumDropdownOption MOVE_ORDER0;
    IntegerEnumDropdownOption MOVE_ORDER1;
    IntegerEnumDropdownOption MOVE_ORDER2;

    SimpleIntegerOption<uint16_t> SETS;
    BooleanCheckBoxOption STOP_AT_LOSS;

    EventNotificationOption NOTIFICATION_STATUS_UPDATE;
    EventNotificationsOption NOTIFICATIONS;
};



}
}
}
#endif
