/*  Pokemon RSE AutoStory Walk
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Walks the legs of the story (PokemonRSE_AutoStoryData.h of Emerald,
 *  PokemonRSE_AutoStoryDataRS.h of Ruby and Sapphire).
 *
 *  Each straight run is one held input. After it, the program looks at the
 *  picture to see on which tile the player really stands
 *  (PokemonFRLG_AutoStoryPlace.h, with the brightness of the game's maps from
 *  PokemonRSE_AutoStoryMapsData.h or ...DataRS.h), and walks what is missing, back what was
 *  too much, or around someone in the way. Where the picture does not tell
 *  (ground that looks the same everywhere, ash or sand in the air), the
 *  scrolling of the map counts the tiles, as the FRLG AutoStory does.
 *
 *  Without Flash only a circle around the player is lit: there it goes one
 *  step at a time and watches the ground in the circle move.
 *
 *  Over water (RunKind::SURF) the player is on it already: what starts Surf is
 *  up to the program. The step onto the land ends it (RunKind::DISMOUNT).
 *
 */

#ifndef PokemonAutomation_PokemonRSE_AutoStoryWalk_H
#define PokemonAutomation_PokemonRSE_AutoStoryWalk_H

#include "PokemonRSE_AutoStoryRuntime.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonRSE{


//  Walk a leg of the route, up to and including what is at its end: a warp,
//  the turn to someone to talk to. Returns the tile of its end (not known
//  after a warp or a scene).
StoryTile walk_leg(Story& story, int32_t leg);

//  Walk back and forth in the grass, along the line of "tiles" tiles from
//  "first" toward "direction", until a battle was fought.
void walk_until_battle(
    Story& story, const StoryTile& first, DpadPosition direction, int tiles, const char* where
);
//  Straight back to "tile" on that line. "train": a wild Pokemon that comes on
//  the way is fought, else run away from.
void walk_line_to(Story& story, const StoryTile& tile, const char* where, bool train = true);

//  Wait for a fade that is under way, or that comes within "start", and for
//  the new map to come up. False: no fade came.
bool wait_fade(Story& story, Milliseconds start);

//  A text box that came up by itself (a call on the PokeNav, a sign): read
//  it to its end with B. False: a battle started after it.
bool read_words(Story& story, const char* where);


}
}
}
#endif
