/*  Mission Marker Detector
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <stdint.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <memory>
#include <utility>
#include "Common/Cpp/Color.h"
#include "Kernels/Waterfill/Kernels_Waterfill_Session.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "CommonFramework/VideoPipeline/VideoOverlayScopes.h"
#include "CommonTools/Images/BinaryImage_FilterRgb32.h"
#include "PokemonLA_FlagDetector.h"
#include "PokemonLA_MissionMarkerDetector.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLA{

namespace{


const double PI = 3.14159265358979;

//  Its rings, from the middle, in pixels of a screen 1080 high. The two corners
//  of the diamond are on the lines through the middle: light between them.
struct Ring{
    double radius;
    //  From the line to the right, in steps of 90 degrees.
    double angle;
    bool light;
};
const Ring RINGS[] = {
    {0, 0, true},           //  The dot.
    {5.2, 0, false},
    {5.2, 45, false},
    {8.8, 0, true},
    {8.8, 45, true},
    {14.5, 0, false},       //  The diamond.
    {19.0, 45, true},       //  The disc.
    {21.8, 45, true},
    {26.0, 0, false},       //  The black ring around it.
    {26.0, 22.5, false},
    {26.0, 45, false},
    {26.0, 67.5, false},
};

int light_at(const ImageViewRGB32& image, double x, double y){
    const ptrdiff_t px = (ptrdiff_t)std::lround(x);
    const ptrdiff_t py = (ptrdiff_t)std::lround(y);
    if (px < 0 || py < 0 || px >= (ptrdiff_t)image.width() || py >= (ptrdiff_t)image.height()){
        return -1;
    }
    const uint32_t pixel = image.pixel((size_t)px, (size_t)py);
    return (int)(((pixel >> 16) & 0xff) + ((pixel >> 8) & 0xff) + (pixel & 0xff)) / 3;
}

//  How much of it is as light or as dark as it should be: 0.5 is chance.
double likeness_at(const ImageViewRGB32& image, double x, double y, double scale){
    std::vector<int> light;
    std::vector<int> dark;
    for (const Ring& ring : RINGS){
        for (int side = 0; side < 4; side++){
            const double angle = (ring.angle + side * 90) * PI / 180;
            const int value = light_at(
                image,
                x + std::cos(angle) * ring.radius * scale,
                y + std::sin(angle) * ring.radius * scale
            );
            if (value >= 0){
                (ring.light ? light : dark).push_back(value);
            }
        }
    }
    if (light.size() < 16 || dark.size() < 20){
        return 0;
    }
    std::vector<int> sorted = light;
    std::sort(sorted.begin(), sorted.end());
    const int high = sorted[sorted.size() / 2];
    sorted = dark;
    std::sort(sorted.begin(), sorted.end());
    const int low = sorted[sorted.size() / 2];
    if (high - low < 70){
        return 0;
    }
    const int middle = (high + low) / 2;
    size_t right = 0;
    for (int value : light){
        right += value > middle ? 1 : 0;
    }
    for (int value : dark){
        right += value < middle ? 1 : 0;
    }
    return (double)right / (double)(light.size() + dark.size());
}


}



std::vector<MissionMarker> find_mission_markers(const ImageViewRGB32& screen){
    std::vector<MissionMarker> found;
    if (!screen || screen.height() < 480){
        return found;
    }
    const double scale = (double)screen.height() / 1080;
    //  The disc, some 47 pixels across, is on its own within the black ring.
    const double SIZE = 47 * scale;

    std::vector<PackedBinaryMatrix> matrices = compress_rgb32_to_binary_range(
        screen,
        {
            {combine_rgb(150, 145, 120), 0xffffffff},
            {combine_rgb(190, 185, 160), 0xffffffff},
        }
    );
    std::unique_ptr<Kernels::Waterfill::WaterfillSession> session = Kernels::Waterfill::make_WaterfillSession();
    for (PackedBinaryMatrix& matrix : matrices){
        session->set_source(matrix);
        auto finder = session->make_iterator((size_t)(400 * scale * scale));
        for (Kernels::Waterfill::WaterfillObject object; finder->find_next(object, false);){
            const double width = (double)object.width();
            const double height = (double)object.height();
            if (std::abs(width - SIZE) > SIZE * 0.13 || std::abs(height - SIZE) > SIZE * 0.13){
                continue;
            }
            const double x = ((double)object.min_x + (double)object.max_x) / 2 - 0.5;
            const double y = ((double)object.min_y + (double)object.max_y) / 2 - 0.5;
            MissionMarker best;
            for (int dy = -1; dy <= 1; dy++){
                for (int dx = -1; dx <= 1; dx++){
                    const double likeness = likeness_at(screen, x + dx, y + dy, scale);
                    if (likeness > best.likeness){
                        best.likeness = likeness;
                        best.x = (x + dx) / (double)screen.width();
                        best.y = (y + dy) / (double)screen.height();
                    }
                }
            }
            if (best.likeness < 0.90){
                continue;
            }
            const auto same = std::find_if(found.begin(), found.end(), [&](const MissionMarker& other){
                return std::abs(other.x - best.x) < 0.01 && std::abs(other.y - best.y) < 0.02;
            });
            if (same == found.end()){
                found.push_back(best);
            }else if (same->likeness < best.likeness){
                *same = best;
            }
        }
    }
    std::sort(found.begin(), found.end(), [](const MissionMarker& a, const MissionMarker& b){
        return a.likeness > b.likeness;
    });
    return found;
}

std::vector<MissionMarker> find_mission_marks_on_map(const ImageViewRGB32& map, const ImageFloatBox& box){
    std::vector<MissionMarker> found;
    if (!map || map.height() < 480){
        return found;
    }
    const double scale = (double)map.height() / 1080 * MAP_MARK_SIZE;
    const double reach = 34 * scale;
    const double width = (double)map.width();
    const double height = (double)map.height();
    const ptrdiff_t left = (ptrdiff_t)std::max(box.x * width, reach);
    const ptrdiff_t top = (ptrdiff_t)std::max(box.y * height, reach);
    const ptrdiff_t right = (ptrdiff_t)std::min((box.x + box.width) * width, width - reach);
    const ptrdiff_t bottom = (ptrdiff_t)std::min((box.y + box.height) * height, height - reach);
    for (ptrdiff_t y = top; y < bottom; y++){
        for (ptrdiff_t x = left; x < right; x++){
            //  Most of the map ends here: no dark diamond with a light ring in it.
            const int ring = light_at(map, (double)x + 8.8 * scale, (double)y);
            const int diamond = light_at(map, (double)x + 14.5 * scale, (double)y);
            if (ring < diamond + 60 ||
                light_at(map, (double)x - 8.8 * scale, (double)y) < light_at(map, (double)x - 14.5 * scale, (double)y) + 60 ||
                light_at(map, (double)x, (double)y - 8.8 * scale) < light_at(map, (double)x, (double)y - 14.5 * scale) + 60
            ){
                continue;
            }
            MissionMarker mark;
            mark.likeness = likeness_at(map, (double)x, (double)y, scale);
            if (mark.likeness < 0.86){
                continue;
            }
            int around = 0;
            for (int side = 0; side < 16; side++){
                const double angle = side * PI / 8;
                around += light_at(map, (double)x + std::cos(angle) * reach, (double)y + std::sin(angle) * reach) > 95 ? 1 : 0;
            }
            if (around < 9){
                continue;
            }
            mark.x = ((double)x + 0.5) / width;
            mark.y = ((double)y + 0.5) / height;
            const auto same = std::find_if(found.begin(), found.end(), [&](const MissionMarker& other){
                return std::abs(other.x - mark.x) * width < reach && std::abs(other.y - mark.y) * height < reach;
            });
            if (same == found.end()){
                found.push_back(mark);
            }else if (same->likeness < mark.likeness){
                *same = mark;
            }
        }
    }
    std::sort(found.begin(), found.end(), [](const MissionMarker& a, const MissionMarker& b){
        return a.likeness > b.likeness;
    });
    return found;
}

int read_mission_distance(const ImageViewRGB32& screen, const MissionMarker& marker){
    //  It stands where that of the flag of the player stands, over a mark that
    //  has its middle a little more to the left.
    return read_flag_distance(screen, marker.x + 0.0019, marker.y);
}



MissionMarkerTracker::MissionMarkerTracker()
    : VisualInferenceCallback("MissionMarkerTracker")
{}
void MissionMarkerTracker::make_overlays(VideoOverlaySet& items) const{
    (void)items;
}
bool MissionMarkerTracker::get(Sight& sight, WallClock timestamp) const{
    ReadSpinLock lg(m_lock, PA_CURRENT_FUNCTION);
    if (m_history.empty() || m_history.back().timestamp + std::chrono::milliseconds(500) < timestamp){
        return false;
    }
    sight.x = m_history.back().marker.x;
    sight.y = m_history.back().marker.y;
    sight.distance = -1;

    //  One reading can be wrong: the last one that is near what most of the last
    //  two seconds say.
    std::vector<int> distances;
    for (const Sample& sample : m_history){
        if (sample.distance >= 0){
            distances.push_back(sample.distance);
        }
    }
    if (distances.size() < 3){
        return true;
    }
    std::sort(distances.begin(), distances.end());
    const int median = distances[distances.size() / 2];
    for (auto iter = m_history.rbegin(); iter != m_history.rend(); ++iter){
        if (iter->distance >= 0 && std::abs(iter->distance - median) < 20){
            sight.distance = iter->distance;
            break;
        }
    }
    return true;
}
bool MissionMarkerTracker::process_frame(const ImageViewRGB32& frame, WallClock timestamp){
    const std::vector<MissionMarker> markers = find_mission_markers(frame);
    const int distance = markers.empty() ? -1 : read_mission_distance(frame, markers[0]);

    WriteSpinLock lg(m_lock, PA_CURRENT_FUNCTION);
    while (!m_history.empty() && m_history.front().timestamp + std::chrono::seconds(2) < timestamp){
        m_history.pop_front();
    }
    if (!markers.empty()){
        m_history.push_back(Sample{timestamp, markers[0], distance});
    }
    return false;
}



void draw_mission_marker(ImageRGB32& screen, double x, double y, double size){
    const double scale = (double)screen.height() / 1080 * size;
    const double cx = x * (double)screen.width();
    const double cy = y * (double)screen.height();
    const uint32_t WHITE = (uint32_t)Color(250, 250, 246);
    const uint32_t CREAM = (uint32_t)Color(238, 233, 212);
    const uint32_t NAVY = (uint32_t)Color(26, 42, 66);
    const uint32_t BLACK = (uint32_t)Color(16, 18, 22);
    const int reach = (int)(31 * scale);
    for (int dy = -reach; dy <= reach; dy++){
        for (int dx = -reach; dx <= reach; dx++){
            const double px = cx + dx;
            const double py = cy + dy;
            if (px < 0 || py < 0 || px >= (double)screen.width() || py >= (double)screen.height()){
                continue;
            }
            const double radius = std::hypot((double)dx, (double)dy) / scale;
            const double diamond = (std::abs((double)dx) + std::abs((double)dy)) / scale;
            uint32_t color;
            if (radius > 30){
                continue;
            }else if (radius > 28){
                color = WHITE;
            }else if (radius > 23.5){
                color = BLACK;
            }else if (radius < 3){
                color = WHITE;
            }else if (radius < 7){
                color = NAVY;
            }else if (radius < 10.5){
                color = CREAM;
            }else{
                color = diamond < 20 ? NAVY : CREAM;
            }
            screen.pixel((size_t)px, (size_t)py) = color;
        }
    }
}


}
}
}
