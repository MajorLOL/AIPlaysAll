/*  PokemonLZA - Survey reader
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 */

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstddef>
#include <format>
#include <iterator>
#include <limits>
#include <string_view>
#include <utility>
#include "Common/Cpp/Color.h"
#include "Common/Cpp/Logging/AbstractLogger.h"
#include "PokemonLZA_SurveyReader.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{


namespace{

//  All places are in pixels of a 1080p screen.
struct Box{
    double left;
    double top;
    double right;
    double bottom;
};

//
//  The shapes of the digits
//

constexpr size_t SHAPE_ROWS = 14;
constexpr size_t SHAPE_COLUMNS = 10;
constexpr std::string_view SYMBOLS = "0123456789/";

//  How white each cell is, 0 to f, row by row. A digit is 13 rows high and its center of
//  gravity is the middle. Averages of the digits on the dial, in the panel and on the
//  screen of a new donut.
constexpr std::string_view SHAPES[] = {
    "001477410002aeeeda2018eebbee812deb22bfc23ee8008ed33ee7008ed43ee7008ee4"
    "3ee7008ee43ee7008ee43ee8008ed32deb22bfc218eebcee8102aeeeda200015774100",
    "000001000000149a6000007dfea00002efeea00002dbdea0000153cea0000002cfa000"
    "0002cea0000002cea0000002cea0000002cea0000002cea0000002cea0000001bd9000",
    "0038aa720005deeeeb201cfd8aee702ac612cfa1012102cfa1000018ee6000006eea20"
    "0004dfc300003cfd500002bfd610001aefa433203effeddd913deeeeeea10222222210",
    "015887300019eeeec5006eebaeec204a9218ee30001008ed3000036dfa100009efe500"
    "0008defb20000128ee50122004ee807cb428ee606efdcefc3017ceedb4000135652000",
    "0001bec1000005ee8000001bfd2000004ee9000000afe3000003eea3aa3009fe44ee50"
    "2deb14ee506fecabeec46feeffeee749999beeb4000004ee5000000267200000000000",
    "02444444201aeeeeeea11afedddd911afa3222101af91110001afcbba6101affeefe60"
    "1aed88dfc1034301afe20000019fe2058712bfd219eeaaefa104ceffec400037997300",
    "00008ee4000002eea0000009ed3000004ee9000000aed7410004eeddec300aedccddb1"
    "2deb219de33ee7005ee52dea119ee309eebbddb102beddeb3000147751000000000000",
    "000000000001122211102bcccccc913dffffffc23dfa68efb12cd505ee7002211afd30"
    "00003df91000007fe5000002bfc2000005ee8000001afd3000003dfa1000007fe50000",
    "002587520002aeeeda2008eebbee811cfb32bec11cfb22aec219eeaaee9104deeffd40"
    "18feccee813dea22aed34ee7007ee43dea22aed41aeedceea103adeeda300014764100",
    "0000000000002566410003adeed9301aeebcee914de923bfd25ee5008ee34df923bfd2"
    "2bfeccefa104beeffe5000248efa1000018ed4000003de91000019fd3000004ce81000",
    "0000026620000006dc2000001af91000003de50000006ed3000001ae91000003de6000"
    "0006ed30000019fa1000003ce60000006ed3000001afa1000003ce6000000255200000",
};
static_assert(std::size(SHAPES) == SYMBOLS.size());

using Shape = std::array<double, SHAPE_ROWS * SHAPE_COLUMNS>;

//  One time as soft as the cells next to it make it.
Shape softened(const Shape& shape){
    constexpr int WEIGHTS[] = {1, 2, 1};
    Shape soft{};
    for (size_t row = 0; row < SHAPE_ROWS; row++){
        for (size_t column = 0; column < SHAPE_COLUMNS; column++){
            for (size_t y = 0; y < 3; y++){
                for (size_t x = 0; x < 3; x++){
                    if (row + y < 1 || row + y > SHAPE_ROWS || column + x < 1 || column + x > SHAPE_COLUMNS){
                        continue;
                    }
                    soft[row * SHAPE_COLUMNS + column] +=
                        shape[(row + y - 1) * SHAPE_COLUMNS + column + x - 1] * WEIGHTS[y] * WEIGHTS[x] / 16;
                }
            }
        }
    }
    return soft;
}

struct KnownShape{
    char symbol;
    Shape sharp;
    //  As on the colored part of the bar: video has the colors at half the size.
    Shape soft;
};

const std::array<KnownShape, SYMBOLS.size()>& known_shapes(){
    static const std::array<KnownShape, SYMBOLS.size()> KNOWN = []{
        std::array<KnownShape, SYMBOLS.size()> table{};
        for (size_t c = 0; c < table.size(); c++){
            table[c].symbol = SYMBOLS[c];
            for (size_t i = 0; i < table[c].sharp.size(); i++){
                const char cell = SHAPES[c][i];
                table[c].sharp[i] = (cell <= '9' ? cell - '0' : cell - 'a' + 10) / 15.0;
            }
            table[c].soft = softened(table[c].sharp);
        }
        return table;
    }();
    return KNOWN;
}

//  0 = the same, 1 = nothing in common.
double difference(const Shape& x, const Shape& y){
    double apart = 0;
    double both = 0;
    for (size_t i = 0; i < x.size(); i++){
        apart += std::abs(x[i] - y[i]);
        both += x[i] + y[i];
    }
    return both <= 0 ? 1 : apart / both;
}

//  How far a digit may be from its shape, also as a part of how far it is from the next one.
struct Limits{
    double most;
    double most_of_next;
};
//  Digits on real screens are within 0.09 and 0.57.
constexpr Limits SURE{0.13, 0.7};
//  For a number that is checked in other ways too.
constexpr Limits LIKELY{0.18, 0.88};
//  For a number that stands there twice.
constexpr Limits SAME_TWICE{0.22, 0.8};

//  0: none of them.
char recognize(const Shape& shape, const Limits& limits){
    double best = std::numeric_limits<double>::max();
    double next = std::numeric_limits<double>::max();
    char symbol = 0;
    for (const KnownShape& known : known_shapes()){
        const double apart = std::min(difference(shape, known.sharp), difference(shape, known.soft));
        if (apart < best){
            next = best;
            best = apart;
            symbol = known.symbol;
        }else{
            next = std::min(next, apart);
        }
    }
    return best <= limits.most && best <= limits.most_of_next * next ? symbol : (char)0;
}


//
//  A line of white text
//

struct Glyph{
    Box box;
    //  A digit or '/'. 0: something else, like a comma or a letter.
    char symbol;

