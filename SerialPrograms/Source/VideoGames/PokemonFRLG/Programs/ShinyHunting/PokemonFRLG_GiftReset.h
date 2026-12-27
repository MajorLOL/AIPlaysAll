/*  Gift Reset
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#ifndef PokemonAutomation_PokemonFRLG_GiftReset_H
#define PokemonAutomation_PokemonFRLG_GiftReset_H

#include "Common/Cpp/Options/BooleanCheckBoxOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"
#include "NintendoSwitch/Options/NintendoSwitch_GoHomeWhenDoneOption.h"
#include "AIPlaysAll/AIPlaysAll_HuntPace.h"
#include "AIPlaysAll/AIPlaysAll_ResetPictures.h"
#include "PokemonFRLG_SummaryReport.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{

class GiftReset_Descriptor : public SingleSwitchProgramDescriptor{
public:
    GiftReset_Descriptor();
    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
};

class GiftReset : public SingleSwitchProgramInstance{
public:
    using Descriptor = GiftReset_Descriptor;
    GiftReset();
    virtual void program(SingleSwitchProgramEnvironment& env, ProControllerContext &context) override;

    virtual void start_program_border_check(
        VideoStream& stream,
        FeedbackType feedback_type
    ) override{}

private:
    void obtain_pokemon(SingleSwitchProgramEnvironment& env, ProControllerContext& context);
    void obtain_lapras(SingleSwitchProgramEnvironment& env, ProControllerContext& context);
    bool try_open_summary(SingleSwitchProgramEnvironment& env, ProControllerContext& context);
    uint64_t open_summary(SingleSwitchProgramEnvironment& env, ProControllerContext& context);

    enum class Target{
        starters,
        hitmon,
        eevee,
        lapras,
        fossils,
    };
    EnumDropdownOption<Target> TARGET;
    //  AIPlaysAll: the program looks at the sixth place in the party only.
    StaticTextOption PARTY_SETUP;

    BooleanCheckBoxOption TAKE_VIDEO;
    SummaryReportOption SUMMARY;

    AIPlaysAll::ResetPicturesOption RESET_PICTURES;
    AIPlaysAll::HuntPaceOption PACE;
    GoHomeWhenDoneOption GO_HOME_WHEN_DONE;

    EventNotificationOption NOTIFICATION_SHINY;
    EventNotificationOption NOTIFICATION_STATUS_UPDATE;
    EventNotificationsOption NOTIFICATIONS;
};

}
}
}
#endif



