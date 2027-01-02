/*  PokemonLZA - Distortion reader
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 */

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <numbers>
#include <utility>
#include <vector>
#include "Common/Cpp/Color.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonTools/OCR/OCR_NumberReader.h"
#include "PokemonLZA_DistortionReader.h"
#include "PokemonLZA_TrackedMissionReader.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{


namespace{

//  All places are in pixels of a 1080p screen.
constexpr int WIDTH = 1920;
constexpr int HEIGHT = 1080;
constexpr double MIDDLE_X = 960;
constexpr double MIDDLE_Y = 540;

//  Under this the map begins.
constexpr int HEADER_BOTTOM = 104;

constexpr double METRES_PER_PIXEL_WIDE = 0.625;
constexpr double METRES_PER_PIXEL_MIDDLE = 0.3125;
constexpr double METRES_PER_PIXEL_CLOSE = 0.1414;

double to_radians(double degrees){
    return degrees * std::numbers::pi / 180;
}
double to_degrees(double radians){
    return radians * 180 / std::numbers::pi;
}
double normalized(double angle){
    angle = std::fmod(angle, 360.0);
    return angle < 0 ? angle + 360 : angle;
}

class Picture{
public:
    explicit Picture(const ImageViewRGB32& screen)
        : m_screen(screen)
        , m_scale_x((double)screen.width() / WIDTH)
        , m_scale_y((double)screen.height() / HEIGHT)
    {}

    static bool usable(const ImageViewRGB32& screen){
        return screen && screen.width() >= 1280 && screen.height() >= 700;
    }
    static bool has(double x, double y){
        return x >= 0 && y >= 0 && x < WIDTH && y < HEIGHT;
    }
    //  Black outside the picture.
    Color at(double x, double y) const{
        if (!has(x, y)){
            return COLOR_BLACK;
        }
        const double column = (x + 0.5) * m_scale_x;
        const double row = (y + 0.5) * m_scale_y;
        if (m_scale_x >= 1){
            return pixel((int)column, (int)row);
        }
        //  A star of an icon is only three pixels wide at 720p, so between the pixels of a small
        //  picture the color is a mix of them.
        const int left = (int)std::floor(column - 0.5);
        const int top = (int)std::floor(row - 0.5);
        const double right_share = column - 0.5 - left;
        const double bottom_share = row - 0.5 - top;
        const Color colors[] = {pixel(left, top), pixel(left + 1, top), pixel(left, top + 1), pixel(left + 1, top + 1)};
        const double shares[] = {
            (1 - right_share) * (1 - bottom_share), right_share * (1 - bottom_share),
            (1 - right_share) * bottom_share, right_share * bottom_share,
        };
        double red = 0.5;
        double green = 0.5;
        double blue = 0.5;
        for (size_t c = 0; c < 4; c++){
            red += shares[c] * colors[c].red();
            green += shares[c] * colors[c].green();
            blue += shares[c] * colors[c].blue();
        }
        return Color((uint8_t)red, (uint8_t)green, (uint8_t)blue);
    }

private:
    Color pixel(int x, int y) const{
        return Color(m_screen.pixel(
            (size_t)std::clamp(x, 0, (int)m_screen.width() - 1),
            (size_t)std::clamp(y, 0, (int)m_screen.height() - 1)
        ));
    }

    const ImageViewRGB32& m_screen;
    double m_scale_x;
    double m_scale_y;
};

int brightest(Color color){
    return std::max({color.red(), color.green(), color.blue()});
}
int darkest(Color color){
    return std::min({color.red(), color.green(), color.blue()});
}


struct Point{
    double x = 0;
    double y = 0;
};

Point polar(double degrees_from_right, double radius){
    const double angle = to_radians(degrees_from_right);
    return {radius * std::cos(angle), radius * std::sin(angle)};
}

//
//  The icon of a distortion: a black disc with a sign in the middle and a ring around it. Three
//  parts of the ring have the color of the sign, the three between them are gray. Under it a black
//  strip with five small stars.
//

enum class IconColor{
    NONE,
    GREEN,
    RED,
    YELLOW,
};

IconColor icon_color(Color color){
    const int r = color.red();
    const int g = color.green();
    const int b = color.blue();
    //  (182, 215, 78) to (206, 255, 30), and (255, 240, 48) to (255, 255, 126).
    if (g > 145 && g - b > 75 && r > b + 45){
        return
            100 * r >= 93 * g ? (r > 185 && 100 * g > 84 * r ? IconColor::YELLOW : IconColor::NONE) :
            100 * r >= 60 * g ? IconColor::GREEN : IconColor::NONE;
    }
    //  (222, 26, 109) to (255, 18, 150). The red of the cursor and of the Pokemon Centers has as
    //  much green as blue.
    if (r > 165 && r - g > 110 && r - b > 50 && b > g + 30){
        return IconColor::RED;
    }
    return IconColor::NONE;
}

//  The middles of the three colored parts of the ring; the gray ones are across from them.
constexpr double PART_ANGLES[] = {270, 150, 30};
constexpr double RING_RADIUS = 24.5;

struct IconPoints{
    std::array<std::vector<Point>, 3> parts;
    std::vector<Point> gray;
    //  Between the sign and the ring.
    std::vector<Point> black;
    std::vector<Point> sign;

