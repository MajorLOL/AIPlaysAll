/*  Blender Detector
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cmath>
#include <vector>
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "VideoGames/PokemonRSE/PokemonRSE_Settings.h"
#include "PokemonRSE_BlenderDetector.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonRSE{


namespace{


struct Rgb{
    int r;
    int g;
    int b;
};

//  The picture of the game, asked for in pixels of the GBA (240 x 160).
class GamePicture{
public:
    explicit GamePicture(const ImageViewRGB32& frame)
        : m_game(extract_box_reference(frame, GameSettings::instance().GAME_BOX))
        , m_scale_x(static_cast<double>(m_game.width()) / 240)
        , m_scale_y(static_cast<double>(m_game.height()) / 160)
    {}

    bool empty() const{ return m_game.width() < 240 || m_game.height() < 160; }

    Rgb at(double x, double y) const{
        const size_t px = std::min(static_cast<size_t>(std::max(x, 0.) * m_scale_x), m_game.width() - 1);
        const size_t py = std::min(static_cast<size_t>(std::max(y, 0.) * m_scale_y), m_game.height() - 1);
        const uint32_t p = m_game.pixel(px, py);
        return Rgb{
            static_cast<int>((p >> 16) & 0xff),
            static_cast<int>((p >> 8) & 0xff),
            static_cast<int>(p & 0xff),
        };
    }

    //  How much of a box is of one kind: 0 to 1. One sample in each pixel of the GBA.
    template <typename Kind>
    double part(int x, int y, int width, int height, const Kind& kind) const{
        int count = 0;
        for (int row = 0; row < height; row++){
            for (int column = 0; column < width; column++){
                count += kind(at(x + column + 0.5, y + row + 0.5)) ? 1 : 0;
            }
        }
        return static_cast<double>(count) / (width * height);
    }

private:
    ImageViewRGB32 m_game;
    double m_scale_x;
    double m_scale_y;
};


//  A window's paper.
bool is_paper(const Rgb& p){
    const int low = std::min({p.r, p.g, p.b});
    const int high = std::max({p.r, p.g, p.b});
    return low >= 200 && high - low <= 20;
}
//  The light blue of the machine, (180, 197, 230).
bool is_machine_blue(const Rgb& p){
    return p.b >= 180 && p.b - p.r >= 25 && p.b - p.r <= 85 && p.b - p.g >= 12 && p.g - p.r >= 3 && p.r >= 135;
}
//  The dark line along its top, (8, 0, 82).
bool is_machine_line(const Rgb& p){
    return p.r <= 75 && p.g <= 75 && p.b >= 45 && p.b <= 150 && p.b - p.r >= 30 && p.b - p.g >= 30;
}
//  The two middle colors of the arrow, (246, 115, 82) and (255, 172, 123). Its dark edge is left out: the markers have
//  the same red, and they are close when it matters.
bool is_arrow(const Rgb& p){
    return p.r >= 195 && p.g >= 78 && p.g <= 205 && p.r - p.g >= 50 && p.g - p.b >= 8;
}
//  A marker that someone has, (255, 49, 0).
bool is_marker_red(const Rgb& p){
    return p.r >= 200 && p.g <= 95 && p.b <= 95;
}
//  (255, 255, 0)
bool is_yellow(const Rgb& p){
    return p.r >= 190 && p.g >= 190 && p.b <= 130;
}
//  (98, 255, 255) and (0, 189, 255). The blues of the machine have less green.
bool is_cross_blue(const Rgb& p){
    return p.r <= 140 && p.g >= 165 && p.b >= 200 && p.g - p.r >= 85;
}


}   //  namespace



BlenderView read_blender_view(const ImageViewRGB32& frame){
    const GamePicture game(frame);
    if (game.empty()){
        return BlenderView::NONE;
    }

    //  No window covers these: the left and right edge, and the line along the top.
    if (game.part(3, 27, 24, 11, is_machine_blue) < 0.75 || game.part(213, 27, 24, 11, is_machine_blue) < 0.75){
        return BlenderView::NONE;
    }
    bool line = false;
    for (int y = 0; y < 16 && !line; y++){
        line = game.part(8, y, 64, 1, is_machine_line) >= 0.8;
    }
    if (!line){
        return BlenderView::NONE;
    }

    //  The windows of Emerald and those of Ruby and Sapphire differ by a tile or two: what they have in common.
    if (game.part(48, 28, 152, 104, is_paper) >= 0.6){
        return BlenderView::TABLE;
    }
    if (game.part(24, 122, 192, 28, is_paper) < 0.6){
        return BlenderView::MACHINE;
    }
    return game.part(195, 74, 10, 12, is_paper) >= 0.5 ? BlenderView::QUESTION : BlenderView::MESSAGE;
}


double blender_distance(double position, double target){
    double ret = std::fmod(position - target, BLENDER_TURN);
    if (ret >= BLENDER_TURN / 2){
        ret -= BLENDER_TURN;
    }
    if (ret < -BLENDER_TURN / 2){
        ret += BLENDER_TURN;
    }
    return ret;
}
double blender_target(BlenderSide side){
    return side == BlenderSide::TOP_LEFT ? 0x2000 : 0xE000;
}


std::optional<double> read_blender_arrow(const ImageViewRGB32& frame){
    const GamePicture game(frame);
    if (game.empty()){
        return std::nullopt;
    }

    //  Its pixels, two samples in each pixel of the GBA, from the middle of the machine.
    struct Point{
        double x;
        double y;
    };
    std::vector<Point> points;
    points.reserve(1500);
    constexpr double REACH = 56;
    constexpr double STEP = 0.5;
    for (double y = STEP / 2 - REACH; y < REACH; y += STEP){
        for (double x = STEP / 2 - REACH; x < REACH; x += STEP){
            if (x * x + y * y < REACH * REACH && is_arrow(game.at(120 + x, 80 + y))){
                points.emplace_back(Point{x, y});
            }
        }
    }

    //  Its middle: near the middle of the machine first, where there is nothing else, then around what was found.
    struct Middle{
        double x = 0;
        double y = 0;
        size_t count = 0;
    };
    const auto middle_of = [&](double around_x, double around_y, double reach){
        Middle ret;
        for (const Point& p : points){
            const double dx = p.x - around_x;
            const double dy = p.y - around_y;
            if (dx * dx + dy * dy < reach * reach){
                ret.x += p.x;
                ret.y += p.y;
                ret.count++;
            }
        }
        if (ret.count > 0){
            ret.x /= static_cast<double>(ret.count);
            ret.y /= static_cast<double>(ret.count);
        }
        return ret;
    };
    constexpr double HALF_ARROW = 21;
    Middle middle = middle_of(0, 0, 40);
    for (int c = 0; c < 4 && middle.count > 0; c++){
        const Middle next = middle_of(middle.x, middle.y, HALF_ARROW);
        const bool same = std::abs(next.x - middle.x) + std::abs(next.y - middle.y) < 0.05;
        middle = next;
        if (same){
            break;
        }
    }
    //  780 of them, with a sharp picture and with a soft one.
    if (middle.count < 450 || middle.count > 1150){
        return std::nullopt;
    }

    //  Its long axis.
    double xx = 0;
    double yy = 0;
    double xy = 0;
    for (const Point& p : points){
        const double dx = p.x - middle.x;
        const double dy = p.y - middle.y;
        if (dx * dx + dy * dy < HALF_ARROW * HALF_ARROW){
            xx += dx * dx;
            yy += dy * dy;
            xy += dx * dy;
        }
    }
    const double half_difference = std::hypot((xx - yy) / 2, xy);
    const double mean = (xx + yy) / 2;
    if (mean + half_difference < 2 * (mean - half_difference)){
        return std::nullopt;
    }
    const double axis = std::atan2(2 * xy, xx - yy) / 2;
    double dx = std::cos(axis);
    double dy = std::sin(axis);
    //  The tip is on the outside.
    if (dx * middle.x + dy * middle.y < 0){
        dx = -dx;
        dy = -dy;
    }

    //  0 is up, and to the left is more. The game draws with the upper 8 bits only: the arrow is half a step further.
    constexpr double PI = 3.14159265358979323846;
    double position = std::atan2(-dx, -dy) / (2 * PI) * BLENDER_TURN + 128;
    if (position < 0){
        position += BLENDER_TURN;
    }
    return position >= BLENDER_TURN ? position - BLENDER_TURN : position;
}


BlenderMarker read_blender_marker(const ImageViewRGB32& frame, BlenderSide side){
    const GamePicture game(frame);
    BlenderMarker ret;
    if (game.empty()){
        return ret;
    }
    //  The marker is 32 x 32 around (72, 32) or (168, 32); its sign 16 x 16 around the point of the marker, and goes up
    //  12 pixels at most. With room for the shaking.
    const bool left = side == BlenderSide::TOP_LEFT;
    ret.red = game.part(left ? 54 : 150, 14, 36, 34, is_marker_red);
    ret.yellow = game.part(left ? 73 : 149, 21, 18, 30, is_yellow);
    ret.blue = game.part(left ? 73 : 149, 26, 18, 26, is_cross_blue);
    return ret;
}



}
}
}
