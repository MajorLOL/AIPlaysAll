/*  Shiny Hunt - Latios / Latias
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The Latias or Latios that roams through Hoenn after the Hall of Fame.
 *
 *  What the game does (pret/pokeemerald and pret/pokeruby):
 *   -  PID and IVs are chosen once, when it starts to roam: in Emerald with the
 *      answer to "What color did they say it was?" (RED is Latias, BLUE is
 *      Latios), in Ruby (Latios) and Sapphire (Latias) when the player looks at
 *      the TV at home.
 *      Only a reset to a save before that gives another one.
 *   -  So each try is: the TV, out of the house, Fly to Mauville City, Surf to
 *      the grass of Route 118, and the search there; or Fly to Slateport City
 *      and the search on Route 110 (PokemonRSE_RoamerLogic.h says why there).
 *   -  On mGBA the game's memory tells after the TV whether it is shiny. Then
 *      only that one is searched, and all others cost no search.
 *
 *  Nothing is ever saved.
 *
 *  Experimental: not tried on a console yet.
 *
 */

#ifndef PokemonAutomation_PokemonRSE_RoamerReset_H
#define PokemonAutomation_PokemonRSE_RoamerReset_H

#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"
#include "NintendoSwitch/Options/NintendoSwitch_GoHomeWhenDoneOption.h"
#include "AIPlaysAll/AIPlaysAll_HuntPace.h"
#include "AIPlaysAll/AIPlaysAll_ResetPictures.h"
#include "VideoGames/PokemonRSE/PokemonRSE_ResetWait.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonRSE{


class RoamerReset_Descriptor : public SingleSwitchProgramDescriptor{
public:
    RoamerReset_Descriptor();

    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
};

class RoamerReset : public SingleSwitchProgramInstance{
public:
    using Descriptor = RoamerReset_Descriptor;
    RoamerReset();

    virtual void program(SingleSwitchProgramEnvironment& env, ProControllerContext& context) override;

    // Disable strict border detection
    virtual void start_program_border_check(
        VideoStream&,
        FeedbackType
    ) override{}

private:
    enum class Target{
        EMERALD_LATIAS,
        EMERALD_LATIOS,
        RUBY,
        SAPPHIRE,
    };
    enum class Player{
        BOY,
        GIRL,
    };
    enum class Place{
        ROUTE_118,
        ROUTE_110,
    };

    StaticTextOption HOW_TO;
    EnumDropdownOption<Target> TARGET;
    EnumDropdownOption<Player> PLAYER;
    EnumDropdownOption<Place> PLACE;
    SimpleIntegerOption<uint8_t> FLY_SLOT;
    SimpleIntegerOption<uint8_t> MOVES_ABOVE_FLY;
    SimpleIntegerOption<uint8_t> MAX_REPELS;

    AIPlaysAll::HuntPaceOption PACE;
    AIPlaysAll::ResetPicturesOption RESET_PICTURES;
    ResetWaitOption RESET_WAIT;
    GoHomeWhenDoneOption GO_HOME_WHEN_DONE;

    EventNotificationOption NOTIFICATION_STATUS_UPDATE;
    EventNotificationOption NOTIFICATION_SHINY;
    EventNotificationsOption NOTIFICATIONS;
};


}
}
}
#endif
