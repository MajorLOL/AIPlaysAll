/*  Radar Patches Tests
 *
 *  From: AIPlaysAll
 *
 *  All pictures here are drawn: tall grass on the grid that was measured on real screenshots, seen
 *  by a tilted camera, with noise, changes of brightness and things that move but are no patch.
 *  Nobody had a picture of shaking grass in the real game, so how it moves is made up as well.
 *
 */

#include <algorithm>
#include <array>
#include <cmath>
#include <random>
#include <string>
#include <vector>
#include "Common/Cpp/PrettyPrint.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "PokemonBDSP_RadarPatches.h"
#include "PokemonBDSP_RadarPatches_Tests.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{


namespace{


//  The same numbers on every computer: the distributions of the standard library are not.
class Dice{
public:
    explicit Dice(uint32_t seed) : m_engine(seed) {}
    double real(double from, double to){
        return from + (to - from) * ((double)m_engine() / 4294967296.0);
    }
    int integer(int from, int to){
        return from + (int)(m_engine() % (uint32_t)(to - from + 1));
    }
    bool chance(double chance){
        return real(0, 1) < chance;
    }

private:
    std::mt19937 m_engine;
};


struct Rgb{
    float r;
    float g;
    float b;
};

struct ShakingTile{
    TileOffset tile;
    double sway = 0.12;         //  In tiles, at the tip of a blade.
    double start = 0.4;
    double duration = 1.0;
    double frequency = 5;
    bool sparkle = false;
};

//  Something that moves and is no patch.
struct Distractors{
    double noise = 3;           //  Standard deviation in levels.
    double flicker = 0;         //  How much the whole picture changes in brightness.
    bool cloud = false;         //  The shadow of a cloud drifts over.
    bool walker = false;        //  Someone walks through the grass.
    bool flowers = false;       //  Flowers in the grass that sway all the time.
    bool rain = false;
    bool idle = true;           //  The player moves a little.
};


//  The ground around the player, drawn as if seen from straight above.
class DrawnGround{
public:
    static constexpr int REACH = 14;
    static constexpr int SCALE = 32;    //  Pixels per tile.
    static constexpr int SIDE = (2 * REACH + 1) * SCALE;

    DrawnGround(Dice& dice, const GrassArea& grass)
        : m_grass(grass)
        , m_pixels((size_t)SIDE * SIDE)
    {
        //  Two kinds of clumps that take turns, like in the game.
        for (auto& clump : m_clumps){
            for (int c = 0; c < 16; c++){
                clump.emplace_back(Blade{
                    dice.real(-0.45, 0.45), -0.42 + 0.055 * c,
                    dice.real(0.35, 0.65), dice.real(-0.22, 0.22),
                    dice.real(0.06, 0.10), (float)dice.real(0.75, 1.25), dice.real(0, 6.28)
                });
            }
        }
        m_soil = {(float)dice.real(35, 70), (float)dice.real(85, 125), (float)dice.real(60, 95)};
        m_blade = {(float)dice.real(20, 60), (float)dice.real(140, 185), (float)dice.real(50, 85)};

        //  Outside of the grass: trees, paths and rocks of all sizes.
        std::vector<float> rough((size_t)(SIDE / 8) * (SIDE / 8));
        for (float& value : rough){
            value = (float)dice.real(0.6, 1.3);
        }
        std::array<Rgb, 36> kinds;
        for (Rgb& kind : kinds){
            kind = {(float)dice.real(40, 200), (float)dice.real(60, 200), (float)dice.real(30, 180)};
        }
        std::vector<uint8_t> blocks((size_t)(2 * REACH + 1) * (2 * REACH + 1));
        for (uint8_t& block : blocks){
            block = (uint8_t)dice.integer(0, 35);
        }
        for (int y = 0; y < SIDE; y++){
            for (int x = 0; x < SIDE; x++){
                Rgb& pixel = m_pixels[(size_t)y * SIDE + x];
                const int column = x / SCALE - REACH;
                const int row = y / SCALE - REACH;
                if (m_grass.contains(column, row)){
                    pixel = m_soil;
                }else{
                    const Rgb& kind = kinds[blocks[(size_t)(y / SCALE / 2) * (2 * REACH + 1) + x / SCALE / 2]];
                    const float light = rough[(size_t)(y / 8) * (SIDE / 8) + x / 8];
                    pixel = {kind.r * light, kind.g * light, kind.b * light};
                }
            }
        }
        for (int row = -REACH + 1; row < REACH; row++){
            for (int column = -REACH + 1; column < REACH; column++){
                draw_clump(m_pixels, Area{0, 0, SIDE, SIDE}, column, row, 0, 0);
            }
        }
    }

