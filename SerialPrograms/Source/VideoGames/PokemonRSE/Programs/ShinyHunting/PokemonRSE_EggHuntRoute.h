/*  Pokemon RSE Egg Hunt Route
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Where the shiny hunt with eggs walks in Emerald, as legs of the AutoStory
 *  (PokemonRSE_AutoStoryWalk.h), from the map data of pokeemerald.
 *
 *  Route 117. The Day Care's door is at (51, 5). The Day-Care Man stands at
 *  (47, 4), behind the opening (47, 5) of the fence, or on the path at (47, 6)
 *  when the player came onto the route with an egg waiting. He stays where he
 *  is as long as the player does not leave the route. The eggs are walked on
 *  row 13, x = 47 to 57: a wall at both ends, no grass, out of sight of the
 *  trainers.
 *
 *  Lavaridge Town. The old woman with the egg stands at (4, 7) and faces down.
 *  The line is row 17, x = 3 to 17: a wall at both ends too. There are no wild
 *  Pokemon in the town.
 *
 */

#ifndef PokemonAutomation_PokemonRSE_EggHuntRoute_H
#define PokemonAutomation_PokemonRSE_EggHuntRoute_H

#include <stdint.h>
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryScript.h"
#include "PokemonRSE_EggHuntSession.h"

namespace PokemonAutomation{
    class UnitTestDatabase;
namespace NintendoSwitch{
namespace PokemonRSE{


//  The legs of egg_hunt_script().
enum class EggHuntLeg : int32_t{
    DOOR_TO_PATH = 0,       //  Beside the man on the path, if he is there.
    LINE_TO_PATH,
    PATH_TO_FENCE,          //  In front of the man behind the fence.
    DOOR_TO_LINE,
    PATH_TO_LINE,
    FENCE_TO_LINE,
    WOMAN_TO_LINE,
};

const PokemonFRLG::StoryScript& egg_hunt_script();

//  The line: from its left end (where the legs to it stop), so many steps to
//  the right.
int egg_hunt_line_steps(EggHuntPlace place);


void add_tests_EggHuntRoute(UnitTestDatabase& database);


}
}
}
#endif
