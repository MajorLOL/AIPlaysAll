/*  Pokemon FRLG Level Trainer
 *
 *  AIPlaysAll's own program (experimental: not tested on a console yet).
 *
 *  Trains the first Pokemon of the party to a level, with the training of
 *  the AutoStory: its battles, its grass lines, and at the story's training
 *  places also its routes between the nurse and the grass. If wanted, the first
 *  one is too weak for that and only learns along: a strong one of the party
 *  comes in for it in each battle (PokemonFRLG_LevelTrainerTeam.h).
 *
 */

#ifndef PokemonAutomation_PokemonFRLG_LevelTrainer_H
#define PokemonAutomation_PokemonFRLG_LevelTrainer_H

#include "Common/Cpp/Options/BooleanCheckBoxOption.h"
#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"
#include "NintendoSwitch/Options/NintendoSwitch_GoHomeWhenDoneOption.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{


class LevelTrainer_Descriptor : public SingleSwitchProgramDescriptor{
public:
    LevelTrainer_Descriptor();
    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
};


class LevelTrainer : public SingleSwitchProgramInstance{
public:
    using Descriptor = LevelTrainer_Descriptor;
    LevelTrainer();
    virtual void program(SingleSwitchProgramEnvironment& env, ProControllerContext& context) override;
    virtual void start_program_border_check(
        VideoStream& stream,
        FeedbackType feedback_type
    ) override{}

    //  Where to train: where the player stands, or one of the training
    //  places of the story (from its nurse).
    enum class Place{
        HERE,
        VIRIDIAN_ROUTE2,
        PEWTER_ROUTE2,
        CERULEAN_ROUTE4,
        CERULEAN_ROUTE24,
        VERMILION_ROUTE11,
        CELADON_ROUTE7,
        FUCHSIA_ROUTE15,
        CINNABAR_MANSION,
        INDIGO_VICTORY_ROAD,
    };

    enum class Line{
        UP,
        DOWN,
        LEFT,
        RIGHT,
    };

    //  Who comes in for the first Pokemon of the party (its place behind the
    //  first one). OFF: that one fights itself.
    enum class Helper{
        OFF = 0,
        SLOT_2 = 1,
        SLOT_3 = 2,
        SLOT_4 = 3,
        SLOT_5 = 4,
        SLOT_6 = 5,
    };

private:
    StaticTextOption SETUP_TEXT;
    StaticTextOption TEAM;
    EnumDropdownOption<Place> PLACE;
    SimpleIntegerOption<uint16_t> LEVEL;
    EnumDropdownOption<Line> LINE;
    SimpleIntegerOption<uint16_t> LINE_LENGTH;
    SimpleIntegerOption<uint16_t> STOP_HP;
    SimpleIntegerOption<uint32_t> MAX_BATTLES;
    EnumDropdownOption<Helper> HELPER;
    SimpleIntegerOption<uint16_t> WEAK_HP;
    SimpleIntegerOption<uint16_t> LOOK_EVERY;
    BooleanCheckBoxOption TEAM_LIST;
    BooleanCheckBoxOption CATCH_SHINIES;
    BooleanCheckBoxOption SAVE;
    BooleanCheckBoxOption FAST_BATTLES;
    BooleanCheckBoxOption SHORT_GRASS_LOOKS;
    BooleanCheckBoxOption RUNNING;
    BooleanCheckBoxOption OVERLAY_NOTES;
    SimpleIntegerOption<uint16_t> GRASS_STEP_CHECK_MS;
    GoHomeWhenDoneOption GO_HOME_WHEN_DONE;

    //  A shiny in a wild battle, with its picture, and whether it was caught.
    EventNotificationOption NOTIFICATION_SHINY;
    EventNotificationsOption NOTIFICATIONS;
};


}
}
}
#endif
