/*  Underground Tests
 *
 *  From: AIPlaysAll
 *
 *  All pictures here are drawn, from places and colors that dayfine/GamePilot (MIT) measured on a
 *  real Switch. The walls are its simulated ones, with the same random numbers, and most cases are
 *  those of its own tests.
 *
 */

#include <stddef.h>
#include <stdint.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <vector>
#include "Common/Cpp/Color.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "PokemonBDSP/Inference/Underground/PokemonBDSP_DiglettMeter.h"
#include "PokemonBDSP/Inference/Underground/PokemonBDSP_MiningGrid.h"
#include "PokemonBDSP/Inference/Underground/PokemonBDSP_UndergroundReader.h"
#include "PokemonBDSP_DiglettFarmer.h"
#include "PokemonBDSP_MiningPlay.h"
#include "PokemonBDSP_MiningSolver.h"
#include "PokemonBDSP_UndergroundRoute.h"
#include "PokemonBDSP_Underground_Tests.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{


namespace{


//  A wall with things in it, as GamePilot simulates it.
class SimulatedWall{
public:
    SimulatedWall(uint32_t seed, const std::vector<MiningItem>& items)
        : m_rng((int64_t)seed + 1)
    {
        for (auto& row : m_dirt){
            for (int& dirt : row){
                dirt = 2 + draw() % 3;
            }
        }
        for (MiningItem item : items){
            place(item);
        }
        const int col = 1 + draw() % (MINING_COLS - 3);
        const int row = 1 + draw() % (MINING_ROWS - 2);
        if (m_content[row][col] == NOTHING && m_content[row][col + 1] == NOTHING){
            m_content[row][col] = IRON;
            m_content[row][col + 1] = IRON;
        }
    }

    int integrity() const{ return m_integrity; }
    size_t items() const{ return m_items.size(); }
    bool is_uncovered(size_t item) const{
        return std::all_of(
            m_items[item].tiles.begin(), m_items[item].tiles.end(),
            [&](const MiningTile& tile){ return m_dirt[tile.row][tile.col] == 0; }
        );
    }
    bool has_uncovered(MiningItem kind) const{
        for (size_t c = 0; c < m_items.size(); c++){
            if (m_items[c].kind == kind && is_uncovered(c)){
                return true;
            }
        }
        return false;
    }
    bool finished() const{
        if (m_integrity <= 0){
            return true;
        }
        for (size_t c = 0; c < m_items.size(); c++){
            if (!is_uncovered(c)){
                return false;
            }
        }
        return true;
    }

    MiningCells cells() const{
        MiningCells ret;
        for (int row = 0; row < MINING_ROWS; row++){
            for (int col = 0; col < MINING_COLS; col++){
                const int content = m_content[row][col];
                if (m_dirt[row][col] > 0){
                    ret[row][col] = MiningCell::covered(m_dirt[row][col]);
                }else if (content == IRON){
                    ret[row][col] = MiningCell::iron();
                }else if (content >= 0){
                    ret[row][col] = MiningCell::of_item(content, m_items[(size_t)content].kind);
                }
            }
        }
        return ret;
    }
    //  With all that the wall knows itself.
    MiningView view() const{
        MiningView ret;
        ret.integrity = m_integrity;
        ret.announced_items = (int)m_items.size();
        ret.cells = cells();
        for (size_t c = 0; c < m_items.size(); c++){
            if (is_uncovered(c)){
                ret.uncovered_ids.push_back((int)c);
            }
        }
        return ret;
    }

    void hit(MiningTool tool, int col, int row){
        if (finished()){
            return;
        }
        m_integrity = std::max(0, m_integrity - mining_tool_cost(tool));
        if (m_dirt[row][col] == 0 && m_content[row][col] == IRON){
            return;
        }
        for (const MiningDamage& damage : mining_damage(tool)){
            const int x = col + damage.dx;
            const int y = row + damage.dy;
            if (on_mining_wall(x, y)){
                m_dirt[y][x] = std::max(0, m_dirt[y][x] - damage.dirt);
            }
        }
    }

private:
    int draw(){
        m_rng = (m_rng * 1103515245 + 12345) & 0x7fffffff;
        return (int)((m_rng >> 16) & 0x7fff);
    }
    void place(MiningItem kind){
        const int width = kind == MiningItem::ShardLarge ? 4 : kind == MiningItem::ShardSmall ? 2 : 3;
        for (size_t attempt = 0; attempt < 40; attempt++){
            const int col = draw() % MINING_COLS;
            const int row = draw() % MINING_ROWS;
            std::vector<MiningTile> tiles;
            for (int dy = 0; dy < 2; dy++){
                for (int dx = 0; dx < width; dx++){
                    if (on_mining_wall(col + dx, row + dy) && m_content[row + dy][col + dx] == NOTHING){
                        tiles.push_back(MiningTile{col + dx, row + dy});
                    }
                }
            }
            if (tiles.size() != (size_t)(2 * width)){
                continue;
            }
            for (const MiningTile& tile : tiles){
                m_content[tile.row][tile.col] = (int)m_items.size();
            }
            m_items.push_back(Buried{kind, std::move(tiles)});
            return;
        }
    }

private:
    static constexpr int NOTHING = -1;
    static constexpr int IRON = -2;

