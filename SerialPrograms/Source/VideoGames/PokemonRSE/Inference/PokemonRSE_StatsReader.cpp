/*  RSE Stats Reader
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <algorithm>
#include <cmath>
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Logging/AbstractLogger.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "CommonFramework/VideoPipeline/VideoOverlayScopes.h"
#include "CommonTools/Images/SolidColorTest.h"
#include "CommonTools/OCR/OCR_Routines.h"
#include "Pokemon/Inference/Pokemon_NatureReader.h"
#include "VideoGames/PokemonRSE/PokemonRSE_Settings.h"
#include "PokemonRSE_StatsReader.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonRSE{

using namespace Pokemon;


namespace{


//  A digit is 5 pixels wide, the next one starts 6 further. A row is 5 bits, the left pixel first.
constexpr int DIGIT_WIDTH = 5;
struct DigitShapes{
    int height;
    uint8_t rows[10][11];
};
constexpr DigitShapes EMERALD_DIGITS = {
    9, {
        {0x0e, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0e},
        {0x0c, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0e},
        {0x0e, 0x11, 0x01, 0x01, 0x02, 0x04, 0x08, 0x10, 0x1f},
        {0x0e, 0x11, 0x01, 0x01, 0x06, 0x01, 0x01, 0x11, 0x0e},
        {0x06, 0x0a, 0x12, 0x12, 0x12, 0x12, 0x1f, 0x02, 0x02},
        {0x1f, 0x10, 0x10, 0x10, 0x1e, 0x01, 0x01, 0x01, 0x1e},
        {0x0e, 0x11, 0x10, 0x10, 0x1e, 0x11, 0x11, 0x11, 0x0e},
        {0x1f, 0x01, 0x01, 0x01, 0x02, 0x02, 0x02, 0x04, 0x04},
        {0x0e, 0x11, 0x11, 0x11, 0x0e, 0x11, 0x11, 0x11, 0x0e},
        {0x0e, 0x11, 0x11, 0x11, 0x0f, 0x01, 0x01, 0x11, 0x0e},
    }
};
constexpr DigitShapes RUBY_SAPPHIRE_DIGITS = {
    11, {
        {0x06, 0x09, 0x09, 0x09, 0x09, 0x09, 0x09, 0x09, 0x09, 0x09, 0x06},
        {0x0c, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0e},
        {0x0e, 0x11, 0x11, 0x11, 0x01, 0x02, 0x02, 0x04, 0x08, 0x10, 0x1f},
        {0x0e, 0x11, 0x11, 0x01, 0x01, 0x06, 0x01, 0x01, 0x01, 0x11, 0x0e},
        {0x06, 0x0a, 0x0a, 0x12, 0x12, 0x12, 0x12, 0x12, 0x1f, 0x02, 0x02},
        {0x1f, 0x10, 0x10, 0x10, 0x1e, 0x01, 0x01, 0x01, 0x01, 0x11, 0x0e},
        {0x0e, 0x11, 0x10, 0x10, 0x1e, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0e},
        {0x1f, 0x01, 0x01, 0x01, 0x01, 0x02, 0x02, 0x04, 0x04, 0x04, 0x04},
        {0x0e, 0x11, 0x11, 0x11, 0x11, 0x0e, 0x11, 0x11, 0x11, 0x11, 0x0e},
        {0x0e, 0x11, 0x11, 0x11, 0x11, 0x0f, 0x01, 0x01, 0x01, 0x11, 0x0e},
    }
};


//  The game's picture in pixels of the GBA, also between two of them.
class GbaView{
public:
    explicit GbaView(const ImageViewRGB32& screen)
        : m_game(extract_box_reference(screen, GameSettings::instance().GAME_BOX))
        , m_scale_x(static_cast<double>(m_game.width()) / 240)
        , m_scale_y(static_cast<double>(m_game.height()) / 160)
    {}

    bool usable() const{
        return m_game.width() >= 240 && m_game.height() >= 160;
    }

    struct Rgb{
        double r;
        double g;
        double b;
        double light() const{ return 0.30 * r + 0.59 * g + 0.11 * b; }
    };
    //  The middle of the GBA pixel at x, y.
    Rgb pixel(double x, double y) const{
        const double reach_x = std::max(m_scale_x * 0.25, 0.0);
        const double reach_y = std::max(m_scale_y * 0.25, 0.0);
        const double cx = (x + 0.5) * m_scale_x;
        const double cy = (y + 0.5) * m_scale_y;
        const size_t x0 = clamp(cx - reach_x, m_game.width());
        const size_t x1 = clamp(cx + reach_x, m_game.width());
        const size_t y0 = clamp(cy - reach_y, m_game.height());
        const size_t y1 = clamp(cy + reach_y, m_game.height());
        double sum[3] = {0, 0, 0};
        double count = 0;
        for (size_t py = y0; py <= y1; py++){
            for (size_t px = x0; px <= x1; px++){
                const uint32_t value = m_game.pixel(px, py);
                sum[0] += static_cast<double>((value >> 16) & 0xff);
                sum[1] += static_cast<double>((value >> 8) & 0xff);
                sum[2] += static_cast<double>(value & 0xff);
                count++;
            }
        }
        return Rgb{sum[0] / count, sum[1] / count, sum[2] / count};
    }

    //  Dark letters on a light window as black on white, with a white edge.
    ImageRGB32 letters(const ImageFloatBox& area) const{
        const size_t x0 = clamp(area.x * m_scale_x, m_game.width());
        const size_t x1 = clamp((area.x + area.width) * m_scale_x, m_game.width());
        const size_t y0 = clamp(area.y * m_scale_y, m_game.height());
        const size_t y1 = clamp((area.y + area.height) * m_scale_y, m_game.height());
        std::vector<int> lights;
        lights.reserve((x1 - x0) * (y1 - y0));
        auto light = [&](size_t x, size_t y){
            const uint32_t value = m_game.pixel(x, y);
            return static_cast<int>((30 * ((value >> 16) & 0xff) + 59 * ((value >> 8) & 0xff) + 11 * (value & 0xff)) / 100);
        };
        for (size_t y = y0; y < y1; y++){
            for (size_t x = x0; x < x1; x++){
                lights.emplace_back(light(x, y));
            }
        }
        const size_t edge = static_cast<size_t>(4 * m_scale_x);
        ImageRGB32 image(x1 - x0 + 2 * edge, y1 - y0 + 2 * edge);
        image.fill(0xffffffff);
        if (lights.empty()){
            return image;
        }
        std::nth_element(lights.begin(), lights.begin() + static_cast<ptrdiff_t>(lights.size() * 8 / 10), lights.end());
        //  The shadow of the letters is about three quarters as light as the window.
        const int limit = lights[lights.size() * 8 / 10] * 55 / 100;
        for (size_t y = y0; y < y1; y++){
            for (size_t x = x0; x < x1; x++){
                if (light(x, y) < limit){
                    image.pixel(x - x0 + edge, y - y0 + edge) = 0xff000000;
                }
            }
        }
        return image;
    }

private:
    static size_t clamp(double x, size_t size){
        return x <= 0 ? 0 : std::min(static_cast<size_t>(x), size - 1);
    }

private:
    ImageViewRGB32 m_game;
    double m_scale_x;
    double m_scale_y;
};


struct FoundDigit{
    double x;
    int digit;
    double score;
};

//  The light of a part of the screen in steps of half a pixel.
class LightGrid{
public:
    LightGrid(const GbaView& view, double left, double top, int width, int height)
        : m_width(width * 2)
        , m_height(height * 2)
        , m_light(static_cast<size_t>(m_width) * static_cast<size_t>(m_height))
    {
        for (int y = 0; y < m_height; y++){
            for (int x = 0; x < m_width; x++){
                m_light[static_cast<size_t>(y * m_width + x)] = view.pixel(left + x * 0.5, top + y * 0.5).light();
            }
        }
    }
    //  White letters have a shadow that is much darker than the window, and it touches the next digit. What is darker than the
    //  window becomes the window, which is most of the area.
    void hide_dark_shadow(){
        std::vector<double> lights = m_light;
        if (lights.empty()){
            return;
        }
        const auto middle = lights.begin() + static_cast<ptrdiff_t>(lights.size() / 2);
        std::nth_element(lights.begin(), middle, lights.end());
        const double window = *middle;
        for (double& light : m_light){
            light = std::max(light, window);
        }
    }

    int width() const{ return m_width; }
    int height() const{ return m_height; }

    //  How well a digit fits with its corner here (in half pixels): the correlation between its shape and the light. Its
    //  shadow, one pixel to the right and below, is left out: it is between the two.
    double score(const DigitShapes& shapes, int digit, int left, int top, bool light_digits) const{
        double count = 0, ink = 0, sum = 0, squares = 0, product = 0;
        double window = 0, window_count = 0;
        //  One pixel around it as well: a 1 is no part of a 4.
        for (int y = -1; y <= shapes.height; y++){
            for (int x = 0; x <= DIGIT_WIDTH; x++){
                const bool here = is_ink(shapes, digit, x, y);
                if (!here && (is_ink(shapes, digit, x - 1, y) || is_ink(shapes, digit, x, y - 1) || is_ink(shapes, digit, x - 1, y - 1))){
                    continue;
                }
                const int px = left + 2 * x;
                const int py = top + 2 * y;
                if (px < 0 || py < 0 || px >= m_width || py >= m_height){
                    continue;
                }
                const double value = m_light[static_cast<size_t>(py * m_width + px)];
                if (!here){
                    window += value;
                    window_count++;
                }
                count++;
                sum += value;
                squares += value * value;
                if (here){
                    ink++;
                    product += value;
                }
            }
        }
        //  Left of it may be the shadow of the digit before, which says nothing. Another digit there does.
        window /= std::max(window_count, 1.0);
        for (int y = -1; y <= shapes.height; y++){
            const int px = left - 2;
            const int py = top + 2 * y;
            if (px < 0 || py < 0 || py >= m_height){
                continue;
            }
            const double light = m_light[static_cast<size_t>(py * m_width + px)];
            const double value = light_digits ? std::max(light, window) : std::min(light, window);
            count++;
            sum += value;
            squares += value * value;
        }
        const double spread = squares - sum * sum / count;
        const double ink_spread = ink - ink * ink / count;
        //  Less than 25 out of 255 of difference is no text.
        if (spread < count * 12 * 12 || ink_spread <= 0){
            return 0;
        }
        const double ret = (product - ink * sum / count) / std::sqrt(spread * ink_spread);
        return light_digits ? ret : -ret;
    }

private:
    static bool is_ink(const DigitShapes& shapes, int digit, int x, int y){
        return x >= 0 && x < DIGIT_WIDTH && y >= 0 && y < shapes.height
            && ((shapes.rows[digit][y] >> (DIGIT_WIDTH - 1 - x)) & 1);
    }

private:
    int m_width;
    int m_height;
    std::vector<double> m_light;
};

constexpr double MIN_SCORE = 0.86;

std::vector<FoundDigit> find_digits(const LightGrid& grid, const DigitShapes& shapes, int top, bool light){
    std::vector<FoundDigit> all;
    for (int left = 0; left + 2 * DIGIT_WIDTH <= grid.width(); left++){
        FoundDigit best{left * 0.5, -1, MIN_SCORE};
        for (int digit = 0; digit < 10; digit++){
            const double score = grid.score(shapes, digit, left, top, light);
            if (score > best.score){
                best.score = score;
                best.digit = digit;
            }
        }
        if (best.digit >= 0){
            all.emplace_back(best);
        }
    }
    std::sort(all.begin(), all.end(), [](const FoundDigit& a, const FoundDigit& b){ return a.score > b.score; });
    std::vector<FoundDigit> ret;
    for (const FoundDigit& digit : all){
        if (std::none_of(ret.begin(), ret.end(), [&](const FoundDigit& x){ return std::abs(x.x - digit.x) < DIGIT_WIDTH - 0.6; })){
            ret.emplace_back(digit);
        }
    }
    std::sort(ret.begin(), ret.end(), [](const FoundDigit& a, const FoundDigit& b){ return a.x < b.x; });
    return ret;
}


//  Where things stand, in pixels of the GBA: from the tables and the print calls of the games.
struct Places{
    ImageFloatBox level;
    ImageFloatBox gender;
    ImageFloatBox trainer_id;
    ImageFloatBox nature;
    ImageFloatBox hp;
    ImageFloatBox attack;
    ImageFloatBox defense;
    ImageFloatBox spatk;
    ImageFloatBox spdef;
    ImageFloatBox speed;
    ImageFloatBox item;
};
const Places& places(bool emerald){
    static const Places EMERALD{
        {41, 129, 22, 15}, {64, 129, 9, 15}, {194, 33, 39, 15}, {87, 112, 146, 17},
        {131, 57, 45, 15}, {150, 73, 26, 15}, {150, 89, 26, 15},
        {216, 57, 22, 15}, {216, 73, 22, 15}, {216, 89, 22, 15},
        {83, 32, 76, 16},
    };
    static const Places RUBY_SAPPHIRE{
        {33, 128, 22, 15}, {55, 128, 10, 15}, {192, 32, 40, 15}, {87, 112, 146, 16},
        {125, 56, 52, 15}, {129, 72, 48, 15}, {129, 88, 48, 15},
        {214, 56, 22, 15}, {214, 72, 22, 15}, {214, 88, 22, 15},
        {87, 32, 72, 16},
    };
    return emerald ? EMERALD : RUBY_SAPPHIRE;
}

}   //  namespace



std::vector<std::string> read_gba_numbers(
    const ImageViewRGB32& screen, const ImageFloatBox& area, bool emerald_digits, bool light
){
    const GbaView view(screen);
    if (!view.usable()){
        return {};
    }
    //  One pixel more on each side: the box of the game is not always exactly right.
    LightGrid grid(
        view, area.x - 1, area.y - 1, static_cast<int>(area.width) + 2, static_cast<int>(area.height) + 2
    );
    if (light){
        grid.hide_dark_shadow();
    }
    const DigitShapes& shapes = emerald_digits ? EMERALD_DIGITS : RUBY_SAPPHIRE_DIGITS;

    //  All digits stand on one line: the height at which they fit best.
    std::vector<FoundDigit> best;
    double best_score = 0;
    for (int top = 0; top + 2 * shapes.height <= grid.height(); top++){
        const std::vector<FoundDigit> digits = find_digits(grid, shapes, top, light);
        double score = 0;
        for (const FoundDigit& digit : digits){
            score += digit.score - MIN_SCORE / 2;
        }
        if (score > best_score){
            best_score = score;
            best = digits;
        }
    }

    std::vector<std::string> ret;
    double last = -100;
    for (const FoundDigit& digit : best){
        if (digit.x - last > 7.1){
            ret.emplace_back();
        }
        ret.back() += static_cast<char>('0' + digit.digit);
        last = digit.x;
    }
    return ret;
}

static std::string fold(const std::string& text){
    std::string ret;
    for (char c : text){
        if (c >= 'A' && c <= 'Z'){
            c = static_cast<char>(c - 'A' + 'a');
        }
        if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')){
            ret += c;
        }
    }
    return ret;
}
double text_likeness(const std::string& a, const std::string& b){
    const std::string x = fold(a);
    const std::string y = fold(b);
    if (x.empty() || y.empty()){
        return 0;
    }
    std::vector<size_t> row(y.size() + 1);
    for (size_t c = 0; c <= y.size(); c++){
        row[c] = c;
    }
    for (size_t r = 1; r <= x.size(); r++){
        size_t corner = row[0];
        row[0] = r;
        for (size_t c = 1; c <= y.size(); c++){
            const size_t above = row[c];
            row[c] = std::min({above + 1, row[c - 1] + 1, corner + (x[r - 1] == y[c - 1] ? 0 : 1)});
            corner = above;
        }
    }
    return 1 - static_cast<double>(row[y.size()]) / static_cast<double>(std::max(x.size(), y.size()));
}


void StatsReader::make_overlays(VideoOverlaySet& items, int page) const{
    const Places& at = places(m_emerald);
    auto add = [&](const ImageFloatBox& area){
        items.add(COLOR_RED, GameSettings::instance().GAME_BOX.inner_to_outer(
            ImageFloatBox(area.x / 240, area.y / 160, area.width / 240, area.height / 160)
        ));
    };
    add(at.level);
    add(at.gender);
    if (page == 0){
        add(at.trainer_id);
        add(at.nature);
    }
    if (page == 1){
        for (const ImageFloatBox& area : {at.hp, at.attack, at.defense, at.spatk, at.spdef, at.speed, at.item}){
            add(area);
        }
    }
}

int StatsReader::page(const ImageViewRGB32& screen) const{
    const GbaView view(screen);
    if (!view.usable()){
        return -1;
    }
    //  The four dots at the top: the one of this page is white, the others are dark.
    int ret = -1;
    for (int c = 0; c < 4; c++){
        const GbaView::Rgb dot = view.pixel(94 + 16 * c, 7);
        if (dot.light() > 200 && dot.r > 180 && dot.g > 180 && dot.b > 180){
            if (ret >= 0){
                return -1;
            }
            ret = c;
        }else if (dot.light() > 150){
            return -1;
        }
    }
    //  The bar behind them, to the right: light yellow in Ruby and Sapphire, light purple in Emerald.
    const GbaView::Rgb bar = view.pixel(155, 6);
    if (ret < 0 || bar.light() < 180 || std::abs(bar.g - bar.b) < 12){
        return -1;
    }
    return ret;
}

uint8_t StatsReader::read_level(const ImageViewRGB32& screen) const{
    const std::vector<std::string> numbers = read_gba_numbers(screen, places(m_emerald).level, m_emerald, true);
    if (numbers.size() != 1 || numbers[0].size() > 3){
        return 0;
    }
    const int level = std::stoi(numbers[0]);
    return level < 1 || level > 100 ? 0 : static_cast<uint8_t>(level);
}

//  The symbol is light blue or light red, on something that is neither.
static AdvGender gender_by_color(const ImageViewRGB32& screen, const ImageFloatBox& area, int min_pixels){
    const GbaView view(screen);
    if (!view.usable()){
        return AdvGender::Any;
    }
    int blue = 0;
    int red = 0;
    for (int y = 0; y < static_cast<int>(area.height); y++){
        for (int x = 0; x < static_cast<int>(area.width); x++){
            const GbaView::Rgb color = view.pixel(area.x + x, area.y + y);
            blue += color.b - color.r > 90;
            red += color.r - color.b > 60 && color.r - color.g > 40;
        }
    }
    if (blue >= min_pixels && red * 2 < min_pixels){
        return AdvGender::Male;
    }
    if (red >= min_pixels && blue * 2 < min_pixels){
        return AdvGender::Female;
    }
    return AdvGender::Any;
}
AdvGender StatsReader::read_gender(const ImageViewRGB32& screen) const{
    return gender_by_color(screen, places(m_emerald).gender, 8);
}
AdvGender read_foe_gender(const ImageViewRGB32& screen){
    return gender_by_color(screen, {19, 18, 60, 13}, 6);
}

std::optional<uint16_t> StatsReader::read_trainer_id(const ImageViewRGB32& screen) const{
    const std::vector<std::string> numbers = read_gba_numbers(screen, places(m_emerald).trainer_id, m_emerald, true);
    if (numbers.size() != 1 || numbers[0].size() != 5){
        return std::nullopt;
    }
    const int id = std::stoi(numbers[0]);
    if (id > 65535){
        return std::nullopt;
    }
    return static_cast<uint16_t>(id);
}

AdvNature StatsReader::read_nature(Logger& logger, Language language, const ImageViewRGB32& screen) const{
    const GbaView view(screen);
    if (!view.usable()){
        return AdvNature::Any;
    }
    static const NatureReader READER("PokemonFRLG/NatureCheckerOCR.json");
    const ImageRGB32 letters = view.letters(places(m_emerald).nature);
    const OCR::StringMatchResult result = READER.read_substring(logger, language, letters, OCR::BLACK_TEXT_FILTERS());
    if (result.results.empty()){
        logger.log("Unable to read the nature.", COLOR_RED);
        return AdvNature::Any;
    }
    return string_to_nature(result.results.begin()->second.token);
}

std::optional<StatReads> StatsReader::read_stats(const ImageViewRGB32& screen) const{
    const Places& at = places(m_emerald);
    //  "20/ 20": the last one is the most it can have.
    const std::vector<std::string> hp = read_gba_numbers(screen, at.hp, m_emerald, false);
    if (hp.size() != 2 || hp[1].size() > 3 || std::stoi(hp[1]) < 10){
        return std::nullopt;
    }
    StatReads ret;
    ret.hp = static_cast<int16_t>(std::stoi(hp[1]));
    const std::pair<const ImageFloatBox*, int16_t*> OTHERS[] = {
        {&at.attack, &ret.attack}, {&at.defense, &ret.defense},
        {&at.spatk, &ret.spatk}, {&at.spdef, &ret.spdef}, {&at.speed, &ret.speed},
    };
    for (const auto& item : OTHERS){
        const std::vector<std::string> number = read_gba_numbers(screen, *item.first, m_emerald, false);
        if (number.size() != 1 || number[0].size() > 3 || std::stoi(number[0]) < 4){
            return std::nullopt;
        }
        *item.second = static_cast<int16_t>(std::stoi(number[0]));
    }
    return ret;
}

int StatsReader::read_item(Logger& logger, const ImageViewRGB32& screen, const std::vector<std::string>& names) const{
    const GbaView view(screen);
    if (!view.usable()){
        return -1;
    }
    const std::string text = OCR::ocr_read(
        Language::English, view.letters(places(m_emerald).item), OCR::PageSegMode::SINGLE_LINE
    );
    int ret = -1;
    double best = 0.6;
    for (size_t c = 0; c < names.size(); c++){
        const double likeness = text_likeness(text, names[c]);
        if (likeness > best){
            best = likeness;
            ret = static_cast<int>(c);
        }
    }
    logger.log(
        "Item: read \"" + text + "\"" + (ret < 0 ? std::string(", which is none of the expected ones.") : " = " + names[static_cast<size_t>(ret)])
    );
    return ret;
}


////////////////////////////////////////////////////////////////////////////////////////////
//  Tests

namespace{

//  A number the way the games draw it: a shadow of one pixel to the right and below, which touches the next digit.
class Test_GbaNumbers : public UnitTest{
public:
    Test_GbaNumbers()
        : UnitTest("PokemonRSE::StatsReader - numbers with a shadow")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        const std::string NUMBERS[] = {"43004", "60789", "12345", "11111", "40000", "00206", "50", "100", "7"};
        const ImageFloatBox area{40, 30, 40, 15};
        for (size_t width : {960, 1280, 1920}){
            for (bool emerald : {true, false}){
                for (bool light : {true, false}){
                    for (const std::string& number : NUMBERS){
                        const ImageRGB32 screen = draw(width, emerald, light, number);
                        const std::vector<std::string> read = read_gba_numbers(screen, area, emerald, light);
                        if (read.size() != 1 || read[0] != number){
                            return "Read " + (read.empty() ? std::string("nothing") : read[0]) + " in place of " + number +
                                (emerald ? ", Emerald" : ", Ruby") + (light ? ", light, " : ", dark, ") + std::to_string(width);
                        }
                    }
                }
            }
        }
        return true;
    }

private:
    static ImageRGB32 draw(size_t width, bool emerald, bool light, const std::string& number){
        const uint32_t ink = light ? 0xffffffff : 0xff4a4a4a;
        const uint32_t shadow = light ? 0xff636363 : 0xffd6d6ce;
        const uint32_t window = light ? 0xff84bd94 : 0xfffffbf7;
        const DigitShapes& shapes = emerald ? EMERALD_DIGITS : RUBY_SAPPHIRE_DIGITS;
        std::vector<uint32_t> gba(240 * 160, window);
        for (uint32_t color : {shadow, ink}){
            const size_t away = color == shadow ? 1 : 0;
            for (size_t c = 0; c < number.size(); c++){
                for (size_t y = 0; y < static_cast<size_t>(shapes.height); y++){
                    for (size_t x = 0; x < static_cast<size_t>(DIGIT_WIDTH); x++){
                        if ((shapes.rows[number[c] - '0'][y] >> (DIGIT_WIDTH - 1 - x)) & 1){
                            gba[(33 + y + away) * 240 + 43 + 6 * c + x + away] = color;
                        }
                    }
                }
            }
        }
        ImageRGB32 screen(width, width * 9 / 16);
        screen.fill(0xff000000);
        const ImageFloatBox& box = GameSettings::instance().GAME_BOX;
        const double left = box.x * static_cast<double>(screen.width());
        const double top = box.y * static_cast<double>(screen.height());
        const double game_width = box.width * static_cast<double>(screen.width());
        const double game_height = box.height * static_cast<double>(screen.height());
        for (size_t y = 0; y < screen.height(); y++){
            for (size_t x = 0; x < screen.width(); x++){
                const double gx = (static_cast<double>(x) + 0.5 - left) * 240 / game_width;
                const double gy = (static_cast<double>(y) + 0.5 - top) * 160 / game_height;
                if (gx >= 0 && gy >= 0 && gx < 240 && gy < 160){
                    screen.pixel(x, y) = gba[static_cast<size_t>(gy) * 240 + static_cast<size_t>(gx)];
                }
            }
        }
        return screen;
    }
};

}   //  namespace

void add_tests_StatsReader(UnitTestDatabase& database){
    database.add<Test_GbaNumbers>();
}


}
}
}
