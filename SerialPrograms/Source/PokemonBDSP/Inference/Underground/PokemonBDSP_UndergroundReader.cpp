/*  Underground Reader
 *
 *  From: AIPlaysAll
 *
 *  Ported from dayfine/GamePilot (MIT).
 *
 */

#include <array>
#include <cmath>
#include "Kernels/Waterfill/Kernels_Waterfill_Session.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "CommonFramework/ImageTypes/BinaryImage.h"
#include "CommonFramework/ImageTools/ImageStats.h"
#include "CommonTools/Images/BinaryImage_FilterRgb32.h"
#include "PokemonBDSP_UndergroundReader.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{


namespace{


const ImageFloatBox DIGLETT_HUD_BOX(0.004, 0.325, 0.080, 0.045);
const ColorRange DIGLETT_HUD_COLOR{combine_rgb(125, 215, 165), combine_rgb(215, 255, 245)};
//  Measured by GamePilot: 0.228 to 0.237 in the Underground and 0.000 above ground.
const double DIGLETT_HUD_SHARE = 0.08;

//  The right half of the box: all white, the words are on the left.
const ImageFloatBox DIG_PROMPT_BOX(0.77, 0.66, 0.05, 0.10);
const double DIG_PROMPT_MIN_COLOR = 215;
const double DIG_PROMPT_MAX_STDDEV = 50;


const ImageFloatBox MAP_BOTTOM_EAST(0.415, 0.785, 0.035, 0.023);
const ImageFloatBox MAP_EAST_VERTICAL(0.439, 0.700, 0.015, 0.085);
const ImageFloatBox MAP_TOP_EAST(0.415, 0.680, 0.035, 0.020);
const ColorRange MAP_ORANGE{combine_rgb(200, 110, 0), combine_rgb(255, 215, 80)};
const double MAP_MIN_SHARE = 0.015;

ImageFloatBox map_bucket_box(const RingTarget& target){
    const double bucket = target.bucket;
    switch (target.tunnel){
    case RingTunnel::BottomEast:{
        const ImageFloatBox& box = MAP_BOTTOM_EAST;
        const double width = box.width / RING_BUCKETS;
        return ImageFloatBox(box.x + bucket * width, box.y, width, box.height);
    }
    case RingTunnel::EastVertical:{
        const ImageFloatBox& box = MAP_EAST_VERTICAL;
        const double height = box.height / RING_BUCKETS;
        return ImageFloatBox(box.x, box.y + (RING_BUCKETS - 1 - bucket) * height, box.width, height);
    }
    case RingTunnel::TopEast:{
        const ImageFloatBox& box = MAP_TOP_EAST;
        const double width = box.width / RING_BUCKETS;
        return ImageFloatBox(box.x + (RING_BUCKETS - 1 - bucket) * width, box.y, width, box.height);
    }
    }
    return MAP_BOTTOM_EAST;
}


//  Two boxes that leave out the small map in the corner.
const std::array<ImageFloatBox, 2> SPARKLE_BOXES{
    ImageFloatBox(0.24, 0.04, 0.72, 0.86),
    ImageFloatBox(0.08, 0.36, 0.16, 0.54),
};
const ColorRange SPARKLE_COLOR{combine_rgb(245, 240, 230), combine_rgb(255, 255, 255)};
//  The rings of the radar are larger. In pixels of a 1920 x 1080 screen.
const double SPARKLE_MIN_AREA = 50;
const double SPARKLE_MAX_AREA = 2500;
const double SCREEN_WIDTH = 1920;
const double SCREEN_HEIGHT = 1080;
const double SPARKLE_SAME_PLACE = 35;

const double PLAYER_X = 0.50;
const double PLAYER_Y = 0.48;
const double PLAYER_HALF_WIDTH = 0.035;
const double PLAYER_HALF_HEIGHT = 0.055;
const double IN_FRONT_X = 0.035;
const double IN_FRONT_Y = 0.045;


const ImageFloatBox ITEM_LEFT_BOX(0.24, 0.45, 0.08, 0.10);
const ImageFloatBox ITEM_RIGHT_BOX(0.68, 0.45, 0.08, 0.10);
const ImageFloatBox ITEM_BOX(0.44, 0.40, 0.12, 0.18);
const ColorRange ITEM_PINK{combine_rgb(180, 0, 165), combine_rgb(255, 140, 255)};
const ColorRange ITEM_BLUE{combine_rgb(0, 60, 145), combine_rgb(110, 200, 255)};
const ColorRange ITEM_RED{combine_rgb(165, 0, 0), combine_rgb(255, 115, 115)};
const ColorRange ITEM_GREEN{combine_rgb(0, 130, 0), combine_rgb(115, 255, 125)};
const ColorRange ITEM_GOLD{combine_rgb(195, 150, 0), combine_rgb(255, 245, 105)};

bool is_item_background(const ImageViewRGB32& screen, const ImageFloatBox& box){
    const ImageStats stats = image_stats(extract_box_reference(screen, box));
    return stats.average.r >= 140 && stats.average.g >= 120 && stats.average.b >= 90
        && stats.average.r - stats.average.b >= 30
        && stats.stddev.sum() <= 65;
}


int sign_outside(double value, double zone){
    return value < -zone ? -1 : value > zone ? 1 : 0;
}


}  //  namespace