    IconPoints(){
        for (size_t c = 0; c < parts.size(); c++){
            for (double angle : {-20., -10., 0., 10., 20.}){
                for (double radius : {23., 24., 25.}){
                    parts[c].push_back(polar(PART_ANGLES[c] + angle, radius));
                }
            }
            for (double angle : {-15., 0., 15.}){
                gray.push_back(polar(PART_ANGLES[c] + 180 + angle, 24));
            }
        }
        for (double angle = 15; angle < 360; angle += 30){
            for (double radius : {15., 18.}){
                black.push_back(polar(angle, radius));
            }
        }
        for (int y = -2; y <= 2; y += 2){
            for (int x = -2; x <= 2; x += 2){
                sign.push_back({(double)x, (double)y});
            }
        }
    }

    static const IconPoints& instance(){
        static const IconPoints points;
        return points;
    }
};

template <typename Matches>
double share(const Picture& picture, double x, double y, const std::vector<Point>& points, Matches&& matches){
    size_t count = 0;
    for (const Point& point : points){
        count += matches(picture.at(x + point.x, y + point.y));
    }
    return (double)count / (double)points.size();
}

struct IconScore{
    //  0 = no icon with its middle here.
    double score = 0;
    //  The three colored parts show; else most of one lies under something.
    bool whole = false;
};

IconScore icon_score(const Picture& picture, double x, double y, IconColor kind){
    const IconPoints& points = IconPoints::instance();
    const auto is_kind = [&](Color color){ return icon_color(color) == kind; };

    std::array<double, 3> parts;
    for (size_t c = 0; c < parts.size(); c++){
        parts[c] = share(picture, x, y, points.parts[c], is_kind);
    }
    const double sum = parts[0] + parts[1] + parts[2];
    std::sort(parts.begin(), parts.end());
    //  Another icon, the cursor or the wing of a place to fly to may hide one of the three.
    if (parts[1] < 0.60 || sum < 1.45){
        return {};
    }
    const double black = share(picture, x, y, points.black, [&](Color color){
        return brightest(color) < 130 && icon_color(color) == IconColor::NONE;
    });
    const double gray = share(picture, x, y, points.gray, [&](Color color){ return brightest(color) < 150; });
    if (black < 0.60 || gray < 0.45){
        return {};
    }
    //  A question mark is white or yellow; the red sign is pink while it shines.
    const double sign = share(picture, x, y, points.sign, [&](Color color){
        return is_kind(color) || (kind != IconColor::GREEN && brightest(color) > 200);
    });
    if (sign < 0.50 && (sum < 2.5 || kind != IconColor::YELLOW)){
        return {};
    }
    return {sum + black + 0.5 * gray + 0.5 * sign, sum > 2};
}

constexpr double STAR_SPACING = 12.1;
constexpr Point FIRST_STAR{-24, 35.6};

//  The black strip with the stars, between and beside them.
bool has_star_strip(const Picture& picture, double x, double y){
    int black = 0;
    for (int gap = 0; gap < 6; gap++){
        for (int down : {-3, 3}){
            const double column = x + FIRST_STAR.x + (gap - 0.5) * STAR_SPACING;
            black += brightest(picture.at(column, y + FIRST_STAR.y + down)) < 110;
        }
    }
    return black >= 9;
}

//  The stars that are lit, from the left. 0 when something lies over them.
int read_stars_at(const Picture& picture, double x, double y, double spacing, double size){
    for (int star = 0; star < 5; star++){
        const double middle = x + spacing * star;
        int red = 0;
        int blue = 0;
        int light = 0;
        for (const Point& point : std::initializer_list<Point>{{0, 0}, {-1, 0}, {1, 0}, {0, -1}, {-0.7, 0.8}, {0.7, 0.8}}){
            const Color color = picture.at(middle + point.x * size, y + point.y * size);
            red += color.red();
            blue += color.blue();
            light += brightest(color);
        }
        if (light < 6 * 120){
            return star;
        }
        if (red < 6 * 150 || red - blue < 6 * 65){
            return 0;
        }
    }
    return 5;
}

//  The stars of an icon are so small that a pixel to the side counts, so the reading that most of
//  the places around it give.
int read_stars(const Picture& picture, double x, double y, double spacing, double size){
    std::array<int, 6> votes{};
    for (double down : {-1., 0., 1.}){
        for (double right : {-1., 0., 1.}){
            votes[(size_t)read_stars_at(picture, x + right, y + down, spacing, size)]++;
        }
    }
    const auto most = std::max_element(votes.begin() + 1, votes.end());
    return *most >= 3 ? (int)(most - votes.begin()) : 0;
}

//  Whether the strip shows as far as the first star that is not lit. An icon that lies over the rest
//  of it may be as black, but it has a light rim, and it is darker than a star that is not lit.
bool stars_show(const Picture& picture, double x, double y, int stars){
    const double first = x + FIRST_STAR.x;
    const double middle = y + FIRST_STAR.y;
    const double last = first + STAR_SPACING * std::min(stars, 4);
    if (!Picture::has(last + STAR_SPACING / 2, middle)){
        return false;
    }
    //  The camera's view is only a veil, the stars show through it.
    const auto is_veil = [](Color color){ return color.blue() >= color.red() + 30 && color.blue() > color.green(); };
    //  Above and below the stars.
    int light = 0;
    for (double column = first - 4; column <= last + STAR_SPACING / 2; column++){
        for (const auto& [row, other] : std::initializer_list<std::pair<double, double>>{{-6.6, -5.6}, {5.4, 6.4}}){
            Color color = picture.at(column, middle + row);
            const Color beside = picture.at(column, middle + other);
            if (brightest(beside) < brightest(color)){
                color = beside;
            }
            light += brightest(color) > 120 && !is_veil(color);
        }
    }
    if (light > 1){
        return false;
    }
    if (stars == 5){
        return true;
    }
    //  A tip of the star beside it may reach into the gap. To the right of the fifth the strip ends.
    const auto brightness = [&](double column){
        int sum = 0;
        for (double down : {-1., 0., 1.}){
            sum += brightest(picture.at(column, middle + down));
        }
        return sum / 3;
    };
    const int star = brightness(last);
    for (double side : {-0.5, 0.5}){
        const double gap = last + side * STAR_SPACING;
        const int darkest_near = std::min({brightness(gap - 1), brightness(gap), brightness(gap + 1)});
        if (star < darkest_near + 8 && !(side > 0 && (stars == 4 || is_veil(picture.at(gap, middle))))){
            return false;
        }
    }
    return true;
}

struct Found{
    double x = 0;
    double y = 0;
    double score = 0;
    DistortionKind kind = DistortionKind::UNKNOWN;
    bool whole = true;
};

//  Of those that lie over each other the one with the best score.
void keep_best(std::vector<Found>& found, const Found& here){
    for (Found& other : found){
        if (std::hypot(other.x - here.x, other.y - here.y) < 30){
            if (here.score > other.score){
                other = here;
            }
            return;
        }
    }
    found.push_back(here);
}


//  An arena: a larger disc, black to its edge, with a gray sign on it that covers about a fifth.
bool is_black(Color color){
    return brightest(color) < 34 && color.blue() < color.red() + 14;
}

double arena_score(const Picture& picture, double x, double y){
    int sign = 0;
    int black = 0;
    int looks = 0;
    for (int down = -24; down <= 24; down += 4){
        for (int right = -24; right <= 24; right += 4){
            if (right * right + down * down > 24 * 24){
                continue;
            }
            const Color color = picture.at(x + right, y + down);
            looks++;
            black += is_black(color);
            sign += darkest(color) > 95 && brightest(color) - darkest(color) < 40;
        }
    }
    if (sign * 100 < 10 * looks || sign * 100 > 50 * looks || black * 100 < 35 * looks){
        return 0;
    }
    int edge = 0;
    int reddish = 0;
    int ring = 0;
    for (double angle = 0; angle < 360; angle += 10){
        const Point inside = polar(angle, 29);
        edge += is_black(picture.at(x + inside.x, y + inside.y));
        for (double radius : {37., 39., 41.}){
            const Point point = polar(angle, radius);
            const Color color = picture.at(x + point.x, y + point.y);
            reddish += color.red() > color.green() + 30 && color.red() > color.blue() + 15;
            ring++;
        }
    }
    if (edge < 31 || reddish * 100 < 12 * ring || reddish * 100 > 85 * ring){
        return 0;
    }
    //  The disc fits best where its black reaches as far on all sides.
    int reach = 0;
    for (double angle = 0; angle < 360; angle += 10){
        const Point point = polar(angle, 32);
        reach += is_black(picture.at(x + point.x, y + point.y));
    }
    return 1 + edge / 36.0 + reach / 36.0;
}


//
//  The arrow.
//

bool is_arrow(Color color){
    //  (0, 160, 255); (24, 140, 211) on a dark card. The camera's view over the map is paler.
    if (color.red() >= 82 || color.green() <= 85 || color.green() <= color.red() + 40 || color.blue() <= 165){
        return false;
    }
    //  A capture card with a high contrast cuts the blue off: (0, 231, 255).
    return color.blue() > color.green() + 42
        || (color.blue() > 250 && color.red() < 40 && color.blue() > color.green() + 12);
}
bool is_cursor(Color color){
    return color.red() > 190 && color.green() < 150 && color.blue() < 150 && color.red() > color.green() + 70;
}

//  Two triangles with a notch between them. The middle of its surface is (0, 0), `ahead` is where
//  it points.
constexpr double ARROW_TIP = 22.5;
constexpr double ARROW_TAIL = 13.5;
constexpr double ARROW_HALF_WIDTH = 17.5;
constexpr double ARROW_NOTCH = 7;

bool in_arrow(double aside, double ahead){
    aside = std::abs(aside);
    return aside * (ARROW_TIP + ARROW_TAIL) <= ARROW_HALF_WIDTH * (ARROW_TIP - ahead)
        && (ahead + ARROW_NOTCH) * ARROW_HALF_WIDTH >= -aside * (ARROW_TAIL - ARROW_NOTCH);
}
//  The player stands this much ahead of that middle.
constexpr double ARROW_PIVOT = 4.5;

struct Blob{
    std::vector<std::pair<int, int>> pixels;
    int min_x = WIDTH;
    int min_y = HEIGHT;
    int max_x = 0;
    int max_y = 0;

