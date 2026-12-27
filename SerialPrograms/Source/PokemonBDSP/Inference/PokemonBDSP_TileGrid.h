/*  Tile Grid
 *
 *  From: AIPlaysAll
 *
 *  Where the tiles of the overworld are on the screen while the player stands still.
 *
 *  The camera looks down at an angle and keeps the player at one place on the screen, so the tiles
 *  are a grid that gets narrower further away. How big the tiles are differs per area: measured on
 *  screenshots, a tile at the player's feet is 102 x 73 pixels on Route 209 and 124 x 77 in
 *  Floaroma Town. Tall grass is the same clump on every tile, so its size can be measured from
 *  the picture itself: slide the grass over itself until it matches.
 *
 */

#ifndef PokemonAutomation_PokemonBDSP_TileGrid_H
#define PokemonAutomation_PokemonBDSP_TileGrid_H

#include <stddef.h>
#include <stdint.h>
#include <optional>
#include <string>
#include <vector>
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{


//  A number of tiles to the right and down from the player.
struct TileOffset{
    int dx = 0;
    int dy = 0;

    //  How many tiles away it is, counting a diagonal as one: the ring around the player.
    int ring() const;
    std::string to_string() const;

    bool operator==(const TileOffset&) const = default;
};


//  How many tiles of tall grass there are around the player.
struct GrassArea{
    int left = 4;
    int right = 4;
    int up = 4;
    int down = 4;

    bool contains(int dx, int dy) const{
        return -left <= dx && dx <= right && -up <= dy && dy <= down;
    }
    //  The same grass, seen from "step" further.
    GrassArea moved(TileOffset step) const{
        return {left + step.dx, right - step.dx, up + step.dy, down - step.dy};
    }
    std::string to_string() const;
};


struct TileGrid{
    //  All in pixels of a 1920 x 1080 picture.
    //  The size of a tile on the row of the player.
    double tile_width = 102;
    double tile_height = 72.5;
    //  The middle of the tile the player stands on.
    double player_x = 960;
    double player_y = 590;
    //  How much smaller the tiles get per row further away.
    double shrink = 0.0255;

    //  False if these are the sizes above, true if they were measured.
    bool measured = false;

    //  The place on a 1920 x 1080 picture of a point on the ground,
    //  "x" tiles to the right and "y" tiles down from the middle of the player's tile.
    void to_screen(double x, double y, double& screen_x, double& screen_y) const;

    //  A box around the tile, for drawing.
    ImageFloatBox box(TileOffset tile) const;

    std::string to_string() const;
};


//  Reads the ground as if seen from straight above: "samples" x "samples" points per tile, from
//  tile "left" up to and including tile "right", and from "top" to "bottom".
class TileSampler{
public:
    //  "lift" moves what is read up on the screen by this part of a tile, for things that stand on
    //  the ground.
    TileSampler(
        const TileGrid& grid,
        int left, int right, int top, int bottom,
        int samples, double lift,
        size_t image_width, size_t image_height
    );

    size_t columns() const{ return m_columns; }
    size_t rows() const{ return m_rows; }
    bool fits(const ImageViewRGB32& image) const{
        return image.width() == m_image_width && image.height() == m_image_height;
    }

    //  Points that lie outside of the picture.
    const std::vector<uint8_t>& outside() const{ return m_outside; }

    //  "luma" is the brightness. "white" is the darkest of the three colors, which is only high if
    //  the point is white or gray. It may be null.
    void read(const ImageViewRGB32& image, std::vector<uint8_t>& luma, std::vector<uint8_t>* white) const;

private:
    size_t m_columns;
    size_t m_rows;
    size_t m_image_width;
    size_t m_image_height;

    struct ImagePoint{
        uint16_t x;
        uint16_t y;
    };
    static constexpr size_t POINTS = 6;
    std::vector<ImagePoint> m_points;
    std::vector<uint8_t> m_outside;
};


//  True if the player's own body covers this point of the ground. In tiles from the player.
bool covered_by_player(double x, double y);


//  Measure the size of the tiles from the grass around the player.
//  If the grass does not repeat clearly enough, this returns the usual sizes, with "measured" false.
TileGrid measure_tile_grid(const ImageViewRGB32& screen, const GrassArea& grass);


//  Compare two pictures of standing still, to see how many tiles the player walked in between.
//  Returns nothing if it isn't clear.
std::optional<TileOffset> measure_walk(
    const ImageViewRGB32& before, const ImageViewRGB32& after,
    const TileGrid& grid
);


}
}
}
#endif
