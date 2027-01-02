/*  Sinnoh Story Generator: the maps for the program
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  Writes a map of Diamond in the form the program reads
 *  ("pokesim-runtime-map/2", Pokemon_MapData.h). The first 22 maps are there
 *  already, with what was measured on the console on top: they keep their names
 *  and their rectangles here, so that a tile has one number everywhere.
 *
 */

#ifndef PokemonAutomation_SinnohStoryGen_Maps_H
#define PokemonAutomation_SinnohStoryGen_Maps_H

#include "Decomp.h"
#include "../../FRLGStoryGen/Source/Json.h"

#include <iosfwd>
#include <string>
#include <vector>

namespace PokemonAutomation{
namespace SinnohStoryGen{


//  The part of the world that is one map of the program.
struct MapBox{
    std::string name;       //  "Route201"
    int x = 0, z = 0;       //  Its first tile in the matrix
    int width = 0, length = 0;
};
MapBox map_box(const Decomp& decomp, int map);
//  One of the first 22 maps, whose files are not written here.
bool known_map(const Decomp& decomp, int map);
std::vector<int> known_maps(const Decomp& decomp);

//  "Route 201", the name on the sign when the player enters.
std::string place_name(const Decomp& decomp, int map);

FRLGStoryGen::Json runtime_map(const Decomp& decomp, int map);
//  As the 22 files are laid out: a line for a row, a point, a person.
std::string runtime_map_text(const FRLGStoryGen::Json& map);

//  Compares the maps of the program with what this makes of them.
//  Returns how many could not be read.
int check_maps(std::ostream& out, const Decomp& decomp, const std::string& folder);


}
}
#endif