    void add(int x, int y){
        pixels.emplace_back(x, y);
        min_x = std::min(min_x, x);
        min_y = std::min(min_y, y);
        max_x = std::max(max_x, x);
        max_y = std::max(max_y, y);
    }
};

//  Everything that has the arrow's color and about its size.
std::vector<Blob> find_arrow_blobs(const Picture& picture){
    std::vector<uint8_t> blue((size_t)WIDTH * HEIGHT);
    for (int y = HEADER_BOTTOM; y < HEIGHT; y++){
        for (int x = 0; x < WIDTH; x++){
            blue[(size_t)y * WIDTH + (size_t)x] = is_arrow(picture.at(x, y));
        }
    }
    std::vector<Blob> blobs;
    std::vector<std::pair<int, int>> open;
    for (int y = HEADER_BOTTOM; y < HEIGHT; y++){
        for (int x = 0; x < WIDTH; x++){
            if (!blue[(size_t)y * WIDTH + (size_t)x]){
                continue;
            }
            Blob blob;
            const auto take = [&](int column, int row){
                if (column < 0 || column >= WIDTH || row < 0 || row >= HEIGHT){
                    return;
                }
                uint8_t& pixel = blue[(size_t)row * WIDTH + (size_t)column];
                if (pixel){
                    pixel = 0;
                    open.emplace_back(column, row);
                }
            };
            take(x, y);
            while (!open.empty()){
                const auto [column, row] = open.back();
                open.pop_back();
                blob.add(column, row);
                take(column - 1, row);
                take(column + 1, row);
                take(column, row - 1);
                take(column, row + 1);
            }
            //  536 pixels, 40 by 40 at most.
            if (blob.pixels.size() >= 230 && blob.pixels.size() <= 720 &&
                blob.max_x - blob.min_x < 46 && blob.max_y - blob.min_y < 46
            ){
                blobs.push_back(std::move(blob));
            }
        }
    }
    return blobs;
}

struct ArrowFit{
    double x = 0;
    double y = 0;
    double heading = 0;
    //  How much of the arrow and of the blue lie over each other.
    double score = 0;
};

ArrowFit fit_arrow(const Picture& picture, const Blob& blob){
    enum : uint8_t{ EMPTY, BLUE, HIDDEN };
    constexpr int MARGIN = 14;
    const int left = blob.min_x - MARGIN;
    const int top = blob.min_y - MARGIN;
    const int width = blob.max_x + MARGIN + 1 - left;
    const int height = blob.max_y + MARGIN + 1 - top;
    std::vector<uint8_t> cells((size_t)width * (size_t)height, EMPTY);
    const auto cell = [&](int x, int y) -> uint8_t&{
        return cells[(size_t)(y - top) * (size_t)width + (size_t)(x - left)];
    };
    //  Under the ring of the cursor, its white edge and its shadow, the arrow may go on.
    constexpr int RING_EDGE = 6;
    for (int y = top; y < top + height; y++){
        for (int x = left; x < left + width; x++){
            if (!is_cursor(picture.at(x, y))){
                continue;
            }
            for (int row = std::max(y - RING_EDGE, top); row <= std::min(y + RING_EDGE, top + height - 1); row++){
                for (int column = std::max(x - RING_EDGE, left); column <= std::min(x + RING_EDGE, left + width - 1); column++){
                    cell(column, row) = HIDDEN;
                }
            }
        }
    }
    double middle_x = 0;
    double middle_y = 0;
    for (const auto& [x, y] : blob.pixels){
        cell(x, y) = BLUE;
        middle_x += x;
        middle_y += y;
    }
    middle_x /= (double)blob.pixels.size();
    middle_y /= (double)blob.pixels.size();

    const auto look = [&](ArrowFit& best, double x, double y, double heading){
        const double sine = std::sin(to_radians(heading));
        const double cosine = std::cos(to_radians(heading));
        int both = 0;
        int either = 0;
        int arrow = 0;
        for (int row = top; row < top + height; row++){
            for (int column = left; column < left + width; column++){
                const double right = column - x;
                const double down = row - y;
                const bool inside = in_arrow(right * cosine + down * sine, right * sine - down * cosine);
                const uint8_t what = cell(column, row);
                arrow += inside;
                if (what != HIDDEN){
                    both += inside && what == BLUE;
                    either += inside || what == BLUE;
                }
            }
        }
        //  Most of it must show.
        const double score = either == 0 || both * 100 < 50 * arrow ? 0 : (double)both / either;
        if (score > best.score + 1e-9){
            best = {x, y, heading, score};
        }
    };
    //  With its notch under the ring the arrow looks much alike at three headings, so the best few
    //  are all followed to their end.
    std::vector<ArrowFit> fits;
    for (double heading = 0; heading < 360; heading += 12){
        ArrowFit best;
        for (double down = -6; down <= 6; down += 3){
            for (double right = -6; right <= 6; right += 3){
                look(best, middle_x + right, middle_y + down, heading);
            }
        }
        fits.push_back(best);
    }
    constexpr size_t FOLLOWED = 8;
    const auto better = [](const ArrowFit& l, const ArrowFit& r){ return l.score > r.score; };
    std::sort(fits.begin(), fits.end(), better);
    fits.resize(FOLLOWED);
    for (ArrowFit& fit : fits){
        for (const auto& [turn, step] : std::initializer_list<std::pair<double, double>>{{4, 1}, {1, 0.5}}){
            for (int round = 0; round < 8; round++){
                const ArrowFit from = fit;
                for (int direction : {-1, 1}){
                    look(fit, from.x, from.y, from.heading + direction * turn);
                    look(fit, from.x + direction * step, from.y, from.heading);
                    look(fit, from.x, from.y + direction * step, from.heading);
                }
                if (fit.score <= from.score){
                    break;
                }
            }
        }
    }
    return *std::min_element(fits.begin(), fits.end(), better);
}

//  The arrow has a white edge. The blue wing of a place to fly to has a dark one.
bool has_white_edge(const Picture& picture, const ArrowFit& fit){
    const double sine = std::sin(to_radians(fit.heading));
    const double cosine = std::cos(to_radians(fit.heading));
    //  From the tip to the two ends of the tail.
    const double length = std::hypot(ARROW_HALF_WIDTH, ARROW_TIP + ARROW_TAIL);
    int white = 0;
    int looks = 0;
    for (double side : {-1., 1.}){
        for (double along = 0.15; along < 0.95; along += 0.1){
            int lightest = 0;
            for (double out : {1.5, 2.5, 3.5}){
                const double aside = side * (along * ARROW_HALF_WIDTH + out * (ARROW_TIP + ARROW_TAIL) / length);
                const double ahead = ARROW_TIP - along * (ARROW_TIP + ARROW_TAIL) + out * ARROW_HALF_WIDTH / length;
                lightest = std::max(lightest, darkest(picture.at(
                    fit.x + ahead * sine + aside * cosine,
                    fit.y - ahead * cosine + aside * sine
                )));
            }
            white += lightest > 125;
            looks++;
        }
    }
    return white * 100 >= 55 * looks;
}

//  The camera's view is a light blue fan over the map, 54 degrees wide and about 100 pixels long,
//  that begins at the player.
std::optional<double> read_camera(const Picture& picture, double x, double y){
    //  Around the arrow when the map has just been opened.
    const bool in_cursor = std::hypot(x - MIDDLE_X, y - MIDDLE_Y) < 14;
    constexpr int STEP = 3;
    constexpr int STEPS = 360 / STEP;
    std::array<double, STEPS> blueness{};
    std::vector<double> looks;
    for (int c = 0; c < STEPS; c++){
        looks.clear();
        for (double radius = 28; radius <= 72; radius += 4){
            if (in_cursor && radius > 37 && radius < 58){
                continue;
            }
            const Point point = polar(c * STEP - 90, radius);
            if (!Picture::has(x + point.x, y + point.y)){
                continue;
            }
            const Color color = picture.at(x + point.x, y + point.y);
            //  Against red, and a little against the green of a Wild Zone. Only the wing of a place
            //  to fly to is bluer than 150.
            const double blue = color.blue() - 0.7 * color.red() - 0.3 * color.green();
            if (blue < 150){
                looks.push_back(blue);
            }
        }
        if (looks.empty()){
            continue;
        }
        std::nth_element(looks.begin(), looks.begin() + (std::ptrdiff_t)(looks.size() / 2), looks.end());
        blueness[(size_t)c] = looks[looks.size() / 2];
    }
    const auto mean = [&](int from, int to){
        double sum = 0;
        for (int c = from; c <= to; c++){
            sum += blueness[(size_t)((c + STEPS) % STEPS)];
        }
        return sum / (to - from + 1);
    };
    std::array<double, STEPS> sorted = blueness;
    std::nth_element(sorted.begin(), sorted.begin() + STEPS / 2, sorted.end());
    const double usual = sorted[STEPS / 2];
    double best = 0;
    double at = 0;
    for (int c = 0; c < STEPS; c++){
        //  24 degrees to both sides, against what is next to it. The bare map between two red icons
        //  is bluer than they are, but not bluer than the rest of the map.
        const double inside = mean(c - 8, c + 8);
        const double beside = std::max({mean(c - 16, c - 10), mean(c + 10, c + 16), usual});
        if (inside - beside > best){
            best = inside - beside;
            at = c;
        }
    }
    if (best < 8){
        return std::nullopt;
    }
    return at * STEP;
}


//
//  The panel.
//

constexpr Point PANEL_SIGN{1425.5, 441};
constexpr double PANEL_RING_RADIUS = 41.5;
constexpr Point PANEL_FIRST_STAR{1376, 510.5};
constexpr double PANEL_STAR_SPACING = 25;

constexpr int PANEL_LEFT = 1290;
constexpr int PANEL_RIGHT = 1910;
constexpr int PANEL_TOP = 170;
constexpr int PANEL_BOTTOM = 910;

std::optional<DistortionKind> find_panel(const Picture& picture){
    //  Dark between the sign and the ring, and between the stars.
    int dark = 0;
    int looks = 0;
    for (double angle = 0; angle < 360; angle += 30){
        const Point point = polar(angle, 29);
        dark += brightest(picture.at(PANEL_SIGN.x + point.x, PANEL_SIGN.y + point.y)) < 120;
        looks++;
    }
    for (int gap = -1; gap < 5; gap++){
        dark += brightest(picture.at(PANEL_FIRST_STAR.x + (gap + 0.5) * PANEL_STAR_SPACING, PANEL_FIRST_STAR.y - 5)) < 120;
        looks++;
    }
    if (dark < looks - 2){
        return std::nullopt;
    }

    std::array<int, 4> colors{};
    int reddish = 0;
    int points = 0;
    for (double angle : PART_ANGLES){
        for (double turn = -24; turn <= 24; turn += 6){
            for (double radius : {-1.5, 0., 1.5}){
                const Point point = polar(angle + turn, PANEL_RING_RADIUS + radius);
                const Color color = picture.at(PANEL_SIGN.x + point.x, PANEL_SIGN.y + point.y);
                colors[(size_t)icon_color(color)]++;
                reddish += color.red() > color.green() + 30 && color.red() > color.blue() + 15;
                points++;
            }
        }
    }
    if (colors[(size_t)IconColor::GREEN] * 100 > 60 * points){
        return DistortionKind::WILD;
    }else if (colors[(size_t)IconColor::RED] * 100 > 60 * points){
        return DistortionKind::BATTLE;
    }else if (colors[(size_t)IconColor::YELLOW] * 100 > 60 * points){
        return DistortionKind::UNKNOWN;
    }else{
        //  The gray sign of an arena.
        int gray = 0;
        for (int y = -20; y <= 20; y += 4){
            for (int x = -20; x <= 20; x += 4){
                const Color color = picture.at(PANEL_SIGN.x + x, PANEL_SIGN.y + y);
                gray += darkest(color) > 110 && brightest(color) - darkest(color) < 40;
            }
        }
        if (gray < 12 || reddish * 100 < 10 * points){
            return std::nullopt;
        }
        return DistortionKind::ARENA;
    }
}

bool is_level_color(Color color){
    return color.red() > 180 && color.green() > 140 && color.red() - color.blue() > 60;
}

//  The digits after "Lv.": they are as high as the "L" and the last ones in the row. The words
//  before them differ from language to language.
int read_panel_level(Logger& logger, const ImageViewRGB32& screen, const Picture& picture){
    constexpr int LEFT = 1530;
    constexpr int RIGHT = 1860;
    constexpr int TOP = 418;
    constexpr int BOTTOM = 506;
    struct Letter{
        int left = 0;
        int right = 0;
        int top = BOTTOM;
        int bottom = TOP;

        int height() const{ return bottom - top; }
    };
    std::vector<Letter> letters;
    bool open = false;
    for (int x = LEFT; x < RIGHT; x++){
        Letter column{x, x};
        for (int y = TOP; y < BOTTOM; y++){
            if (is_level_color(picture.at(x, y))){
                column.top = std::min(column.top, y);
                column.bottom = std::max(column.bottom, y);
            }
        }
        if (column.height() <= 0){
            open = false;
        }else if (open){
            Letter& letter = letters.back();
            letter.right = x;
            letter.top = std::min(letter.top, column.top);
            letter.bottom = std::max(letter.bottom, column.bottom);
        }else{
            letters.push_back(column);
            open = true;
        }
    }
    int highest = 0;
    for (const Letter& letter : letters){
        highest = std::max(highest, letter.height());
    }
    size_t digits = 0;
    while (digits < letters.size() && digits < 3 && letters[letters.size() - 1 - digits].height() * 100 > 85 * highest){
        digits++;
    }
    if (highest < 45 || digits < 2){
        return 0;
    }
    constexpr double EDGE = 5;
    const double from = letters[letters.size() - digits].left - EDGE;
    const double to = letters.back().right + EDGE;
    const ImageFloatBox box{from / WIDTH, (double)TOP / HEIGHT, (to - from) / WIDTH, (double)(BOTTOM - TOP) / HEIGHT};
    const int level = OCR::read_number_waterfill(logger, extract_box_reference(screen, box), 0xffb48c00, 0xffffffff);
    return level >= 10 && level <= 300 ? level : 0;
}

} // namespace


