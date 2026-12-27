/*  Underground Digging
 *
 *  From: AIPlaysAll
 *
 *  Ported from dayfine/GamePilot (MIT): bdsp/programs/underground.
 *
 */

#ifndef PokemonAutomation_PokemonBDSP_UndergroundDigging_H
#define PokemonAutomation_PokemonBDSP_UndergroundDigging_H

#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"
#include "NintendoSwitch/Options/NintendoSwitch_GoHomeWhenDoneOption.h"
#include "PokemonBDSP/Options/PokemonBDSP_ShortcutDirection.h"
#include "PokemonBDSP_MiningPlay.h"
#include "PokemonBDSP_UndergroundRoute.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{


class UndergroundDigging_Descriptor : public SingleSwitchProgramDescriptor{
public:
    UndergroundDigging_Descriptor();

    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
};


class UndergroundDigging : public SingleSwitchProgramInstance{
public:
    using Descriptor = UndergroundDigging_Descriptor;
    UndergroundDigging();

    virtual void program(SingleSwitchProgramEnvironment& env, ProControllerContext& context) override;

private:
    RunTiming run_timing() const;
    //  Finish what is on the screen, and go to the south doorway.
    void start(SingleSwitchProgramEnvironment& env, ProControllerContext& context);
    //  New dig spots, past all of them, and to a doorway: that one is returned.
    RingTile run_cycle(SingleSwitchProgramEnvironment& env, ProControllerContext& context, const RingTile& door);
    void count_dig(SingleSwitchProgramEnvironment& env, const DigResult& result);
    void save(SingleSwitchProgramEnvironment& env, ProControllerContext& context);

private:
    StaticTextOption HOW_TO;

    SimpleIntegerOption<uint32_t> CYCLES;
    EnumDropdownOption<MiningGoal> DIG_FOR;
    SimpleIntegerOption<uint32_t> SLATES;
    SimpleIntegerOption<uint32_t> SAVE_EVERY;
    ShortcutDirectionOption EXPLORER_KIT;
    SimpleIntegerOption<uint32_t> RUN_TIME;

    GoHomeWhenDoneOption GO_HOME_WHEN_DONE;
    EventNotificationOption NOTIFICATION_STATUS_UPDATE;
    EventNotificationsOption NOTIFICATIONS;
};


}
}
}
#endif
