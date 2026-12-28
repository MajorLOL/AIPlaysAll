/*  Pokemon RSE AutoStory (Emerald)
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Plays the Emerald story from the moving truck to the fifth gym (Norman,
 *  the Balance Badge), on routes generated from the pret/pokeemerald map data
 *  by SerialPrograms/Tools/FRLGStoryGen (generate --game emerald), with the
 *  route engine of the FireRed/LeafGreen AutoStory. The story is split in
 *  segments that end with a save: the program notes each save as a
 *  checkpoint and goes on from it after a reset.
 *
 *  Experimental: not tried on a console yet. Emerald (English) only for
 *  now, the boy player.
 *
 */

#ifndef PokemonAutomation_PokemonRSE_AutoStory_H
#define PokemonAutomation_PokemonRSE_AutoStory_H

#include "Common/Cpp/Options/BooleanCheckBoxOption.h"
#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"
#include "NintendoSwitch/Options/NintendoSwitch_GoHomeWhenDoneOption.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{ struct StoryScript; }
namespace PokemonRSE{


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

    //  The GBA picture is not checked for black borders: the RSE settings
    //  say where it is (GAME_BOX).
    virtual void start_program_border_check(VideoStream&, FeedbackType) override{}

    enum class Starter{
        TREECKO,
        TORCHIC,
        MUDKIP,
    };

private:
    StaticTextOption SETUP_TEXT;
    EnumDropdownOption<Starter> STARTER;
    BooleanCheckBoxOption NEW_GAME;
    IntegerEnumDropdownOption START_SEGMENT;
    SimpleIntegerOption<uint16_t> START_STEP;
    IntegerEnumDropdownOption END_SEGMENT;
    SimpleIntegerOption<uint8_t> STARTER_LEVEL;
    SimpleIntegerOption<uint8_t> EXTRA_LEVELS;
    SimpleIntegerOption<uint8_t> RETRIES;
    SimpleIntegerOption<uint8_t> BATTLE_TRIES;
    BooleanCheckBoxOption RESTART_AFTER_ERROR;
    GoHomeWhenDoneOption GO_HOME_WHEN_DONE;

    EventNotificationOption NOTIFICATION_STATUS_UPDATE;
    EventNotificationsOption NOTIFICATIONS;
};


//  The generated story (its data is compiled into PokemonRSE_AutoStory.cpp).
const PokemonFRLG::StoryScript& autostory_routes(AutoStory::Starter starter);



}
}
}
#endif