    struct Buried{
        MiningItem kind;
        std::vector<MiningTile> tiles;
    };
    using Numbers = std::array<std::array<int, MINING_COLS>, MINING_ROWS>;
    static Numbers filled(int value){
        Numbers ret;
        for (auto& row : ret){
            row.fill(value);
        }
        return ret;
    }

    int64_t m_rng;
    Numbers m_dirt = filled(0);
    Numbers m_content = filled(NOTHING);
    std::vector<Buried> m_items;
    int m_integrity = MINING_INTEGRITY;
};


//  GamePilot's own benchmark: the solver sees everything that is dug out.
void play_with_full_view(SimulatedWall& wall, MiningGoal goal){
    for (size_t c = 0; c < 65 && !wall.finished(); c++){
        const MiningAction action = next_mining_action(goal, wall.view());
        if (action.bail){
            while (!wall.finished()){
                wall.hit(MiningTool::Hammer, 6, 4);
            }
            return;
        }
        wall.hit(action.tool, action.col, action.row);
    }
}

//  What the program does: the size of a shard is not known, the cursor hides 4 tiles, and which
//  tiles are one item has to be worked out.
void play_as_program(SimulatedWall& wall, MiningGoal goal){
    MiningMemory memory(goal, (int)wall.items());
    for (size_t c = 0; c < 65 && !wall.finished(); c++){
        MiningCells cells = wall.cells();
        for (int row = 0; row < MINING_ROWS; row++){
            for (int col = 0; col < MINING_COLS; col++){
                MiningCell& cell = cells[row][col];
                cell.id = 0;
                if (cell.item == MiningItem::ShardLarge){
                    cell.item = MiningItem::ShardSmall;
                }
                const bool hidden = col >= memory.cursor.col && col <= memory.cursor.col + 1
                    && row >= memory.cursor.row - 1 && row <= memory.cursor.row;
                if (hidden){
                    cell = memory.previous ? (*memory.previous)[row][col] : MiningCell::covered(2);
                }
            }
        }
        const MiningView view = memory.make_view(std::move(cells), wall.integrity() <= 0);
        const MiningAction action = memory.decide(view);
        if (action.bail){
            wall.hit(MiningTool::Hammer, memory.cursor.col, memory.cursor.row);
        }else{
            wall.hit(action.tool, action.col, action.row);
        }
        memory.remember(view, action);
    }
}


MiningView flat_view(int dirt, int integrity){
    MiningView ret;
    ret.integrity = integrity;
    for (auto& row : ret.cells){
        row.fill(MiningCell::covered(dirt));
    }
    return ret;
}
bool is_hit(const MiningAction& action, MiningTool tool){
    return !action.bail && action.tool == tool;
}


class Test_MiningSolver : public UnitTest{
public:
    Test_MiningSolver() : UnitTest("BdspUnderground::MiningSolver"){}

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        for (MiningGoal goal : {MiningGoal::Everything, MiningGoal::ShardsOnly}){
            MiningView view = flat_view(2, 30);
            view.cells[5][5] = MiningCell::of_item(1, MiningItem::ShardLarge);
            if (!is_hit(next_mining_action(goal, view), MiningTool::Hammer)){
                return "Thick dirt around a shard: expected the hammer.";
            }
            view.integrity = 3;
            if (!is_hit(next_mining_action(goal, view), MiningTool::Pickaxe)){
                return "Thick dirt around a shard, with the wall almost gone: expected the pickaxe.";
            }
            view = flat_view(1, 30);
            view.cells[5][5] = MiningCell::of_item(1, MiningItem::ShardLarge);
            if (!is_hit(next_mining_action(goal, view), MiningTool::Pickaxe)){
                return "Thin dirt around a shard: expected the pickaxe.";
            }
            if (!is_hit(next_mining_action(goal, flat_view(1, 40)), MiningTool::Pickaxe)){
                return "Looking for items in thin dirt: expected the pickaxe.";
            }
            if (!is_hit(next_mining_action(goal, flat_view(2, 40)), MiningTool::Hammer)){
                return "Looking for items in thicker dirt: expected the hammer.";
            }
        }

        MiningView view = flat_view(2, 30);
        view.cells[0][0] = MiningCell::of_item(2, MiningItem::Other);
        view.cells[1][0] = MiningCell::empty();
        view.cells[0][1] = MiningCell::covered(1);
        MiningAction action = next_mining_action(MiningGoal::ShardsOnly, view);
        if (!is_hit(action, MiningTool::Hammer) || (action.col == 1 && action.row == 0)){
            return "An item that is not asked for: expected to look for others first.";
        }
        view.integrity = 16;
        action = next_mining_action(MiningGoal::ShardsOnly, view);
        if (!is_hit(action, MiningTool::Pickaxe) || action.col != 1 || action.row != 0){
            return "An item that is not asked for, with little left of the wall: expected to dig it out.";
        }
        view.integrity = 30;
        action = next_mining_action(MiningGoal::Everything, view);
        if (!is_hit(action, MiningTool::Pickaxe) || action.col != 1 || action.row != 0){
            return "Everything is asked for: expected to dig the item out at once.";
        }

