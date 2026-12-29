/*  Region Map Reader
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Reads the map of a region (MINUS) when all of it is on the screen, which is
 *  zoom level 1: where the player is and where he looks, where the mission is,
 *  and what lies between: water, and how steep the land is, from how close the
 *  contour lines are. On that it plans a way to walk.
 *
 *  This is for Legends: Arceus what the map data of the decompiled games is for
 *  the routes of the FireRed/LeafGreen AutoStory: nobody has published such
 *  data for this game, but the game draws it itself.
 *
 */

#ifndef PokemonAutomation_PokemonLA_RegionMapReader_H
#define PokemonAutomation_PokemonLA_RegionMapReader_H

#include <stddef.h>
#include <stdint.h>
#include <optional>
#include <vector>

namespace PokemonAutomation{
    class ImageViewRGB32;
    class ImageRGB32;
namespace NintendoSwitch{
namespace PokemonLA{


//  A place on the map, in the pixels of a 1920 x 1080 screen: the whole region is
//  always drawn at the same place, so this is also what the story's data uses.
struct MapPoint{
    double x = 0;
    double y = 0;
};
double map_distance(const MapPoint& from, const MapPoint& to);

//  Degrees as on the screen: 0 is right (east), 90 is down (south).
double map_direction(const MapPoint& from, const MapPoint& to);

//  How far to turn from one direction to another: -180 to 180, more than 0 is to
//  the right.
double map_turn(double from, double to);


//  The red arrow of the player.
struct MapArrow{
    MapPoint at;
    double direction = 0;
};
//  "whole_screen": also outside the square of a region, for the village's map.
std::optional<MapArrow> read_map_arrow(const ImageViewRGB32& screen);

//  The mark of the mission: a light disc with a dark diamond.
std::optional<MapPoint> read_map_mission(const ImageViewRGB32& screen);


enum class MapGround : uint8_t{
    LAND,
    WATER,
};

//  The region in squares of 8 pixels.
class RegionGrid{
public:
    static constexpr size_t SIZE = 118;
    static constexpr double CELL = 8;
    static constexpr double LEFT = 495;
    static constexpr double TOP = 33;

    struct Cell{
        MapGround ground = MapGround::LAND;
        //  The part of it (and of those around it) that is contour lines: 0.15
        //  is a slope, 0.3 and more is a cliff.
        float steep = 0;
        //  How many squares it is to land.
        float from_land = 0;
        //  Walking here did not work before.
        uint8_t blocked = 0;
    };

    RegionGrid();

    const Cell& at(size_t column, size_t row) const{ return m_cells[row * SIZE + column]; }
    Cell& at(size_t column, size_t row){ return m_cells[row * SIZE + column]; }

    //  False: outside of the region.
    static bool square_of(const MapPoint& point, size_t& column, size_t& row);
    static MapPoint middle_of(size_t column, size_t row);

    //  The player did not get through here: the squares around "point" cost more
    //  from now on.
    void block(const MapPoint& point, double radius);
    //  Takes the blocked squares over from an older picture of the same region.
    void remember_blocked(const RegionGrid& older);

private:
    std::vector<Cell> m_cells;
};
RegionGrid read_region_grid(const ImageViewRGB32& screen);


struct RouteRules{
    //  Basculegion is there: water is as good as land.
    bool swim = false;
    //  Sneasler is there: cliffs are climbed.
    bool climb = false;
};
//  The corners of the way, without the start, with the end. Empty: there is none.
//  Without Basculegion only narrow water is crossed: the player can swim for a
//  few seconds.
std::vector<MapPoint> plan_route(
    const RegionGrid& grid,
    const MapPoint& from, const MapPoint& to,
    const RouteRules& rules
);
double route_length(const MapPoint& from, const std::vector<MapPoint>& route);
//  How many pixels of the way are in water.
double route_water(const RegionGrid& grid, const MapPoint& from, const std::vector<MapPoint>& route);


//  For a test program and for error reports.
void draw_route(
    ImageRGB32& screen, const RegionGrid& grid,
    const MapPoint& from, const std::vector<MapPoint>& route
);


}
}
}
#endif