std::vector<Distortion> read_distortions(const ImageViewRGB32& screen){
    std::vector<Distortion> distortions;
    if (!Picture::usable(screen) || !map_header_shows(screen)){
        return distortions;
    }
    const Picture picture(screen);

    std::vector<Found> found;
    const std::array<Point, 3> middles{
        polar(PART_ANGLES[0], RING_RADIUS), polar(PART_ANGLES[1], RING_RADIUS), polar(PART_ANGLES[2], RING_RADIUS),
    };
    constexpr int EDGE = 8;
    for (int y = HEADER_BOTTOM; y < HEIGHT - EDGE; y += 2){
        for (int x = EDGE; x < WIDTH - EDGE; x += 2){
            //  Two of the three parts: most of the screen ends here.
            std::array<IconColor, 3> colors;
            for (size_t c = 0; c < colors.size(); c++){
                colors[c] = icon_color(picture.at(x + middles[c].x, y + middles[c].y));
            }
            const IconColor kind = colors[0] == colors[1] || colors[0] == colors[2] ? colors[0] : colors[1];
            if (kind == IconColor::NONE || (kind != colors[0] && colors[1] != colors[2])){
                continue;
            }
            for (int down = -1; down <= 1; down++){
                for (int right = -1; right <= 1; right++){
                    const IconScore icon = icon_score(picture, x + right, y + down, kind);
                    if (icon.score > 0){
                        keep_best(found, {
                            (double)(x + right), (double)(y + down), icon.score,
                            kind == IconColor::GREEN ? DistortionKind::WILD :
                            kind == IconColor::RED ? DistortionKind::BATTLE : DistortionKind::UNKNOWN,
                            icon.whole,
                        });
                    }
                }
            }
        }
    }
    for (int y = HEADER_BOTTOM; y < HEIGHT - 32; y += 2){
        for (int x = 32; x < WIDTH - 32; x += 2){
            bool black = true;
            for (int c = 0; black && c < 4; c++){
                black = is_black(picture.at(x + (c == 0 ? 29 : c == 1 ? -29 : 0), y + (c == 2 ? 29 : c == 3 ? -29 : 0)));
            }
            if (!black){
                continue;
            }
            const double score = arena_score(picture, x, y);
            if (score > 0){
                keep_best(found, {(double)x, (double)y, score, DistortionKind::ARENA, true});
            }
        }
    }

    const bool panel = find_panel(picture).has_value();
    for (const Found& icon : found){
        if (panel && icon.x > PANEL_LEFT && icon.x < PANEL_RIGHT && icon.y > PANEL_TOP && icon.y < PANEL_BOTTOM){
            continue;
        }
        int stars = icon.kind == DistortionKind::ARENA
            ? 0
            : read_stars(picture, icon.x + FIRST_STAR.x, icon.y + FIRST_STAR.y, STAR_SPACING, 2);
        if (!stars_show(picture, icon.x, icon.y, stars)){
            stars = 0;
        }
        //  Two parts alone are also in letters and in pictures of Pokemon.
        if (!icon.whole && (stars == 0 || !has_star_strip(picture, icon.x, icon.y))){
            continue;
        }
        distortions.push_back({
            icon.kind,
            stars,
            (icon.x + 0.5) / WIDTH,
            (icon.y + 0.5) / HEIGHT,
        });
    }
    std::sort(distortions.begin(), distortions.end(), [](const Distortion& l, const Distortion& r){ return l.y < r.y; });
    return distortions;
}


