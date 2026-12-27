/*  Mining Grid
 *
 *  From: AIPlaysAll
 *
 *  Reads the wall of a dig in the Grand Underground: the 13 x 10 tiles, how much the wall can still
 *  take and which tool is chosen.
 *
 *  Ported from dayfine/GamePilot (MIT): Mining_grid of bdsp/readers. The places and colors were
 *  measured there on a real Switch; no picture of this screen was at hand here.
 *
 */

#ifndef PokemonAutomation_PokemonBDSP_MiningGrid_H
#define PokemonAutomation_PokemonBDSP_MiningGrid_H

#include <optional>
#include "Common/Cpp/Color.h"
#include "CommonFramework/ImageTools/FloatPixel.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/VideoPipeline/VideoOverlayScopes.h"
#include "CommonTools/VisualDetector.h"
#include "PokemonBDSP/Programs/Underground/PokemonBDSP_MiningSolver.h"

namespace PokemonAutomation{
    class ImageViewRGB32;
namespace NintendoSwitch{
namespace PokemonBDSP{


ImageFloatBox mining_cell_box(int col, int row);

//  From the average color of the middle of a tile, and the sum of its three standard deviations.
MiningCell classify_mining_cell(const FloatPixel& average, double stddev_sum);

//  "cursor" hides 4 tiles: these are taken from "previous", or read as covered.
MiningCells read_mining_cells(
    const ImageViewRGB32& screen,
    const std::optional<MiningTile>& cursor = std::nullopt,
    const MiningCells* previous = nullptr
);

//  How much the wall can still take, 0 to 49, from the crack that grows along the top. Only good
//  to about 5 points.
int read_mining_gauge(const ImageViewRGB32& screen);

//  The red hammer and the blue pickaxe are on the right side.
bool is_mining_tool_panel(const ImageViewRGB32& screen);
MiningTool read_mining_tool(const ImageViewRGB32& screen);


//  A wall to dig in, with at least 20 tiles still covered.
class MiningWallDetector : public StaticScreenDetector{
public:
    MiningWallDetector(Color color = COLOR_CYAN);

    virtual void make_overlays(VideoOverlaySet& items) const override;
    virtual bool detect(const ImageViewRGB32& screen) override;

private:
    Color m_color;
};
class MiningWallWatcher : public DetectorToFinder<MiningWallDetector>{
public:
    MiningWallWatcher(std::chrono::milliseconds hold_duration = std::chrono::milliseconds(200))
        : DetectorToFinder("MiningWallWatcher", hold_duration)
    {}
};


}
}
}
#endif
