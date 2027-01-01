/*  PokemonLZA - Minimap reader
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 */

#include <algorithm>
#include <cmath>
#include <iterator>
#include <numbers>
#include <span>
#include <string_view>
#include <utility>
#include <vector>
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/VideoPipeline/VideoOverlayScopes.h"
#include "PokemonLZA_DirectionArrowDetector.h"
#include "PokemonLZA_MinimapReader.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{


namespace{

//  All places are in pixels of a 1080p screen.
constexpr int CENTER_X = 180;
constexpr int CENTER_Y = 181;
constexpr int PIXELS_PER_METRE = 2;

//  The marker of a mission beyond the map stands with its middle on this circle.
constexpr double RIM_RADIUS = 119.5;

//  The square the reader looks at: the map and the markers over its rim.
constexpr int CROP_X = 20;
constexpr int CROP_Y = 20;
constexpr int CROP_SIDE = 330;

struct Rgb{
    double r = 0;
    double g = 0;
    double b = 0;
};

double& channel(Rgb& color, int c){
    return c == 0 ? color.r : c == 1 ? color.g : color.b;
}
double channel(const Rgb& color, int c){
    return c == 0 ? color.r : c == 1 ? color.g : color.b;
}

double distance(const Rgb& x, const Rgb& y){
    return std::sqrt((x.r - y.r) * (x.r - y.r) + (x.g - y.g) * (x.g - y.g) + (x.b - y.b) * (x.b - y.b));
}

//  What a capture card makes of a color, cut off at 0 and 255 after it.
//  Measured in Pokemon Automation's CommandLineTests (CaptureCardCalibration).
struct CardColors{
    double shown[3][4];

    Rgb show(const Rgb& color) const{
        Rgb result;
        for (int c = 0; c < 3; c++){
            channel(result, c) = shown[c][0] * color.r + shown[c][1] * color.g + shown[c][2] * color.b + shown[c][3];
        }
        return result;
    }
    //  How much farther apart it makes two colors.
    double gain() const{
        double sum = 0;
        for (const auto& row : shown){
            sum += row[0] * row[0] + row[1] * row[1] + row[2] * row[2];
        }
        return std::sqrt(sum / 3);
    }
    //  What this card makes of what `other` makes of a color.
    CardColors after(const CardColors& other) const{
        CardColors both{};
        for (int row = 0; row < 3; row++){
            for (int column = 0; column < 4; column++){
                for (int c = 0; c < 3; c++){
                    both.shown[row][column] += shown[row][c] * other.shown[c][column];
                }
            }
            both.shown[row][3] += shown[row][3];
        }
        return both;
    }
};
constexpr CardColors CARD_COLORS[] = {
    //  As the console sends them. Most cards.
    {{{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}}},
    //  Win-CheapCard, and with a green shift and a high contrast.
    {{{1.4122, -0.21622, -0.04304, -12.67694}, {0.07505, 1.0146, 0.05472, -9.0462}, {-0.0788, -0.15477, 1.38583, -12.73906}}},
    {{{1.3203, -0.15623, -0.01357, -12.8434}, {-0.04479, 1.21001, -0.01562, -10.04735}, {-0.05613, -0.15399, 1.35723, -12.67495}}},
    {{{1.6304, -0.24962, -0.04612, -32.97919}, {0.08095, 1.18592, 0.07449, -31.31565}, {-0.10419, -0.19969, 1.62502, -32.67757}}},
    //  Win-MYPIN
    {{{0.98086, -0.05106, -0.00127, -4.94545}, {0.03679, 0.89118, -0.00783, -3.77839}, {-0.00877, -0.06012, 0.99703, -7.10424}}},
    //  Win-Shadowcast, and with a green shift.
    {{{1.35369, -0.29994, -0.06059, 5.67706}, {-0.00659, 0.92186, 0.06959, 7.87671}, {0.02159, 0.03354, 0.94281, 5.59027}}},
    {{{1.28694, -0.27326, -0.02687, 5.107}, {-0.11398, 1.09427, 0.00517, 6.84445}, {0.02134, 0.05613, 0.91827, 4.91989}}},
    //  Mac-Mirabox, with a green shift and a high contrast, and Win-Mirabox-Dark.
    {{{1.23276, -0.2002, -0.04275, 5.27863}, {0.05744, 0.87912, 0.04649, 8.08981}, {-0.07747, -0.15089, 1.21847, 4.87892}}},
    {{{1.16851, -0.16505, -0.01268, 4.13036}, {-0.04841, 1.0481, -0.0126, 6.95238}, {-0.05374, -0.16332, 1.20848, 3.91503}}},
    {{{1.51067, -0.15809, -0.0213, -32.00621}, {-0.06806, 1.42838, -0.01734, -31.61054}, {-0.06685, -0.1788, 1.55569, -30.84256}}},
    {{{1.15071, -0.06863, -0.00054, -24.53846}, {0.05871, 0.96056, 0.00309, -13.11874}, {-0.01228, -0.06412, 1.15453, -26.52166}}},
};
//  The pictures that the colors of the map were measured on come from these two:
//  the first by day, the second at night.
constexpr size_t MIRABOX = 7;
constexpr size_t MIRABOX_GREEN_SHIFT = 8;

//  The way back from what a card shows.
CardColors undoing(const CardColors& card){
    const auto& m = card.shown;
    const auto minor = [&](int row, int column){
        const int r1 = (row + 1) % 3, r2 = (row + 2) % 3;
        const int c1 = (column + 1) % 3, c2 = (column + 2) % 3;
        return m[r1][c1] * m[r2][c2] - m[r1][c2] * m[r2][c1];
    };
    const double determinant = m[0][0] * minor(0, 0) + m[0][1] * minor(0, 1) + m[0][2] * minor(0, 2);
    CardColors back{};
    for (int row = 0; row < 3; row++){
        for (int column = 0; column < 3; column++){
            back.shown[row][column] = minor(column, row) / determinant;
        }
        back.shown[row][3] = -(back.shown[row][0] * m[0][3] + back.shown[row][1] * m[1][3] + back.shown[row][2] * m[2][3]);
    }
    return back;
}


//  The top left of the screen at the size it has in 1080p.
class MapPixels{
public:
    explicit MapPixels(const ImageViewRGB32& screen)
        : m_pixels((size_t)CROP_SIDE * CROP_SIDE)
    {
        const double scale = (double)screen.height() / 1080;
        for (int y = 0; y < CROP_SIDE; y++){
            for (int x = 0; x < CROP_SIDE; x++){
                m_pixels[(size_t)y * CROP_SIDE + (size_t)x] = sample(screen, scale, CROP_X + x, CROP_Y + y);
            }
        }
    }

