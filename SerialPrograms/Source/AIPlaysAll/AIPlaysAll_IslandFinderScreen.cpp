/*  AIPlaysAll Island Finder: which screen of the start of the game this is
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  A C++ version of vision_service/screen_classifier.py and of parts of
 *  candidate_ocr.py and backend.py of island-finder
 *  (https://github.com/loopwic/island-finder), MIT License, Copyright (c)
 *  2026 Island Finder contributors. The order of the steps is that of the
 *  original, so the two can be compared.
 *
 */

#include <algorithm>
#include <cmath>
#include <functional>
#include <vector>
#include <opencv2/core.hpp>
#include <opencv2/imgproc.hpp>
#if CV_VERSION_MAJOR >= 5
//  OpenCV 5 moved the 2D geometry functions out of imgproc.
#include <opencv2/geometry.hpp>
#endif
#include "AIPlaysAll_IslandFinderKeyboard.h"
#include "AIPlaysAll_IslandFinderScreen.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


const char* island_screen_name(IslandScreen screen){
    switch (screen){
    case IslandScreen::NO_SIGNAL:       return "no picture";
    case IslandScreen::LOADING:         return "loading";
    case IslandScreen::NAME_KEYBOARD:   return "keyboard for the name";
    case IslandScreen::BIRTHDAY:        return "birthday";
    case IslandScreen::STYLE:           return "choice of style";
    case IslandScreen::APPEARANCE:      return "looks";
    case IslandScreen::CHOICE:          return "choice";
    case IslandScreen::MAPS:            return "four islands";
    case IslandScreen::HOME_MENU:       return "HOME menu";
    case IslandScreen::ACCOUNT:         return "choice of user";
    case IslandScreen::DIALOGUE:        return "talk";
    case IslandScreen::STARTUP:         return "title";
    case IslandScreen::UNKNOWN:         return "unknown";
    }
    return "";
}


