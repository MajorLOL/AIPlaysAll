/*  Shiny Hunt - Eggs
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  A shiny hunt with eggs in Emerald: the eggs of two parents at the Day Care
 *  on Route 117, or the WYNAUT egg of the old woman in Lavaridge Town. It takes
 *  the eggs, walks until they hatch, looks at each one's summary, and goes back
 *  to the save when none is shiny. Nothing is released and nothing is saved.
 *
 *  -   What it decides: PokemonRSE_EggHuntSession.h, tested against a made-up
 *      game (PokemonRSE_EggHunt_Tests.cpp).
 *  -   Where it walks: PokemonRSE_EggHuntRoute.h, with the walking of the
 *      Emerald AutoStory.
 *  -   What it sees in the summary: PokemonRSE_EggSummaryReader.h. On mGBA it
 *      reads the party in the game's memory instead, and knows of an egg at
 *      once whether it is shiny.
 *
 *  Only Emerald. In Ruby and Sapphire an egg is made in another way: only a part
 *  of what makes it shiny is fixed at the Day Care.
 *
 *  Experimental: not tried on a console yet.
 *
 */

#ifndef PokemonAutomation_PokemonRSE_EggHunt_H
#define PokemonAutomation_PokemonRSE_EggHunt_H

#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"
#include "NintendoSwitch/Options/NintendoSwitch_GoHomeWhenDoneOption.h"
#include "AIPlaysAll/AIPlaysAll_HuntPace.h"
#include "AIPlaysAll/AIPlaysAll_ResetPictures.h"
#include "VideoGames/PokemonRSE/PokemonRSE_ResetWait.h"
#include "PokemonRSE_EggHuntSession.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonRSE{


class EggHunt_Descriptor : public SingleSwitchProgramDescriptor{
public:
    EggHunt_Descriptor();

    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
};

class EggHunt : public SingleSwitchProgramInstance, private ConfigOption::Listener{
public:
    using Descriptor = EggHunt_Descriptor;
    ~EggHunt();
    EggHunt();

    virtual void program(SingleSwitchProgramEnvironment& env, ProControllerContext& context) override;

    // Disable strict border detection
    virtual void start_program_border_check(
        VideoStream&,
        FeedbackType
    ) override{}

private:
    virtual void on_config_value_changed(void* object) override;

    class GameIO;

    StaticTextOption HOW_TO;
    EnumDropdownOption<EggHuntPlace> PLACE;
    SimpleIntegerOption<uint16_t> EGGS;
    SimpleIntegerOption<uint32_t> MAX_RESETS;
    //  Emerald always replays the same random numbers after a reset.
    ResetWaitOption RESET_WAIT{true, true};
    AIPlaysAll::ResetPicturesOption RESET_PICTURES;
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
