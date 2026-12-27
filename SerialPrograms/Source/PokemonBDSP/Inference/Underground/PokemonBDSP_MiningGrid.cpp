/*  Mining Grid
 *
 *  From: AIPlaysAll
 *
 *  Ported from dayfine/GamePilot (MIT).
 *
 */

#include <algorithm>
#include <cmath>
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "CommonFramework/ImageTools/ImageStats.h"
#include "PokemonBDSP_UndergroundReader.h"
#include "PokemonBDSP_MiningGrid.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{


namespace{


const ImageFloatBox GRID_BOX(0.1328, 0.1111, 0.6156, 0.8444);
//  Only the middle of a tile is read.
const double CELL_INSET = 0.20;
const double CELL_SPAN = 0.60;

//  The crack grows from right to left.
const ImageFloatBox GAUGE_BOX(0.13, 0.0, 0.72, 0.095);
const int GAUGE_SLICES = 10;
const ColorRange GAUGE_DARK{combine_rgb(0, 0, 0), combine_rgb(90, 80, 65)};
const double GAUGE_MIN_SHARE = 0.10;
const double GAUGE_COLLAPSED_SHARE = 0.30;

const ImageFloatBox HAMMER_BOX(0.89, 0.42, 0.06, 0.16);
const ImageFloatBox PICKAXE_BOX(0.89, 0.70, 0.06, 0.16);

const int DEEP_LAYERS = 4;
const int MIDDLE_LAYERS = 2;
const int SHALLOW_LAYERS = 1;

const int MIN_COVERED_TILES = 20;


}  //  namespace



ImageFloatBox mining_cell_box(int col, int row){
    const double width = GRID_BOX.width / MINING_COLS;
    const double height = GRID_BOX.height / MINING_ROWS;
    return ImageFloatBox(
        GRID_BOX.x + (col + CELL_INSET) * width,
        GRID_BOX.y + (row + CELL_INSET) * height,
        CELL_SPAN * width,
        CELL_SPAN * height
    );
}

MiningCell classify_mining_cell(const FloatPixel& average, double stddev_sum){
    const double r = average.r;
    const double g = average.g;
    const double b = average.b;

    //  Grey: thick stone is the brightest, iron the darkest.
    if (std::abs(r - b) < 25 && std::abs(r - g) < 18){
        const double brightness = (r + g + b) / 3;
        if (brightness >= 165){
            return MiningCell::covered(DEEP_LAYERS);
        }
        if (brightness >= 115){
            return MiningCell::covered(MIDDLE_LAYERS);
        }
        return MiningCell::iron();
    }
    //  Pink. The size of a shard can't be seen from one tile.
    if (r >= 122 && b >= 70 && r - g >= 42 && b - g >= 12){
        return MiningCell::of_item(1, MiningItem::ShardSmall);
    }
    //  Sand.
    if (g >= 95 && r - b >= 25 && r - g < 25){
        return MiningCell::covered(SHALLOW_LAYERS);
    }
    //  The brown bottom.
    if (r >= 92 && r <= 148 && g <= 118 && b <= 90 && r - g >= 22 && g - b >= 18 && stddev_sum < 80){
        return MiningCell::empty();
    }
    return MiningCell::of_item(2, MiningItem::Other);
}

MiningCells read_mining_cells(
    const ImageViewRGB32& screen, const std::optional<MiningTile>& cursor, const MiningCells* previous
){
    MiningCells ret;
    for (int row = 0; row < MINING_ROWS; row++){
        for (int col = 0; col < MINING_COLS; col++){
            const bool hidden = cursor
                && col >= cursor->col && col <= cursor->col + 1
                && row >= cursor->row - 1 && row <= cursor->row;
            if (hidden){
                ret[row][col] = previous == nullptr ? MiningCell::covered(MIDDLE_LAYERS) : (*previous)[row][col];
                continue;
            }
            const ImageStats stats = image_stats(extract_box_reference(screen, mining_cell_box(col, row)));
            ret[row][col] = classify_mining_cell(stats.average, stats.stddev.sum());
        }
    }
    return ret;
}

int read_mining_gauge(const ImageViewRGB32& screen){
    const double width = GAUGE_BOX.width / GAUGE_SLICES;
    for (int c = 0; c < GAUGE_SLICES; c++){
        const ImageFloatBox slice(GAUGE_BOX.x + c * width, GAUGE_BOX.y, width, GAUGE_BOX.height);
        const double share = color_share(extract_box_reference(screen, slice), GAUGE_DARK);
        if (share < GAUGE_MIN_SHARE){
            continue;
        }
        if (c == 0 && share >= GAUGE_COLLAPSED_SHARE){
            return 0;
        }
        return (int)std::lround(MINING_INTEGRITY * (c + 0.5) / GAUGE_SLICES);
    }
    return MINING_INTEGRITY;
}

bool is_mining_tool_panel(const ImageViewRGB32& screen){
    const FloatPixel hammer = image_stats(extract_box_reference(screen, HAMMER_BOX)).average;
    const FloatPixel pickaxe = image_stats(extract_box_reference(screen, PICKAXE_BOX)).average;
    return hammer.r >= 70 && hammer.r - hammer.b >= 40
        && pickaxe.b >= 70 && pickaxe.b - pickaxe.r >= 10;
}
MiningTool read_mining_tool(const ImageViewRGB32& screen){
    const FloatPixel hammer = image_stats(extract_box_reference(screen, HAMMER_BOX)).average;
    const FloatPixel pickaxe = image_stats(extract_box_reference(screen, PICKAXE_BOX)).average;
    return hammer.sum() > pickaxe.sum() ? MiningTool::Hammer : MiningTool::Pickaxe;
}



MiningWallDetector::MiningWallDetector(Color color)
    : m_color(color)
{}
void MiningWallDetector::make_overlays(VideoOverlaySet& items) const{
    items.add(m_color, GRID_BOX);
    items.add(m_color, GAUGE_BOX);
    items.add(COLOR_RED, HAMMER_BOX);
    items.add(COLOR_BLUE, PICKAXE_BOX);
}
bool MiningWallDetector::detect(const ImageViewRGB32& screen){
    if (!is_mining_tool_panel(screen)){
        return false;
    }
    int covered = 0;
    for (const auto& row : read_mining_cells(screen)){
        for (const MiningCell& cell : row){
            covered += cell.type == MiningCell::Type::Covered ? 1 : 0;
        }
    }
    return covered >= MIN_COVERED_TILES;
}


}
}
}
