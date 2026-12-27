/*  Radar Patches
 *
 *  From: AIPlaysAll
 *
 *  Finds the patches of grass that shake after the Poke Radar is used.
 *
 *  This was made without a picture of shaking grass in the real game. It only uses what is
 *  certain: the player and the camera stand still, so the patches are the only grass that moves.
 *  They move for a moment and then stop, each stays on its own tile, and there is at most one
 *  in each of the four rings around the player. A shiny patch also lights up.
 *
 *  When it isn't sure, it reports nothing.
 *
 */

#ifndef PokemonAutomation_PokemonBDSP_RadarPatches_H
#define PokemonAutomation_PokemonBDSP_RadarPatches_H

#include <stddef.h>
#include <stdint.h>
#include <array>
#include <memory>
#include <string>
#include <vector>
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "PokemonBDSP_TileGrid.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{


//  The radar works up to this many tiles from the player.
constexpr int RADAR_REACH = 4;
constexpr int RADAR_SIDE = 2 * RADAR_REACH + 1;


struct RadarPatch{
    TileOffset tile;

    //  How much it moves, compared with how much the grass there stands out by itself.
    double strength = 0;

    //  How much lighter it gets at its lightest, from 0 to 255.
    double glow = 0;
    //  It lights up like a shiny patch.
    bool sparkle = false;

    std::string to_string() const;
};


struct RadarReading{
    //  From near to far.
    std::vector<RadarPatch> patches;

    //  The patches have stopped moving.
    bool settled = false;

    //  Why there are no patches, or what was left out.
    std::string note;

    size_t frames = 0;

    //  How much each tile moves, compared with the lowest that counts as a patch (1.0).
    //  Negative if the tile can't be seen or isn't looked at.
    std::array<double, RADAR_SIDE * RADAR_SIDE> motion;

    RadarReading(){ motion.fill(-1); }
    double motion_at(TileOffset tile) const;
    bool has_sparkle() const;

    //  The same reading, seen from "step" further.
    RadarReading moved(TileOffset step) const;

    std::string to_string() const;
};


class RadarPatchesReader{
public:
    explicit RadarPatchesReader(const TileGrid& grid);

    //  Add a picture, taken "seconds" after the first one. The player must stand still.
    //  About 15 pictures per second is enough.
    void add_frame(const ImageViewRGB32& frame, double seconds);
    void clear();

    size_t frames() const{ return m_frames.size(); }

    //  "grass" is where grass can shake. Everything else is ignored.
    RadarReading read(const GrassArea& grass) const;

private:
    struct Frame{
        double seconds;
        std::vector<uint8_t> luma;
        std::vector<uint8_t> white;
    };

    const TileGrid m_grid;
    std::unique_ptr<TileSampler> m_sampler;
    std::vector<Frame> m_frames;
};


}
}
}
#endif