namespace{

//  A part of the picture: left, top, width and height, each 0 to 1.
struct Region{
    double x;
    double y;
    double width;
    double height;
};
constexpr Region WHOLE{0, 0, 1, 1};

constexpr std::array<Region, ISLAND_MAPS> MAP_REGIONS{{
    {0.249, 0.291, 0.232, 0.253},
    {0.52, 0.296, 0.232, 0.251},
    {0.2495, 0.5715, 0.23, 0.247},
    {0.5205, 0.5685, 0.2305, 0.2525},
}};


double clamp01(double value){
    return std::max(0.0, std::min(1.0, value));
}
//  0 at "low", 1 at "low + range".
double rise(double value, double low, double range){
    return clamp01((value - low) / range);
}
//  Halves go to the even number, as in Python.
int round_even(double value){
    return (int)std::nearbyint(value);
}

cv::Mat crop(const cv::Mat& image, const Region& region){
    const int width = image.cols;
    const int height = image.rows;
    const int x0 = std::clamp(round_even(region.x * width), 0, width - 1);
    const int y0 = std::clamp(round_even(region.y * height), 0, height - 1);
    const int x1 = std::max(x0 + 1, std::min(width, round_even((region.x + region.width) * width)));
    const int y1 = std::max(y0 + 1, std::min(height, round_even((region.y + region.height) * height)));
    return image(cv::Rect(x0, y0, x1 - x0, y1 - y0));
}
double fraction(const cv::Mat& mask, const Region& region = WHOLE){
    const cv::Mat part = crop(mask, region);
    return (double)cv::countNonZero(part) / (double)part.total();
}

//  A mask of the pixels between two colours, both included.
cv::Mat between(const cv::Mat& hsv, const cv::Scalar& low, const cv::Scalar& high){
    cv::Mat mask;
    cv::inRange(hsv, low, high, mask);
    return mask;
}

//  The boxes of the connected parts of a mask, as parts of it.
struct Box{
    double width;       //  of the width of the region
    double height;
    double area;        //  of its pixels
    double aspect;      //  width over height, in pixels
};
std::vector<Box> boxes(const cv::Mat& mask, const Region& region){
    const cv::Mat part = crop(mask, region);
    cv::Mat labels;
    cv::Mat stats;
    cv::Mat centroids;
    const int count = cv::connectedComponentsWithStats(part, labels, stats, centroids, 8);
    std::vector<Box> list;
    for (int c = 1; c < count; c++){
        const int width = stats.at<int>(c, cv::CC_STAT_WIDTH);
        const int height = stats.at<int>(c, cv::CC_STAT_HEIGHT);
        list.push_back({
            (double)width / part.cols,
            (double)height / part.rows,
            (double)stats.at<int>(c, cv::CC_STAT_AREA) / (double)part.total(),
            (double)width / std::max(1, height)
        });
    }
    return list;
}
double best_box(const cv::Mat& mask, const Region& region, const std::function<double(const Box&)>& score){
    double best = 0;
    for (const Box& box : boxes(mask, region)){
        best = std::max(best, score(box));
    }
    return best;
}
double wide_box(const Box& box){
    return rise(box.width, 0.28, 0.55) * 0.46 + rise(box.height, 0.12, 0.66) * 0.24 + rise(box.area, 0.08, 0.55) * 0.30;
}
//  A bubble that is clearly wider than high, not a face or a poster.
double wide_bubble(const Box& box){
    if (box.aspect < 1.55 || box.width < 0.48 || box.height < 0.16 || box.area < 0.055){
        return 0;
    }
    return rise(box.aspect, 1.55, 1.55) * 0.28 + rise(box.width, 0.48, 0.48) * 0.34 + rise(box.area, 0.055, 0.38) * 0.38;
}

double edge_fraction(const cv::Mat& gray, const Region& region, double low, double high){
    cv::Mat edges;
    cv::Canny(crop(gray, region), edges, low, high);
    return (double)cv::countNonZero(edges) / (double)edges.total();
}


struct KeyGrid{
    int keys = 0;
    int rows = 0;
    double score = 0;
};
//  Rounded keys, five or more next to each other, in rows.
KeyGrid find_keys(const cv::Mat& gray){
    const cv::Mat lower = crop(gray, {0.03, 0.30, 0.94, 0.62});
    cv::Mat edges;
    cv::GaussianBlur(lower, edges, cv::Size(3, 3), 0);
    cv::Canny(edges, edges, 28, 92);
    cv::morphologyEx(edges, edges, cv::MORPH_CLOSE, cv::getStructuringElement(cv::MORPH_RECT, cv::Size(3, 3)));
    std::vector<std::vector<cv::Point>> contours;
    cv::findContours(edges, contours, cv::RETR_LIST, cv::CHAIN_APPROX_SIMPLE);

    std::vector<double> centers;
    for (const std::vector<cv::Point>& contour : contours){
        const cv::Rect box = cv::boundingRect(contour);
        const double area = (double)box.area() / (double)lower.total();
        const double aspect = (double)box.width / std::max(1, box.height);
        if (area >= 0.0025 && area <= 0.045
            && aspect >= 0.75 && aspect <= 4.8
            && box.width >= lower.cols * 0.035
            && box.height >= lower.rows * 0.055
        ){
            centers.push_back(box.y + box.height / 2.0);
        }
    }
    std::sort(centers.begin(), centers.end());

    struct Row{
        double center;
        int count;
    };
    std::vector<Row> rows;
    for (double center : centers){
        const auto row = std::find_if(rows.begin(), rows.end(), [&](const Row& r){
            return std::abs(center - r.center) <= lower.rows * 0.065;
        });
        if (row == rows.end()){
            rows.push_back({center, 1});
        }else{
            row->center = (row->center * row->count + center) / (row->count + 1);
            row->count++;
        }
    }
    KeyGrid grid;
    for (const Row& row : rows){
        if (row.count >= 5){
            grid.keys += row.count;
            grid.rows++;
        }
    }
    grid.score = std::min(rise(grid.keys, 12, 24), rise(grid.rows, 1, 3));
    return grid;
}


//  Water and grass in a map, 0 to 1.
double map_score(cv::Mat map){
    cv::Mat hsv;
    cv::cvtColor(map, hsv, cv::COLOR_BGR2HSV);
    //  A map that is still dim is made brighter first.
    std::array<int, 256> histogram{};
    for (int y = 0; y < hsv.rows; y++){
        for (int x = 0; x < hsv.cols; x++){
            histogram[hsv.at<cv::Vec3b>(y, x)[2]]++;
        }
    }
    auto value_at = [&](size_t place){
        size_t seen = 0;
        for (int value = 0; value < 256; value++){
            seen += (size_t)histogram[value];
            if (seen > place){
                return value;
            }
        }
        return 255;
    };
    const double place = 0.9 * (double)(hsv.total() - 1);
    const int low = value_at((size_t)place);
    const int high = value_at(std::min((size_t)place + 1, hsv.total() - 1));
    const double bright = low + (high - low) * (place - std::floor(place));
    const double scale = std::min(2.4, std::max(1.0, 150.0 / std::max(1.0, bright)));
    if (scale > 1.02){
        cv::Mat brighter;
        cv::convertScaleAbs(map, brighter, scale);
        map = brighter;
    }

    int water = 0;
    int grass = 0;
    for (int y = 0; y < map.rows; y++){
        const cv::Vec3b* row = map.ptr<cv::Vec3b>(y);
        for (int x = 0; x < map.cols; x++){
            const int b = row[x][0];
            const int g = row[x][1];
            const int r = row[x][2];
            water += g > r + 10 && b > r + 7 && g > 70 && b > 65 ? 1 : 0;
            grass += g > r + 15 && g > b + 8 && g > 62 ? 1 : 0;
        }
    }
    const double pixels = (double)map.total();
    const double balance = std::min(rise(water / pixels, 0.035, 0.18), rise(grass / pixels, 0.035, 0.16));
    return balance * 0.68 + rise(water / pixels + grass / pixels, 0.13, 0.42) * 0.32;
}

}



