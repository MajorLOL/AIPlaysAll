/*  RSE Digit Reader
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>
#include "Common/Cpp/Color.h"
#include "Common/Cpp/Logging/AbstractLogger.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "VideoGames/PokemonRSE/PokemonRSE_Settings.h"
#include "PokemonRSE_DigitReader.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonRSE{

namespace{


const int DIGIT_WIDTH = 6;      //  With the empty column (or the shadow) after it.
const int STROKE_WIDTH = 5;

//  The shapes, 5 pixels wide.
struct Shapes{
    int height;
    std::array<const char*, 10> digits;
};
const Shapes EMERALD_SHAPES = {
    9,
    {
        ".###." "#...#" "#...#" "#...#" "#...#" "#...#" "#...#" "#...#" ".###.",
        "..#.." ".##.." "..#.." "..#.." "..#.." "..#.." "..#.." "..#.." ".###.",
        ".###." "#...#" "....#" "....#" "...#." "..#.." ".#..." "#...." "#####",
        ".###." "#...#" "....#" "....#" "..##." "....#" "....#" "#...#" ".###.",
        "...#." "..##." ".#.#." "#..#." "#..#." "#..#." "#####" "...#." "...#.",
        "#####" "#...." "#...." "#...." "####." "....#" "....#" "....#" "####.",
        ".###." "#...#" "#...." "#...." "####." "#...#" "#...#" "#...#" ".###.",
        "#####" "....#" "....#" "....#" "...#." "...#." "...#." "..#.." "..#..",
        ".###." "#...#" "#...#" "#...#" ".###." "#...#" "#...#" "#...#" ".###.",
        ".###." "#...#" "#...#" "#...#" ".####" "....#" "....#" "#...#" ".###.",
    }
};
const Shapes RUBY_SAPPHIRE_SHAPES = {
    11,
    {
        "..##." ".#..#" ".#..#" ".#..#" ".#..#" ".#..#" ".#..#" ".#..#" ".#..#" ".#..#" "..##.",
        "..#.." ".##.." "..#.." "..#.." "..#.." "..#.." "..#.." "..#.." "..#.." "..#.." ".###.",
        ".###." "#...#" "#...#" "#...#" "....#" "...#." "...#." "..#.." ".#..." "#...." "#####",
        ".###." "#...#" "#...#" "....#" "....#" "..##." "....#" "....#" "....#" "#...#" ".###.",
        "..##." ".#.#." ".#.#." "#..#." "#..#." "#..#." "#..#." "#..#." "#####" "...#." "...#.",
        "#####" "#...." "#...." "#...." "####." "....#" "....#" "....#" "....#" "#...#" ".###.",
        ".###." "#...#" "#...." "#...." "####." "#...#" "#...#" "#...#" "#...#" "#...#" ".###.",
        "#####" "....#" "....#" "....#" "....#" "...#." "...#." "..#.." "..#.." "..#.." "..#..",
        ".###." "#...#" "#...#" "#...#" "#...#" ".###." "#...#" "#...#" "#...#" "#...#" ".###.",
        ".###." "#...#" "#...#" "#...#" "#...#" ".####" "....#" "....#" "....#" "#...#" ".###.",
    }
};
const Shapes& shapes_of(DigitFont font){
    return font == DigitFont::EMERALD ? EMERALD_SHAPES : RUBY_SAPPHIRE_SHAPES;
}


//  The brightness at half pixels of the game: each is the mean of the half
//  pixel around it.
class Brightness{
public:
    Brightness(const ImageViewRGB32& screen, double x, double y, double width, double height)
        : m_left(x), m_top(y)
        , m_width(static_cast<int>(std::ceil(width * 2)) + 1)
        , m_height(static_cast<int>(std::ceil(height * 2)) + 1)
        , m_values(static_cast<size_t>(m_width) * static_cast<size_t>(m_height), 0.0f)
    {
        const ImageFloatBox game = GameSettings::instance().GAME_BOX;
        const double screen_width = static_cast<double>(screen.width());
        const double screen_height = static_cast<double>(screen.height());
        const double scale_x = game.width * screen_width / 240;
        const double scale_y = game.height * screen_height / 160;
        const double left = game.x * screen_width;
        const double top = game.y * screen_height;
        for (int row = 0; row < m_height; row++){
            for (int column = 0; column < m_width; column++){
                //  The middle of a pixel of the game is half a pixel from its corner.
                const double middle_x = left + (m_left + column * 0.5 + 0.5) * scale_x;
                const double middle_y = top + (m_top + row * 0.5 + 0.5) * scale_y;
                m_values[index(column, row)] = mean(
                    screen,
                    middle_x - scale_x / 4, middle_x + scale_x / 4,
                    middle_y - scale_y / 4, middle_y + scale_y / 4
                );
            }
        }
    }
    int width() const{ return m_width; }
    int height() const{ return m_height; }
    float at(int column, int row) const{
        return m_values[index(
            std::clamp(column, 0, m_width - 1), std::clamp(row, 0, m_height - 1)
        )];
    }

private:
    size_t index(int column, int row) const{
        return static_cast<size_t>(row) * static_cast<size_t>(m_width) + static_cast<size_t>(column);
    }
    static float mean(const ImageViewRGB32& screen, double x0, double x1, double y0, double y1){
        const int width = static_cast<int>(screen.width());
        const int height = static_cast<int>(screen.height());
        const int left = std::clamp(static_cast<int>(std::lround(x0)), 0, width - 1);
        const int top = std::clamp(static_cast<int>(std::lround(y0)), 0, height - 1);
        const int right = std::clamp(static_cast<int>(std::lround(x1)), left + 1, width);
        const int bottom = std::clamp(static_cast<int>(std::lround(y1)), top + 1, height);
        double sum = 0;
        for (int y = top; y < bottom; y++){
            for (int x = left; x < right; x++){
                const uint32_t pixel = screen.pixel(static_cast<size_t>(x), static_cast<size_t>(y));
                sum += 0.30 * ((pixel >> 16) & 0xff) + 0.59 * ((pixel >> 8) & 0xff) + 0.11 * (pixel & 0xff);
            }
        }
        return static_cast<float>(sum / ((right - left) * (bottom - top)));
    }

    double m_left;
    double m_top;
    int m_width;
    int m_height;
    std::vector<float> m_values;
};


struct Match{
    int digit = -1;
    double score = -1;
    double second = -1;
};

bool stroke(const Shapes& shapes, int digit, int x, int y){
    return x >= 0 && x < STROKE_WIDTH && y >= 0 && y < shapes.height &&
        shapes.digits[static_cast<size_t>(digit)][y * STROKE_WIDTH + x] == '#';
}

//  How well each digit fits at this half pixel, as a correlation: the colors
//  and the contrast do not matter. The pixels right of and below a stroke are
//  its shadow in some places and empty in others, so they do not count.
Match match_digit(const Brightness& picture, const Shapes& shapes, int column, int row, double sign){
    Match best;
    for (int digit = 0; digit < 10; digit++){
        double count = 0, strokes = 0, sum = 0, squares = 0, products = 0;
        for (int y = -1; y <= shapes.height; y++){
            for (int x = -1; x < DIGIT_WIDTH; x++){
                const bool on = stroke(shapes, digit, x, y);
                if (!on && (
                    stroke(shapes, digit, x - 1, y) || stroke(shapes, digit, x, y - 1) || stroke(shapes, digit, x - 1, y - 1)
                )){
                    continue;
                }
                const double value = picture.at(column + 2 * x, row + 2 * y);
                count++;
                sum += value;
                squares += value * value;
                if (on){
                    strokes++;
                    products += value;
                }
            }
        }
        const double variance = squares / count - (sum / count) * (sum / count);
        const double share = strokes / count;
        double score = -1;
        //  Less contrast than this is an empty place.
        if (variance > 25){
            score = sign * (products / count - share * sum / count) / std::sqrt(variance * share * (1 - share));
        }
        if (score > best.score){
            best.second = best.score;
            best.score = score;
            best.digit = digit;
        }else{
            best.second = std::max(best.second, score);
        }
    }
    return best;
}

//  From trying it on drawn screens, sharp and smooth, 360p to 1080p: a digit in its
//  place has 0.8 to 1, and letters and other places stay below 0.6.
const double MIN_SCORE = 0.70;
const double MIN_LEAD = 0.04;


}   //  namespace



DigitsReading read_digits(
    const ImageViewRGB32& screen, DigitFont font, DigitColor color, size_t count,
    double min_x, double max_x, double min_y, double max_y
){
    DigitsReading ret;
    if (!screen || screen.width() < 240 || screen.height() < 160 || count == 0){
        return ret;
    }
    const Shapes& shapes = shapes_of(font);
    const double sign = color == DigitColor::DARK ? -1 : 1;
    const int digits = static_cast<int>(count);

    //  A pixel more on every side.
    const Brightness picture(
        screen, min_x - 1, min_y - 1,
        max_x - min_x + digits * DIGIT_WIDTH + 2, max_y - min_y + shapes.height + 2
    );
    const int columns = static_cast<int>(std::lround((max_x - min_x) * 2));
    const int rows = static_cast<int>(std::lround((max_y - min_y) * 2));

    double best = -1;
    for (int row = 0; row <= rows; row++){
        for (int column = 0; column <= columns; column++){
            std::string text;
            double total = 0;
            double worst = 1;
            bool sure = true;
            for (int c = 0; c < digits && worst > 0; c++){
                const Match match = match_digit(picture, shapes, 2 + column + 2 * DIGIT_WIDTH * c, 2 + row, sign);
                total += match.score;
                worst = std::min(worst, match.score);
                sure &= match.score - match.second >= MIN_LEAD;
                text += static_cast<char>('0' + std::max(match.digit, 0));
            }
            if (worst <= 0 || total <= best){
                continue;
            }
            best = total;
            ret.digits = worst >= MIN_SCORE && sure ? text : "";
            ret.score = worst;
            ret.x = min_x + column * 0.5;
            ret.y = min_y + row * 0.5;
        }
    }
    return ret;
}


std::optional<uint32_t> read_number(
    const ImageViewRGB32& screen, DigitFont font, DigitColor color, size_t max_digits,
    double right, double top
){
    //  The longest that fits is the number: a shorter one is only the end of it.
    for (size_t count = max_digits; count > 0; count--){
        const double left = right - static_cast<double>(count) * DIGIT_WIDTH;
        const DigitsReading reading = read_digits(
            screen, font, color, count, left - 1, left + 1, top - 1, top + 1
        );
        //  The games show no zeros in front of a stat.
        if (!reading.digits.empty() && (count == 1 || reading.digits[0] != '0')){
            return static_cast<uint32_t>(std::stoul(reading.digits));
        }
    }
    return std::nullopt;
}


std::optional<uint16_t> read_trainer_id(Logger& logger, const ImageViewRGB32& screen, DigitFont font){
    //  Emerald (trainer_card.c): "IDNo." and the digits stand in the middle of 96 pixels from 128 on, so the word
    //  of each language moves them. Ruby and Sapphire print them at (160, 16).
    const DigitsReading reading = font == DigitFont::EMERALD
        ? read_digits(screen, font, DigitColor::DARK, 5, 164, 186, 18, 22)
        : read_digits(screen, font, DigitColor::DARK, 5, 158, 166, 16, 20);
    if (reading.digits.empty()){
        return std::nullopt;
    }
    const unsigned long id = std::stoul(reading.digits);
    if (id > 65535){
        logger.log("Trainer ID: read \"" + reading.digits + "\", but the highest is 65535.", COLOR_RED);
        return std::nullopt;
    }
    return static_cast<uint16_t>(id);
}



////////////////////////////////////////////////////////////////////////////////
//  Tests

namespace{

//  Draws digits on a plain picture, with their shadow, as a capture card shows them.
ImageRGB32 draw_digits(
    DigitFont font, const std::string& digits, double x, double y, size_t height,
    uint32_t back, uint32_t front, uint32_t shadow, double blur
){
    const Shapes& shapes = shapes_of(font);
    ImageRGB32 image(height * 16 / 9, height);
    image.fill(back);
    const ImageFloatBox game = GameSettings::instance().GAME_BOX;
    const double scale_x = game.width * static_cast<double>(image.width()) / 240;
    const double scale_y = game.height * static_cast<double>(image.height()) / 160;
    auto color_at = [&](double game_x, double game_y) -> uint32_t{
        const int px = static_cast<int>(std::floor(game_x - x));
        const int py = static_cast<int>(std::floor(game_y - y));
        if (px < 0 || px >= DIGIT_WIDTH * static_cast<int>(digits.size())){
            return back;
        }
        const int digit = digits[static_cast<size_t>(px / DIGIT_WIDTH)] - '0';
        const int dx = px % DIGIT_WIDTH;
        if (stroke(shapes, digit, dx, py)){
            return front;
        }
        return stroke(shapes, digit, dx - 1, py) || stroke(shapes, digit, dx, py - 1) || stroke(shapes, digit, dx - 1, py - 1)
            ? shadow : back;
    };
    for (size_t row = 0; row < image.height(); row++){
        for (size_t column = 0; column < image.width(); column++){
            const double game_x = (static_cast<double>(column) + 0.5 - game.x * static_cast<double>(image.width())) / scale_x;
            const double game_y = (static_cast<double>(row) + 0.5 - game.y * static_cast<double>(image.height())) / scale_y;
            if (game_x < x - 2 || game_y < y - 2 || game_x > x + 6.0 * static_cast<double>(digits.size()) + 2 || game_y > y + 14){
                continue;
            }
            int channels[3] = {0, 0, 0};
            int samples = 0;
            for (double dy : {-blur, 0.0, blur}){
                for (double dx : {-blur, 0.0, blur}){
                    const uint32_t color = color_at(game_x + dx, game_y + dy);
                    channels[0] += (color >> 16) & 0xff;
                    channels[1] += (color >> 8) & 0xff;
                    channels[2] += color & 0xff;
                    samples++;
                }
            }
            image.pixel(column, row) = 0xff000000 |
                (static_cast<uint32_t>(channels[0] / samples) << 16) |
                (static_cast<uint32_t>(channels[1] / samples) << 8) |
                static_cast<uint32_t>(channels[2] / samples);
        }
    }
    return image;
}

class Test_DigitReader : public UnitTest{
public:
    Test_DigitReader()
        : UnitTest("PokemonRSE::DigitReader")
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override;
};
UnitTestResult Test_DigitReader::run(Logger& logger, CancellableScope&) const{
    for (DigitFont font : {DigitFont::EMERALD, DigitFont::RUBY_SAPPHIRE}){
        const double x = font == DigitFont::EMERALD ? 174 : 160;
        const double y = font == DigitFont::EMERALD ? 20 : 18;
        for (size_t height : {360, 720, 1080}){
            for (double blur : {0.0, 0.35}){
                for (const char* id : {"00000", "02468", "13579", "38146", "59207", "65535", "11111"}){
                    const std::string what = std::string(id) + " at " + std::to_string(height) + "p";
                    const ImageRGB32 card = draw_digits(font, id, x, y, height, 0xffd8e8c8, 0xff606060, 0xffb8c0b0, blur);
                    const std::optional<uint16_t> read = read_trainer_id(logger, card, font);
                    if (!read || *read != std::stoi(id)){
                        return "The Trainer ID " + what + " was read as " + (read ? std::to_string(*read) : "nothing") + ".";
                    }
                }
                //  A word in another language moves the ID.
                const ImageRGB32 moved = draw_digits(font, "40917", x + 3, y + 1, height, 0xffd8e8c8, 0xff606060, 0xffb8c0b0, blur);
                if (read_trainer_id(logger, moved, font) != 40917){
                    return "The Trainer ID was not read three pixels further.";
                }
                const ImageRGB32 high = draw_digits(font, "72468", x, y, height, 0xffd8e8c8, 0xff606060, 0xffb8c0b0, blur);
                if (read_trainer_id(logger, high, font)){
                    return "72468 is no Trainer ID.";
                }
                //  A stat, light on dark, with its last digit at the right side of the box.
                for (const char* stat : {"7", "31", "104", "255"}){
                    const std::string text = stat;
                    const ImageRGB32 summary = draw_digits(
                        font, text, 200 - 6.0 * static_cast<double>(text.size()), 60, height, 0xff3868a0, 0xfff8f8f8, 0xff203858, blur
                    );
                    const std::optional<uint32_t> read = read_number(summary, font, DigitColor::LIGHT, 3, 200, 60);
                    if (!read || *read != std::stoul(text)){
                        return "The stat " + text + " was read as " + (read ? std::to_string(*read) : "nothing") + ".";
                    }
                }
            }
        }
        ImageRGB32 empty(1280, 720);
        empty.fill(0xffd8e8c8);
        if (read_trainer_id(logger, empty, font)){
            return "An empty card has no Trainer ID.";
        }
    }
    return true;
}

}   //  namespace

void add_tests_DigitReader(UnitTestDatabase& database){
    database.add<Test_DigitReader>();
}



}
}
}