    const std::vector<Rgb>& at_rest() const{ return m_pixels; }

    static size_t index(double x, double y){
        int column = std::clamp((int)((x + REACH + 0.5) * SCALE), 0, SIDE - 1);
        int row = std::clamp((int)((y + REACH + 0.5) * SCALE), 0, SIDE - 1);
        return (size_t)row * SIDE + column;
    }

    //  Draw a tile again while it sways, and what is around it. An "amount" of 0 puts it back.
    void sway(std::vector<Rgb>& pixels, TileOffset tile, double amount, double angle) const{
        const Area area{
            (tile.dx - 1 + REACH) * SCALE, (tile.dy - 1 + REACH) * SCALE,
            (tile.dx + 2 + REACH) * SCALE, (tile.dy + 2 + REACH) * SCALE
        };
        for (int row = area.top; row < area.bottom; row++){
            const auto line = m_pixels.begin() + (ptrdiff_t)row * SIDE;
            std::copy(line + area.left, line + area.right, pixels.begin() + (ptrdiff_t)row * SIDE + area.left);
        }
        if (amount == 0){
            return;
        }
        for (int row = area.top; row < area.bottom; row++){
            for (int column = area.left; column < area.right; column++){
                if (m_grass.contains(column / SCALE - REACH, row / SCALE - REACH)){
                    pixels[(size_t)row * SIDE + column] = m_soil;
                }
            }
        }
        for (int row = tile.dy - 1; row <= tile.dy + 3; row++){
            for (int column = tile.dx - 2; column <= tile.dx + 2; column++){
                const bool this_one = row == tile.dy && column == tile.dx;
                draw_clump(pixels, area, column, row, this_one ? amount : 0, angle);
            }
        }
    }

private:
    struct Area{
        int left;
        int top;
        int right;
        int bottom;
    };
    struct Blade{
        double x;           //  The foot.
        double y;
        double height;
        double lean;
        double width;
        float light;
        double phase;
    };

    void draw_clump(
        std::vector<Rgb>& pixels, const Area& area, int column, int row, double sway, double angle
    ) const{
        if (!m_grass.contains(column, row)){
            return;
        }
        const std::vector<Blade>& clump = m_clumps[(size_t)((column + row) & 1)];
        for (const Blade& blade : clump){
            const int length = std::max((int)(blade.height * SCALE), 1);
            const double tip = blade.lean + sway * std::sin(angle + blade.phase);
            for (int step = 0; step < length; step++){
                const double part = (double)step / length;
                const double x = column + blade.x + tip * part * part;
                const double y = row + blade.y + 0.3 - part * blade.height;
                const double half = blade.width * (1 - part) / 2;
                const float light = blade.light * (float)(0.6 + 0.6 * part);
                const int from = std::max((int)((x - half + REACH + 0.5) * SCALE), area.left);
                const int to = std::min((int)((x + half + REACH + 0.5) * SCALE), area.right - 1);
                const int line = (int)((y + REACH + 0.5) * SCALE);
                if (line < area.top || line >= area.bottom){
                    continue;
                }
                for (int c = from; c <= to; c++){
                    pixels[(size_t)line * SIDE + c] = {m_blade.r * light, m_blade.g * light, m_blade.b * light};
                }
            }
        }
    }

private:
    const GrassArea m_grass;
    std::array<std::vector<Blade>, 2> m_clumps;
    Rgb m_soil;
    Rgb m_blade;
    std::vector<Rgb> m_pixels;
};


//  Films the ground with the tilted camera of the game.
class DrawnCamera{
public:
    static constexpr int WIDTH = 480;
    static constexpr int HEIGHT = 270;