    double height() const{
        return box.bottom - box.top;
    }
    bool is_digit() const{
        return symbol >= '0' && symbol <= '9';
    }
};

enum class Light{
    WHITE,      //  The weakest channel: only white is bright.
    ANY_COLOR,  //  The strongest channel.
    GRAY,       //  As the eye sees it. Video has this at the full size, unlike the colors.
};

struct LineOptions{
    Box box;
    double digit_height = 0;
    //  How far above and below the box there is no text: what stands there is taken for what is
    //  behind the text. 0: the text is on one dark plane.
    double beside = 0;
    Light light = Light::WHITE;
    Limits limits = SURE;
    //  From 0, what is behind the text, to 1, white: glyphs are apart where it is less.
    double edge = 0.5;
    //  Of 255, between the text and what is behind it.
    int least_contrast = 50;
    //  Not all of the text is equally bright: each glyph is compared as if it were white.
    bool uneven = false;
    //  What is behind the text changes evenly from above it to below it.
    bool smooth = false;
};

struct TextLine{
    double digit_height = 0;
    //  Of the digits. Set by keep_row().
    double top = 0;
    //  From left to right.
    std::vector<Glyph> glyphs;
    //  The middles of the columns that are too bright to see white text in.
    std::vector<double> blind;
};

int light_of(uint32_t pixel, Light light){
    const Color color(pixel);
    const int red = color.red();
    const int green = color.green();
    const int blue = color.blue();
    switch (light){
    case Light::WHITE:
        return std::min({red, green, blue});
    case Light::ANY_COLOR:
        return std::max({red, green, blue});
    case Light::GRAY:
        return (299 * red + 587 * green + 114 * blue) / 1000;
    }
    return 0;
}

//  The value that `share` of the values are below.
int quantile(std::vector<int> values, double share){
    if (values.empty()){
        return 0;
    }
    const auto at = values.begin() + (ptrdiff_t)(share * (double)(values.size() - 1));
    std::nth_element(values.begin(), at, values.end());
    return *at;
}

bool is_usable(const ImageViewRGB32& screen){
    return screen.width() >= 1280 && screen.height() >= 720 && screen.width() * 9 <= screen.height() * 16 + 16;
}

double scale_of(const ImageViewRGB32& screen){
    return (double)screen.width() / 1920;
}

class TextReader{
public:
    TextReader(const ImageViewRGB32& screen, const LineOptions& options)
        : m_limits(options.limits)
        , m_edge(options.edge)
        , m_uneven(options.uneven)
        , m_scale(scale_of(screen))
        , m_left((size_t)std::lround(options.box.left * m_scale))
        , m_top((size_t)std::lround(options.box.top * m_scale))
        , m_width((size_t)std::lround(options.box.right * m_scale) - m_left)
        , m_height((size_t)std::lround(options.box.bottom * m_scale) - m_top)
        , m_white(m_width * m_height)
    {
        m_line.digit_height = options.digit_height;

        const auto at = [&](size_t x, size_t y){
            return light_of(screen.pixel(x, y), options.light);
        };
        std::vector<int> levels;
        levels.reserve(m_width * m_height);
        for (size_t y = 0; y < m_height; y++){
            for (size_t x = 0; x < m_width; x++){
                levels.emplace_back(at(m_left + x, m_top + y));
            }
        }
        //  White is less than 255 on some capture cards.
        const int white = quantile(levels, 0.97);
        const int plane = quantile(levels, 0.5);

        const size_t rows = (size_t)std::lround(options.beside * m_scale);
        for (size_t x = 0; x < m_width; x++){
            int behind = plane;
            int behind_top = plane;
            int behind_bottom = plane;
            if (rows > 0){
                std::vector<int> above;
                std::vector<int> below;
                for (size_t c = 0; c < rows; c++){
                    above.emplace_back(at(m_left + x, m_top - 1 - c));
                    below.emplace_back(at(m_left + x, m_top + m_height + c));
                }
                behind_top = quantile(std::move(above), 0.5);
                behind_bottom = quantile(std::move(below), 0.5);
                behind = std::max(behind_top, behind_bottom);
                if (!options.smooth){
                    behind_top = behind;
                    behind_bottom = behind;
                }
            }
            if (white - behind < options.least_contrast){
                m_line.blind.emplace_back(((double)(m_left + x) + 0.5) / m_scale);
                continue;
            }
            for (size_t y = 0; y < m_height; y++){
                const double dark = behind_top + (behind_bottom - behind_top) * ((double)y + 0.5) / (double)m_height;
                m_white[y * m_width + x] = std::clamp((levels[y * m_width + x] - dark) / (white - dark), 0.0, 1.0);
            }
        }
        find_glyphs();
    }

