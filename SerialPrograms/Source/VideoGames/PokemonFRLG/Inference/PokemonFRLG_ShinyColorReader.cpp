/*  Shiny Color Reader
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cmath>
#include <exception>
#include <map>
#include <utility>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/Color.h"
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Time.h"
#include "Common/Cpp/Logging/AbstractLogger.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/Tools/VideoStream.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonTools/Resources/SpriteDatabase.h"
#include "Tests/ImageUnitTest.h"
#include "VideoGames/PokemonFRLG/PokemonFRLG_Settings.h"
#include "VideoGames/PokemonFRLG/Resources/PokemonFRLG_PokemonSprites.h"
#include "PokemonFRLG_ShinyColorReader.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{


namespace{

//  Positions are in pixels of the game, whose screen is 240 x 160.
constexpr size_t GBA_WIDTH = 240;
constexpr size_t GBA_HEIGHT = 160;
constexpr size_t SPRITE_SIZE = 64;

//  The foe's sprite always stands at the same x. How high it stands depends on
//  the species, and on whether it floats.
constexpr size_t SPRITE_X = 144;
constexpr size_t SPRITE_Y_VALUES = 37;
constexpr size_t AREA_HEIGHT = SPRITE_Y_VALUES - 1 + SPRITE_SIZE;


//  Colors that are the same in every battle, and where they are.
struct KnownColor{
    ShinyColorReader::Color3 color;
    size_t min_x, max_x;
    size_t min_y, max_y;
};
constexpr size_t KNOWN_COLORS = 8;
//  The last one is the foe's HP bar, which is not always green: a Pokemon that
//  roams comes back with the HP it had.
constexpr size_t HP_BAR = KNOWN_COLORS - 1;
const KnownColor KNOWN[KNOWN_COLORS] = {
    //  The foe's box.
    {{255, 255, 222},  24,  36,   20,  21},
    {{ 82, 106,  98},  40,  88,   43,  44},
    {{ 32,  57,   0},  50,  90,   40,  41},
    //  The text box.
    {{ 41,  82, 107},  16, 100,  150, 152},
    {{231, 222, 231},  16, 100,  153, 155},
    {{206, 172,  74},  16, 100,  155, 157},
    {{ 41,  49,  49},   8,  60,  112, 114},
    //  The foe's HP bar.
    {{115, 255, 173},  58,  70,   34,  35},
};


//  The sprite sheets have the 5 bits of a color of the game times 8. On the
//  screen, white is 255 and not 248.
float expand(uint32_t value){
    value >>= 3;
    return (float)((value << 3) | (value >> 2));
}
ShinyColorReader::Color3 expand_color(uint32_t pixel){
    return {
        expand((pixel >> 16) & 0xff),
        expand((pixel >>  8) & 0xff),
        expand((pixel >>  0) & 0xff),
    };
}

float median(std::vector<float>& values){
    if (values.empty()){
        return 0;
    }
    auto middle = values.begin() + values.size() / 2;
    std::nth_element(values.begin(), middle, values.end());
    return *middle;
}


//  Brings the picture back to the game's own pixels: the middle half of each, as
//  capture cards and the Switch blur the edges.
class PixelSampler{
public:
    //  "frame" is the whole screen and "game" where the game is on it. (Not cut
    //  out first: that rounds to whole pixels, and at 720p a pixel of the game is
    //  only 4 of them wide.)
    PixelSampler(const ImageViewRGB32& frame, const ImageFloatBox& game)
        : m_frame(frame)
        , m_x((double)frame.width() * game.x)
        , m_y((double)frame.height() * game.y)
        , m_scale_x((double)frame.width() * game.width / GBA_WIDTH)
        , m_scale_y((double)frame.height() * game.height / GBA_HEIGHT)
    {}

    ShinyColorReader::Color3 pixel(size_t x, size_t y) const{
        size_t min_x, max_x, min_y, max_y;
        range(m_x, m_scale_x, x, m_frame.width(), min_x, max_x);
        range(m_y, m_scale_y, y, m_frame.height(), min_y, max_y);
        uint32_t r = 0, g = 0, b = 0;
        for (size_t row = min_y; row < max_y; row++){
            for (size_t col = min_x; col < max_x; col++){
                const uint32_t pixel = m_frame.pixel(col, row);
                r += (pixel >> 16) & 0xff;
                g += (pixel >>  8) & 0xff;
                b += (pixel >>  0) & 0xff;
            }
        }
        const float scale = 1.f / (float)((max_x - min_x) * (max_y - min_y));
        return {(float)r * scale, (float)g * scale, (float)b * scale};
    }

private:
    static void range(double start, double scale, size_t index, size_t limit, size_t& min, size_t& max){
        const double center = start + ((double)index + 0.5) * scale;
        const double half = std::max(scale * 0.25, 0.5);
        min = std::min((size_t)std::max(0., std::round(center - half)), limit - 1);
        max = std::min(std::max((size_t)std::max(0., std::round(center + half)), min + 1), limit);
    }

private:
    const ImageViewRGB32& m_frame;
    double m_x;
    double m_y;
    double m_scale_x;
    double m_scale_y;
};


//  How the picture shows a color that is known.
struct Sample{
    ShinyColorReader::Color3 real;
    ShinyColorReader::Color3 seen;
    double weight;
};

//  How badly the samples fit: the smallest sum of
//    - what is left between the colors that are seen and the real ones after
//      one change that is the same for all of them (each channel is a mix of
//      the three, plus a constant), and
//    - how big that change is.
//  Both are in squares of what is normal for a capture card.
double misfit(const std::vector<Sample>& samples){
    constexpr double NOISE = 6;             //  Of a color, in levels (0 to 255).
    constexpr double CHANGE_OF_MIX = 0.20;  //  20% more, less or of another channel.
    constexpr double CHANGE_OF_LEVEL = 16;  //  All colors lighter or darker, in levels.

    //  Least squares: for each channel, "seen - real" = a * r + b * g + c * b + d.
    double matrix[4][7] = {};
    for (const Sample& sample : samples){
        const double x[4] = {sample.real[0], sample.real[1], sample.real[2], 1};
        const double weight = sample.weight / (NOISE * NOISE);
        for (size_t row = 0; row < 4; row++){
            for (size_t col = 0; col < 4; col++){
                matrix[row][col] += weight * x[row] * x[col];
            }
            for (size_t channel = 0; channel < 3; channel++){
                matrix[row][4 + channel] += weight * x[row] * (sample.seen[channel] - sample.real[channel]);
            }
        }
    }
    constexpr double MIX_COST = 1 / (CHANGE_OF_MIX * CHANGE_OF_MIX);
    constexpr double LEVEL_COST = 1 / (CHANGE_OF_LEVEL * CHANGE_OF_LEVEL);
    for (size_t c = 0; c < 4; c++){
        matrix[c][c] += c < 3 ? MIX_COST : LEVEL_COST;
    }

    //  Gauss-Jordan. The matrix is symmetric and positive definite (the costs
    //  are on its diagonal), so no pivot is ever zero.
    for (size_t pivot = 0; pivot < 4; pivot++){
        const double scale = 1 / matrix[pivot][pivot];
        for (double& value : matrix[pivot]){
            value *= scale;
        }
        for (size_t row = 0; row < 4; row++){
            if (row == pivot){
                continue;
            }
            const double factor = matrix[row][pivot];
            for (size_t col = 0; col < 7; col++){
                matrix[row][col] -= factor * matrix[pivot][col];
            }
        }
    }

    double total = 0;
    for (size_t channel = 0; channel < 3; channel++){
        const double change[4] = {
            matrix[0][4 + channel], matrix[1][4 + channel], matrix[2][4 + channel], matrix[3][4 + channel],
        };
        total += MIX_COST * (change[0] * change[0] + change[1] * change[1] + change[2] * change[2]);
        total += LEVEL_COST * change[3] * change[3];
        for (const Sample& sample : samples){
            const double left = sample.seen[channel] - sample.real[channel] - (
                change[0] * sample.real[0] + change[1] * sample.real[1] + change[2] * sample.real[2] + change[3]
            );
            total += sample.weight * left * left / (NOISE * NOISE);
        }
    }
    return total;
}


}   //  namespace



std::string ShinyColors::to_str() const{
    auto number = [](double value){
        return std::to_string((int64_t)std::llround(value));
    };
    if (answer == Answer::NO_SPRITE){
        return "no Pokemon that the program knows was seen";
    }
    std::string str = species;
    switch (answer){
    case Answer::NORMAL:
        str += ", in its normal colors";
        break;
    case Answer::SHINY:
        str += ", in its shiny colors";
        break;
    default:
        str += ", but the colors do not tell whether it is shiny";
    }
    str += " (off by " + number(normal_misfit) + " as normal, by " + number(shiny_misfit) + " as shiny)";
    return str;
}



struct ShinyColorReader::Screen{
    //  AREA_HEIGHT rows of SPRITE_SIZE pixels, from SPRITE_X at the top of the
    //  screen on.
    std::vector<std::array<int32_t, 3>> area;
    std::array<Color3, KNOWN_COLORS> known;
    bool hp_bar_green = false;
    //  How light the picture is, from the cream of the foe's box: 1 is right.
    float light = 1;
};


ShinyColorReader::ShinyColorReader(){
    //  Not ALL_POKEMON_SPRITES() and ALL_POKEMON_SHINY_SPRITES(): those keep the
    //  pictures in memory for good, and only this is needed of them.
    const SpriteDatabase normal_sprites("PokemonFRLG/FrontSprites.png", "PokemonFRLG/FrontSprites.json");
    const SpriteDatabase shiny_sprites("PokemonFRLG/FrontSpritesShiny.png", "PokemonFRLG/FrontSprites.json");

    for (const auto& item : normal_sprites){
        const ImageViewRGB32& normal = item.second.sprite;
        const ImageViewRGB32& shiny = shiny_sprites.get_throw(item.first).sprite;
        if (normal.width() != SPRITE_SIZE || normal.height() != SPRITE_SIZE ||
            shiny.width() != SPRITE_SIZE || shiny.height() != SPRITE_SIZE
        ){
            throw InternalProgramError(nullptr, PA_CURRENT_FUNCTION, "A sprite is not 64 x 64: " + item.first);
        }

        Sprite sprite;
        sprite.slug = sprite_slug_to_species(item.first);
        std::map<std::pair<uint32_t, uint32_t>, size_t> colors;
        for (const bool coarse : {true, false}){
            for (size_t y = 0; y < SPRITE_SIZE; y++){
                for (size_t x = 0; x < SPRITE_SIZE; x++){
                    if ((x % 2 == 0 && y % 2 == 0) != coarse){
                        continue;
                    }
                    const uint32_t normal_pixel = normal.pixel(x, y);
                    const uint32_t shiny_pixel = shiny.pixel(x, y);
                    //  A few shiny sprites have some pixels more or less.
                    if ((normal_pixel >> 24) == 0 || (shiny_pixel >> 24) == 0){
                        continue;
                    }
                    auto iter = colors.emplace(std::pair(normal_pixel, shiny_pixel), sprite.colors.size());
                    if (iter.second){
                        SpriteColor color;
                        color.normal = expand_color(normal_pixel);
                        color.shiny = expand_color(shiny_pixel);
                        sprite.colors.emplace_back(color);
                    }
                    const size_t index = iter.first->second;
                    sprite.colors[index].pixels++;
                    sprite.colors[index].coarse_pixels += coarse ? 1 : 0;
                    sprite.coarse_pixels += coarse ? 1 : 0;
                    sprite.position.emplace_back((uint16_t)(y * SPRITE_SIZE + x));
                    sprite.color.emplace_back((uint8_t)index);
                }
            }
        }
        if (sprite.coarse_pixels == 0 || sprite.colors.size() > 256){
            throw InternalProgramError(nullptr, PA_CURRENT_FUNCTION, "A sprite is empty or has too many colors: " + item.first);
        }
        m_sprites.emplace_back(std::move(sprite));
    }
}


ShinyColorReader::Screen ShinyColorReader::read_screen(const ImageViewRGB32& frame){
    const PixelSampler sampler(frame, GameSettings::instance().GAME_BOX);

    Screen screen;
    screen.area.reserve(AREA_HEIGHT * SPRITE_SIZE);
    for (size_t y = 0; y < AREA_HEIGHT; y++){
        for (size_t x = 0; x < SPRITE_SIZE; x++){
            const Color3 pixel = sampler.pixel(SPRITE_X + x, y);
            screen.area.push_back({
                (int32_t)(pixel[0] + 0.5f), (int32_t)(pixel[1] + 0.5f), (int32_t)(pixel[2] + 0.5f),
            });
        }
    }

    std::vector<float> values[3];
    for (size_t c = 0; c < KNOWN_COLORS; c++){
        const KnownColor& known = KNOWN[c];
        for (size_t y = known.min_y; y < known.max_y; y++){
            for (size_t x = known.min_x; x < known.max_x; x++){
                const Color3 pixel = sampler.pixel(x, y);
                for (size_t channel = 0; channel < 3; channel++){
                    values[channel].emplace_back(pixel[channel]);
                }
            }
        }
        for (size_t channel = 0; channel < 3; channel++){
            screen.known[c][channel] = median(values[channel]);
            values[channel].clear();
        }
    }
    screen.light = std::clamp(screen.known[0][1] / KNOWN[0].color[1], 0.5f, 1.2f);
    const Color3& hp_bar = screen.known[HP_BAR];
    screen.hp_bar_green = hp_bar[1] > hp_bar[0] + 40 && hp_bar[1] > hp_bar[2] + 20;
    return screen;
}


//  How far the pixels of the sprite are off when it stands at this height, normal
//  or shiny, whichever fits better: the root of the mean square, per channel, as
//  if the picture were as light as it should be.
//  "coarse" looks at a quarter of the pixels.
double ShinyColorReader::sprite_error(
    const Sprite& sprite, const Screen& screen, size_t y, bool coarse
){
    //  The sum of (seen - real)^2 follows from sums per color, so one pass over
    //  the pixels does for the normal and for the shiny colors.
    std::array<std::array<int32_t, 3>, 256> sums;
    const size_t colors = sprite.colors.size();
    std::fill(sums.begin(), sums.begin() + colors, std::array<int32_t, 3>{});
    const std::array<int32_t, 3>* area = screen.area.data() + y * SPRITE_SIZE;
    const size_t pixels = coarse ? sprite.coarse_pixels : sprite.position.size();
    int64_t squares = 0;
    for (size_t c = 0; c < pixels; c++){
        const std::array<int32_t, 3>& seen = area[sprite.position[c]];
        std::array<int32_t, 3>& sum = sums[sprite.color[c]];
        sum[0] += seen[0];
        sum[1] += seen[1];
        sum[2] += seen[2];
        squares += seen[0] * seen[0] + seen[1] * seen[1] + seen[2] * seen[2];
    }
    double normal = (double)squares;
    double shiny = (double)squares;
    for (size_t c = 0; c < colors; c++){
        const SpriteColor& color = sprite.colors[c];
        const double count = (double)(coarse ? color.coarse_pixels : color.pixels);
        for (size_t channel = 0; channel < 3; channel++){
            const double sum = sums[c][channel];
            const double normal_color = color.normal[channel] * screen.light;
            const double shiny_color = color.shiny[channel] * screen.light;
            normal += normal_color * (count * normal_color - 2 * sum);
            shiny += shiny_color * (count * shiny_color - 2 * sum);
        }
    }
    return std::sqrt(std::max(std::min(normal, shiny), 0.) / (double)(3 * pixels)) / screen.light;
}

//  The height at which the sprite fits best, and how far its pixels are off there.
void ShinyColorReader::find_sprite_height(
    const Sprite& sprite, const Screen& screen, double& error, size_t& y
){
    size_t coarse_y = 0;
    double coarse_error = 1000;
    for (size_t top = 0; top < SPRITE_Y_VALUES; top++){
        const double current = sprite_error(sprite, screen, top, true);
        if (current < coarse_error){
            coarse_error = current;
            coarse_y = top;
        }
    }
    error = 1000;
    for (size_t top = coarse_y == 0 ? 0 : coarse_y - 1; top <= coarse_y + 1 && top < SPRITE_Y_VALUES; top++){
        const double current = sprite_error(sprite, screen, top, false);
        if (current < error){
            error = current;
            y = top;
        }
    }
}


void ShinyColorReader::judge(
    const Sprite& sprite, const Screen& screen, size_t y, ShinyColors& result
){
    //  How much the known colors and those of the sprite count together, in
    //  samples. (Pixels of one color are not samples of their own: they are all
    //  off by the same.)
    constexpr double KNOWN_WEIGHT = 4;
    constexpr double SPRITE_WEIGHT = 8;
    //  The colors must fit one of the two at least this many times better.
    constexpr double CLEARLY_BETTER = 2;
    //  More than this and the colors fit neither: something else is on the
    //  screen, or the capture card's colors are too far off. (Cards with far too
    //  much contrast come to 370, a move menu that hides the text box to 1300.)
    constexpr double FITS = 400;

    std::vector<Sample> normal;
    std::vector<Sample> shiny;
    for (size_t c = 0; c < KNOWN_COLORS; c++){
        if (c == HP_BAR && !screen.hp_bar_green){
            continue;
        }
        normal.emplace_back(Sample{KNOWN[c].color, screen.known[c], KNOWN_WEIGHT / KNOWN_COLORS});
        shiny.emplace_back(normal.back());
    }

    std::vector<std::array<std::vector<float>, 3>> seen(sprite.colors.size());
    const std::array<int32_t, 3>* area = screen.area.data() + y * SPRITE_SIZE;
    for (size_t c = 0; c < sprite.position.size(); c++){
        const std::array<int32_t, 3>& pixel = area[sprite.position[c]];
        for (size_t channel = 0; channel < 3; channel++){
            seen[sprite.color[c]][channel].emplace_back((float)pixel[channel]);
        }
    }
    double total = 0;
    for (const SpriteColor& color : sprite.colors){
        total += std::sqrt((double)color.pixels);
    }
    for (size_t c = 0; c < sprite.colors.size(); c++){
        const SpriteColor& color = sprite.colors[c];
        const Color3 middle{median(seen[c][0]), median(seen[c][1]), median(seen[c][2])};
        const double weight = SPRITE_WEIGHT * std::sqrt((double)color.pixels) / total;
        normal.emplace_back(Sample{color.normal, middle, weight});
        shiny.emplace_back(Sample{color.shiny, middle, weight});
    }

    result.normal_misfit = misfit(normal);
    result.shiny_misfit = misfit(shiny);
    const double better = std::min(result.normal_misfit, result.shiny_misfit);
    const double worse = std::max(result.normal_misfit, result.shiny_misfit);
    if (better > FITS || worse < CLEARLY_BETTER * better){
        result.answer = ShinyColors::Answer::NOT_SURE;
    }else if (result.shiny_misfit < result.normal_misfit){
        result.answer = ShinyColors::Answer::SHINY;
    }else{
        result.answer = ShinyColors::Answer::NORMAL;
    }
}


ShinyColors ShinyColorReader::read(const ImageViewRGB32& frame) const{
    //  The right sprite is off by 5 to 25 per channel, any other by 45 or more.
    constexpr double MAX_ERROR = 40;
    constexpr double MIN_LEAD = 1.4;

    ShinyColors result;
    if (!frame || frame.width() < GBA_WIDTH || frame.height() < GBA_HEIGHT){
        return result;
    }
    const Screen screen = read_screen(frame);

    const Sprite* best = nullptr;
    size_t best_y = 0;
    double best_error = 1000;
    double next_error = 1000;
    for (const Sprite& sprite : m_sprites){
        double error = 0;
        size_t y = 0;
        find_sprite_height(sprite, screen, error, y);
        if (error < best_error){
            next_error = best_error;
            best_error = error;
            best = &sprite;
            best_y = y;
        }else if (error < next_error){
            next_error = error;
        }
    }
    result.sprite_error = best_error;
    result.next_error = next_error;
    if (best == nullptr || best_error > MAX_ERROR || next_error < MIN_LEAD * best_error){
        return result;
    }
    result.species = best->slug;
    judge(*best, screen, best_y, result);
    return result;
}



ShinyColors look_at_shiny_colors(VideoStream& stream, CancellableScope& scope, size_t looks){
    using Answer = ShinyColors::Answer;

    if (!GameSettings::instance().SHINY_COLORS){
        return ShinyColors();
    }

    const ShinyColorReader* reader = nullptr;
    std::string error;
    try{
        static const ShinyColorReader READER;
        reader = &READER;
    }catch (const Exception& e){
        error = e.message();
    }catch (const std::exception& e){   //  OpenCV's, from a picture that is damaged.
        error = e.what();
    }
    if (reader == nullptr){
        stream.log(
            "The colors of the wild Pokemon are not looked at: the sprites could not be loaded. " + error,
            COLOR_RED
        );
        return ShinyColors();
    }

    ShinyColors result;
    size_t shiny = 0;   //  Looks in a row that said so. One is never the last.
    for (size_t c = 0; c < looks || shiny == 1; c++){
        if (c > 0){
            scope.wait_for(std::chrono::milliseconds(200));
        }
        result = reader->read(stream.video().snapshot());
        if (result.answer == Answer::NORMAL){
            break;
        }
        if (result.answer != Answer::SHINY){
            shiny = 0;
            continue;
        }
        shiny++;
        if (shiny == 2){
            break;
        }
    }
    stream.log(
        "The colors of the wild Pokemon: " + result.to_str() + ".",
        result.answer == Answer::SHINY ? COLOR_BLUE : COLOR_PURPLE
    );
    return result;
}



//  ---------------------------------------------------------------------------
//  Tests
//  ---------------------------------------------------------------------------

namespace{

const char* answer_name(ShinyColors::Answer answer){
    switch (answer){
    case ShinyColors::Answer::NO_SPRITE:    return "no sprite";
    case ShinyColors::Answer::NOT_SURE:     return "not sure";
    case ShinyColors::Answer::NORMAL:       return "normal";
    case ShinyColors::Answer::SHINY:        return "shiny";
    }
    return "?";
}
const ShinyColorReader& test_reader(){
    static const ShinyColorReader READER;
    return READER;
}
std::string test_numbers(const ShinyColors& result){
    return std::string(answer_name(result.answer)) + ": " + result.species +
        ", sprite " + std::to_string(result.sprite_error) + " (next " + std::to_string(result.next_error) +
        "), normal " + std::to_string(result.normal_misfit) + ", shiny " + std::to_string(result.shiny_misfit);
}


//  Screens of a battle that has just started.
class Test_ShinyColorReader : public ImageUnitTest{
public:
    Test_ShinyColorReader(const std::string& image, std::string species, bool shiny)
        : ImageUnitTest("PokemonFRLG::ShinyColorReader - " + image, {"PokemonFRLG/WildEncounterReader/" + image})
        , m_species(std::move(species))
        , m_shiny(shiny)
    {}

private:
    UnitTestResult run_on_images(
        Logger& logger, CancellableScope&,
        const std::vector<ImageRGB32>& images
    ) const override{
        const ShinyColors result = test_reader().read(images[0]);
        logger.log(test_numbers(result));
        const ShinyColors::Answer expected = m_shiny ? ShinyColors::Answer::SHINY : ShinyColors::Answer::NORMAL;
        if (result.species != m_species || result.answer != expected){
            return "Expected: " + m_species + ", " + answer_name(expected) + ". Received: " + test_numbers(result);
        }
        return true;
    }

    std::string m_species;
    bool m_shiny;
};


//  Other screens: a sprite must not be seen in them, and no colors be believed.
class Test_ShinyColorReader_OtherScreens : public ImageUnitTest{
public:
    Test_ShinyColorReader_OtherScreens(const std::string& image)
        : ImageUnitTest("PokemonFRLG::ShinyColorReader - " + image, {"PokemonFRLG/" + image})
    {}

private:
    UnitTestResult run_on_images(
        Logger& logger, CancellableScope&,
        const std::vector<ImageRGB32>& images
    ) const override{
        const ShinyColors result = test_reader().read(images[0]);
        logger.log(test_numbers(result));
        if (result.answer == ShinyColors::Answer::SHINY || result.answer == ShinyColors::Answer::NORMAL){
            return "Not the start of a battle. Received: " + test_numbers(result);
        }
        return true;
    }
};


//  What a capture card that is not set right does to the colors.
struct Distortion{
    const char* name;
    double matrix[3][3];
    double offset;
    double gamma;
    //  Draw each sprite both normal and shiny.
    bool every_sprite = false;
    //  It may be too much to be sure (but the answer must never be wrong).
    bool extreme = false;
};
const Distortion DISTORTIONS[] = {
    {"as they are",             {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}, 0, 1, true},
    {"washed out",              {{0.859, 0, 0}, {0, 0.859, 0}, {0, 0, 0.859}}, 16, 1},
    {"too much contrast",       {{1.164, 0, 0}, {0, 1.164, 0}, {0, 0, 1.164}}, -18.6, 1},
    {"dark",                    {{0.7, 0, 0}, {0, 0.7, 0}, {0, 0, 0.7}}, 0, 1},
    {"bright",                  {{1.15, 0, 0}, {0, 1.15, 0}, {0, 0, 1.15}}, 0, 1, false, true},
    {"BT.601 shown as BT.709",  {{1.086, -0.072, -0.014}, {0.097, 0.845, 0.058}, {-0.014, -0.028, 1.042}}, 0, 1},
    {"BT.709 shown as BT.601",  {{0.914, 0.078, 0.008}, {-0.105, 1.172, -0.067}, {0.010, 0.032, 0.958}}, 0, 1},
    {"pale",                    {{0.764, 0.215, 0.022}, {0.064, 0.915, 0.022}, {0.064, 0.215, 0.722}}, 0, 1},
    {"vivid",                   {{1.236, -0.215, -0.022}, {-0.064, 1.085, -0.022}, {-0.064, -0.215, 1.278}}, 0, 1},
    {"light gamma",             {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}, 0, 0.8},
    {"dark gamma",              {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}, 0, 1.25},
    {"warm",                    {{1.1, 0, 0}, {0, 1, 0}, {0, 0, 0.85}}, 0, 1},
    {"cool",                    {{0.85, 0, 0}, {0, 1, 0}, {0, 0, 1.1}}, 0, 1},
    //  Two real ones, measured by Pokemon Automation (CaptureCardCalibration in
    //  its CommandLineTests): "Win-CheapCard" and "Mac-Mirabox" at high contrast.
    {"high contrast 1",         {{1.630, -0.250, -0.046}, {0.081, 1.186, 0.074}, {-0.104, -0.200, 1.625}}, -32.3, 1, false, true},
    {"high contrast 2",         {{1.511, -0.158, -0.021}, {-0.068, 1.428, -0.017}, {-0.067, -0.179, 1.556}}, -31.5, 1, false, true},
};


//  Every sprite, normal and shiny, drawn on a screen of its own.
class Test_ShinyColorReader_AllSprites : public UnitTest{
public:
    Test_ShinyColorReader_AllSprites(const Distortion& distortion)
        : UnitTest(std::string("PokemonFRLG::ShinyColorReader - all sprites, colors ") + distortion.name)
        , m_distortion(distortion)
    {}

    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        const SpriteDatabase normal_sprites("PokemonFRLG/FrontSprites.png", "PokemonFRLG/FrontSprites.json");
        const SpriteDatabase shiny_sprites("PokemonFRLG/FrontSpritesShiny.png", "PokemonFRLG/FrontSprites.json");

        //  The background and the boxes stay the same.
        ImageRGB32 frame(1280, 720);
        frame.fill(0xff000000);
        for (size_t y = 0; y < GBA_HEIGHT; y++){
            for (size_t x = 0; x < GBA_WIDTH; x++){
                draw(frame, x, y, background(x, y));
            }
        }
        for (const KnownColor& known : KNOWN){
            const uint32_t color = combine_rgb((uint8_t)known.color[0], (uint8_t)known.color[1], (uint8_t)known.color[2]);
            for (size_t y = known.min_y; y < known.max_y; y++){
                for (size_t x = known.min_x; x < known.max_x; x++){
                    draw(frame, x, y, color);
                }
            }
        }

        size_t index = 0, drawn = 0, not_sure = 0, wrong = 0;
        double closest = 1000;
        std::string first_wrong;
        for (const auto& item : normal_sprites){
            for (const bool shiny : {false, true}){
                scope.throw_if_cancelled();
                //  To save time: in most colors every other one, half of them shiny.
                if (!m_distortion.every_sprite && (index++ / 2 + (shiny ? 1 : 0)) % 2 != 0){
                    continue;
                }
                const ImageViewRGB32 sprite = shiny ? shiny_sprites.get_throw(item.first).sprite : item.second.sprite;
                const size_t top = (drawn * 7) % SPRITE_Y_VALUES;
                for (size_t y = 0; y < AREA_HEIGHT; y++){
                    for (size_t x = 0; x < SPRITE_SIZE; x++){
                        uint32_t pixel = 0;
                        if (y >= top && y < top + SPRITE_SIZE){
                            pixel = sprite.pixel(x, y - top);
                        }
                        if ((pixel >> 24) == 0){
                            pixel = background(SPRITE_X + x, y);
                        }else{
                            const ShinyColorReader::Color3 color = expand_color(pixel);
                            pixel = combine_rgb((uint8_t)color[0], (uint8_t)color[1], (uint8_t)color[2]);
                        }
                        draw(frame, SPRITE_X + x, y, pixel);
                    }
                }
                drawn++;

                const ShinyColors result = test_reader().read(frame);
                const ShinyColors::Answer expected = shiny ? ShinyColors::Answer::SHINY : ShinyColors::Answer::NORMAL;
                const double right = shiny ? result.shiny_misfit : result.normal_misfit;
                const double other = shiny ? result.normal_misfit : result.shiny_misfit;
                closest = std::min(closest, other / std::max(right, 1.));
                if (result.answer == ShinyColors::Answer::NOT_SURE || result.answer == ShinyColors::Answer::NO_SPRITE){
                    not_sure++;
                    logger.log("Not sure: " + item.first + (shiny ? " (shiny): " : ": ") + test_numbers(result));
                }else if (result.answer != expected || result.species != sprite_slug_to_species(item.first)){
                    wrong++;
                    if (first_wrong.empty()){
                        first_wrong = item.first + (shiny ? " (shiny): " : ": ") + test_numbers(result);
                    }
                }
            }
        }
        logger.log(
            std::to_string(drawn) + " drawn, " + std::to_string(not_sure) + " not sure, " + std::to_string(wrong) +
            " wrong. The right colors fit at least " + std::to_string(closest) + " times better."
        );
        if (wrong != 0){
            return std::to_string(wrong) + " wrong, the first one is " + first_wrong;
        }
        if (not_sure > (m_distortion.extreme ? drawn / 20 : 0)){
            return std::to_string(not_sure) + " of " + std::to_string(drawn) + " not sure.";
        }
        return true;
    }

private:
    static uint32_t background(size_t x, size_t y){
        const uint8_t shade = (uint8_t)((x * 5 + y * 3) % 32);
        return combine_rgb((uint8_t)(150 + shade), (uint8_t)(200 + shade), (uint8_t)(120 + shade));
    }
    static double noise(uint32_t seed, double limit){
        const uint32_t random = (seed * 2654435761u) >> 16;
        return ((double)random / 0xffff * 2 - 1) * limit;
    }
    //  Draws one pixel of the game as this capture card shows it, with noise.
    void draw(ImageRGB32& frame, size_t x, size_t y, uint32_t color) const{
        const double in[3] = {
            (double)((color >> 16) & 0xff), (double)((color >> 8) & 0xff), (double)(color & 0xff),
        };
        uint8_t out[3];
        for (size_t c = 0; c < 3; c++){
            double value = m_distortion.offset;
            for (size_t i = 0; i < 3; i++){
                value += m_distortion.matrix[c][i] * in[i];
            }
            value = 255 * std::pow(std::clamp(value, 0., 255.) / 255, m_distortion.gamma);
            //  Off by up to 6 for each pixel, and up to 3 more for each color.
            value += noise((uint32_t)((y * GBA_WIDTH + x) * 3 + c), 6);
            value += noise(color * 3 + (uint32_t)c, 3);
            out[c] = (uint8_t)std::clamp(std::round(value), 0., 255.);
        }
        const ImagePixelBox box = floatbox_to_pixelbox(
            frame.width(), frame.height(),
            GameSettings::instance().GAME_BOX.inner_to_outer(ImageFloatBox(
                (double)x / GBA_WIDTH, (double)y / GBA_HEIGHT, 1. / GBA_WIDTH, 1. / GBA_HEIGHT
            ))
        );
        for (size_t row = box.min_y; row < std::min(box.max_y, frame.height()); row++){
            for (size_t col = box.min_x; col < std::min(box.max_x, frame.width()); col++){
                frame.pixel(col, row) = combine_rgb(out[0], out[1], out[2]);
            }
        }
    }

    const Distortion& m_distortion;
};

}   //  namespace


void add_tests_ShinyColorReader(UnitTestDatabase& database){
    database.add<Test_ShinyColorReader>("eng_articuno.jpg", "articuno", true);
    database.add<Test_ShinyColorReader>("eng_chansey.jpg", "chansey", true);
    database.add<Test_ShinyColorReader>("eng_chansey_dark.png", "chansey", false);
    database.add<Test_ShinyColorReader>("eng_dragonair.jpg", "dragonair", true);
    database.add<Test_ShinyColorReader>("eng_heracross.jpg", "heracross", true);
    database.add<Test_ShinyColorReader>("eng_ho-oh.jpg", "ho-oh", true);
    database.add<Test_ShinyColorReader>("eng_kakuna.jpg", "kakuna", true);
    database.add<Test_ShinyColorReader>("eng_machop.jpg", "machop", true);
    database.add<Test_ShinyColorReader>("eng_pikachu.jpg", "pikachu", true);
    database.add<Test_ShinyColorReader>("eng_unown_c.png", "unown-c", false);
    database.add<Test_ShinyColorReader>("eng_unown_ex.jpg", "unown-!", true);
    database.add<Test_ShinyColorReader>("eng_unown_h.png", "unown-h", false);
    database.add<Test_ShinyColorReader>("eng_unown_j.png", "unown-j", false);
    database.add<Test_ShinyColorReader>("eng_unown_n.png", "unown-n", false);
    database.add<Test_ShinyColorReader>("eng_unown_p.png", "unown-p", false);
    database.add<Test_ShinyColorReader>("eng_unown_qu.jpg", "unown-?", true);
    database.add<Test_ShinyColorReader>("eng_unown_s.png", "unown-s", false);
    database.add<Test_ShinyColorReader>("fra_snorlax.jpg", "snorlax", true);

    database.add<Test_ShinyColorReader_OtherScreens>("BattleMoveSelectionArrow/MoveArrow-TopLeft.png");
    database.add<Test_ShinyColorReader_OtherScreens>("BattleLevelUpReader/charizard_1.png");
    database.add<Test_ShinyColorReader_OtherScreens>("BattleLevelUpReader/deoxys_1_jpn.jpg");
    database.add<Test_ShinyColorReader_OtherScreens>("BattleLevelUpReader/horsea_1.png");
    database.add<Test_ShinyColorReader_OtherScreens>("StatsReader/Page1/bulbasaur_1_eng.png");
    database.add<Test_ShinyColorReader_OtherScreens>("ShinySymbolDetector/Karp-snotyak_True.png");

    for (const Distortion& distortion : DISTORTIONS){
        database.add<Test_ShinyColorReader_AllSprites>(distortion);
    }
}


}
}
}