    DrawnCamera(const TileGrid& grid, Dice& dice)
        : m_grid(grid)
        , m_ground((size_t)WIDTH * HEIGHT)
        , m_noise(4096)
    {
        m_grass_only = {
            std::max((int)((grid.player_x - 6.0 * grid.tile_width) / 4), 0),
            std::max((int)((grid.player_y - 5.2 * grid.tile_height) / 4), 0),
            std::min((int)((grid.player_x + 6.0 * grid.tile_width) / 4), WIDTH),
            std::min((int)((grid.player_y + 5.6 * grid.tile_height) / 4), HEIGHT),
        };
        for (int y = 0; y < HEIGHT; y++){
            //  The other way around from TileGrid::to_screen().
            const double down = ((y + 0.5) * 4 - grid.player_y) / grid.tile_height;
            const double ground_y = down / (1 + grid.shrink * down);
            const double scale = 1 / (1 - grid.shrink * ground_y);
            for (int x = 0; x < WIDTH; x++){
                const double ground_x = ((x + 0.5) * 4 - grid.player_x) / (grid.tile_width * scale);
                m_ground[(size_t)y * WIDTH + x] = {(float)ground_x, (float)ground_y};
            }
        }
        for (float& value : m_noise){
            value = (float)(dice.real(-1, 1) + dice.real(-1, 1) + dice.real(-1, 1));
        }
    }

