/*  Pokemon FRLG Autostory Maps
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  How the generated map data (PokemonFRLG_AutoStoryMapsData.h, and Emerald's
 *  PokemonRSE_AutoStoryMapsData.h) is put together: how bright each quarter
 *  of each tile of the maps is, for AutoStoryPlace.
 *
 */

#ifndef PokemonAutomation_PokemonFRLG_AutoStoryMaps_H
#define PokemonAutomation_PokemonFRLG_AutoStoryMaps_H

#include <stddef.h>
#include <stdint.h>

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{
namespace AutoStoryMaps{


struct Map{
    const char* name;
    uint16_t width;
    uint16_t height;
    uint32_t first_tile;        //  in the tiles, row by row
    uint16_t first_neighbor;    //  in the neighbors
    uint16_t neighbors;
    //  Fog drifts over it (WEATHER_FOG_1 in Ruby and Sapphire,
    //  WEATHER_FOG_HORIZONTAL in Emerald). Not told of the maps of FireRed.
    bool fog = false;
};

//  A map that joins on, with its top left corner at (x, y) of the map.
struct Neighbor{
    uint16_t map;               //  in the maps
    int16_t x;
    int16_t y;
};

//  The maps of a game.
struct MapSet{
    const Map* maps;
    size_t map_count;
    const Neighbor* neighbors;
    const uint16_t* tiles;          //  each tile of each map: which of the shades
    const uint8_t (*shades)[4];     //  the brightness (0 - 255) of a tile's quarters
};


}
}
}
}
#endif