    const TextLine& line() const{
        return m_line;
    }

private:
    void find_glyphs(){
        std::vector<bool> seen(m_white.size());
        std::vector<size_t> glyph;
        for (size_t x = 0; x < m_width; x++){
            for (size_t y = 0; y < m_height; y++){
                if (seen[y * m_width + x] || m_white[y * m_width + x] < m_edge){
                    continue;
                }
                glyph.assign(1, y * m_width + x);
                seen[glyph[0]] = true;
                for (size_t c = 0; c < glyph.size(); c++){
                    const size_t column = glyph[c] % m_width;
                    const size_t row = glyph[c] / m_width;
                    const auto look = [&](size_t next){
                        if (!seen[next] && m_white[next] >= m_edge){
                            seen[next] = true;
                            glyph.emplace_back(next);
                        }
                    };
                    if (column > 0) look(glyph[c] - 1);
                    if (column + 1 < m_width) look(glyph[c] + 1);
                    if (row > 0) look(glyph[c] - m_width);
                    if (row + 1 < m_height) look(glyph[c] + m_width);
                }
                add_glyph(glyph);
            }
        }
        std::sort(m_line.glyphs.begin(), m_line.glyphs.end(), [](const Glyph& a, const Glyph& b){
            return a.box.left < b.box.left;
        });
    }

    void add_glyph(const std::vector<size_t>& glyph){
        size_t min_x = m_width, min_y = m_height, max_x = 0, max_y = 0;
        for (size_t place : glyph){
            min_x = std::min(min_x, place % m_width);
            max_x = std::max(max_x, place % m_width + 1);
            min_y = std::min(min_y, place / m_width);
            max_y = std::max(max_y, place / m_width + 1);
        }
        Glyph result{
            {
                (double)(m_left + min_x) / m_scale, (double)(m_top + min_y) / m_scale,
                (double)(m_left + max_x) / m_scale, (double)(m_top + max_y) / m_scale,
            },
            0
        };
        const double height = result.height() / m_line.digit_height;
        const double width = (result.box.right - result.box.left) / m_line.digit_height;
        if (height > 0.85 && height < 1.2 && width < 1){
            result.symbol = recognize(shape_of(glyph), m_limits);
        }
        m_line.glyphs.emplace_back(result);
    }