std::optional<MapArrow> read_map_arrow(const ImageViewRGB32& screen){
    if (!Picture::usable(screen) || !map_header_shows(screen)){
        return std::nullopt;
    }
    const Picture picture(screen);
    ArrowFit best;
    for (const Blob& blob : find_arrow_blobs(picture)){
        const ArrowFit fit = fit_arrow(picture, blob);
        if (fit.score > best.score && has_white_edge(picture, fit)){
            best = fit;
        }
    }
    if (best.score < 0.80){
        return std::nullopt;
    }
    const double x = best.x + ARROW_PIVOT * std::sin(to_radians(best.heading));
    const double y = best.y - ARROW_PIVOT * std::cos(to_radians(best.heading));
    MapArrow arrow;
    arrow.x = (x + 0.5) / WIDTH;
    arrow.y = (y + 0.5) / HEIGHT;
    arrow.heading = normalized(best.heading);
    arrow.camera = read_camera(picture, x, y);
    return arrow;
}


namespace{

//  The middle of the green part of the bar at the top right, which only the city's map has. It is 23
//  pixels high.
std::optional<double> find_zoom_handle(const Picture& picture){
    int top = HEIGHT;
    int bottom = 0;
    int count = 0;
    for (int y = 12; y < 92; y++){
        const auto is_green = [](Color color){
            return color.green() > 150 && color.blue() < 130 && color.red() > 110 && color.green() > color.blue() + 70;
        };
        if (is_green(picture.at(1853, y)) && is_green(picture.at(1855, y))){
            top = std::min(top, y);
            bottom = std::max(bottom, y);
            count++;
        }
    }
    if (count < 18 || count > 30 || bottom - top + 1 > count + 2){
        return std::nullopt;
    }
    return (top + bottom) / 2.0;
}

} // namespace


