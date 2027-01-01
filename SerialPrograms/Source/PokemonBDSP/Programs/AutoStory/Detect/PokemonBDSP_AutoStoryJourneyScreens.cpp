/*  BDSP AutoStory - Journey screens
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include "CommonFramework/ImageTools/ImageStats.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonTools/Images/ImageFilter.h"
#include "CommonTools/OCR/OCR_NumberReader.h"
#include "CommonTools/OCR/OCR_RawTesseractOCR.h"
#include "PokemonBDSP/Inference/PokemonBDSP_MapDetector.h"
#include "PokemonBDSP/Programs/AutoStory/Data/PokemonBDSP_AutoStoryTownMap.h"
#include "PokemonBDSP/Programs/AutoStory/Utils/PokemonBDSP_AutoStoryLanguage.h"
#include "PokemonBDSP/Programs/AutoStory/Utils/PokemonBDSP_AutoStoryLocation.h"
#include "PokemonBDSP_AutoStoryJourneyScreens.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{


namespace{

//  The bar with the place's name: white letters on blue.
const ImageFloatBox TOWN_MAP_NAME{0.008, 0.143, 0.350, 0.068};

//  The Poke Mart's list: from its first line to its last, without the ends
//  of the frame.
const ImageFloatBox MART_LIST{0.45, 0.08, 0.47, 0.70};
//  The frame's left edge and its width.
constexpr double MART_FRAME_X = 0.427;
constexpr double MART_FRAME_WIDTH = 0.526;
//  Beside the picture of a bag, right under the list.
const ImageFloatBox MART_OWNED{0.935, 0.852, 0.060, 0.056};
//  Between the two arrows of the yellow box.
const ImageFloatBox MART_QUANTITY{0.720, 0.612, 0.075, 0.058};

struct Rgb{
    int r;
    int g;
    int b;
};
Rgb rgb_of(uint32_t pixel){
    return {(int)((pixel >> 16) & 0xff), (int)((pixel >> 8) & 0xff), (int)(pixel & 0xff)};
}

template <typename Test>
double share_of(const ImageViewRGB32& screen, const ImageFloatBox& box, Test&& test){
    const ImageViewRGB32 image = extract_box_reference(screen, box);
    size_t hits = 0;
    size_t total = 0;
    for (size_t y = 0; y < image.height(); y += 2){
        for (size_t x = 0; x < image.width(); x += 2){
            hits += test(rgb_of(image.pixel(x, y)));
            total++;
        }
    }
    return total == 0 ? 0 : (double)hits / (double)total;
}

//  A number in "box": dark on a light ground, or light on a dark one.
std::optional<int> read_number_in(Logger& logger, const ImageViewRGB32& screen, const ImageFloatBox& box){
    const ImageViewRGB32 image = extract_box_reference(screen, box);
    const bool light = image_stats(image).average.sum() > 380;
    const int number = light
        ? OCR::read_number_waterfill(logger, image, 0xff000000, 0xff808080)
        : OCR::read_number_waterfill(logger, image, 0xffb0b0b0, 0xffffffff);
    if (number < 0 || number > 999){
        return std::nullopt;
    }
    return number;
}

}


std::string read_town_map_name(const ImageViewRGB32& screen){
    if (!story_reads_text()){
        return UNREAD_LOCATION;
    }
    const ImageRGB32 text = to_blackwhite_rgb32_range(
        extract_box_reference(screen, TOWN_MAP_NAME), true, 0xffb0b0b0, 0xffffffff
    );
    //  Letters are a small part of the bar.
    const double ink = 1 - image_stats(text).average.sum() / (3 * 255);
    if (ink < 0.005 || ink > 0.5){
        return "";
    }
    return normalize_location_name(OCR::tesseract_ocr_read(Language::English, text));
}
bool town_map_showing(const ImageViewRGB32& screen){
    if (MapDetector().detect(screen)){
        return true;
    }
    //  The bar's blue first: reading takes much longer.
    if (!story_reads_text() || share_of(screen, TOWN_MAP_NAME, [](const Rgb& p){ return p.b > p.r + 30 && p.b > 90; }) < 0.5){
        return false;
    }
    const std::string name = read_town_map_name(screen);
    for (const TownMapPlace& place : town_map_places()){
        if (town_map_name_matches(name, place.name)){
            return true;
        }
    }
    return false;
}
void TownMapWatcher::make_overlays(VideoOverlaySet& items) const{
    items.add(COLOR_CYAN, TOWN_MAP_NAME);
}
bool TownMapWatcher::process_frame(const ImageViewRGB32& frame, WallClock){
    return town_map_showing(frame);
}


std::optional<ImageFloatBox> mart_cursor(const ImageViewRGB32& screen){
    const ImageViewRGB32 list = extract_box_reference(screen, MART_LIST);
    const double height = (double)screen.height();
    std::optional<size_t> first;
    size_t last = 0;
    for (size_t y = 0; y < list.height(); y++){
        size_t red = 0;
        size_t total = 0;
        for (size_t x = 0; x < list.width(); x += 2){
            const Rgb p = rgb_of(list.pixel(x, y));
            red += p.r > 150 && p.r > p.g + 40 && p.r > p.b + 40;
            total++;
        }
        if (red * 10 < total * 7){
            continue;
        }
        if (!first){
            first = y;
        }
        last = y;
    }
    //  The frame's top and bottom line, a line of the list apart.
    if (!first || (double)(last - *first) < height * 0.045 || (double)(last - *first) > height * 0.11){
        return std::nullopt;
    }
    //  Both lines end at the frame's left edge: not a bar over the screen.
    const auto of_frame = [](const Rgb& p){ return p.r > 150 && p.r > p.g + 40 && p.r > p.b + 40; };
    if (share_of(screen, {0.20, MART_LIST.y + (double)*first / height, 0.20, 0.004}, of_frame) > 0.30){
        return std::nullopt;
    }
    return ImageFloatBox(
        MART_FRAME_X, MART_LIST.y + (double)*first / height,
        MART_FRAME_WIDTH, (double)(last - *first) / height
    );
}
ImageFloatBox mart_name_box(const ImageFloatBox& cursor){
    //  From behind the item's picture to before its price.
    return {cursor.x + 0.058, cursor.y + cursor.height * 0.15, 0.330, cursor.height * 0.70};
}
void MartListWatcher::make_overlays(VideoOverlaySet& items) const{
    items.add(COLOR_RED, MART_LIST);
}
bool MartListWatcher::process_frame(const ImageViewRGB32& frame, WallClock){
    return mart_cursor(frame).has_value();
}
std::optional<int> read_mart_owned(Logger& logger, const ImageViewRGB32& screen){
    return read_number_in(logger, screen, MART_OWNED);
}
std::optional<int> read_mart_quantity(Logger& logger, const ImageViewRGB32& screen){
    return read_number_in(logger, screen, MART_QUANTITY);
}


bool hidden_move_band_showing(const ImageViewRGB32& screen){
    //  (Not the bright blue of water.)
    const auto of_band = [](const Rgb& p){ return p.r < 90 && p.b < 170 && p.b + 10 >= p.g && p.b + 10 >= p.r; };
    //  Its two ends, where the Pokemon is not, and the picture above and below
    //  it, which stays as it was.
    return
        share_of(screen, {0.00, 0.33, 0.08, 0.34}, of_band) > 0.65 &&
        share_of(screen, {0.92, 0.33, 0.08, 0.34}, of_band) > 0.65 &&
        share_of(screen, {0.00, 0.06, 0.50, 0.12}, of_band) < 0.50 &&
        share_of(screen, {0.00, 0.80, 0.50, 0.12}, of_band) < 0.50;
}
void HiddenMoveBandWatcher::make_overlays(VideoOverlaySet& items) const{
    items.add(COLOR_BLUE, {0.00, 0.33, 0.08, 0.34});
    items.add(COLOR_BLUE, {0.92, 0.33, 0.08, 0.34});
}
bool HiddenMoveBandWatcher::process_frame(const ImageViewRGB32& frame, WallClock){
    m_seen = m_seen || hidden_move_band_showing(frame);
    return false;
}



}
}
}
