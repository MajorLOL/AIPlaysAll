/*  Shiny Hunt - Repel
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  A shiny hunt for one rare species. With a Repel on, the game drops every
 *  wild Pokemon weaker than the lead: with the right level in the lead, the
 *  common ones stay away and the rare one comes up several times as often.
 *  The user picks the species and the place; the page says which lead to
 *  take and what it gives (PokemonFRLG_RepelSpots).
 *
 *  The program turns in place. The game counts the steps of a Repel (and of
 *  the Safari Zone) only when the player leaves the tile, so one Repel lasts
 *  the whole hunt.
 *
 *  The idea of the Repel trick was seen in the Discord of PokeBot Gen3 (no
 *  code of it: it is GPL); the rules were read in pret's pokefirered.
 *
 *  Experimental: not tried on a Switch yet.
 *
 */

#ifndef PokemonAutomation_PokemonFRLG_ShinyHuntRepel_H
#define PokemonAutomation_PokemonFRLG_ShinyHuntRepel_H

#include <atomic>
#include <string>
#include <vector>
#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "CommonTools/Options/StringSelectOption.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"
#include "NintendoSwitch/Options/NintendoSwitch_GoHomeWhenDoneOption.h"
#include "PokemonFRLG_RepelSpots.h"
#include "PokemonFRLG_WildHunt.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{


class ShinyHuntRepel_Descriptor : public SingleSwitchProgramDescriptor{
public:
    ShinyHuntRepel_Descriptor();

    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
};

class ShinyHuntRepel : public SingleSwitchProgramInstance, public ConfigOption::Listener{
public:
    using Descriptor = ShinyHuntRepel_Descriptor;
    ~ShinyHuntRepel();
    ShinyHuntRepel();

    virtual void program(SingleSwitchProgramEnvironment& env, ProControllerContext& context) override;

    // Disable strict border detection
    virtual void start_program_border_check(
        VideoStream&,
        FeedbackType
    ) override{}

    virtual void on_config_value_changed(void* object) override;

private:
    enum class GameVersion{
        FIRERED,
        LEAFGREEN,
    };
    enum class RepelSource{
        FROM_BAG,
        ALREADY_ON,
    };
    enum class LeadPlace{
        FIRST,
        BEHIND_ILLUMINATE,
    };

    //  The lists and the text follow what is chosen above them.
    void update_choices();
    std::string hunt_text(const RepelHunt& hunt, const std::string& species) const;

    StaticTextOption HOW_TO;
    EnumDropdownOption<GameVersion> GAME_VERSION;
    StringSelectOption SPECIES;
    StringSelectOption PLACE;
    StaticTextOption ADVICE;
    EnumDropdownOption<RepelSource> REPEL;
    EnumDropdownOption<LeadPlace> LEAD_PLACE;
    SpeciesTallyOption SPECIES_TALLY;
    AIPlaysAll::HuntPaceOption PACE;
    GoHomeWhenDoneOption GO_HOME_WHEN_DONE;

    EventNotificationOption NOTIFICATION_STATUS_UPDATE;
    EventNotificationOption NOTIFICATION_SHINY;
    EventNotificationsOption NOTIFICATIONS;

    //  What the lists were made for.
    std::atomic<bool> m_updating{false};
    int m_shown_game = -1;
    std::string m_shown_species;
    std::vector<RepelPlace> m_places;
    std::vector<RepelHunt> m_hunts;
};


void add_tests_ShinyHuntRepel(UnitTestDatabase& database);



}
}
}
#endif