        //  All items show and none is a shard: finish them, then stop.
        view = flat_view(0, 40);
        for (auto& row : view.cells){
            row.fill(MiningCell::empty());
        }
        view.announced_items = 1;
        view.cells[3][3] = MiningCell::of_item(1, MiningItem::Other);
        view.cells[3][4] = MiningCell::of_item(1, MiningItem::Other);
        view.cells[8][8] = MiningCell::covered(2);
        view.uncovered_ids = {1};
        if (!next_mining_action(MiningGoal::ShardsOnly, view).bail){
            return "Nothing left to dig for: expected to bring the wall down.";
        }
        return true;
    }
};


class Test_MiningWalls : public UnitTest{
public:
    Test_MiningWalls() : UnitTest("BdspUnderground::MiningWalls"){}

    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        const MiningItem OTHER = MiningItem::Other;
        const MiningItem LARGE = MiningItem::ShardLarge;
        const MiningItem SMALL = MiningItem::ShardSmall;

        //  GamePilot asks this much of its solver, of 200 walls each. It only knows the goal of
        //  Mysterious Shards. The rest is what this one reached, with some room.
        struct Case{
            const char* name;
            bool as_program;
            MiningGoal goal;
            uint32_t first_seed;
            std::vector<MiningItem> items;
            MiningItem wanted;
            int needed;
        };
        const std::vector<Case> CASES{
            {"large shard",                     false,  MiningGoal::ShardsOnly,     1, {LARGE, OTHER, OTHER}, LARGE, 184},
            {"small shard",                     false,  MiningGoal::ShardsOnly,   501, {SMALL, OTHER, OTHER}, SMALL, 175},
            {"no shard",                        false,  MiningGoal::ShardsOnly,  1001, {OTHER, OTHER},        OTHER, 180},
            {"large shard, as the program",     true,   MiningGoal::ShardsOnly,     1, {LARGE, OTHER, OTHER}, LARGE, 185},
            {"small shard, as the program",     true,   MiningGoal::ShardsOnly,   501, {SMALL, OTHER, OTHER}, SMALL, 175},
            {"large shard, everything",         true,   MiningGoal::Everything,     1, {LARGE, OTHER, OTHER}, LARGE, 175},
            {"small shard, everything",         true,   MiningGoal::Everything,   501, {SMALL, OTHER, OTHER}, SMALL, 160},
            {"no shard, everything",            true,   MiningGoal::Everything,  1001, {OTHER, OTHER, OTHER}, OTHER, 195},
        };
        const uint32_t WALLS = 200;
        for (const Case& test : CASES){
            int found = 0;
            int items = 0;
            for (uint32_t c = 0; c < WALLS; c++){
                scope.throw_if_cancelled();
                SimulatedWall wall(test.first_seed + c, test.items);
                if (test.as_program){
                    play_as_program(wall, test.goal);
                }else{
                    play_with_full_view(wall, test.goal);
                }
                if (!wall.finished()){
                    return std::string("Walls with ") + test.name + ": number " + std::to_string(c) + " was not finished.";
                }
                found += wall.has_uncovered(test.wanted) ? 1 : 0;
                for (size_t i = 0; i < wall.items(); i++){
                    items += wall.is_uncovered(i) ? 1 : 0;
                }
            }
            logger.log(
                std::string("Walls with ") + test.name + ": dug out in " + std::to_string(found) + " of " +
                std::to_string(WALLS) + " walls, " + std::to_string(items) + " items in all."
            );
            if (found < test.needed){
                return std::string("Walls with ") + test.name + ": only " + std::to_string(found) + " of " +
                    std::to_string(WALLS) + ", expected " + std::to_string(test.needed) + ".";
            }
        }
        return true;
    }
};


class Test_MiningMemory : public UnitTest{
public:
    Test_MiningMemory() : UnitTest("BdspUnderground::MiningMemory"){}

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        //  Two items of the same kind that don't touch, and one with dirt next to it.
        MiningCells cells;
        cells[1][1] = MiningCell::of_item(0, MiningItem::Other);
        cells[1][2] = MiningCell::of_item(0, MiningItem::Other);
        cells[5][5] = MiningCell::of_item(0, MiningItem::Other);
        cells[5][6] = MiningCell::of_item(0, MiningItem::Other);
        cells[5][7] = MiningCell::covered(1);
        if (label_mining_items(cells) != std::vector<int>{1} || cells[1][2].id != 1 || cells[5][6].id != 2){
            return "The items of a wall were not told apart.";
        }

