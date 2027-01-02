/*  PokemonLZA - Donuts, distortions and Hyperspace on the console
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 *  What the story pilot needs for Mega Dimension, done in the game on the
 *  screen: Ansha makes donuts, the full map shows where the distortions are, and
 *  what happens behind them.
 *
 */

#ifndef PokemonAutomation_PokemonLZA_PortalConsole_H
#define PokemonAutomation_PokemonLZA_PortalConsole_H

#include <vector>
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "VideoGames/PokemonLZA/Programs/AutoStory/PokemonLZA_AutoStoryConsoleBackend.h"
#include "PokemonLZA_SurveyTrip.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{


//  `env` and `backend` have to outlive the hooks.
PortalHooks make_portal_hooks(StoryEnv& env, PlzaBackend& backend);


//  Adds the portals on a picture of the city's map that is zoomed out. `player`:
//  where the player is in the city; the blue arrow shows where that is on the
//  picture. `stars`: of the donut; a portal with more stays closed. False when
//  the picture has no arrow.
bool add_portals_of_map(
    std::vector<PortalPlace>& portals, const ImageViewRGB32& screen, const CityPoint& player, int stars
);


//  What to choose after a lost fight in an arena. `rows` of the menu, 0 when
//  they did not read.
enum class TryAgain{
    AGAIN,      //  The Pokemon there has its HP back.
    KEEP_HP,
    GIVE_UP,
};
size_t row_to_try_again(size_t rows, TryAgain choice);



} // namespace PokemonLZA
} // namespace NintendoSwitch
} // namespace PokemonAutomation
#endif
