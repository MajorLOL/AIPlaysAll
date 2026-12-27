/*  PokemonSwSh Champion Cup
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The tournament of Wyndon Stadium after the story, over and over, for money.
 *
 */

#ifndef PokemonAutomation_PokemonSwSh_ChampionCup_H
#define PokemonAutomation_PokemonSwSh_ChampionCup_H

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


class ChampionCup_Descriptor : public SingleSwitchProgramDescriptor{
public:
    ChampionCup_Descriptor();

    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
};


class ChampionCup : public SingleSwitchProgramInstance{
public:
    using Descriptor = ChampionCup_Descriptor;
    ChampionCup();

    virtual void program(SingleSwitchProgramEnvironment& env, ProControllerContext& context) override;

private:
    StartInGripOrGameOption START_LOCATION;

    StaticTextOption PREPARATION;
    StaticTextOption EARNINGS;
    SimpleIntegerOption<uint8_t> PARTY_SIZE;
    BattleTeamTable TEAM;
    BooleanCheckBoxOption GOLD_RUSH;
    BooleanCheckBoxOption BY_EFFECT;

    SimpleIntegerOption<uint32_t> CUPS;
    SimpleIntegerOption<uint32_t> LOST_IN_A_ROW;

    EventNotificationOption NOTIFICATION_STATUS_UPDATE;
    EventNotificationsOption NOTIFICATIONS;
};



}
}
}
#endif
