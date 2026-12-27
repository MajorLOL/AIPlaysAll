/*  Mass Evolver
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  Give Rare Candy or Exp. Candy to a whole party, or to boxes of Pokemon, and
 *  let them evolve.
 */

#ifndef PokemonAutomation_PokemonSV_MassEvolve_H
#define PokemonAutomation_PokemonSV_MassEvolve_H

#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"
#include "NintendoSwitch/Options/NintendoSwitch_GoHomeWhenDoneOption.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSV{

class CandyUser;


class MassEvolve_Descriptor : public SingleSwitchProgramDescriptor{
public:
    MassEvolve_Descriptor();

    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
};


class MassEvolve : public SingleSwitchProgramInstance, public ConfigOption::Listener{
public:
    using Descriptor = MassEvolve_Descriptor;

    ~MassEvolve();
    MassEvolve();

    virtual void program(SingleSwitchProgramEnvironment& env, ProControllerContext& context) override;

private:
    virtual void on_config_value_changed(void* object) override;

    //  In the bag, for these slots of the party. Returns false once the candies
    //  are used up.
    bool evolve_slots(SingleSwitchProgramEnvironment& env, CandyUser& candies, size_t first, size_t count);


private:
    StaticTextOption INSTRUCTIONS;
    StaticTextOption INSTRUCTIONS_BOXES;

    GoHomeWhenDoneOption GO_HOME_WHEN_DONE;

    enum class Who{
        PARTY,
        BOXES,
    };
    EnumDropdownOption<Who> WHO;

    SimpleIntegerOption<uint8_t> PARTY_COUNT;
    SimpleIntegerOption<uint8_t> BOXES;
    SimpleIntegerOption<uint16_t> CANDIES;
    SimpleIntegerOption<uint8_t> ROUNDS;

    EventNotificationOption NOTIFICATION_STATUS_UPDATE;
    EventNotificationsOption NOTIFICATIONS;
};


}
}
}
#endif
