/*  PokemonLZA - New species finder
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 *  Stops at a wild Pokemon of a species that was not caught yet.
 *
 */

#ifndef PokemonAutomation_PokemonLZA_NewSpeciesFinder_H
#define PokemonAutomation_PokemonLZA_NewSpeciesFinder_H

#include <memory>
#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{


class NewSpeciesFinder_Descriptor : public SingleSwitchProgramDescriptor{
public:
    NewSpeciesFinder_Descriptor();

    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
};


class NewSpeciesFinder : public SingleSwitchProgramInstance, public ConfigOption::Listener{
public:
    using Descriptor = NewSpeciesFinder_Descriptor;
    NewSpeciesFinder();
    virtual ~NewSpeciesFinder();

    virtual void program(SingleSwitchProgramEnvironment& env, ProControllerContext& context) override;

    enum class Place{
        WILD_ZONE,
        HYPERSPACE,
    };

private:
    virtual void on_config_value_changed(void* object) override;

    EnumDropdownOption<Place> PLACE;
    SimpleIntegerOption<uint32_t> REFRESHES;
    SimpleIntegerOption<uint16_t> LEAST_CALORIES;

    EventNotificationOption NOTIFICATION_FOUND;
    EventNotificationOption NOTIFICATION_STATUS;
    EventNotificationsOption NOTIFICATIONS;
};



} // namespace PokemonLZA
} // namespace NintendoSwitch
} // namespace PokemonAutomation
#endif
