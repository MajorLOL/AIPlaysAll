/*  AIPlaysAll Pokemon GO Cards (what the game puts over the map on its first start of a day, in the Pokémon GO bot)
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  See the header.
 *
 */

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>
#include <opencv2/imgproc.hpp>
#include "AIPlaysAll_PokemonGoCards.h"
#include "AIPlaysAll_PokemonGoRepairs.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace PokemonGo{
namespace Cards{

namespace{

Loop::Point on_canvas(double fx, double fy){
    return Loop::Point{(int)(fx * Loop::REF_W), (int)(fy * Loop::REF_H)};
}


//  ---- the round X

const int X_WIDTH = 884;                            //  the picture is looked at this wide
const double X_FROM = 0.74;                         //  the middle of the X is below this row ...
const double X_RADIUS[2] = {0.030, 0.100};          //  ... and its button this big (radius, in screen widths; seen: 0.040 to 0.060)
const int X_INK = 40;                               //  the X is this much lighter or darker than the disc that it stands on ...
const int X_ARM = 30;                               //  ... each of its four arms at least this much ...
const int X_RING = 25;                              //  ... and the ring around it this much
const int X_EVEN = 30;                              //  the disc itself has one colour: its lightest and darkest spots differ less than this

struct Offset{
    double x;
    double y;
};
const std::array<double, 4> ARM_AT = {0.08, 0.14, 0.20, 0.25};          //  in radii from the middle, on each of the four arms
const std::array<double, 4> DISC_AT = {0.16, 0.24, 0.34, 0.48};         //  above, below, left and right of the middle: no ink
const std::array<double, 2> BEYOND_AT = {0.46, 0.56};                   //  past the end of an arm, inside the ring: no ink
const std::array<double, 5> RING_AT = {0.72, 0.76, 0.80, 0.84, 0.88};
const int RING_POINTS = 16;
const int RING_NEEDED = 13;                                             //  so many of them have to be the ring (something can lie over its edge)

std::vector<Offset> arm_points(){                   //  arm after arm
    std::vector<Offset> out;
    for (int sx : {-1, 1}){
        for (int sy : {-1, 1}){
            for (double t : ARM_AT){
                out.push_back({sx * t * std::sqrt(0.5), sy * t * std::sqrt(0.5)});
            }
        }
    }
    return out;
}
std::vector<Offset> disc_points(){
    std::vector<Offset> out;
    for (double t : DISC_AT){
        out.push_back({t, 0});
        out.push_back({-t, 0});
        out.push_back({0, t});
        out.push_back({0, -t});
    }
    for (int sx : {-1, 1}){
        for (int sy : {-1, 1}){
            for (double t : BEYOND_AT){
                out.push_back({sx * t * std::sqrt(0.5), sy * t * std::sqrt(0.5)});
            }
        }
    }
    return out;
}
std::vector<Offset> ring_points(){
    std::vector<Offset> out;
    for (int i = 0; i < RING_POINTS; i++){
        const double a = (i + 0.5) * 2 * CV_PI / RING_POINTS;
        out.push_back({std::cos(a), std::sin(a)});
    }
    return out;
}

//  How much the picture looks like the X with its middle at (cx, cy) and this radius; nothing: it is none.
std::optional<double> x_score(const cv::Mat& grey, double cx, double cy, double radius){
    static const std::vector<Offset> ARMS = arm_points();
    static const std::vector<Offset> DISC = disc_points();
    static const std::vector<Offset> RING = ring_points();
    auto at = [&](const Offset& o, double scale){
        const int x = std::clamp((int)std::lround(cx + o.x * scale), 0, grey.cols - 1);
        const int y = std::clamp((int)std::lround(cy + o.y * scale), 0, grey.rows - 1);
        return (int)grey.ptr<uchar>(y)[x];
    };
    int lowest = 255;
    int highest = 0;
    double disc = 0;
    for (const Offset& o : DISC){
        const int v = at(o, radius);
        lowest = std::min(lowest, v);
        highest = std::max(highest, v);
        if (highest - lowest >= X_EVEN){
            return std::nullopt;
        }
        disc += v;
    }
    disc /= (double)DISC.size();
    std::array<double, 4> arms = {};
    double ink = 0;
    for (size_t i = 0; i < ARMS.size(); i++){
        const double v = at(ARMS[i], radius) - disc;
        arms[i / ARM_AT.size()] += v / (double)ARM_AT.size();
        ink += v / (double)ARMS.size();
    }
    if (std::abs(ink) <= X_INK){
        return std::nullopt;
    }
    const double sign = ink > 0 ? 1 : -1;
    double weakest = 255;
    for (double arm : arms){
        weakest = std::min(weakest, sign * arm);
    }
    if (weakest <= X_ARM){
        return std::nullopt;
    }
    double ring = -255;
    for (double t : RING_AT){
        std::array<double, RING_POINTS> found = {};
        for (int i = 0; i < RING_POINTS; i++){
            found[(size_t)i] = sign * (at(RING[(size_t)i], t * radius) - disc);
        }
        std::sort(found.begin(), found.end());
        ring = std::max(ring, found[RING_POINTS - RING_NEEDED]);
    }
    if (ring <= X_RING){
        return std::nullopt;
    }
    return weakest + std::min(ring, 80.0);
}


//  ---- the words

//  The words of a line without the spaces and marks between them ("MAYBE LATER." is MAYBELATER).
QString letters(const QString& text){
    QString out;
    for (const QChar c : text.toUpper()){
        if (c.isLetter()){
            out += c;
        }
    }
    return out;
}

//  A text that is only a no: the card goes away and nothing happens.
QString says_no(const QString& text){
    const QString said = letters(text);
    for (const char* no : {"MAYBE LATER", "NOT NOW", "NO THANKS", "REMIND ME LATER"}){
        if (Nav::like(said, letters(no), 0.85)){
            return no;
        }
    }
    return QString();
}

bool has_word(const Nav::Lines& lines, const char* word){
    for (const Nav::Line& line : lines){
        for (const Nav::Word& w : line.words){
            if (Nav::like(Nav::plain(w.text), word, 0.85)){
                return true;
            }
        }
    }
    return false;
}

//  The middle of a line that was read, on the canvas.
Loop::Point middle_of(const Nav::Line& line, const cv::Mat& img){
    double x = line.x;
    if (!line.words.empty()){
        x = (line.words.front().x + line.words.back().x) / 2.0;
    }
    return on_canvas(x / img.cols, (double)line.y / img.rows);
}


const double UNDER_BUTTON[2] = {0.004, 0.085};      //  the words under a green button: this far under it (in screen heights) ...
const double UNDER_SIDES[2] = {0.20, 0.80};         //  ... between these columns
const int WHITE = 205;                              //  a white letter: its darkest colour is lighter than this ...
const double WHITE_LEAST = 0.002;                   //  ... and the letters are more than this share of that part ...
const double WHITE_MOST = 0.25;                     //  ... and less than this (a white card is no text)
const double CONTINUE_FROM = 0.83;                  //  CONTINUE without a button around it: below this row

//  The white letters of a part of the picture as black ones on white, and the middle of the rows that they are in (in rows of the part).
cv::Mat white_letters(const cv::Mat& part, double& middle){
    cv::Mat out(part.rows, part.cols, CV_8UC1, cv::Scalar(255));
    int first = -1;
    int last = -1;
    for (int y = 0; y < part.rows; y++){
        const cv::Vec3b* from = part.ptr<cv::Vec3b>(y);
        uchar* to = out.ptr<uchar>(y);
        int count = 0;
        for (int x = 0; x < part.cols; x++){
            if (std::min({from[x][0], from[x][1], from[x][2]}) > WHITE){
                to[x] = 0;
                count++;
            }
        }
        if (count > 0){
            first = first < 0 ? y : first;
            last = y;
        }
    }
    middle = first < 0 ? part.rows / 2.0 : (first + last) / 2.0;
    return out;
}

}


std::optional<Vision::Spot> round_x(const cv::Mat& img){
    if (img.empty() || img.type() != CV_8UC3 || img.cols < 100 || img.rows < 100){
        return std::nullopt;
    }
    const int top = (int)(img.rows * (X_FROM - X_RADIUS[1]));
    const double scale = (double)X_WIDTH / img.cols;
    cv::Mat grey;
    cv::cvtColor(img.rowRange(std::max(top, 0), img.rows), grey, cv::COLOR_BGR2GRAY);
    cv::resize(grey, grey, cv::Size(X_WIDTH, std::max((int)std::lround(grey.rows * scale), 1)), 0, 0, scale < 1 ? cv::INTER_AREA : cv::INTER_LINEAR);
    cv::GaussianBlur(grey, grey, cv::Size(3, 3), 0);
    const double cx = X_WIDTH / 2.0;
    const double from = (X_FROM * img.rows - std::max(top, 0)) * scale;
    std::optional<Vision::Spot> best;
    double best_score = 0;
    for (double radius = X_RADIUS[0] * X_WIDTH; radius <= X_RADIUS[1] * X_WIDTH; radius += 1){
        for (double cy = from; cy < grey.rows - 0.6 * radius; cy += 1){
            const std::optional<double> score = x_score(grey, cx, cy, radius);
            if (score.has_value() && (!best.has_value() || *score > best_score)){
                best_score = *score;
                best = Vision::Spot{0.5, (cy / scale + std::max(top, 0)) / img.rows};
            }
        }
    }
    return best;
}


std::optional<Vision::Spot> warning_sign(const cv::Mat& img){
    if (img.empty() || img.type() != CV_8UC3){
        return std::nullopt;
    }
    const int w = 221;
    const int h = 276;
    cv::Mat small, hsv, yellow;
    cv::resize(img, small, cv::Size(w, h), 0, 0, cv::INTER_AREA);
    cv::cvtColor(small(cv::Range((int)(0.17 * h), (int)(0.66 * h)), cv::Range((int)(0.15 * w), (int)(0.85 * w))), hsv, cv::COLOR_BGR2HSV);
    cv::inRange(hsv, cv::Scalar(24, 60, 235), cv::Scalar(34, 140, 255), yellow);
    if (cv::countNonZero(yellow) < 0.15 * (double)yellow.total()){
        return std::nullopt;
    }
    int first = -1;
    int last = -1;
    for (int y = 0; y < yellow.rows; y++){
        if (cv::countNonZero(yellow.row(y)) >= 6){
            first = first < 0 ? y : first;
            last = y;
        }
    }
    if (last - first < 0.25 * h){
        return std::nullopt;
    }
    //  A triangle on its base: wider and wider from the top down.
    double before = 0;
    for (double down : {0.15, 0.35, 0.55, 0.75, 0.93}){
        const int y = first + (int)(down * (last - first));
        int left = yellow.cols;
        int right = -1;
        const uchar* row = yellow.ptr<uchar>(y);
        for (int x = 0; x < yellow.cols; x++){
            if (row[x] != 0){
                left = std::min(left, x);
                right = x;
            }
        }
        const double wide = right < left ? 0 : (double)(right - left + 1) / w;
        if (wide < before + 0.05){
            return std::nullopt;
        }
        before = wide;
    }
    if (before < 0.35){
        return std::nullopt;
    }
    for (const Vision::Button& button : Vision::wide_buttons(img, 0.6)){
        if (button.color == "green"){
            return Vision::button_spot(button);
        }
    }
    return std::nullopt;
}


bool something_to_tap(const cv::Mat& img){
    if (img.empty()){
        return false;
    }
    for (const Vision::Button& button : Vision::wide_buttons(img)){
        if (button.color == "green"){
            return true;
        }
    }
    return round_x(img).has_value();
}


bool update_question(const Nav::Lines& lines){
    return has_word(lines, "VERSION") && (has_word(lines, "UPDATE") || has_word(lines, "AVAILABLE"));
}


std::optional<WayOut> refusal(const cv::Mat& img, const Nav::Lines& lines, const ReadLine& read){
    if (img.empty() || has_word(lines, "SHIELD") || has_word(lines, "ATTACK")){     //  (a fight asks with NOT NOW whether a shield is used)
        return std::nullopt;
    }
    for (const Nav::Line& line : lines){
        const QString no = says_no(line.text);
        if (!no.isEmpty()){
            return WayOut{middle_of(line, img), no};
        }
    }
    //  White words under a green button: MAYBE LATER of the Weekly Challenge stands on light green, which the reading of the whole screen leaves out.
    for (const Vision::Button& button : Vision::wide_buttons(img)){
        if (button.color != "green"){
            continue;
        }
        const int y0 = (int)((button.y1 + UNDER_BUTTON[0]) * img.rows);
        const int y1 = std::min((int)((button.y1 + UNDER_BUTTON[1]) * img.rows), img.rows);
        if (y1 - y0 >= 20){
            double middle = 0;
            const cv::Mat black = white_letters(
                img(cv::Range(y0, y1), cv::Range((int)(UNDER_SIDES[0] * img.cols), (int)(UNDER_SIDES[1] * img.cols))), middle);
            const double inked = 1.0 - (double)cv::countNonZero(black) / (double)black.total();
            if (inked > WHITE_LEAST && inked < WHITE_MOST){
                const QString no = says_no(read(black));
                if (!no.isEmpty()){
                    return WayOut{on_canvas(0.5, (y0 + middle) / img.rows), no};
                }
            }
        }
        break;                          //  (only the lowest one)
    }
    return std::nullopt;
}


std::optional<WayOut> way_out(const cv::Mat& img, const Nav::Lines& lines, const ReadLine& read, bool with_x){
    if (img.empty()){
        return std::nullopt;
    }
    if (const std::optional<Vision::Spot> ok = warning_sign(img)){
        return WayOut{on_canvas(ok->x, ok->y), "OK of the notice of the start"};
    }
    if (update_question(lines)){
        for (const Nav::Line& line : lines){
            if (letters(line.text) == "CONTINUE"){
                return WayOut{middle_of(line, img), "CONTINUE (no update)"};
            }
        }
        return std::nullopt;
    }
    if (std::optional<WayOut> no = refusal(img, lines, read)){
        return no;
    }
    //  CONTINUE and nothing else on its line, at the bottom: 'Add these Trainers to become Great Friends!'
    for (const Nav::Line& line : lines){
        if (letters(line.text) == "CONTINUE" && line.y > CONTINUE_FROM * img.rows){
            return WayOut{middle_of(line, img), "CONTINUE"};
        }
    }
    if (with_x){
        if (const std::optional<Vision::Spot> x = round_x(img)){
            return WayOut{on_canvas(x->x, x->y), "the round X"};
        }
    }
    return std::nullopt;
}


bool close_card(Flow::Host& host, const cv::Mat& img, const Nav::Lines& lines, bool with_x){
    if (host.repaired(img, Repair::IN_MENUS)){          //  (a screen that is newer than this build)
        return true;
    }
    const std::optional<WayOut> out = way_out(img, lines, [&](const cv::Mat& line){ return host.ocr_line(line, 1); }, with_x);
    if (out.has_value()){
        host.log(QString("a card of the game is in the way - tapping %1 at (%2, %3)").arg(out->what).arg(out->at.x).arg(out->at.y));
        host.tap(out->at.x, out->at.y);
        return true;
    }
    if (update_question(lines)){
        host.log("Pokémon GO asks whether it may be updated - going back (its green button opens the store)");
        host.back();
        return true;
    }
    return false;
}


}
}
}
}
