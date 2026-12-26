/*  PokemonLZA - Mission marker reader
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 */

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <iterator>
#include <numbers>
#include <vector>
#include "Common/Cpp/Color.h"
#include "PokemonLZA_MissionMarkerReader.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{


namespace{

//  All places are in pixels of a 1080p screen.
constexpr int WIDTH = 1920;
constexpr int HEIGHT = 1080;

//  The marker moves on this ellipse when its place is out of the picture.
constexpr double MIDDLE_X = 960;
constexpr double MIDDLE_Y = 540;
constexpr double EDGE_X = 900;
constexpr double EDGE_Y = 500;

//  `down`: from the middle of the marker.
bool is_orange(Color color, int){
    const int r = color.red();
    const int g = color.green();
    const int b = color.blue();
    //  Mostly the hue: how bright it is differs from card to card.
    return r > 205 && g > 148 && g < 228 && b < 105 && r - b > 140 && r - g > 25 && r - g < 95;
}

//  A mission of Mega Dimension: purple at the top, blue at the bottom. Its blue is 255,
//  and down to 200 on a dark card, which makes the rest darker by as much.
bool is_hyperspace(Color color, int down){
    const double light = std::clamp(color.blue() / 255.0, 0.78, 1.0);
    const double r = color.red() / light - (160 - 4.2 * down);
    const double g = color.green() / light - (164 + 0.85 * down);
    const double b = color.blue() / light - 255;
    return color.blue() > color.green() + 40 && r * r + g * g + b * b < 40 * 40;
}

bool is_white(Color color, int){
    return std::min({color.red(), color.green(), color.blue()}) > 185;
}

bool in_hexagon(int x, int y, int half_width, int half_height){
    x = std::abs(x);
    y = std::abs(y);
    //  A point at the top and at the bottom, straight sides.
    return x <= half_width && y * half_width <= half_height * half_width - x * half_height / 2;
}

bool in_diamond(int x, int y, int half){
    return std::abs(x) + std::abs(y) <= half;
}

struct Point{
    int x;
    int y;
};

struct MarkerPoints{
    std::vector<Point> inside;
    std::vector<Point> white;
    std::vector<Point> around;

    //  A diamond, or else a hexagon.
    explicit MarkerPoints(bool diamond){
        const auto fits = [diamond](int x, int y, int hexagon, int half){
            return diamond ? in_diamond(x, y, half) : in_hexagon(x, y, hexagon, hexagon + 2);
        };
        for (int y = -24; y <= 24; y++){
            for (int x = -22; x <= 22; x++){
                const bool flag = x >= 8 && y <= 5;
                const bool bang = x >= -3 && x <= 3 && ((y >= -11 && y <= 3) || (y >= 6 && y <= 11));
                const bool near_bang = x >= -5 && x <= 5 && y >= -13 && y <= 13;
                if (bang){
                    white.push_back({x, y});
                }else if (!near_bang && !flag && fits(x, y, 16, 17)){
                    inside.push_back({x, y});
                }
                if (!flag && !fits(x, y, 20, 23) && fits(x, y, 22, 25)){
                    around.push_back({x, y});
                }
            }
        }
    }
};

//  0 = not a marker.
double score(const ImageViewRGB32& screen, double scale, int x, int y, bool diamond){
    static const MarkerPoints HEXAGON(false);
    static const MarkerPoints DIAMOND(true);
    const MarkerPoints& points = diamond ? DIAMOND : HEXAGON;
    const auto matches_marker = diamond ? is_hyperspace : is_orange;
    const auto share = [&](const std::vector<Point>& of, bool (*matches)(Color, int)){
        size_t count = 0;
        for (const Point& point : of){
            const int column = std::clamp((int)((x + point.x + 0.5) * scale), 0, (int)screen.width() - 1);
            const int row = std::clamp((int)((y + point.y + 0.5) * scale), 0, (int)screen.height() - 1);
            count += matches(Color(screen.pixel((size_t)column, (size_t)row)), point.y);
        }
        return (double)count / (double)of.size();
    };
    const double inside = share(points.inside, matches_marker);
    if (inside < 0.80){
        return 0;
    }
    const double white = share(points.white, is_white);
    if (white < 0.27){
        return 0;
    }
    const double around = share(points.around, matches_marker);
    return around < 0.20 ? inside + white - around : 0;
}

//  Where on the ellipse against how far to turn, from pictures of the game:
//  0 = level with the middle, below positive.
struct EdgeTurn{
    double at;
    double turn;
};
constexpr EdgeTurn EDGE_TURNS[] = {
    {-90, 20}, {-29, 34}, {-18, 42}, {-11, 57}, {3, 99}, {6, 106}, {30, 146}, {90, 180},
};

double edge_turn(double x, double y){
    const double at = std::atan2((y - MIDDLE_Y) / EDGE_Y, std::abs(x - MIDDLE_X) / EDGE_X) * 180 / std::numbers::pi;
    double turn = EDGE_TURNS[0].turn;
    for (size_t c = 1; c < std::size(EDGE_TURNS); c++){
        const EdgeTurn& from = EDGE_TURNS[c - 1];
        const EdgeTurn& to = EDGE_TURNS[c];
        if (at >= from.at){
            turn = from.turn + (std::min(at, to.at) - from.at) / (to.at - from.at) * (to.turn - from.turn);
        }
    }
    return x < MIDDLE_X ? -turn : turn;
}

} // namespace


