/*  AIPlaysAll Pokémon on the Nintendo 3DS: is this one shiny? (from pictures)
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include "AIPlaysAll_3DS.h"
#include "AIPlaysAll_3DSPokemonEyes.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace ThreeDS{
namespace Hunts{


namespace{


//  A point stands still when it stays within this over the pictures (the
//  noise of JPEG at a quality of 60 is well below it).
constexpr int STEADY_Y = 28;
constexpr int STEADY_C = 22;
//  Something is drawn at a point when the 3 x 3 points around it differ by
//  this.
constexpr int INK_Y = 36;
constexpr int INK_C = 30;
//  How far from grey a point must be to have a colour.
constexpr int COLOUR = 26;
//  The edge of something with a colour.
constexpr int SOME_COLOUR = 14;
//  So far from grey that a grey point next to it is not taken for the same.
constexpr int STRONG_COLOUR = 48;
//  A thing that is always there does not change its brightness by this.
constexpr int OTHER_Y = 40;

constexpr size_t COLOUR_BINS = 32 * 32;
constexpr size_t GREY_BINS = 16;

int strength(int cb, int cr){
    return std::max(std::abs(cb - 128), std::abs(cr - 128));
}

size_t colour_bin(int y, int cb, int cr){
    if (strength(cb, cr) < SOME_COLOUR){
        return COLOUR_BINS + (size_t)(y >> 4);
    }
    return (size_t)(cb >> 3) * 32 + (size_t)(cr >> 3);
}

enum class Tone{ WARM, COOL, OTHER };
Tone tone_of(int cb, int cr){
    const int b = cb - 128;
    const int r = cr - 128;
    if ((r >= 14 && r > b) || (b <= -20 && r > -14)){
        return Tone::WARM;      //  red, orange, pink, yellow
    }
    if (b >= 14 && b >= r){
        return Tone::COOL;      //  blue, purple
    }
    return Tone::OTHER;         //  green
}

//  The brightness of a picture, "step" pixels for one point.
struct Grey{
    int width = 0;
    int height = 0;
    std::vector<int> y;
};
Grey grey_of(const QImage& picture, int step){
    const QImage image = picture.convertToFormat(QImage::Format_RGB32);
    Grey out;
    out.width = image.width() / step;
    out.height = image.height() / step;
    out.y.assign((size_t)out.width * (size_t)out.height, 0);
    for (int r = 0; r < out.height * step; r++){
        const QRgb* line = reinterpret_cast<const QRgb*>(image.constScanLine(r));
        int* to = out.y.data() + (size_t)(r / step) * (size_t)out.width;
        for (int c = 0; c < out.width * step; c++){
            to[c / step] += (77 * qRed(line[c]) + 150 * qGreen(line[c]) + 29 * qBlue(line[c])) >> 8;
        }
    }
    for (int& value : out.y){
        value /= step * step;
    }
    return out;
}

//  The mean difference of the two when what was at (x, y) is at (x + dx,
//  y + dy) now.
double misfit(const Grey& before, const Grey& now, int dx, int dy, int every){
    const int x0 = std::max(0, -dx);
    const int x1 = std::min(before.width, before.width - dx);
    const int y0 = std::max(0, -dy);
    const int y1 = std::min(before.height, before.height - dy);
    int64_t sum = 0;
    int64_t count = 0;
    for (int y = y0; y < y1; y += every){
        const int* from = before.y.data() + (size_t)y * (size_t)before.width;
        const int* to = now.y.data() + (size_t)(y + dy) * (size_t)now.width;
        for (int x = x0; x < x1; x += every){
            sum += std::abs(from[x] - to[x + dx]);
            count++;
        }
    }
    return count == 0 ? 255.0 : (double)sum / (double)count;
}

std::string percent(double part){
    char text[32];
    std::snprintf(text, sizeof(text), "%.2f%%", part * 100);
    return text;
}


}


ScreenPlane screen_plane(const std::vector<QImage>& pictures, int width, int height){
    ScreenPlane plane;
    if (pictures.empty()){
        return plane;
    }
    const int w = width / 2;
    const int h = height / 2;
    const size_t points = (size_t)w * (size_t)h;
    std::vector<int> sum_y(points, 0), sum_b(points, 0), sum_r(points, 0);
    std::vector<uint8_t> low_y(points, 255), low_b(points, 255), low_r(points, 255);
    std::vector<uint8_t> high_y(points, 0), high_b(points, 0), high_r(points, 0);
    plane.colours.assign(COLOUR_BINS + GREY_BINS, 0.0f);
    plane.moving_colours.assign(COLOUR_BINS + GREY_BINS, 0.0f);
    //  The colour of every point of every picture.
    std::vector<uint16_t> bins;
    bins.reserve(points * pictures.size());

    int used = 0;
    for (const QImage& picture : pictures){
        if (picture.isNull()){
            continue;
        }
        QImage image = picture.convertToFormat(QImage::Format_RGB32);
        if (image.width() != width || image.height() != height){
            image = image.scaled(width, height, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
        }
        used++;
        for (int y = 0; y < h; y++){
            const QRgb* one = reinterpret_cast<const QRgb*>(image.constScanLine(2 * y));
            const QRgb* two = reinterpret_cast<const QRgb*>(image.constScanLine(2 * y + 1));
            for (int x = 0; x < w; x++){
                const QRgb p[4] = {one[2 * x], one[2 * x + 1], two[2 * x], two[2 * x + 1]};
                int r = 0;
                int g = 0;
                int b = 0;
                for (QRgb c : p){
                    r += qRed(c);
                    g += qGreen(c);
                    b += qBlue(c);
                }
                const int luma = (77 * r + 150 * g + 29 * b) >> 10;
                const int cb = std::clamp(128 + ((-43 * r - 85 * g + 128 * b) >> 10), 0, 255);
                const int cr = std::clamp(128 + ((128 * r - 107 * g - 21 * b) >> 10), 0, 255);
                const size_t at = (size_t)y * (size_t)w + (size_t)x;
                sum_y[at] += luma;
                sum_b[at] += cb;
                sum_r[at] += cr;
                low_y[at] = (uint8_t)std::min<int>(low_y[at], luma);
                low_b[at] = (uint8_t)std::min<int>(low_b[at], cb);
                low_r[at] = (uint8_t)std::min<int>(low_r[at], cr);
                high_y[at] = (uint8_t)std::max<int>(high_y[at], luma);
                high_b[at] = (uint8_t)std::max<int>(high_b[at], cb);
                high_r[at] = (uint8_t)std::max<int>(high_r[at], cr);
                const size_t bin = colour_bin(luma, cb, cr);
                plane.colours[bin] += 1.0f;
                bins.push_back((uint16_t)bin);
            }
        }
    }
    if (used == 0){
        plane.colours.clear();
        plane.moving_colours.clear();
        return plane;
    }
    plane.width = w;
    plane.height = h;
    plane.y.resize(points);
    plane.cb.resize(points);
    plane.cr.resize(points);
    plane.steady.resize(points);
    plane.ink.assign(points, 0);
    for (size_t at = 0; at < points; at++){
        plane.y[at] = (uint8_t)(sum_y[at] / used);
        plane.cb[at] = (uint8_t)(sum_b[at] / used);
        plane.cr[at] = (uint8_t)(sum_r[at] / used);
        plane.steady[at] =
            high_y[at] - low_y[at] <= STEADY_Y &&
            high_b[at] - low_b[at] <= STEADY_C &&
            high_r[at] - low_r[at] <= STEADY_C ? 1 : 0;
    }
    for (size_t c = 0; c < bins.size(); c++){
        if (!plane.steady[c % points]){
            plane.moving_colours[bins[c]] += 1.0f;
        }
    }
    for (std::vector<float>* colours : {&plane.colours, &plane.moving_colours}){
        for (float& share : *colours){
            share /= (float)((double)points * used);
        }
    }
    for (int y = 0; y < h; y++){
        for (int x = 0; x < w; x++){
            const size_t at = (size_t)y * (size_t)w + (size_t)x;
            if (!plane.steady[at]){
                continue;
            }
            int ly = 255, hy = 0, lb = 255, hb = 0, lr = 255, hr = 0;
            for (int v = std::max(0, y - 1); v <= std::min(h - 1, y + 1); v++){
                for (int u = std::max(0, x - 1); u <= std::min(w - 1, x + 1); u++){
                    const size_t beside = (size_t)v * (size_t)w + (size_t)u;
                    ly = std::min<int>(ly, plane.y[beside]);
                    hy = std::max<int>(hy, plane.y[beside]);
                    lb = std::min<int>(lb, plane.cb[beside]);
                    hb = std::max<int>(hb, plane.cb[beside]);
                    lr = std::min<int>(lr, plane.cr[beside]);
                    hr = std::max<int>(hr, plane.cr[beside]);
                }
            }
            plane.ink[at] = hy - ly >= INK_Y || hb - lb >= INK_C || hr - lr >= INK_C ? 1 : 0;
        }
    }
    return plane;
}


void NormalSummaries::clear(){
    m_count = 0;
    m_top = Memory();
    m_bottom = Memory();
}

void NormalSummaries::learn_screen(Memory& memory, const ScreenPlane& plane){
    const size_t points = plane.size();
    if (memory.seen.size() != points){
        const ScreenPlane last = memory.last;
        memory = Memory();
        memory.last = last;
        memory.seen.assign(points, {});
        memory.strength.assign(points, 0);
        memory.low_y.assign(points, 255);
        memory.high_y.assign(points, 0);
        memory.ink.assign(points, 0);
        memory.plain_ink.assign(points, 0);
        memory.moving.assign(points, 0);
        memory.colours.assign(plane.colours.size(), 0.0f);
        memory.moving_colours.assign(plane.moving_colours.size(), 0.0f);
    }
    for (size_t at = 0; at < points; at++){
        //  (The mean of a point that moves is a colour that nothing has.)
        if (plane.steady[at]){
            memory.seen[at][plane.cr[at] >> 4] |= (uint16_t)(1u << (plane.cb[at] >> 4));
        }else{
            memory.moving[at] = 1;
        }
        memory.strength[at] = std::max(memory.strength[at], (uint8_t)strength(plane.cb[at], plane.cr[at]));
        memory.low_y[at] = std::min(memory.low_y[at], plane.y[at]);
        memory.high_y[at] = std::max(memory.high_y[at], plane.y[at]);
        if (plane.ink[at]){
            memory.ink[at]++;
            if (strength(plane.cb[at], plane.cr[at]) < COLOUR){
                memory.plain_ink[at] = 1;
            }
        }
    }
    for (size_t c = 0; c < plane.colours.size(); c++){
        memory.colours[c] = std::max(memory.colours[c], plane.colours[c]);
        memory.moving_colours[c] = std::max(memory.moving_colours[c], plane.moving_colours[c]);
    }
}

void NormalSummaries::learn(const SummaryPictures& pictures){
    const ScreenPlane top = screen_plane(pictures.top, TOP_WIDTH, TOP_HEIGHT);
    const ScreenPlane bottom = screen_plane(pictures.bottom, BOTTOM_WIDTH, BOTTOM_HEIGHT);
    if (!top.valid() || !bottom.valid()){
        return;
    }
    learn_screen(m_top, top);
    learn_screen(m_bottom, bottom);
    m_count++;
}

void NormalSummaries::set_last(const SummaryPictures& pictures){
    m_top.last = screen_plane(pictures.top, TOP_WIDTH, TOP_HEIGHT);
    m_bottom.last = screen_plane(pictures.bottom, BOTTOM_WIDTH, BOTTOM_HEIGHT);
}

double NormalSummaries::layout_of(const Memory& memory, const ScreenPlane& plane) const{
    size_t all = 0;
    size_t there = 0;
    for (size_t at = 0; at < plane.size(); at++){
        if (memory.ink[at] < m_count || memory.moving[at]){
            continue;
        }
        all++;
        there += plane.ink[at];
    }
    //  (A screen with hardly anything on it says nothing.)
    return all < 50 ? 1.0 : (double)there / (double)all;
}

double NormalSummaries::layout(const SummaryPictures& pictures) const{
    if (m_count == 0){
        return 0;
    }
    const ScreenPlane top = screen_plane(pictures.top, TOP_WIDTH, TOP_HEIGHT);
    const ScreenPlane bottom = screen_plane(pictures.bottom, BOTTOM_WIDTH, BOTTOM_HEIGHT);
    if (!top.valid() || !bottom.valid()){
        return 0;
    }
    return std::min(layout_of(m_top, top), layout_of(m_bottom, bottom));
}


namespace{

//  A group of points next to each other.
struct Blob{
    std::vector<size_t> points;
    QRect box;
};

//  The points of "on" in groups: two points belong together when they are at
//  most "gap_x" and "gap_y" apart.
std::vector<Blob> blobs_of(const std::vector<uint8_t>& on, int width, int height, int gap_x, int gap_y){
    std::vector<Blob> out;
    std::vector<uint8_t> done(on.size(), 0);
    for (size_t start = 0; start < on.size(); start++){
        if (!on[start] || done[start]){
            continue;
        }
        Blob blob;
        done[start] = 1;
        blob.points.push_back(start);
        for (size_t c = 0; c < blob.points.size(); c++){
            const int x = (int)(blob.points[c] % (size_t)width);
            const int y = (int)(blob.points[c] / (size_t)width);
            const QRect one(x, y, 1, 1);
            blob.box = blob.box.isNull() ? one : blob.box.united(one);
            for (int v = std::max(0, y - gap_y); v <= std::min(height - 1, y + gap_y); v++){
                for (int u = std::max(0, x - gap_x); u <= std::min(width - 1, x + gap_x); u++){
                    const size_t at = (size_t)v * (size_t)width + (size_t)u;
                    if (on[at] && !done[at]){
                        done[at] = 1;
                        blob.points.push_back(at);
                    }
                }
            }
        }
        out.push_back(std::move(blob));
    }
    return out;
}

}


NormalSummaries::Difference NormalSummaries::compare(const Memory& memory, const ScreenPlane& plane) const{
    Difference out;
    out.layout = layout_of(memory, plane);
    const int width = plane.width;
    const int height = plane.height;

    //  How much of a colour is usual: the most that any normal one had of it,
    //  or of one next to it, and half more (the model moves).
    const auto usual = [](const std::vector<float>& colours, size_t bin){
        float most = 0;
        if (bin >= COLOUR_BINS){
            for (size_t c = bin == COLOUR_BINS ? bin : bin - 1; c <= bin + 1 && c < COLOUR_BINS + GREY_BINS; c++){
                most = std::max(most, colours[c]);
            }
            return (double)most;
        }
        const int b = (int)(bin / 32);
        const int r = (int)(bin % 32);
        for (int v = std::max(0, b - 1); v <= std::min(31, b + 1); v++){
            for (int u = std::max(0, r - 1); u <= std::min(31, r + 1); u++){
                most = std::max(most, colours[(size_t)v * 32 + (size_t)u]);
            }
        }
        return (double)most;
    };
    for (size_t bin = 0; bin < plane.colours.size(); bin++){
        const double room = bin >= COLOUR_BINS ? 0.002 : 0.0004;
        out.new_colours += std::max(0.0, (double)plane.colours[bin] - 1.5 * usual(memory.colours, bin) - room);
    }

    //  The coloured points that stand still, in a colour that no normal one
    //  has there. "beside": a normal one has it close by, but this very point
    //  never had a colour, or never this brightness. "of_model": close to where
    //  the model moves, in a colour that the moving points of a normal one had.
    std::vector<uint8_t> fresh(plane.size(), 0);
    std::vector<uint8_t> beside(plane.size(), 0);
    std::vector<uint8_t> of_model(plane.size(), 0);
    std::vector<uint8_t> warm(plane.size(), 0);
    for (int y = 0; y < height; y++){
        for (int x = 0; x < width; x++){
            const size_t at = (size_t)y * (size_t)width + (size_t)x;
            const int cb = plane.cb[at];
            const int cr = plane.cr[at];
            if (strength(cb, cr) < COLOUR){
                continue;
            }
            warm[at] = tone_of(cb, cr) == Tone::WARM ? 1 : 0;
            if (!plane.steady[at]){
                continue;
            }
            const int b = cb >> 4;
            const int r = cr >> 4;
            const uint32_t mask = ((7u << b) >> 1) & 0xffff;
            bool known = false;
            bool moving = false;
            for (int v = std::max(0, y - 3); v <= std::min(height - 1, y + 3); v++){
                for (int u = std::max(0, x - 3); u <= std::min(width - 1, x + 3); u++){
                    const size_t next = (size_t)v * (size_t)width + (size_t)u;
                    moving = moving || memory.moving[next];
                    if (known || std::abs(v - y) > 2 || std::abs(u - x) > 2){
                        continue;
                    }
                    for (int q = std::max(0, r - 1); q <= std::min(15, r + 1); q++){
                        known = known || (memory.seen[next][(size_t)q] & mask) != 0;
                    }
                }
            }
            if (!known && moving && usual(memory.moving_colours, colour_bin(plane.y[at], cb, cr)) >= 0.0003){
                of_model[at] = 1;
            }else if (!known){
                fresh[at] = 1;
            }else if (warm[at] && strength(cb, cr) >= STRONG_COLOUR && !moving && (
                memory.strength[at] < SOME_COLOUR ||
                plane.y[at] + OTHER_Y < memory.low_y[at] || plane.y[at] > memory.high_y[at] + OTHER_Y
            )){
                beside[at] = 1;
                fresh[at] = 1;
            }
        }
    }
    //  The colours of the model can come anywhere it moves, but as a part of
    //  it. What stands on its own there is something else.
    for (const Blob& blob : blobs_of(warm, width, height, 1, 1)){
        size_t other = 0;
        for (size_t at : blob.points){
            other += fresh[at] || of_model[at] ? 1 : 0;
        }
        if (4 * other < 3 * blob.points.size()){
            continue;
        }
        for (size_t at : blob.points){
            fresh[at] = fresh[at] || of_model[at] ? 1 : 0;
        }
    }

    const auto had_ink = [&](size_t at){
        const int x = (int)(at % (size_t)width);
        const int y = (int)(at / (size_t)width);
        for (int v = std::max(0, y - 1); v <= std::min(height - 1, y + 1); v++){
            for (int u = std::max(0, x - 1); u <= std::min(width - 1, x + 1); u++){
                if (memory.ink[(size_t)v * (size_t)width + (size_t)u] > 0){
                    return true;
                }
            }
        }
        return false;
    };

    //  A mark where nothing was, or something that has another colour now.
    std::vector<uint8_t> recoloured(plane.size(), 0);
    size_t most = 0;
    for (const Blob& blob : blobs_of(fresh, width, height, 1, 1)){
        size_t over = 0;
        for (size_t at : blob.points){
            over += had_ink(at) ? 1 : 0;
        }
        if (2 * over >= blob.points.size()){
            for (size_t at : blob.points){
                recoloured[at] = 1;
            }
            continue;
        }
        if (blob.points.size() < MARK_POINTS){
            continue;
        }
        size_t reds = 0;
        for (size_t at : blob.points){
            reds += warm[at];
        }
        const bool is_warm = 2 * reds >= blob.points.size();
        //  The red one counts before a larger one of another colour.
        if (out.mark.isNull() || (is_warm && !out.mark_is_warm) || (is_warm == out.mark_is_warm && blob.points.size() > most)){
            out.mark = blob.box;
            out.mark_is_warm = is_warm;
            most = blob.points.size();
        }
    }

    //  What a group of points in another colour lies on: SAME: they are what was
    //  there, in another colour (a word), or the sign of the other sex in its
    //  place, so as large, with hardly anything of it left, and made of lines as
    //  well (a star is filled). LARGER: a part of a larger thing.
    enum class Under{ OTHER, SAME, LARGER };
    const auto what_is_under = [&](const Blob& blob, bool word){
        std::vector<uint8_t> on(plane.size(), 0);
        for (size_t at : blob.points){
            on[at] = 1;
        }
        const auto strength_then = [&](size_t at){
            return (int)memory.strength[at];
        };
        const auto strength_now = [&](size_t at){
            return strength(plane.cb[at], plane.cr[at]);
        };
        const auto coloured_things = [&](const auto& strength_at){
            std::vector<uint8_t> coloured(plane.size(), 0);
            for (size_t at = 0; at < plane.size(); at++){
                coloured[at] = strength_at(at) >= SOME_COLOUR ? 1 : 0;
            }
            Blob all;
            for (const Blob& thing : blobs_of(coloured, width, height, 1, 1)){
                if (std::any_of(thing.points.begin(), thing.points.end(), [&](size_t point){ return on[point] != 0; })){
                    all.points.insert(all.points.end(), thing.points.begin(), thing.points.end());
                    all.box = all.box.united(thing.box);
                }
            }
            return all;
        };
        const Blob then = coloured_things(strength_then);
        const Blob now = coloured_things(strength_now);
        size_t strong_then = 0;
        size_t strong_now = 0;
        size_t left = 0;
        for (size_t at : then.points){
            strong_then += strength_then(at) >= STRONG_COLOUR ? 1 : 0;
            left += !fresh[at] && strength_now(at) >= COLOUR ? 1 : 0;
        }
        for (size_t at : now.points){
            strong_now += strength_now(at) >= STRONG_COLOUR ? 1 : 0;
        }
        const bool as_large =
            !then.points.empty() && blob.box.adjusted(-8, -8, 8, 8).contains(then.box) &&
            std::abs(then.box.left() - now.box.left()) <= 3 && std::abs(then.box.right() - now.box.right()) <= 3 &&
            std::abs(then.box.top() - now.box.top()) <= 3 && std::abs(then.box.bottom() - now.box.bottom()) <= 3;
        const bool replaced = word
            ? 2 * left <= then.points.size()
            : 4 * left <= then.points.size() && strong_now <= strong_then + 5;
        return
            as_large && replaced ? Under::SAME :
            then.box.height() > blob.box.height() + 3 ? Under::LARGER :
            Under::OTHER;
    };

    //  How many red points of a group are more than letters that became red:
    //  something was drawn on what was only background, or on a number (which
    //  has other digits each time and never a colour). Letters all become
    //  lighter, or all darker; what covers them does both.
    const auto more_than_letters = [&](const Blob& blob){
        const auto middle_of = [&](size_t at){
            return ((int)memory.low_y[at] + (int)memory.high_y[at]) / 2;
        };
        const QRect around = blob.box.adjusted(-2, -2, 2, 2) & QRect(0, 0, width, height);
        std::vector<int> all;
        for (int y = around.top(); y <= around.bottom(); y++){
            for (int x = around.left(); x <= around.right(); x++){
                all.push_back(middle_of((size_t)y * (size_t)width + (size_t)x));
            }
        }
        std::nth_element(all.begin(), all.begin() + (std::ptrdiff_t)(all.size() / 2), all.end());
        const int background = all[all.size() / 2];
        size_t more = 0;
        size_t lighter = 0;
        size_t darker = 0;
        for (size_t at : blob.points){
            if (!warm[at]){
                continue;
            }
            const int middle = middle_of(at);
            const int change = (int)plane.y[at] - middle;
            const bool drawn = std::abs(middle - background) <= 30 && std::abs(change) >= OTHER_Y;
            const bool number = (int)memory.high_y[at] - (int)memory.low_y[at] > 100;
            more += beside[at] || drawn || number ? 1 : 0;
            lighter += change >= OTHER_Y ? 1 : 0;
            darker += change <= -OTHER_Y ? 1 : 0;
        }
        return std::max(more, std::min(lighter, darker));
    };

    //  The words that have another colour: a nature makes the name of one stat
    //  red and that of another one blue. A sign that always has a colour (male
    //  and female) may have another one. A star can lie on both, so a red group
    //  is one of these only when it is nothing more.
    int warm_words = 0;
    int cool_words = 0;
    int other_words = 0;
    //  The points of words that had the other colour before.
    size_t swapped[3] = {0, 0, 0};
    QRect place;
    for (const Blob& blob : blobs_of(recoloured, width, height, 6, 1)){
        if (blob.points.size() < MARK_POINTS){
            continue;
        }
        size_t plain = 0;
        size_t had_colour = 0;
        size_t tones[3] = {0, 0, 0};
        for (size_t at : blob.points){
            const int x = (int)(at % (size_t)width);
            const int y = (int)(at / (size_t)width);
            bool was_plain = false;
            for (int v = std::max(0, y - 1); v <= std::min(height - 1, y + 1); v++){
                for (int u = std::max(0, x - 1); u <= std::min(width - 1, x + 1); u++){
                    was_plain = was_plain || memory.plain_ink[(size_t)v * (size_t)width + (size_t)u];
                }
            }
            plain += was_plain ? 1 : 0;
            had_colour += memory.strength[at] >= SOME_COLOUR ? 1 : 0;
            tones[(size_t)tone_of(plane.cb[at], plane.cr[at])]++;
        }
        const bool is_warm = tones[0] >= tones[1] && tones[0] >= tones[2];
        //  (A word is wide. A star that covers something is not.)
        const bool wide = 2 * blob.box.width() >= 3 * blob.box.height();
        const bool letters = 2 * plain >= blob.points.size();
        const bool more = tones[0] >= MARK_POINTS && more_than_letters(blob) >= 2;
        const Under under = what_is_under(blob, wide);
        if (under == Under::SAME && !(wide && more)){
            for (size_t c = 0; c < 3; c++){
                swapped[c] += wide ? tones[c] : 0;
            }
            continue;
        }
        const bool on_larger = under == Under::LARGER && had_colour >= MARK_POINTS && blob.box.width() < 2 * blob.box.height();
        if (more || (is_warm && (!letters || on_larger))){
            other_words++;
        }else if (!letters || blob.points.size() < WORD_POINTS){
            continue;
        }else if (!wide){
            other_words++;
        }else if (is_warm){
            warm_words++;
        }else if (tones[1] >= tones[2]){
            cool_words++;
        }else{
            other_words++;
        }
        place = place.united(blob.box);
    }
    bool explained = other_words == 0 && warm_words <= 1 && cool_words <= 1;
    if (explained && warm_words + cool_words == 1){
        //  Then the other of the two is there as well, where it was before.
        const Tone other = warm_words == 1 ? Tone::COOL : Tone::WARM;
        size_t there = swapped[(size_t)other];
        std::vector<uint8_t> always(plane.size(), 0);
        for (size_t at = 0; at < plane.size(); at++){
            if (!plane.ink[at] || strength(plane.cb[at], plane.cr[at]) < 20 || tone_of(plane.cb[at], plane.cr[at]) != other){
                continue;
            }
            if (memory.plain_ink[at] || memory.ink[at] < m_count){
                there++;
            }else{
                always[at] = 1;
            }
        }
        //  What had this colour in every normal one is a sign or an icon, or
        //  the word had it in the few there are: then it is as high as the new
        //  word, and in the same column.
        for (const Blob& blob : blobs_of(always, width, height, 6, 1)){
            const bool word =
                blob.box.width() >= 2 * blob.box.height() && std::abs(blob.box.height() - place.height()) <= 2 &&
                blob.box.left() <= place.right() && place.left() <= blob.box.right();
            there += word ? blob.points.size() : 0;
        }
        explained = there >= WORD_POINTS;
    }
    if (!explained){
        out.unexplained = true;
        out.unexplained_place = place;
    }
    return out;
}


SummaryJudgement NormalSummaries::judge(const SummaryPictures& pictures) const{
    SummaryJudgement out;
    const ScreenPlane top = screen_plane(pictures.top, TOP_WIDTH, TOP_HEIGHT);
    const ScreenPlane bottom = screen_plane(pictures.bottom, BOTTOM_WIDTH, BOTTOM_HEIGHT);
    if (m_count == 0 || !top.valid() || !bottom.valid()){
        out.why = m_count == 0 ? "there is no normal one to compare with" : "there is no picture";
        return out;
    }
    const Difference up = compare(m_top, top);
    const Difference low = compare(m_bottom, bottom);
    out.layout = std::min(up.layout, low.layout);
    out.new_colours = std::max(up.new_colours, low.new_colours);

    const auto same = [](const ScreenPlane& now, const ScreenPlane& last){
        if (!last.valid() || last.size() != now.size()){
            return false;
        }
        int differ = 0;
        for (size_t at = 0; at < now.size(); at++){
            if (now.steady[at] && last.steady[at] && std::abs((int)now.y[at] - (int)last.y[at]) > 40){
                differ++;
            }
        }
        return differ < 3;
    };
    out.same_as_last = same(top, m_top.last) && same(bottom, m_bottom.last);

    const std::string numbers = " (the screen " + percent(out.layout) + ", new colours " + percent(out.new_colours) + ")";
    const auto place = [](const QRect& box, bool on_top){
        return std::string("on the ") + (on_top ? "top" : "lower") + " screen at " +
            std::to_string(2 * box.center().x()) + ", " + std::to_string(2 * box.center().y());
    };
    const bool use_top = !up.mark.isNull() && (up.mark_is_warm || !low.mark_is_warm);
    const Difference& with_mark = use_top ? up : low;
    if (!with_mark.mark.isNull()){
        out.mark = QRect(
            2 * with_mark.mark.x(), 2 * with_mark.mark.y(), 2 * with_mark.mark.width(), 2 * with_mark.mark.height()
        );
        out.mark_on_top = use_top;
    }
    if (out.layout < LAYOUT_SAME){
        out.answer = SummaryAnswer::OTHER_SCREEN;
        out.why = "this is not the screen of the normal ones" + numbers;
    }else if (!with_mark.mark.isNull() && with_mark.mark_is_warm){
        out.answer = SummaryAnswer::SHINY;
        out.why = "a red or yellow mark " + place(with_mark.mark, use_top) + " that the normal ones do not have" + numbers;
    }else if (out.new_colours >= NEW_COLOURS){
        out.answer = SummaryAnswer::SHINY;
        out.why = std::string("colours that the normal ones do not have, on the ") +
            (up.new_colours >= low.new_colours ? "top" : "lower") + " screen" + numbers;
    }else if (!with_mark.mark.isNull()){
        out.answer = SummaryAnswer::DIFFERENT;
        out.why = "a coloured mark " + place(with_mark.mark, use_top) + " that the normal ones do not have" + numbers;
    }else if (up.unexplained || low.unexplained){
        out.answer = SummaryAnswer::DIFFERENT;
        out.why = "words in another colour " +
            (up.unexplained ? place(up.unexplained_place, true) : place(low.unexplained_place, false)) + numbers;
    }else{
        out.answer = SummaryAnswer::NORMAL;
        out.why = "like the normal ones" + numbers;
    }
    return out;
}


SceneShift scene_shift(const QImage& before, const QImage& now){
    SceneShift out;
    if (before.isNull() || now.isNull() || before.size() != now.size() || before.width() < 80 || before.height() < 80){
        return out;
    }
    //  Coarse first, at a quarter of the size.
    const Grey small_before = grey_of(before, 4);
    const Grey small_now = grey_of(now, 4);
    std::vector<double> all;
    double best = 1000;
    int bx = 0;
    int by = 0;
    for (int dy = -12; dy <= 12; dy++){
        for (int dx = -30; dx <= 30; dx++){
            const double fit = misfit(small_before, small_now, dx, dy, 1);
            all.push_back(fit);
            //  (The smaller move when two fit the same.)
            if (fit < best - 0.01 || (fit < best + 0.01 && std::abs(dx) + std::abs(dy) < std::abs(bx) + std::abs(by))){
                best = std::min(best, fit);
                bx = dx;
                by = dy;
            }
        }
    }
    std::nth_element(all.begin(), all.begin() + (std::ptrdiff_t)(all.size() / 2), all.end());
    const double middle = all[all.size() / 2];
    out.sure = middle >= 2 && best <= 0.6 * middle;

    const Grey half_before = grey_of(before, 2);
    const Grey half_now = grey_of(now, 2);
    double fine = 1000;
    for (int dy = 2 * by - 2; dy <= 2 * by + 2; dy++){
        for (int dx = 2 * bx - 2; dx <= 2 * bx + 2; dx++){
            const double fit = misfit(half_before, half_now, dx, dy, 2);
            if (fit < fine){
                fine = fit;
                out.x = 2 * dx;
                out.y = 2 * dy;
            }
        }
    }
    return out;
}


}
}
}
}
