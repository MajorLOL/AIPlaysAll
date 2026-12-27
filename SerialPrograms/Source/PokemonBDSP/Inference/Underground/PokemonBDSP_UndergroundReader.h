/*  Underground Reader
 *
 *  From: AIPlaysAll
 *
 *  What the screen shows in the Grand Underground, outside a dig: whether the player is there at
 *  all, the dig spots on the large map, the sparkle on a wall after a pulse of the radar, and the
 *  items that came out of a wall.
 *
 *  Ported from dayfine/GamePilot (MIT): Underground_screen, Minimap_sparkles, Wall_sparkle and
 *  Dig_result_reader of bdsp/readers. The places and colors were measured there on a real Switch;
 *  no picture of these screens was at hand here.
 *
 */

#ifndef PokemonAutomation_PokemonBDSP_UndergroundReader_H
#define PokemonAutomation_PokemonBDSP_UndergroundReader_H

#include <optional>
#include <vector>
#include "Common/Cpp/Color.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/VideoPipeline/VideoOverlayScopes.h"
#include "CommonTools/VisualDetector.h"
#include "PokemonBDSP/Programs/Underground/PokemonBDSP_UndergroundRoute.h"

namespace PokemonAutomation{
    class ImageViewRGB32;
namespace NintendoSwitch{
namespace PokemonBDSP{


//  The part of the picture with a color in this range, from 0 to 1.
struct ColorRange{
    uint32_t mins;
    uint32_t maxs;
};
double color_share(const ImageViewRGB32& image, const ColorRange& range);


//  The Diglett counter below the small map. It is only there in the Grand Underground.
class UndergroundDetector : public StaticScreenDetector{
public:
    UndergroundDetector(Color color = COLOR_GREEN);

    virtual void make_overlays(VideoOverlaySet& items) const override;
    virtual bool detect(const ImageViewRGB32& screen) override;

private:
    Color m_color;
};
class UndergroundWatcher : public DetectorToFinder<UndergroundDetector>{
public:
    UndergroundWatcher(std::chrono::milliseconds hold_duration = std::chrono::milliseconds(250))
        : DetectorToFinder("UndergroundWatcher", hold_duration)
    {}
};


//  The Yes/No box of the question whether to dig.
class DigPromptDetector : public StaticScreenDetector{
public:
    DigPromptDetector(Color color = COLOR_YELLOW);

    virtual void make_overlays(VideoOverlaySet& items) const override;
    virtual bool detect(const ImageViewRGB32& screen) override;

private:
    Color m_color;
};
class DigPromptWatcher : public DetectorToFinder<DigPromptDetector>{
public:
    DigPromptWatcher(std::chrono::milliseconds hold_duration = std::chrono::milliseconds(100))
        : DetectorToFinder("DigPromptWatcher", hold_duration)
    {}
};


//  The large map (Y, then A): the dig spots in the right half of the tunnel around the cave.
//  "south doorway to north doorway" is the order.
std::vector<ImageFloatBox> underground_map_boxes();
std::vector<RingTarget> read_underground_map(const ImageViewRGB32& screen);


//  The white and gold star of a dig spot on the wall.
struct WallSparkle{
    double x;       //  The middle, as a part of the screen.
    double y;
    double area;    //  In pixels of a 1920 x 1080 screen.
};
std::vector<WallSparkle> find_wall_sparkles(const ImageViewRGB32& screen);
//  The largest star that was not there before the pulse, seen from the player.
std::optional<SparkleOffset> new_wall_sparkle(
    const std::vector<WallSparkle>& before, const std::vector<WallSparkle>& after
);


//  The picture of an item that came out of the wall.
enum class DugItem{
    ShardSmall,
    ShardLarge,
    Sphere,
    Box,
    Other,      //  Evolution stones, fossils, plates and the rest look too much alike.
};
const char* to_string(DugItem item);
std::optional<DugItem> read_dug_item(const ImageViewRGB32& screen);


}
}
}
#endif
