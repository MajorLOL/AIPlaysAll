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

//  How bright the cells of the screen are with the player on (x, y), row by
//  row, -1 where the map data does not tell. False: no such map. (For the
//  test.)
bool view_from(int16_t (&cells)[CELLS_X * CELLS_Y], const std::string& map, int x, int y);


}
}
}
}
#endif
