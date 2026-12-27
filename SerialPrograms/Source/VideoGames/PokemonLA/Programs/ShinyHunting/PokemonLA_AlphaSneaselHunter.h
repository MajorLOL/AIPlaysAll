/*  Alpha Sneasel Hunter
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  For a shiny alpha Sneasler. There is no alpha Sneasler with a spot of its
 *  own: it only comes in massive mass outbreaks. The alpha Hisuian Sneasel
 *  does have one, in the Alabaster Icelands north of Avalugg's Legacy, and it
 *  evolves into Sneasler (with a Razor Claw, by day). This is the Flag Pin
 *  hunt with that spot, which also looks whether the alpha is there.
 *
 *  Sources: https://game8.co/games/Pokemon-Legends-Arceus/archives/356080
 *  (the list of alphas), https://bulbapedia.bulbagarden.net/wiki/Avalugg's_Legacy
 *
 *  Experimental: not tried on a console.
 *
 */

#ifndef PokemonAutomation_PokemonLA_AlphaSneaselHunter_H
#define PokemonAutomation_PokemonLA_AlphaSneaselHunter_H

#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"
#include "VideoGames/PokemonLA/Options/PokemonLA_MiscOptions.h"
#include "VideoGames/PokemonLA/Options/PokemonLA_ShinyDetectedAction.h"
#include "VideoGames/PokemonLA/Programs/PokemonLA_ShinyByPicture.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLA{


class AlphaSneaselHunter_Descriptor : public SingleSwitchProgramDescriptor{
public:
    AlphaSneaselHunter_Descriptor();

    class Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
};


class AlphaSneaselHunter : public SingleSwitchProgramInstance{
public:
    using Descriptor = AlphaSneaselHunter_Descriptor;
    AlphaSneaselHunter();
    virtual void program(SingleSwitchProgramEnvironment& env, ProControllerContext& context) override;

private:
    void run_iteration(
        SingleSwitchProgramEnvironment& env, ProControllerContext& context,
        bool& fresh_from_reset
    );

private:
    enum class Camp{
        ICEPEAK,
        SNOWFIELDS,
        ARENA,
    };

    StaticTextOption HOW_TO;
    ShinySignOption SHINY_SIGN;
    EnumDropdownOption<Camp> CAMP;
    ResetMethodOption RESET_METHOD;

    OverworldShinyDetectedActionOption SHINY_DETECTED_ENROUTE;
    OverworldShinyDetectedActionOption SHINY_DETECTED_DESTINATION;

    SimpleIntegerOption<uint16_t> STOP_DISTANCE;
    SimpleIntegerOption<uint16_t> NAVIGATION_TIMEOUT;

    EventNotificationOption NOTIFICATION_STATUS;
    EventNotificationsOption NOTIFICATIONS;

    //  Visits in a row where other Pokemon were seen, but no alpha.
    std::atomic<size_t> m_visits_without_alpha;
};



}
}
}
#endif
