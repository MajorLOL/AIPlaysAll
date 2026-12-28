/*  Shiny Hunt - Rock Smash
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  A shiny hunt in Emerald of the wild Pokémon that come out of smashed
 *  rocks: smash the rock, look at what comes out, run, through a cave entrance
 *  or a ladder and back (the rocks are there again), and so on. The two places
 *  and why: PokemonRSE_RockSmashRoute.h.
 *
 *  It walks with the walking of the Emerald AutoStory, which sees on which tile
 *  the player stands, and reads the question at the rock with that program's
 *  readers of text boxes. The shiny is heard, or read from the memory on mGBA
 *  (handle_encounter()).
 *
 *  Only Emerald: those readers know the colors of Emerald's windows. Ruby and
 *  Sapphire have the same rocks, but other windows.
 *
 *  Experimental: not tried on a console yet.
 *
 */

#ifndef PokemonAutomation_PokemonRSE_ShinyHuntRockSmash_H
#define PokemonAutomation_PokemonRSE_ShinyHuntRockSmash_H

#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"
#include "NintendoSwitch/Options/NintendoSwitch_GoHomeWhenDoneOption.h"
#include "AIPlaysAll/AIPlaysAll_HuntPace.h"
#include "PokemonRSE_RockSmashRoute.h"
#include "PokemonRSE_WildHunt.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonRSE{


class ShinyHuntRockSmash_Descriptor : public SingleSwitchProgramDescriptor{
public:
    ShinyHuntRockSmash_Descriptor();

    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
};

class ShinyHuntRockSmash : public SingleSwitchProgramInstance{
public:
    using Descriptor = ShinyHuntRockSmash_Descriptor;
    ShinyHuntRockSmash();

    virtual void program(SingleSwitchProgramEnvironment& env, ProControllerContext& context) override;

    // Disable strict border detection
    virtual void start_program_border_check(
        VideoStream&,
        FeedbackType
    ) override{}

private:
    class Hunt;

    StaticTextOption HOW_TO;
    EnumDropdownOption<RockSmashPlace> PLACE;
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