IslandScreenResult read_island_screen(const cv::Mat& bgr){
    if (bgr.cols < 640 || bgr.rows < 360){
        return {IslandScreen::NO_SIGNAL, 0};
    }
    cv::Mat frame;
    cv::resize(bgr, frame, cv::Size(480, 270), 0, 0, cv::INTER_AREA);
    cv::Mat hsv;
    cv::cvtColor(frame, hsv, cv::COLOR_BGR2HSV);
    cv::Mat gray;
    cv::cvtColor(frame, gray, cv::COLOR_BGR2GRAY);

    //  Hue goes to 180, saturation and value to 255.
    const cv::Mat dark = between(hsv, {0, 0, 0}, {180, 255, 34});
    const cv::Mat cream = between(hsv, {0, 0, 108}, {180, 104, 255});
    const cv::Mat teal = between(hsv, {68, 52, 78}, {104, 255, 255});
    const cv::Mat leaf_green = between(hsv, {31, 65, 72}, {72, 255, 255});
    const cv::Mat skin = between(hsv, {0, 28, 104}, {24, 176, 255});
    const cv::Mat yellow = between(hsv, {19, 90, 120}, {38, 255, 255});
    const cv::Mat pale_yellow = between(hsv, {16, 32, 118}, {43, 210, 255});
    const cv::Mat colorful = between(hsv, {0, 72, 58}, {180, 255, 255});
    const cv::Mat bright_neutral = between(hsv, {0, 0, 190}, {180, 42, 255});
    const cv::Mat system_neutral = between(hsv, {0, 0, 140}, {180, 48, 255});

    cv::Scalar mean;
    cv::Scalar deviation;
    cv::meanStdDev(gray, mean, deviation);
    const double light = mean[0] / 255;
    const double variation = deviation[0] / 255;

    //  A black screen: with text and its yellow arrow it is talk, with the
    //  picture in the corner it is loading.
    const double dark_part = fraction(dark);
    if (dark_part >= 0.92 || (light <= 0.075 && variation <= 0.08)){
        const double text = fraction(between(hsv, {0, 0, 150}, {180, 90, 255}), {0.20, 0.56, 0.60, 0.28});
        const double arrow = fraction(between(hsv, {15, 90, 90}, {40, 255, 255}), {0.40, 0.78, 0.20, 0.18});
        if (text >= 0.004 && arrow >= 0.004){
            return {IslandScreen::DIALOGUE, clamp01(0.72 + std::min(text, 0.02) * 8 + std::min(arrow, 0.02) * 6)};
        }
        const double corner = fraction(colorful, {0.80, 0.70, 0.20, 0.30});
        if (corner >= 0.018){
            return {IslandScreen::LOADING, clamp01(0.72 + corner * 2.8)};
        }
        return {IslandScreen::NO_SIGNAL, clamp01(std::max(dark_part, 1 - light * 5))};
    }
    if (variation <= 0.035){
        return {IslandScreen::LOADING, clamp01(1 - variation * 18)};
    }

    //  The four islands.
    std::array<double, ISLAND_MAPS> maps;
    for (size_t c = 0; c < ISLAND_MAPS; c++){
        maps[c] = map_score(crop_island_map(bgr, c));
    }
    const auto map_hits = std::count_if(maps.begin(), maps.end(), [](double score){ return score >= 0.54; });
    std::sort(maps.begin(), maps.end());
    const double map_mean = (maps[1] + maps[2] + maps[3]) / 3;
    if (map_hits >= 3 && map_mean >= 0.57){
        return {IslandScreen::MAPS, clamp01(0.55 + map_mean * 0.45)};
    }

    //  The console asks who plays: a white panel over the lower half.
    {
        const double top = fraction(system_neutral, {0.0, 0.0, 1.0, 0.18});
        const double cover = fraction(colorful, {0.04, 0.18, 0.92, 0.28});
        const double panel = fraction(bright_neutral, {0.0, 0.42, 1.0, 0.43});
        const double panel_color = fraction(colorful, {0.0, 0.42, 1.0, 0.43});
        const double edges = edge_fraction(gray, {0.32, 0.48, 0.40, 0.31}, 45, 130);
        const double score =
            rise(top, 0.84, 0.15) * 0.18
            + rise(cover, 0.08, 0.20) * 0.23
            + rise(panel, 0.84, 0.15) * 0.32
            + (1 - rise(panel_color, 0.015, 0.08)) * 0.15
            + rise(edges, 0.015, 0.07) * 0.12;
        if (score >= 0.72 && top >= 0.90 && cover >= 0.12 && panel >= 0.90 && panel_color <= 0.06 && edges >= 0.025){
            return {IslandScreen::ACCOUNT, clamp01(0.48 + score * 0.52)};
        }
    }
    //  The HOME menu: white above, the games in colour, white with icons
    //  below.
    {
        const double top = fraction(bright_neutral, {0.0, 0.0, 1.0, 0.18});
        const double games = fraction(colorful, {0.04, 0.20, 0.92, 0.50});
        const double icons = fraction(bright_neutral, {0.10, 0.68, 0.80, 0.16});
        const double edges = edge_fraction(gray, {0.04, 0.20, 0.92, 0.50}, 45, 130);
        const double score =
            rise(top, 0.82, 0.16) * 0.28
            + rise(games, 0.18, 0.30) * 0.30
            + rise(icons, 0.72, 0.25) * 0.24
            + rise(edges, 0.09, 0.18) * 0.18;
        if (score >= 0.72 && top >= 0.88 && games >= 0.20 && icons >= 0.78 && edges >= 0.10 && light >= 0.62){
            return {IslandScreen::HOME_MENU, clamp01(0.48 + score * 0.52)};
        }
    }

    //  The birthday goes before the choices: it has a wide green button too.
    const KeyGrid keys = find_keys(gray);
    {
        const double form = fraction(cream, {0.17, 0.14, 0.66, 0.66});
        const double edges = edge_fraction(gray, {0.17, 0.14, 0.66, 0.66}, 55, 145);
        const double score = rise(form, 0.28, 0.48) * 0.55 + rise(edges, 0.025, 0.09) * 0.25 + (1 - keys.score) * 0.20;
        if (score >= 0.68 && edges >= 0.035
            && fraction(teal, {0.24, 0.25, 0.58, 0.38}) >= 0.018
            && fraction(teal, {0.62, 0.32, 0.18, 0.28}) >= 0.20
            && fraction(skin, {0.08, 0.17, 0.34, 0.58}) < 0.055
        ){
            return {IslandScreen::BIRTHDAY, clamp01(0.46 + score * 0.54)};
        }
    }
    {
        const double panel = fraction(cream, {0.42, 0.20, 0.48, 0.58});
        const double button = fraction(teal, {0.43, 0.36, 0.45, 0.42});
        const std::vector<Box> buttons = boxes(teal, {0.43, 0.30, 0.45, 0.50});
        const bool any_button = std::any_of(buttons.begin(), buttons.end(), [](const Box& box){
            return box.area >= 0.018 && box.aspect >= 1.7;
        });
        const double score = rise(panel, 0.24, 0.53) * 0.42 + rise(button, 0.035, 0.25) * 0.34
            + best_box(cream, {0.38, 0.15, 0.55, 0.72}, wide_box) * 0.24;
        if (score >= 0.72 && button >= 0.055 && any_button){
            return {IslandScreen::CHOICE, clamp01(0.48 + score * 0.52)};
        }
    }
    if (keys.keys >= 20 && keys.rows >= 3 && keys.score >= 0.32){
        return {IslandScreen::NAME_KEYBOARD, clamp01(0.56 + keys.score * 0.44)};
    }

    const double talk = rise(fraction(cream, {0.12, 0.52, 0.76, 0.43}), 0.22, 0.54) * 0.48
        + best_box(cream, {0.08, 0.45, 0.84, 0.52}, wide_box) * 0.42
        + rise(fraction(yellow, {0.30, 0.76, 0.40, 0.22}), 0.001, 0.025) * 0.10;
    {
        //  Talk with a pale yellow bubble of answers at the upper right.
        const Region upper_right{0.62, 0.05, 0.36, 0.40};
        const double area = fraction(pale_yellow, upper_right);
        const double bubble = best_box(pale_yellow, upper_right, wide_bubble);
        const double score = rise(area, 0.055, 0.30) * 0.44 + bubble * 0.56;
        if (talk >= 0.55 && score >= 0.18 && area >= 0.075 && bubble >= 0.22){
            return {IslandScreen::CHOICE, clamp01(0.50 + score * 0.50)};
        }
    }
    {
        const double score = rise(fraction(leaf_green, {0.48, 0.05, 0.45, 0.25}), 0.055, 0.25) * 0.42
            + rise(fraction(skin, {0.48, 0.25, 0.45, 0.39}), 0.055, 0.25) * 0.32
            + rise(fraction(teal, {0.50, 0.68, 0.38, 0.22}), 0.025, 0.23) * 0.26;
        if (score >= 0.48){
            return {IslandScreen::APPEARANCE, clamp01(0.52 + score * 0.48)};
        }
    }
    {
        const Region middle{0.18, 0.22, 0.64, 0.56};
        const std::vector<Box> rounds = boxes(teal, middle);
        const auto count = std::count_if(rounds.begin(), rounds.end(), [](const Box& box){
            return box.area >= 0.012 && box.area <= 0.24 && box.aspect >= 0.55 && box.aspect <= 1.75;
        });
        const double score = clamp01((double)count / 2) * 0.72 + rise(fraction(teal, middle), 0.045, 0.30) * 0.28;
        if (score >= 0.58 && count >= 2){
            return {IslandScreen::STYLE, clamp01(0.5 + score * 0.5)};
        }
    }
    if (talk >= 0.55){
        return {IslandScreen::DIALOGUE, clamp01(0.48 + talk * 0.52)};
    }
    //  Bright, with a lot on it, and none of the above: a title.
    const double startup = rise(variation, 0.11, 0.20) * 0.55 + rise(light, 0.22, 0.48) * 0.45;
    if (startup >= 0.70){
        return {IslandScreen::STARTUP, clamp01(0.42 + startup * 0.48)};
    }
    return {IslandScreen::UNKNOWN, clamp01(0.52 - startup * 0.24)};
}