    //  Black outside the crop.
    Color at(int x, int y) const{
        x -= CROP_X;
        y -= CROP_Y;
        if (x < 0 || x >= CROP_SIDE || y < 0 || y >= CROP_SIDE){
            return COLOR_BLACK;
        }
        return Color(m_pixels[(size_t)y * CROP_SIDE + (size_t)x]);
    }

    Rgb rgb(int x, int y) const{
        const Color color = at(x, y);
        return {(double)color.red(), (double)color.green(), (double)color.blue()};
    }

    //  A screen in 1080p with these pixels, for a detector that asks for a whole one.
    //  Only the crop of it is filled.
    ImageRGB32 as_screen() const{
        ImageRGB32 screen(1920, 1080);
        for (int y = 0; y < CROP_SIDE; y++){
            for (int x = 0; x < CROP_SIDE; x++){
                screen.pixel((size_t)(CROP_X + x), (size_t)(CROP_Y + y)) = m_pixels[(size_t)y * CROP_SIDE + (size_t)x];
            }
        }
        return screen;
    }

    //  With the colors as they were measured, but for what the card cut off.
    MapPixels without(const CardColors& card) const{
        const CardColors back = undoing(card);
        MapPixels result(*this);
        result.m_card = &card;
        result.m_back = back;
        for (uint32_t& pixel : result.m_pixels){
            const Color color(pixel);
            const Rgb was = back.show({(double)color.red(), (double)color.green(), (double)color.blue()});
            const auto byte = [](double value){ return (uint8_t)std::clamp(std::lround(value), 0l, 255l); };
            pixel = combine_rgb(byte(was.r), byte(was.g), byte(was.b));
        }
        return result;
    }

    //  What is left of a measured color after without().
    Rgb left_of(const Rgb& color) const{
        if (m_card == nullptr){
            return color;
        }
        Rgb shown = m_card->show(color);
        for (int c = 0; c < 3; c++){
            channel(shown, c) = std::clamp(channel(shown, c), 0.0, 255.0);
        }
        return m_back.show(shown);
    }

private:
    //  The mean of the pixels that make up this one: 1 in 1080p, 4 in 4K.
    static uint32_t sample(const ImageViewRGB32& screen, double scale, int x, int y){
        const size_t left = std::min((size_t)(x * scale), screen.width() - 1);
        const size_t top = std::min((size_t)(y * scale), screen.height() - 1);
        const size_t right = std::clamp((size_t)((x + 1) * scale), left + 1, screen.width());
        const size_t bottom = std::clamp((size_t)((y + 1) * scale), top + 1, screen.height());
        size_t r = 0, g = 0, b = 0, count = 0;
        for (size_t row = top; row < bottom; row++){
            for (size_t col = left; col < right; col++){
                const Color color(screen.pixel(col, row));
                r += color.red();
                g += color.green();
                b += color.blue();
                count++;
            }
        }
        if (count == 0){
            return (uint32_t)COLOR_BLACK;
        }
        return combine_rgb((uint8_t)(r / count), (uint8_t)(g / count), (uint8_t)(b / count));
    }

