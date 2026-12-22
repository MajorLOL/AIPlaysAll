/*  AIPlaysAll Island Finder: how good an island is, from its map
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  A C++ version of vision_service/analyzer.py of island-finder
 *  (https://github.com/loopwic/island-finder), MIT License, Copyright (c)
 *  2026 Island Finder contributors. The order of the steps is that of the
 *  original, so the two can be compared.
 *
 */

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <optional>
#include <tuple>
#include <utility>
#include <vector>
#include <opencv2/core.hpp>
#include <opencv2/imgproc.hpp>
#include <opencv2/photo.hpp>
#include "Common/Cpp/PrettyPrint.h"
#include "AIPlaysAll_IslandFinderMap.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


const char* island_factor_name(IslandFactor factor){
    switch (factor){
    case IslandFactor::ROCKS:           return "rocks";
    case IslandFactor::AIRPORT_PLAZA:   return "airport and plaza";
    case IslandFactor::PENINSULA:       return "peninsula";
    case IslandFactor::SECRET_BEACH:    return "secret beach";
    case IslandFactor::BEACH_SHAPE:     return "beach";
    case IslandFactor::RIVER_MOUTHS:    return "river mouths";
    }
    return "";
}


namespace{

enum class Side{ WEST, EAST, SOUTH };


double clamp01(double value){
    return std::max(0.0, std::min(1.0, value));
}
double ratio_score(double value, double low, double high){
    return clamp01((value - low) / std::max(0.0001, high - low));
}
//  Halves go to the even number, as in Python.
int round_even(double value){
    return (int)std::nearbyint(value);
}
std::string percent(double ratio){
    return tostr_fixed(ratio * 100, 1) + "%";
}

//  A percentile with a straight line between the two nearest values.
double percentile(std::vector<double> values, double percent){
    if (values.empty()){
        return 0;
    }
    std::sort(values.begin(), values.end());
    const double place = percent / 100 * (double)(values.size() - 1);
    const size_t low = (size_t)place;
    const size_t high = std::min(low + 1, values.size() - 1);
    return values[low] + (values[high] - values[low]) * (place - (double)low);
}



struct Component{
    int label = 0;
    int area = 0;
    int x = 0;
    int y = 0;
    int width = 0;
    int height = 0;
    double center_x = 0;
    double center_y = 0;