        MiningMemory memory(MiningGoal::Everything, 3);
        MiningCells dirt;
        for (auto& row : dirt){
            row.fill(MiningCell::covered(3));
        }
        const MiningView view = memory.make_view(dirt, false);
        memory.remember(view, MiningAction{false, MiningTool::Hammer, 5, 5});
        if (memory.integrity != 47 || !(memory.cursor == MiningTile{5, 5})){
            return "A hit with the hammer costs 2.";
        }
        const MiningCells& after = *memory.previous;
        if (after[5][5].dirt != 1 || after[5][6].dirt != 1 || after[6][6].dirt != 2 || after[5][7].dirt != 3){
            return "The dirt that the hammer takes away is wrong.";
        }
        memory.remember(view, MiningAction{false, MiningTool::Pickaxe, 5, 5});
        memory.remember(view, MiningAction{false, MiningTool::Pickaxe, 5, 5});
        if (memory.make_view(dirt, false).cells[5][5].type != MiningCell::Type::Empty){
            return "A tile that stays covered after three hits should be left alone.";
        }
        if (memory.make_view(dirt, true).integrity != 0){
            return "The crack over the whole wall means that it is coming down.";
        }
        return true;
    }
};


class Test_Route : public UnitTest{
public:
    Test_Route() : UnitTest("BdspUnderground::Route"){}

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        using Walls = std::vector<MapDirection>;
        for (int c = 0; c < RING_BUCKETS; c++){
            const RingTile bottom = ring_tile_of({RingTunnel::BottomEast, c});
            const RingTile east = ring_tile_of({RingTunnel::EastVertical, c});
            const RingTile top = ring_tile_of({RingTunnel::TopEast, c});
            if (bottom.y != 20 || east.x != 14 || top.y != 1){
                return "Dig spot " + std::to_string(c) + " is not on the track.";
            }
            //  The legs have to end where they should.
            for (const RingTile& from : {RING_SOUTH_DOOR, RING_NORTH_DOOR}){
                for (const RingTile& to : {bottom, east, top}){
                    RingTile at = from;
                    for (const RingLeg& leg : plan_ring_legs(from, to)){
                        at.x += leg.direction == MapDirection::East ? leg.tiles : leg.direction == MapDirection::West ? -leg.tiles : 0;
                        at.y += leg.direction == MapDirection::South ? leg.tiles : leg.direction == MapDirection::North ? -leg.tiles : 0;
                    }
                    if (!(at == to)){
                        return "The way to dig spot " + std::to_string(c) + " ends somewhere else.";
                    }
                }
            }
        }

        RingRoute route = plan_ring_route(RING_SOUTH_DOOR, {{RingTunnel::BottomEast, 2}});
        if (route.stops.size() != 1 || !(route.stops[0].tile == RingTile{5, 20}) || !(route.return_door == RING_SOUTH_DOOR)){
            return "A dig spot in the bottom tunnel: expected to go back to the south doorway.";
        }
        if (route.return_legs.size() != 1 || !route.return_legs[0].to_wall){
            return "The way back should end against a wall.";
        }

        route = plan_ring_route(RING_SOUTH_DOOR, {{RingTunnel::EastVertical, 5}, {RingTunnel::TopEast, 5}});
        if (route.stops.size() != 2 || !(route.return_door == RING_NORTH_DOOR)){
            return "A dig spot in the top tunnel: expected to go on to the north doorway.";
        }
        route = plan_ring_route(RING_NORTH_DOOR, {{RingTunnel::EastVertical, 5}, {RingTunnel::TopEast, 5}});
        if (route.stops.size() != 2 || route.stops[0].tile.y != 1){
            return "From the north doorway the last dig spot comes first.";
        }

        route = plan_ring_route(RING_SOUTH_DOOR, {{RingTunnel::BottomEast, 7}, {RingTunnel::TopEast, 0}});
        if (!(route.stops[0].tile == RingTile{14, 20}) || !route.stops[0].legs.back().to_wall ||
            !(route.stops[1].tile == RingTile{14, 1}) || !route.stops[1].legs.back().to_wall
        ){
            return "The corners should be reached against a wall.";
        }

        if (ring_walls_at({14, 20}) != Walls{MapDirection::East} ||
            ring_walls_at({7, 20}) != Walls{MapDirection::North} ||
            ring_walls_at({14, 22}) != Walls{MapDirection::East, MapDirection::South} ||
            ring_walls_at({14, 1}) != Walls{MapDirection::North, MapDirection::East}
        ){
            return "The walls next to a square are wrong.";
        }

        //  Going south in the east tunnel and then west: on to the wall of the bottom tunnel.
        const RunTiming timing;
        const std::vector<TimedRun> runs = time_ring_legs(
            plan_ring_legs({14, 9}, RING_SOUTH_DOOR), RING_SOUTH_DOOR, timing
        );
        if (runs.size() != 2 ||
            runs[0].hold != timing.run(MapDirection::South, 11) + RUN_TO_WALL_MARGIN ||
            runs[1].hold != timing.run(MapDirection::West, 13) + RUN_TO_WALL_MARGIN
        ){
            return "The time to run back is wrong.";
        }
        return true;
    }
};


