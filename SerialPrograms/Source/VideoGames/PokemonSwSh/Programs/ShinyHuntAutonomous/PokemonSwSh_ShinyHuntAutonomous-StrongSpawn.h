/*  Shiny Hunt Autonomous - StrongSpawn
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#ifndef PokemonAutomation_PokemonSwSh_ShinyHuntAutonomousStrongSpawn_H
#define PokemonAutomation_PokemonSwSh_ShinyHuntAutonomousStrongSpawn_H

#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/TimeDurationOption.h"
#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "NintendoSwitch/Options/NintendoSwitch_StartInGripMenuOption.h"
#include "NintendoSwitch/Options/NintendoSwitch_GoHomeWhenDoneOption.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"
#include "Pokemon/Options/Pokemon_EncounterBotOptions.h"
#include "VideoGames/PokemonSwSh/Options/PokemonSwSh_DateToucher.h"
#include "VideoGames/PokemonSwSh/Options/PokemonSwSh_EncounterBotCommon.h"
#include "VideoGames/PokemonSwSh/Options/PokemonSwSh_WalkDirection.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{

using namespace Pokemon;



class ShinyHuntAutonomousStrongSpawn_Descriptor : public SingleSwitchProgramDescriptor{
public:
    ShinyHuntAutonomousStrongSpawn_Descriptor();

    virtual std::unique_ptr<StatsTracker> make_stats() const override;
};



class ShinyHuntAutonomousStrongSpawn : public SingleSwitchProgramInstance{
public:
    using Descriptor = ShinyHuntAutonomousStrongSpawn_Descriptor;
    ShinyHuntAutonomousStrongSpawn();
    virtual void program(SingleSwitchProgramEnvironment& env, ProControllerContext& context) override;

private:
    //  AIPlaysAll: walks until a battle starts.
    enum class Walk{
        NO_BATTLE,
        BATTLE,
        MISSED_START,   //  Its menu is there already: too late to see whether it is shiny.
    };
    Walk walk_to_battle(SingleSwitchProgramEnvironment& env, ProControllerContext& context) const;

private:
    StartInGripOrGameOption START_LOCATION;
    GoHomeWhenDoneOption GO_HOME_WHEN_DONE;
    TimeRollbackHoursOption TIME_ROLLBACK_HOURS;

    EncounterBotLanguage LANGUAGE;
    MillisecondsOption WALK_TIME;
    EnumDropdownOption<WalkDirection> WALK_DIRECTION;
    EncounterBotCommonOptions ENCOUNTER_BOT_OPTIONS;

    EventNotificationsOption NOTIFICATIONS;

//    SectionDivider m_advanced_options;
};

}
}
}
#endif