    int max_x() const{ return x + width - 1; }
    int max_y() const{ return y + height - 1; }
    double solidity() const{ return (double)area / std::max(1, width * height); }
    double aspect() const{ return (double)width / std::max(1, height); }
};

//  The connected parts of a mask, in the order of their labels.
std::vector<Component> labelled_components(const cv::Mat& mask, cv::Mat& labels){
    cv::Mat stats;
    cv::Mat centroids;
    const int count = cv::connectedComponentsWithStats(mask, labels, stats, centroids, 8);
    std::vector<Component> list;
    for (int c = 1; c < count; c++){
        Component part;
        part.label = c;
        part.area = stats.at<int>(c, cv::CC_STAT_AREA);
        part.x = stats.at<int>(c, cv::CC_STAT_LEFT);
        part.y = stats.at<int>(c, cv::CC_STAT_TOP);
        part.width = stats.at<int>(c, cv::CC_STAT_WIDTH);
        part.height = stats.at<int>(c, cv::CC_STAT_HEIGHT);
        part.center_x = centroids.at<double>(c, 0);
        part.center_y = centroids.at<double>(c, 1);
        list.push_back(part);
    }
    return list;
}
//  The largest first.
std::vector<Component> components(const cv::Mat& mask){
    cv::Mat labels;
    std::vector<Component> list = labelled_components(mask, labels);
    std::stable_sort(list.begin(), list.end(), [](const Component& a, const Component& b){
        return a.area > b.area;
    });
    return list;
}

cv::Mat ellipse(int radius){
    return cv::getStructuringElement(cv::MORPH_ELLIPSE, cv::Size(radius * 2 + 1, radius * 2 + 1));
}
cv::Mat close_gaps(const cv::Mat& mask, int radius = 1){
    cv::Mat out;
    cv::morphologyEx(mask, out, cv::MORPH_CLOSE, ellipse(radius));
    return out;
}
cv::Mat widen(const cv::Mat& mask, int radius = 1){
    cv::Mat out;
    cv::dilate(mask, out, ellipse(radius));
    return out;
}


struct Bounds{
    int min_x;
    int min_y;
    int max_x;
    int max_y;
};
Bounds mask_bounds(const cv::Mat& mask){
    std::vector<cv::Point> points;
    cv::findNonZero(mask, points);
    if (points.empty()){
        return {0, 0, mask.cols - 1, mask.rows - 1};
    }
    Bounds bounds{points[0].x, points[0].y, points[0].x, points[0].y};
    for (const cv::Point& point : points){
        bounds.min_x = std::min(bounds.min_x, point.x);
        bounds.min_y = std::min(bounds.min_y, point.y);
        bounds.max_x = std::max(bounds.max_x, point.x);
        bounds.max_y = std::max(bounds.max_y, point.y);
    }
    return bounds;
}

//  A mask of the pixels for which "test" is true.
template <typename Test>
cv::Mat pixel_mask(const cv::Mat& image, Test&& test){
    cv::Mat mask(image.rows, image.cols, CV_8UC1);
    for (int y = 0; y < image.rows; y++){
        const cv::Vec3b* in = image.ptr<cv::Vec3b>(y);
        uint8_t* out = mask.ptr<uint8_t>(y);
        for (int x = 0; x < image.cols; x++){
            out[x] = test((int)in[x][0], (int)in[x][1], (int)in[x][2]) ? 255 : 0;
        }
    }
    return mask;
}



//  Takes off the edges that are not map, but keeps the sea around the island.
cv::Mat crop_to_map(const cv::Mat& image){
    const int width = image.cols;
    const int height = image.rows;
    if (width < 64 || height < 48){
        return image;
    }
    cv::Mat hsv;
    cv::cvtColor(image, hsv, cv::COLOR_BGR2HSV);
    const cv::Mat colored = close_gaps(pixel_mask(hsv, [](int h, int s, int v){
        return s > 42 && v > 55 && ((h >= 32 && h <= 110) || (h >= 8 && h <= 31 && v > 105));
    }), 4);
    const std::vector<Component> parts = components(colored);
    if (parts.empty() || parts[0].area < width * height * 0.08){
        return image;
    }
    const Component& map = parts[0];
    const int pad_x = round_even(map.width * 0.07);
    const int pad_y = round_even(map.height * 0.07);
    const int x0 = std::max(0, map.x - pad_x);
    const int y0 = std::max(0, map.y - pad_y);
    const int x1 = std::min(width, map.max_x() + pad_x + 1);
    const int y1 = std::min(height, map.max_y() + pad_y + 1);
    if (x1 - x0 < width * 0.58 || y1 - y0 < height * 0.58){
        return image;
    }
    return image(cv::Rect(x0, y0, x1 - x0, y1 - y0));
}

//  Paints over the white hand of the cursor, which lies on the sea in the
//  lower right of the map it points at.
cv::Mat without_cursor(const cv::Mat& image){
    const int width = image.cols;
    const int height = image.rows;
    if (width < 120 || height < 90){
        return image;
    }
    const int x0 = round_even(width * 0.62);
    const int y0 = round_even(height * 0.58);
    const cv::Rect corner(x0, y0, width - x0, height - y0);
    cv::Mat hsv;
    cv::cvtColor(image(corner), hsv, cv::COLOR_BGR2HSV);
    const cv::Mat bright = pixel_mask(hsv, [](int, int s, int v){
        return s < 30 && v > 190;
    });
    cv::Mat labels;
    int cursor = 0;
    int cursor_area = 0;
    for (const Component& part : labelled_components(bright, labels)){
        const bool touches = part.x + part.width >= corner.width - 2 && part.y + part.height >= corner.height - 2;
        const bool compact = part.width <= corner.width * 0.55 && part.height <= corner.height * 0.58;
        const double pixels = (double)corner.width * corner.height;
        const bool plausible = part.area >= pixels * 0.025 && part.area <= pixels * 0.16;
        if (touches && compact && plausible && part.area > cursor_area){
            cursor = part.label;
            cursor_area = part.area;
        }
    }
    if (cursor == 0){
        return image;
    }
    cv::Mat mask(height, width, CV_8UC1, cv::Scalar(0));
    mask(corner).setTo(255, labels == cursor);
    //  The dark edge and the shadow of the hand as well.
    cv::dilate(mask, mask, cv::getStructuringElement(cv::MORPH_ELLIPSE, cv::Size(17, 17)));
    cv::Mat out;
    cv::inpaint(image, mask, out, 7, cv::INPAINT_TELEA);
    return out;
}



struct Masks{
    cv::Mat water;
    cv::Mat grass;
    cv::Mat sand;
    cv::Mat river;
    cv::Mat rock;
    cv::Mat structure;
};

Masks segment(const cv::Mat& image){
    //  Rock is a neutral, rather dark grey. It goes first, because the water
    //  of some capture cards has nearly the same colours.
    auto luminance = [](int b, int g, int r){
        return (float)(r + g + b) / 3;
    };
    auto is_rock = [&](int b, int g, int r){
        const int high = std::max({r, g, b});
        const int low = std::min({r, g, b});
        const float saturation = (float)(high - low) / (float)std::max(high, 1);
        const float light = luminance(b, g, r);
        return light >= 55 && light <= 160 && saturation <= 0.30f;
    };
    auto is_water = [&](int b, int g, int r){
        return g > r + 13 && b > r + 9 && g > 82 && b > 78 && std::abs(g - b) < 82 && !is_rock(b, g, r);
    };
    auto is_grass = [&](int b, int g, int r){
        return g > r + 17 && g > b + 12 && g > 58 && !is_water(b, g, r) && !is_rock(b, g, r);
    };
    auto is_sand = [&](int b, int g, int r){
        return r > 130 && g > 115 && r > b + 24 && g > b + 17 && std::abs(r - g) < 78 && !is_rock(b, g, r);
    };

    Masks masks;
    masks.rock = pixel_mask(image, is_rock);
    masks.water = pixel_mask(image, is_water);
    masks.grass = pixel_mask(image, is_grass);
    masks.sand = pixel_mask(image, is_sand);
    masks.structure = pixel_mask(image, [&](int b, int g, int r){
        const float light = luminance(b, g, r);
        return !is_water(b, g, r) && !is_grass(b, g, r) && !is_sand(b, g, r) && light >= 25 && light <= 246;
    });

    //  River and sea have the same colours: water with land close by on both
    //  sides, or above and below, is a river.
    const int width = image.cols;
    const int height = image.rows;
    const cv::Mat land = close_gaps(masks.grass | masks.sand);
    cv::Mat inland(height, width, CV_8UC1, cv::Scalar(0));
    const int max_gap_x = round_even(width * 0.16);
    const int max_gap_y = round_even(height * 0.19);
    for (int y = 0; y < height; y++){
        int last = -1;
        for (int x = 0; x < width; x++){
            if (land.at<uint8_t>(y, x) == 0){
                continue;
            }
            if (last >= 0 && x - last > 1 && x - last <= max_gap_x){
                inland(cv::Rect(last, y, x - last + 1, 1)).setTo(255);
            }
            last = x;
        }
    }
    for (int x = 0; x < width; x++){
        int last = -1;
        for (int y = 0; y < height; y++){
            if (land.at<uint8_t>(y, x) == 0){
                continue;
            }
            if (last >= 0 && y - last > 1 && y - last <= max_gap_y){
                inland(cv::Rect(x, last, 1, y - last + 1)).setTo(255);
            }
            last = y;
        }
    }
    masks.river = masks.water & inland;
    return masks;
}

//  Only the darker greens of the island: the grass of segment() also takes
//  some of the pale sea, which would blur the outline of a peninsula.
cv::Mat outline_grass(const cv::Mat& image){
    cv::Mat hsv;
    cv::cvtColor(image, hsv, cv::COLOR_BGR2HSV);
    return close_gaps(pixel_mask(hsv, [](int h, int s, int v){
        return h >= 45 && h <= 71 && s >= 64 && v >= 50 && v <= 220;
    }));
}



struct Mouth{
    Side side;
    double position;    //  along the coast, 0 to 1
    double confidence;
};

//  The two clearest places where water goes through the beach. The game
//  always makes exactly two river mouths.
std::vector<Mouth> find_mouths(const cv::Mat& water){
    const int width = water.cols;
    const int height = water.rows;

    std::vector<Mouth> found;
    auto look = [&](Side side, const std::vector<double>& profile, int start, int end, int minimum){
        int begin = -1;
        for (int c = start; c <= end; c++){
            const bool active = profile[c] >= 0.55;
            if (active && begin < 0){
                begin = c;
            }
            if (begin < 0 || (active && c != end)){
                continue;
            }
            const int finish = active ? c : c - 1;
            if (finish - begin + 1 >= minimum){
                double sum = 0;
                double best = 0;
                for (int i = begin; i <= finish; i++){
                    sum += profile[i];
                    best = std::max(best, profile[i]);
                }
                const double mean = sum / (finish - begin + 1);
                found.push_back({
                    side,
                    (begin + finish) / 2.0 / (double)profile.size(),
                    mean * 0.75 + best * 0.25
                });
            }
            begin = -1;
        }
    };
    auto share = [&](const cv::Rect& box){
        return (double)cv::countNonZero(water(box)) / box.area();
    };
    auto rows = [&](double from, double to){
        const int x0 = round_even(width * from);
        const int x1 = round_even(width * to);
        std::vector<double> profile;
        for (int y = 0; y < height; y++){
            profile.push_back(share(cv::Rect(x0, y, x1 - x0, 1)));
        }
        return profile;
    };

    const int from_y = round_even(height * 0.17);
    const int to_y = round_even(height * 0.83);
    const int least_y = std::max(4, round_even(height * 0.035));
    look(Side::WEST, rows(0.177, 0.292), from_y, to_y, least_y);
    look(Side::EAST, rows(0.708, 0.833), from_y, to_y, least_y);

    const int south_y0 = round_even(height * 0.57);
    const int south_y1 = round_even(height * 0.972);
    std::vector<double> columns;
    for (int x = 0; x < width; x++){
        columns.push_back(share(cv::Rect(x, south_y0, 1, south_y1 - south_y0)));
    }
    look(
        Side::SOUTH, columns,
        round_even(width * 0.25), round_even(width * 0.75), std::max(4, round_even(width * 0.025))
    );

    std::stable_sort(found.begin(), found.end(), [](const Mouth& a, const Mouth& b){
        return a.confidence > b.confidence;
    });
    if (found.size() > 2){
        found.resize(2);
    }
    return found;
}



struct PeninsulaResult{
    IslandFactorResult factor;
    std::optional<Side> side;
};

PeninsulaResult score_peninsula(const cv::Mat& grass, const cv::Mat& water){
    const int width = grass.cols;
    const int height = grass.rows;
    const int start_y = std::max(0, round_even(height * 0.05));
    const int end_y = std::min(height - 1, round_even(height * 0.82));
    const int least_pixels = std::max(4, round_even(width * 0.04));

    std::vector<bool> valid(height, false);
    std::vector<double> lefts;
    std::vector<double> rights;
    for (int y = start_y; y <= end_y; y++){
        const uint8_t* row = grass.ptr<uint8_t>(y);
        int count = 0;
        int left = -1;
        int right = -1;
        for (int x = 0; x < width; x++){
            if (row[x] != 0){
                count++;
                left = left < 0 ? x : left;
                right = x;
            }
        }
        if (count >= least_pixels){
            valid[y] = true;
            lefts.push_back(left);
            rights.push_back(right);
        }
    }

    PeninsulaResult result;
    if ((int)lefts.size() < std::max(8, round_even(height * 0.20))){
        result.factor.summary = "the land was not recognised";
        return result;
    }

    //  Where the island itself ends at each side. What sticks out further is
    //  looked at as a whole.
    const double west = percentile(lefts, 60);
    const double east = percentile(rights, 40);
    const double pixels = (double)width * height;

    std::vector<Mouth> mouths = find_mouths(water);

    struct Candidate{
        Side side;
        double depth;
        double area;
        double span;
        double compact;
        double center;
        bool near_mouth;
    };
    std::vector<Candidate> candidates;
    auto add_side = [&](Side side, double base){
        cv::Mat outside(height, width, CV_8UC1, cv::Scalar(0));
        for (int y = start_y; y <= end_y; y++){
            if (!valid[y]){
                continue;
            }
            const int from = side == Side::WEST ? 0 : std::clamp((int)std::ceil(base) + 1, 0, width);
            const int to = side == Side::WEST ? std::clamp((int)std::floor(base), 0, width) : width;
            if (to > from){
                const cv::Rect box(from, y, to - from, 1);
                grass(box).copyTo(outside(box));
            }
        }
        const int least_area = std::max(6, round_even(pixels * 0.0005));
        for (const Component& part : components(outside)){
            if (part.area < least_area){
                continue;
            }
            const double depth = side == Side::WEST ? base - part.x : part.max_x() - base;
            bool near_mouth = false;
            for (const Mouth& mouth : mouths){
                near_mouth |= mouth.side == side
                    && mouth.position >= (double)part.y / height - 0.12
                    && mouth.position <= (double)part.max_y() / height + 0.12;
            }
            candidates.push_back({
                side,
                std::max(0.0, depth / width),
                part.area / pixels,
                (double)part.height / height,
                part.solidity(),
                part.center_y / height,
                near_mouth
            });
        }
    };
    add_side(Side::WEST, west);
    add_side(Side::EAST, east);
    if (candidates.empty()){
        result.factor.summary = "nothing sticks out";
        return result;
    }

    constexpr double MIN_DEPTH = 0.065;
    constexpr double MIN_AREA = 0.0032;
    constexpr double MIN_THICKNESS = 0.050;
    constexpr double MIN_SPAN = 0.065;
    constexpr double MAX_SPAN = 0.170;
    constexpr double MIN_COMPACT = 0.54;

    //  The largest that is deep enough, or else the largest.
    const bool any_deep = std::any_of(candidates.begin(), candidates.end(), [](const Candidate& c){
        return c.depth >= MIN_DEPTH;
    });
    const Candidate* best = nullptr;
    for (const Candidate& c : candidates){
        if (any_deep && c.depth < MIN_DEPTH){
            continue;
        }
        if (best == nullptr
            || std::tie(c.area, c.depth, c.compact) > std::tie(best->area, best->depth, best->compact)
        ){
            best = &c;
        }
    }

    //  Its area as a thickness: a thin strip that sticks out far is no
    //  peninsula.
    const double thickness = best->area / std::max(best->depth, 0.0001);
    result.side = best->side;
    result.factor.score =
        ratio_score(best->depth, 0.045, 0.075) * 0.35
        + ratio_score(best->area, 0.0020, 0.0050) * 0.35
        + ratio_score(best->span, 0.040, 0.100) * 0.15
        + ratio_score(best->compact, 0.42, 0.68) * 0.15;
    result.factor.passed = best->depth >= MIN_DEPTH
        && best->area >= MIN_AREA
        && thickness >= MIN_THICKNESS
        && best->span >= MIN_SPAN && best->span <= MAX_SPAN
        && best->compact >= MIN_COMPACT
        && !best->near_mouth;
    result.factor.summary = std::string(best->side == Side::WEST ? "west" : "east")
        + " side, sticks out " + percent(best->depth) + ", height " + percent(best->span)
        + (best->near_mouth ? ", at a river mouth" : "");
    return result;
}


IslandFactorResult score_secret_beach(const cv::Mat& sand, std::optional<Side> peninsula){
    const int width = sand.cols;
    const int height = sand.rows;
    const double pixels = (double)width * height;
    std::optional<Component> beach;
    for (const Component& part : components(sand)){
        const double area = part.area / pixels;
        if (area < 0.00065 || area > 0.018
            || part.y > height * 0.10 || part.height > height * 0.10 || part.width > width * 0.14
        ){
            continue;
        }
        if (!beach || part.area * part.solidity() > beach->area * beach->solidity()){
            beach = part;
        }
    }
    IslandFactorResult result;
    if (!beach){
        result.summary = "not found";
        return result;
    }
    const double x = beach->center_x / width;
    const double edge = std::min(x, 1 - x);
    const Side side = x < 0.5 ? Side::WEST : Side::EAST;
    const bool same_side = peninsula && *peninsula == side;
    result.score = clamp01((1 - ratio_score(edge, 0.31, 0.39)) * 0.82 + (same_side ? 0.18 : 0));
    result.passed = edge <= 0.38;
    result.summary = std::string(side == Side::WEST ? "west" : "east") + ", " + percent(edge) + " from the side";
    return result;
}


std::vector<float> smooth_line(const std::vector<float>& line, int kernel){
    const cv::Mat in(1, (int)line.size(), CV_32F, const_cast<float*>(line.data()));
    cv::Mat out;
    cv::GaussianBlur(in, out, cv::Size(kernel, 1), 0);
    return std::vector<float>(out.begin<float>(), out.end<float>());
}

IslandFactorResult score_beach_shape(const cv::Mat& sand, const cv::Mat& structure){
    const int width = sand.cols;
    const int height = sand.rows;
    //  The airport and the pier cut into the beach: what touches the sand
    //  counts as coast.
    const cv::Mat coast = sand | (structure & widen(sand, 3));
    const int least_sand = std::max(3, round_even(height * 0.065));

    std::vector<int> columns;
    std::vector<float> lowest;
    for (int x = 0; x < width; x++){
        int last = -1;
        for (int y = 0; y < height; y++){
            if (coast.at<uint8_t>(y, x) != 0){
                last = y;
            }
        }
        if (last >= 0 && cv::countNonZero(sand.col(x)) >= least_sand){
            columns.push_back(x);
            lowest.push_back((float)last);
        }
    }
    IslandFactorResult result;
    if ((double)columns.size() < width * 0.42){
        result.summary = "the coast was not recognised";
        return result;
    }

    //  The line of the coast, with the missing columns filled in.
    const std::vector<double> places(columns.begin(), columns.end());
    const int start = (int)percentile(places, 5);
    const int end = (int)percentile(places, 95);
    std::vector<float> line;
    size_t next = 0;
    for (int x = start; x <= end; x++){
        while (next < columns.size() && columns[next] < x){
            next++;
        }
        if (next == columns.size()){
            line.push_back(lowest.back());
        }else if (columns[next] == x || next == 0){
            line.push_back(lowest[next]);
        }else{
            const double part = (double)(x - columns[next - 1]) / (columns[next] - columns[next - 1]);
            line.push_back((float)(lowest[next - 1] + (lowest[next] - lowest[next - 1]) * part));
        }
    }

    const int fine = std::max(5, round_even(width * 0.035) / 2 * 2 + 1);
    const int broad = std::max(17, round_even(width * 0.19) / 2 * 2 + 1);
    const std::vector<float> smooth = smooth_line(line, fine);
    const std::vector<float> base = smooth_line(smooth, broad);
    std::vector<double> residual;
    for (size_t c = 0; c < smooth.size(); c++){
        residual.push_back((double)(smooth[c] - base[c]));
    }
    const double amplitude = (percentile(residual, 95) - percentile(residual, 5)) / height;
    double curvature = 1;
    if (smooth.size() >= 3){
        double sum = 0;
        for (size_t c = 2; c < smooth.size(); c++){
            sum += std::abs((double)smooth[c] - 2.0 * smooth[c - 1] + smooth[c - 2]);
        }
        curvature = sum / (double)(smooth.size() - 2) / height;
    }

    int turns = 0;
    int direction = 0;
    const size_t step = (size_t)std::max(2, round_even(width * 0.018));
    for (size_t c = step; c < residual.size(); c += step){
        const double change = residual[c] - residual[c - step];
        if (std::abs(change) < height * 0.003){
            continue;
        }
        const int sign = change > 0 ? 1 : -1;
        turns += direction != 0 && sign != direction ? 1 : 0;
        direction = sign;
    }

    result.score =
        (1 - ratio_score(amplitude, 0.018, 0.075)) * 0.52
        + (1 - ratio_score(curvature, 0.0012, 0.009)) * 0.30
        + (1 - ratio_score(turns, 3, 9)) * 0.18;
    result.passed = result.score >= 0.68;
    result.summary = "waves of " + percent(amplitude) + ", " + std::to_string(turns) + " turns";
    return result;
}



//  Some capture cards break one rock into pieces of nearly the same grey.
//  The pieces that lie close to the large rock, on the side of the land,
//  belong to it; what is left are loose rocks.
std::vector<Component> loose_rocks(
    const Component& large, const std::vector<Component>& all, Side side, int coast_x, int width, int height
){
    const int max_x = std::max(2, round_even(width * 0.02));
    const int max_y = std::max(3, round_even(height * 0.12));
    const int tolerance = std::max(1, round_even(width * 0.005));

    std::vector<Component> formation{large};
    std::vector<Component> remaining;
    for (const Component& part : all){
        if (part.label != large.label){
            remaining.push_back(part);
        }
    }
    auto belongs = [&](const Component& part){
        const bool landward = side == Side::WEST
            ? part.x >= coast_x - tolerance
            : part.max_x() <= coast_x + tolerance;
        return landward && std::any_of(formation.begin(), formation.end(), [&](const Component& member){
            const int gap_x = std::max({member.x - part.max_x() - 1, part.x - member.max_x() - 1, 0});
            const int gap_y = std::max({member.y - part.max_y() - 1, part.y - member.max_y() - 1, 0});
            return gap_x <= max_x && gap_y <= max_y;
        });
    };
    while (true){
        std::vector<Component> joined;
        std::vector<Component> rest;
        for (const Component& part : remaining){
            (belongs(part) ? joined : rest).push_back(part);
        }
        if (joined.empty()){
            return remaining;
        }
        formation.insert(formation.end(), joined.begin(), joined.end());
        remaining = std::move(rest);
    }
}

IslandFactorResult score_rocks(const cv::Mat& rock, const Bounds& sand, const cv::Mat& water){
    const int width = rock.cols;
    const int height = rock.rows;
    const double pixels = (double)width * height;

    auto is_tall = [&](const Component& c){
        return c.area / pixels >= 0.0030
            && (double)c.height / height >= 0.10
            && (double)c.width / width >= 0.035
            && c.solidity() >= 0.45;
    };
    auto is_large = [&](const Component& c){
        return is_tall(c) || (
            c.area / pixels >= 0.00245
            && (double)c.height / height >= 0.06
            && (double)c.width / width >= 0.045
            && c.aspect() >= 0.75 && c.aspect() <= 1.45
            && c.solidity() >= 0.50 && c.solidity() <= 0.78
        );
    };
    //  The game has a certain amount of rock for both sides together. With a
    //  very large one at one side, the other can be a smaller oval.
    auto is_smaller_half = [&](const Component& c){
        return c.area / pixels >= 0.0012
            && (double)c.height / height >= 0.06
            && (double)c.width / width >= 0.025
            && c.aspect() >= 0.42 && c.aspect() <= 0.80
            && c.solidity() >= 0.55;
    };
    auto is_loose = [&](const Component& c){
        return c.area / pixels >= 0.00035
            && ((double)c.height / height >= 0.025 || (double)c.width / width >= 0.015);
    };

    const std::vector<Mouth> mouths = find_mouths(water);
    std::array<std::vector<Component>, 2> sides;    //  west, east
    for (const Component& part : components(close_gaps(rock, 2))){
        size_t side;
        if (std::abs(part.center_x - sand.min_x) <= width * 0.075){
            side = 0;
        }else if (std::abs(part.center_x - sand.max_x) <= width * 0.075){
            side = 1;
        }else{
            continue;
        }
        if (part.area < 2 || (part.width < 2 && part.height < 2)){
            continue;
        }
        const bool large = is_large(part);
        //  Every map has rocks in the north-west and the north-east.
        if (part.center_y < sand.min_y + height * 0.11 && !is_tall(part)){
            continue;
        }
        //  The pier.
        if (part.center_y >= sand.max_y - height * 0.14
            && (double)part.width / width >= 0.018
            && (double)part.height / height <= 0.035
        ){
            continue;
        }
        if (part.center_y > sand.max_y - height * 0.04){
            continue;
        }
        //  Every river mouth has two small rocks of its own. With two mouths
        //  at one side the last of them counts, as in the original.
        if (!large){
            const Mouth* side_mouth = nullptr;
            bool at_south_mouth = false;
            for (const Mouth& mouth : mouths){
                if (mouth.side == (side == 0 ? Side::WEST : Side::EAST)){
                    side_mouth = &mouth;
                }
                at_south_mouth |= mouth.side == Side::SOUTH
                    && part.center_y >= sand.max_y - height * 0.12
                    && std::abs(part.center_x / width - mouth.position) <= 0.08;
            }
            if (side_mouth != nullptr && std::abs(part.center_y / height - side_mouth->position) <= 0.10){
                continue;
            }
            if (at_south_mouth){
                continue;
            }
        }
        sides[side].push_back(part);
    }

    //  The parts are in the order of their size: the first that fits is the
    //  largest.
    std::array<std::optional<Component>, 2> primary;
    for (size_t side = 0; side < 2; side++){
        const auto found = std::find_if(sides[side].begin(), sides[side].end(), is_large);
        if (found != sides[side].end()){
            primary[side] = *found;
        }
    }
    if (primary[0].has_value() != primary[1].has_value()){
        const size_t large_side = primary[0] ? 0 : 1;
        const size_t other = 1 - large_side;
        const auto found = std::find_if(sides[other].begin(), sides[other].end(), is_smaller_half);
        if (found != sides[other].end() && (primary[large_side]->area + found->area) / pixels >= 0.0060){
            primary[other] = *found;
        }
    }

    size_t large = 0;
    size_t loose = 0;
    double solidity = 0;
    for (size_t side = 0; side < 2; side++){
        std::vector<Component> rest = sides[side];
        if (primary[side]){
            large++;
            solidity += primary[side]->solidity();
            rest = loose_rocks(
                *primary[side], sides[side],
                side == 0 ? Side::WEST : Side::EAST, side == 0 ? sand.min_x : sand.max_x,
                width, height
            );
        }
        loose += (size_t)std::count_if(rest.begin(), rest.end(), is_loose);
    }
    solidity = large == 0 ? 0 : solidity / (double)large;

    //  One is the best, one at each side is nearly as good.
    IslandFactorResult result;
    result.score =
        (large == 1 ? 1 : large == 2 ? 0.92 : 0.08) * 0.72
        + (loose == 0 ? 1 : loose == 1 ? 0.35 : 0) * 0.20
        + ratio_score(solidity, 0.18, 0.48) * 0.08;
    result.passed = large > 0 && loose == 0 && solidity >= 0.45;
    result.summary = std::to_string(large) + " large, " + std::to_string(loose) + " loose";
    return result;
}



//  The best part for the plaza or the airport, with how sure it is.
std::pair<std::optional<Component>, double> find_building(
    const std::vector<Component>& parts, int width, int height, bool airport
){
    std::optional<Component> best;
    double best_score = 0;
    for (const Component& part : parts){
        const double x = part.center_x / width;
        const double y = part.center_y / height;
        const double area = (double)part.area / (width * height);
        const double square = (double)std::min(part.width, part.height) / std::max(part.width, part.height);
        const double centered = clamp01(1 - std::abs(x - 0.5) / 0.38);
        double score = 0;
        if (!airport && x >= 0.18 && x <= 0.82 && y >= 0.28 && y <= 0.76){
            const double vertical = clamp01(1 - std::abs(y - 0.57) / 0.31);
            const double size = std::min(ratio_score(area, 0.001, 0.009), clamp01((0.065 - area) / 0.03));
            score = centered * 0.28 + vertical * 0.20 + size * 0.30 + square * 0.22;
        }
        if (airport && x >= 0.12 && x <= 0.88 && y >= 0.72 && y <= 0.94 && square >= 0.28){
            const double south = ratio_score(y, 0.72, 0.90);
            const double size = std::min(ratio_score(area, 0.0008, 0.007), clamp01((0.075 - area) / 0.035));
            score = centered * 0.30 + south * 0.28 + size * 0.28 + square * 0.14;
        }
        if (score > best_score){
            best = part;
            best_score = score;
        }
    }
    return {best, clamp01(best_score)};
}

std::pair<IslandFactorResult, double> score_airport_plaza(const cv::Mat& structure){
    const int width = structure.cols;
    const int height = structure.rows;
    std::vector<Component> parts;
    for (const Component& part : components(widen(structure))){
        const double area = (double)part.area / (width * height);
        if (area >= 0.0008 && area <= 0.08){
            parts.push_back(part);
        }
    }
    const auto [plaza, plaza_confidence] = find_building(parts, width, height, false);
    const auto [airport, airport_confidence] = find_building(parts, width, height, true);

    IslandFactorResult result;
    if (!plaza || !airport || plaza->label == airport->label){
        result.summary = "not found";
        return {result, 0};
    }
    //  The exit of the airport is left of the middle of the building.
    const double exit_x = airport->center_x / width - 0.023;
    const double airport_y = airport->center_y / height;
    const double plaza_x = plaza->center_x / width;
    const double plaza_y = plaza->center_y / height;
    const double out_of_line = std::abs(exit_x - plaza_x);
    const double distance = std::hypot(exit_x - plaza_x, airport_y - plaza_y);
    const double airport_off = std::abs(exit_x - 0.5);
    const double plaza_off = std::abs(plaza_x - 0.5);

    const double centered = (clamp01(1 - airport_off / 0.10) + clamp01(1 - plaza_off / 0.10)) / 2;
    result.score = centered * 0.32
        + clamp01(1 - out_of_line / 0.04) * 0.43
        + ratio_score(distance, 0.15, 0.20) * 0.25;
    //  A bit more off the middle is fine when the two are right in line.
    const bool in_the_middle =
        (airport_off <= 0.05 && plaza_off <= 0.05)
        || (airport_off <= 0.08 && plaza_off <= 0.08 && out_of_line <= 0.01);
    result.passed = in_the_middle && out_of_line <= 0.02 && distance >= 0.20 && airport_y > plaza_y;
    result.summary = "out of line " + percent(out_of_line) + ", airport " + percent(airport_off)
        + " and plaza " + percent(plaza_off) + " off the middle, " + percent(distance) + " apart";
    return {result, std::min(plaza_confidence, airport_confidence)};
}


std::pair<IslandFactorResult, double> score_mouths(const cv::Mat& river, const cv::Mat& water){
    const int width = river.cols;
    const int height = river.rows;
    const double pixels = (double)width * height;
    //  How much river there is: the largest part that is long enough.
    int river_area = 0;
    for (const Component& part : components(close_gaps(river, 3))){
        const bool is_long = (double)part.width / width >= 0.12 || (double)part.height / height >= 0.12;
        if (part.area / pixels >= 0.004 && is_long){
            river_area = part.area;
            break;
        }
    }

    const std::vector<Mouth> mouths = find_mouths(water);
    std::array<size_t, 3> count{};
    for (const Mouth& mouth : mouths){
        count[(size_t)mouth.side]++;
    }
    const size_t south = count[(size_t)Side::SOUTH];
    IslandFactorResult result;
    result.passed = mouths.size() == 2 && south < 2;
    result.score = mouths.size() == 2 ? (south < 2 ? 1 : 0.08) : mouths.size() == 1 ? 0.38 : 0.05;
    const char* names[] = {"west", "east", "south"};
    for (Side side : {Side::SOUTH, Side::WEST, Side::EAST}){
        for (size_t c = 0; c < count[(size_t)side]; c++){
            result.summary += (result.summary.empty() ? "" : " and ") + std::string(names[(size_t)side]);
        }
    }
    if (result.summary.empty()){
        result.summary = "not found";
    }
    return {result, ratio_score(river_area / pixels, 0.008, 0.035)};
}


constexpr std::array<double, ISLAND_FACTORS> WEIGHTS{0.23, 0.23, 0.16, 0.13, 0.13, 0.12};
//  Below this the picture is not clear enough to say anything.
constexpr double MIN_CONFIDENCE = 0.42;

}



