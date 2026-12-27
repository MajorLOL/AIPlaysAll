/*  Max Lair AI Max Move Effect
 *
 *  AIPlaysAll: what the extra effect of a Max Move is worth.
 *
 */

#ifndef PokemonAutomation_PokemonSwSh_MaxLair_AI_MaxMoveEffect_H
#define PokemonAutomation_PokemonSwSh_MaxLair_AI_MaxMoveEffect_H

#include <vector>
#include "VideoGames/PokemonSwSh/PkmnLib/PokemonSwSh_PkmnLib_Field.h"
#include "VideoGames/PokemonSwSh/PkmnLib/PokemonSwSh_PkmnLib_Pokemon.h"
#include "VideoGames/PokemonSwSh/PkmnLib/PokemonSwSh_PkmnLib_Types.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{
namespace MaxLairInternal{


//  A Max Move also sets the weather or the terrain, makes the whole team stronger,
//  or makes the opponent weaker. This is what that is worth in the next turn, in
//  the same unit as damage_score(): damage to the opponent. Negative if the team is
//  worse off.
//
//  "team":   Everyone that is still standing, with the player that does the move.
//            Whoever is dynamaxed in the next turn must be set to it.
//  "type":   The type of the Max Move.
//  "field":  The field before the move.
double max_move_effect_value(
    const papkmnlib::Pokemon& opponent,
    const std::vector<const papkmnlib::Pokemon*>& team,
    papkmnlib::Type type,
    const papkmnlib::Field& field
);


}
}
}
}
#endif
