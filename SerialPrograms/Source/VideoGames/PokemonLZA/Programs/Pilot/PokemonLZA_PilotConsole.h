/*  PokemonLZA - Story pilot on the console
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 *  What the story pilot needs of the game that is on the screen: the minimap,
 *  the mission's marker, the battle, the map and its mission list.
 *
 */

#ifndef PokemonAutomation_PokemonLZA_PilotConsole_H
#define PokemonAutomation_PokemonLZA_PilotConsole_H

#include <cstddef>
#include <functional>
#include <map>
#include <optional>
#include <span>
#include "VideoGames/PokemonLZA/Inference/Map/PokemonLZA_TrackedMissionReader.h"
#include "VideoGames/PokemonLZA/Programs/AutoStory/PokemonLZA_AutoStoryConsoleBackend.h"
#include "VideoGames/PokemonLZA/Programs/PokemonLZA_TrainerBattle.h"
#include "VideoGames/PokemonLZA/Resources/PokemonLZA_Locations.h"
#include "PokemonLZA_StoryPilot.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{


struct PilotConsoleOptions{
    //  Battles of the Z-A Royale when the story waits for ticket points.
    bool royale = true;
    //  For the story of Mega Dimension; see make_portal_hooks().
    PortalHooks portals = {};
};


class PilotConsole{
public:
    PilotConsole(StoryEnv& env, PlzaBackend& backend, const PilotConsoleOptions& options);

    //  They hold on to this object.
    PilotHooks hooks();

private:
    std::optional<MinimapView> minimap(const ScreenObservation& look);
    bool attack();
    //  Lets the first Pokemon use its moves on whatever is in front of the player.
    void strike();
    //  The stick with the glide on.
    void glide(double degrees, Milliseconds duration);
    CatchEnd catch_pokemon(bool wild);
    Guidance turn_on_guidance();
    //  What the bar of the full map says; none when the map did not open. The
    //  map is still open after it.
    std::optional<TrackedMission> read_map();
    bool fly_to(Location place);
    //  Flies to the first of `places` that the map offers, from `next` on. One
    //  that was not offered is asked for again after `ask_again`.
    bool fly_to_one_of(std::span<const Location> places, size_t& next, Milliseconds ask_again);
    bool fly_to_center(bool another);

    StoryEnv& m_env;
    PlzaBackend& m_backend;
    const PilotConsoleOptions m_options;
    TrainerBattleState m_battle;

    //  The minimap of the last look: it is asked for more than once.
    std::optional<WallClock> m_minimap_when;
    std::optional<MinimapView> m_minimap;

    size_t m_next_center = 0;
    size_t m_next_battle_zone = 0;
    //  The last one that was reached: it is offered for sure.
    std::optional<Location> m_center;
    //  Not reached in the story yet, with when that showed.
    std::map<Location, WallClock> m_not_offered;
    //  The last flight failed for another reason than the place.
    bool m_no_flight_here = false;
};



} // namespace PokemonLZA
} // namespace NintendoSwitch
} // namespace PokemonAutomation
#endif