IslandMapResult read_island_map(const cv::Mat& bgr){
    IslandMapResult result;
    if (bgr.empty()){
        return result;
    }
    const cv::Mat map = crop_to_map(without_cursor(bgr));
    cv::Mat small;
    cv::resize(map, small, cv::Size(192, 144), 0, 0, cv::INTER_AREA);
    const Masks masks = segment(small);
    //  The rocks are small: they get twice the pixels.
    cv::Mat large;
    cv::resize(map, large, cv::Size(384, 288), 0, 0, cv::INTER_AREA);
    const Masks large_masks = segment(large);

    auto factor = [&](IslandFactor which) -> IslandFactorResult&{
        return result.factors[(size_t)which];
    };
    factor(IslandFactor::ROCKS) = score_rocks(large_masks.rock, mask_bounds(large_masks.sand), large_masks.water);
    double building_confidence;
    std::tie(factor(IslandFactor::AIRPORT_PLAZA), building_confidence) = score_airport_plaza(masks.structure);
    const PeninsulaResult peninsula = score_peninsula(outline_grass(small), masks.water);
    factor(IslandFactor::PENINSULA) = peninsula.factor;
    factor(IslandFactor::SECRET_BEACH) = score_secret_beach(masks.sand, peninsula.side);
    factor(IslandFactor::BEACH_SHAPE) = score_beach_shape(masks.sand, masks.structure);
    double river_confidence;
    std::tie(factor(IslandFactor::RIVER_MOUTHS), river_confidence) = score_mouths(masks.river, masks.water);

    const double pixels = (double)small.total();
    const double color_confidence = (
        ratio_score(cv::countNonZero(masks.grass) / pixels, 0.16, 0.42)
        + ratio_score(cv::countNonZero(masks.sand) / pixels, 0.015, 0.08)
        + ratio_score(cv::countNonZero(masks.water) / pixels, 0.09, 0.28)
    ) / 3;
    result.confidence = clamp01(color_confidence * 0.55 + building_confidence * 0.25 + river_confidence * 0.20);
    return result;
}


IslandVerdict judge_island(const IslandMapResult& map, const IslandWishes& wishes){
    double sum = 0;
    double weights = 0;
    bool all = true;
    for (size_t c = 0; c < ISLAND_FACTORS; c++){
        if (!wishes[c]){
            continue;
        }
        sum += map.factors[c].score * WEIGHTS[c];
        weights += WEIGHTS[c];
        all &= map.factors[c].passed;
    }
    IslandVerdict verdict;
    //  Without a wish, every clear map is good.
    const double score = weights > 0 ? sum / weights : 1;
    const bool clear = map.confidence >= MIN_CONFIDENCE;
    verdict.passed = all && clear;
    verdict.score = !clear ? score * map.confidence : all ? score : std::min(score, 0.69);
    return verdict;
}

std::string describe_island(const IslandMapResult& map, const IslandWishes& wishes){
    std::string text;
    for (size_t c = 0; c < ISLAND_FACTORS; c++){
        if (!wishes[c]){
            continue;
        }
        text += text.empty() ? "" : "; ";
        text += std::string(island_factor_name((IslandFactor)c)) + (map.factors[c].passed ? " yes" : " no")
            + " (" + map.factors[c].summary + ")";
    }
    return text;
}


}
}
