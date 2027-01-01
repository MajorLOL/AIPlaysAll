/*  Region Map Reader
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cmath>
#include <functional>
#include <limits>
#include <queue>
#include <utility>
#include "Common/Cpp/Color.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "VideoGames/PokemonLA/Inference/Objects/PokemonLA_MissionMarkerDetector.h"
#include "PokemonLA_RegionMapReader.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLA{

namespace{


const double DEGREES = 57.29577951308232;

struct Rgb{
    int r = 0;
    int g = 0;
    int b = 0;
    Rgb() = default;
    Rgb(uint32_t pixel)
        : r((int)((pixel >> 16) & 0xff))
        , g((int)((pixel >> 8) & 0xff))
        , b((int)(pixel & 0xff))
    {}
    int light() const{ return (r + g + b) / 3; }
};

//  Every reader here works in the pixels of 1920 x 1080.
class FullHd{
public:
    FullHd(const ImageViewRGB32& screen)
        : m_view(screen)
    {
        if (screen.width() != 1920 || screen.height() != 1080){
            m_scaled = screen.scale_to(1920, 1080);
            m_view = m_scaled;
        }
    }
    Rgb operator()(size_t x, size_t y) const{
        return Rgb(m_view.pixel(x, y));
    }
private:
    ImageRGB32 m_scaled;
    ImageViewRGB32 m_view;
};

//  Connected pixels that are "wanted", within a part of the screen.
struct Blob{
    std::vector<std::pair<int, int>> pixels;
    int min_x = std::numeric_limits<int>::max();
    int min_y = std::numeric_limits<int>::max();
    int max_x = 0;
    int max_y = 0;

    int width() const{ return max_x - min_x + 1; }
    int height() const{ return max_y - min_y + 1; }
};
template <typename Wanted>
std::vector<Blob> find_blobs(
    int left, int top, int right, int bottom, size_t min_area,
    const Wanted& wanted
){
    const int width = right - left;
    const int height = bottom - top;
    std::vector<uint8_t> open((size_t)width * (size_t)height);
    for (int y = 0; y < height; y++){
        for (int x = 0; x < width; x++){
            open[(size_t)(y * width + x)] = wanted(left + x, top + y) ? 1 : 0;
        }
    }
    std::vector<Blob> blobs;
    std::vector<std::pair<int, int>> stack;
    for (int y = 0; y < height; y++){
        for (int x = 0; x < width; x++){
            if (!open[(size_t)(y * width + x)]){
                continue;
            }
            Blob blob;
            open[(size_t)(y * width + x)] = 0;
            stack.emplace_back(x, y);
            while (!stack.empty()){
                const std::pair<int, int> now = stack.back();
                stack.pop_back();
                blob.pixels.emplace_back(left + now.first, top + now.second);
                blob.min_x = std::min(blob.min_x, left + now.first);
                blob.max_x = std::max(blob.max_x, left + now.first);
                blob.min_y = std::min(blob.min_y, top + now.second);
                blob.max_y = std::max(blob.max_y, top + now.second);
                const int DX[] = {1, -1, 0, 0};
                const int DY[] = {0, 0, 1, -1};
                for (int c = 0; c < 4; c++){
                    const int nx = now.first + DX[c];
                    const int ny = now.second + DY[c];
                    if (nx < 0 || ny < 0 || nx >= width || ny >= height || !open[(size_t)(ny * width + nx)]){
                        continue;
                    }
                    open[(size_t)(ny * width + nx)] = 0;
                    stack.emplace_back(nx, ny);
                }
            }
            if (blob.pixels.size() >= min_area){
                blobs.emplace_back(std::move(blob));
            }
        }
    }
    return blobs;
}


//  The arrow, turned to each side: a tip, two ends at the back, and a notch
//  between those. (Measured on the maps of the five regions.)
class ArrowShapes{
public:
    static constexpr size_t COUNT = 120;
    static constexpr int HALF = 26;
    static constexpr int WIDTH = 2 * HALF + 1;

    static const ArrowShapes& instance(){
        static const ArrowShapes shapes;
        return shapes;
    }
    static double direction(size_t index){
        return (double)index * 360. / (double)COUNT;
    }

    //  1: every pixel is the same.
    double likeness(size_t index, const Blob& blob, const MapPoint& middle) const{
        const std::vector<uint8_t>& shape = m_shapes[index];
        size_t both = 0;
        for (const std::pair<int, int>& p : blob.pixels){
            const int x = (int)std::lround(p.first - middle.x) + HALF;
            const int y = (int)std::lround(p.second - middle.y) + HALF;
            if (x >= 0 && y >= 0 && x < WIDTH && y < WIDTH && shape[(size_t)(y * WIDTH + x)]){
                both++;
            }
        }
        return (double)both / (double)(m_areas[index] + blob.pixels.size() - both);
    }

private:
    ArrowShapes(){
        const MapPoint CORNERS[4] = {{19.2, 0}, {-11.8, 12.5}, {-8.9, 0}, {-11.8, -12.5}};
        for (size_t c = 0; c < COUNT; c++){
            const double angle = direction(c) / DEGREES;
            MapPoint corners[4];
            for (size_t i = 0; i < 4; i++){
                corners[i].x = CORNERS[i].x * std::cos(angle) - CORNERS[i].y * std::sin(angle);
                corners[i].y = CORNERS[i].x * std::sin(angle) + CORNERS[i].y * std::cos(angle);
            }
            std::vector<uint8_t> shape((size_t)(WIDTH * WIDTH), 0);
            size_t area = 0;
            for (int y = -HALF; y <= HALF; y++){
                for (int x = -HALF; x <= HALF; x++){
                    bool in = false;
                    for (size_t i = 0; i < 4; i++){
                        const MapPoint& one = corners[i];
                        const MapPoint& two = corners[(i + 1) % 4];
                        if ((one.y > y) != (two.y > y) &&
                            x < (two.x - one.x) * (y - one.y) / (two.y - one.y) + one.x
                        ){
                            in = !in;
                        }
                    }
                    if (in){
                        shape[(size_t)((y + HALF) * WIDTH + x + HALF)] = 1;
                        area++;
                    }
                }
            }
            m_shapes.emplace_back(std::move(shape));
            m_areas.emplace_back(area);
        }
    }

    std::vector<std::vector<uint8_t>> m_shapes;
    std::vector<size_t> m_areas;
};


}



double map_distance(const MapPoint& from, const MapPoint& to){
    return std::hypot(to.x - from.x, to.y - from.y);
}
double map_direction(const MapPoint& from, const MapPoint& to){
    const double degrees = std::atan2(to.y - from.y, to.x - from.x) * DEGREES;
    return degrees < 0 ? degrees + 360 : degrees;
}
double map_turn(double from, double to){
    double turn = std::fmod(to - from, 360);
    if (turn > 180){
        turn -= 360;
    }
    if (turn <= -180){
        turn += 360;
    }
    return turn;
}



//
//  The player.
//

std::optional<MapArrow> read_map_arrow(const ImageViewRGB32& screen){
    if (!screen){
        return std::nullopt;
    }
    const FullHd pixels(screen);
    //  An arrowhead with a notch in its back, some 33 pixels long. The lava of
    //  the Cobalt Coastlands is as red, and the roofs of the village are redder
    //  than they are bright.
    const std::vector<Blob> blobs = find_blobs(60, 60, 1840, 960, 180, [&](int x, int y){
        const Rgb p = pixels((size_t)x, (size_t)y);
        return p.r >= 180 && p.g <= 125 && p.b <= 130 && p.r - p.g >= 92 && p.b >= p.g - 25;
    });

    std::optional<MapArrow> best;
    double best_score = 0.70;
    for (const Blob& blob : blobs){
        if (blob.pixels.size() > 700 || blob.width() > 48 || blob.height() > 48 || blob.width() < 16 || blob.height() < 16){
            continue;
        }
        MapPoint middle;
        for (const std::pair<int, int>& p : blob.pixels){
            middle.x += p.first;
            middle.y += p.second;
        }
        middle.x /= (double)blob.pixels.size();
        middle.y /= (double)blob.pixels.size();
        for (size_t c = 0; c < ArrowShapes::COUNT; c++){
            const double score = ArrowShapes::instance().likeness(c, blob, middle);
            if (score > best_score){
                best_score = score;
                best = MapArrow{middle, ArrowShapes::direction(c)};
            }
        }
    }
    return best;
}



//
//  The ground.
//

RegionGrid::RegionGrid()
    : m_cells(SIZE * SIZE)
{}
bool RegionGrid::square_of(const MapPoint& point, size_t& column, size_t& row){
    const double x = std::floor((point.x - LEFT) / CELL);
    const double y = std::floor((point.y - TOP) / CELL);
    if (x < 0 || y < 0 || x >= (double)SIZE || y >= (double)SIZE){
        return false;
    }
    column = (size_t)x;
    row = (size_t)y;
    return true;
}
MapPoint RegionGrid::middle_of(size_t column, size_t row){
    return MapPoint{LEFT + ((double)column + 0.5) * CELL, TOP + ((double)row + 0.5) * CELL};
}
void RegionGrid::block(const MapPoint& point, double radius){
    for (size_t row = 0; row < SIZE; row++){
        for (size_t column = 0; column < SIZE; column++){
            if (map_distance(middle_of(column, row), point) <= radius){
                Cell& cell = at(column, row);
                cell.blocked = (uint8_t)std::min(cell.blocked + 1, 100);
            }
        }
    }
}
void RegionGrid::remember_blocked(const RegionGrid& older){
    for (size_t c = 0; c < m_cells.size(); c++){
        m_cells[c].blocked = std::max(m_cells[c].blocked, older.m_cells[c].blocked);
    }
}

//  Water: green and blue well above red. Some capture cards show it far greyer, so what
//  counts is how far above, for how light it is. Pale ice has less of it than water.
bool is_water(const Rgb& p){
    if (p.r >= 165){
        return false;
    }
    const int low = std::min(p.g, p.b);
    const int high = std::max(p.g, p.b);
    if (low > p.r + 35 && high - low < 45){
        return true;
    }
    return high >= 95 && high - low < 32 && low >= p.r + 20 && (low - p.r) * 100 > 16 * high;
}

RegionGrid read_region_grid(const ImageViewRGB32& screen){
    RegionGrid grid;
    if (!screen){
        return grid;
    }
    const FullHd pixels(screen);
    const size_t SIZE = RegionGrid::SIZE;
    const size_t CELL = (size_t)RegionGrid::CELL;
    const size_t LEFT = (size_t)RegionGrid::LEFT;
    const size_t TOP = (size_t)RegionGrid::TOP;

    std::vector<float> lines(SIZE * SIZE, 0);
    //  Names and marks lie over the map: what is under them is not known.
    std::vector<uint8_t> covered(SIZE * SIZE, 0);

    const int CONTRAST = 14;
    for (size_t row = 0; row < SIZE; row++){
        for (size_t column = 0; column < SIZE; column++){
            size_t water = 0;
            size_t line = 0;
            size_t cover = 0;
            for (size_t y = TOP + row * CELL; y < TOP + (row + 1) * CELL; y++){
                for (size_t x = LEFT + column * CELL; x < LEFT + (column + 1) * CELL; x++){
                    const Rgb p = pixels(x, y);
                    if (is_water(p)){
                        water++;
                        continue;
                    }
                    const bool dark = p.r < 60 && p.g < 75 && p.b < 100;
                    const bool white = p.r > 238 && p.g > 238 && p.b > 232;
                    const bool ribbon = p.r > 215 && p.g > p.r - 14 && p.b < 190 && p.r - p.b > 45;
                    if (dark || white || ribbon){
                        cover++;
                        continue;
                    }
                    if (p.g > p.r + 12 && p.light() < 120){
                        continue;       //  A tree.
                    }
                    //  A line is darker than what is on both sides of it.
                    const int light = p.light() + CONTRAST;
                    for (size_t d = 2; d <= 3; d++){
                        if ((light < pixels(x - d, y).light() && light < pixels(x + d, y).light()) ||
                            (light < pixels(x, y - d).light() && light < pixels(x, y + d).light())
                        ){
                            line++;
                            break;
                        }
                    }
                }
            }
            const size_t area = CELL * CELL;
            const size_t index = row * SIZE + column;
            grid.at(column, row).ground = water * 2 > area ? MapGround::WATER : MapGround::LAND;
            lines[index] = (float)line / (float)area;
            covered[index] = water * 2 <= area && cover * 7 > area;
        }
    }

    //  A name over a river is no bridge: water on two sides of it is water.
    {
        std::vector<size_t> flooded;
        for (size_t row = 0; row < SIZE; row++){
            for (size_t column = 0; column < SIZE; column++){
                if (!covered[row * SIZE + column]){
                    continue;
                }
                const auto water_that_way = [&](int dx, int dy){
                    int x = (int)column;
                    int y = (int)row;
                    for (int c = 0; c < 9; c++){
                        x += dx;
                        y += dy;
                        if (x < 0 || y < 0 || x >= (int)SIZE || y >= (int)SIZE){
                            return false;
                        }
                        if (grid.at((size_t)x, (size_t)y).ground == MapGround::WATER){
                            return true;
                        }
                        if (!covered[(size_t)y * SIZE + (size_t)x]){
                            return false;
                        }
                    }
                    return false;
                };
                int sides = 0;
                sides += water_that_way(1, 0) ? 1 : 0;
                sides += water_that_way(-1, 0) ? 1 : 0;
                sides += water_that_way(0, 1) ? 1 : 0;
                sides += water_that_way(0, -1) ? 1 : 0;
                if (sides >= 2){
                    flooded.push_back(row * SIZE + column);
                }
            }
        }
        for (size_t index : flooded){
            grid.at(index % SIZE, index / SIZE).ground = MapGround::WATER;
        }
    }

    for (size_t row = 0; row < SIZE; row++){
        for (size_t column = 0; column < SIZE; column++){
            float sum = 0;
            float count = 0;
            for (size_t y = row == 0 ? 0 : row - 1; y <= std::min(row + 1, SIZE - 1); y++){
                for (size_t x = column == 0 ? 0 : column - 1; x <= std::min(column + 1, SIZE - 1); x++){
                    if (covered[y * SIZE + x] || grid.at(x, y).ground == MapGround::WATER){
                        continue;
                    }
                    sum += lines[y * SIZE + x];
                    count += 1;
                }
            }
            RegionGrid::Cell& cell = grid.at(column, row);
            cell.steep = count > 0 ? sum / count : 0.18f;

            if (cell.ground != MapGround::WATER){
                continue;
            }
            double nearest = 9;
            for (int dy = -8; dy <= 8; dy++){
                for (int dx = -8; dx <= 8; dx++){
                    const int x = (int)column + dx;
                    const int y = (int)row + dy;
                    if (x < 0 || y < 0 || x >= (int)SIZE || y >= (int)SIZE ||
                        grid.at((size_t)x, (size_t)y).ground == MapGround::WATER
                    ){
                        continue;
                    }
                    nearest = std::min(nearest, std::hypot((double)dx, (double)dy));
                }
            }
            cell.from_land = (float)nearest;
        }
    }
    return grid;
}



//
//  The way.
//

namespace{

//  What a square costs, or less than 0: nobody goes there.
double cost_of(const RegionGrid& grid, size_t column, size_t row, const RouteRules& rules){
    //  The map fades to paper at its edges: water looks like land there.
    if (column < 6 || row < 10 || column >= RegionGrid::SIZE - 10 || row >= RegionGrid::SIZE - 7){
        return -1;
    }
    const RegionGrid::Cell& cell = grid.at(column, row);
    double cost;
    if (cell.ground == MapGround::WATER){
        if (rules.swim){
            cost = 1.2;
        }else if (cell.from_land <= 1.1f){
            //  A few seconds of swimming.
            cost = 14;
        }else{
            return -1;
        }
    }else{
        const double steep = cell.steep / 0.15;
        cost = 1 + steep * steep * (rules.climb ? 0.4 : 1);
    }
    return cost + 25. * cell.blocked;
}

//  The mean cost of a straight line, or less than 0.
double cost_of_line(const RegionGrid& grid, const MapPoint& from, const MapPoint& to, const RouteRules& rules){
    const double length = map_distance(from, to);
    const size_t steps = (size_t)(length / 4) + 1;
    double sum = 0;
    for (size_t c = 1; c <= steps; c++){
        const double part = (double)c / (double)steps;
        size_t column;
        size_t row;
        if (!RegionGrid::square_of(MapPoint{from.x + (to.x - from.x) * part, from.y + (to.y - from.y) * part}, column, row)){
            return -1;
        }
        const double cost = cost_of(grid, column, row, rules);
        if (cost < 0){
            return -1;
        }
        sum += cost;
    }
    return sum / (double)steps * length;
}

}


std::vector<MapPoint> plan_route(
    const RegionGrid& grid,
    const MapPoint& from, const MapPoint& to,
    const RouteRules& rules
){
    const size_t SIZE = RegionGrid::SIZE;
    size_t from_column, from_row, to_column, to_row;
    if (!RegionGrid::square_of(from, from_column, from_row) || !RegionGrid::square_of(to, to_column, to_row)){
        return {};
    }
    const size_t start = from_row * SIZE + from_column;
    const size_t goal = to_row * SIZE + to_column;

    //  The player stands where he stands, and the mission is where it is, also
    //  when the map looks like water there.
    const auto cost_at = [&](size_t index){
        const double cost = cost_of(grid, index % SIZE, index / SIZE, rules);
        if (cost >= 0){
            return cost;
        }
        const double dx1 = std::abs((double)(index % SIZE) - (double)from_column);
        const double dy1 = std::abs((double)(index / SIZE) - (double)from_row);
        const double dx2 = std::abs((double)(index % SIZE) - (double)to_column);
        const double dy2 = std::abs((double)(index / SIZE) - (double)to_row);
        return std::max(dx1, dy1) <= 2 || std::max(dx2, dy2) <= 2 ? 14. : -1.;
    };

    std::vector<double> best(SIZE * SIZE, std::numeric_limits<double>::max());
    std::vector<size_t> back(SIZE * SIZE, SIZE * SIZE);
    using Entry = std::pair<double, size_t>;
    std::priority_queue<Entry, std::vector<Entry>, std::greater<Entry>> open;
    const auto rest = [&](size_t index){
        return std::hypot(
            (double)(index % SIZE) - (double)to_column,
            (double)(index / SIZE) - (double)to_row
        );
    };
    best[start] = 0;
    open.emplace(rest(start), start);
    while (!open.empty()){
        const Entry entry = open.top();
        open.pop();
        const size_t now = entry.second;
        if (now == goal){
            break;
        }
        if (entry.first > best[now] + rest(now) + 1e-9){
            continue;
        }
        for (int dy = -1; dy <= 1; dy++){
            for (int dx = -1; dx <= 1; dx++){
                const int x = (int)(now % SIZE) + dx;
                const int y = (int)(now / SIZE) + dy;
                if ((dx == 0 && dy == 0) || x < 0 || y < 0 || x >= (int)SIZE || y >= (int)SIZE){
                    continue;
                }
                const size_t next = (size_t)y * SIZE + (size_t)x;
                const double cost = cost_at(next);
                if (cost < 0){
                    continue;
                }
                const double total = best[now] + cost * (dx != 0 && dy != 0 ? 1.4142 : 1);
                if (total < best[next]){
                    best[next] = total;
                    back[next] = now;
                    open.emplace(total + rest(next), next);
                }
            }
        }
    }
    if (start != goal && back[goal] == SIZE * SIZE){
        return {};
    }

    std::vector<MapPoint> steps;
    steps.push_back(to);
    for (size_t now = goal; now != start; now = back[now]){
        if (now != goal){
            steps.push_back(RegionGrid::middle_of(now % SIZE, now / SIZE));
        }
    }
    std::reverse(steps.begin(), steps.end());

    //  Straight on for as long as that is not much worse.
    std::vector<MapPoint> corners;
    MapPoint here = from;
    size_t next = 0;
    while (next < steps.size()){
        size_t farthest = next;
        double along = 0;
        MapPoint previous = here;
        for (size_t c = next; c < steps.size() && c < next + 40; c++){
            const double piece = cost_of_line(grid, previous, steps[c], rules);
            along += piece < 0 ? 14 * map_distance(previous, steps[c]) : piece;
            previous = steps[c];
            const double straight = cost_of_line(grid, here, steps[c], rules);
            if (straight >= 0 && straight <= along * 1.08 + 4){
                farthest = c;
            }
        }
        here = steps[farthest];
        corners.push_back(here);
        next = farthest + 1;
    }
    return corners;
}

double route_length(const MapPoint& from, const std::vector<MapPoint>& route){
    double length = 0;
    MapPoint here = from;
    for (const MapPoint& corner : route){
        length += map_distance(here, corner);
        here = corner;
    }
    return length;
}
double route_water(const RegionGrid& grid, const MapPoint& from, const std::vector<MapPoint>& route){
    double water = 0;
    MapPoint here = from;
    for (const MapPoint& corner : route){
        const double length = map_distance(here, corner);
        const size_t steps = (size_t)(length / 2) + 1;
        for (size_t c = 1; c <= steps; c++){
            const double part = (double)c / (double)steps;
            size_t column;
            size_t row;
            if (RegionGrid::square_of(MapPoint{here.x + (corner.x - here.x) * part, here.y + (corner.y - here.y) * part}, column, row) &&
                grid.at(column, row).ground == MapGround::WATER
            ){
                water += length / (double)steps;
            }
        }
        here = corner;
    }
    return water;
}


void draw_route(
    ImageRGB32& screen, const RegionGrid& grid,
    const MapPoint& from, const std::vector<MapPoint>& route
){
    if (screen.width() != 1920 || screen.height() != 1080){
        return;
    }
    for (size_t row = 0; row < RegionGrid::SIZE; row++){
        for (size_t column = 0; column < RegionGrid::SIZE; column++){
            const RegionGrid::Cell& cell = grid.at(column, row);
            const MapPoint middle = RegionGrid::middle_of(column, row);
            uint32_t color = 0;
            if (cell.blocked > 0){
                color = (uint32_t)Color(255, 0, 0);
            }else if (cell.ground == MapGround::WATER){
                color = (uint32_t)Color(0, 0, 255);
            }else if (cell.steep >= 0.28f){
                color = (uint32_t)Color(160, 0, 160);
            }else{
                continue;
            }
            for (size_t y = 0; y < 3; y++){
                for (size_t x = 0; x < 3; x++){
                    screen.pixel((size_t)middle.x - 1 + x, (size_t)middle.y - 1 + y) = color;
                }
            }
        }
    }
    MapPoint here = from;
    for (const MapPoint& corner : route){
        const size_t steps = (size_t)map_distance(here, corner) + 1;
        for (size_t c = 0; c <= steps; c++){
            const double part = (double)c / (double)steps;
            const size_t px = (size_t)(here.x + (corner.x - here.x) * part);
            const size_t py = (size_t)(here.y + (corner.y - here.y) * part);
            const size_t size = c == steps ? 5 : 2;
            for (size_t y = py - size; y <= py + size; y++){
                for (size_t x = px - size; x <= px + size; x++){
                    if (x < screen.width() && y < screen.height()){
                        screen.pixel(x, y) = (uint32_t)Color(255, 0, 255);
                    }
                }
            }
        }
        here = corner;
    }
}



std::optional<MapPoint> read_map_mission(const ImageViewRGB32& screen){
    //  Between the title, the buttons and the panel.
    const std::vector<MissionMarker> marks = find_mission_marks_on_map(screen, {0.24, 0.035, 0.52, 0.88});
    if (marks.empty()){
        return std::nullopt;
    }
    return MapPoint{marks[0].x * 1920, marks[0].y * 1080};
}


}
}
}
