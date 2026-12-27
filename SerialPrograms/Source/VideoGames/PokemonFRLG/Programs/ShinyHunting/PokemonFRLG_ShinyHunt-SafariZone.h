/*  Shiny Hunt - Safari Zone
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  A shiny hunt in the Safari Zone that starts in its gate house: the program
 *  pays for a Safari Game, walks to the chosen place, and meets one wild
 *  Pokemon after another by turning in place in the grass or by fishing. Both
 *  take no steps, so the 600 steps of the game are not used up. Should the game
 *  be over all the same, it pays for the next one, up to the limit that the
 *  user sets. A shiny stops it in the battle, with a message and a clip.
 *
 *  The ways to the places are the AutoStory's own (walk_leg()), the battles
 *  Pokemon Automation's (handle_encounter(), flee_battle()). The places and the
 *  order of the moves are in PokemonFRLG_SafariSpots.
 *
 *  Experimental: not tried on a Switch yet.
 *
 */

#ifndef PokemonAutomation_PokemonFRLG_ShinyHuntSafariZone_H
#define PokemonAutomation_PokemonFRLG_ShinyHuntSafariZone_H

#include <string>
#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"
#include "NintendoSwitch/Options/NintendoSwitch_GoHomeWhenDoneOption.h"
#include "PokemonFRLG_SafariSpots.h"
#include "PokemonFRLG_WildHunt.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{


class ShinyHuntSafariZone_Descriptor : public SingleSwitchProgramDescriptor{
public:
    ShinyHuntSafariZone_Descriptor();

    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
};

class ShinyHuntSafariZone : public SingleSwitchProgramInstance, public ConfigOption::Listener{
public:
    using Descriptor = ShinyHuntSafariZone_Descriptor;
    ~ShinyHuntSafariZone();
    ShinyHuntSafariZone();

    virtual void program(SingleSwitchProgramEnvironment& env, ProControllerContext& context) override;

    // Disable strict border detection
    virtual void start_program_border_check(
        VideoStream&,
        FeedbackType
    ) override{}

    virtual void on_config_value_changed(void* object) override;

    //  The Pokemon of a place and their odds, for under the choice.
    static std::string spot_text(const SafariSpot& spot, bool leafgreen);

private:
    class GameIO;

    enum class GameVersion{
        FIRERED,
        LEAFGREEN,
    };
    enum class Spot{
        CENTER,
        EAST,
        NORTH,
        WEST,
        CENTER_FISHING,
    };
    const SafariSpot& chosen_spot() const;

    StaticTextOption HOW_TO;
    EnumDropdownOption<GameVersion> GAME_VERSION;
    EnumDropdownOption<Spot> SPOT;
    StaticTextOption ODDS;
    SimpleIntegerOption<uint16_t> MAX_GAMES;
    SpeciesTallyOption SPECIES_TALLY;
    AIPlaysAll::HuntPaceOption PACE;
    GoHomeWhenDoneOption GO_HOME_WHEN_DONE;

    EventNotificationOption NOTIFICATION_STATUS_UPDATE;
    EventNotificationOption NOTIFICATION_SHINY;
    EventNotificationsOption NOTIFICATIONS;
};


void add_tests_ShinyHuntSafariZone(UnitTestDatabase& database);



}
}
}
#endif