    //  The pixels of the glyph and the soft ones next to them.
    Shape shape_of(const std::vector<size_t>& glyph) const{
        std::vector<size_t> pixels;
        for (size_t place : glyph){
            const size_t column = place % m_width;
            const size_t row = place / m_width;
            for (size_t y = row - std::min<size_t>(row, 1); y < std::min(row + 2, m_height); y++){
                for (size_t x = column - std::min<size_t>(column, 1); x < std::min(column + 2, m_width); x++){
                    pixels.emplace_back(y * m_width + x);
                }
            }
        }
        std::sort(pixels.begin(), pixels.end());
        pixels.erase(std::unique(pixels.begin(), pixels.end()), pixels.end());

        double white = 1;
        if (m_uneven){
            std::vector<double> levels;
            for (size_t place : glyph){
                levels.emplace_back(m_white[place]);
            }
            const auto at = levels.begin() + (ptrdiff_t)(levels.size() * 3 / 4);
            std::nth_element(levels.begin(), at, levels.end());
            white = *at;
        }

        double sum = 0;
        double sum_x = 0;
        double sum_y = 0;
        for (size_t place : pixels){
            sum += m_white[place];
            sum_x += m_white[place] * ((double)(place % m_width) + 0.5);
            sum_y += m_white[place] * ((double)(place / m_width) + 0.5);
        }

        const double cell = m_line.digit_height * m_scale / (SHAPE_ROWS - 1);
        const double left = sum_x / sum - cell * SHAPE_COLUMNS / 2;
        const double top = sum_y / sum - cell * SHAPE_ROWS / 2;
        //  How much of the cell lies over the pixel, along one side.
        const auto part = [cell](double start, size_t index, size_t pixel){
            const double from = std::max(start + cell * (double)index, (double)pixel);
            const double to = std::min(start + cell * (double)(index + 1), (double)pixel + 1);
            return std::max(to - from, 0.0) / cell;
        };
        Shape shape{};
        for (size_t place : pixels){
            for (size_t row = 0; row < SHAPE_ROWS; row++){
                const double high = part(top, row, place / m_width);
                if (high <= 0){
                    continue;
                }
                for (size_t column = 0; column < SHAPE_COLUMNS; column++){
                    shape[row * SHAPE_COLUMNS + column] +=
                        std::min(m_white[place] / white, 1.0) * high * part(left, column, place % m_width);
                }
            }
        }
        return shape;
    }

private:
    const Limits m_limits;
    const double m_edge;
    const bool m_uneven;
    const double m_scale;
    const size_t m_left;
    const size_t m_top;
    const size_t m_width;
    const size_t m_height;
    //  0 = what is behind the text, 1 = text.
    std::vector<double> m_white;
    TextLine m_line;
};


//
//  Numbers
//

bool is_comma(const TextLine& line, const Glyph& glyph){
    return glyph.symbol == 0 &&
        glyph.height() < 0.5 * line.digit_height &&
        glyph.box.right - glyph.box.left < 0.4 * line.digit_height &&
        glyph.box.top > line.top + 0.6 * line.digit_height &&
        glyph.box.top < line.top + line.digit_height;
}

//  Leaves only the row with its digits at this height: no specks, and nothing above and below it.
void keep_row(TextLine& line, double top){
    line.top = top;
    std::erase_if(line.glyphs, [&](const Glyph& glyph){
        if (glyph.symbol != 0){
            return std::abs(glyph.box.top - top) > 0.15 * line.digit_height;
        }
        const double inside = std::min(glyph.box.bottom, top + line.digit_height) - std::max(glyph.box.top, top);
        return inside < 0.25 * line.digit_height && !is_comma(line, glyph);
    });
}

//  Between two digits of one number, in digit heights; also with a comma or a space between them.
constexpr double MOST_GAP = 0.85;

struct Number{
    int value;
    double left;
    double right;
};

//  The number that begins at glyph `at`, which then is the first glyph after it.
//  "1,200", "1.200", "1 200" and "1200" are the same.
std::optional<Number> take_number(const TextLine& line, size_t& at){
    std::string digits;
    //  How many digits stand before each comma.
    std::vector<size_t> commas;
    Number number{};
    for (; at < line.glyphs.size(); at++){
        const Glyph& glyph = line.glyphs[at];
        if (!glyph.is_digit()){
            //  A comma belongs to the number only with a digit behind it.
            if (!is_comma(line, glyph) || at + 1 == line.glyphs.size() || !line.glyphs[at + 1].is_digit()){
                break;
            }
            commas.emplace_back(digits.size());
            continue;
        }
        if (digits.empty()){
            number.left = glyph.box.left;
        }else if (glyph.box.left - number.right > MOST_GAP * line.digit_height){
            break;
        }
        digits += glyph.symbol;
        number.right = glyph.box.right;
    }
    if (digits.empty() || digits.size() > 7 || (digits.size() > 1 && digits[0] == '0')){
        return std::nullopt;
    }
    for (size_t c = 0; c < commas.size(); c++){
        if (digits.size() - commas[c] != 3 * (commas.size() - c)){
            return std::nullopt;
        }
    }
    if (!commas.empty() && commas[0] > 3){
        return std::nullopt;
    }
    for (char digit : digits){
        number.value = number.value * 10 + (digit - '0');
    }
    return number;
}

//  There can be a digit that was not seen right before or in this part of the row: something covers
//  it, it is too bright behind it, or its comma is left.
bool is_disturbed(const TextLine& line, double left, double right){
    for (double x : line.blind){
        if (x > left - 1.3 * line.digit_height && x < right){
            return true;
        }
    }
    for (const Glyph& glyph : line.glyphs){
        if (glyph.symbol != 0 || glyph.box.left >= right || glyph.box.right <= left - MOST_GAP * line.digit_height){
            continue;
        }
        if (glyph.box.left < left || !is_comma(line, glyph)){
            return true;
        }
    }
    return false;
}

struct Fraction{
    Number have;
    Number need;
};

//  The row holds "have/need", and nothing else that could be a digit. It stands with its middle there:
//  else a digit is missing.
std::optional<Fraction> read_fraction(const TextLine& line, double middle){
    size_t at = 0;
    while (at < line.glyphs.size() && line.glyphs[at].symbol == 0){
        at++;
    }
    const std::optional<Number> have = take_number(line, at);
    if (!have || at == line.glyphs.size() || line.glyphs[at].symbol != '/'){
        return std::nullopt;
    }
    at++;
    const std::optional<Number> need = take_number(line, at);
    if (!need || need->value == 0){
        return std::nullopt;
    }
    for (; at < line.glyphs.size(); at++){
        if (line.glyphs[at].symbol != 0){
            return std::nullopt;
        }
    }
    if (std::abs((have->left + need->right) / 2 - middle) > 4){
        return std::nullopt;
    }
    //  One at each end would leave it in the middle.
    const double digit = MOST_GAP * line.digit_height;
    for (const Glyph& glyph : line.glyphs){
        if (glyph.symbol == 0 && !is_comma(line, glyph) &&
            glyph.box.right > have->left - digit && glyph.box.left < need->right + digit
        ){
            return std::nullopt;
        }
    }
    bool blind_before = false;
    bool blind_behind = false;
    for (double x : line.blind){
        if (x > have->left && x < need->right){
            return std::nullopt;
        }
        blind_before |= x <= have->left && x > have->left - digit;
        blind_behind |= x >= need->right && x < need->right + digit;
    }
    if (blind_before && blind_behind && have->value != need->value){
        return std::nullopt;
    }
    return Fraction{*have, *need};
}


//
//  The bar
//

//  The digits of the panel.
constexpr double DIGIT_HEIGHT = 20.7;

//  A task gives 500 to 12,000 points, such as 900 or 1,875. A survey needs 7,000 to 100,000.
constexpr int POINTS_STEP = 5;
constexpr int NEED_STEP = 1000;

//  Soft digits that touch come apart at the second edge.
constexpr double EDGES[] = {0.5, 0.7};

TextLine read_line(const ImageViewRGB32& screen, const LineOptions& options, double top){
    TextLine line = TextReader(screen, options).line();
    keep_row(line, top);
    return line;
}

std::optional<Fraction> read_fraction(
    const ImageViewRGB32& screen, LineOptions options, double top, double middle
){
    options.digit_height = DIGIT_HEIGHT;
    options.beside = 3;
    for (double edge : EDGES){
        options.edge = edge;
        const std::optional<Fraction> fraction = read_fraction(read_line(screen, options, top), middle);
        if (fraction){
            return fraction;
        }
    }
    return std::nullopt;
}

//  The colored picture of a memory card before the bar, with a magnifying glass and a stripe in gray.
//  Returns how bright it is, 0 to 255, or nullopt: it does not show.
std::optional<double> read_bar_icon(const ImageViewRGB32& screen){
    const double scale = scale_of(screen);
    double color = 0;
    const auto brightness = [&](const Box& box){
        double sum = 0;
        double weakest = 0;
        size_t count = 0;
        for (size_t y = (size_t)std::lround(box.top * scale); y < (size_t)std::lround(box.bottom * scale); y++){
            for (size_t x = (size_t)std::lround(box.left * scale); x < (size_t)std::lround(box.right * scale); x++){
                sum += light_of(screen.pixel(x, y), Light::ANY_COLOR);
                weakest += light_of(screen.pixel(x, y), Light::WHITE);
                count++;
            }
        }
        color = std::max(color, (sum - weakest) / (double)count);
        return sum / (double)count;
    };
    const double card[] = {
        brightness({1508, 100, 1511, 130}),
        brightness({1513, 121, 1527, 123}),
        brightness({1510, 98, 1525, 101}),
    };
    const double gray[] = {
        brightness({1513, 125.5, 1528, 128}),
        brightness({1511.5, 105, 1513.5, 112}),
    };
    const double card_mean = (card[0] + card[1] + card[2]) / 3;
    //  In a soft picture the two run into each other.
    return std::min({card[0], card[1], card[2]}) > 150 && color > 25 &&
        std::max(gray[0], gray[1]) < 0.95 * std::min({card[0], card[1], card[2]}) &&
        (gray[0] + gray[1]) / 2 < 0.8 * card_mean
        ? std::optional<double>(card_mean) : std::nullopt;
}

//  The color of the bar depends on the place only, 0 to 1 from its left end to its right end. A flash in
//  one color over the dark part does not have all of them.
bool is_bar_color(double place, double red, double green, double blue){
    struct Range{
        double least;
        double most;
    };
    //  In equal steps: how much more red and blue than green there is, of the strongest one.
    constexpr Range RED[] = {{-0.65, 0.25}, {-0.75, 0.0}, {-0.55, 0.15}, {-0.1, 0.45}, {0.0, 0.55}};
    constexpr Range BLUE[] = {{-0.6, 0.05}, {-0.45, 0.1}, {-0.15, 0.35}, {0.06, 0.55}, {0.06, 0.6}};
    const double at = std::clamp(place, 0.0, 1.0) * (double)(std::size(RED) - 1);
    const size_t index = std::min((size_t)at, std::size(RED) - 2);
    const double part = at - (double)index;
    const double most = std::max({red, green, blue, 1.0});
    const auto fits = [&](const Range& x, const Range& y, double color){
        const double more = (color - green) / most;
        return more >= x.least + (y.least - x.least) * part && more <= x.most + (y.most - x.most) * part;
    };
    return fits(RED[index], RED[index + 1], red) && fits(BLUE[index], BLUE[index + 1], blue);
}

//  The bar is colored from the left up to some place, from yellow over green and light blue to pink,
//  and dark from there; near its right end it has a light of its own, and what is behind it shows.
//  `bright`: as bright as the icon. nullopt: something else shows there.
std::optional<double> read_colored_share(const ImageViewRGB32& screen, double bright){
    constexpr double LEFT = 1549;
    constexpr double RIGHT = 1887;
    //  The first columns are soft.
    constexpr double FIRST = 1551;
    constexpr double LIGHT_END = 1840;
    const double scale = scale_of(screen);
    const size_t begin = (size_t)std::lround(FIRST * scale);
    const size_t end = (size_t)std::lround(RIGHT * scale);
    const size_t light_end = (size_t)std::lround(LIGHT_END * scale);

    //  Above and below the numbers.
    const auto length = [&](double top, double bottom) -> std::optional<double>{
        const size_t first = (size_t)std::lround(top * scale);
        const size_t last = std::max((size_t)std::lround(bottom * scale), first + 1);
        std::vector<bool> colored;
        //  Too bright for the dark part.
        std::vector<bool> light;
        std::vector<bool> light_at_end;
        for (size_t x = begin; x < end; x++){
            double red = 0;
            double green = 0;
            double blue = 0;
            for (size_t y = first; y < last; y++){
                const Color color(screen.pixel(x, y));
                red += color.red();
                green += color.green();
                blue += color.blue();
            }
            const double rows = (double)(last - first);
            const double most = std::max({red, green, blue}) / rows;
            const double least = std::min({red, green, blue}) / rows;
            const bool at_end = x >= light_end;
            const double place = ((double)x + 0.5 - LEFT * scale) / ((RIGHT - LEFT) * scale);
            const bool is_colored = most > 0.75 * bright && most - least > 0.08 * bright &&
                is_bar_color(place, red / rows, green / rows, blue / rows);
            colored.emplace_back(is_colored);
            light.emplace_back(at_end ? is_colored : most > 0.68 * bright);
            light_at_end.emplace_back(at_end && most > 0.68 * bright);
        }
        //  The length that fits most columns.
        size_t wrong = (size_t)std::count(light.begin(), light.end(), true);
        size_t least_wrong = wrong;
        size_t best = 0;
        for (size_t c = 0; c < colored.size(); c++){
            if (!colored[c]){
                wrong++;
            }
            if (light[c]){
                wrong--;
            }
            if (wrong <= least_wrong){
                least_wrong = wrong;
                best = c + 1;
            }
        }
        //  A few are between the two in a soft picture.
        if (least_wrong > (size_t)(6 * scale)){
            return std::nullopt;
        }
        if (best == 0){
            return 0.0;
        }
        //  The bar or what is behind its end?
        if ((double)(begin + best) + 3 * scale > (double)light_end &&
            (double)std::count(light_at_end.begin() + (ptrdiff_t)best, light_at_end.end(), true) > 3 * scale){
            return std::nullopt;
        }
        return best + 1 >= colored.size() ? 1 : ((double)(begin + best) + 0.5 - LEFT * scale) / ((RIGHT - LEFT) * scale);
    };
    //  The note of an autosave covers the top of the bar.
    const std::optional<double> above = length(98, 100.5);
    const std::optional<double> below = length(127.8, 130.5);
    if (!above || !below){
        return above ? above : below;
    }
    if (std::abs(*above - *below) > 0.012){
        return std::nullopt;
    }
    return (*above + *below) / 2;
}

constexpr Box POINTS_BOX{1590, 101.5, 1850, 127.5};
constexpr double POINTS_TOP = 103.5;

//  Once the survey is full, the bar says so in words: letters that are wider than a digit, and no number.
bool says_full(const ImageViewRGB32& screen){
    bool words = false;
    for (Light light : {Light::GRAY, Light::WHITE}){
        for (double edge : EDGES){
            const TextLine line = read_line(screen, {
                .box = POINTS_BOX, .digit_height = DIGIT_HEIGHT, .beside = 3, .light = light, .limits = LIKELY,
                .edge = edge, .least_contrast = 15, .smooth = true
            }, POINTS_TOP);
            size_t symbols = 0;
            size_t narrow = 0;
            size_t letters = 0;
            size_t joined = 0;
            for (const Glyph& glyph : line.glyphs){
                const double width = (glyph.box.right - glyph.box.left) / DIGIT_HEIGHT;
                if (glyph.symbol != 0){
                    symbols++;
                }else if (glyph.height() <= 0.75 * DIGIT_HEIGHT){
                    continue;
                }else if (width <= 0.85){
                    narrow++;
                }else if (width < 1.5){
                    letters++;
                }else if (width < 4.5){
                    joined++;
                }
            }
            if (symbols > 1){
                return false;
            }
            //  Digits that touch are as wide as letters, but mostly one of them stands alone.
            words |= letters > 1 || (joined > 0 && narrow == 0);
        }
    }
    return words;
}

void read_bar(SurveyStatus& status, Logger& logger, const ImageViewRGB32& screen){
    const std::optional<double> bright = read_bar_icon(screen);
    if (!bright){
        return;
    }
    const std::optional<double> share = read_colored_share(screen, *bright);
    if (!share){
        return;
    }
    std::optional<Fraction> points;
    for (Light light : {Light::GRAY, Light::WHITE}){
        if (!points){
            points = read_fraction(screen, {
                .box = POINTS_BOX, .light = light, .limits = LIKELY, .least_contrast = 15, .smooth = true
            }, POINTS_TOP, 1720.5);
        }
    }
    if (points && points->have.value % POINTS_STEP == 0 && points->need.value % NEED_STEP == 0){
        const double said = std::min((double)points->have.value / points->need.value, 1.0);
        if (std::abs(said - *share) > 0.013){
            logger.log(std::format(
                "Survey: {}/{} does not fit with the bar ({:.1f}%).", points->have.value, points->need.value, 100 * *share
            ), COLOR_RED);
            return;
        }
        status.have = points->have.value;
        status.need = points->need.value;
    }
    status.bar = true;
    status.full = *share > 0.985 && !status.have && says_full(screen);
    status.share = status.full ? 1 : std::min(*share, 0.99);
}


//
//  The tasks
//

//  Three have been seen.
constexpr size_t MOST_ROWS = 4;
constexpr double ROW_TOP = 159.5;
constexpr double ROW_STEP = 50;

//  "1,200pts", up to the right edge of the panel. 0: it can not be read.
int read_points(const TextLine& line){
    //  The last number of the row.
    size_t at = line.glyphs.size();
    while (at > 0 && !line.glyphs[at - 1].is_digit()){
        at--;
    }
    std::optional<Number> number;
    for (size_t start = 0; start < at;){
        if (!line.glyphs[start].is_digit()){
            start++;
            continue;
        }
        number = take_number(line, start);
    }
    if (!number || is_disturbed(line, number->left, number->right)){
        return 0;
    }
    //  Behind it the unit, in small letters. It is shorter than two digits: else one is missing.
    if (at == line.glyphs.size()){
        return 0;
    }
    double right = line.glyphs.back().box.right;
    for (double x : line.blind){
        right = std::max(right, x);
    }
    if (right > number->right + 1.9 * DIGIT_HEIGHT || line.glyphs[at].box.left > number->right + 0.4 * DIGIT_HEIGHT){
        return 0;
    }
    for (size_t c = at; c < line.glyphs.size(); c++){
        if (line.glyphs[c].height() > 0.85 * DIGIT_HEIGHT){
            return 0;
        }
    }
    return number->value % POINTS_STEP == 0 ? number->value : 0;
}

void read_tasks(SurveyStatus& status, const ImageViewRGB32& screen){
    for (size_t row = 0; row < MOST_ROWS; row++){
        const double top = ROW_TOP + ROW_STEP * (double)row;
        int points = 0;
        for (double edge : EDGES){
            if (points == 0){
                points = read_points(read_line(screen, {
                    .box = {1752, top - 2, 1892, top + 24}, .digit_height = DIGIT_HEIGHT, .beside = 5, .edge = edge
                }, top));
            }
        }
        constexpr double MIDDLE = 1209;
        const Box box{1160, top - 2, 1262, top + 23};
        std::optional<Fraction> count = read_fraction(screen, {.box = box}, top, MIDDLE);
        if (!count){
            //  The count of a complete task has all colors, and the city shines through it.
            count = read_fraction(screen, {.box = box, .light = Light::GRAY, .uneven = true}, top, MIDDLE);
        }
        if (!count){
            count = read_fraction(screen, {.box = box, .light = Light::GRAY, .limits = SAME_TWICE, .uneven = true}, top, MIDDLE);
            if (count && count->have.value != count->need.value){
                count.reset();
            }
        }
        const bool readable = count && count->have.value <= count->need.value && count->need.value < 1000;
        if (readable){
            status.tasks.emplace_back(SurveyTask{count->have.value, count->need.value, points, row});
        }
        if (readable || points > 0){
            status.rows++;
        }
    }
}


//
//  The dial
//

//  The row with the calories. nullopt: no digit of their size there.
std::optional<TextLine> find_calories(const ImageViewRGB32& screen){
    if (!is_usable(screen)){
        return std::nullopt;
    }
    for (Light light : {Light::WHITE, Light::ANY_COLOR}){
        //  The place of the number may depend on what else the dial shows.
        constexpr double LEFT = 68;
        TextLine line = TextReader(screen, {.box = {LEFT, 100, 290, 235}, .digit_height = 43, .light = light}).line();
        //  The rim of the dial.
        std::erase_if(line.glyphs, [](const Glyph& glyph){
            return glyph.symbol == 0 && glyph.box.left < LEFT + 1;
        });
        const auto digit = std::find_if(line.glyphs.begin(), line.glyphs.end(), [](const Glyph& glyph){
            return glyph.is_digit();
        });
        if (digit != line.glyphs.end()){
            keep_row(line, digit->box.top);
            return line;
        }
    }
    return std::nullopt;
}


}