cv::Mat crop_island_map(const cv::Mat& bgr, size_t index){
    return crop(bgr, MAP_REGIONS[index]);
}

double island_maps_shown(const cv::Mat& bgr){
    double least = 1;
    for (size_t c = 0; c < ISLAND_MAPS; c++){
        cv::Mat hsv;
        cv::cvtColor(crop_island_map(bgr, c), hsv, cv::COLOR_BGR2HSV);
        least = std::min(least, fraction(between(hsv, {0, 51, 0}, {180, 255, 255})));
    }
    return least;
}

namespace{

cv::Mat small_gray(const cv::Mat& bgr, const cv::Size& size){
    cv::Mat gray;
    cv::cvtColor(bgr, gray, cv::COLOR_BGR2GRAY);
    cv::resize(gray, gray, size, 0, 0, cv::INTER_AREA);
    cv::GaussianBlur(gray, gray, cv::Size(5, 5), 0);
    return gray;
}

}

cv::Mat island_maps_signature(const cv::Mat& bgr){
    std::vector<cv::Mat> parts;
    for (size_t c = 0; c < ISLAND_MAPS; c++){
        parts.push_back(small_gray(crop_island_map(bgr, c), cv::Size(96, 64)));
    }
    cv::Mat all;
    cv::vconcat(parts, all);
    return all;
}
cv::Mat island_screen_signature(const cv::Mat& bgr){
    return small_gray(bgr, cv::Size(96, 54));
}
double island_signature_change(const cv::Mat& before, const cv::Mat& now){
    if (before.empty() || before.size() != now.size()){
        return 1;
    }
    return cv::norm(before, now, cv::NORM_L1) / (double)now.total() / 255;
}


