/*  VS Seeker Trainer
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Battles the same trainers again and again with the VS SEEKER, for money and
 *  levels: the option "Earn money for the Elite Four" of the AutoStory as a
 *  program of its own.
 *
 *  Experimental: not tried on a Switch yet.
 *
 */

#ifndef PokemonAutomation_PokemonFRLG_VsSeekerTrainer_H
#define PokemonAutomation_PokemonFRLG_VsSeekerTrainer_H

#include "Common/Cpp/Options/BooleanCheckBoxOption.h"
#include "Common/Cpp/Options/ButtonOption.h"
#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"
#include "NintendoSwitch/Options/NintendoSwitch_GoHomeWhenDoneOption.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{


class VsSeekerTrainer_Descriptor : public SingleSwitchProgramDescriptor{
public:
    VsSeekerTrainer_Descriptor();
    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
};


class VsSeekerTrainer : public SingleSwitchProgramInstance{
public:
    using Descriptor = VsSeekerTrainer_Descriptor;
    VsSeekerTrainer();
    virtual void program(SingleSwitchProgramEnvironment& env, ProControllerContext& context) override;
    virtual void start_program_border_check(
        VideoStream& stream,
        FeedbackType feedback_type
    ) override{}

    enum class Place{
        ROUTE13,        //  Sheila and Lola, from the nurse of Fuchsia City
        HERE,           //  beside any trainer, without a nurse
    };
    enum class Direction{
        UP,
        DOWN,
        LEFT,
        RIGHT,
    };

private:
    StaticTextOption SETUP_TEXT;
    DeferredStopButtonOption STOP_AFTER_CURRENT;
    EnumDropdownOption<Place> PLACE;
    SimpleIntegerOption<uint32_t> BATTLES;
    SimpleIntegerOption<uint32_t> MONEY;
    SimpleIntegerOption<uint16_t> LEVEL;
    SimpleIntegerOption<uint16_t> BATTLES_PER_TRIP;
    EnumDropdownOption<Direction> TRAINER;
    EnumDropdownOption<Direction> LINE;
    SimpleIntegerOption<uint16_t> LINE_LENGTH;
    BooleanCheckBoxOption CATCH_SHINIES;
    BooleanCheckBoxOption SAVE;
    BooleanCheckBoxOption FAST_BATTLES;
    BooleanCheckBoxOption RUNNING;
    BooleanCheckBoxOption OVERLAY_NOTES;
    GoHomeWhenDoneOption GO_HOME_WHEN_DONE;

    //  A shiny in a wild battle, with its picture, and whether it was caught.
    EventNotificationOption NOTIFICATION_SHINY;
    EventNotificationOption NOTIFICATION_STATUS_UPDATE;
    EventNotificationsOption NOTIFICATIONS;
};


}
}
}
#endif
