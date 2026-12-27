/*  PokemonSwSh AutoStory: the banner with the name of an area
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <stddef.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>
#include "PokemonSwSh_AutoStoryAreaBanner.h"
#include "PokemonSwSh_AutoStoryImage.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{

using namespace StoryImage;


namespace{


//  A crimson bar out to the right edge, with a dark grey band under it. It is
//  215/34/85 in dayfine's frames, and from 167/15/68 to 245/6/72 with the colors of
//  other capture cards.
const Box BAR_END{1800, 900, 100, 84};
constexpr double MIN_RED = 90;
//  Of the three colors together.
constexpr double MIN_RED_SHARE = 0.5;
constexpr double MIN_BLUE_OVER_GREEN = 0.05;
const Box BAND{1850, 1008, 60, 30};
const Box STRIP{1080, 900, 840, 90};

//  A column of the strip is part of the bar when this much of it is crimson or
//  letters.
constexpr double MIN_BAR = 0.8;
constexpr double MIN_LETTER = 0.04;
//  The letters are white. A pixel is part of one from halfway between the bar
//  and the brightest of the letters, so a name keeps its width with the colors
//  of another capture card.
constexpr double LETTER_SHARE = 0.02;
constexpr int MIN_CONTRAST = 50;
//  Where the middle of the name is once the banner stands still.
constexpr double NAME_CENTER = 0.505;
constexpr double MAX_OFF_CENTER = 0.02;

constexpr double MAX_WIDTH_GAP = 0.015;
constexpr double MAX_PROFILE_GAP = 0.3;


bool is_crimson(const ImageStats& bar){
    const double sum = bar.average.sum();
    return bar.stddev.sum() <= 40
        && bar.average.r >= MIN_RED
        && bar.average.r >= MIN_RED_SHARE * sum
        && bar.average.b - bar.average.g >= MIN_BLUE_OVER_GREEN * sum;
}
bool is_band(const ImageStats& band){
    return band.average.sum() <= 300 && band.stddev.sum() <= 40;
}

//  The brightness that this share of the pixels reach in both green and blue,
//  of which the bar has little.
int brightest(const ImageViewRGB32& strip, double share){
    std::array<size_t, 256> counts = {};
    for (size_t y = 0; y < strip.height(); y++){
        for (size_t x = 0; x < strip.width(); x++){
            const Color pixel(strip.pixel(x, y));
            counts[std::min(pixel.green(), pixel.blue())]++;
        }
    }
    const double enough = share * (double)(strip.width() * strip.height());
    size_t seen = 0;
    for (size_t c = counts.size(); c-- > 0;){
        seen += counts[c];
        if ((double)seen >= enough){
            return (int)c;
        }
    }
    return 0;
}

struct Columns{
    std::vector<double> letters;
    std::vector<double> crimson;
};
//  Empty: there is nothing as white as letters on the bar.
Columns read_columns(const ImageViewRGB32& frame, const FloatPixel& bar){
    const ImageViewRGB32 strip = part(frame, STRIP);
    const int white = brightest(strip, LETTER_SHARE);
    if (white - bar.b < MIN_CONTRAST){
        return {};
    }
    const double min_green = (bar.g + white) / 2;
    const double min_blue = (bar.b + white) / 2;

    Columns ret{
        .letters = std::vector<double>(strip.width()),
        .crimson = std::vector<double>(strip.width()),
    };
    for (size_t y = 0; y < strip.height(); y++){
        for (size_t x = 0; x < strip.width(); x++){
            const Color pixel(strip.pixel(x, y));
            ret.letters[x] += pixel.green() > min_green && pixel.blue() > min_blue;
            ret.crimson[x] += pixel.red() > MIN_RED && (int)pixel.red() - (int)pixel.green() > 40;
        }
    }
    for (std::vector<double>* columns : {&ret.letters, &ret.crimson}){
        for (double& column : *columns){
            column /= (double)strip.height();
        }
    }
    return ret;
}


struct KnownArea{
    const char* name;
    StoryAreaBanner banner;
};
const std::vector<KnownArea>& known_areas(){
    static const std::vector<KnownArea> areas{
        {"Wedgehurst",          {0.304, {1.15, 1.14, 1.00, 1.34, 0.95, 0.82, 0.69, 0.90}}},
        {"Bridge Field",        {0.307, {1.35, 0.87, 1.25, 1.14, 0.39, 0.84, 0.98, 1.17}}},
        {"North Lake Miloch",   {0.475, {1.23, 0.88, 0.97, 0.91, 0.82, 1.19, 1.06, 0.95}}},
        {"Motostoke Riverbank", {0.546, {1.22, 0.95, 0.94, 1.10, 0.89, 0.84, 1.02, 1.03}}},
        {"Stony Wilderness",    {0.439, {1.04, 0.95, 0.70, 1.18, 1.09, 1.18, 0.91, 0.94}}},
        {"Dusty Bowl",          {0.279, {1.39, 0.86, 1.08, 0.99, 0.58, 1.09, 0.84, 1.17}}},
    };
    return areas;
}

}   //  namespace


bool same_area_name(const StoryAreaBanner& seen, const StoryAreaBanner& known){
    if (std::abs(seen.width - known.width) > MAX_WIDTH_GAP){
        return false;
    }
    for (size_t c = 0; c < seen.profile.size(); c++){
        if (std::abs(seen.profile[c] - known.profile[c]) > MAX_PROFILE_GAP){
            return false;
        }
    }
    return true;
}


std::optional<StoryAreaBanner> read_story_area_banner(const ImageViewRGB32& frame){
    const ImageStats bar_end = stats(frame, BAR_END);
    if (!is_crimson(bar_end) || !is_band(stats(frame, BAND))){
        return std::nullopt;
    }
    const Columns columns = read_columns(frame, bar_end.average);
    const size_t width = columns.letters.size();

    //  The bar runs out to the right end of the strip.
    size_t bar = width;
    while (bar > 0 && columns.letters[bar - 1] + columns.crimson[bar - 1] >= MIN_BAR){
        bar--;
    }
    size_t first = bar;
    while (first < width && columns.letters[first] < MIN_LETTER){
        first++;
    }
    if (first >= width){
        return std::nullopt;
    }
    size_t end = width;
    while (columns.letters[end - 1] < MIN_LETTER){
        end--;
    }

    const size_t length = end - first;
    StoryAreaBanner ret;
    const size_t parts = ret.profile.size();
    const double center = (double)(first + end) / 2 / (double)width;
    if (first == bar || length < parts || std::abs(center - NAME_CENTER) > MAX_OFF_CENTER){
        return std::nullopt;
    }

    ret.width = (double)length / (double)width;
    double sum = 0;
    for (size_t c = 0; c < parts; c++){
        const size_t from = first + c * length / parts;
        const size_t to = first + (c + 1) * length / parts;
        for (size_t x = from; x < to; x++){
            ret.profile[c] += columns.letters[x];
        }
        ret.profile[c] /= (double)(to - from);
        sum += ret.profile[c];
    }
    if (sum <= 0){
        return std::nullopt;
    }
    for (double& value : ret.profile){
        value *= (double)parts / sum;
    }
    return ret;
}

std::optional<std::string> area_on_banner(const StoryAreaBanner& banner){
    for (const KnownArea& area : known_areas()){
        if (same_area_name(banner, area.banner)){
            return area.name;
        }
    }
    return std::nullopt;
}

std::optional<StoryAreaBanner> banner_of_area(const std::string& name){
    for (const KnownArea& area : known_areas()){
        if (area.name == name){
            return area.banner;
        }
    }
    return std::nullopt;
}



}
}
}
