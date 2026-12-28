/*  Pokemon RSE Level Trainer
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Trains the first Pokemon of the party to a level, with the battles and the
 *  walks of the Emerald AutoStory:
 *
 *  -   At one of the story's training places, its GRIND step: from the nurse to
 *      the grass, back and forth along the line in it, and to the nurse when
 *      the first Pokemon has few HP or PP left (or every so many battles).
 *
 *  -   Where the player stands: turning in place. No nurse, so it stops when
 *      few HP or PP are left.
 *
 *  In Ruby and Sapphire the training places are the same six, with ways made
 *  from those games' own maps (PokemonRSE_LevelTrainerDataRS.h).
 *
 *  Nothing is reloaded: an error stops the program where it is, and so does a
 *  shiny, which is left for the user.
 *
 *  Experimental: played against a made-up Emerald, Ruby and Sapphire, not yet
 *  on a console.
 *
 */

#ifndef PokemonAutomation_PokemonRSE_LevelTrainer_H
#define PokemonAutomation_PokemonRSE_LevelTrainer_H

#include "Common/Cpp/Options/BooleanCheckBoxOption.h"
#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"
#include "NintendoSwitch/Options/NintendoSwitch_GoHomeWhenDoneOption.h"

namespace PokemonAutomation{
    class UnitTestDatabase;
namespace NintendoSwitch{
namespace PokemonRSE{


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

    // Disable strict border detection
    virtual void start_program_border_check(
        VideoStream&,
        FeedbackType
    ) override{}

    enum class Game{
        EMERALD,
        RUBY,
        SAPPHIRE,
    };
    enum class Place{
        HERE,
        ROUTE_101,
        ROUTE_102,
        ROUTE_116,
        GRANITE_CAVE,
        ROUTE_110,
        ROUTE_114,
    };
    enum class Facing{
        UP_DOWN,
        LEFT_RIGHT,
    };

private:
    class Training;

    StaticTextOption SETUP_TEXT;
    EnumDropdownOption<Game> GAME;
    EnumDropdownOption<Place> PLACE;
    SimpleIntegerOption<uint8_t> LEVEL;
    SimpleIntegerOption<uint8_t> LOW_HP;
    SimpleIntegerOption<uint32_t> MAX_BATTLES;
    EnumDropdownOption<Facing> FACING;
    BooleanCheckBoxOption STOP_AT_SHINY;
    BooleanCheckBoxOption SAVE;
    GoHomeWhenDoneOption GO_HOME_WHEN_DONE;

    EventNotificationOption NOTIFICATION_STATUS_UPDATE;
    EventNotificationOption NOTIFICATION_SHINY;
    EventNotificationsOption NOTIFICATIONS;
};


void add_tests_LevelTrainer(UnitTestDatabase& database);


}
}
}
#endif
