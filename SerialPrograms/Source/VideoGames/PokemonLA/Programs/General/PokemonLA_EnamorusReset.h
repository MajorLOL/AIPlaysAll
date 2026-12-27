/*  Enamorus Reset
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Travels to Enamorus, lets the player fight or catch it, and starts over
 *  when it is not the wanted one.
 *
 *  What the game shows is not enough for an exact IV: a stat follows from the
 *  level, the nature and the effort level, not from the IV, and the effort
 *  level of a fresh catch only says in which range the IV is (0 to 19 is
 *  level 0, 20 to 25 is 1, 26 to 30 is 2, 31 is 3;
 *  https://bulbapedia.bulbagarden.net/wiki/Effort_level). So either the player
 *  decides, or the program reads the IVs of a modded Switch in the battle.
 *
 *  Where it is: https://www.gamerguides.com/pokemon-legends-arceus/guide/gameplay/best-rare-pokemon/how-to-find-and-catch-enamorus
 *
 *  Experimental: not tried on a console.
 *
 */

#ifndef PokemonAutomation_PokemonLA_EnamorusReset_H
#define PokemonAutomation_PokemonLA_EnamorusReset_H

#include <vector>
#include "Common/Cpp/Options/BooleanCheckBoxOption.h"
#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "Common/Cpp/Options/StringOption.h"
#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"
#include "AIPlaysAll/AIPlaysAll_LASeedFinder.h"
#include "AIPlaysAll/AIPlaysAll_LASpawns.h"

namespace PokemonAutomation{
    class UnitTestDatabase;
namespace NintendoSwitch{
namespace PokemonLA{


enum class ResetVerdict{
    WAIT,       //  nothing known yet
    RESET,
    KEEP,
};
//  What the wild Pokemon of a battle mean for the hunt: WAIT when the wanted
//  species is not among them.
ResetVerdict verdict_of_battle(
    const std::vector<AIPlaysAll::LegendsArceus::BoxPokemon>& wild,
    uint16_t species, const AIPlaysAll::LegendsArceus::IvRange ivs[6]
);


class EnamorusReset_Descriptor : public SingleSwitchProgramDescriptor{
public:
    EnamorusReset_Descriptor();

    class Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
};


class EnamorusReset : public SingleSwitchProgramInstance{
public:
    using Descriptor = EnamorusReset_Descriptor;
    EnamorusReset();
    virtual void program(SingleSwitchProgramEnvironment& env, ProControllerContext& context) override;

private:
    void travel(SingleSwitchProgramEnvironment& env, ProControllerContext& context, bool fresh_from_reset);
    //  Until the player or the battle says it. Sends no buttons.
    ResetVerdict wait_for_verdict(
        SingleSwitchProgramEnvironment& env, ProControllerContext& context,
        const AIPlaysAll::LegendsArceus::IvRange ivs[6]
    );

private:
    enum class CheckBy{
        PLAYER,
        MODDED_SWITCH,
    };

    StaticTextOption HOW_TO;
    EnumDropdownOption<ResetVerdict> DECISION;

    EnumDropdownOption<CheckBy> CHECK_BY;
    StringOption IVS;
    StringOption SYSBOT_ADDRESS;

    BooleanCheckBoxOption GO_TO_FLAG;
    SimpleIntegerOption<uint16_t> STOP_DISTANCE;
    SimpleIntegerOption<uint16_t> NAVIGATION_TIMEOUT;

    EventNotificationOption NOTIFICATION_YOUR_TURN;
    EventNotificationOption NOTIFICATION_STATUS;
    EventNotificationsOption NOTIFICATIONS;
};


void add_tests_EnamorusReset(UnitTestDatabase& database);



}
}
}
#endif
