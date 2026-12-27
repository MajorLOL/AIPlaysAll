/*  Box Info Reader
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <algorithm>
#include <array>
#include <cmath>
#include "Kernels/Waterfill/Kernels_Waterfill.h"
#include "Kernels/Waterfill/Kernels_Waterfill_Types.h"
#include "CommonFramework/GlobalAutoPaths.h"
#include "CommonFramework/ImageTools/ImageStats.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "CommonTools/Images/BinaryImage_FilterRgb32.h"
#include "CommonTools/Images/ImageManip.h"
#include "CommonTools/Images/SolidColorTest.h"
#include "CommonTools/OCR/OCR_NumberReader.h"
#include "CommonTools/OCR/OCR_Routines.h"
#include "Pokemon/Inference/Pokemon_NameReader.h"
#include "Tests/ImageUnitTest.h"
#include "Tests/TestUtils.h"
#include "PokemonSV_BoxDetection.h"
#include "PokemonSV_BoxInfoReader.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSV{

using namespace Pokemon;


namespace{

//  A small picture with one number per pixel.
struct GrayPicture{
    size_t width = 0;
    size_t height = 0;
    std::vector<float> pixels;

    GrayPicture() = default;
    GrayPicture(size_t w, size_t h)
        : width(w), height(h), pixels(w * h, 0.0f)
    {}
    float& at(size_t x, size_t y){ return pixels[y * width + x]; }
    float at(size_t x, size_t y) const{ return pixels[y * width + x]; }

    GrayPicture scale_to(size_t w, size_t h) const;
};

GrayPicture GrayPicture::scale_to(size_t w, size_t h) const{
    GrayPicture ret(w, h);
    if (pixels.empty()){
        return ret;
    }
    for (size_t y = 0; y < h; y++){
        const double sy = std::clamp((y + 0.5) * (double)height / (double)h - 0.5, 0.0, (double)height - 1);
        const size_t y0 = (size_t)sy;
        const size_t y1 = std::min(y0 + 1, height - 1);
        const double fy = sy - (double)y0;
        for (size_t x = 0; x < w; x++){
            const double sx = std::clamp((x + 0.5) * (double)width / (double)w - 0.5, 0.0, (double)width - 1);
            const size_t x0 = (size_t)sx;
            const size_t x1 = std::min(x0 + 1, width - 1);
            const double fx = sx - (double)x0;
            const double top    = at(x0, y0) * (1 - fx) + at(x1, y0) * fx;
            const double bottom = at(x0, y1) * (1 - fx) + at(x1, y1) * fx;
            ret.at(x, y) = (float)(top * (1 - fy) + bottom * fy);
        }
    }
    return ret;
}

//  How white each pixel is: the smallest of its three channels. White text and
//  symbols stand out in this on every color that the game puts behind them.
GrayPicture whiteness(const ImageViewRGB32& image){
    GrayPicture ret(image.width(), image.height());
    for (size_t y = 0; y < image.height(); y++){
        for (size_t x = 0; x < image.width(); x++){
            const Color pixel(image.pixel(x, y));
            ret.at(x, y) = std::min({pixel.red(), pixel.green(), pixel.blue()});
        }
    }
    return ret;
}

//  The best correlation of the symbol with any place in the picture, -1 to 1.
double best_correlation(const GrayPicture& picture, const GrayPicture& symbol){
    if (picture.width < symbol.width || picture.height < symbol.height || symbol.pixels.empty()){
        return -1;
    }
    const double count = (double)symbol.pixels.size();
    double symbol_sum = 0, symbol_sqr = 0;
    for (float value : symbol.pixels){
        symbol_sum += value;
        symbol_sqr += (double)value * value;
    }
    const double symbol_mean = symbol_sum / count;
    const double symbol_dev = std::sqrt(std::max(symbol_sqr / count - symbol_mean * symbol_mean, 1e-9));

    double best = -1;
    for (size_t oy = 0; oy + symbol.height <= picture.height; oy++){
        for (size_t ox = 0; ox + symbol.width <= picture.width; ox++){
            double sum = 0, sqr = 0, cross = 0;
            for (size_t y = 0; y < symbol.height; y++){
                const float* p = &picture.pixels[(oy + y) * picture.width + ox];
                const float* s = &symbol.pixels[y * symbol.width];
                float row_sum = 0, row_sqr = 0, row_cross = 0;
                for (size_t x = 0; x < symbol.width; x++){
                    row_sum += p[x];
                    row_sqr += p[x] * p[x];
                    row_cross += p[x] * s[x];
                }
                sum += row_sum;
                sqr += row_sqr;
                cross += row_cross;
            }
            const double mean = sum / count;
            //  A flat place has no symbol, whatever its noise looks like.
            const double dev = std::max(std::sqrt(std::max(sqr / count - mean * mean, 0.0)), 3.0);
            best = std::max(best, (cross / count - mean * symbol_mean) / (dev * symbol_dev));
        }
    }
    return best;
}


//  The white symbol of a type, without the colored disc that the picture of
//  the resources has behind it.
GrayPicture load_type_symbol(const std::string& slug){
    const ImageRGB32 image(RESOURCE_PATH() + "Pokemon/Types/Gen9/" + slug + ".png");
    GrayPicture white = whiteness(image);

    //  The color of the disc is the one that most of its pixels have.
    std::array<size_t, 225> histogram{};
    for (size_t y = 0; y < image.height(); y++){
        for (size_t x = 0; x < image.width(); x++){
            const size_t value = (size_t)white.at(x, y);
            if (Color(image.pixel(x, y)).alpha() > 0 && value < histogram.size()){
                histogram[value]++;
            }
        }
    }
    const float disc = (float)(std::max_element(histogram.begin(), histogram.end()) - histogram.begin());

    //  Only what is inside the disc: its edge is blurred.
    const double cx = ((double)image.width() - 1) / 2;
    const double cy = ((double)image.height() - 1) / 2;
    const double radius = (double)std::min(image.width(), image.height()) / 2 - 4;
    size_t min_x = image.width(), min_y = image.height(), max_x = 0, max_y = 0;
    for (size_t y = 0; y < image.height(); y++){
        for (size_t x = 0; x < image.width(); x++){
            float& value = white.at(x, y);
            const double dx = (double)x - cx;
            const double dy = (double)y - cy;
            const bool inside = dx * dx + dy * dy <= radius * radius && Color(image.pixel(x, y)).alpha() > 0;
            value = inside ? std::clamp((value - disc) / (255 - disc), 0.0f, 1.0f) : 0.0f;
            if (value > 0.5f){
                min_x = std::min(min_x, x);
                max_x = std::max(max_x, x);
                min_y = std::min(min_y, y);
                max_y = std::max(max_y, y);
            }
        }
    }
    if (min_x > max_x){
        return GrayPicture();
    }

    //  With a border of 2 pixels: the shape is also where it is not white.
    const size_t BORDER = 2;
    GrayPicture ret(max_x - min_x + 1 + 2 * BORDER, max_y - min_y + 1 + 2 * BORDER);
    for (size_t y = min_y; y <= max_y; y++){
        for (size_t x = min_x; x <= max_x; x++){
            ret.at(x - min_x + BORDER, y - min_y + BORDER) = white.at(x, y);
        }
    }
    return ret;
}

//  The resources have no picture of the Stellar symbol. It is a hexagon with six
//  smaller ones around it.
GrayPicture make_stellar_symbol(){
    struct Hexagon{ double x, y, radius; };
    static const std::vector<Hexagon> HEXAGONS{
        {  0.0,   0.0, 5.0},
        {-12.6,   0.0, 4.3}, { 12.6,   0.0, 4.3},
        { -6.4, -10.9, 4.3}, {  6.4, -10.9, 4.3},
        { -6.4,  10.9, 4.3}, {  6.4,  10.9, 4.3},
    };
    const size_t WIDTH = 38, HEIGHT = 36, STEPS = 4;
    GrayPicture ret(WIDTH, HEIGHT);
    for (size_t c = 0; c < WIDTH * HEIGHT * STEPS * STEPS; c++){
        const size_t sx = c % (WIDTH * STEPS);
        const size_t sy = c / (WIDTH * STEPS);
        const double x = ((double)sx + 0.5) / STEPS - WIDTH / 2.;
        const double y = ((double)sy + 0.5) / STEPS - HEIGHT / 2.;
        for (const Hexagon& hexagon : HEXAGONS){
            const double dx = x - hexagon.x;
            const double dy = y - hexagon.y;
            const double distance = std::max({
                std::abs(dx),
                std::abs(dx * 0.5 + dy * 0.866025),
                std::abs(dx * 0.5 - dy * 0.866025),
            });
            if (distance <= hexagon.radius){
                ret.at(sx / STEPS, sy / STEPS) += 1.0f / (STEPS * STEPS);
                break;
            }
        }
    }
    return ret;
}

struct TypeSymbol{
    PokemonTeraType type;
    std::vector<GrayPicture> sizes;
};
const std::vector<TypeSymbol>& TYPE_SYMBOLS(){
    static const std::vector<TypeSymbol> symbols = []{
        std::vector<TypeSymbol> ret;
        for (const auto& item : POKEMON_TERA_TYPE_SLUGS()){
            if (item.first == PokemonTeraType::NONE){
                continue;
            }
            const GrayPicture symbol = item.first == PokemonTeraType::STELLAR
                ? make_stellar_symbol()
                : load_type_symbol(item.second);
            TypeSymbol entry{item.first, {}};
            for (double scale : {0.90, 0.95, 1.00}){
                entry.sizes.emplace_back(symbol.scale_to(
                    (size_t)((double)symbol.width * scale + 0.5),
                    (size_t)((double)symbol.height * scale + 0.5)
                ));
            }
            ret.emplace_back(std::move(entry));
        }
        return ret;
    }();
    return symbols;
}


//  The three places for a type in the row under the name. A Pokemon with one
//  type has its Tera type in the second, one with two types in the third.
//  Measured on pictures of 1920 x 1080.
const double TYPE_X[3] = {1280, 1486, 1692};

ImageFloatBox pixels_1080p(double x, double y, double width, double height){
    return ImageFloatBox(x / 1920, y / 1080, width / 1920, height / 1080);
}
ImageFloatBox type_box(size_t place){
    return pixels_1080p(TYPE_X[place] + 10, 151, 182, 39);
}
ImageFloatBox type_symbol_box(size_t place){
    return pixels_1080p(TYPE_X[place] + 5, 146, 46, 50);
}

//  There is a type in this place. On our pictures the sum of the deviations is
//  at least 71 with a type and at most 5 without one.
bool has_type(const ImageViewRGB32& screen, size_t place){
    return image_stddev(extract_box_reference(screen, type_box(place))).sum() > 30;
}

//  The Tera type is a crystal: its left end is much lighter above the middle
//  than below it. A normal type has the same color everywhere. On our pictures
//  the difference is at least 172 for a crystal and at most 12 for a normal type.
bool is_crystal(const ImageViewRGB32& screen, size_t place){
    const FloatPixel upper = image_average(extract_box_reference(screen, pixels_1080p(TYPE_X[place] + 7, 158, 6, 7)));
    const FloatPixel lower = image_average(extract_box_reference(screen, pixels_1080p(TYPE_X[place] + 7, 176, 6, 6)));
    return upper.sum() - lower.sum() > 80;
}


}



BoxInfoReader::BoxInfoReader(Color color)
    : m_color(color)
    , m_title(0.660, 0.012, 0.325, 0.046)
    , m_level(0.898, 0.021, 0.056, 0.036)
    , m_species(0.738, 0.080, 0.140, 0.048)
    , m_tab(0.060, 0.0605, 0.095, 0.0025)
{}
void BoxInfoReader::make_overlays(VideoOverlaySet& items) const{
    items.add(m_color, m_title);
    items.add(m_color, m_level);
    items.add(m_color, m_species);
    items.add(m_color, type_box(1));
    items.add(m_color, type_box(2));
}

BoxSlotKind BoxInfoReader::read_kind(const ImageViewRGB32& screen) const{
    if (!SomethingInBoxSlotDetector(m_color).detect(screen)){
        //  Without a title bar there is only the smooth background here, which is
        //  blue, green or purple. Anything else is not an empty slot, but a screen
        //  that is not ready or that we do not know.
        const ImageStats title = image_stats(extract_box_reference(screen, m_title));
        return title.stddev.sum() < 30 && title.average.b > title.average.r
            ? BoxSlotKind::EMPTY
            : BoxSlotKind::UNKNOWN;
    }

    //  The level is white on a dark box in the yellow bar. An egg has none.
    const ImageStats level = image_stats(extract_box_reference(screen, m_level));
    if (level.stddev.sum() < 20 && level.average.r > 2 * level.average.b){
        return BoxSlotKind::EGG;
    }
    if (level.stddev.sum() > 60){
        return BoxSlotKind::POKEMON;
    }
    return BoxSlotKind::UNKNOWN;
}

bool BoxInfoReader::has_picture(const ImageViewRGB32& screen, uint8_t row, uint8_t col) const{
    //  The lower part of the slot, where the arrow of the cursor does not come. The
    //  sum of the deviations is at most 5 without a picture and at least 48 with one
    //  (22 pictures with 660 slots).
    const ImageFloatBox box(0.246 + 0.0656 * col, 0.244 + 0.1165 * row, 0.040, 0.033);
    return image_stddev(extract_box_reference(screen, box)).sum() > 20;
}

bool BoxInfoReader::types_are_visible(const ImageViewRGB32& screen) const{
    //  A Pokemon has at least one type and its Tera type.
    return has_type(screen, 0) && has_type(screen, 1);
}

bool BoxInfoReader::is_party_and_boxes_tab(const ImageViewRGB32& screen) const{
    //  The yellow line under the name of the tab.
    return is_solid(image_stats(extract_box_reference(screen, m_tab)), {0.55, 0.45, 0.0}, 0.15, 40);
}

PokemonTeraType BoxInfoReader::read_tera_type(const ImageViewRGB32& screen, double* score) const{
    if (score != nullptr){
        *score = 0;
    }

    //  First which place it is: if the Tera type cannot be read, the normal type
    //  next to it must not be taken for it.
    if (!types_are_visible(screen)){
        return PokemonTeraType::NONE;
    }
    const size_t place = has_type(screen, 2) ? 2 : 1;
    if (!is_crystal(screen, place)){
        return PokemonTeraType::NONE;
    }

    const GrayPicture picture = whiteness(extract_box_reference(screen, type_symbol_box(place))).scale_to(46, 50);

    double best = -1, second = -1;
    PokemonTeraType best_type = PokemonTeraType::NONE;
    for (const TypeSymbol& symbol : TYPE_SYMBOLS()){
        double current = -1;
        for (const GrayPicture& size : symbol.sizes){
            current = std::max(current, best_correlation(picture, size));
        }
        if (current > best){
            second = best;
            best = current;
            best_type = symbol.type;
        }else{
            second = std::max(second, current);
        }
    }
    if (score != nullptr){
        *score = std::max(best, 0.0);
    }

    //  On our pictures the right type has at least 0.81, and 0.12 more than the next.
    if (best < 0.70 || best - second < 0.06){
        return PokemonTeraType::NONE;
    }
    return best_type;
}

uint8_t BoxInfoReader::read_level(Logger& logger, const ImageViewRGB32& screen) const{
    using namespace Kernels::Waterfill;

    //  "Lv. 12", "N. 45", "Lv.7": the number is what comes after the dot.
    const ImageRGB32 image = extract_box_reference(screen, m_level).scale_to(320, 116);
    const GrayPicture white = whiteness(image);
    const auto range = std::minmax_element(white.pixels.begin(), white.pixels.end());
    const float dark = *range.first;
    const float bright = *range.second;
    if (bright - dark < 60){
        return 0;
    }

    const uint8_t threshold = (uint8_t)((dark + bright) / 2);
    PackedBinaryMatrix matrix = compress_rgb32_to_binary_min(image, threshold, threshold, threshold);
    std::vector<WaterfillObject> objects = find_objects_inplace(matrix, 40);
    std::sort(objects.begin(), objects.end(), [](const WaterfillObject& a, const WaterfillObject& b){
        return a.min_x < b.min_x;
    });
    size_t tallest = 0;
    for (const WaterfillObject& object : objects){
        tallest = std::max(tallest, object.height());
    }
    size_t first = 0;   //  The first digit.
    for (size_t c = 0; c < objects.size(); c++){
        if (objects[c].height() * 3 < tallest){
            first = c + 1;
        }
    }
    if (first == 0){
        //  In a soft picture of 720p the dot sticks to the "v". Then it is what comes
        //  after the space, if there clearly is one.
        size_t widest = 0;
        size_t second = 0;
        for (size_t c = 1; c < objects.size(); c++){
            const size_t gap = objects[c].min_x > objects[c - 1].max_x ? objects[c].min_x - objects[c - 1].max_x : 0;
            if (gap > widest){
                second = widest;
                widest = gap;
                first = c;
            }else{
                second = std::max(second, gap);
            }
        }
        if (widest * 2 < second * 3){
            first = 0;
        }
    }
    if (first == 0 || first >= objects.size() || objects.size() - first > 3){
        logger.log("Box level: no number after the dot.", COLOR_RED);
        return 0;
    }

    //  Black on white, with some room around it.
    const size_t left = objects[first].min_x;
    const size_t right = objects.back().max_x;
    ImageRGB32 number(right - left, image.height());
    number.fill(0xffffffff);
    for (size_t y = 0; y < number.height(); y++){
        for (size_t x = 0; x < number.width(); x++){
            const float value = white.at(left + x, y);
            const uint8_t gray = (uint8_t)std::clamp(255 - value, 0.0f, 255.0f);
            number.pixel(x, y) = 0xff000000 | combine_rgb(gray, gray, gray);
        }
    }
    const ImageRGB32 padded = pad_image(number, 30, 0xffffffff);

    //  Every object is at least one digit. If there are fewer digits in the result,
    //  such as "b2" for "12", read them one by one.
    const size_t digits = objects.size() - first;
    auto is_level = [&](int number_read){
        return number_read >= 1 && number_read <= 100 && std::to_string(number_read).size() >= digits;
    };
    int level = OCR::read_number(logger, padded);
    if (!is_level(level)){
        level = OCR::read_number_waterfill(logger, padded, 0xff000000, 0xff7f7f7f);
    }
    return is_level(level) ? (uint8_t)level : 0;
}

std::string BoxInfoReader::read_species(Logger& logger, Language language, const ImageViewRGB32& screen) const{
    if (language == Language::None){
        return "";
    }
    const OCR::StringMatchResult result = PokemonNameReader::instance().read_substring(
        logger, language,
        extract_box_reference(screen, m_species),
        OCR::WHITE_TEXT_FILTERS()
    );
    if (result.results.size() != 1){
        return "";
    }
    return result.results.begin()->second.token;
}




namespace{
    //  The size of the name in a picture of 1920 x 1080.
    const size_t NAME_WIDTH = 248;
    const size_t NAME_HEIGHT = 57;
}

const ImageFloatBox& BoxNamePicture::BOX(){
    //  Only the middle of the bar, where the bubble of the first and of the last
    //  column does not come. That is enough for about 12 letters.
    static const ImageFloatBox box(0.385, 0.113, 0.129, 0.053);
    return box;
}
BoxNamePicture::BoxNamePicture(const ImageViewRGB32& screen){
    const GrayPicture picture = whiteness(extract_box_reference(screen, BOX())).scale_to(NAME_WIDTH, NAME_HEIGHT);

    //  The text is white on a background that is dark, but not the same everywhere.
    std::vector<float> sorted = picture.pixels;
    std::nth_element(sorted.begin(), sorted.begin() + sorted.size() / 3, sorted.end());
    const float background = sorted[sorted.size() / 3];
    const float text = *std::max_element(sorted.begin(), sorted.end());
    const float threshold = std::max((background + text) / 2, background + 30);

    m_text.resize(picture.pixels.size());
    for (size_t c = 0; c < m_text.size(); c++){
        m_text[c] = picture.pixels[c] > threshold;
        m_pixels += m_text[c] ? 1 : 0;
    }
}

double BoxNamePicture::difference(const BoxNamePicture& other) const{
    const size_t total = m_pixels + other.m_pixels;
    if (m_text.size() != other.m_text.size()){
        return 1;
    }
    if (total == 0){
        return 0;
    }

    //  Text of the one without text of the other on that pixel or right next to it.
    auto count_missing = [](const std::vector<bool>& a, const std::vector<bool>& b){
        size_t missing = 0;
        for (size_t c = 0; c < a.size(); c++){
            if (!a[c]){
                continue;
            }
            const size_t x = c % NAME_WIDTH;
            const size_t y = c / NAME_WIDTH;
            bool found = false;
            for (size_t ny = y == 0 ? 0 : y - 1; ny < std::min(y + 2, NAME_HEIGHT) && !found; ny++){
                for (size_t nx = x == 0 ? 0 : x - 1; nx < std::min(x + 2, NAME_WIDTH) && !found; nx++){
                    found = b[ny * NAME_WIDTH + nx];
                }
            }
            missing += found ? 0 : 1;
        }
        return missing;
    };
    const size_t missing = count_missing(m_text, other.m_text) + count_missing(other.m_text, m_text);
    return (double)missing / (double)total;
}



namespace{

const char* box_slot_kind_name(BoxSlotKind kind){
    switch (kind){
    case BoxSlotKind::EMPTY:    return "empty";
    case BoxSlotKind::EGG:      return "egg";
    case BoxSlotKind::POKEMON:  return "pokemon";
    default:                    return "unknown";
    }
}

class Test_BoxInfoReader : public ImageUnitTest{
public:
    Test_BoxInfoReader(
        const std::string& image,
        BoxSlotKind kind, PokemonTeraType tera_type = PokemonTeraType::NONE,
        int level = 0, Language language = Language::None, std::string species = ""
    )
        : ImageUnitTest("PokemonSV::BoxInfoReader - " + image, {image})
        , m_kind(kind)
        , m_tera_type(tera_type)
        , m_level(level)
        , m_language(language)
        , m_species(std::move(species))
    {
        m_memory += PADDLE_OCR_SINGLE_LINE_MEMORY_ESTIMATE;
    }

    virtual UnitTestResult run_on_images(
        Logger& logger, CancellableScope& scope,
        const std::vector<ImageRGB32>& images
    ) const override{
        const ImageRGB32& image = images[0];
        const BoxInfoReader reader;

        const std::string kind = box_slot_kind_name(reader.read_kind(image));
        const std::string expected_kind = box_slot_kind_name(m_kind);
        TEST_RESULT_COMPONENT_EQUAL_STR(kind, expected_kind, "kind");
        TEST_RESULT_COMPONENT_EQUAL_STR(reader.is_party_and_boxes_tab(image), true, "tab");

        const std::string tera_type = POKEMON_TERA_TYPE_SLUGS().get_string(reader.read_tera_type(image));
        const std::string expected_tera_type = POKEMON_TERA_TYPE_SLUGS().get_string(m_tera_type);
        TEST_RESULT_COMPONENT_EQUAL_STR(tera_type, expected_tera_type, "Tera type");

        if (m_level != 0){
            const int level = reader.read_level(logger, image);
            TEST_RESULT_COMPONENT_EQUAL_STR(level, m_level, "level");
        }
        if (m_language != Language::None){
            const std::string species = reader.read_species(logger, m_language, image);
            TEST_RESULT_COMPONENT_EQUAL_STR(species, m_species, "species");
        }
        return true;
    }

private:
    const BoxSlotKind m_kind;
    const PokemonTeraType m_tera_type;
    const int m_level;
    const Language m_language;
    const std::string m_species;
};

//  How many slots of the box have a picture in them.
class Test_BoxPictures : public ImageUnitTest{
public:
    Test_BoxPictures(const std::string& image, int expected)
        : ImageUnitTest("PokemonSV::BoxInfoReader (pictures) - " + image, {image})
        , m_expected(expected)
    {}

    virtual UnitTestResult run_on_images(
        Logger& logger, CancellableScope& scope,
        const std::vector<ImageRGB32>& images
    ) const override{
        const BoxInfoReader reader;
        int pictures = 0;
        for (uint8_t row = 0; row < 5; row++){
            for (uint8_t col = 0; col < 6; col++){
                pictures += reader.has_picture(images[0], row, col) ? 1 : 0;
            }
        }
        TEST_RESULT_EQUAL_STR(pictures, m_expected);
        return true;
    }

private:
    const int m_expected;
};

//  Not the boxes at all. This must not look like an empty slot.
class Test_NoBox : public ImageUnitTest{
public:
    Test_NoBox(const std::string& image)
        : ImageUnitTest("PokemonSV::BoxInfoReader (no box) - " + image, {image})
    {}

    virtual UnitTestResult run_on_images(
        Logger& logger, CancellableScope& scope,
        const std::vector<ImageRGB32>& images
    ) const override{
        const std::string kind = box_slot_kind_name(BoxInfoReader().read_kind(images[0]));
        const std::string expected_kind = box_slot_kind_name(BoxSlotKind::UNKNOWN);
        TEST_RESULT_EQUAL_STR(kind, expected_kind);
        return true;
    }
};

//  Two pictures of boxes: is it the same name?
class Test_BoxNamePicture : public ImageUnitTest{
public:
    Test_BoxNamePicture(const std::string& image0, const std::string& image1, bool same)
        : ImageUnitTest("PokemonSV::BoxNamePicture - " + image0 + " and " + image1, {image0, image1})
        , m_same(same)
    {}

    virtual UnitTestResult run_on_images(
        Logger& logger, CancellableScope& scope,
        const std::vector<ImageRGB32>& images
    ) const override{
        const double difference = BoxNamePicture(images[0]).difference(BoxNamePicture(images[1]));
        const bool same = BoxNamePicture(images[0]).is_same(BoxNamePicture(images[1]));
        if (same != m_same){
            return "Difference: " + std::to_string(difference);
        }
        return true;
    }

private:
    const bool m_same;
};

}


void add_tests_BoxInfoReader(UnitTestDatabase& database){
    using enum PokemonTeraType;
    const BoxSlotKind POKEMON = BoxSlotKind::POKEMON;

    database.add<Test_BoxInfoReader>("PokemonSV/BoxPokemonInfoDetector/Deerling_True_1.png",                POKEMON, GHOST, 12, Language::English, "deerling");
    database.add<Test_BoxInfoReader>("PokemonSV/BoxPokemonInfoDetector/Dragapult_2_False_2.png",            POKEMON, DRAGON, 61, Language::English, "dragapult");
    database.add<Test_BoxInfoReader>("PokemonSV/BoxPokemonInfoDetector/Dragapult_False_2.png",              POKEMON, DRAGON, 61, Language::English, "dragapult");
    database.add<Test_BoxInfoReader>("PokemonSV/BoxPokemonInfoDetector/Lachonk_Korean_True_2.png",          POKEMON, FLYING, 12, Language::Korean, "lechonk");
    database.add<Test_BoxInfoReader>("PokemonSV/BoxPokemonInfoDetector/Salamence_False_2.png",              POKEMON, FIGHTING, 75, Language::English, "salamence");
    database.add<Test_BoxInfoReader>("PokemonSV/BoxPokemonInfoDetector/Tauros_False_1.png",                 POKEMON, PSYCHIC, 75, Language::English, "tauros");
    database.add<Test_BoxInfoReader>("PokemonSV/BoxBottomButtonDetector/Korean_Flamingo_False_True.png",    POKEMON, FIGHTING, 7, Language::Korean, "flamigo");
    database.add<Test_BoxInfoReader>("PokemonSV/BoxBottomButtonDetector/Korean_Flamingo_True_True.png",     POKEMON, FIGHTING, 7, Language::Korean, "flamigo");
    database.add<Test_BoxInfoReader>("PokemonSV/BoxBottomButtonDetector/Talonflame_True_True.png",          POKEMON, FLYING, 98, Language::English, "talonflame");
    database.add<Test_BoxInfoReader>("PokemonSV/BoxBottomButtonDetector/Volcarona_False_True.png",          POKEMON, DARK, 75, Language::English, "volcarona");
    database.add<Test_BoxInfoReader>("PokemonSV/BoxBottomButtonDetector/Volcarona_True_True.png",           POKEMON, DARK, 75, Language::English, "volcarona");
    database.add<Test_BoxInfoReader>("PokemonSV/BoxEggDetector/default_False.png",                          POKEMON, FIRE, 1, Language::French, "scorbunny");
    database.add<Test_BoxInfoReader>("PokemonSV/BoxPartyEggDetector/Dark_screen_5.png",                     POKEMON, NORMAL, 100, Language::English, "talonflame");
    database.add<Test_BoxInfoReader>("PokemonSV/BoxPartyEggDetector/Talonflame_egg_5.png",                  POKEMON, FIRE, 48, Language::English, "talonflame");

    //  The view without types.
    database.add<Test_BoxInfoReader>("PokemonSV/BoxPokemonInfoDetector/Magnemite_False_3.png",              POKEMON, NONE, 22);

    database.add<Test_BoxInfoReader>("PokemonSV/BoxPokemonInfoDetector/Egg_False_3.png",                    BoxSlotKind::EGG);
    database.add<Test_BoxInfoReader>("PokemonSV/BoxEggDetector/default_True.png",                           BoxSlotKind::EGG);
    database.add<Test_BoxInfoReader>("PokemonSV/BoxPartyEggDetector/Cursor_1_Eggs_5.png",                   BoxSlotKind::EGG);
    database.add<Test_BoxInfoReader>("PokemonSV/BoxPartyEggDetector/Ditto_Sprigatito_Egg_1.png",            BoxSlotKind::EGG);
    database.add<Test_BoxInfoReader>("PokemonSV/BoxBottomButtonDetector/Empty_True_True.png",               BoxSlotKind::EMPTY);
    database.add<Test_BoxInfoReader>("PokemonSV/BoxBottomButtonDetector/Talonflame_box_selection_2_False_True.png", BoxSlotKind::EMPTY);

    //  In none of these does the bubble cover an empty slot.
    database.add<Test_BoxPictures>("PokemonSV/BoxBottomButtonDetector/Empty_True_True.png",                 7);
    database.add<Test_BoxPictures>("PokemonSV/BoxBottomButtonDetector/Korean_Flamingo_True_True.png",       21);
    database.add<Test_BoxPictures>("PokemonSV/BoxBottomButtonDetector/Volcarona_True_True.png",             1);
    database.add<Test_BoxPictures>("PokemonSV/BoxPartyEggDetector/Dark_screen_5.png",                       25);
    database.add<Test_BoxPictures>("PokemonSV/BoxPokemonInfoDetector/Magnemite_False_3.png",                30);
    database.add<Test_BoxPictures>("PokemonSV/BoxPokemonInfoDetector/Tauros_False_1.png",                   25);
    database.add<Test_NoBox>("PokemonSV/SomethingInBoxSlotDetector/Yellow_Background_False.png");
    database.add<Test_NoBox>("PokemonSV/SomethingInBoxSlotDetector/Yellow_Background_2_False.png");

    const std::string box18         = "PokemonSV/BoxBottomButtonDetector/Empty_True_True.png";
    const std::string box18_blue    = "PokemonSV/BoxBottomButtonDetector/Talonflame_box_selection_2_False_True.png";
    const std::string box19         = "PokemonSV/BoxBottomButtonDetector/Volcarona_True_True.png";
    const std::string box19_blue    = "PokemonSV/BoxPartyEggDetector/Cursor_1_Eggs_5.png";
    const std::string box29         = "PokemonSV/BoxPokemonInfoDetector/Dragapult_2_False_2.png";
    const std::string box29_blue    = "PokemonSV/BoxPokemonInfoDetector/Dragapult_False_2.png";
    const std::string box30         = "PokemonSV/BoxPokemonInfoDetector/Deerling_True_1.png";
    const std::string box26         = "PokemonSV/BoxPokemonInfoDetector/Salamence_False_2.png";
    const std::string box27         = "PokemonSV/BoxPokemonInfoDetector/Tauros_False_1.png";
    database.add<Test_BoxNamePicture>(box18, box18_blue, true);
    database.add<Test_BoxNamePicture>(box19, box19_blue, true);
    database.add<Test_BoxNamePicture>(box29, box29_blue, true);
    database.add<Test_BoxNamePicture>(box18, box19, false);
    database.add<Test_BoxNamePicture>(box18_blue, box19_blue, false);
    database.add<Test_BoxNamePicture>(box26, box27, false);
    database.add<Test_BoxNamePicture>(box29, box30, false);
}


}
}
}
