/*  PokemonLZA - Walk through a building
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 *  Inside there is no minimap. The marker in the picture leads when it shows;
 *  otherwise the player tries the room out: straight on until something stops
 *  them, then another way, with A at every prompt.
 *
 */

#ifndef PokemonAutomation_PokemonLZA_RoomWalk_H
#define PokemonAutomation_PokemonLZA_RoomWalk_H

#include <cstddef>
#include <functional>
#include <optional>
#include <variant>
#include "CommonTools/ScreenMachine/ScreenObservation.h"
#include "Pokemon/AutoStory/Pokemon_StoryFailure.h"
#include "VideoGames/PokemonLZA/Programs/AutoStory/PokemonLZA_AutoStoryTypes.h"
#include "PokemonLZA_MissionWalk.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{


//  Degrees to turn from where the camera looks to the mission marker in the
//  picture, right positive; none when it does not show.
using MarkerLook = std::function<std::optional<double>(const ScreenObservation& look)>;


class RoomWalk{
public:
    RoomWalk(MinimapLook minimap, MarkerLook marker);

    //  Walks until something happens; WalkEnd::NO_MAP is never returned, and
    //  WalkEnd::NO_MARKER means that the minimap is back: outside again.
    //  Fails as "game_not_running" or "lost_inside".
    WalkOutcome walk(PlzaBackend& backend);

    //  The story went on.
    void start_over();
    //  Through a door. What was learned of the last room does not count here.
    void another_room();

private:
    //  The marker of `look`, or the last one while it was missed for a moment.
    std::optional<double> marker_of(const ScreenObservation& look);
    bool take_prompt(PlzaBackend& backend, const ScreenObservation& look);
    //  The marker has been at the same side for too long.
    bool runs_in_vain(const std::optional<double>& marker);

    MinimapLook m_minimap;
    MarkerLook m_marker;

    size_t m_turns = 0;
    size_t m_pushes = 0;    //  Since the last turn.
    double m_way = 0;
    std::optional<double> m_last_marker;
    size_t m_marker_missed = 0;     //  Looks since then.
    //  Where the marker was first seen, and the looks since that found it there.
    std::optional<double> m_marker_at;
    size_t m_looks_at_it = 0;
    //  So often something stood before the marker.
    size_t m_blocked = 0;
    //  Pushes left without a look at the marker, to get around that.
    size_t m_wander = 0;
    //  Walked in this room so far, without the talks and the films, and in the
    //  rooms before it.
    Milliseconds m_walked = Milliseconds(0);
    Milliseconds m_walked_before = Milliseconds(0);
    //  Not another A before this: the same person would talk again. It counts
    //  from the first look at which the player can walk again.
    std::optional<WallClock> m_no_prompt_until;
    bool m_prompt_taken = false;
    size_t m_prompts = 0;
};



} // namespace PokemonLZA
} // namespace NintendoSwitch
} // namespace PokemonAutomation
#endif