double color_share(const ImageViewRGB32& image, const ColorRange& range){
    if (image.width() == 0 || image.height() == 0){
        return 0;
    }
    const Color mins(range.mins);
    const Color maxs(range.maxs);
    size_t count = 0;
    for (size_t row = 0; row < image.height(); row++){
        for (size_t col = 0; col < image.width(); col++){
            const Color pixel(image.pixel(col, row));
            count += mins.red() <= pixel.red() && pixel.red() <= maxs.red()
                && mins.green() <= pixel.green() && pixel.green() <= maxs.green()
                && mins.blue() <= pixel.blue() && pixel.blue() <= maxs.blue()
                ? 1 : 0;
        }
    }
    return (double)count / (double)(image.width() * image.height());
}



UndergroundDetector::UndergroundDetector(Color color)
    : m_color(color)
{}
void UndergroundDetector::make_overlays(VideoOverlaySet& items) const{
    items.add(m_color, DIGLETT_HUD_BOX);
}
bool UndergroundDetector::detect(const ImageViewRGB32& screen){
    return color_share(extract_box_reference(screen, DIGLETT_HUD_BOX), DIGLETT_HUD_COLOR) >= DIGLETT_HUD_SHARE;
}


DigPromptDetector::DigPromptDetector(Color color)
    : m_color(color)
{}
void DigPromptDetector::make_overlays(VideoOverlaySet& items) const{
    items.add(m_color, DIG_PROMPT_BOX);
}
bool DigPromptDetector::detect(const ImageViewRGB32& screen){
    const ImageStats stats = image_stats(extract_box_reference(screen, DIG_PROMPT_BOX));
    return stats.average.r >= DIG_PROMPT_MIN_COLOR
        && stats.average.g >= DIG_PROMPT_MIN_COLOR
        && stats.average.b >= DIG_PROMPT_MIN_COLOR
        && stats.stddev.sum() <= DIG_PROMPT_MAX_STDDEV;
}



std::vector<ImageFloatBox> underground_map_boxes(){
    return {MAP_BOTTOM_EAST, MAP_EAST_VERTICAL, MAP_TOP_EAST};
}
std::vector<RingTarget> read_underground_map(const ImageViewRGB32& screen){
    std::vector<RingTarget> ret;
    for (RingTunnel tunnel : {RingTunnel::BottomEast, RingTunnel::EastVertical, RingTunnel::TopEast}){
        //  One mark can be in two boxes next to each other: only take the one with the most of it.
        std::array<double, RING_BUCKETS> shares;
        for (int c = 0; c < RING_BUCKETS; c++){
            shares[(size_t)c] = color_share(
                extract_box_reference(screen, map_bucket_box(RingTarget{tunnel, c})), MAP_ORANGE
            );
        }
        for (size_t c = 0; c < shares.size(); c++){
            const bool more_than_before = c == 0 || shares[c] > shares[c - 1];
            const bool no_less_than_after = c + 1 == shares.size() || shares[c] >= shares[c + 1];
            if (shares[c] >= MAP_MIN_SHARE && more_than_before && no_less_than_after){
                ret.push_back(RingTarget{tunnel, (int)c});
            }
        }
    }
    return ret;
}



