/*  PokemonSwSh AutoStory: the board that counts the Wooloo of Turffield's Gym
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <stddef.h>
#include <stdint.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <optional>
#include <string>
#include <vector>
#include <opencv2/core.hpp>
#include <opencv2/imgproc.hpp>
#include "PokemonSwSh_AutoStoryImage.h"
#include "PokemonSwSh_AutoStoryWoolooScreens.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{

using namespace StoryImage;


namespace{


//  The count that finishes a pen, and the only one that stands behind the
//  slash.
constexpr size_t PEN_TOTAL = 20;

//
//  Where the board may be: its place and size change with the distance of the
//  player.
//
//  The panel between the lamps is about 20/5/0 near by and 28/6/3 far away.
constexpr uint32_t PANEL_MIN = 0xff000000;
constexpr uint32_t PANEL_MAX = 0xff502828;
constexpr double MIN_PANEL_AREA = 300;
//  Shadows are larger.
constexpr double MAX_PANEL_SIDE = 700;
//  Width over height. The panel looks about square from right beside it.
constexpr double MIN_PANEL_ASPECT = 0.8;
constexpr double MIN_PANEL_FILL = 0.2;
//  On a capture card with much contrast, the shadows of more things are as dark.
constexpr size_t MAX_PANELS = 8;
//  What is looked at around it.
constexpr double PANEL_MARGIN = 0.15;
constexpr int PANEL_MARGIN_PX = 4;

//
//  What is lit on it, in brightnesses from 0 to 255
//
//  The panel is as dark as the darkest pixels around it, or this much brighter.
constexpr double DARKEST = 0.05;
constexpr int DARK_ABOVE_DARKEST = 30;
//  A lit pixel is at least this far from the panel to the brightest pixels that
//  it encloses. Without contrast between them, nothing is lit. The lamps are not
//  equally bright from far away: the lower parts are for a board that cannot be
//  read with the first one.
constexpr double BRIGHTEST = 0.99;
constexpr int MIN_CONTRAST = 50;
constexpr std::array<double, 3> LIT_FROM{0.5, 0.4, 0.3};

//
//  Its digits
//
//  Lamps with up to twice this many pixels between them are joined.
constexpr int MAX_CLOSE = 4;
//  "17/20"
constexpr size_t GLYPHS = 5;
constexpr int MIN_GLYPH_HEIGHT = 12;
//  Parts of the height of the tallest one. What is smaller than the first is
//  no digit, and what is left has to be about as tall as each other.
constexpr double MIN_GLYPH_SHARE = 0.6;
constexpr double MIN_DIGIT_SHARE = 0.8;
//  How much further the slash leans than the digits, in pixels to the side for
//  each pixel up.
constexpr double MIN_SLASH_LEAN = 0.12;
constexpr double LEAN_STEP = 0.025;
constexpr int LEAN_STEPS = 24;
//  A 1 is narrow for its height, and next to the widest digit.
constexpr double MAX_ONE_ASPECT = 0.2;
constexpr double MAX_ONE_WIDTH = 0.6;
//  How much of a segment is lit when it is on, and when it is off.
constexpr double SEGMENT_ON = 0.4;
constexpr double SEGMENT_OFF = 0.22;


//  A brightness for each pixel, or 1 for the pixels that belong to something
//  and 0 for the others.
struct Picture{
    int w = 0;
    int h = 0;
    std::vector<uint8_t> pixels = {};

    Picture() = default;
    Picture(int width, int height)
        : w(width)
        , h(height)
        , pixels((size_t)width * (size_t)height)
    {}
    uint8_t* row(int y){
        return pixels.data() + (size_t)y * (size_t)w;
    }
    const uint8_t* row(int y) const{
        return pixels.data() + (size_t)y * (size_t)w;
    }
};

//  OpenCV works on the pixels of the picture itself.
cv::Mat mat_of(Picture& picture){
    return cv::Mat(picture.h, picture.w, CV_8UC1, picture.pixels.data());
}

//  The blobs of the pixels that are not 0.
struct NumberedBlobs{
    //  0 is everything else.
    int count = 0;
    //  The number of the blob of each pixel, and the box of each blob.
    cv::Mat numbers;
    cv::Mat boxes;

    NumberedBlobs(Picture picture, bool diagonals){
        cv::Mat centers;
        count = cv::connectedComponentsWithStats(mat_of(picture), numbers, boxes, centers, diagonals ? 8 : 4, CV_32S);
    }
    int height(int number) const{
        return boxes.at<int>(number, cv::CC_STAT_HEIGHT);
    }
};


class Brightnesses{
public:
    void add(uint8_t brightness){
        m_counts[brightness]++;
        m_total++;
    }
    bool empty() const{
        return m_total == 0;
    }
    //  The brightness that this part of the pixels does not reach.
    int at(double part) const{
        const size_t rank = m_total == 0 ? 0 : (size_t)(part * (double)(m_total - 1));
        size_t seen = 0;
        for (size_t c = 0; c < m_counts.size(); c++){
            seen += m_counts[c];
            if (seen > rank){
                return (int)c;
            }
        }
        return (int)m_counts.size() - 1;
    }
private:
    std::array<size_t, 256> m_counts = {};
    size_t m_total = 0;
};


//
//  The panel
//

//  Something dark that may be the panel.
struct Candidate{
    Box box;
    //  The dark blob in this box. The last column and row are part of it.
    int left;
    int top;
    int right;
    int bottom;
};

Candidate candidate_from(const Blob& blob){
    const int x = (int)blob.x;
    const int y = (int)blob.y;
    const int w = (int)blob.w;
    const int h = (int)blob.h;
    const int margin_x = (int)(PANEL_MARGIN * w) + PANEL_MARGIN_PX;
    const int margin_y = (int)(PANEL_MARGIN * h) + PANEL_MARGIN_PX;
    const int x0 = std::max(0, x - margin_x);
    const int y0 = std::max(0, y - margin_y);
    const int x1 = std::min(FRAME_WIDTH, x + w + margin_x);
    const int y1 = std::min(FRAME_HEIGHT, y + h + margin_y);
    return Candidate{
        .box = {x0, y0, x1 - x0, y1 - y0},
        .left = x - x0,
        .top = y - y0,
        .right = x - x0 + w - 1,
        .bottom = y - y0 + h - 1,
    };
}

//  The largest first.
std::vector<Candidate> find_candidates(const ImageViewRGB32& frame){
    std::vector<Blob> blobs = find_blobs(
        frame, Box{0, 0, FRAME_WIDTH, FRAME_HEIGHT}, PANEL_MIN, PANEL_MAX, MIN_PANEL_AREA
    );
    std::erase_if(blobs, [](const Blob& blob){
        return blob.w < MIN_PANEL_ASPECT * blob.h
            || blob.fill() < MIN_PANEL_FILL
            || std::max(blob.w, blob.h) > MAX_PANEL_SIDE;
    });
    std::stable_sort(blobs.begin(), blobs.end(), [](const Blob& a, const Blob& b){
        return a.area > b.area;
    });
    std::vector<Candidate> ret;
    for (size_t c = 0; c < std::min(blobs.size(), MAX_PANELS); c++){
        ret.emplace_back(candidate_from(blobs[c]));
    }
    return ret;
}

//  In pixels of 1920 x 1080, whatever the size of the frame is: the sizes of
//  the digits below are in them.
Picture read_grey(const ImageViewRGB32& frame, const Box& box){
    const ImageViewRGB32 image = part(frame, box);
    if (!image){
        return Picture();
    }
    //  OpenCV only reads from it.
    cv::Mat pixels(
        (int)image.height(), (int)image.width(), CV_8UC4,
        const_cast<uint32_t*>(image.data()), image.bytes_per_row()
    );
    const cv::Size size(
        std::max(1, (int)std::lround((double)image.width() * FRAME_WIDTH / (double)frame.width())),
        std::max(1, (int)std::lround((double)image.height() * FRAME_HEIGHT / (double)frame.height()))
    );
    if (pixels.size() != size){
        cv::Mat resized;
        cv::resize(pixels, resized, size, 0, 0, cv::INTER_AREA);
        pixels = resized;
    }
    Picture ret(size.width, size.height);
    cv::Mat grey = mat_of(ret);
    cv::cvtColor(pixels, grey, cv::COLOR_BGRA2GRAY);
    return ret;
}

//  The dark pixels that touch each other, with the most of them in the blob.
//  They go around the lit ones. The light wood around the board is no part of
//  it. Empty: there are none.
Picture find_panel(const Picture& grey, const Candidate& candidate){
    if (grey.pixels.empty()){
        return Picture();
    }
    Brightnesses all;
    for (uint8_t brightness : grey.pixels){
        all.add(brightness);
    }
    const int limit = all.at(DARKEST) + DARK_ABOVE_DARKEST;
    Picture ret(grey.w, grey.h);
    for (size_t c = 0; c < grey.pixels.size(); c++){
        ret.pixels[c] = grey.pixels[c] <= limit;
    }

    const NumberedBlobs blobs(ret, false);
    std::vector<size_t> inside((size_t)blobs.count);
    for (int y = candidate.top; y <= std::min(candidate.bottom, grey.h - 1); y++){
        const int* numbers = blobs.numbers.ptr<int>(y);
        for (int x = candidate.left; x <= std::min(candidate.right, grey.w - 1); x++){
            inside[(size_t)numbers[x]]++;
        }
    }
    inside[0] = 0;
    const auto most = std::max_element(inside.begin(), inside.end());
    if (*most == 0){
        return Picture();
    }
    const int panel = (int)(most - inside.begin());
    for (int y = 0; y < ret.h; y++){
        const int* numbers = blobs.numbers.ptr<int>(y);
        uint8_t* pixels = ret.row(y);
        for (int x = 0; x < ret.w; x++){
            pixels[x] = numbers[x] == panel;
        }
    }
    return ret;
}

struct Range{
    int first = std::numeric_limits<int>::max();
    int last = -1;

    void add(int value){
        first = std::min(first, value);
        last = std::max(last, value);
    }
    bool encloses(int value) const{
        return first < value && value < last;
    }
};

//  What the panel encloses, and how bright the panel and its lamps are.
struct Enclosed{
    Picture shape;
    int unlit;
    int brightest;
};
//  None: nothing there is lit.
std::optional<Enclosed> find_enclosed(const Picture& grey, const Candidate& candidate){
    const Picture panel = find_panel(grey, candidate);
    if (panel.pixels.empty()){
        return std::nullopt;
    }

    std::vector<Range> rows((size_t)grey.h);
    std::vector<Range> columns((size_t)grey.w);
    Brightnesses unlit;
    for (int y = 0; y < grey.h; y++){
        for (int x = 0; x < grey.w; x++){
            if (panel.row(y)[x] != 0){
                rows[(size_t)y].add(x);
                columns[(size_t)x].add(y);
                unlit.add(grey.row(y)[x]);
            }
        }
    }

    Picture shape(grey.w, grey.h);
    Brightnesses enclosed;
    for (int y = 0; y < grey.h; y++){
        for (int x = 0; x < grey.w; x++){
            if (panel.row(y)[x] == 0 && rows[(size_t)y].encloses(x) && columns[(size_t)x].encloses(y)){
                shape.row(y)[x] = 1;
                enclosed.add(grey.row(y)[x]);
            }
        }
    }
    const int low = unlit.at(0.5);
    const int high = enclosed.at(BRIGHTEST);
    if (enclosed.empty() || high - low < MIN_CONTRAST){
        return std::nullopt;
    }
    return Enclosed{std::move(shape), low, high};
}

Picture read_lit(const Picture& grey, const Enclosed& enclosed, double lit_from){
    Picture ret = enclosed.shape;
    const int limit = enclosed.unlit + (int)std::ceil(lit_from * (enclosed.brightest - enclosed.unlit));
    for (size_t c = 0; c < ret.pixels.size(); c++){
        if (grey.pixels[c] < limit){
            ret.pixels[c] = 0;
        }
    }
    return ret;
}


//
//  The digits: a narrow seven-segment face that leans with the angle that the
//  board is seen from.
//

//  Fills the gaps of up to twice this distance between what is lit.
Picture closed(Picture lit, int distance){
    if (distance > 0){
        const int side = 2 * distance + 1;
        cv::Mat pixels = mat_of(lit);
        cv::morphologyEx(pixels, pixels, cv::MORPH_CLOSE, cv::Mat::ones(side, side, CV_8UC1));
    }
    return lit;
}


struct Pixel{
    int x;
    int y;
};

class Glyph{
public:
    Glyph(const NumberedBlobs& blobs, int number){
        const int left = blobs.boxes.at<int>(number, cv::CC_STAT_LEFT);
        const int top = blobs.boxes.at<int>(number, cv::CC_STAT_TOP);
        const int width = blobs.boxes.at<int>(number, cv::CC_STAT_WIDTH);
        m_columns = {left, left + width - 1};
        m_rows = {top, top + blobs.height(number) - 1};
        m_row_edges.resize((size_t)height());
        for (int y = m_rows.first; y <= m_rows.last; y++){
            const int* numbers = blobs.numbers.ptr<int>(y);
            for (int x = m_columns.first; x <= m_columns.last; x++){
                if (numbers[x] == number){
                    m_pixels.emplace_back(Pixel{x, y});
                    m_row_edges[(size_t)(y - m_rows.first)].add(x);
                }
            }
        }
    }

    const std::vector<Pixel>& pixels() const{
        return m_pixels;
    }
    const Range& columns() const{
        return m_columns;
    }
    const Range& rows() const{
        return m_rows;
    }
    int height() const{
        return m_rows.last - m_rows.first + 1;
    }

    //  Where a pixel goes when the glyph is set upright.
    double upright_x(int x, int y, double lean) const{
        return x + lean * (y - m_rows.last);
    }
    struct Span{
        double left;
        double right;
        double width() const{
            return right - left;
        }
    };
    Span upright_span(double lean) const{
        Span ret{std::numeric_limits<double>::infinity(), -std::numeric_limits<double>::infinity()};
        for (int y = m_rows.first; y <= m_rows.last; y++){
            const Range& edges = m_row_edges[(size_t)(y - m_rows.first)];
            ret.left = std::min(ret.left, upright_x(edges.first, y, lean));
            ret.right = std::max(ret.right, upright_x(edges.last, y, lean));
        }
        return ret;
    }
    double upright_width(double lean) const{
        return upright_span(lean).width() + 1;
    }

    //  The lean that makes it the narrowest.
    double find_lean() const{
        double ret = 0;
        double narrowest = std::numeric_limits<double>::infinity();
        for (int step = -LEAN_STEPS; step <= LEAN_STEPS; step++){
            const double width = upright_span(step * LEAN_STEP).width();
            if (width < narrowest){
                narrowest = width;
                ret = step * LEAN_STEP;
            }
        }
        return ret;
    }

private:
    std::vector<Pixel> m_pixels;
    Range m_columns;
    Range m_rows;
    //  Its first and last pixel of each row.
    std::vector<Range> m_row_edges;
};

//  From left to right: two digits, the slash and two digits. Empty: something
//  else is lit, or a part of them is cut off.
std::vector<Glyph> find_glyphs(const Picture& lit){
    const NumberedBlobs blobs(lit, true);
    int tallest = 0;
    for (int c = 1; c < blobs.count; c++){
        tallest = std::max(tallest, blobs.height(c));
    }
    std::vector<int> tall;
    for (int c = 1; c < blobs.count; c++){
        if ((double)blobs.height(c) / tallest >= MIN_GLYPH_SHARE){
            tall.push_back(c);
        }
    }
    if (tall.size() != GLYPHS){
        return {};
    }

    std::vector<Glyph> ret;
    for (int number : tall){
        const Glyph& glyph = ret.emplace_back(blobs, number);
        const bool cut_off =
            glyph.columns().first == 0 || glyph.columns().last == lit.w - 1 ||
            glyph.rows().first == 0 || glyph.rows().last == lit.h - 1;
        if (cut_off || glyph.height() < MIN_GLYPH_HEIGHT || (double)glyph.height() / tallest < MIN_DIGIT_SHARE){
            return {};
        }
    }
    std::stable_sort(ret.begin(), ret.end(), [](const Glyph& a, const Glyph& b){
        return a.columns().first < b.columns().first;
    });
    return ret;
}


//  Parts of the width or the height of a digit.
struct Band{
    double from;
    double until;

    bool contains(double value) const{
        return from <= value && value < until;
    }
    double size() const{
        return until - from;
    }
};
struct Segment{
    char name;
    Band across;
    Band down;
};
constexpr Band LEFT{0, 0.3};
constexpr Band CENTER{0.25, 0.75};
constexpr Band RIGHT{0.7, 1};
constexpr Band UPPER{0.2, 0.4};
constexpr Band LOWER{0.6, 0.8};
constexpr std::array<Segment, 7> SEGMENTS{{
    {'a', CENTER, {0, 0.15}},
    {'b', RIGHT, UPPER},
    {'c', RIGHT, LOWER},
    {'d', CENTER, {0.85, 1}},
    {'e', LEFT, LOWER},
    {'f', LEFT, UPPER},
    {'g', CENTER, {0.42, 0.58}},
}};

//  The segments that are lit. This board's 7 has a short stroke down at its
//  left, and its 9 may lack the bottom.
struct Face{
    const char* lit;
    size_t digit;
};
constexpr std::array<Face, 11> FACES{{
    {"abcdef-", 0},
    {"ab-de-g", 2},
    {"abcd--g", 3},
    {"-bc--fg", 4},
    {"a-cd-fg", 5},
    {"a-cdefg", 6},
    {"abc----", 7},
    {"abc--f-", 7},
    {"abcdefg", 8},
    {"abcd-fg", 9},
    {"abc--fg", 9},
}};

//  Empty: a segment is neither clearly on nor clearly off.
std::string lit_segments(const Glyph& glyph, double lean){
    const double left = glyph.upright_span(lean).left;
    const double width = glyph.upright_width(lean);
    const double height = glyph.height();
    std::array<size_t, SEGMENTS.size()> lit{};
    for (const Pixel& pixel : glyph.pixels()){
        const double across = (glyph.upright_x(pixel.x, pixel.y, lean) - left) / width;
        const double down = (pixel.y - glyph.rows().first + 0.5) / height;
        for (size_t c = 0; c < SEGMENTS.size(); c++){
            if (SEGMENTS[c].across.contains(across) && SEGMENTS[c].down.contains(down)){
                lit[c]++;
            }
        }
    }

    std::string ret;
    for (size_t c = 0; c < SEGMENTS.size(); c++){
        const double all = SEGMENTS[c].across.size() * width * (SEGMENTS[c].down.size() * height);
        const double share = (double)lit[c] / all;
        if (share >= SEGMENT_ON){
            ret += SEGMENTS[c].name;
        }else if (share <= SEGMENT_OFF){
            ret += '-';
        }else{
            return "";
        }
    }
    return ret;
}

std::optional<size_t> read_digit(const Glyph& glyph, double lean, double widest){
    const double width = glyph.upright_width(lean);
    if (width / glyph.height() <= MAX_ONE_ASPECT && width <= MAX_ONE_WIDTH * widest){
        return 1;
    }
    const std::string segments = lit_segments(glyph, lean);
    for (const Face& face : FACES){
        if (segments == face.lit){
            return face.digit;
        }
    }
    return std::nullopt;
}

std::optional<StoryWoolooCount> read_glyphs(std::vector<Glyph> glyphs){
    if (glyphs.size() != GLYPHS){
        return std::nullopt;
    }
    const double slash_lean = glyphs[GLYPHS / 2].find_lean();
    glyphs.erase(glyphs.begin() + (ptrdiff_t)(GLYPHS / 2));

    std::array<double, GLYPHS - 1> leans{};
    std::transform(glyphs.begin(), glyphs.end(), leans.begin(), [](const Glyph& glyph){
        return glyph.find_lean();
    });
    std::sort(leans.begin(), leans.end());
    const double lean = (leans[1] + leans[2]) / 2;
    if (slash_lean - lean < MIN_SLASH_LEAN){
        return std::nullopt;
    }

    double widest = 0;
    for (const Glyph& glyph : glyphs){
        widest = std::max(widest, glyph.upright_width(lean));
    }
    std::array<size_t, GLYPHS - 1> digits{};
    for (size_t c = 0; c < digits.size(); c++){
        const std::optional<size_t> digit = read_digit(glyphs[c], lean, widest);
        if (!digit){
            return std::nullopt;
        }
        digits[c] = *digit;
    }
    return StoryWoolooCount{
        .herded = digits[0] * 10 + digits[1],
        .total = digits[2] * 10 + digits[3],
    };
}


std::optional<StoryWoolooCount> read_candidate(const ImageViewRGB32& frame, const Candidate& candidate){
    const Picture grey = read_grey(frame, candidate.box);
    const std::optional<Enclosed> enclosed = find_enclosed(grey, candidate);
    if (!enclosed){
        return std::nullopt;
    }
    for (const double lit_from : LIT_FROM){
        const Picture lit = read_lit(grey, *enclosed, lit_from);
        //  Near by the lamps stand apart from each other.
        for (int distance = 0; distance <= MAX_CLOSE; distance++){
            const std::optional<StoryWoolooCount> count = read_glyphs(find_glyphs(closed(lit, distance)));
            if (count){
                return count;
            }
        }
    }
    return std::nullopt;
}


}   //  namespace


std::optional<StoryWoolooCount> read_wooloo_board(const ImageViewRGB32& frame){
    std::optional<StoryWoolooCount> ret;
    for (const Candidate& candidate : find_candidates(frame)){
        const std::optional<StoryWoolooCount> count = read_candidate(frame, candidate);
        if (!count){
            continue;
        }
        //  Two boards, or one of them is read wrong.
        if (ret && *ret != *count){
            return std::nullopt;
        }
        ret = count;
    }
    if (!ret || ret->total != PEN_TOTAL || ret->herded > PEN_TOTAL){
        return std::nullopt;
    }
    return ret;
}



}
}
}
