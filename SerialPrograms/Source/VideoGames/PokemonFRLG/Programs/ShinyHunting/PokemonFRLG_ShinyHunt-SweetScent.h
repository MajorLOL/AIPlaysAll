/*  Shiny Hunt - Sweet Scent
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  A shiny hunt that starts each battle where the player stands, without
 *  walking: by Sweet Scent from the party (a field move: it uses no PP
 *  outside of battle), or by turning in place in the grass. Turning in place
 *  takes no steps, so it also hunts in the Safari Zone without running out of
 *  its 600 steps. Every battle that is not shiny is run from; a shiny stops
 *  the program with a message and a clip.
 *
 *  The idea of pokebot-gen3's "Sweet Scent" and "Safari" modes (no code of
 *  it: it is GPL). It is built from Pokemon Automation's own steps
 *  (use_sweet_scent_from_overworld(), grass_spin(), handle_encounter(),
 *  flee_battle()).
 *
 *  Experimental: not tried on a Switch yet.
 *
 */

#ifndef PokemonAutomation_PokemonFRLG_ShinyHuntSweetScent_H
#define PokemonAutomation_PokemonFRLG_ShinyHuntSweetScent_H

#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"
#include "NintendoSwitch/Options/NintendoSwitch_GoHomeWhenDoneOption.h"
#include "PokemonFRLG_WildHunt.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{


class ShinyHuntSweetScent_Descriptor : public SingleSwitchProgramDescriptor{
public:
    ShinyHuntSweetScent_Descriptor();

    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
};

class ShinyHuntSweetScent : public SingleSwitchProgramInstance{
public:
    using Descriptor = ShinyHuntSweetScent_Descriptor;
    ShinyHuntSweetScent();

    virtual void program(SingleSwitchProgramEnvironment& env, ProControllerContext& context) override;

    // Disable strict border detection
    virtual void start_program_border_check(
        VideoStream&,
        FeedbackType
    ) override{}

private:
    enum class Method{
        SWEET_SCENT,
        SPIN_LEFT_RIGHT,
        SPIN_UP_DOWN,
    };

    StaticTextOption HOW_TO;
    EnumDropdownOption<Method> METHOD;
    SimpleIntegerOption<uint8_t> FROM_LAST;
    SpeciesTallyOption SPECIES_TALLY;
    AIPlaysAll::HuntPaceOption PACE;
    GoHomeWhenDoneOption GO_HOME_WHEN_DONE;

    EventNotificationOption NOTIFICATION_STATUS_UPDATE;
    EventNotificationOption NOTIFICATION_SHINY;
    EventNotificationsOption NOTIFICATIONS;
};



}
}
}
#endif
