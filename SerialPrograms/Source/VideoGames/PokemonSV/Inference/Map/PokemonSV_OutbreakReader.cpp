/*  Outbreak Reader
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <math.h>
#include <cmath>
#include <algorithm>
#include <array>
#include <set>
#include <opencv2/imgproc.hpp>
#include "Common/Cpp/Json/JsonArray.h"
#include "Common/Cpp/Json/JsonValue.h"
#include "Common/Cpp/PrettyPrint.h"
#include "CommonFramework/GlobalAutoPaths.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/ImageTypes/ImageRGB32_OpenCV.h"
#include "CommonFramework/Tools/GlobalThreadPools.h"
#include "Pokemon/Resources/Pokemon_PokemonSlugs.h"
#include "Tests/ImageUnitTest.h"
#include "Tests/TestUtils.h"
#include "VideoGames/PokemonSV/Resources/PokemonSV_PokemonSprites.h"
#include "PokemonSV_OutbreakReader.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSV{

using namespace Pokemon;


namespace{

//  All positions below are pixels of a 1920x1080 screen.
const int SCREEN_WIDTH  = 1920;
const int SCREEN_HEIGHT = 1080;

//  The map, without the buttons on the left.
const cv::Rect MAP(380, 200, 1300, 680);

//  The part of it that is under the zoom bar, relative to the map.
const cv::Rect ZOOM_BAR(0, 0, 134, 70);

//  In the middle of the map is always the cursor or the player.
const int CENTER_X = 960;
const int CENTER_Y = 540;


//  The map draws the same pictures as ALL_POKEMON_SPRITES(), but not all of
//  them equally much smaller. On the test pictures a sprite of 128 pixels is
//  65 to 110 pixels here, and the longest side of what is visible of it is 48 to
//  76 pixels.
const std::array<int, 5> COARSE_SIZES{66, 72, 78, 85, 92};
const int MIN_SIZE = 64;
const int MAX_SIZE = 112;
const int MIN_ICON = 42;
const int MAX_ICON = 82;


//  A sprite in one size, ready to be compared with a part of the screen.
//  "SIZE" pixels square, with the sprite in the middle.
template <size_t SIZE>
struct Template{
    static constexpr size_t PIXELS = SIZE * SIZE;
    std::array<int16_t, PIXELS * 3> color;  //  First all blue, then green, then red. The average of each is zero.
    std::array<int16_t, PIXELS> mask;       //  1 where the sprite is not transparent.
    int count = 0;
    double norm = 0;
    int width = 0;
    int height = 0;
    size_t start = 0;                       //  The rows with the sprite, in pixels.
    size_t length = 0;
};
template <size_t SIZE>
struct Patch{
    static constexpr size_t PIXELS = SIZE * SIZE;
    std::array<int16_t, PIXELS * 3> color;
    std::array<int16_t, PIXELS> squares;    //  Divided by 16.
};

//  Make the template of a sprite. Returns false if it does not fit.
//  "sprite" is without the transparent border and has its colors already
//  multiplied by the opacity.
template <size_t SIZE>
bool make_template(Template<SIZE>& ret, const cv::Mat& sprite, int width, int height){
    if (width < 3 || height < 3 || width > (int)SIZE || height > (int)SIZE){
        return false;
    }
    cv::Mat resized;
    cv::resize(sprite, resized, cv::Size(width, height), 0, 0, cv::INTER_AREA);
    cv::Mat square((int)SIZE, (int)SIZE, CV_8UC4, cv::Scalar(0, 0, 0, 0));
    resized.copyTo(square(cv::Rect(((int)SIZE - width) / 2, ((int)SIZE - height) / 2, width, height)));

    ret.color.fill(0);
    ret.mask.fill(0);
    ret.width = width;
    ret.height = height;
    ret.start = SIZE * (size_t)(((int)SIZE - height) / 2);
    ret.length = SIZE * (size_t)height;
    ret.count = 0;

    std::array<float, SIZE * SIZE * 3> values;
    values.fill(0);
    std::array<double, 3> sums{0, 0, 0};
    for (int y = 0; y < (int)SIZE; y++){
        const cv::Vec4b* row = square.ptr<cv::Vec4b>(y);
        for (int x = 0; x < (int)SIZE; x++){
            const int alpha = row[x][3];
            if (alpha < 190){
                continue;
            }
            const size_t index = (size_t)y * SIZE + (size_t)x;
            ret.mask[index] = 1;
            ret.count++;
            for (size_t c = 0; c < 3; c++){
                const float value = std::min(255.f, row[x][(int)c] * 255.f / alpha);
                values[c * ret.PIXELS + index] = value;
                sums[c] += value;
            }
        }
    }
    if (ret.count < 20){
        return false;
    }
    double squares = 0;
    for (size_t c = 0; c < 3; c++){
        const double average = sums[c] / ret.count;
        for (size_t index = 0; index < ret.PIXELS; index++){
            if (ret.mask[index] == 0){
                continue;
            }
            const int16_t value = (int16_t)lround(values[c * ret.PIXELS + index] - average);
            ret.color[c * ret.PIXELS + index] = value;
            squares += (double)value * value;
        }
    }
    ret.norm = sqrt(squares);
    return ret.norm > 0;
}

//  Cut a square out of "image" with (x, y) as its top left corner. What is not
//  on the image is black.
template <size_t SIZE>
void make_patch(Patch<SIZE>& ret, const cv::Mat& image, int x0, int y0){
    ret.color.fill(0);
    ret.squares.fill(0);
    for (int y = std::max(0, -y0); y < (int)SIZE && y0 + y < image.rows; y++){
        const cv::Vec4b* row = image.ptr<cv::Vec4b>(y0 + y);
        for (int x = std::max(0, -x0); x < (int)SIZE && x0 + x < image.cols; x++){
            const cv::Vec4b& pixel = row[x0 + x];
            const size_t index = (size_t)y * SIZE + (size_t)x;
            const int b = pixel[0];
            const int g = pixel[1];
            const int r = pixel[2];
            ret.color[index] = (int16_t)b;
            ret.color[index + ret.PIXELS] = (int16_t)g;
            ret.color[index + ret.PIXELS * 2] = (int16_t)r;
            ret.squares[index] = (int16_t)((b*b + g*g + r*r + 8) / 16);
        }
    }
}

int dot_product(const int16_t* x, const int16_t* y, size_t length){
    int sum = 0;
    for (size_t c = 0; c < length; c++){
        sum += (int)x[c] * (int)y[c];
    }
    return sum;
}

//  The correlation of the pictures: 1.0 for the same one, no matter how bright
//  it is or how much contrast it has. 0 if they have nothing in common.
template <size_t SIZE>
double compare(const Template<SIZE>& sprite, const Patch<SIZE>& patch){
    const int16_t* mask = sprite.mask.data() + sprite.start;
    int product = 0;
    for (size_t c = 0; c < 3; c++){
        const size_t start = c * sprite.PIXELS + sprite.start;
        product += dot_product(sprite.color.data() + start, patch.color.data() + start, sprite.length);
    }
    if (product <= 0){
        return 0;
    }
    double variance = 16. * dot_product(mask, patch.squares.data() + sprite.start, sprite.length);
    for (size_t c = 0; c < 3; c++){
        const size_t start = c * sprite.PIXELS + sprite.start;
        const double sum = dot_product(mask, patch.color.data() + start, sprite.length);
        variance -= sum * sum / sprite.count;
    }
    if (variance < 50. * sprite.count * 3){
        //  One color. There is nothing to see here.
        return 0;
    }
    return product / (sprite.norm * sqrt(variance));
}


//  Forms that are not in the wild in Paldea.
bool is_skipped_sprite(const std::string& slug){
    //  Scatterbug and Spewpa look the same with every pattern.
    static const std::array<const char*, 15> SKIPPED{
        "-alolan", "-galarian", "-hisuian", "-mega", "-cap", "-partner",
        "-antique", "-own-tempo", "-roaming", "-hero", "-build", "-mode",
        "-eternal", "scatterbug-", "spewpa-",
    };
    //  Palafin looks the same as Finizen, and is not in the wild.
    if (slug.starts_with("palafin-")){
        return true;
    }
    if (slug.starts_with("vivillon-") && slug != "vivillon-fancy"){
        return true;
    }
    for (const char* part : SKIPPED){
        if (slug.find(part) != std::string::npos){
            return true;
        }
    }
    return false;
}

cv::Mat premultiplied_sprite(const ImageViewRGB32& icon){
    cv::Mat ret = to_OpenCV_ref(icon).clone();
    for (int y = 0; y < ret.rows; y++){
        cv::Vec4b* row = ret.ptr<cv::Vec4b>(y);
        for (int x = 0; x < ret.cols; x++){
            const int alpha = row[x][3];
            for (int c = 0; c < 3; c++){
                row[x][c] = (uint8_t)(row[x][c] * alpha / 255);
            }
        }
    }
    return ret;
}

int scaled(int length, int size, int divisor){
    return (int)lround((double)length * size / (128. * divisor));
}


cv::Mat shrink(const cv::Mat& map, int divisor){
    cv::Mat ret;
    cv::resize(map, ret, cv::Size(map.cols / divisor, map.rows / divisor), 0, 0, cv::INTER_AREA);
    return ret;
}
//  Only the map, so many times smaller than on a 1080p screen.
cv::Mat cut_out_map(const ImageViewRGB32& screen, int divisor){
    ImageRGB32 resized;
    ImageViewRGB32 source = screen;
    if (screen.width() != (size_t)SCREEN_WIDTH || screen.height() != (size_t)SCREEN_HEIGHT){
        resized = screen.scale_to((size_t)SCREEN_WIDTH, (size_t)SCREEN_HEIGHT);
        source = resized;
    }
    const cv::Mat map = to_OpenCV_ref(source)(MAP);
    return divisor == 1 ? map.clone() : shrink(map, divisor);
}


//  Icons have a black outline, and nearly nothing else on the map is that dark.
//  Returns the places with the most of it, the best one first.
std::vector<cv::Point> find_dark_outlines(const cv::Mat& map){
    cv::Mat brightness(map.rows, map.cols, CV_8UC1);
    for (int y = 0; y < map.rows; y++){
        const cv::Vec4b* in = map.ptr<cv::Vec4b>(y);
        uint8_t* out = brightness.ptr<uint8_t>(y);
        for (int x = 0; x < map.cols; x++){
            out[x] = std::max({in[x][0], in[x][1], in[x][2]});
        }
    }

    //  What is dark depends on the capture card.
    std::array<int, 256> histogram{};
    for (int y = 0; y < map.rows; y += 4){
        const uint8_t* row = brightness.ptr<uint8_t>(y);
        for (int x = 0; x < map.cols; x += 4){
            histogram[row[x]]++;
        }
    }
    int median = 0;
    for (int sum = 0; median < 255; median++){
        sum += histogram[(size_t)median];
        if (sum > map.rows * map.cols / 32){
            break;
        }
    }
    const double max_brightness = median * 0.70;
    const double min_contrast = median * 0.25;

    //  Dark, but not a part of something larger that is dark. This leaves out
    //  the area around the Zero Gate, and not the body of a black Pokemon.
    cv::Mat closed;
    cv::morphologyEx(
        brightness, closed, cv::MORPH_CLOSE,
        cv::getStructuringElement(cv::MORPH_RECT, cv::Size(33, 33))
    );
    cv::Mat dark(map.rows, map.cols, CV_32FC1);
    for (int y = 0; y < map.rows; y++){
        const uint8_t* b = brightness.ptr<uint8_t>(y);
        const uint8_t* c = closed.ptr<uint8_t>(y);
        float* out = dark.ptr<float>(y);
        for (int x = 0; x < map.cols; x++){
            out[x] = b[x] < max_brightness && c[x] > b[x] + min_contrast ? 1.f : 0.f;
        }
    }

    cv::Mat density;
    cv::boxFilter(dark, density, CV_32F, cv::Size(48, 48), cv::Point(-1, -1), false, cv::BORDER_CONSTANT);

    //  The zoom bar and the cursor.
    cv::rectangle(density, ZOOM_BAR, cv::Scalar(0), cv::FILLED);
    cv::circle(density, cv::Point(CENTER_X - MAP.x, CENTER_Y - MAP.y), 30, cv::Scalar(0), cv::FILLED);

    const double MIN_DENSITY = 170;
    const size_t MAX_PLACES = 800;
    const int DISTANCE = 10;

    std::vector<cv::Point> ret;
    while (ret.size() < MAX_PLACES){
        double most;
        cv::Point place;
        cv::minMaxLoc(density, nullptr, &most, nullptr, &place);
        if (most < MIN_DENSITY){
            break;
        }
        ret.emplace_back(place);
        cv::rectangle(
            density,
            cv::Rect(place.x - DISTANCE, place.y - DISTANCE, 2*DISTANCE + 1, 2*DISTANCE + 1),
            cv::Scalar(0), cv::FILLED
        );
    }
    return ret;
}

}


int read_map_zoom_level(const ImageViewRGB32& screen){
    if (screen.width() < 640 || screen.height() < 360){
        return -1;
    }
    //  A yellow ball on a bar with four places, 21 pixels apart.
    const double scale_x = screen.width() / (double)SCREEN_WIDTH;
    const double scale_y = screen.height() / (double)SCREEN_HEIGHT;
    const size_t min_x = (size_t)(346 * scale_x);
    const size_t max_x = (size_t)(442 * scale_x);
    const size_t min_y = (size_t)(229 * scale_y);
    const size_t max_y = (size_t)(258 * scale_y);
    double count = 0;
    double sum_x = 0;
    double sum_xx = 0;
    for (size_t y = min_y; y < max_y; y++){
        for (size_t x = min_x; x < max_x; x++){
            const Color pixel(screen.pixel(x, y));
            const int r = pixel.red();
            const int g = pixel.green();
            const int b = pixel.blue();
            if (r > 160 && g > 120 && b < 110 && r - b > 100 && g - b > 70){
                const double position = x / scale_x;
                count++;
                sum_x += position;
                sum_xx += position * position;
            }
        }
    }
    count = std::max(count, 1.);
    const double area = count / (scale_x * scale_y);
    const double center = sum_x / count;
    const double deviation = sqrt(std::max(0., sum_xx / count - center * center));
    if (area < 180 || area > 900 || deviation > 9){
        return -1;
    }
    const double level = (center - 362) / 21;
    const int ret = (int)lround(level);
    if (ret < 0 || ret > 3 || fabs(level - ret) > 0.3){
        return -1;
    }
    return ret;
}


const std::vector<std::string>& OUTBREAK_SPECIES(){
    static const std::vector<std::string> slugs = []{
        const std::string path = RESOURCE_PATH() + "Pokemon/Pokedex/Pokedex-Paldea.json";
        const JsonValue json = load_json_file(path);
        std::vector<std::string> ret;
        for (const auto& item : json.to_array_throw(path)){
            const std::string& slug = item.to_string_throw(path);
            if (slug != "koraidon" && slug != "miraidon" && slug != "palafin"){
                ret.emplace_back(slug);
            }
        }
        return ret;
    }();
    return slugs;
}

std::string species_of_sprite(const std::string& sprite_slug){
    static const std::set<std::string> SPECIES(NATIONAL_DEX_SLUGS().begin(), NATIONAL_DEX_SLUGS().end());
    std::string slug = sprite_slug;
    while (!slug.empty()){
        if (SPECIES.contains(slug)){
            return slug;
        }
        const size_t dash = slug.rfind('-');
        slug.resize(dash == std::string::npos ? 0 : dash);
    }
    return slug;
}


struct OutbreakReader::Data{
    //  First compare everything with a quarter of the resolution. Then only the
    //  best ones with half the resolution.
    static constexpr size_t COARSE = 22;
    static constexpr size_t FINE = 44;

    struct CoarseTemplate{
        size_t sprite;
        int size;
        Template<COARSE> data;
    };
    struct Sprite{
        std::string slug;
        std::string species;
        int width;
        int height;
        cv::Mat image;
    };
    struct Candidate{
        double score = 0;
        size_t sprite = 0;
        int size = 0;
        int x = 0;      //  Top left corner, in pixels of the picture that was used.
        int y = 0;
        int width = 0;
        int height = 0;
    };

    std::vector<Sprite> sprites;
    std::vector<CoarseTemplate> templates;

    Data();

    //  The best sprites with their center in this pixel of the small picture.
    std::vector<Candidate> find_coarse(const cv::Mat& quarter, int x, int y) const;

    //  Keep only the best one of each sprite, and of those only the best ones.
    static void make_shortlist(std::vector<Candidate>& candidates);

    //  The same for one sprite around the place and with the size that was found
    //  with a quarter of the resolution.
    Candidate find_fine(const cv::Mat& half, const Candidate& coarse) const;

    //  Returns false if none of these is on the map.
    bool find_best(OutbreakIcon& icon, const cv::Mat& half, const std::vector<Candidate>& shortlist) const;
};
OutbreakReader::Data::Data(){
    const std::set<std::string> SPECIES(OUTBREAK_SPECIES().begin(), OUTBREAK_SPECIES().end());
    for (const auto& item : ALL_POKEMON_SPRITES()){
        if (is_skipped_sprite(item.first)){
            continue;
        }
        std::string species = species_of_sprite(item.first);
        if (!SPECIES.contains(species)){
            continue;
        }
        const ImageViewRGB32& icon = item.second.icon;
        Sprite sprite{item.first, std::move(species), (int)icon.width(), (int)icon.height(), premultiplied_sprite(icon)};
        for (int size : COARSE_SIZES){
            const int visible = scaled(std::max(sprite.width, sprite.height), size, 1);
            if (visible < MIN_ICON || visible > MAX_ICON){
                continue;
            }
            CoarseTemplate entry;
            entry.sprite = sprites.size();
            entry.size = size;
            if (make_template(entry.data, sprite.image, scaled(sprite.width, size, 4), scaled(sprite.height, size, 4))){
                templates.emplace_back(entry);
            }
        }
        sprites.emplace_back(std::move(sprite));
    }
}

std::vector<OutbreakReader::Data::Candidate> OutbreakReader::Data::find_coarse(
    const cv::Mat& quarter, int x, int y
) const{
    const double MIN_SCORE = 0.50;

    const int x0 = x - (int)COARSE / 2;
    const int y0 = y - (int)COARSE / 2;
    Patch<COARSE> patch;
    make_patch(patch, quarter, x0, y0);

    std::vector<Candidate> ret;
    for (const CoarseTemplate& entry : templates){
        const double score = compare(entry.data, patch);
        if (score >= MIN_SCORE){
            ret.emplace_back(Candidate{score, entry.sprite, entry.size, x0, y0});
        }
    }
    make_shortlist(ret);
    return ret;
}
void OutbreakReader::Data::make_shortlist(std::vector<Candidate>& candidates){
    const size_t LENGTH = 16;

    std::sort(
        candidates.begin(), candidates.end(),
        [](const Candidate& a, const Candidate& b){ return a.score > b.score; }
    );
    std::vector<Candidate> ret;
    for (const Candidate& candidate : candidates){
        const bool known = std::any_of(ret.begin(), ret.end(), [&](const Candidate& other){
            return other.sprite == candidate.sprite;
        });
        if (!known){
            ret.emplace_back(candidate);
            if (ret.size() >= LENGTH){
                break;
            }
        }
    }
    candidates = std::move(ret);
}

OutbreakReader::Data::Candidate OutbreakReader::Data::find_fine(
    const cv::Mat& half, const Candidate& coarse
) const{
    const Sprite& sprite = sprites[coarse.sprite];
    Candidate best;
    best.sprite = coarse.sprite;
    best.x = coarse.x * 2;
    best.y = coarse.y * 2;

    //  Try this size around the best place so far. Returns true if it is better.
    auto try_size = [&](int size, int distance){
        const int visible = scaled(std::max(sprite.width, sprite.height), size, 1);
        if (size < MIN_SIZE || size > MAX_SIZE || visible < MIN_ICON || visible > MAX_ICON){
            return false;
        }
        Template<FINE> entry;
        if (!make_template(entry, sprite.image, scaled(sprite.width, size, 2), scaled(sprite.height, size, 2))){
            return false;
        }
        const int center_x = best.x;
        const int center_y = best.y;
        bool improved = false;
        Patch<FINE> patch;
        for (int y = center_y - distance; y <= center_y + distance; y++){
            for (int x = center_x - distance; x <= center_x + distance; x++){
                make_patch(patch, half, x, y);
                const double score = compare(entry, patch);
                if (score > best.score){
                    improved = true;
                    best.score = score;
                    best.size = size;
                    best.x = x;
                    best.y = y;
                    best.width = entry.width;
                    best.height = entry.height;
                }
            }
        }
        return improved;
    };
    try_size(coarse.size, 3);
    for (int step : {+4, -4, +2, -2}){
        while (try_size(best.size + step, 1)){}
    }

    //  From the square to the icon in it.
    best.x += ((int)FINE - best.width) / 2;
    best.y += ((int)FINE - best.height) / 2;
    return best;
}

bool OutbreakReader::Data::find_best(
    OutbreakIcon& icon, const cv::Mat& half, const std::vector<Candidate>& shortlist
) const{
    //  On the test pictures the right species has at least 0.77 (partly hidden
    //  by another icon) and mostly 0.88 and more. Other icons and the map
    //  itself look like some Pokemon with up to 0.75, but then like several.
    const double MIN_SCORE = 0.75;
    const double GOOD_SCORE = 0.85;

    Candidate best;
    std::vector<Candidate> candidates;
    for (const Candidate& coarse : shortlist){
        candidates.emplace_back(find_fine(half, coarse));
        if (candidates.back().score > best.score){
            best = candidates.back();
        }
    }
    if (best.score < MIN_SCORE){
        return false;
    }
    const Sprite& sprite = sprites[best.sprite];
    const double min_lead = best.score < GOOD_SCORE ? 0.10 : 0.05;
    for (const Candidate& other : candidates){
        if (other.score > best.score - min_lead && sprites[other.sprite].species != sprite.species){
            return false;
        }
    }

    icon.box = ImageFloatBox(
        (MAP.x + best.x * 2) / (double)SCREEN_WIDTH,
        (MAP.y + best.y * 2) / (double)SCREEN_HEIGHT,
        best.width * 2 / (double)SCREEN_WIDTH,
        best.height * 2 / (double)SCREEN_HEIGHT
    );
    icon.species = sprite.species;
    icon.sprite = sprite.slug;
    icon.score = best.score;
    return true;
}



OutbreakReader::~OutbreakReader() = default;
OutbreakReader::OutbreakReader()
    : m_data(std::make_unique<const Data>())
{}

const ImageFloatBox& OutbreakReader::area(){
    static const ImageFloatBox box(
        MAP.x / (double)SCREEN_WIDTH, MAP.y / (double)SCREEN_HEIGHT,
        MAP.width / (double)SCREEN_WIDTH, MAP.height / (double)SCREEN_HEIGHT
    );
    return box;
}

std::vector<OutbreakIcon> OutbreakReader::read(const ImageViewRGB32& screen) const{
    std::vector<OutbreakIcon> ret;
    if (!screen){
        return ret;
    }

    const cv::Mat map = cut_out_map(screen, 1);
    const cv::Mat half = shrink(map, 2);
    const cv::Mat quarter = shrink(map, 4);
    const std::vector<cv::Point> places = find_dark_outlines(map);

    //  A place can be off by 10 pixels. So look at everything around it, but
    //  only once if two places are next to each other.
    const int DISTANCE = 2;
    std::vector<cv::Point> pixels;
    cv::Mat indices(quarter.rows, quarter.cols, CV_32SC1, cv::Scalar(-1));
    auto for_each_pixel = [&](const cv::Point& place, auto&& function){
        for (int y = place.y / 4 - DISTANCE; y <= place.y / 4 + DISTANCE; y++){
            for (int x = place.x / 4 - DISTANCE; x <= place.x / 4 + DISTANCE; x++){
                if (0 <= x && x < indices.cols && 0 <= y && y < indices.rows){
                    function(x, y);
                }
            }
        }
    };
    for (const cv::Point& place : places){
        for_each_pixel(place, [&](int x, int y){
            if (indices.at<int>(y, x) < 0){
                indices.at<int>(y, x) = (int)pixels.size();
                pixels.emplace_back(x, y);
            }
        });
    }

    std::vector<std::vector<Data::Candidate>> coarse(pixels.size());
    GlobalThreadPools::computation_normal().run_in_parallel(
        [&](size_t index){
            coarse[index] = m_data->find_coarse(quarter, pixels[index].x, pixels[index].y);
        },
        0, pixels.size()
    );

    std::vector<OutbreakIcon> found(places.size());
    GlobalThreadPools::computation_normal().run_in_parallel(
        [&](size_t index){
            std::vector<Data::Candidate> candidates;
            for_each_pixel(places[index], [&](int x, int y){
                const std::vector<Data::Candidate>& list = coarse[(size_t)indices.at<int>(y, x)];
                candidates.insert(candidates.end(), list.begin(), list.end());
            });
            Data::make_shortlist(candidates);
            OutbreakIcon icon;
            if (m_data->find_best(icon, half, candidates)){
                found[index] = std::move(icon);
            }
        },
        0, places.size()
    );

    //  The same icon can be found from several places. Keep the best one.
    std::sort(
        found.begin(), found.end(),
        [](const OutbreakIcon& a, const OutbreakIcon& b){ return a.score > b.score; }
    );
    for (OutbreakIcon& icon : found){
        if (icon.species.empty()){
            break;
        }
        const double center_x = icon.box.x + icon.box.width / 2;
        const double center_y = icon.box.y + icon.box.height / 2;
        const bool known = std::any_of(ret.begin(), ret.end(), [&](const OutbreakIcon& other){
            return 25 > hypot(
                (center_x - other.box.x - other.box.width / 2) * SCREEN_WIDTH,
                (center_y - other.box.y - other.box.height / 2) * SCREEN_HEIGHT
            );
        });
        if (!known){
            ret.emplace_back(std::move(icon));
        }
    }
    return ret;
}


MapSides read_land_at_map_sides(const ImageViewRGB32& screen){
    MapSides ret;
    if (!screen){
        return ret;
    }
    const int DIVISOR = 4;
    const int STRIP = 100 / DIVISOR;
    const cv::Mat map = cut_out_map(screen, DIVISOR);
    cv::Mat colors;
    cv::cvtColor(map, colors, cv::COLOR_BGRA2BGR);
    cv::cvtColor(colors, colors, cv::COLOR_BGR2HSV);

    //  The sea is blue-green: on the test pictures the hue is 91 to 97 (of 180),
    //  the saturation 130 to 160, and the brightness 125 to 190. The lines of
    //  the grid are in this range too.
    cv::Mat sea;
    cv::inRange(colors, cv::Scalar(88, 85, 90), cv::Scalar(104, 255, 255), sea);
    cv::rectangle(
        sea,
        cv::Rect(0, 0, ZOOM_BAR.width / DIVISOR + 2, ZOOM_BAR.height / DIVISOR + 2),
        cv::Scalar(255), cv::FILLED
    );

    auto land = [&](const cv::Rect& strip){
        return 1. - cv::countNonZero(sea(strip)) / (double)strip.area();
    };
    ret.left    = land(cv::Rect(0, 0, STRIP, sea.rows));
    ret.right   = land(cv::Rect(sea.cols - STRIP, 0, STRIP, sea.rows));
    ret.top     = land(cv::Rect(0, 0, sea.cols, STRIP));
    ret.bottom  = land(cv::Rect(0, sea.rows - STRIP, sea.cols, STRIP));
    return ret;
}


bool measure_map_move(
    const ImageViewRGB32& before, const ImageViewRGB32& after,
    double expected_x, double expected_y,
    double& move_x, double& move_y
){
    const int DIVISOR = 4;
    const double MIN_SCORE = 0.60;
    const double GOOD_SCORE = 0.85;

    if (!before || !after){
        return false;
    }
    cv::Mat map0;
    cv::Mat map1;
    cv::cvtColor(cut_out_map(before, DIVISOR), map0, cv::COLOR_BGRA2BGR);
    cv::cvtColor(cut_out_map(after, DIVISOR), map1, cv::COLOR_BGRA2BGR);

    //  So that a move by half of these pixels is recognized as well as others.
    cv::GaussianBlur(map0, map0, cv::Size(3, 3), 0);
    cv::GaussianBlur(map1, map1, cv::Size(3, 3), 0);

    //  How far it can have gone, in pixels of the small pictures.
    struct Range{
        int lowest;
        int highest;
    };

    //  From not at all to half as far again as expected.
    const double SPARE = 60;
    auto usual = [&](double expected){
        return Range{
            (int)floor((std::min(expected * 1.5, 0.) - SPARE) / DIVISOR),
            (int)ceil((std::max(expected * 1.5, 0.) + SPARE) / DIVISOR)
        };
    };

    //  As far as can still be measured, mostly in the direction that it should
    //  have gone. The rest of the map must be visible on both pictures.
    auto widest = [&](double expected, int size, int rest){
        Range range = usual(expected);
        const int more = std::max(0, size - rest - (range.highest - range.lowest));
        const int up = expected > 40 ? more : expected < -40 ? 0 : more / 2;
        range.highest += up;
        range.lowest -= more - up;
        return range;
    };

    //  Where there is only sea, the lines of the grid look the same every 85
    //  pixels. Then take the one that is closest to what was expected.
    auto penalty = [&](int shift_x, int shift_y){
        return 0.0005 * DIVISOR * hypot(shift_x - expected_x / DIVISOR, shift_y - expected_y / DIVISOR);
    };

    //  How well the pictures match in everything that both of them show.
    auto compare_all = [&](int shift_x, int shift_y) -> double{
        const cv::Rect whole(0, 0, map0.cols, map0.rows);
        const cv::Rect on_map0 = whole & cv::Rect(shift_x, shift_y, map0.cols, map0.rows);
        const cv::Rect on_map1 = whole & cv::Rect(-shift_x, -shift_y, map0.cols, map0.rows);
        if (on_map0.width < 20 || on_map0.height < 20){
            return -1;
        }
        cv::Mat score;
        cv::matchTemplate(map1(on_map1), map0(on_map0), score, cv::TM_CCOEFF_NORMED);
        const float ret = score.at<float>(0, 0);
        return std::isfinite(ret) ? ret : -1;
    };

    double best = -1;
    double best_score = -1;
    cv::Point best_shift;
    auto try_shift = [&](int shift_x, int shift_y){
        const double score = compare_all(shift_x, shift_y);
        const double value = score - penalty(shift_x, shift_y);
        if (value > best){
            best = value;
            best_score = score;
            best_shift = cv::Point(shift_x, shift_y);
        }
    };
    auto search = [&](const Range& range_x, const Range& range_y){
        //  This part of the first picture is still visible on the second one,
        //  whichever of these it is.
        const cv::Rect part(
            range_x.highest, range_y.highest,
            map0.cols - range_x.highest + range_x.lowest,
            map0.rows - range_y.highest + range_y.lowest
        );
        if (part.width < map0.cols / 6 || part.height < map0.rows / 6){
            return;
        }
        cv::Mat scores;
        cv::matchTemplate(map1, map0(part), scores, cv::TM_CCOEFF_NORMED);
        for (int y = 0; y < scores.rows; y++){
            float* row = scores.ptr<float>(y);
            for (int x = 0; x < scores.cols; x++){
                row[x] = std::isfinite(row[x])
                    ? (float)(row[x] - penalty(part.x - x, part.y - y))
                    : -10.f;
            }
        }

        //  There can be only sea in that part, but there is more on the pictures.
        //  So look at all of it for the best places.
        const int PLACES = 8;
        const int DISTANCE = 4;
        for (int c = 0; c < PLACES; c++){
            cv::Point place;
            double value;
            cv::minMaxLoc(scores, nullptr, &value, nullptr, &place);
            if (value < 0){
                break;
            }
            try_shift(part.x - place.x, part.y - place.y);
            cv::rectangle(
                scores,
                cv::Rect(place.x - DISTANCE, place.y - DISTANCE, 2*DISTANCE + 1, 2*DISTANCE + 1),
                cv::Scalar(-10), cv::FILLED
            );
        }
    };

    search(usual(expected_x), usual(expected_y));
    if (best_score < GOOD_SCORE){
        search(
            widest(expected_x, map0.cols, map0.cols * 3 / 10),
            widest(expected_y, map0.rows, map0.rows / 4)
        );
    }
    if (best_score < MIN_SCORE){
        return false;
    }

    //  It can be off by one of these pixels, since a part can say something else
    //  than all of it.
    const cv::Point center = best_shift;
    for (int y = -1; y <= 1; y++){
        for (int x = -1; x <= 1; x++){
            try_shift(center.x + x, center.y + y);
        }
    }
    move_x = best_shift.x * DIVISOR;
    move_y = best_shift.y * DIVISOR;
    return true;
}


std::vector<ImageFloatBox> find_pulsing_places(const std::vector<ImageViewRGB32>& frames){
    //  None of these numbers could be checked with a video of a real map. The
    //  glow itself is 70 to 90 pixels wide on the test pictures, and makes the
    //  map there up to 40 redder.
    const int DIVISOR = 4;
    const double MIN_CHANGE = 20;
    const int GLOW = 80 / DIVISOR;
    const double MIN_AREA = 0.25;

    std::vector<ImageFloatBox> ret;
    cv::Mat lowest;
    cv::Mat highest;
    for (const ImageViewRGB32& frame : frames){
        if (!frame){
            continue;
        }
        const cv::Mat map = cut_out_map(frame, DIVISOR);
        cv::Mat redness(map.rows, map.cols, CV_32FC1);
        for (int y = 0; y < map.rows; y++){
            const cv::Vec4b* in = map.ptr<cv::Vec4b>(y);
            float* out = redness.ptr<float>(y);
            for (int x = 0; x < map.cols; x++){
                out[x] = in[x][2] - (in[x][0] + in[x][1]) / 2.f;
            }
        }
        if (lowest.empty()){
            lowest = redness;
            highest = redness.clone();
        }else{
            lowest = cv::min(lowest, redness);
            highest = cv::max(highest, redness);
        }
    }
    if (lowest.empty()){
        return ret;
    }

    cv::Mat changed;
    cv::threshold(highest - lowest, changed, MIN_CHANGE, 1, cv::THRESH_BINARY);
    cv::Mat density;
    cv::boxFilter(changed, density, CV_32F, cv::Size(GLOW, GLOW), cv::Point(-1, -1), true, cv::BORDER_CONSTANT);

    //  The cursor moves too.
    cv::circle(
        density,
        cv::Point((CENTER_X - MAP.x) / DIVISOR, (CENTER_Y - MAP.y) / DIVISOR), 80 / DIVISOR,
        cv::Scalar(0), cv::FILLED
    );

    while (ret.size() < 20){
        double most;
        cv::Point place;
        cv::minMaxLoc(density, nullptr, &most, nullptr, &place);
        if (most < MIN_AREA){
            break;
        }
        const double size = GLOW * DIVISOR;
        ret.emplace_back(
            (MAP.x + place.x * DIVISOR - size / 2) / SCREEN_WIDTH,
            (MAP.y + place.y * DIVISOR - size / 2) / SCREEN_HEIGHT,
            size / SCREEN_WIDTH,
            size / SCREEN_HEIGHT
        );
        cv::rectangle(
            density,
            cv::Rect(place.x - GLOW, place.y - GLOW, 2*GLOW + 1, 2*GLOW + 1),
            cv::Scalar(0), cv::FILLED
        );
    }
    return ret;
}



namespace{

const OutbreakReader& TEST_READER(){
    static const OutbreakReader reader;
    return reader;
}

//  The expected zoom level, and the Pokemon that must be found. Nothing else
//  may be found.
class Test_OutbreakReader : public ImageUnitTest{
public:
    Test_OutbreakReader(const std::string& image_path, int zoom_level, std::set<std::string> species)
        : ImageUnitTest("PokemonSV::OutbreakReader - " + image_path, {image_path})
        , m_zoom_level(zoom_level)
        , m_species(std::move(species))
    {}

    virtual UnitTestResult run_on_images(
        Logger& logger, CancellableScope& scope,
        const std::vector<ImageRGB32>& images
    ) const override{
        const int zoom_level = read_map_zoom_level(images[0]);
        TEST_RESULT_EQUAL_STR(zoom_level, m_zoom_level);

        std::set<std::string> species;
        for (const OutbreakIcon& icon : TEST_READER().read(images[0])){
            species.insert(icon.species);
        }
        TEST_RESULT_EQUAL_STR(set_to_str(species), set_to_str(m_species));
        return true;
    }

private:
    const int m_zoom_level;
    const std::set<std::string> m_species;
};


//  Move a real map by a known distance and measure it.
class Test_MeasureMapMove : public ImageUnitTest{
public:
    Test_MeasureMapMove(const std::string& image_path, int move_x, int move_y, double expected_x, double expected_y)
        : ImageUnitTest(
            "PokemonSV::measure_map_move() - " + std::to_string(move_x) + "," + std::to_string(move_y) + " - " + image_path,
            {image_path}
        )
        , m_move_x(move_x)
        , m_move_y(move_y)
        , m_expected_x(expected_x)
        , m_expected_y(expected_y)
    {}

    virtual UnitTestResult run_on_images(
        Logger& logger, CancellableScope& scope,
        const std::vector<ImageRGB32>& images
    ) const override{
        ImageRGB32 moved = images[0].copy();
        const cv::Mat from = to_OpenCV_ref(images[0]);
        cv::Mat to = to_OpenCV_ref(moved);
        for (int y = MAP.y; y < MAP.y + MAP.height; y++){
            for (int x = MAP.x; x < MAP.x + MAP.width; x++){
                const cv::Point source(x + m_move_x, y + m_move_y);
                to.at<cv::Vec4b>(y, x) = MAP.contains(source)
                    ? from.at<cv::Vec4b>(source)
                    : cv::Vec4b(143, 134, 70, 255);     //  Sea.
            }
        }
        double move_x = 0;
        double move_y = 0;
        const bool measured = measure_map_move(images[0], moved, m_expected_x, m_expected_y, move_x, move_y);
        TEST_RESULT_EQUAL_STR(measured, true);
        if (fabs(move_x - m_move_x) > 4 || fabs(move_y - m_move_y) > 4){
            return "Measured " + std::to_string(move_x) + "," + std::to_string(move_y);
        }
        return true;
    }

private:
    const int m_move_x;
    const int m_move_y;
    const double m_expected_x;
    const double m_expected_y;
};


class Test_MapSides : public ImageUnitTest{
public:
    //  Whether there is land: left, right, top, bottom.
    Test_MapSides(const std::string& image_path, std::string sides)
        : ImageUnitTest("PokemonSV::read_land_at_map_sides() - " + image_path, {image_path})
        , m_sides(std::move(sides))
    {}

    virtual UnitTestResult run_on_images(
        Logger& logger, CancellableScope& scope,
        const std::vector<ImageRGB32>& images
    ) const override{
        const MapSides sides = read_land_at_map_sides(images[0]);
        std::string result;
        for (double land : {sides.left, sides.right, sides.top, sides.bottom}){
            result += land >= MapSides::MIN_LAND ? '1' : '0';
        }
        TEST_RESULT_EQUAL_STR(result, m_sides);
        return true;
    }

private:
    const std::string m_sides;
};


class Test_PulsingPlaces : public ImageUnitTest{
public:
    Test_PulsingPlaces(const std::string& image_path)
        : ImageUnitTest("PokemonSV::find_pulsing_places() - " + image_path, {image_path})
    {}

    virtual UnitTestResult run_on_images(
        Logger& logger, CancellableScope& scope,
        const std::vector<ImageRGB32>& images
    ) const override{
        //  Nothing moves.
        std::vector<ImageViewRGB32> frames(6, images[0]);
        TEST_RESULT_EQUAL_STR(find_pulsing_places(frames).size(), (size_t)0);

        //  Draw a red glow that grows brighter.
        const cv::Point PLACE(1300, 600);
        std::vector<ImageRGB32> glowing;
        for (int c = 0; c < 6; c++){
            glowing.emplace_back(images[0].copy());
            cv::Mat screen = to_OpenCV_ref(glowing.back());
            cv::Mat glow = screen.clone();
            cv::circle(glow, PLACE, 40, cv::Scalar(70, 60, 240, 255), cv::FILLED);
            cv::addWeighted(glow, 0.1 * c, screen, 1 - 0.1 * c, 0, screen);
        }
        for (size_t c = 0; c < frames.size(); c++){
            frames[c] = glowing[c];
        }
        const std::vector<ImageFloatBox> places = find_pulsing_places(frames);
        TEST_RESULT_EQUAL_STR(places.size(), (size_t)1);
        const double x = (places[0].x + places[0].width / 2) * SCREEN_WIDTH;
        const double y = (places[0].y + places[0].height / 2) * SCREEN_HEIGHT;
        if (hypot(x - PLACE.x, y - PLACE.y) > 20){
            return "Found it at " + std::to_string(x) + "," + std::to_string(y);
        }
        return true;
    }
};


//  Every species must be on the map with at least one sprite, or its outbreaks
//  can never be found.
class Test_OutbreakSprites : public UnitTest{
public:
    Test_OutbreakSprites()
        : UnitTest("PokemonSV::OutbreakReader - all species have a sprite")
    {}

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        TEST_RESULT_EQUAL_STR(species_of_sprite("tauros-paldean-aqua-breed"), std::string("tauros"));
        TEST_RESULT_EQUAL_STR(species_of_sprite("iron-hands"), std::string("iron-hands"));
        TEST_RESULT_EQUAL_STR(species_of_sprite("not-a-pokemon"), std::string());

        std::set<std::string> species;
        for (const auto& item : ALL_POKEMON_SPRITES()){
            if (!is_skipped_sprite(item.first)){
                species.insert(species_of_sprite(item.first));
            }
        }
        for (const std::string& slug : OUTBREAK_SPECIES()){
            if (!species.contains(slug)){
                return "No sprite for: " + slug;
            }
        }
        return true;
    }
};

}


void add_tests_OutbreakReader(UnitTestDatabase& database){
    using Species = std::set<std::string>;
    database.add<Test_OutbreakSprites>();

    //  Only mass outbreaks are visible at these zoom levels.
    const std::string FOLDER = "PokemonSV/MapPokeCenterIconDetector/";
    database.add<Test_OutbreakReader>(FOLDER + "CursorOnMesagoza_7.png",                1, Species{"dreepy"});
    database.add<Test_OutbreakReader>(FOLDER + "FraMesagozaSouthGate_7.png",            1, Species{"skiddo"});
    database.add<Test_OutbreakReader>(FOLDER + "dark-capture-card_1.png",               1, Species{"clauncher", "kilowattrel"});
    database.add<Test_OutbreakReader>(FOLDER + "macOS_bright/MesagozaSouthGate_5.png",  1, Species{"nacli"});
    database.add<Test_OutbreakReader>("PokemonSV/MapDetector/macOS/cascarrafa_Zooming_False_False.png", 1, Species{"golduck"});
    database.add<Test_OutbreakReader>("PokemonSV/MapFlyMenuDetector/FraKitakamiTown_True.png", 1, Species{});

    //  A mass outbreak at the closer zoom levels.
    database.add<Test_OutbreakReader>(FOLDER + "ZeroGate_2.png",                        2, Species{"revavroom"});

    //  These have Pokemon near the player.
    database.add<Test_OutbreakReader>(FOLDER + "PortoMarinada_1.png",                   2, Species{});
    database.add<Test_OutbreakReader>(FOLDER + "macOS_bright/SouthEastOfSouthGate_1.png", 3, Species{"fletchling", "pawmi", "surskit"});

    database.add<Test_MapSides>(FOLDER + "dark-capture-card_1.png", "1101");
    database.add<Test_MapSides>(FOLDER + "FraMesagozaSouthGate_7.png", "1111");

    //  As far as expected, not at all, less far, and further.
    database.add<Test_MeasureMapMove>(FOLDER + "FraMesagozaSouthGate_7.png",    0, -280,    0., -280.);
    database.add<Test_MeasureMapMove>(FOLDER + "FraMesagozaSouthGate_7.png",    0, 0,       0., -280.);
    database.add<Test_MeasureMapMove>(FOLDER + "FraMesagozaSouthGate_7.png",    400, 40,    500., 0.);
    database.add<Test_MeasureMapMove>(FOLDER + "dark-capture-card_1.png",       -600, 0,    -500., 0.);
    database.add<Test_MeasureMapMove>(FOLDER + "dark-capture-card_1.png",       0, 200,     0., 280.);

    //  Much further than expected, and the wrong way.
    database.add<Test_MeasureMapMove>(FOLDER + "FraMesagozaSouthGate_7.png",    480, 0,     120., 0.);
    database.add<Test_MeasureMapMove>(FOLDER + "dark-capture-card_1.png",       0, -300,    0., -90.);
    database.add<Test_MeasureMapMove>(FOLDER + "FraMesagozaSouthGate_7.png",    260, 120,   0., 0.);

    database.add<Test_PulsingPlaces>(FOLDER + "FraMesagozaSouthGate_7.png");
    database.add<Test_PulsingPlaces>(FOLDER + "dark-capture-card_1.png");
}


}
}
}