class Test_WallLock : public UnitTest{
public:
    Test_WallLock() : UnitTest("BdspUnderground::WallLock"){}

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        //  In the corner the way north is open: the star is on the east wall.
        std::vector<MapDirection> walls = ring_walls_at({14, 20});
        SparkleOffset offset{1, -1, 0.05, -0.15};
        MapDirection wall = wall_of_sparkle(MapDirection::East, walls, offset);
        if (default_wall(MapDirection::East, walls) != MapDirection::East || wall != MapDirection::East){
            return "In the corner: expected the east wall.";
        }
        if (step_to_sparkle(wall, offset) != MapDirection::North){
            return "In the corner: expected to go north along the wall.";
        }

        walls = ring_walls_at({10, 20});
        offset = SparkleOffset{1, 0, 0.06, -0.02};
        wall = wall_of_sparkle(MapDirection::East, walls, offset);
        if (wall != MapDirection::North || step_to_sparkle(wall, offset) != MapDirection::East){
            return "In the bottom tunnel: expected the north wall, and to go east along it.";
        }

        walls = {MapDirection::East, MapDirection::South};
        if (default_wall(MapDirection::North, walls) != MapDirection::East){
            return "In the east tunnel: expected the east wall.";
        }
        if (step_to_sparkle(MapDirection::East, SparkleOffset{1, 0, 0.05, 0})){
            return "Next to the star: expected to stay there.";
        }

        //  Two squares of the screen.
        const Milliseconds hold = time_to_sparkle(MapDirection::East, SparkleOffset{1, -1, 0.05, -0.26});
        if (hold < std::chrono::milliseconds(350) || hold > std::chrono::milliseconds(600)){
            return "Two squares should take about 450 ms, not " + std::to_string(hold.count()) + ".";
        }
        return true;
    }
};



//
//  Drawn pictures
//

void fill_box(ImageRGB32& image, const ImageFloatBox& box, uint32_t color){
    const ImagePixelBox pixels = floatbox_to_pixelbox(image.width(), image.height(), box);
    for (size_t y = pixels.min_y; y < pixels.max_y; y++){
        for (size_t x = pixels.min_x; x < pixels.max_x; x++){
            image.pixel(x, y) = color;
        }
    }
}
//  Two colors by turns, for a surface that is not smooth.
void draw_checks(ImageRGB32& image, const ImageFloatBox& box, uint32_t color0, uint32_t color1){
    const ImagePixelBox pixels = floatbox_to_pixelbox(image.width(), image.height(), box);
    for (size_t y = pixels.min_y; y < pixels.max_y; y++){
        for (size_t x = pixels.min_x; x < pixels.max_x; x++){
            image.pixel(x, y) = (x + y) % 2 == 0 ? color0 : color1;
        }
    }
}
//  Pointed up, down, left and right. The center and half of the size are parts of the picture.
void draw_diamond(ImageRGB32& image, double x, double y, double half_width, double half_height, uint32_t color){
    const double width = (double)image.width();
    const double height = (double)image.height();
    for (size_t row = 0; row < image.height(); row++){
        const double dy = std::abs(((double)row + 0.5) / height - y) / half_height;
        for (size_t col = 0; dy < 1 && col < image.width(); col++){
            const double dx = std::abs(((double)col + 0.5) / width - x) / half_width;
            if (dx + dy < 1){
                image.pixel(col, row) = color;
            }
        }
    }
}
ImageRGB32 plain_image(size_t width, size_t height, uint32_t color){
    ImageRGB32 ret(width, height);
    ret.fill(color);
    return ret;
}

const uint32_t ROCK = combine_rgb(92, 84, 70);


class Test_Map : public UnitTest{
public:
    Test_Map() : UnitTest("BdspUnderground::Map"){}

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        const std::pair<size_t, size_t> SIZES[] = {{1920, 1080}, {1280, 720}};
        for (const auto& size : SIZES){
            ImageRGB32 image = plain_image(size.first, size.second, combine_rgb(90, 150, 90));
            if (!read_underground_map(image).empty()){
                return "Dig spots on an empty map.";
            }
            const uint32_t ORANGE = combine_rgb(248, 170, 40);
            //  Each in the middle of its part of a tunnel, except for the last: that one is on the
            //  line between two parts and has to count once.
            draw_diamond(image, 0.415 + 0.035 * 2.5 / 8, 0.794, 0.0025, 0.005, ORANGE);
            draw_diamond(image, 0.415 + 0.035 * 5.5 / 8, 0.794, 0.0025, 0.005, ORANGE);
            draw_diamond(image, 0.446, 0.785 - 0.085 * 3.5 / 8, 0.0025, 0.005, ORANGE);
            draw_diamond(image, 0.450 - 0.035 * 5.0 / 8, 0.686, 0.0025, 0.005, ORANGE);
            const std::vector<RingTarget> targets = read_underground_map(image);
            if (targets.size() != 4 ||
                !(targets[0] == RingTarget{RingTunnel::BottomEast, 2}) ||
                !(targets[1] == RingTarget{RingTunnel::BottomEast, 5}) ||
                !(targets[2] == RingTarget{RingTunnel::EastVertical, 3}) ||
                targets[3].tunnel != RingTunnel::TopEast || targets[3].bucket < 4 || targets[3].bucket > 5
            ){
                return "Dig spots of the map: " + to_string(targets);
            }
        }
        return true;
    }
};


