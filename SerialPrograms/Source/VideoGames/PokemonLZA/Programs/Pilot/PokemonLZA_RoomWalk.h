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

    //  Another room, or the story went on.
    void start_over();

private:
    bool take_prompt(PlzaBackend& backend, const ScreenObservation& look);

    MinimapLook m_minimap;
    MarkerLook m_marker;

    size_t m_turns = 0;
    size_t m_pushes = 0;    //  Since the last turn.
    double m_way = 0;
    //  Walked in this room so far, without the talks and the films.
    Milliseconds m_walked = Milliseconds(0);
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
