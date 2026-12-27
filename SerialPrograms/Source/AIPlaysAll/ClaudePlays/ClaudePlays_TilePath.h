/*  AIPlaysAll AI Plays: the way over a map of tiles
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The shortest way from one tile to another on a map that is walked tile by
 *  tile, for a game whose map the program knows from the emulator's memory.
 *  Which tiles can be walked on, and what a step onto one costs (tall grass),
 *  is for the game to say.
 *
 *  No Qt.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_ClaudePlays_TilePath_H
#define PokemonAutomation_AIPlaysAll_ClaudePlays_TilePath_H

#include <string>
#include <vector>

namespace PokemonAutomation{

class UnitTestDatabase;

namespace AIPlaysAll{
namespace ClaudePlays{


struct Tile{
    int x = 0;
    int y = 0;      //  Down is more.

    bool operator==(const Tile& other) const = default;
};

enum class Step{ UP, DOWN, LEFT, RIGHT };
//  "UP", as the buttons are called.
const char* step_button(Step step);
//  The tile next to "from".
Tile next_tile(Tile from, Step step);


class TileMap{
public:
    virtual ~TileMap() = default;
    virtual int width() const = 0;
    virtual int height() const = 0;
    //  Whether the player can step from "from" that way. "to" is where the step
    //  ends: the next tile, or the one behind it for a ledge.
    virtual bool can_step(Tile from, Step step, Tile& to) const = 0;
    //  What a step that ends on "to" costs, 1 or more (tall grass: more, so
    //  that the way goes around it where that is not far).
    virtual double cost(Tile to) const{ (void)to; return 1; }
};

struct TileWay{
    bool found = false;
    std::vector<Step> steps;
    //  Where it ends: the tile asked for, or the closest one next to it.
    Tile end;
};
//  The cheapest way from "from" to "to". "next_to": a tile beside "to" is as
//  good (somebody stands on it, or it is a sign or a tree). Without a way:
//  "found" is false, and "end" and "steps" lead to the reachable tile that is
//  closest to it.
TileWay find_way(const TileMap& map, Tile from, Tile to, bool next_to);
//  Every tile the player can get to from "from", row by row.
std::vector<bool> reachable(const TileMap& map, Tile from);
//  "4 up, 2 left"
std::string way_in_words(const std::vector<Step>& steps);


void add_tests_TilePath(UnitTestDatabase& database);


}
}
}
#endif