class Test_WallSparkle : public UnitTest{
public:
    Test_WallSparkle() : UnitTest("BdspUnderground::WallSparkle"){}

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        const uint32_t STAR = combine_rgb(255, 252, 240);
        const std::pair<size_t, size_t> SIZES[] = {{1920, 1080}, {1280, 720}};
        for (const auto& size : SIZES){
            //  A torch on the same wall that was there before, and the ring of the radar.
            ImageRGB32 image = plain_image(size.first, size.second, ROCK);
            draw_diamond(image, 1115 / 1920., 388 / 1080., 8 / 1920., 9 / 1080., STAR);
            const std::vector<WallSparkle> before = find_wall_sparkles(image);
            if (before.size() != 1){
                return "The torch was not seen.";
            }
            fill_box(image, {0.30, 0.70, 0.30, 0.02}, STAR);
            //  On the player: does not count.
            draw_diamond(image, 0.495, 0.514, 8 / 1920., 8 / 1080., STAR);
            if (new_wall_sparkle(before, find_wall_sparkles(image))){
                return "A sparkle where there is none.";
            }

            draw_diamond(image, 1052 / 1920., 103 / 1080., 15 / 1920., 15 / 1080., STAR);
            const std::optional<SparkleOffset> offset = new_wall_sparkle(before, find_wall_sparkles(image));
            if (!offset || offset->dx != 1 || offset->dy != -1 || std::abs(offset->dy_part + 0.385) > 0.01){
                return "The star next to a torch was not found.";
            }

            image = plain_image(size.first, size.second, ROCK);
            draw_diamond(image, 300 / 1920., 520 / 1080., 12 / 1920., 12 / 1080., STAR);
            const std::optional<SparkleOffset> west = new_wall_sparkle({}, find_wall_sparkles(image));
            if (!west || west->dx != -1 || west->dy != 0){
                return "The star on the west wall was not found.";
            }
        }
        return true;
    }
};


class Test_MiningGrid : public UnitTest{
public:
    Test_MiningGrid() : UnitTest("BdspUnderground::MiningGrid"){}

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        //  Measured by GamePilot: the average color, the sum of the standard deviations, and what
        //  the tile is.
        struct Tile{
            const char* name;
            FloatPixel average;
            double stddev;
            MiningCell cell;
        };
        const MiningCell SHARD = MiningCell::of_item(1, MiningItem::ShardSmall);
        const MiningCell OTHER = MiningCell::of_item(2, MiningItem::Other);
        const Tile TILES[] = {
            {"empty",                   {133.5, 100.6,  73.4},   6.9, MiningCell::empty()},
            {"empty, dark",             {103.1,  78.2,  51.9},  28.8, MiningCell::empty()},
            {"empty, bright",           {141.0, 112.0,  80.0},  19.0, MiningCell::empty()},
            {"empty, in the shadow",    {104.0,  80.0,  59.0},  69.0, MiningCell::empty()},
            {"iron",                    { 99.1,  95.7,  88.7},  84.1, MiningCell::iron()},
            {"iron, dark",              { 91.3,  88.6,  79.7},  77.1, MiningCell::iron()},
            {"sand",                    {141.8, 124.9,  85.1},  33.8, MiningCell::covered(1)},
            {"sand, top left",          {116.8, 105.4,  75.7},  51.6, MiningCell::covered(1)},
            {"sand, bottom left",       {110.2, 102.4,  74.4},  63.1, MiningCell::covered(1)},
            {"rock",                    {126.3, 125.8, 119.7},  70.3, MiningCell::covered(2)},
            {"thick rock",              {201.4, 203.2, 196.1}, 119.6, MiningCell::covered(4)},
            {"green item",              { 85.0,  60.3,  32.5},  63.3, OTHER},
            {"red sphere",              {155.0,  75.0,  80.0},  80.0, OTHER},
            {"pink shard",              {195.0,  90.0, 175.0},  70.0, SHARD},
        };
        for (const Tile& tile : TILES){
            if (!(classify_mining_cell(tile.average, tile.stddev) == tile.cell)){
                return std::string("Read wrong: ") + tile.name;
            }
        }
        //  GamePilot's test asks for "covered" here, no matter how thick.
        if (classify_mining_cell({170.0, 167.0, 152.0}, 60).type != MiningCell::Type::Covered){
            return "Read wrong: dusty rock";
        }