    std::vector<uint32_t> m_pixels;
    const CardColors* m_card = nullptr;
    CardColors m_back{};
};


//  The "N" at the top of the map, from its pixel (NORTH_LEFT, NORTH_TOP).
constexpr int NORTH_LEFT = 173;
constexpr int NORTH_TOP = 66;
constexpr std::string_view NORTH[] = {
    "###........###.",
    "####.......###.",
    "#####......###.",
    "######.....###.",
    "###.###....###.",
    "###..###...###.",
    "###...####.###.",
    "###....#######.",
    "###.....######.",
    "###......#####.",
    "###.......####.",
};

bool is_north_by_day(Color color){
    const int brightest = std::max({color.red(), color.green(), color.blue()});
    return brightest < 125 && color.blue() >= color.red() + 8;
}

//  White at night. How white differs from card to card, and at 720p the strokes
//  are blurred: it is lighter than what is around it.
bool north_shows_at_night(const MapPixels& pixels){
    double letter = 0, around = 0;
    int letter_count = 0, around_count = 0;
    for (size_t row = 0; row < std::size(NORTH); row++){
        for (size_t column = 0; column < NORTH[row].size(); column++){
            const Color color = pixels.at(NORTH_LEFT + (int)column, NORTH_TOP + (int)row);
            const int darkest = std::min({color.red(), color.green(), color.blue()});
            if (NORTH[row][column] == '#'){
                letter += darkest;
                letter_count++;
            }else{
                around += darkest;
                around_count++;
            }
        }
    }
    letter /= letter_count;
    around /= around_count;
    //  By day the letter is darker than what is around it. The least at night is
    //  44: a dark card in 720p, with the green of a wild zone under the view.
    return letter > 145 && letter > around + 28;
}

enum class MapShows{
    NOT,
    DAY,
    NIGHT,
    //  The arrow, but not the "N": something may lie over it.
    ARROW_ONLY,
};

//  The "N" at the top, dark by day and white at night, and the blue arrow in
//  the middle: they are on the map in every language, and on no other screen at once.
MapShows map_shows(const MapPixels& pixels){
    constexpr int REACH = 32;
    int blue = 0;
    for (int y = CENTER_Y - REACH; y <= CENTER_Y + REACH; y++){
        for (int x = CENTER_X - REACH; x <= CENTER_X + REACH; x++){
            const Color color = pixels.at(x, y);
            //  (0 to 45, 160 to 200, 250 to 255); (16 to 32, 137 to 144, 209 to 214) on a dark card.
            blue += color.red() < 70 && color.green() > 100 && color.green() < 230 &&
                color.blue() > 195 && color.blue() > color.green() + 25;
        }
    }
    //  260 to 340 pixels; the marker of a mission close by hides a part.
    if (blue < 85 || blue >= 700){
        return MapShows::NOT;
    }

    if (north_shows_at_night(pixels)){
        return MapShows::NIGHT;
    }
    constexpr int N_LEFT = 170, N_TOP = 62, N_WIDTH = 23, N_HEIGHT = 19;
    int dark = 0;
    for (int y = N_TOP; y < N_TOP + N_HEIGHT; y++){
        for (int x = N_LEFT; x < N_LEFT + N_WIDTH; x++){
            dark += is_north_by_day(pixels.at(x, y));
        }
    }
    const double dark_share = (double)dark / (N_WIDTH * N_HEIGHT);
    if (dark_share >= 0.08 && dark_share <= 0.60){
        return MapShows::DAY;
    }
    return blue > 150 ? MapShows::ARROW_ONLY : MapShows::NOT;
}


//  The view of the camera lies over the map as a cone of this blue: as if one
//  brighter than a screen can show were mixed in, less and less away from the
//  player (measured over streets, buildings and zones).
constexpr Rgb VIEW_BLUE{75, 210, 320};

constexpr Rgb VIEW_BLUE_AT_NIGHT{115, 210, 255};

//  `base` with `view` (0 to 1) of the view's blue over it.
Rgb under_view(const Rgb& base, double view, const Rgb& blue = VIEW_BLUE){
    Rgb result;
    for (int c = 0; c < 3; c++){
        channel(result, c) = std::clamp(channel(base, c) + view * (channel(blue, c) - channel(base, c)), 0.0, 255.0);
    }
    return result;
}

//  How much of the view's blue brings `base` closest to `color`. `brightest`: what
//  the picture shows of white.
double view_over(
    const Rgb& base, const Rgb& color, double max_view,
    const Rgb& blue = VIEW_BLUE, const Rgb& brightest = {255, 255, 255}
){
    double along = 0;
    double length = 0;
    for (int c = 0; c < 3; c++){
        const double from = channel(base, c);
        const double to = channel(blue, c);
        const double here = channel(color, c);
        //  At its brightest or darkest it says no more than "at least".
        const double top = channel(brightest, c);
        if ((here >= top - 3 && (to >= top || from > top)) || (here <= 3 && (to < 0 || from < 0))){
            continue;
        }
        along += (here - from) * (to - from);
        length += (to - from) * (to - from);
    }
    return length <= 0 ? 0 : std::clamp(along / length, 0.0, max_view);
}

struct GroundColor{
    Rgb color;
    MinimapGround ground;
    //  The most of the view's blue it is believed under.
    double max_view = 0.7;
};

//  As a MIRABOX shows them, and at night a MIRABOX_GREEN_SHIFT.
constexpr GroundColor GROUND_COLORS[] = {
    {{255, 254, 231}, MinimapGround::STREET},
    {{237, 213, 183}, MinimapGround::BUILDING},
    {{243, 195, 161}, MinimapGround::BUILDING},     //  One with a name: a shop, a museum.
    {{229, 231, 189}, MinimapGround::GRASS},
    {{174, 252, 198}, MinimapGround::ZONE},
    {{158, 232, 168}, MinimapGround::ZONE},         //  Its grass and buildings.
    {{113, 147, 155}, MinimapGround::OUTSIDE},
    {{150, 125, 105}, MinimapGround::LINE},
};

constexpr GroundColor GROUND_COLORS_AT_NIGHT[] = {
    {{138, 147, 153}, MinimapGround::STREET},
    {{66, 76, 96}, MinimapGround::BUILDING},
    {{75, 75, 115}, MinimapGround::BUILDING},       //  One with a name.
    {{98, 133, 128}, MinimapGround::GRASS},
    {{108, 212, 155}, MinimapGround::ZONE},
    {{85, 205, 137}, MinimapGround::ZONE},
    {{58, 172, 118}, MinimapGround::ZONE},          //  Its buildings.
    //  In a battle zone. Under the view both look like a plain street.
    {{185, 145, 135}, MinimapGround::BATTLE, 0.05},
    {{148, 108, 105}, MinimapGround::BUILDING, 0.05},
    {{27, 32, 50}, MinimapGround::OUTSIDE},
};

//  In the city and in a zone. A street and a zone under the view look the same.
constexpr Rgb WATER_COLORS[] = {{189, 225, 225}, {138, 230, 212}};

struct GroundRead{
    MinimapGround ground = MinimapGround::UNKNOWN;
    //  How much of the view's blue lies over it, 0 to 1.
    double view = 0;
    double error = 0;
};

//  The colors of the ground as one card shows them, by day or at night.
struct Palette{
    //  The card that the colors were measured on: they are as they stand above.
    bool plain;
    //  From the measured colors to those of this card.
    CardColors card;
    bool night;
    double gain;
    std::vector<GroundColor> colors;
    Rgb blue;
    Rgb white;
    Rgb street;
    std::vector<Rgb> water;

