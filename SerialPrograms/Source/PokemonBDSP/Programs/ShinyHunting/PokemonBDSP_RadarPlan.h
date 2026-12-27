/*  Radar Plan
 *
 *  From: AIPlaysAll
 *
 *  What to do with the patches that the Poke Radar shows: which one to walk into, how to get
 *  there, and where to walk back and forth to charge the radar again.
 *
 *  The chance that a patch keeps the chain going gets better with its distance: 53, 63, 73 and 83%
 *  for the four rings after defeating a Pokemon, and 10% more after catching it (Serebii).
 *
 */

#ifndef PokemonAutomation_PokemonBDSP_RadarPlan_H
#define PokemonAutomation_PokemonBDSP_RadarPlan_H

#include <optional>
#include <string>
#include <vector>
#include "PokemonBDSP/Inference/PokemonBDSP_RadarPatches.h"
#include "PokemonBDSP/Inference/PokemonBDSP_TileGrid.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{


//  Straight lines, one after another: of each, dx or dy is 0.
using WalkRoute = std::vector<TileOffset>;

TileOffset route_end(const WalkRoute& route);
std::string route_to_string(const WalkRoute& route);


//  The best way through the grass between two tiles that are both within reach of the radar.
//  It stays in the grass and out of the other patches, and rather doesn't turn or pass tiles that
//  can't be seen. Returns nothing if there is no such way.
std::optional<WalkRoute> find_route(
    const RadarReading& reading, const GrassArea& grass,
    TileOffset from, TileOffset to
);


struct PatchChoice{
    bool found = false;
    RadarPatch patch;
    WalkRoute route;
    //  Why this one, or why none of them.
    std::string reason;
};

//  "smallest_ring" is how close a patch may be. A sparkling patch may always be closer.
//  "usual_strength" is how much the patches of this chain move, or 0 if there is none yet: a
//  patch that moves in another way belongs to another Pokemon.
PatchChoice choose_patch(
    const RadarReading& reading, const GrassArea& grass,
    int smallest_ring, double usual_strength
);


//  How many tiles the player went to the side and up or down for each tile that was planned, seen
//  from where it ended: 1 if it is right, less if it stopped too early. 0 if this can't be told.
struct WalkedShare{
    double across = 0;
    double up_down = 0;
};
WalkedShare walked_share(const WalkRoute& route, TileOffset walked);


//  Walk in a straight line to "side" and back, "passes" times in total.
struct Shuffle{
    TileOffset side;
    int passes = 0;

    WalkRoute route() const;
};

//  Where to walk "steps" steps or a bit more without touching a patch.
//  It ends at the side that is closer to the middle of the grass.
std::optional<Shuffle> choose_shuffle(const RadarReading& reading, const GrassArea& grass, int steps);


}
}
}
#endif