        //  A whole wall, each tile in one color.
        const std::vector<std::string> WALL{
            "4411224411224",
            "1.....1112222",
            "1.SS..1112222",
            "1.SS..1112222",
            "1.....11oo222",
            "2222..11oo222",
            "2222##1111222",
            "2222111111222",
            "4441111111244",
            "4441111111244",
        };
        const auto color_of = [&](char tile) -> uint32_t{
            switch (tile){
            case '.':   return combine_rgb(133, 101, 73);
            case '#':   return combine_rgb(99, 96, 89);
            case '1':   return combine_rgb(142, 125, 85);
            case '2':   return combine_rgb(126, 126, 120);
            case '4':   return combine_rgb(201, 203, 196);
            case 'S':   return combine_rgb(195, 90, 175);
            default:    return combine_rgb(85, 60, 32);
            }
        };
        const std::pair<size_t, size_t> SIZES[] = {{1920, 1080}, {1280, 720}};
        for (const auto& size : SIZES){
            ImageRGB32 image = plain_image(size.first, size.second, ROCK);
            fill_box(image, {0.13, 0.0, 0.72, 0.095}, combine_rgb(150, 130, 100));
            fill_box(image, {0.89, 0.42, 0.06, 0.16}, combine_rgb(190, 50, 40));
            fill_box(image, {0.89, 0.70, 0.06, 0.16}, combine_rgb(30, 50, 120));
            if (!is_mining_tool_panel(image) || read_mining_tool(image) != MiningTool::Hammer){
                return "The hammer is chosen.";
            }
            fill_box(image, {0.89, 0.42, 0.06, 0.16}, combine_rgb(100, 25, 20));
            fill_box(image, {0.89, 0.70, 0.06, 0.16}, combine_rgb(60, 100, 230));
            if (!is_mining_tool_panel(image) || read_mining_tool(image) != MiningTool::Pickaxe){
                return "The pickaxe is chosen.";
            }

            for (int row = 0; row < MINING_ROWS; row++){
                for (int col = 0; col < MINING_COLS; col++){
                    fill_box(
                        image,
                        {
                            0.1328 + 0.6156 * col / MINING_COLS, 0.1111 + 0.8444 * row / MINING_ROWS,
                            0.6156 / MINING_COLS, 0.8444 / MINING_ROWS
                        },
                        color_of(WALL[(size_t)row][(size_t)col])
                    );
                }
            }
            if (mining_cells_to_lines(read_mining_cells(image)) != WALL){
                return "The drawn wall was read wrong.";
            }
            if (!MiningWallDetector().detect(image)){
                return "The drawn wall was not seen.";
            }

            //  The cursor on column 2, row 3 hides the shard.
            const MiningCells hidden = read_mining_cells(image, MiningTile{2, 3});
            if (!(hidden[2][2] == MiningCell::covered(2)) || !(hidden[3][3] == MiningCell::covered(2)) ||
                !(hidden[1][2] == MiningCell::empty())
            ){
                return "The tiles below the cursor should be left out.";
            }
            MiningCells previous;
            previous[2][3] = MiningCell::iron();
            if (!(read_mining_cells(image, MiningTile{2, 3}, &previous)[2][3] == MiningCell::iron())){
                return "The tiles below the cursor should be as they were before.";
            }

            //  The crack, from the right side.
            if (read_mining_gauge(image) != MINING_INTEGRITY){
                return "There is no crack yet.";
            }
            fill_box(image, {0.13 + 0.72 * 0.6, 0.02, 0.72 * 0.4, 0.03}, combine_rgb(50, 40, 30));
            const int half = read_mining_gauge(image);
            if (half < 27 || half > 34){
                return "The crack over the last 40% was read as " + std::to_string(half) + " left.";
            }
            fill_box(image, {0.13, 0.02, 0.72, 0.03}, combine_rgb(50, 40, 30));
            if (read_mining_gauge(image) != 0){
                return "The crack is over the whole wall.";
            }
        }

        ImageRGB32 cave = plain_image(1280, 720, ROCK);
        if (is_mining_tool_panel(cave) || MiningWallDetector().detect(cave)){
            return "A wall to dig in where there is none.";
        }
        return true;
    }
};


class Test_Screens : public UnitTest{
public:
    Test_Screens() : UnitTest("BdspUnderground::Screens"){}

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        ImageRGB32 image = plain_image(1920, 1080, ROCK);
        if (UndergroundDetector().detect(image) || DigPromptDetector().detect(image) || read_dug_item(image)){
            return "Something was seen on an empty screen.";
        }
        //  The counter covers 23% of its box with its color.
        fill_box(image, {0.004, 0.330, 0.080, 0.011}, combine_rgb(170, 240, 205));
        if (!UndergroundDetector().detect(image)){
            return "The Diglett counter was not seen.";
        }
        fill_box(image, {0.72, 0.65, 0.10, 0.12}, combine_rgb(250, 250, 250));
        if (!DigPromptDetector().detect(image)){
            return "The question whether to dig was not seen.";
        }

