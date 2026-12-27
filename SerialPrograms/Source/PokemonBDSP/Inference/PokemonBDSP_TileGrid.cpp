/*  Tile Grid
 *
 *  From: AIPlaysAll
 *
 */

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include "Common/Cpp/PrettyPrint.h"
#include "PokemonBDSP_TileGrid.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{


const double SCREEN_WIDTH = 1920;
const double SCREEN_HEIGHT = 1080;


int TileOffset::ring() const{
    return std::max(std::abs(dx), std::abs(dy));
}
std::string TileOffset::to_string() const{
    std::string str;
    if (dx != 0){
        str += std::to_string(std::abs(dx)) + (dx > 0 ? " right" : " left");
    }
    if (dy != 0){
        str += str.empty() ? "" : ", ";
        str += std::to_string(std::abs(dy)) + (dy > 0 ? " down" : " up");
    }
    return str.empty() ? "here" : str;
}
std::string GrassArea::to_string() const{
    return std::to_string(left) + " left, " + std::to_string(right) + " right, "
        + std::to_string(up) + " up, " + std::to_string(down) + " down";
}


void TileGrid::to_screen(double x, double y, double& screen_x, double& screen_y) const{
    double scale = 1 / (1 - shrink * y);
    screen_x = player_x + x * tile_width * scale;
    screen_y = player_y + y * tile_height * scale;
}
ImageFloatBox TileGrid::box(TileOffset tile) const{
    double x0, y0, x1, y1, unused;
    to_screen(tile.dx - 0.5, tile.dy, x0, unused);
    to_screen(tile.dx + 0.5, tile.dy, x1, unused);
    to_screen(tile.dx, tile.dy - 0.5, unused, y0);
    to_screen(tile.dx, tile.dy + 0.5, unused, y1);
    x0 = std::clamp(x0 / SCREEN_WIDTH, 0., 1.);
    x1 = std::clamp(x1 / SCREEN_WIDTH, 0., 1.);
    y0 = std::clamp(y0 / SCREEN_HEIGHT, 0., 1.);
    y1 = std::clamp(y1 / SCREEN_HEIGHT, 0., 1.);
    return ImageFloatBox(x0, y0, x1 - x0, y1 - y0);
}
std::string TileGrid::to_string() const{
    return tostr_fixed(tile_width, 1) + " x " + tostr_fixed(tile_height, 1) + " pixels"
        + (measured ? "" : " (not measured)");
}


TileSampler::TileSampler(
    const TileGrid& grid,
    int left, int right, int top, int bottom,
    int samples, double lift,
    size_t image_width, size_t image_height
)
    : m_columns((size_t)((right - left + 1) * samples))
    , m_rows((size_t)((bottom - top + 1) * samples))
    , m_image_width(image_width)
    , m_image_height(image_height)
    , m_points(m_columns * m_rows * POINTS)
    , m_outside(m_columns * m_rows)
{
    const double to_image_x = (double)image_width / SCREEN_WIDTH;
    const double to_image_y = (double)image_height / SCREEN_HEIGHT;

    //  The average of a few places inside of each point's own area.
    static const double PLACES[POINTS][2] = {
        {-0.33, -0.25}, {0, -0.25}, {0.33, -0.25},
        {-0.33, +0.25}, {0, +0.25}, {0.33, +0.25},
    };

    size_t index = 0;
    for (size_t r = 0; r < m_rows; r++){
        for (size_t c = 0; c < m_columns; c++){
            for (const auto& place : PLACES){
                double x = left - 0.5 + ((double)c + 0.5 + place[0]) / samples;
                double y = top - 0.5 + ((double)r + 0.5 + place[1]) / samples;
                double screen_x, screen_y;
                grid.to_screen(x, y - lift, screen_x, screen_y);
                double image_x = std::floor(screen_x * to_image_x);
                double image_y = std::floor(screen_y * to_image_y);
                double max_x = (double)image_width - 1;
                double max_y = (double)image_height - 1;
                if (image_x < 0 || image_x > max_x || image_y < 0 || image_y > max_y){
                    m_outside[r * m_columns + c] = 1;
                    image_x = std::clamp(image_x, 0., max_x);
                    image_y = std::clamp(image_y, 0., max_y);
                }
                m_points[index++] = {(uint16_t)image_x, (uint16_t)image_y};
            }
        }
    }
}
void TileSampler::read(
    const ImageViewRGB32& image, std::vector<uint8_t>& luma, std::vector<uint8_t>* white
) const{
    const size_t size = m_columns * m_rows;
    luma.resize(size);
    if (white != nullptr){
        white->resize(size);
    }
    const ImagePoint* point = m_points.data();
    for (size_t c = 0; c < size; c++){
        uint32_t sum = 0;
        uint32_t sum_white = 0;
        for (size_t i = 0; i < POINTS; i++){
            uint32_t pixel = image.pixel(point->x, point->y);
            point++;
            uint32_t r = (pixel >> 16) & 0xff;
            uint32_t g = (pixel >> 8) & 0xff;
            uint32_t b = pixel & 0xff;
            sum += 77 * r + 150 * g + 29 * b;
            sum_white += std::min({r, g, b});
        }
        luma[c] = (uint8_t)(sum / (256 * POINTS));
        if (white != nullptr){
            (*white)[c] = (uint8_t)(sum_white / POINTS);
        }
    }
}


