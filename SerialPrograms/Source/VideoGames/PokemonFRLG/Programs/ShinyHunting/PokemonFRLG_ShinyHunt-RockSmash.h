/*  Shiny Hunt - Rock Smash
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  A shiny hunt for the wild Pokemon in the rocks that Rock Smash breaks. The
 *  program smashes the rocks of a small room, runs from every Pokemon that is
 *  not shiny, goes out by the way in, and comes back: all rocks are there
 *  again. A shiny stops it with a message and a clip.
 *
 *  Where the player stands is read from the picture before every step
 *  (PokemonFRLG_HuntWalk). The places and the order of the moves are in
 *  PokemonFRLG_RockSmashSpots.
 *
 *  Experimental: not tried on a Switch yet.
 *
 */

#ifndef PokemonAutomation_PokemonFRLG_ShinyHuntRockSmash_H
#define PokemonAutomation_PokemonFRLG_ShinyHuntRockSmash_H

#include <string>
#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"
#include "NintendoSwitch/Options/NintendoSwitch_GoHomeWhenDoneOption.h"
#include "PokemonFRLG_RockSmashSpots.h"
#include "PokemonFRLG_WildHunt.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{


class ShinyHuntRockSmash_Descriptor : public SingleSwitchProgramDescriptor{
public:
    ShinyHuntRockSmash_Descriptor();

    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
};

class ShinyHuntRockSmash : public SingleSwitchProgramInstance, public ConfigOption::Listener{
public:
    using Descriptor = ShinyHuntRockSmash_Descriptor;
    ~ShinyHuntRockSmash();
    ShinyHuntRockSmash();

    virtual void program(SingleSwitchProgramEnvironment& env, ProControllerContext& context) override;

    // Disable strict border detection
    virtual void start_program_border_check(
        VideoStream&,
        FeedbackType
    ) override{}

    virtual void on_config_value_changed(void* object) override;

    //  The Pokemon of a place and their odds, for under the choice.
    static std::string place_text(const RockPlace& place);

private:
    class GameIO;

    enum class Place{
        RUBY_PATH_B3F,
        SUMMIT_PATH_2F,
    };
    const RockPlace& chosen_place() const;

    StaticTextOption HOW_TO;
    EnumDropdownOption<Place> PLACE;
    StaticTextOption ODDS;
    SpeciesTallyOption SPECIES_TALLY;
    AIPlaysAll::HuntPaceOption PACE;
    GoHomeWhenDoneOption GO_HOME_WHEN_DONE;

    EventNotificationOption NOTIFICATION_STATUS_UPDATE;
    EventNotificationOption NOTIFICATION_SHINY;
    EventNotificationsOption NOTIFICATIONS;
};


void add_tests_ShinyHuntRockSmash(UnitTestDatabase& database);



}
}
}
#endif
