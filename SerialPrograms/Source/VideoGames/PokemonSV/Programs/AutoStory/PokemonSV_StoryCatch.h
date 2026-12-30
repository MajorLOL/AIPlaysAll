/*  Story Catch
 *
 *  AIPlaysAll's own.
 *
 *  Catches the Pokemon that the speedrunners of Scarlet and Violet catch, for the party behind your
 *  starter: a Flamigo from the ponds east of Los Platos (and a Lechonk if one comes along), and a
 *  Hawlucha or a Scyther before the last base of Team Star. The starter goes on battling: without
 *  the items of the speedrunners a Flamigo loses many of the late battles.
 *
 *  The story does not need them. When a trip fails, it goes on without.
 *
 *  Experimental: tried in a made-up game only, not on a console.
 *
 */

#ifndef PokemonAutomation_PokemonSV_StoryCatch_H
#define PokemonAutomation_PokemonSV_StoryCatch_H

#include <stddef.h>
#include <optional>
#include <string>
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/Language.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"
#include "PokemonSV_StoryLead.h"

namespace PokemonAutomation{
    class EventNotificationOption;
namespace NintendoSwitch{
namespace PokemonSV{

struct AutoStoryStats;


enum class StoryTrip{
    NONE,
    PONDS,      //  Flamigo and Lechonk, around Los Platos.
    NORTH,      //  Hawlucha or Scyther, around the Pokemon Center where the story is.
};
//  Which trip to make at the start of this checkpoint, with this party.
StoryTrip story_trip(size_t checkpoint, const StoryParty& party, int level);


class StoryCatcher{
public:
    StoryCatcher(
        SingleSwitchProgramEnvironment& env, ProControllerContext& context,
        AutoStoryStats& stats, EventNotificationOption& notif_status_update,
        Language language
    );

    //  Where the player stands after a flight to the Pokemon Center of this checkpoint, which is
    //  saved there. Returns true if it made a trip: the player is back at the same place then, healed
    //  and saved.
    //  Throws an OperationFailedException if the trip failed. The caller goes back to the last save
    //  then, and calls failed().
    bool go(size_t checkpoint, std::optional<int> level);
    bool is_on_trip() const{ return m_on_trip; }
    void failed();

private:
    bool trip_to_ponds(bool has_lechonk);
    bool trip_in_north(size_t checkpoint);
    void count_trip(bool caught);

private:
    SingleSwitchProgramEnvironment& m_env;
    ProControllerContext& m_context;
    AutoStoryStats& m_stats;
    EventNotificationOption& m_notif_status_update;
    const Language m_language;

    bool m_on_trip = false;
    bool m_out_of_balls = false;
    size_t m_without_catch = 0;     //  Trips in a row.
    //  In this run. Also if it is not found in the party after that, for example with a nickname.
    bool m_has_flamigo = false;
};


void add_tests_StoryCatch(UnitTestDatabase& database);


}
}
}
#endif
