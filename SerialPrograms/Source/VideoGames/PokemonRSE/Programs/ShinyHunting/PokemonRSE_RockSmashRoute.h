/*  Pokemon RSE Rock Smash Route
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Where the shiny hunt with Rock Smash walks in Emerald, as legs of the
 *  AutoStory (PokemonRSE_AutoStoryWalk.h).
 *
 *  The game (pokeemerald, src/wild_encounter.c, src/overworld.c, the map data):
 *
 *  -   Wild Pokemon come out of the rocks of Route 111, Route 114, Granite Cave
 *      B2F, two areas of the Safari Zone and Victory Road B1F. In most of them
 *      a rock has one in 9 times (20 * 16 / 2880).
 *  -   A smashed rock is back as soon as the player comes through any door,
 *      ladder or cave entrance.
 *
 *  Two places:
 *
 *  -   Route 114, the rock beside the entrance of Meteor Falls: only GEODUDE,
 *      but the shortest way of all, two steps from a cave entrance, in the
 *      light, without grass or trainers.
 *  -   Granite Cave B2F, seven rocks near each other, 25 steps from a ladder:
 *      GEODUDE (70%) and NOSEPASS (30%). It is dark, and wild Pokemon come on
 *      the way too.
 *
 */

#ifndef PokemonAutomation_PokemonRSE_RockSmashRoute_H
#define PokemonAutomation_PokemonRSE_RockSmashRoute_H

#include <stdint.h>
#include <vector>
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryScript.h"

namespace PokemonAutomation{
    class UnitTestDatabase;
namespace NintendoSwitch{
namespace PokemonRSE{


enum class RockSmashPlace{
    ROUTE_114,
    GRANITE_CAVE,
};

struct RockSmashWalk{
    int32_t leg;    //  Index into the legs of rock_smash_script().
    bool rock;      //  It ends in front of a rock.
};

const PokemonFRLG::StoryScript& rock_smash_script();

//  One round: it ends where it starts, with all rocks back.
const std::vector<RockSmashWalk>& rock_smash_round(RockSmashPlace place);


void add_tests_RockSmashRoute(UnitTestDatabase& database);


}
}
}
#endif