std::optional<MapZoom> read_map_zoom(const ImageViewRGB32& screen){
    if (!Picture::usable(screen)){
        return std::nullopt;
    }
    const std::optional<double> middle = find_zoom_handle(Picture(screen));
    if (!middle){
        return std::nullopt;
    }
    for (const auto& [at, zoom] : std::initializer_list<std::pair<double, MapZoom>>{
        {32, MapZoom::CLOSE}, {51, MapZoom::MIDDLE}, {70, MapZoom::WIDE},
    }){
        if (std::abs(*middle - at) <= 5){
            return zoom;
        }
    }
    return std::nullopt;
}

double map_width_in_metres(MapZoom zoom){
    return WIDTH * (
        zoom == MapZoom::WIDE ? METRES_PER_PIXEL_WIDE :
        zoom == MapZoom::MIDDLE ? METRES_PER_PIXEL_MIDDLE : METRES_PER_PIXEL_CLOSE
    );
}


double MapDistance::metres() const{
    return std::hypot(right, down);
}
double MapDistance::bearing() const{
    return normalized(to_degrees(std::atan2(right, -down)));
}

MapDistance distance_on_map(const MapArrow& arrow, double x, double y, MapZoom zoom){
    const double width = map_width_in_metres(zoom);
    return {(x - arrow.x) * width, (y - arrow.y) * width * HEIGHT / WIDTH};
}


