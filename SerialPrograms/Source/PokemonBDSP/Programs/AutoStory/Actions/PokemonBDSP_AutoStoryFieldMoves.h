/*  BDSP AutoStory - Hidden moves
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Cut, Rock Smash, Strength, Surf, Waterfall and Rock Climb. BDSP has no
 *  HMs to teach: A at the tree, the rock or the water asks whether to use
 *  the move, and a Pokemon from the Poketch's app comes to do it, once the
 *  TM and the badge are there (rpgsite.net and sportskeeda.com on hidden
 *  moves in BDSP).
 *
 */

#ifndef PokemonAutomation_PokemonBDSP_AutoStoryFieldMoves_H
#define PokemonAutomation_PokemonBDSP_AutoStoryFieldMoves_H

#include <optional>
#include "CommonFramework/Tools/VideoStream.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"
#include "Pokemon/AutoStory/Pokemon_StoryFailure.h"
#include "PokemonBDSP/Programs/AutoStory/PokemonBDSP_AutoStoryJourney.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{


//  From right before the tree, the rock, the water or the wall: turns to it,
//  A, Yes, and waits until the player can walk again. A tree or a rock must
//  be gone (A gets no answer there); on the water, a fall or a wall the
//  picture must have moved on.
std::optional<Pokemon::StoryFailure> use_field_move(
    VideoStream& stream, ProControllerContext& context, const FieldMoveArgs& args
);



}
}
}
#endif
