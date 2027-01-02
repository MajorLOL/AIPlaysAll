/*  Pokemon FRLG Autostory Place
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  On which tile of the map the player stands, from the picture alone.
 *
 *  The route counts tiles (AutoStoryScroll), and a count that is one off
 *  stays off: the next run hits a wall beside the opening it was meant for.
 *  The overworld camera keeps the player on the same spot of the screen, so
 *  the rest of the screen tells which part of the map is in view. The map
 *  data (PokemonFRLG_AutoStoryMapsData.h) has how bright each quarter of each
 *  tile is; the same is measured on the screen, and the places around the
 *  one the route expects are compared with it.
 *
 *  The idea (the place on the map from the picture, the map made from the
 *  pret decompilation) is that of xhinzz/firered-ai-switch. No code of it
 *  is used.
 *
 *  This part has no dependencies on the rest of the program so it can be
 *  tested on its own.
 *
 */

#ifndef PokemonAutomation_PokemonFRLG_AutoStoryPlace_H
#define PokemonAutomation_PokemonFRLG_AutoStoryPlace_H

#include <stdint.h>
#include <string>
#include "PokemonFRLG_AutoStoryMaps.h"
#include "PokemonFRLG_AutoStoryScroll.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{
namespace AutoStoryPlace{


//  The screen in cells of a quarter tile, 8 x 8 pixels. (The top row of
//  tiles is half off the screen: the rows of cells still fit.)
constexpr int CELL_PIXELS = AutoStoryScroll::TILE_PIXELS / 2;
constexpr int CELLS_X = AutoStoryScroll::SCREEN_WIDTH / CELL_PIXELS;
constexpr int CELLS_Y = AutoStoryScroll::SCREEN_HEIGHT / CELL_PIXELS;

//  How far around the expected tile find_place() looks.
constexpr int DEFAULT_REACH = 4;


struct Place{
    //  Enough of the map around the expected tile is known to compare.
    bool known = false;
    //  The best place, in tiles from the expected one (x: right, y: down).
    int x = 0;
    int y = 0;
    //  How well it fits (1: exactly), and the best of the other places.
    double best = -1;
    double next = -1;
    //  It fits well, and no other place nearly as well.
    bool clear = false;

    std::string summary() const;
};

//  Where the player stands: "map" is the map's name as the story has it
//  (StoryScript::map_names), (x, y) the tile the route expects, counted from
//  that map's top left corner (it may be on a map that joins on). The
//  player must stand still.
Place find_place(
    const AutoStoryScroll::Screen& screen,
    const std::string& map, int x, int y,
    int reach = DEFAULT_REACH
);
//  The same on the maps of another game (Emerald's: PokemonRSE_AutoStoryMapsData.h).
//  "rows": only so many rows of cells are compared, where something covers the
//  rows under them (a text box).
Place find_place(
    const AutoStoryMaps::MapSet& maps,
    const AutoStoryScroll::Screen& screen,
    const std::string& map, int x, int y,
    int reach = DEFAULT_REACH, int rows = CELLS_Y
);

//  The same for a player who may be anywhere on a straight run of the route:
//  from "back" tiles before (x, y) to "ahead" tiles after it, going
//  (dir_x, dir_y), one of (1,0) (-1,0) (0,1) (0,-1). The tiles within "reach"
//  of that line are looked at too. The name of a map the run went onto may
//  still be on the screen.
Place find_place_on_run(
    const AutoStoryScroll::Screen& screen,
    const std::string& map, int x, int y,
    int dir_x, int dir_y, int back, int ahead,
    int reach = DEFAULT_REACH
);

//  Where the game puts the player after a battle that was lost: in front of
//  the nurse of the Pokemon Center where the team was healed last (pokefirered,
//  src/heal_location.c), or at home, before the first of them.
enum class Nurse{
    NONE,               //  Not at a nurse, or the picture does not tell.
    INDIGO_PLATEAU,
    ONE_ISLAND,
    POKEMON_CENTER,     //  Any of the other seventeen: they look the same.
};

//  Whether the player stands there, on that very tile: no battle ends in a
//  Pokemon Center, so after one this means that it was lost. The player must
//  stand still. "place": what the comparison gave, for the log. The two
//  other places, at home and in the lobby of the Trainer Tower, are not
//  told: they look like places where battles are fought.
Nurse nurse_after_loss(const AutoStoryScroll::Screen& screen, Place* place = nullptr);

//  How well the picture fits the spot in front of a nurse, the best of the
//  three above and the Trainer Tower's, on that very tile (1: exactly). Those
//  fit 0.97 and better, every other place of the game less than 0.80 (but for
//  0.845 on one tile of Diglett's Cave, and nobody is in there).
double nurse_fit(const AutoStoryScroll::Screen& screen);
constexpr double MIN_NURSE_FIT = 0.85;

//  That place in words: "the Pokemon Center of the Indigo Plateau".
const char* nurse_name(Nurse nurse);

//  How bright the cells of the screen are with the player on (x, y), row by
//  row, -1 where the map data does not tell. False: no such map. (For the
//  test.)
bool view_from(int16_t (&cells)[CELLS_X * CELLS_Y], const std::string& map, int x, int y);
bool view_from(
    const AutoStoryMaps::MapSet& maps,
    int16_t (&cells)[CELLS_X * CELLS_Y], const std::string& map, int x, int y
);


}
}
}
}
#endif