std::optional<HyperspacePlace> read_hyperspace_place(const ImageViewRGB32& screen){
    if (!Picture::usable(screen) || find_zoom_handle(Picture(screen))){
        return std::nullopt;
    }
    const std::optional<MapArrow> arrow = read_map_arrow(screen);
    if (!arrow){
        return std::nullopt;
    }
    HyperspacePlace place;
    place.arrow = *arrow;
    Point portal{0.5, 0.5};
    double away = 1;
    for (const Distortion& distortion : read_distortions(screen)){
        const double here = std::hypot(distortion.x - 0.5, distortion.y - 0.5);
        if (here < away){
            away = here;
            portal = {distortion.x, distortion.y};
            place.portal_seen = true;
        }
    }
    const MapDistance to_portal = distance_on_map(*arrow, portal.x, portal.y, MapZoom::MIDDLE);
    place.from_portal = {-to_portal.right, -to_portal.down};
    return place;
}


std::optional<DistortionPanel> read_distortion_panel(Logger& logger, const ImageViewRGB32& screen){
    if (!Picture::usable(screen) || !map_header_shows(screen)){
        return std::nullopt;
    }
    const Picture picture(screen);
    const std::optional<DistortionKind> kind = find_panel(picture);
    if (!kind){
        return std::nullopt;
    }
    DistortionPanel panel;
    panel.kind = *kind;
    panel.stars = read_stars(picture, PANEL_FIRST_STAR.x, PANEL_FIRST_STAR.y, PANEL_STAR_SPACING, 4);
    panel.level = read_panel_level(logger, screen, picture);
    return panel;
}