    //  `index`: of CARD_COLORS.
    Palette(size_t index, bool at_night)
        : plain(index == (at_night ? MIRABOX_GREEN_SHIFT : MIRABOX))
        , card(plain ? CARD_COLORS[0] : CARD_COLORS[index].after(undoing(CARD_COLORS[at_night ? MIRABOX_GREEN_SHIFT : MIRABOX])))
        , night(at_night)
        , gain(card.gain())
        , blue(card.show(at_night ? VIEW_BLUE_AT_NIGHT : VIEW_BLUE))
        , white(under_view(card.show({255, 255, 255}), 0))
        , street(under_view(card.show(GROUND_COLORS[0].color), 0))
    {
        for (const GroundColor& ground : at_night ? std::span<const GroundColor>(GROUND_COLORS_AT_NIGHT) : std::span<const GroundColor>(GROUND_COLORS)){
            colors.push_back({card.show(ground.color), ground.ground, ground.max_view});
        }
        for (const Rgb& color : WATER_COLORS){
            water.push_back(under_view(card.show(color), 0));
        }
    }
};

//  The map's rim glows white while a wild Pokemon sees the player.
bool is_glow(const Rgb& color, const Palette& palette){
    return color.r > palette.white.r - 9 && color.g > palette.white.g - 9 && color.b > (palette.white.b + palette.street.b) / 2;
}

//  A cheap card and one with a high contrast cut off the blue of a street: it is as white as the glow.
bool is_street_white(const Palette& palette){
    return palette.street.b > palette.white.b - 9;
}
bool is_as_white_as_glow(const Rgb& color, const Palette& palette){
    return color.r > palette.white.r - 9 && color.g > palette.white.g - 9 && color.b > palette.white.b - 9;
}

GroundRead read_ground(const Rgb& color, const Palette& palette){
    //  A color farther from all of them is an icon.
    constexpr double MAX_ERROR = 24;
    //  Without this a plain color could also be another one under the view.
    constexpr double VIEW_COST = 8;

    GroundRead best{.error = MAX_ERROR};
    for (const GroundColor& candidate : palette.colors){
        const double view = view_over(candidate.color, color, candidate.max_view, palette.blue);
        const double error = distance(color, under_view(candidate.color, view, palette.blue)) / palette.gain + view * VIEW_COST;
        if (error < best.error){
            best = {candidate.ground, view, error};
        }
    }
    return best;
}

//  How badly the colors of the map fit a palette: 0 = perfectly, 1 = not at all.
double misfit(const MapPixels& pixels, const Palette& palette){
    constexpr int STEP = 4;
    constexpr double MAX_ERROR = 24;
    double error = 0;
    int cells = 0;
    for (int south = -MinimapView::RADIUS; south <= MinimapView::RADIUS; south += STEP){
        for (int east = -MinimapView::RADIUS; east <= MinimapView::RADIUS; east += STEP){
            const double radius = std::hypot(east, south);
            if (radius < 10 || radius > MinimapView::RADIUS){
                continue;
            }
            const Rgb color = pixels.rgb(CENTER_X + east * PIXELS_PER_METRE, CENTER_Y + south * PIXELS_PER_METRE);
            if (is_glow(color, palette)){
                continue;
            }
            error += read_ground(color, palette).error / MAX_ERROR;
            cells++;
        }
    }
    return cells == 0 ? 1 : error / cells;
}

//  The card that the picture seems to come from. `day`, `night`: which of them it may be.
//  Null if this is no map: 0.98 to 0.99 with blue windows in the place of the
//  arrow and the "N", 0.83 on the large map through a card with a high contrast,
//  and 0.66 at most on a real one, through every card above. (One was 0.82: a
//  cheap card had cut off the greens of its zone, then a dark one.)
const Palette* find_palette(const MapPixels& pixels, bool day, bool night){
    static const std::vector<Palette> PALETTES = []{
        std::vector<Palette> palettes;
        for (size_t card = 0; card < std::size(CARD_COLORS); card++){
            palettes.emplace_back(card, false);
            palettes.emplace_back(card, true);
        }
        return palettes;
    }();
    //  Another card has to fit better than the plain one, which fits its own pictures at
    //  least 2% better than any other. The right one mostly fits 4 to 16% better on those
    //  with a green shift, and 20% on a dark card and one with a high contrast (11% once).
    //  While a wild Pokemon sees the player, the darkest card fits hardly better than the
    //  plain one, which is then taken.
    constexpr double BETTER = 0.95;
    //  The map of a lab has no "N" and is nearly black: 0.68 at least.
    const double max_misfit = day && night ? 0.66 : 0.76;
    const Palette* best = nullptr;
    double best_misfit = 0;
    double best_as_measured = 0;
    for (const Palette& palette : PALETTES){
        if (palette.night ? !night : !day){
            continue;
        }
        const double as_measured = misfit(pixels, palette);
        const double here = as_measured / (palette.plain ? 1 : BETTER);
        if (best == nullptr || here < best_misfit){
            best = &palette;
            best_misfit = here;
            best_as_measured = as_measured;
        }
    }
    return best_as_measured > max_misfit ? nullptr : best;
}


//  A wild zone's border is the only deep green on the map, a battle zone's the
//  only deep red; their gates are drawn in it.
bool is_green_fence(const Rgb& color){
    return color.r < 75 && color.g > 145 && color.g - color.r > 110 && color.g - color.b > 55;
}
bool is_red_fence(const Rgb& color){
    return color.r > 195 && color.g < 75 && color.b < 100;
}
bool is_fence(const Rgb& color){
    return is_green_fence(color) || is_red_fence(color);
}

//  Zones in other greens: with another weather, under a pattern of lines.
bool is_zone_green(const Rgb& color){
    return color.g > 222 && color.g - color.r > 45 && color.g - color.b > 25;
}

bool is_water(const Rgb& color, double error_as_ground, const Palette& palette){
    constexpr double MAX_ERROR = 12;
    for (const Rgb& water : palette.water){
        const double error = distance(color, water) / palette.gain;
        if (error < MAX_ERROR && error < error_as_ground){
            return true;
        }
    }
    return false;
}


double degrees_of(double east, double south){
    const double degrees = std::atan2(east, -south) * 180 / std::numbers::pi;
    return degrees < 0 ? degrees + 360 : degrees;
}

//  The middle of the cone: the 60 degrees with the most of the view's blue.
std::optional<double> read_camera(const std::vector<double>& view, bool night){
    constexpr int STEP = 3;
    constexpr int BINS = 360 / STEP;
    constexpr int NEAR = 11, FAR = 34;
    constexpr int CONE = 60 / STEP;

    std::array<double, BINS> blue{};
    std::array<double, BINS> cells{};
    for (int south = -FAR; south <= FAR; south++){
        for (int east = -FAR; east <= FAR; east++){
            const double radius = std::hypot(east, south);
            const double value = view[(size_t)(south + MinimapView::RADIUS) * MinimapView::SIDE + (size_t)(east + MinimapView::RADIUS)];
            if (radius < NEAR || radius > FAR || value < 0){
                continue;
            }
            const size_t bin = (size_t)(degrees_of(east, south) / STEP) % BINS;
            blue[bin] += value;
            cells[bin] += 1;
        }
    }
    //  A direction with an icon on it, or the marker of the mission, has few
    //  cells left. It says nothing, neither blue nor plain.
    constexpr double ENOUGH = 6;
    const auto in_circle = [](int bin){
        return (size_t)((bin % BINS + BINS) % BINS);
    };
    const auto known = [&](int bin){
        return cells[in_circle(bin)] >= ENOUGH;
    };
    double total = 0;
    int total_known = 0;
    for (int bin = 0; bin < BINS; bin++){
        total += known(bin) ? blue[in_circle(bin)] / cells[in_circle(bin)] : 0;
        total_known += known(bin);
    }

    //  The window that parts the blue from the plain best.
    double best = 0;
    int best_start = 0;
    int best_until = 0;     //  The last of the starts that do it as well.
    double inside = 0;
    double outside = 0;
    for (int start = 0; start < BINS; start++){
        double sum = 0;
        int count = 0;
        for (int c = 0; c < CONE; c++){
            sum += known(start + c) ? blue[in_circle(start + c)] / cells[in_circle(start + c)] : 0;
            count += known(start + c);
        }
        if (count < CONE / 3 || count == total_known){
            continue;
        }
        const double in = sum / count;
        const double out = (total - sum) / (total_known - count);
        const double parts = in <= out ? 0 : (in - out) * (in - out) * count * (total_known - count) / total_known;
        if (parts > best * 1.0001){
            best = parts;
            best_start = best_until = start;
            inside = in;
            outside = out;
        }else if (best > 0 && parts > best * 0.9999 && start == best_until + 1){
            best_until = start;
        }
    }
    if (inside < 0.10 || inside < 2.5 * outside){
        return std::nullopt;
    }
    best_start = (best_start + best_until) / 2;

    //  The marker of the mission can hide the whole cone. What is left then is
    //  not the cone, unless it is as blue as one. By day the cone is too weak to
    //  tell, but then the rest is not blue enough above.
    constexpr int HIDES_CONE = 42 / STEP;
    constexpr double SURELY_CONE = 0.30;
    if (night && inside < SURELY_CONE){
        for (int start = 0; start < BINS; start++){
            int hidden = 0;
            bool beside = false;
            while (hidden < BINS && !known(start + hidden)){
                const int into = (int)in_circle(start + hidden - best_start + 1);
                beside |= into < CONE + 2;
                hidden++;
            }
            if (hidden >= HIDES_CONE && !beside){
                return std::nullopt;
            }
        }
    }

    const auto mean = [&](int bin){
        if (known(bin)){
            return blue[in_circle(bin)] / cells[in_circle(bin)];
        }
        return bin >= best_start && bin < best_start + CONE ? inside : outside;
    };

    //  The weighted middle, a bit wider than the cone, without what lies around it.
    double weights = 0;
    double sum = 0;
    for (int c = -4; c < CONE + 4; c++){
        const double weight = std::max(0.0, mean(best_start + c) - outside);
        weights += weight;
        sum += weight * (c + 0.5);
    }
    if (weights <= 0){
        return std::nullopt;
    }
    const double degrees = (best_start + sum / weights) * STEP;
    return std::fmod(degrees + 720, 360.0);
}


//  The marker of the followed mission: an orange hexagon with a white "!" and
//  a green flag at its top right. A mission of Mega Dimension has a diamond
//  instead, purple at the top and blue at the bottom. (The large map's one is
//  what this follows: no picture of the minimap has shown it yet.)
struct MarkerShape{
    //  From the middle of the "!" and the hexagon or the diamond.
    double scale = 1;
    int flag_left = 0;
    int flag_top = 0;
};

//  On the map, with a tail to the place itself.
constexpr MarkerShape MARKER_ON_MAP{1.0, 12, -26};
constexpr int TAIL_LENGTH = 38;
//  On the rim. The flag is as large as on the map.
constexpr MarkerShape MARKER_ON_RIM{0.78, 7, -25};

//  The arrow that shows the player lies over the marker. All of it within the
//  first distance, and with its white edge up to the second one, which would do
//  for the "!". (Only where it points, but on a card with a high contrast the
//  points that are left beside it made a marker of that edge.)
constexpr double PLAYER_ARROW = 13;
constexpr double PLAYER_ARROW_END = 22;

double from_player(int column, int row){
    return std::hypot(column - CENTER_X, row - CENTER_Y);
}

//  Of the marker.
struct MarkerColors{
    static constexpr Rgb ORANGE{250, 191, 50};
    static constexpr Rgb WHITE{255, 255, 255};
    static constexpr Rgb PURPLE{240, 148, 255};
    static constexpr Rgb BLUE{80, 180, 255};
    static constexpr Rgb FLAG{182, 210, 59};
    const MapPixels& pixels;
    //  As the card leaves it: a cheap one cuts off all that is bright.
    Rgb white;
    //  The view is much stronger at night: 0.7 at 14 m, 0.4 by day. Beside the
    //  player it is strong by day too: 0.5 to 0.65 within 12 m.
    bool night;
    Rgb view_blue;
    static constexpr double MAX_VIEW = 0.7;
    static constexpr double MAX_VIEW_BY_DAY = 0.45;
    static constexpr int BESIDE_PLAYER = 45;