    //  "walked" is how far the player has gone since the ground was drawn.
    //  "grass_only" leaves out what the reader of the patches doesn't look at, which is faster.
    ImageRGB32 picture(
        Dice& dice, const std::vector<Rgb>& ground, TileOffset walked,
        double seconds, const Distractors& distractors, double light,
        const std::vector<ShakingTile>& shaking, bool grass_only = false
    ) const{
        ImageRGB32 image(WIDTH, HEIGHT);
        const Area area = grass_only ? m_grass_only : Area{0, 0, WIDTH, HEIGHT};
        if (grass_only){
            image.fill(0xff808080);
        }
        size_t noise = (size_t)dice.integer(0, 4095);
        const double cloud_edge = -9 + 3.5 * seconds;
        const double walker_x = -6 + 3.8 * seconds;
        for (int y = area.top; y < area.bottom; y++){
            for (int x = area.left; x < area.right; x++){
                const Point& point = m_ground[(size_t)y * WIDTH + x];
                Rgb pixel = ground[DrawnGround::index(point.x + (float)walked.dx, point.y + (float)walked.dy)];
                double shade = light;
                if (distractors.cloud){
                    const double in = std::clamp((cloud_edge - point.x - 0.5 * point.y) / 0.8, 0., 1.);
                    const double out = std::clamp((cloud_edge - 4 - point.x - 0.5 * point.y) / 0.8, 0., 1.);
                    shade *= 1 - 0.3 * (in - out);
                }
                if (distractors.walker && std::abs(point.x - walker_x) < 0.3 && point.y > 1.2 && point.y < 3.1){
                    const float light1 = point.y < 2 ? 1.0f : 0.5f;
                    pixel = {200 * light1, 140 * light1, 110 * light1};
                }
                if (distractors.flowers){
                    //  On two tiles, all the time.
                    const double sway = 0.12 * std::sin(6.0 * seconds);
                    for (double flower : {-3.2, -2.8, -3.0}){
                        if (std::abs(point.x - flower - sway) < 0.07 && std::abs(point.y + 2 + flower + 3) < 0.09){
                            pixel = {230, 210, 60};
                        }
                    }
                }
                if (covered_by_player(point.x, point.y)){
                    const double breath = distractors.idle ? 0.04 * std::sin(2.5 * seconds) : 0;
                    if (std::abs(point.x) < 0.5 && point.y > -1.9 + breath && point.y < 0.2){
                        pixel = point.y < -0.9 ? Rgb{225, 80, 50} : Rgb{60, 60, 110};
                    }
                }
                float white = 0;
                for (const ShakingTile& shake : shaking){
                    if (!shake.sparkle || seconds < shake.start || seconds > shake.start + shake.duration){
                        continue;
                    }
                    const double off_x = (double)point.x - shake.tile.dx;
                    const double off_y = (double)point.y - shake.tile.dy + 0.2;
                    const double away = std::sqrt(off_x * off_x + off_y * off_y);
                    const double pulse = std::sin(3.14159 * (seconds - shake.start) / shake.duration);
                    if (away < 0.6){
                        const bool star = std::abs(off_x * off_y) < 0.012;
                        white += (float)(pulse * (star ? 1.0 : 0.35 * (1 - away / 0.6)));
                    }
                }
                white = std::min(white, 1.0f);
                if (distractors.rain && dice.chance(0.03)){
                    white = std::max(white, 0.6f);
                }
                auto to_level = [&](float value){
                    noise = (noise + 1) & 4095;
                    value = value * (float)shade;
                    value += (255 - value) * white;
                    value += m_noise[noise] * (float)distractors.noise;
                    return (uint32_t)std::clamp(value, 0.f, 255.f);
                };
                const uint32_t r = to_level(pixel.r);
                const uint32_t g = to_level(pixel.g);
                const uint32_t b = to_level(pixel.b);
                image.pixel((size_t)x, (size_t)y) = 0xff000000 | (r << 16) | (g << 8) | b;
            }
        }
        return image;
    }

private:
    struct Point{
        float x;
        float y;
    };
    struct Area{
        int left;
        int top;
        int right;
        int bottom;
    };
    const TileGrid m_grid;
    Area m_grass_only;
    std::vector<Point> m_ground;
    std::vector<float> m_noise;
};


//  Play a burst of pictures and read it.
RadarReading film(
    Dice& dice, const TileGrid& real_grid, const TileGrid& believed_grid, const GrassArea& grass,
    const std::vector<ShakingTile>& shaking, const Distractors& distractors,
    int frames = 28, double seconds_per_frame = 0.08
){
    DrawnGround ground(dice, grass);
    DrawnCamera camera(real_grid, dice);
    RadarPatchesReader reader(believed_grid);
    std::vector<Rgb> pixels = ground.at_rest();
    for (int f = 0; f < frames; f++){
        const double seconds = f * seconds_per_frame;
        for (const ShakingTile& shake : shaking){
            ground.sway(pixels, shake.tile, 0, 0);
        }
        for (const ShakingTile& shake : shaking){
            if (seconds >= shake.start && seconds < shake.start + shake.duration){
                ground.sway(pixels, shake.tile, shake.sway, 6.2832 * shake.frequency * seconds);
            }
        }
        double light = 1 + distractors.flicker * std::sin(1.7 * seconds + 1);
        if (distractors.flicker > 0 && f == frames / 2){
            light *= 0.9;
        }
        reader.add_frame(camera.picture(dice, pixels, {0, 0}, seconds, distractors, light, shaking, true), seconds);
    }
    return reader.read(grass);
}

TileGrid random_grid(Dice& dice){
    TileGrid grid;
    grid.tile_width = dice.real(98, 126);
    grid.tile_height = dice.real(70, 78);
    grid.shrink = dice.real(0.0239, 0.0271);
    return grid;
}
Distractors random_distractors(Dice& dice){
    Distractors ret;
    ret.noise = dice.real(1, 5);
    ret.flicker = dice.chance(0.5) ? dice.real(0.01, 0.08) : 0;
    ret.cloud = dice.chance(0.25);
    return ret;
}

//  Up to one patch per ring, like the radar.
std::vector<ShakingTile> random_patches(Dice& dice, bool sparkle){
    std::vector<ShakingTile> ret;
    const double sway = dice.real(0.08, 0.2);
    const double start = dice.real(0.2, 0.8);
    const double duration = dice.real(0.6, 1.1);
    const double frequency = dice.real(2.5, 7);
    for (int ring = 1; ring <= RADAR_REACH; ring++){
        if (dice.chance(0.25)){
            continue;
        }
        TileOffset tile;
        do{
            tile = {dice.integer(-ring, ring), dice.integer(-ring, ring)};
        }while (tile.ring() != ring);
        ret.emplace_back(ShakingTile{tile, sway, start, duration, frequency, false});
    }
    if (sparkle && !ret.empty()){
        ret[(size_t)dice.integer(0, (int)ret.size() - 1)].sparkle = true;
    }
    return ret;
}

//  Can it be told apart at all: not behind the player, and not next to another one.
bool fair(const std::vector<ShakingTile>& all, const ShakingTile& patch){
    if (patch.tile.dx == 0 && patch.tile.dy < 0 && patch.tile.dy >= -2){
        return false;
    }
    for (const ShakingTile& other : all){
        const TileOffset between{other.tile.dx - patch.tile.dx, other.tile.dy - patch.tile.dy};
        if (!(other.tile == patch.tile) && between.ring() <= 1){
            return false;
        }
    }
    return true;
}


struct Rates{
    int bursts = 0;
    int shown = 0;
    int found = 0;
    int false_alarms = 0;
    int sparkles_shown = 0;
    int sparkles_found = 0;
    int false_sparkles = 0;

