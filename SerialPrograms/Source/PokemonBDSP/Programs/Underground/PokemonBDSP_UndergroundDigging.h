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
#include "PokemonBDSP/Rng/PokemonBDSP_RngDatabases.h"
#include "PokemonBDSP/Rng/PokemonBDSP_RngDisplays.h"
#include "PokemonBDSP_MiningPlay.h"
#include "PokemonBDSP_UndergroundRoute.h"
#include "PokemonBDSP_WallPredictor.h"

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
    //  Where to work out in advance what is in the walls.
    enum class WorkOut{
        Nowhere,
        InTunnel,
        ThisWall,
    };

    using Descriptor = UndergroundDigging_Descriptor;
    UndergroundDigging();

    virtual void program(SingleSwitchProgramEnvironment& env, ProControllerContext& context) override;

private:
    RunTiming run_timing() const;
    //  Finish what is on the screen, and go to the south doorway.
    void start(SingleSwitchProgramEnvironment& env, ProControllerContext& context);
    //  New dig spots, past all of them, and to a doorway: that one is returned.
    RingTile run_cycle(SingleSwitchProgramEnvironment& env, ProControllerContext& context, const RingTile& door);
    //  Only the wall in front of the player.
    void dig_this_wall(SingleSwitchProgramEnvironment& env, ProControllerContext& context);

    //  To work out the wall of the question on the screen. If that fails: with "or_stop", close the
    //  question and throw. Without, dig in any wall.
    DigForecast forecast_dig(
        SingleSwitchProgramEnvironment& env, ProControllerContext& context, WallTurn turn, bool or_stop
    );
    void press_for_forecast(
        SingleSwitchProgramEnvironment& env, ProControllerContext& context, WallTurn turn, bool or_stop
    );

    void count_dig(SingleSwitchProgramEnvironment& env, const DigResult& result);
    void save(SingleSwitchProgramEnvironment& env, ProControllerContext& context);

private:
    StaticTextOption HOW_TO;

    SimpleIntegerOption<uint32_t> CYCLES;
    EnumDropdownOption<MiningGoal> DIG_FOR;
    EnumDropdownOption<WorkOut> WORK_OUT;
    EnumDropdownOption<BdspGameVersion> GAME;
    SimpleIntegerOption<uint32_t> SLATES;
    SimpleIntegerOption<uint32_t> SAVE_EVERY;
    ShortcutDirectionOption EXPLORER_KIT;
    SimpleIntegerOption<uint32_t> RUN_TIME;

    GoHomeWhenDoneOption GO_HOME_WHEN_DONE;
    EventNotificationOption NOTIFICATION_STATUS_UPDATE;
    EventNotificationsOption NOTIFICATIONS;

    BlinkCollectionDisplay BLINKS;

    //  Kept after Stop: the next start then needs fewer blinks.
    WallPredictor m_predictor;
    size_t m_unsolved_in_a_row = 0;     //  Tries to work out the state from nothing.
    size_t m_lost_in_a_row = 0;         //  Tries to find a known state again.
};


}
}
}
#endif