std::string SurveyStatus::to_str() const{
    std::string str = "Survey: ";
    str += !bar ? "no bar" : full ? "full" : have && need
        ? std::format("{}/{} ({:.1f}%)", *have, *need, 100 * share)
        : std::format("?/? ({:.1f}%)", 100 * share);
    for (const SurveyTask& task : tasks){
        str += std::format(", task {}: {}/{}", task.row + 1, task.done, task.need);
        if (task.points > 0){
            str += std::format(" for {}", task.points);
        }
    }
    if (rows > tasks.size()){
        str += std::format(", {} unread", rows - tasks.size());
    }
    return str;
}

std::optional<SurveyStatus> read_survey(Logger& logger, const ImageViewRGB32& screen){
    if (!is_usable(screen)){
        return std::nullopt;
    }
    SurveyStatus status;
    read_bar(status, logger, screen);
    read_tasks(status, screen);
    if (!status.bar && status.tasks.empty()){
        return std::nullopt;
    }
    logger.log(status.to_str());
    return status;
}

std::optional<int> read_calories(const ImageViewRGB32& screen){
    const std::optional<TextLine> row = find_calories(screen);
    if (!row){
        return std::nullopt;
    }
    const TextLine& line = *row;
    size_t at = 0;
    while (!line.glyphs[at].is_digit()){
        at++;
    }
    const std::optional<Number> number = take_number(line, at);
    if (!number || number->value > 9999){
        return std::nullopt;
    }
    //  The unit behind it. Its letters are smaller.
    double right = number->right;
    for (; at < line.glyphs.size(); at++){
        const Glyph& glyph = line.glyphs[at];
        if (glyph.is_digit()){
            return std::nullopt;
        }
        if (glyph.box.top > line.top + 0.2 * line.digit_height && glyph.box.left < right + 0.5 * line.digit_height){
            right = std::max(right, glyph.box.right);
        }
    }
    //  Both together stand in the middle: else a digit is missing.
    if (std::abs((number->left + right) / 2 - 181) > 5 || is_disturbed(line, number->left, number->right)){
        return std::nullopt;
    }
    return number->value;
}

bool is_in_hyperspace(const ImageViewRGB32& screen){
    return find_calories(screen).has_value();
}



} // namespace PokemonLZA
} // namespace NintendoSwitch
} // namespace PokemonAutomation
