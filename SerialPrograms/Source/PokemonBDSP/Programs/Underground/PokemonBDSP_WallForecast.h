/*  Wall Forecast
 *
 *  From: AIPlaysAll
 *
 *  What a wall in the Grand Underground looks like and holds, worked out from the state of the
 *  game's random numbers. Only numbers: no pictures and no buttons.
 *
 *  How the game makes a wall was found out by xorokuro and published, with a wall recorded on a
 *  Switch, at https://xorokuro.github.io/BDSP-Mining-RNG/. That the blinks of the player give the
 *  state is niart's discovery. This is our own code from that description.
 *
 *  The chances are those after the National Pokedex: before it there are no Mysterious Shards.
 *
 */

#ifndef PokemonAutomation_PokemonBDSP_WallForecast_H
#define PokemonAutomation_PokemonBDSP_WallForecast_H

#include <stdint.h>
#include <array>
#include <optional>
#include <string>
#include <vector>
#include "Pokemon/Pokemon_Xorshift128.h"
#include "PokemonBDSP_MiningSolver.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{


//  The items have other chances in each game.
enum class BdspGameVersion;


struct WallForecast{
    //  Read as layers[row][col]: 2 (sand), 4 or 6 (thick stone).
    std::array<std::array<int, MINING_COLS>, MINING_ROWS> layers;
    std::vector<KnownItem> items;

    int count(MiningItem kind) const;
    std::string to_string() const;
};
//  The wall that the game makes when "rng" is next.
WallForecast forecast_wall(Pokemon::Xorshift128 rng, BdspGameVersion version);

//  What the shards in a wall are worth, in small ones: three small or one large buy one slate.
const int SMALL_SHARDS_PER_SLATE = 3;
int shard_value(const WallForecast& wall);


//  Every second the player and the other characters nearby each take one number. Between a press of
//  A and the making of the wall the player takes one more, and some of the others do too. So after
//  a press there are a few walls that it can be.
//
//  "past" is how many numbers are gone when the wall is made, counted from the last number of the
//  player before the press, that one included.
struct WallChance{
    uint64_t past;
    double weight;      //  They add up to 1.
};

//  Where the wall is made in the area.
enum class WallTurn{
    Unknown,
    FirstInArea,    //  Nothing was dug up yet since the player came into the area.
    AfterDig,
};

//  Which of those walls to expect. It starts from what xorokuro recorded, and learns from the walls
//  of this run.
class WallChances{
public:
    std::vector<WallChance> get(uint8_t characters, WallTurn turn) const;
    void add(uint8_t characters, WallTurn turn, uint64_t past);

private:
    struct Seen{
        uint8_t characters;
        WallTurn turn;
        uint64_t past;
    };
    std::vector<Seen> m_seen;
};


struct WallChoice{
    //  Press between this number of the player and the next.
    uint64_t advance = 0;
    //  What to expect from it, in small shards.
    double expected = 0;
    //  The most likely wall.
    WallForecast wall;
};
//  The best moment to press, from "first_advance" on, for the most shards per minute. "advance 0"
//  is the first number after "state", and the player takes each "characters"th one from there.
//  "seconds_besides" is how long everything else of a dig takes: long waits are worth it if that is
//  much. Nothing if no wall has a shard.
std::optional<WallChoice> choose_wall(
    const Pokemon::Xorshift128State& state, uint8_t characters,
    uint64_t first_advance, size_t ticks, double tick_seconds, double seconds_besides,
    const std::vector<WallChance>& chances, BdspGameVersion version
);


struct WallMatch{
    uint64_t past = 0;          //  As in WallChance.
    double agreement = 0;       //  The part of the tiles that is as it was worked out.
    double certainty = 0;       //  The chance that it is this one.
    WallForecast wall;
};
//  Which wall is on the screen after a press at "state", from its untouched surface. "cursor" hides
//  4 tiles. "announced_items" is 0 if it is not known. Nothing if no wall looks like it.
//
//  Two walls that start 2 numbers apart often have the same surface, for 1 in 8 even on every tile.
//  So it also goes by "chances" and by the number of items.
std::optional<WallMatch> recognize_wall(
    const Pokemon::Xorshift128State& state, BdspGameVersion version,
    const MiningCells& cells, const MiningTile& cursor, int announced_items,
    const std::vector<WallChance>& chances
);


}
}
}
#endif
