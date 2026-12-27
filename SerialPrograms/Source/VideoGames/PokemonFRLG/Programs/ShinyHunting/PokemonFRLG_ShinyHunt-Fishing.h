/*  Shiny Hunt - Fishing
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */
#ifndef PokemonAutomation_PokemonFRLG_ShinyHuntFishing_H
#define PokemonAutomation_PokemonFRLG_ShinyHuntFishing_H

#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"
#include "NintendoSwitch/Options/NintendoSwitch_GoHomeWhenDoneOption.h"
#include "PokemonFRLG_WildHunt.h"

namespace PokemonAutomation {
namespace NintendoSwitch {
namespace PokemonFRLG {

class ShinyHuntFishing_Descriptor : public SingleSwitchProgramDescriptor {
public:
    ShinyHuntFishing_Descriptor();

    struct Stats;
    std::unique_ptr<StatsTracker> make_stats() const override;
};

class ShinyHuntFishing : public SingleSwitchProgramInstance {
public:
    using Descriptor = ShinyHuntFishing_Descriptor;
    ShinyHuntFishing();

    void program(
        SingleSwitchProgramEnvironment& env,
        ProControllerContext& context
        ) override;

    // Disable strict border detection
    void start_program_border_check(
        VideoStream&,
        FeedbackType
        ) override {}

private:
    SpeciesTallyOption SPECIES_TALLY;
    AIPlaysAll::HuntPaceOption PACE;
    GoHomeWhenDoneOption GO_HOME_WHEN_DONE;

    EventNotificationOption NOTIFICATION_STATUS_UPDATE;
    EventNotificationOption NOTIFICATION_SHINY;
    EventNotificationsOption NOTIFICATIONS;
};

}  // namespace PokemonFRLG
}  // namespace NintendoSwitch
}  // namespace PokemonAutomation

#endif