char lit_keyboard_key(const cv::Mat& bgr){
    if (bgr.empty()){
        return 0;
    }
    const int width = bgr.cols;
    const int height = bgr.rows;
    const int x0 = round_even(width * 0.03);
    const int y0 = round_even(height * 0.53);
    cv::Mat hsv;
    cv::cvtColor(bgr(cv::Rect(
        x0, y0, round_even(width * 0.97) - x0, round_even(height * 0.94) - y0
    )), hsv, cv::COLOR_BGR2HSV);
    std::vector<std::vector<cv::Point>> contours;
    cv::findContours(between(hsv, {64, 48, 72}, {106, 255, 255}), contours, cv::RETR_EXTERNAL, cv::CHAIN_APPROX_SIMPLE);

    //  Where the first key is and how far apart they are.
    constexpr double FIRST_X = 0.068;
    constexpr double STEP_X = 0.0757;
    constexpr double FIRST_Y = 0.572;
    constexpr double STEP_Y = 0.0785;

    const double pixels = (double)width * height;
    char best_key = 0;
    double best_score = 0;
    for (const std::vector<cv::Point>& contour : contours){
        const double area = cv::contourArea(contour);
        const cv::Rect box = cv::boundingRect(contour);
        if (area / pixels < 0.00018 || box.width < width * 0.025 || box.height < height * 0.025){
            continue;
        }
        const double column = ((x0 + box.x + box.width / 2.0) / width - FIRST_X) / STEP_X;
        const double row = ((y0 + box.y + box.height / 2.0) / height - FIRST_Y) / STEP_Y;
        const int near_column = std::clamp((int)std::lround(column), 0, KEYBOARD_COLUMNS - 1);
        const int near_row = std::clamp((int)std::lround(row), 0, KEYBOARD_ROWS - 1);
        const double distance = std::hypot(column - near_column, row - near_row);
        if (distance > 0.58){
            continue;
        }
        const double score = clamp01(area / (pixels * 0.0012)) * (1 - distance);
        if (score > best_score){
            best_score = score;
            best_key = keyboard_key(near_column, near_row);
        }
    }
    return best_score >= 0.28 ? best_key : 0;
}


}
}