    MarkerColors(const MapPixels& measured, bool at_night)
        : pixels(measured)
        , white(measured.left_of(WHITE))
        , night(at_night)
        , view_blue(at_night ? VIEW_BLUE_AT_NIGHT : VIEW_BLUE)
    {}

    //  The most of the view's blue there is so far from the player.
    double most_view_at(int column, int row) const{
        return night || from_player(column, row) < BESIDE_PLAYER ? MAX_VIEW : MAX_VIEW_BY_DAY;
    }
    //  What the card leaves of one of the marker's colors, under as much of the
    //  view's blue as brings it closest to `color`.
    Rgb seen(const Rgb& of_marker, const Rgb& color, double max_view) const{
        return pixels.left_of(under_view(of_marker, view_over(of_marker, color, max_view, view_blue, white), view_blue));
    }
    double off(const Rgb& of_marker, const Rgb& color, double max_view) const{
        return distance(color, seen(of_marker, color, max_view));
    }
    //  A wild zone whose green a card cut off is close to it too, but greener.
    bool is_orange(const Rgb& color, double max_view) const{
        const Rgb here = seen(ORANGE, color, max_view);
        return distance(color, here) < 52 && color.g - color.r < here.g - here.r + 16;
    }
    //  `down`: from the diamond's middle, as large as on the map.
    bool is_hyperspace(const Rgb& color, int down, double max_view) const{
        const Rgb here = under_view(PURPLE, (down + 20) / 40.0, BLUE);
        return color.b > color.g + 40 && off(here, color, max_view) < 45;
    }
    bool is_white(const Rgb& color, double max_view) const{
        return (color.r > white.r - 55 && color.g > white.g - 40 && color.b > white.b - 90) ||
            off(WHITE, color, max_view) < 30;
    }
    //  At night the view's blue makes a pale blue of the "!", close enough to the
    //  orange under it to be taken for it on a card that cuts off bright colors: the
    //  nearest of the two counts (11 to 16 from white there, and 40 to 48 from orange).
    bool is_white_not_orange(const Rgb& color, double max_view) const{
        return is_white(color, max_view) &&
            (!is_orange(color, max_view) || off(WHITE, color, max_view) < off(ORANGE, color, max_view));
    }
    //  The green of a wild zone that a card cuts off is 21 from it. At the rim,
    //  where the view is weak by day, that made a marker of a zone.
    bool is_flag(int column, int row) const{
        constexpr double TO_THE_RIM = 80;
        const Rgb color = pixels.rgb(column, row);
        const double most_off = night || from_player(column, row) < TO_THE_RIM ? 25 : 20;
        return (color.g > color.r + 6 && color.g > color.b + 60 && color.g > 165 && color.r > 120) ||
            off(FLAG, color, most_view_at(column, row)) < most_off;
    }
};

//  Points of the hexagon that neither the "!" nor the flag covers.
constexpr std::pair<int, int> ORANGE_POINTS[] = {
    {-18, -8}, {-18, 0}, {-18, 8}, {-13, -12}, {-13, -4}, {-13, 4}, {-13, 12}, {-8, -16}, {-8, -8}, {-8, 0},
    {-8, 8}, {-8, 15}, {-3, 19}, {3, 19}, {8, 15}, {8, 9}, {13, 12}, {17, 8}, {-3, -19}, {8, 4},
};
//  And of the diamond.
constexpr std::pair<int, int> HYPERSPACE_POINTS[] = {
    {-16, 0}, {-12, -5}, {-12, 0}, {-12, 5}, {-8, -9}, {-8, -4}, {-8, 0}, {-8, 4}, {-8, 9}, {-4, -13},
    {-4, 14}, {0, -17}, {0, 17}, {4, -13}, {4, 14}, {8, 5}, {8, 9}, {12, 5},
};
constexpr std::pair<int, int> WHITE_POINTS[] = {
    {0, -11}, {0, -7}, {0, -3}, {0, 1}, {0, 11},
};

struct MarkerScore{
    double score = 0;
    bool hyperspace = false;
};

//  What the marker is looked for in.
struct MarkerPicture{
    //  With the colors as they were measured.
    const MapPixels& pixels;
    const MapPixels& as_shown;
    const Palette& palette;
    MarkerColors colors{pixels, palette.night};
};

MarkerScore marker_score(const MarkerPicture& picture, const MarkerShape& shape, int x, int y){
    const auto& [pixels, as_shown, palette, colors] = picture;
    const auto place = [&](const std::pair<int, int>& point){
        return std::pair(x + (int)std::lround(point.first * shape.scale), y + (int)std::lround(point.second * shape.scale));
    };
    //  The color, and how blue the view can have made it.
    const auto at = [&](const std::pair<int, int>& point){
        const auto [column, row] = place(point);
        return std::pair(pixels.rgb(column, row), colors.most_view_at(column, row));
    };
    //  The "!" first: nearly every place fails here.
    int white = 0;
    int white_points = 0;
    for (const auto& point : WHITE_POINTS){
        const auto [column, row] = place(point);
        if (from_player(column, row) < PLAYER_ARROW_END){
            continue;
        }
        const auto [color, max_view] = at(point);
        white += colors.is_white_not_orange(color, max_view);
        white_points++;
    }
    if (white < 3 || white < white_points - 1){
        return {};
    }
    double orange = 0;
    for (const auto& point : ORANGE_POINTS){
        const auto [color, max_view] = at(point);
        orange += colors.is_orange(color, max_view);
    }
    orange /= (double)std::size(ORANGE_POINTS);
    double hyperspace = 0;
    for (const auto& point : HYPERSPACE_POINTS){
        const auto [color, max_view] = at(point);
        hyperspace += colors.is_hyperspace(color, point.second, max_view);
    }
    hyperspace /= (double)std::size(HYPERSPACE_POINTS);
    const double color = std::max(orange, hyperspace);
    if (color < 0.6){
        return {};
    }
    //  Around the white triangle in it.
    int flag = 0;
    int flag_points = 0;
    for (int down = 2; down <= 24; down += 3){
        for (const int right : {2, 15}){
            const int column = x + shape.flag_left + right;
            const int row = y + shape.flag_top + down;
            if (from_player(column, row) < PLAYER_ARROW){
                continue;
            }
            flag += colors.is_flag(column, row);
            flag_points++;
        }
    }
    if (flag_points == 0 || flag < flag_points / 4){
        return {};
    }
    //  A card that cuts off the green of a wild zone leaves what looks like
    //  orange under the view. In the picture as it is, it is plainly ground.
    //  (Not for the diamond: some of the hexagon's points lie outside it.)
    int ground = 0;
    for (const auto& point : ORANGE_POINTS){
        const auto [column, row] = place(point);
        const GroundRead read = read_ground(as_shown.rgb(column, row), palette);
        ground += read.ground != MinimapGround::UNKNOWN && read.error < 12;
    }
    if (orange >= hyperspace && ground * 3 > (int)std::size(ORANGE_POINTS)){
        return {};
    }
    return {
        .score = (double)white / white_points + color + (double)flag / flag_points,
        .hyperspace = hyperspace > orange,
    };
}

struct MarkerFound{
    double score = 0;
    int x = 0;
    int y = 0;
    bool hyperspace = false;
};

//  The middle of all places that score as well as the best one.
MarkerFound find_marker(const MarkerPicture& picture, const MarkerShape& shape, double min_radius, double max_radius){
    MarkerFound best;
    double sum_x = 0, sum_y = 0;
    int count = 0;
    const int reach = (int)std::ceil(max_radius);
    for (int y = CENTER_Y - reach; y <= CENTER_Y + reach; y++){
        for (int x = CENTER_X - reach; x <= CENTER_X + reach; x++){
            const double radius = std::hypot(x - CENTER_X, y - CENTER_Y);
            if (radius < min_radius || radius > max_radius){
                continue;
            }
            const auto [score, hyperspace] = marker_score(picture, shape, x, y);
            if (score <= 0 || score < best.score){
                continue;
            }
            if (score > best.score){
                best.score = score;
                best.hyperspace = hyperspace;
                sum_x = sum_y = 0;
                count = 0;
            }
            sum_x += x;
            sum_y += y;
            count++;
        }
    }
    if (count > 0){
        best.x = (int)std::lround(sum_x / count);
        best.y = (int)std::lround(sum_y / count);
    }
    return best;
}

//  Of the 3 points a marker can score: those on test frames score 3.00 on the
//  rim and 2.56 to 3.00 on the map, partly under the view's blue; the best other
//  place scores 2.30, and 2.45 with the colors of a cheap capture card.
constexpr double MIN_SCORE_ON_RIM = 2.6;
constexpr double MIN_SCORE_ON_MAP = 2.5;

std::optional<MinimapMission> read_mission(const MarkerPicture& picture, MarkerFound& marker){
    MarkerFound rim = find_marker(picture, MARKER_ON_RIM, RIM_RADIUS - 3, RIM_RADIUS + 3);
    if (rim.score < MIN_SCORE_ON_RIM){
        rim = {};
    }
    MarkerFound map = find_marker(picture, MARKER_ON_MAP, 0, RIM_RADIUS + TAIL_LENGTH);
    const double tip = std::hypot(map.x - CENTER_X, map.y + TAIL_LENGTH - CENTER_Y);
    if (map.score < MIN_SCORE_ON_MAP || tip > RIM_RADIUS + 3){
        map = {};
    }
    marker = map;
    const auto metres = [](int pixels_away){
        return (double)pixels_away / PIXELS_PER_METRE;
    };
    if (map.score > rim.score){
        return MinimapMission{
            .east = metres(map.x - CENTER_X),
            .south = metres(map.y + TAIL_LENGTH - CENTER_Y),
            .on_map = true,
            .hyperspace = map.hyperspace,
        };
    }
    if (rim.score > 0){
        marker = rim;
        return MinimapMission{
            .east = metres(rim.x - CENTER_X),
            .south = metres(rim.y - CENTER_Y),
            .on_map = false,
            .hyperspace = rim.hyperspace,
        };
    }
    return std::nullopt;
}



//  A mission in the north has its marker over the "N".
bool covers_north(const MarkerFound& marker){
    constexpr int N_MIDDLE = NORTH_LEFT + 7;
    constexpr int N_BOTTOM = NORTH_TOP + (int)std::size(NORTH);
    return marker.score > 0 && std::abs(marker.x - N_MIDDLE) < 34 && marker.y - 30 < N_BOTTOM && marker.y + TAIL_LENGTH > NORTH_TOP;
}


struct Blob{
    double x = 0;
    double y = 0;
    int width = 0;
    int height = 0;
    int pixels = 0;
};

//  The connected parts of what `matches` on the map, in pixels.
template <typename Matches>
std::vector<Blob> find_blobs(const Matches& matches){
    constexpr int REACH = MinimapView::RADIUS * PIXELS_PER_METRE;
    constexpr int SIDE = 2 * REACH + 1;
    std::vector<uint8_t> open((size_t)SIDE * SIDE, 0);
    for (int y = 0; y < SIDE; y++){
        for (int x = 0; x < SIDE; x++){
            if (std::hypot(x - REACH, y - REACH) <= REACH){
                open[(size_t)y * SIDE + (size_t)x] = matches(CENTER_X - REACH + x, CENTER_Y - REACH + y);
            }
        }
    }
    std::vector<Blob> blobs;
    std::vector<std::pair<int, int>> todo;
    for (int y = 0; y < SIDE; y++){
        for (int x = 0; x < SIDE; x++){
            if (!open[(size_t)y * SIDE + (size_t)x]){
                continue;
            }
            Blob blob;
            int left = x, right = x, top = y, bottom = y;
            open[(size_t)y * SIDE + (size_t)x] = 0;
            todo.assign(1, {x, y});
            while (!todo.empty()){
                const auto [column, row] = todo.back();
                todo.pop_back();
                blob.pixels++;
                blob.x += column;
                blob.y += row;
                left = std::min(left, column);
                right = std::max(right, column);
                top = std::min(top, row);
                bottom = std::max(bottom, row);
                for (const auto& [across, down] : {std::pair(1, 0), std::pair(-1, 0), std::pair(0, 1), std::pair(0, -1)}){
                    const int next_x = column + across;
                    const int next_y = row + down;
                    if (next_x < 0 || next_x >= SIDE || next_y < 0 || next_y >= SIDE || !open[(size_t)next_y * SIDE + (size_t)next_x]){
                        continue;
                    }
                    open[(size_t)next_y * SIDE + (size_t)next_x] = 0;
                    todo.emplace_back(next_x, next_y);
                }
            }
            blob.x = blob.x / blob.pixels + CENTER_X - REACH;
            blob.y = blob.y / blob.pixels + CENTER_Y - REACH;
            blob.width = right - left + 1;
            blob.height = bottom - top + 1;
            blobs.push_back(blob);
        }
    }
    return blobs;
}

MinimapIcon icon_at(double x, double y){
    return {(x - CENTER_X) / PIXELS_PER_METRE, (y - CENTER_Y) / PIXELS_PER_METRE};
}

//  A gate is two squares in the border, on either side of an opening.
std::vector<MinimapIcon> read_gates(const MapPixels& pixels, bool (*is_border)(const Rgb&)){
    const std::vector<Blob> squares = find_blobs([&](int x, int y){
        //  The line itself is 3 pixels wide.
        for (int down = -2; down <= 2; down += 2){
            for (int across = -2; across <= 2; across += 2){
                if (!is_border(pixels.rgb(x + across, y + down))){
                    return false;
                }
            }
        }
        return true;
    });
    std::vector<MinimapIcon> gates;
    std::vector<bool> used(squares.size(), false);
    for (size_t c = 0; c < squares.size(); c++){
        for (size_t d = c + 1; d < squares.size() && !used[c]; d++){
            const double apart = std::hypot(squares[c].x - squares[d].x, squares[c].y - squares[d].y);
            const auto is_square = [](const Blob& blob){
                return blob.pixels >= 3 && blob.width <= 10 && blob.height <= 10;
            };
            if (used[d] || apart < 11 || apart > 26 || !is_square(squares[c]) || !is_square(squares[d])){
                continue;
            }
            used[c] = used[d] = true;
            gates.push_back(icon_at((squares[c].x + squares[d].x) / 2, (squares[c].y + squares[d].y) / 2));
        }
    }
    return gates;
}

//  A yellow disc with two arrows up.
std::vector<MinimapIcon> read_lifts(const MapPixels& pixels){
    std::vector<MinimapIcon> lifts;
    for (const Blob& blob : find_blobs([&](int x, int y){
        const Rgb color = pixels.rgb(x, y);
        return color.r > 195 && color.g > 180 && color.b < 175 && color.r - color.b > 70 && color.r - color.g < 45 && color.g - color.r < 10;
    })){
        //  27 to 35 pixels, 0.75 to 0.81 of them yellow. One that the rim cuts off is
        //  22 wide, and the marker of a mission 42.
        const bool disc = blob.width >= 25 && blob.width <= 38 && blob.height >= 25 && blob.height <= 38 &&
            blob.pixels * 10 >= blob.width * blob.height * 6;
        if (disc){
            lifts.push_back(icon_at(blob.x, blob.y));
        }
    }
    return lifts;
}

} // namespace