        //  An item on its background. The size is the part of the box that has its color.
        struct Item{
            uint32_t color;
            double share;
            DugItem expected;
        };
        const Item ITEMS[] = {
            {combine_rgb(230,  90, 215), 0.030, DugItem::ShardLarge},
            {combine_rgb(230,  90, 215), 0.017, DugItem::ShardSmall},
            {combine_rgb( 60, 120, 220), 0.060, DugItem::Sphere},
            {combine_rgb(220,  50,  50), 0.060, DugItem::Sphere},
            {combine_rgb( 40, 190,  60), 0.060, DugItem::Sphere},
            {combine_rgb(240, 200,  40), 0.060, DugItem::Box},
            {combine_rgb(110, 100,  95), 0.100, DugItem::Other},
        };
        const uint32_t SAND = combine_rgb(152, 133, 103);
        for (const Item& item : ITEMS){
            ImageRGB32 screen = plain_image(1920, 1080, SAND);
            if (read_dug_item(screen)){
                return "An item where there is only its background.";
            }
            //  The rest of the item, in no color that says anything.
            draw_checks(screen, {0.46, 0.42, 0.08, 0.14}, combine_rgb(90, 80, 70), combine_rgb(180, 170, 160));
            fill_box(screen, {0.47, 0.45, 0.06, 0.18 * item.share * 2}, item.color);
            const std::optional<DugItem> seen = read_dug_item(screen);
            if (seen != item.expected){
                return std::string("Expected ") + to_string(item.expected) + ", but got " +
                    (seen ? to_string(*seen) : "nothing") + ".";
            }
        }
        return true;
    }
};


class Test_Counter : public UnitTest{
public:
    Test_Counter() : UnitTest("BdspUnderground::DiglettCounter"){}

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        const std::pair<const char*, int> TEXTS[] = {
            {"12/40", 12}, {"0/40", 0}, {"39 / 40", 39}, {"40/40", 40}, {"@ 7/40\n", 7}, {"x5/40|5/40", 5},
            {"41/40", -1}, {"312/40", -1}, {"12/400", -1}, {"12/4", -1}, {"/40", -1}, {"", -1}, {"5/40 6/40", -1},
        };
        for (const auto& text : TEXTS){
            const int count = diglett_count_from_text(text.first).value_or(-1);
            if (count != text.second){
                return std::string("\"") + text.first + "\" was read as " + std::to_string(count);
            }
        }
        const std::pair<const char*, int> DIALOGS[] = {
            {"Something pinged in the wall!\n4 confirmed!", 4}, {"2", 2}, {"40 of them", 3}, {"9 items", 3}, {"", 3},
        };
        for (const auto& text : DIALOGS){
            const int count = announced_items_from_text(text.first);
            if (count != text.second){
                return std::string("\"") + text.first + "\" was read as " + std::to_string(count) + " items";
            }
        }

        using Change = DiglettCounter::Change;
        struct Step{
            int read;
            Change change;
            int count;
        };
        const auto check = [](int stop_at, const std::vector<Step>& steps) -> std::string{
            DiglettCounter counter(stop_at);
            for (size_t c = 0; c < steps.size(); c++){
                const Change change = counter.update(steps[c].read);
                if (change != steps[c].change || counter.count() != steps[c].count){
                    return "The counter that stops at " + std::to_string(stop_at) + " is wrong in step " +
                        std::to_string(c) + ": it is at " + std::to_string(counter.count());
                }
            }
            return "";
        };
        std::string error = check(39, {
            {0, Change::None, -1}, {0, Change::None, 0}, {1, Change::Rose, 1}, {4, Change::Rose, 4}, {4, Change::None, 4},
            //  One wrong number does nothing.
            {31, Change::None, 4}, {5, Change::Rose, 5}, {3, Change::None, 5}, {5, Change::None, 5},
            {0, Change::None, 5}, {0, Change::Dropped, 0},
            {30, Change::None, 0}, {33, Change::Rose, 33}, {36, Change::Rose, 36}, {39, Change::Reached, 39},
        });
        if (error.empty()){
            //  A Dugtrio jumps past the number.
            error = check(39, {
                {38, Change::None, -1}, {38, Change::None, 38}, {40, Change::Passed, 40},
            });
        }
        if (error.empty()){
            //  The bonus started, and the counter begins anew.
            error = check(38, {
                {37, Change::None, -1}, {37, Change::None, 37}, {0, Change::None, 37}, {0, Change::Passed, 0},
            });
        }
        if (!error.empty()){
            return error;
        }
        return true;
    }
};


}  //  namespace



void add_tests_Underground(UnitTestDatabase& database){
    database.add<Test_MiningSolver>();
    database.add<Test_MiningWalls>();
    database.add<Test_MiningMemory>();
    database.add<Test_Route>();
    database.add<Test_WallLock>();
    database.add<Test_Map>();
    database.add<Test_WallSparkle>();
    database.add<Test_MiningGrid>();
    database.add<Test_Screens>();
    database.add<Test_Counter>();
}



}
}
}
