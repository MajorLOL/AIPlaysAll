/*  Story Team
 *
 *  AIPlaysAll's own.
 *
 *  Keeps your starter ready for the main story of the Auto Story, as the first Pokemon of the
 *  party: which level it needs where, training it there, its moves, and healing at the Pokemon
 *  Centers on the way. It catches the Pokemon of the speedrunners for the party (see StoryCatch), and
 *  before a base of Team Star any others, if there are too few.
 *
 *  Experimental. On a Switch, on 29 and 30 December 2026, it kept a Fuecoco ready up to the first
 *  base of Team Star, where the story stopped: that starter was alone in the party. Catching others
 *  is tried in a made-up game only.
 *
 */

#ifndef PokemonAutomation_PokemonSV_StoryTeam_H
#define PokemonAutomation_PokemonSV_StoryTeam_H

#include <stddef.h>
#include <array>
#include <optional>
#include <string>
#include <vector>
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"
#include "PokemonSV_StoryCatch.h"
#include "PokemonSV_StoryMoves.h"
#include "PokemonSV_StoryTrainingTrip.h"
#include "PokemonSV_WalkByMap.h"

namespace PokemonAutomation{
    class EventNotificationOption;
namespace NintendoSwitch{
namespace PokemonSV{

struct AutoStoryStats;


enum class MainStoryTeam{
    MY_STARTER,
    GARDEVOIR,      //  Level 100, as in Pokemon Automation's guide.
};


//  The level to which this lead is trained at the start of this checkpoint. 0: no training there.
//  Always 0 for the Gardevoir.
int story_training_goal(StoryLead lead, size_t checkpoint, int extra_levels = 0);

//  The `before` for has_new_story_move(), after its moves were set at this level. Lower if it does
//  not have the best move of the level yet, so that the next checkpoint tries again.
int moves_level(StoryLead lead, const std::array<std::string, 4>& moves, int level);
//  Whether a lead whose moves were set at `before` can have a better one at `now`. 0: never set.
bool has_new_story_move(StoryLead lead, int before, int now);


class StoryTeamKeeper{
public:
    StoryTeamKeeper(
        SingleSwitchProgramEnvironment& env, ProControllerContext& context,
        AutoStoryStats& stats, EventNotificationOption& notif_status_update,
        int extra_levels, bool catch_as_speedrunners
    );

    //  For the start of a checkpoint, after its save. Starts and ends where the player stands
    //  after a flight to this Pokemon Center, and saves there again. Only if the story is at a
    //  Pokemon Center. Does nothing with the Gardevoir.
    //  Throws a FatalProgramException if you have to do something by hand.
    void prepare(size_t checkpoint);

private:
    void prepare_once(size_t checkpoint, bool remember_moves);
    //  Only where the story and the desk are at two Pokemon Centers.
    void go_to_story_pokecenter(size_t checkpoint);
    //  True if it was needed: then the player is healed too.
    bool train(size_t checkpoint, std::optional<int>& level);
    //  The Pokemon Center where the player is, if there are trips from there. If the map does not show
    //  it, there are none.
    std::optional<MapPlace> start_of_trips(size_t checkpoint, int level);
    void set_moves(std::optional<int> level, bool remember_moves);
    //  True if it caught some: then the player is healed too.
    bool fill_party(size_t checkpoint);
    void heal(size_t checkpoint);
    //  `story`: where the story goes on. `others`: where to heal, the next one if that fails.
    void heal_at_other_pokecenter(const MapPlace& story, const std::vector<MapPlace>& others);

private:
    SingleSwitchProgramEnvironment& m_env;
    ProControllerContext& m_context;
    AutoStoryStats& m_stats;
    EventNotificationOption& m_notif_status_update;
    const int m_extra_levels;
    const bool m_catch_as_speedrunners;

    StoryCatcher m_catcher;
    TrainingTrips m_trips;
    int m_moves_level = 0;      //  The level at which the moves were set in this run.
    bool m_setting_moves = false;
};


void add_tests_StoryTeam(UnitTestDatabase& database);


}
}
}
#endif