std::optional<bool> read_distortions_only(const ImageViewRGB32& screen){
    if (!Picture::usable(screen) || !map_header_shows(screen)){
        return std::nullopt;
    }
    const Picture picture(screen);
    //  The Minus button in front of it: a white disc with a dark bar.
    for (const Point& point : std::initializer_list<Point>{{56, 1031}, {70, 1031}, {56, 1045}, {70, 1045}}){
        if (darkest(picture.at(point.x, point.y)) <= 205){
            return std::nullopt;
        }
    }
    int bar = 0;
    for (int y = 1033; y <= 1045; y++){
        bar += brightest(picture.at(63, y)) < 130;
    }
    if (bar < 1 || bar > 5){
        return std::nullopt;
    }
    //  The white knob is at one end of the switch. The rest of it is a veil over the map.
    const auto whiteness = [&](double middle){
        int sum = 0;
        for (const Point& point : std::initializer_list<Point>{{0, 0}, {-4, 0}, {4, 0}, {0, -4}, {0, 4}}){
            sum += darkest(picture.at(middle + point.x, 1038.5 + point.y));
        }
        return sum / 5;
    };
    const int left = whiteness(174.5);
    const int right = whiteness(198.5);
    if (std::max(left, right) > 205 && std::abs(left - right) >= 15){
        return right > left;
    }
    return std::nullopt;
}



} // namespace PokemonLZA
} // namespace NintendoSwitch
} // namespace PokemonAutomation