    std::string to_string() const{
        return std::to_string(found) + " of " + std::to_string(shown) + " patches found, "
            + std::to_string(false_alarms) + " false in " + std::to_string(bursts) + " bursts, "
            + std::to_string(sparkles_found) + " of " + std::to_string(sparkles_shown) + " sparkles found, "
            + std::to_string(false_sparkles) + " false.";
    }
    void add(const std::vector<ShakingTile>& shaking, const RadarReading& reading){
        bursts++;
        for (const ShakingTile& shake : shaking){
            if (!fair(shaking, shake)){
                continue;
            }
            shown++;
            sparkles_shown += shake.sparkle;
            for (const RadarPatch& patch : reading.patches){
                if (patch.tile == shake.tile){
                    found++;
                    sparkles_found += shake.sparkle && patch.sparkle;
                }
            }
        }
        for (const RadarPatch& patch : reading.patches){
            const ShakingTile* real = nullptr;
            for (const ShakingTile& shake : shaking){
                if (patch.tile == shake.tile){
                    real = &shake;
                }
            }
            false_alarms += real == nullptr;
            false_sparkles += patch.sparkle && (real == nullptr || !real->sparkle);
        }
    }
};


class Test_Patches : public UnitTest{
public:
    Test_Patches()
        : UnitTest("PokemonBDSP::RadarPatches - Patches")
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        Dice dice(20261227);
        Rates rates;
        for (int c = 0; c < 12; c++){
            const TileGrid grid = random_grid(dice);
            //  The size that was measured is never exactly right.
            TileGrid believed = grid;
            believed.tile_width *= dice.real(0.985, 1.015);
            believed.tile_height *= dice.real(0.985, 1.015);
            believed.shrink = TileGrid().shrink;
            const std::vector<ShakingTile> shaking = random_patches(dice, c % 2 == 0);
            rates.add(shaking, film(dice, grid, believed, GrassArea(), shaking, random_distractors(dice)));
        }
        logger.log(rates.to_string());
        if (rates.found * 100 < rates.shown * 85 || rates.sparkles_found * 100 < rates.sparkles_shown * 75){
            return "Too few found: " + rates.to_string();
        }
        if (rates.false_alarms > 0 || rates.false_sparkles > 0){
            return "False alarms: " + rates.to_string();
        }
        return true;
    }
};


