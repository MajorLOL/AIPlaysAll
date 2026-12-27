/*  PokemonSwSh Battle Tower
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The Single Battles of the Battle Tower in Wyndon, against the computer.
 *
 */

#ifndef PokemonAutomation_PokemonSwSh_BattleTower_H
#define PokemonAutomation_PokemonSwSh_BattleTower_H

#include "Common/Cpp/Options/BooleanCheckBoxOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"
#include "NintendoSwitch/Options/NintendoSwitch_StartInGripMenuOption.h"
#include "PokemonSwSh_BattleTeamTable.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{


class BattleTower_Descriptor : public SingleSwitchProgramDescriptor{
public:
    BattleTower_Descriptor();

    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
};


class BattleTower : public SingleSwitchProgramInstance{
public:
    using Descriptor = BattleTower_Descriptor;
    BattleTower();

    virtual void program(SingleSwitchProgramEnvironment& env, ProControllerContext& context) override;

private:
    StartInGripOrGameOption START_LOCATION;

    StaticTextOption PREPARATION;
    BattleTeamTable TEAM;
    BooleanCheckBoxOption BY_EFFECT;

    SimpleIntegerOption<uint32_t> BATTLES;
    SimpleIntegerOption<uint32_t> LOSSES_IN_A_ROW;

    EventNotificationOption NOTIFICATION_STATUS_UPDATE;
    EventNotificationsOption NOTIFICATIONS;
};



}
}
}
#endif
