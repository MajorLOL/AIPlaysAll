/*  Pokemon Legends: Arceus - AutoStory
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Plays the story, from the beach to the credits, like the AutoStory of
 *  FireRed/LeafGreen: a script in segments that end with a save, and back to the
 *  last save when something goes wrong. The routes are made while playing, from
 *  the map that the game draws (PokemonLA_AutoStoryData.h says why).
 *
 *  Experimental: not tried on a console yet.
 *
 */

#ifndef PokemonAutomation_PokemonLA_AutoStory_H
#define PokemonAutomation_PokemonLA_AutoStory_H

#include <stdint.h>
#include <memory>
#include "Common/Cpp/Options/BooleanCheckBoxOption.h"
#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"
#include "NintendoSwitch/Options/NintendoSwitch_GoHomeWhenDoneOption.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLA{


class AutoStory_Descriptor : public SingleSwitchProgramDescriptor{
public:
    AutoStory_Descriptor();

    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
};


class AutoStory : public SingleSwitchProgramInstance{
public:
    using Descriptor = AutoStory_Descriptor;
    AutoStory();

    virtual void program(SingleSwitchProgramEnvironment& env, ProControllerContext& context) override;

    enum class Starter{
        ROWLET,
        CYNDAQUIL,
        OSHAWOTT,
    };
    enum class Companion{
        ADAMAN,
        IRIDA,
    };

private:
    StaticTextOption SETUP_TEXT;
    EnumDropdownOption<Starter> STARTER;
    EnumDropdownOption<Companion> COMPANION;
    IntegerEnumDropdownOption START_SEGMENT;
    SimpleIntegerOption<uint16_t> START_STEP;
    BooleanCheckBoxOption LOAD_SAVE_FIRST;
    IntegerEnumDropdownOption END_SEGMENT;
    SimpleIntegerOption<uint8_t> EXTRA_LEVELS;
    SimpleIntegerOption<uint8_t> LOSSES;
    SimpleIntegerOption<uint8_t> RETRIES;
    BooleanCheckBoxOption RESTART_AFTER_ERROR;
    GoHomeWhenDoneOption GO_HOME_WHEN_DONE;

    EventNotificationOption NOTIFICATION_STATUS_UPDATE;
    EventNotificationsOption NOTIFICATIONS;
};


}
}
}
#endif
