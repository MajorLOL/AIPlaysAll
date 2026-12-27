/*  Shiny Hunt - Wild
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  A shiny hunt of wild Pokémon in Ruby, Sapphire and Emerald, where the
 *  player stands: by turning in place in the grass or a cave (no steps, so
 *  also in the Safari Zone, and it meets the roaming Latios or Latias when
 *  it is on the route), or by fishing with the rod that is registered (also
 *  on a Feebas tile of Route 119). Every battle that is not shiny is run
 *  from; a shiny stops the program with a message and a clip. With the game
 *  language set it also counts the species, and can pass by the shinies that
 *  are not on a list (PokemonRSE_WildHunt.h).
 *
 *  The idea of pokebot-gen3's "Spin", "Fishing", "Feebas" and "Roamer" modes
 *  (no code of it: it is GPL), built from Pokemon Automation's own RSE steps
 *  (handle_encounter(), flee_battle()) and watchers.
 *
 *  For Feebas, find a tile where it bites first: it is on 6 of the route's
 *  water tiles. The program does not look for one.
 *
 *  Experimental: not tried on a console yet.
 *
 */

#ifndef PokemonAutomation_PokemonRSE_ShinyHuntWild_H
#define PokemonAutomation_PokemonRSE_ShinyHuntWild_H

#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"
#include "NintendoSwitch/Options/NintendoSwitch_GoHomeWhenDoneOption.h"
#include "AIPlaysAll/AIPlaysAll_HuntPace.h"
#include "PokemonRSE_WildHunt.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonRSE{


class ShinyHuntWild_Descriptor : public SingleSwitchProgramDescriptor{
public:
    ShinyHuntWild_Descriptor();

    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
};

class ShinyHuntWild : public SingleSwitchProgramInstance{
public:
    using Descriptor = ShinyHuntWild_Descriptor;
    ShinyHuntWild();

    virtual void program(SingleSwitchProgramEnvironment& env, ProControllerContext& context) override;

    // Disable strict border detection
    virtual void start_program_border_check(
        VideoStream&,
        FeedbackType
    ) override{}

private:
    enum class Method{
        SPIN_LEFT_RIGHT,
        SPIN_UP_DOWN,
        FISHING,
    };

    //  -1: no battle, 0: a battle that is not shiny, 1: a shiny.
    int spin(SingleSwitchProgramEnvironment& env, ProControllerContext& context, bool leftright) const;
    int fish(SingleSwitchProgramEnvironment& env, ProControllerContext& context) const;

    StaticTextOption HOW_TO;
    EnumDropdownOption<Method> METHOD;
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
