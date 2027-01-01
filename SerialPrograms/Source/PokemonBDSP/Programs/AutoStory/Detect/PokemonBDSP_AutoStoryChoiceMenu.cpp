/*  BDSP AutoStory - Choice menu detector
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <cstddef>
#include <vector>
#include "Kernels/Waterfill/Kernels_Waterfill.h"
#include "CommonFramework/GlobalAutoPaths.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "CommonFramework/VideoPipeline/VideoOverlayScopes.h"
#include "CommonTools/ImageMatch/ExactImageMatcher.h"
#include "CommonTools/Images/BinaryImage_FilterRgb32.h"
#include "PokemonBDSP_AutoStoryChoiceMenu.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{


namespace{

//  Where menus are: not over the dialogue's own box at the bottom, whose
//  "more" arrow is another one.
const ImageFloatBox MENU_AREA{0.02, 0.04, 0.95, 0.78};

//  Between two entries: 0.0587 of the height in the list of names of a new
//  game (PokemonBDSP_NameListDetector.cpp, on a console), about 0.061 at a
//  Poke Mart (measured in a video, not on a console).
constexpr double ENTRY_STEP = 0.060;

const ImageMatch::ExactImageMatcher& menu_arrow(){
    static ImageMatch::ExactImageMatcher matcher(RESOURCE_PATH() + "PokemonBDSP/SelectionArrow.png");
    return matcher;
}

bool is_white(uint32_t pixel){
    return ((pixel >> 16) & 0xff) > 215 && ((pixel >> 8) & 0xff) > 215 && (pixel & 0xff) > 215;
}

//  The arrows as PokemonBDSP_SelectionArrow.cpp finds them, which keeps its
//  finder out of its header (as PokemonBDSP_NameListDetector.cpp does).
std::vector<ImagePixelBox> find_menu_arrows(const ImageViewRGB32& image){
    using namespace Kernels::Waterfill;
    PackedBinaryMatrix matrix = compress_rgb32_to_binary_max(image, 200, 200, 200);
    std::vector<ImagePixelBox> ret;
    const size_t scale = image.width() * image.height() / 1000;
    for (const WaterfillObject& object : find_objects_inplace(matrix, scale / 10 + 1)){
        //  Of 1920 x 1080: from 12 x 18 to 45 x 70 pixels.
        if (object.width() > object.height() || object.height() > 3 * object.width()){
            continue;
        }
        if (object.width() * 160 < image.width() || object.height() * 12 > image.height()){
            continue;
        }
        if (menu_arrow().rmsd(extract_box_reference(image, object)) <= 90){
            ret.emplace_back(object.min_x, object.min_y, object.max_x, object.max_y);
        }
    }
    return ret;
}

//  How many rows from "y" the menu's margin, left of the arrow, stays white.
size_t white_rows(const ImageViewRGB32& image, size_t x0, size_t x1, size_t y, int step){
    size_t rows = 0;
    size_t dark = 0;
    for (ptrdiff_t at = (ptrdiff_t)y; at >= 0 && at < (ptrdiff_t)image.height(); at += step){
        size_t white = 0;
        for (size_t x = x0; x < x1; x++){
            white += is_white(image.pixel(x, (size_t)at));
        }
        //  Noise in one row is not the edge.
        dark = white * 10 >= (x1 - x0) * 7 ? 0 : dark + 1;
        if (dark == 3){
            return rows - 2;
        }
        rows++;
    }
    return rows;
}

}


std::optional<ChoiceMenu> read_choice_menu(const ImageViewRGB32& screen){
    if (!screen || screen.height() < 100){
        return std::nullopt;
    }
    const ImageViewRGB32 area = extract_box_reference(screen, MENU_AREA);
    std::optional<ChoiceMenu> found;
    for (const ImagePixelBox& arrow : find_menu_arrows(area)){
        const size_t width = arrow.width();
        const size_t middle = (arrow.min_y + arrow.max_y) / 2;
        //  A strip of the white just left of the arrow.
        const size_t gap = width / 6 + 2;
        const size_t strip = width / 5 + 2;
        if (arrow.min_x < gap + strip){
            continue;
        }
        const size_t x1 = arrow.min_x - gap;
        const size_t up = white_rows(area, x1 - strip, x1, middle, -1);
        const size_t down = white_rows(area, x1 - strip, x1, middle, 1);
        //  A menu has room for its own line, and at least for one more.
        const double height = (double)screen.height();
        if ((double)up < height * 0.02 || (double)down < height * 0.02 || (double)(up + down) < height * 0.08){
            continue;
        }
        if (found){
            return std::nullopt;
        }
        const double y = MENU_AREA.y + (double)middle / height;
        found = ChoiceMenu{
            .selected = (size_t)((double)up / height / ENTRY_STEP),
            .arrow = translate_to_parent(screen, MENU_AREA, arrow),
            .top = y - (double)up / height,
            .bottom = y + (double)down / height,
        };
    }
    return found;
}


ChoiceMenuWatcher::ChoiceMenuWatcher(Color color)
    : VisualInferenceCallback("ChoiceMenuWatcher")
    , m_color(color)
{}
void ChoiceMenuWatcher::make_overlays(VideoOverlaySet& items) const{
    items.add(m_color, MENU_AREA);
}
bool ChoiceMenuWatcher::process_frame(const ImageViewRGB32& frame, WallClock){
    m_frames = read_choice_menu(frame) ? m_frames + 1 : 0;
    return m_frames >= 3;
}



}
}
}