bool covered_by_player(double x, double y){
    //  About 130 x 180 pixels in the screenshots: the head reaches over the two tiles behind.
    return std::abs(x) < 0.65 && -2.15 < y && y < 0.35;
}



//  How well a picture matches itself or another one, from -1 to 1.
class Correlation{
public:
    void add(double x, double y){
        m_count++;
        m_x += x;
        m_y += y;
        m_xx += x * x;
        m_yy += y * y;
        m_xy += x * y;
    }
    size_t count() const{ return m_count; }
    double value() const{
        if (m_count == 0){
            return 0;
        }
        double n = (double)m_count;
        double xx = m_xx - m_x * m_x / n;
        double yy = m_yy - m_y * m_y / n;
        double xy = m_xy - m_x * m_y / n;
        return xx <= 0 || yy <= 0 ? 0 : xy / std::sqrt(xx * yy);
    }

private:
    size_t m_count = 0;
    double m_x = 0;
    double m_y = 0;
    double m_xx = 0;
    double m_yy = 0;
    double m_xy = 0;
};


namespace{

const int GRID_SAMPLES = 16;

//  How well the grass matches the grass one and two tiles further, with the tiles of "grid".
//  Every second tile counts for more: the clumps lean the other way on the tiles in between.
double self_match(
    const ImageViewRGB32& screen, const GrassArea& area, const TileGrid& grid, TileOffset step
){
    TileSampler sampler(
        grid, -area.left, area.right, -area.up, area.down, GRID_SAMPLES, 0,
        screen.width(), screen.height()
    );
    std::vector<uint8_t> luma;
    sampler.read(screen, luma, nullptr);

    const size_t columns = sampler.columns();
    const size_t rows = sampler.rows();
    std::vector<uint8_t> usable(columns * rows);
    for (size_t r = 0; r < rows; r++){
        for (size_t c = 0; c < columns; c++){
            double x = -area.left - 0.5 + ((double)c + 0.5) / GRID_SAMPLES;
            double y = -area.up - 0.5 + ((double)r + 0.5) / GRID_SAMPLES;
            usable[r * columns + c] = !sampler.outside()[r * columns + c] && !covered_by_player(x, y);
        }
    }

    double score = 0;
    for (int tiles = 1; tiles <= 2; tiles++){
        const size_t shift_x = (size_t)(step.dx * tiles * GRID_SAMPLES);
        const size_t shift_y = (size_t)(step.dy * tiles * GRID_SAMPLES);
        Correlation match;
        for (size_t r = 0; r + shift_y < rows; r++){
            for (size_t c = 0; c + shift_x < columns; c++){
                size_t here = r * columns + c;
                size_t there = (r + shift_y) * columns + c + shift_x;
                if (usable[here] && usable[there]){
                    match.add(luma[here], luma[there]);
                }
            }
        }
        score += tiles * match.value();
    }
    return score / 3;
}

struct SizeSearch{
    double size = 0;
    double score = -1;
    //  The best score of a clearly different size.
    double second = -1;
};

template <typename Score>
SizeSearch search_size(double from, double to, double step, Score&& score){
    std::vector<std::pair<double, double>> all;
    SizeSearch best;
    for (double size = from; size <= to; size += step){
        double value = score(size);
        all.emplace_back(size, value);
        if (value > best.score){
            best.score = value;
            best.size = size;
        }
    }
    for (const auto& item : all){
        if (std::abs(item.first - best.size) > 0.08 * best.size){
            best.second = std::max(best.second, item.second);
        }
    }
    return best;
}

}