std::vector<WallSparkle> find_wall_sparkles(const ImageViewRGB32& screen){
    using namespace Kernels::Waterfill;

    std::vector<WallSparkle> ret;
    if (screen.width() == 0 || screen.height() == 0){
        return ret;
    }
    const double scale = SCREEN_WIDTH * SCREEN_HEIGHT / ((double)screen.width() * (double)screen.height());
    const size_t min_area = (size_t)std::max(1.0, std::floor(SPARKLE_MIN_AREA / scale));

    for (const ImageFloatBox& box : SPARKLE_BOXES){
        const ImagePixelBox pixels = floatbox_to_pixelbox(screen.width(), screen.height(), box);
        PackedBinaryMatrix matrix = compress_rgb32_to_binary_range(
            extract_box_reference(screen, pixels), SPARKLE_COLOR.mins, SPARKLE_COLOR.maxs
        );
        std::unique_ptr<WaterfillSession> session = make_WaterfillSession(matrix);
        auto iter = session->make_iterator(min_area);
        WaterfillObject object;
        while (iter->find_next(object, false)){
            const double area = (double)object.area * scale;
            if (area < SPARKLE_MIN_AREA || area > SPARKLE_MAX_AREA){
                continue;
            }
            const double x = (double)pixels.min_x + (double)(object.min_x + object.max_x) / 2;
            const double y = (double)pixels.min_y + (double)(object.min_y + object.max_y) / 2;
            ret.push_back(WallSparkle{x / (double)screen.width(), y / (double)screen.height(), area});
        }
    }
    return ret;
}
std::optional<SparkleOffset> new_wall_sparkle(
    const std::vector<WallSparkle>& before, const std::vector<WallSparkle>& after
){
    const WallSparkle* best = nullptr;
    for (const WallSparkle& sparkle : after){
        if (std::abs(sparkle.x - PLAYER_X) < PLAYER_HALF_WIDTH && std::abs(sparkle.y - PLAYER_Y) < PLAYER_HALF_HEIGHT){
            continue;
        }
        bool was_there = false;
        for (const WallSparkle& old : before){
            was_there |= std::abs(sparkle.x - old.x) * SCREEN_WIDTH <= SPARKLE_SAME_PLACE
                && std::abs(sparkle.y - old.y) * SCREEN_HEIGHT <= SPARKLE_SAME_PLACE;
        }
        if (!was_there && (best == nullptr || sparkle.area > best->area)){
            best = &sparkle;
        }
    }
    if (best == nullptr){
        return std::nullopt;
    }
    SparkleOffset ret;
    ret.dx_part = best->x - PLAYER_X;
    ret.dy_part = best->y - PLAYER_Y;
    ret.dx = sign_outside(ret.dx_part, IN_FRONT_X);
    ret.dy = sign_outside(ret.dy_part, IN_FRONT_Y);
    return ret;
}



const char* to_string(DugItem item){
    switch (item){
    case DugItem::ShardSmall:   return "Mysterious Shard S";
    case DugItem::ShardLarge:   return "Mysterious Shard L";
    case DugItem::Sphere:       return "sphere";
    case DugItem::Box:          return "statue box";
    case DugItem::Other:        return "other item";
    }
    return "?";
}
std::optional<DugItem> read_dug_item(const ImageViewRGB32& screen){
    if (!is_item_background(screen, ITEM_LEFT_BOX) || !is_item_background(screen, ITEM_RIGHT_BOX)){
        return std::nullopt;
    }
    const ImageViewRGB32 item = extract_box_reference(screen, ITEM_BOX);
    if (image_stats(item).stddev.sum() < 20){
        return std::nullopt;
    }
    const double pink = color_share(item, ITEM_PINK);
    if (pink >= 0.024){
        return DugItem::ShardLarge;
    }
    if (pink >= 0.010){
        return DugItem::ShardSmall;
    }
    if (color_share(item, ITEM_BLUE) >= 0.025 ||
        color_share(item, ITEM_RED) >= 0.025 ||
        color_share(item, ITEM_GREEN) >= 0.025
    ){
        return DugItem::Sphere;
    }
    if (color_share(item, ITEM_GOLD) >= 0.035){
        return DugItem::Box;
    }
    return DugItem::Other;
}


}
}
}