double MinimapMission::bearing() const{
    return degrees_of(east, south);
}

double MinimapMission::distance() const{
    return std::hypot(east, south);
}


std::optional<MinimapView> read_minimap(const ImageViewRGB32& screen){
    if (screen.width() < 640 || screen.height() < 360){
        return std::nullopt;
    }
    const MapPixels as_shown(screen);
    const MapShows shows = map_shows(as_shown);
    if (shows == MapShows::NOT){
        return std::nullopt;
    }
    const Palette* const found = find_palette(as_shown, shows != MapShows::NIGHT, shows != MapShows::DAY);
    if (found == nullptr){
        return std::nullopt;
    }
    const Palette& palette = *found;
    //  The ground is read from the picture as it is, because a card cuts off its
    //  bright colors. For the lines and the icons there is nothing to cut off.
    const MapPixels pixels = palette.plain ? MapPixels(as_shown) : as_shown.without(palette.card);

    std::optional<MinimapView> result(std::in_place);
    MinimapView& map = *result;
    map.night = palette.night;

    MarkerFound marker;
    map.mission = read_mission({pixels, as_shown, palette}, marker);
    if (shows == MapShows::ARROW_ONLY && !covers_north(marker)){
        return std::nullopt;
    }

    //  The view's blue per cell; negative where the ground does not read.
    std::vector<double> view((size_t)MinimapView::SIDE * MinimapView::SIDE, -1);
    std::vector<std::pair<int, int>> water;
    constexpr double CLEAR_OF_GLOW = 38;
    const bool street_white = is_street_white(palette);
    int rim_cells = 0;
    int glowing = 0;
    int white = 0;
    for (int south = -MinimapView::RADIUS; south <= MinimapView::RADIUS; south++){
        for (int east = -MinimapView::RADIUS; east <= MinimapView::RADIUS; east++){
            const size_t index = (size_t)(south + MinimapView::RADIUS) * MinimapView::SIDE + (size_t)(east + MinimapView::RADIUS);
            map.ground[index] = MinimapGround::UNKNOWN;
            const int x = CENTER_X + east * PIXELS_PER_METRE;
            const int y = CENTER_Y + south * PIXELS_PER_METRE;
            const double radius = std::hypot(east, south);
            const bool at_arrow = radius < 9;
            const bool at_north = std::abs(x - CENTER_X) < 16 && y < 84;
            const bool at_marker = marker.score > 0 && std::abs(x - marker.x) < 34 && y > marker.y - 32 && y < marker.y + TAIL_LENGTH + 4;
            if (radius > MinimapView::RADIUS || at_arrow || at_north || at_marker){
                continue;
            }
            const Rgb color = pixels.rgb(x, y);
            const Rgb color_shown = as_shown.rgb(x, y);
            const bool glow = is_glow(color_shown, palette);
            if (radius > MinimapView::RADIUS - 6){
                rim_cells++;
                glowing += glow;
                white += is_as_white_as_glow(color_shown, palette);
            }
            if (glow){
                continue;
            }
            GroundRead read = read_ground(color_shown, palette);
            if (is_fence(color)){
                read.ground = MinimapGround::FENCE;
            }else if (read.ground == MinimapGround::UNKNOWN && is_zone_green(color)){
                map.ground[index] = MinimapGround::ZONE;
                continue;
            }
            map.ground[index] = read.ground;
            if (!map.night && is_water(color_shown, read.error, palette)){
                water.emplace_back(east, south);
            }
            if (read.ground != MinimapGround::UNKNOWN && read.ground != MinimapGround::LINE && read.ground != MinimapGround::FENCE){
                view[index] = read.view;
            }
        }
    }
    map.camera = read_camera(view, map.night);

    for (const auto& [east, south] : water){
        constexpr double HALF_VIEW = 40;
        if (map.camera && std::abs(std::remainder(degrees_of(east, south) - *map.camera, 360.0)) < HALF_VIEW){
            continue;
        }
        map.ground[(size_t)(south + MinimapView::RADIUS) * MinimapView::SIDE + (size_t)(east + MinimapView::RADIUS)] = MinimapGround::WATER;
    }

    //  The glow colors the ground under it: only what is well inside it counts. With a glow
    //  0.30 to 0.62 of the rim is white, also with the colors of a card that is not quite the
    //  right one, and without one 0.18 at most. Where the streets are white too, it is 0.57
    //  to 0.86 with a glow and 0.42 at most without.
    if (rim_cells > 0 && (glowing > rim_cells / 4 || (street_white && white > rim_cells / 2))){
        for (int south = -MinimapView::RADIUS; south <= MinimapView::RADIUS; south++){
            for (int east = -MinimapView::RADIUS; east <= MinimapView::RADIUS; east++){
                if (std::hypot(east, south) > CLEAR_OF_GLOW){
                    map.ground[(size_t)(south + MinimapView::RADIUS) * MinimapView::SIDE + (size_t)(east + MinimapView::RADIUS)] = MinimapGround::UNKNOWN;
                }
            }
        }
    }

    map.gates = read_gates(pixels, is_green_fence);
    for (const MinimapIcon& gate : read_gates(pixels, is_red_fence)){
        map.gates.push_back(gate);
    }
    map.lifts = read_lifts(pixels);

    //  On a dark card the edge of the arrow is too dark for its detector, which asks for
    //  250 pixels: 217 to 284 are left. With the colors corrected it sees 269 to 341.
    DirectionArrowDetector arrow;
    if ((!palette.plain && arrow.detect(pixels.as_screen())) || arrow.detect(screen)){
        map.player = arrow.detected_angle_deg();
    }
    return result;
}


MinimapDetector::MinimapDetector(Color color)
    : m_color(color)
{}

void MinimapDetector::make_overlays(VideoOverlaySet& items) const{
    constexpr double RADIUS = MinimapView::RADIUS * PIXELS_PER_METRE;
    items.add(m_color, ImageFloatBox((CENTER_X - RADIUS) / 1920, (CENTER_Y - RADIUS) / 1080, 2 * RADIUS / 1920, 2 * RADIUS / 1080));
}

bool MinimapDetector::detect(const ImageViewRGB32& screen){
    if (screen.width() < 640 || screen.height() < 360){
        return false;
    }
    const MapPixels pixels(screen);
    switch (map_shows(pixels)){
    case MapShows::NOT:
        return false;
    case MapShows::DAY:
        return find_palette(pixels, true, false) != nullptr;
    case MapShows::NIGHT:
        return find_palette(pixels, false, true) != nullptr;
    case MapShows::ARROW_ONLY:
        return read_minimap(screen).has_value();
    }
    return false;
}



} // namespace PokemonLZA
} // namespace NintendoSwitch
} // namespace PokemonAutomation