TileGrid measure_tile_grid(const ImageViewRGB32& screen, const GrassArea& grass){
    const TileGrid usual;
    if (!screen){
        return usual;
    }

    const GrassArea area{
        std::min(grass.left, 4), std::min(grass.right, 4),
        std::min(grass.up, 4), std::min(grass.down, 4)
    };
    const int width = area.left + area.right + 1;
    const int height = area.up + area.down + 1;
    if (width < 4 || height < 4){
        return usual;
    }

    TileGrid grid = usual;
    auto width_score = [&](double size){
        TileGrid tried = grid;
        tried.tile_width = size;
        return self_match(screen, area, tried, {1, 0});
    };
    auto height_score = [&](double size){
        TileGrid tried = grid;
        tried.tile_height = size;
        return self_match(screen, area, tried, {0, 1});
    };

    SizeSearch best_width = search_size(85, 145, 1, width_score);
    grid.tile_width = best_width.size;
    SizeSearch best_height = search_size(58, 96, 1, height_score);
    grid.tile_height = best_height.size;

    const double MIN_SCORE = 0.35;
    const double MIN_LEAD = 0.12;
    if (best_width.score < MIN_SCORE || best_width.score < best_width.second + MIN_LEAD
        || best_height.score < MIN_SCORE || best_height.score < best_height.second + MIN_LEAD
    ){
        return usual;
    }

    //  Once more, closer, now that the other size is known.
    grid.tile_width = search_size(grid.tile_width - 2, grid.tile_width + 2, 0.5, width_score).size;
    grid.tile_height = search_size(grid.tile_height - 2, grid.tile_height + 2, 0.5, height_score).size;
    grid.measured = true;
    return grid;
}


std::optional<TileOffset> measure_walk(
    const ImageViewRGB32& before, const ImageViewRGB32& after,
    const TileGrid& grid
){
    if (!before || !after || before.width() != after.width() || before.height() != after.height()){
        return std::nullopt;
    }

    const int SAMPLES = 8;
    const int LEFT = -8, RIGHT = 8, TOP = -7, BOTTOM = 5;
    const int FURTHEST = 6;
    TileSampler sampler(grid, LEFT, RIGHT, TOP, BOTTOM, SAMPLES, 0, before.width(), before.height());
    std::vector<uint8_t> luma0, luma1;
    sampler.read(before, luma0, nullptr);
    sampler.read(after, luma1, nullptr);

    const int columns = (int)sampler.columns();
    const int rows = (int)sampler.rows();
    std::vector<uint8_t> usable((size_t)columns * rows);
    size_t total = 0;
    for (int r = 0; r < rows; r++){
        for (int c = 0; c < columns; c++){
            double x = LEFT - 0.5 + (c + 0.5) / SAMPLES;
            double y = TOP - 0.5 + (r + 0.5) / SAMPLES;
            size_t index = (size_t)r * columns + c;
            usable[index] = !sampler.outside()[index] && !covered_by_player(x, y);
            total += usable[index];
        }
    }

    double best = -1;
    double second = -1;
    TileOffset walked;
    for (int dy = -FURTHEST; dy <= FURTHEST; dy++){
        for (int dx = -FURTHEST; dx <= FURTHEST; dx++){
            //  What is now at (x, y) was "dx" further to the right and "dy" further down before.
            Correlation match;
            for (int r = std::max(0, -dy * SAMPLES); r < std::min(rows, rows - dy * SAMPLES); r++){
                for (int c = std::max(0, -dx * SAMPLES); c < std::min(columns, columns - dx * SAMPLES); c++){
                    size_t now = (size_t)r * columns + c;
                    size_t then = (size_t)(r + dy * SAMPLES) * columns + c + dx * SAMPLES;
                    if (usable[now] && usable[then]){
                        match.add(luma0[then], luma1[now]);
                    }
                }
            }
            if (match.count() * 4 < total){
                continue;
            }
            double score = match.value();
            if (score > best){
                second = best;
                best = score;
                walked = {dx, dy};
            }else if (score > second){
                second = score;
            }
        }
    }

    const double MIN_SCORE = 0.6;
    const double MIN_LEAD = 0.05;
    if (best < MIN_SCORE || best < second + MIN_LEAD){
        return std::nullopt;
    }
    return walked;
}


}
}
}