std::optional<MissionMarker> read_mission_marker(const ImageViewRGB32& screen, bool with_minimap){
    if (!screen || screen.height() < 700){
        return std::nullopt;
    }
    const double scale = (double)screen.height() / HEIGHT;
    const auto matches_at = [&](bool (*matches)(Color, int), int x, int y, int right, int down){
        const size_t column = std::min((size_t)((x + right) * scale), screen.width() - 1);
        const size_t row = std::min((size_t)((y + down) * scale), screen.height() - 1);
        return matches(Color(screen.pixel(column, row)), down);
    };

    double best = 0;
    bool hyperspace = false;
    double sum_x = 0;
    double sum_y = 0;
    double count = 0;
    for (int y = 24; y < HEIGHT - 24; y += 3){
        for (int x = 24; x < WIDTH - 24; x += 3){
            //  Both sides of the "!", below the flag: most of the screen ends here.
            const auto seems = [&](bool (*matches)(Color, int), int side){
                return matches_at(matches, x, y, -side, 0) && matches_at(matches, x, y, side, 6)
                    && matches_at(matches, x, y, -side, 6) && matches_at(matches, x, y, 0, 15);
            };
            const bool diamond = seems(is_hyperspace, 9);
            if (!diamond && !seems(is_orange, 10)){
                continue;
            }
            if (with_minimap && std::hypot(x - 180, y - 180) < 170){
                continue;
            }
            //  Orange on all sides: a banner, which would take a second to search.
            const auto matches = diamond ? is_hyperspace : is_orange;
            if (matches_at(matches, x, y, -27, 0) && matches_at(matches, x, y, 27, 12) && matches_at(matches, x, y, 0, 28)){
                continue;
            }
            for (int down = -1; down <= 1; down++){
                for (int right = -1; right <= 1; right++){
                    const double here = score(screen, scale, x + right, y + down, diamond);
                    if (here > best + 0.02){
                        best = here;
                        hyperspace = diamond;
                        sum_x = sum_y = count = 0;
                    }
                    if (here > 0 && here > best - 0.02){
                        sum_x += x + right;
                        sum_y += y + down;
                        count++;
                    }
                }
            }
        }
    }
    if (best <= 0 || count <= 0){
        return std::nullopt;
    }

    MissionMarker marker;
    marker.hyperspace = hyperspace;
    marker.x = sum_x / count;
    marker.y = sum_y / count;
    marker.at_edge = std::hypot((marker.x - MIDDLE_X) / EDGE_X, (marker.y - MIDDLE_Y) / EDGE_Y) > 0.975;
    marker.turn = marker.at_edge
        ? edge_turn(marker.x, marker.y)
        : std::atan((marker.x - MIDDLE_X) / 1306) * 180 / std::numbers::pi;
    return marker;
}



} // namespace PokemonLZA
} // namespace NintendoSwitch
} // namespace PokemonAutomation
