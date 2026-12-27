/*  Diglett Farmer
 *
 *  From: AIPlaysAll
 *
 *  The way through the tunnel comes from dayfine/GamePilot (MIT), see
 *  PokemonBDSP_UndergroundNavigation.h.
 *
 */

#ifndef PokemonAutomation_PokemonBDSP_DiglettFarmer_H
#define PokemonAutomation_PokemonBDSP_DiglettFarmer_H

#include <optional>
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"
#include "NintendoSwitch/Options/NintendoSwitch_GoHomeWhenDoneOption.h"
#include "PokemonBDSP/Options/PokemonBDSP_ShortcutDirection.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{


//  What the counter does, from what is read of it. A number that jumps has to be read twice before
//  it counts.
class DiglettCounter{
public:
    enum class Change{
        None,
        Rose,
        Dropped,
        Reached,    //  The number to stop at, but not yet 40.
        Passed,     //  40, or back to a low number from just below it: the bonus started.
    };

    DiglettCounter(int stop_at);

    Change update(int count);

    //  -1 if there is none yet.
    int count() const{ return m_count; }
    //  A Dugtrio is enough to reach the number to stop at.
    bool is_close() const;

private:
    const int m_stop_at;
    int m_count = -1;
    std::optional<int> m_doubtful;
};


class DiglettFarmer_Descriptor : public SingleSwitchProgramDescriptor{
public:
    DiglettFarmer_Descriptor();

    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
};


class DiglettFarmer : public SingleSwitchProgramInstance{
public:
    using Descriptor = DiglettFarmer_Descriptor;
    DiglettFarmer();

    virtual void program(SingleSwitchProgramEnvironment& env, ProControllerContext& context) override;

private:
    class Walk;

    StaticTextOption HOW_TO;

    SimpleIntegerOption<uint32_t> STOP_AT;
    SimpleIntegerOption<uint32_t> PATIENCE;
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