class Test_NoPatches : public UnitTest{
public:
    Test_NoPatches()
        : UnitTest("PokemonBDSP::RadarPatches - NoPatches")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Dice dice(7);
        for (int kind = 0; kind < 6; kind++){
            for (int c = 0; c < 2; c++){
                Distractors distractors = random_distractors(dice);
                distractors.cloud |= kind == 1;
                distractors.walker = kind == 2;
                distractors.flowers = kind == 3;
                distractors.rain = kind == 4;
                distractors.flicker = kind == 5 ? 0.15 : distractors.flicker;
                const TileGrid grid = random_grid(dice);
                const RadarReading reading = film(dice, grid, grid, GrassArea(), {}, distractors);
                if (!reading.patches.empty()){
                    return "Kind " + std::to_string(kind) + ": " + reading.to_string();
                }
            }
        }
        return true;
    }
};


class Test_TileGrid : public UnitTest{
public:
    Test_TileGrid()
        : UnitTest("PokemonBDSP::RadarPatches - TileGrid")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Dice dice(99);
        int measured = 0;
        for (int c = 0; c < 4; c++){
            const TileGrid grid = random_grid(dice);
            DrawnGround ground(dice, GrassArea());
            DrawnCamera camera(grid, dice);
            const TileGrid found = measure_tile_grid(
                camera.picture(dice, ground.at_rest(), {0, 0}, 0, Distractors(), 1, {}), GrassArea()
            );
            if (!found.measured){
                continue;
            }
            measured++;
            if (std::abs(found.tile_width / grid.tile_width - 1) > 0.025
                || std::abs(found.tile_height / grid.tile_height - 1) > 0.035
            ){
                return "Drew " + grid.to_string() + ", measured " + found.to_string();
            }
        }
        if (measured < 3){
            return "Only measured " + std::to_string(measured) + " of 4.";
        }

        //  No grass at all: keep the usual sizes.
        DrawnGround ground(dice, GrassArea{-20, -20, -20, -20});
        DrawnCamera camera(TileGrid(), dice);
        if (measure_tile_grid(
            camera.picture(dice, ground.at_rest(), {0, 0}, 0, Distractors(), 1, {}), GrassArea()
        ).measured){
            return "Measured tiles where there is no grass.";
        }
        return true;
    }
};


class Test_Walk : public UnitTest{
public:
    Test_Walk()
        : UnitTest("PokemonBDSP::RadarPatches - Walk")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Dice dice(5);
        int unclear = 0;
        const TileOffset WALKS[] = {{0, 0}, {4, 0}, {-3, 4}, {0, -4}, {1, 0}, {0, 2}, {-2, -2}, {5, 1}};
        for (const TileOffset& walk : WALKS){
            const TileGrid grid = random_grid(dice);
            DrawnGround ground(dice, GrassArea());
            DrawnCamera camera(grid, dice);
            const ImageRGB32 before = camera.picture(dice, ground.at_rest(), {0, 0}, 0, Distractors(), 1, {});
            const ImageRGB32 after = camera.picture(dice, ground.at_rest(), walk, 1, Distractors(), 0.93, {});
            const std::optional<TileOffset> measured = measure_walk(before, after, grid);
            if (!measured){
                unclear++;
            }else if (!(*measured == walk)){
                return "Walked " + walk.to_string() + ", measured " + measured->to_string();
            }
        }
        return unclear <= 1 ? UnitTestResult(true) : UnitTestResult(std::to_string(unclear) + " walks were not clear.");
    }
};


}


void add_tests_RadarPatches(UnitTestDatabase& database){
    database.add<Test_Patches>();
    database.add<Test_NoPatches>();
    database.add<Test_TileGrid>();
    database.add<Test_Walk>();
}


}
}
}
