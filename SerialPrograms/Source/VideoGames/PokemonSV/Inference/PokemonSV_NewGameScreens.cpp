/*  New Game Screens
 *
 *  AIPlaysAll's own.
 *
 */

#include <math.h>
#include <algorithm>
#include <array>
#include <span>
#include <string_view>
#include <vector>
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/ImageTools/ImageStats.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "CommonTools/Images/ImageFilter.h"
#include "CommonTools/OCR/OCR_Routines.h"
#include "NintendoSwitch/Inference/NintendoSwitch_SystemKeyboardDetector.h"
#include "PokemonSV_NewGameScreens.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSV{


namespace{

//  Measured on pictures of ten recordings and of one capture card, in English,
//  Spanish and Chinese. One card shows the yellow as (232, 187, 6) and the blue
//  as (20, 34, 56), another as (255, 211, 0) and (0, 18, 53), a washed out one as
//  (247, 211, 1) and (56, 93, 137). So what counts is how the channels differ.

bool usable(const ImageViewRGB32& screen){
    return screen && screen.width() >= 640 && screen.height() >= 360;
}

ImageStats box_stats(const ImageViewRGB32& screen, const ImageFloatBox& box){
    return image_stats(extract_box_reference(screen, box));
}

double brightness(const FloatPixel& color){
    return color.sum() / 3;
}
double darkest_channel(const FloatPixel& color){
    return std::min({color.r, color.g, color.b});
}
double brightest_channel(const FloatPixel& color){
    return std::max({color.r, color.g, color.b});
}

//  The highlight of the menus.
bool is_yellow(const FloatPixel& color){
    return color.r >= 170 && color.g >= 130 && color.b <= 125 && color.r - color.b >= 95 && color.g - color.b >= 60;
}
//  The background of the menus, a gradient that is lighter at the bottom.
bool is_menu_blue(const FloatPixel& color){
    return color.r <= 95 && color.g <= 135 && color.b <= 185
        && color.g >= color.r + 5 && color.b >= color.g + 10 && color.b >= color.r + 22;
}

//  The one highlighted row, when all the others are plain. Every row has one or
//  more boxes, next to its text.
std::optional<size_t> highlighted_row(
    const ImageViewRGB32& screen, size_t rows, std::span<const ImageFloatBox> first_row, double row_step
){
    std::optional<size_t> highlighted;
    for (size_t row = 0; row < rows; row++){
        size_t yellow = 0;
        for (ImageFloatBox box : first_row){
            box.y += row_step * (double)row;
            const ImageStats stats = box_stats(screen, box);
            if (stats.count == 0 || stats.stddev.sum() > 45){
                return std::nullopt;
            }
            if (is_yellow(stats.average)){
                yellow++;
            }else if (!is_menu_blue(stats.average)){
                return std::nullopt;
            }
        }
        if (yellow == 0){
            continue;
        }
        if (yellow != first_row.size() || highlighted){
            return std::nullopt;
        }
        highlighted = row;
    }
    return highlighted;
}

constexpr double MENU_ROW_STEP = 0.0741;

//  Left and right of the text. The arrow left of the highlighted row sways up to x = 0.368.
const std::array<ImageFloatBox, 2> LANGUAGE_LIST_ROW{
    ImageFloatBox(0.372, 0.2366, 0.024, 0.038),
    ImageFloatBox(0.604, 0.2366, 0.024, 0.038),
};
constexpr double LANGUAGE_LIST_TEXT_Y = 0.2276;     //  Of the first row.

constexpr size_t READY_MENU_ROWS = 3;
const std::array<ImageFloatBox, 1> READY_MENU_ROW{
    ImageFloatBox(0.225, 0.231, 0.050, 0.038),
};

//  The banner of the academy behind the player: purple in Violet, orange in Scarlet.
bool ready_menu_banner_shows(const ImageViewRGB32& screen){
    const ImageStats banner = box_stats(screen, ImageFloatBox(0.955, 0.31, 0.03, 0.08));
    return banner.stddev.sum() <= 30
        && !is_menu_blue(banner.average)
        && brightest_channel(banner.average) - darkest_channel(banner.average) >= 40;
}


//  Portraits: circles. All sizes are in the width of the screen, on a 16:9 picture.
constexpr size_t LOOK_COLUMNS = 4;
constexpr std::array<double, LOOK_COLUMNS> LOOK_X{0.2500, 0.4165, 0.5832, 0.7500};
constexpr std::array<double, 2> LOOK_Y{0.3611, 0.6201};
constexpr double LOOK_INSIDE = 69.0 / 1280;     //  Just inside the portrait: its light grey background, mostly.
constexpr double LOOK_RING = 76.5 / 1280;       //  The yellow ring of the highlighted one.
constexpr double LOOK_OUTSIDE = 85.0 / 1280;    //  Outside of the ring.

struct CircleColors{
    FloatPixel average;
    double stddev = 0;
    double light_share = 0;
};

//  The pixels on a circle, from one angle to the other in degrees: 0 is right, 90 is down.
CircleColors circle_colors(
    const ImageViewRGB32& screen, size_t look, double radius, int from_degrees, int to_degrees
){
    const double center_x = LOOK_X[look % LOOK_COLUMNS] * (double)screen.width();
    const double center_y = LOOK_Y[look / LOOK_COLUMNS] * (double)screen.height();
    const double size = radius * (double)screen.width();
    FloatPixel sum;
    FloatPixel sum_of_squares;
    size_t count = 0;
    size_t light = 0;
    for (int degrees = from_degrees; degrees <= to_degrees; degrees += 5){
        const double angle = degrees * 3.14159265358979 / 180;
        const double x = std::clamp(center_x + size * cos(angle), 0., (double)screen.width() - 1);
        const double y = std::clamp(center_y + size * sin(angle), 0., (double)screen.height() - 1);
        const FloatPixel pixel(screen.pixel((size_t)x, (size_t)y));
        sum += pixel;
        sum_of_squares += pixel * pixel;
        count++;
        light += darkest_channel(pixel) >= 160;
    }
    CircleColors ret;
    ret.average = sum / (double)count;
    const FloatPixel variance = sum_of_squares / (double)count - ret.average * ret.average;
    ret.stddev = sqrt(std::max(variance.r, 0.)) + sqrt(std::max(variance.g, 0.)) + sqrt(std::max(variance.b, 0.));
    ret.light_share = (double)light / (double)count;
    return ret;
}

struct LookPickerReading{
    bool shows = false;
    std::optional<size_t> highlighted;
};

LookPickerReading read_look_picker(const ImageViewRGB32& screen){
    if (!usable(screen)){
        return {};
    }
    std::optional<size_t> highlighted;
    for (size_t look = 0; look < NEW_GAME_LOOKS; look++){
        if (circle_colors(screen, look, LOOK_INSIDE, 0, 355).light_share < 0.5){
            return {};
        }
        //  Not the top: the triangle that points at the highlighted one is there.
        const CircleColors outside = circle_colors(screen, look, LOOK_OUTSIDE, -30, 210);
        if (!is_menu_blue(outside.average) || outside.stddev > 45){
            return {};
        }
        const CircleColors ring = circle_colors(screen, look, LOOK_RING, -30, 210);
        if (is_yellow(ring.average)){
            if (highlighted){
                return {};
            }
            highlighted = look;
        }else if (!is_menu_blue(ring.average)){
            //  Between two: the ring comes or goes.
            return {};
        }
    }
    return {true, highlighted};
}


//  The keyboard of the console, light or dark: grey at both sides of the keys,
//  and nothing but the dimmed game between the name and the keys.
bool is_name_keyboard(const ImageViewRGB32& screen){
    const ImageStats above = box_stats(screen, ImageFloatBox(0.10, 0.346, 0.70, 0.02));
    if (brightness(above.average) > 60 || above.stddev.sum() > 30){
        return false;
    }
    const ImageStats left = box_stats(screen, ImageFloatBox(0.004, 0.50, 0.024, 0.30));
    const ImageStats right = box_stats(screen, ImageFloatBox(0.972, 0.50, 0.024, 0.30));
    for (const ImageStats& side : {left, right}){
        if (side.stddev.sum() > 20 ||
            brightness(side.average) < 35 ||
            brightest_channel(side.average) - darkest_channel(side.average) > 22
        ){
            return false;
        }
    }
    if (fabs(brightness(left.average) - brightness(right.average)) > 15){
        return false;
    }
    return read_system_keyboard_cursor(screen).has_value();
}

//  Fully lit: the form comes up dark, and dims once more before it takes the A.
bool is_enrollment_form(const ImageViewRGB32& screen){
    for (const ImageFloatBox& box : {ImageFloatBox(0.585, 0.44, 0.09, 0.03), ImageFloatBox(0.50, 0.60, 0.12, 0.03)}){
        const ImageStats paper = box_stats(screen, box);
        if (darkest_channel(paper.average) < 195 || paper.stddev.sum() > 50){
            return false;
        }
    }
    for (const ImageFloatBox& box : {ImageFloatBox(0.288, 0.262, 0.10, 0.014), ImageFloatBox(0.60, 0.262, 0.10, 0.014)}){
        const ImageStats header = box_stats(screen, box);
        if (brightest_channel(header.average) - darkest_channel(header.average) < 40 || header.stddev.sum() > 80){
            return false;
        }
    }
    //  The box of "(A) Next", between the button and the word and at its right end.
    for (const ImageFloatBox& box : {ImageFloatBox(0.944, 0.945, 0.008, 0.03), ImageFloatBox(0.982, 0.945, 0.004, 0.03)}){
        const ImageStats next = box_stats(screen, box);
        if (brightness(next.average) > 100 || next.average.b < next.average.r + 12 || next.stddev.sum() > 45){
            return false;
        }
    }
    return true;
}

//  A painting with a white, ragged edge, and "PRESS (A) BUTTON" in white.
bool is_title(const ImageViewRGB32& screen){
    for (const ImageFloatBox& box : {
        ImageFloatBox(0, 0, 1, 0.006), ImageFloatBox(0, 0.994, 1, 0.006),
        ImageFloatBox(0, 0, 0.004, 1), ImageFloatBox(0.996, 0, 0.004, 1),
    }){
        const ImageStats edge = box_stats(screen, box);
        if (darkest_channel(edge.average) < 222 || edge.stddev.sum() > 60){
            return false;
        }
    }
    const ImageStats text = box_stats(screen, ImageFloatBox(0.631, 0.676, 0.208, 0.054));
    const ImageStats painting = box_stats(screen, ImageFloatBox(0.10, 0.20, 0.40, 0.60));
    return text.stddev.sum() >= 130 && brightness(text.average) >= 60 && brightness(text.average) <= 215
        && painting.stddev.sum() >= 80;
}


//  In the order of the list on a console in English.
struct LanguageName{
    Language language;
    std::string_view part;      //  Of its own name, as it is in the list. Lower case.
};
constexpr std::array<LanguageName, NEW_GAME_LANGUAGES> LANGUAGE_NAMES{
    LanguageName{Language::English,             "english"},
    LanguageName{Language::Spanish,             "espa"},
    LanguageName{Language::French,              "fran"},
    LanguageName{Language::German,              "deutsch"},
    LanguageName{Language::Italian,             "italiano"},
    LanguageName{Language::Japanese,            "\xe6\x97\xa5\xe6\x9c\xac"},
    LanguageName{Language::Korean,              "\xed\x95\x9c\xea\xb5\xad"},
    LanguageName{Language::ChineseSimplified,   "\xe7\xae\x80"},
    LanguageName{Language::ChineseTraditional,  "\xe7\xb9\x81"},
};

char ascii_lower(char ch){
    return ch >= 'A' && ch <= 'Z' ? (char)(ch - 'A' + 'a') : ch;
}

//  One letter for all those that a text reader takes for one another.
std::string plain_name(const std::string& name){
    std::string ret;
    for (char ch : name){
        ch = ascii_lower(ch);
        switch (ch){
        case '0': case 'q':
            ch = 'o';
            break;
        case '1': case 'i': case '|': case '!': case 'j':
            ch = 'l';
            break;
        case '5':
            ch = 's';
            break;
        case '2':
            ch = 'z';
            break;
        case '8':
            ch = 'b';
            break;
        case '9':
            ch = 'g';
            break;
        case 'v':
            ch = 'u';
            break;
        default:
            break;
        }
        if ((ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9')){
            ret += ch;
        }
    }
    return ret;
}

//  How many letters to change, add or leave out to get from one to the other.
size_t letters_apart(const std::string& a, const std::string& b){
    std::vector<size_t> row(b.size() + 1);
    for (size_t c = 0; c < row.size(); c++){
        row[c] = c;
    }
    for (size_t r = 1; r <= a.size(); r++){
        size_t diagonal = row[0];
        row[0] = r;
        for (size_t c = 1; c <= b.size(); c++){
            const size_t change = diagonal + (a[r - 1] == b[c - 1] ? 0 : 1);
            diagonal = row[c];
            row[c] = std::min({row[c] + 1, row[c - 1] + 1, change});
        }
    }
    return row[b.size()];
}

}   //  namespace


const char* new_game_screen_name(NewGameScreen screen){
    switch (screen){
    case NewGameScreen::NONE:
        return "none";
    case NewGameScreen::TITLE:
        return "title";
    case NewGameScreen::LANGUAGE_LIST:
        return "choice of the language";
    case NewGameScreen::LOOK_PICKER:
        return "choice of the look";
    case NewGameScreen::NAME_KEYBOARD:
        return "keyboard for the name";
    case NewGameScreen::READY_MENU:
        return "\"Ready!\" menu";
    case NewGameScreen::ENROLLMENT_FORM:
        return "enrollment form";
    }
    return "";
}

NewGameScreen detect_new_game_screen(const ImageViewRGB32& screen){
    if (!usable(screen)){
        return NewGameScreen::NONE;
    }
    if (read_language_list_cursor(screen)){
        return NewGameScreen::LANGUAGE_LIST;
    }
    if (read_ready_menu_cursor(screen)){
        return NewGameScreen::READY_MENU;
    }
    if (read_look_picker(screen).shows){
        return NewGameScreen::LOOK_PICKER;
    }
    if (is_enrollment_form(screen)){
        return NewGameScreen::ENROLLMENT_FORM;
    }
    if (is_title(screen)){
        return NewGameScreen::TITLE;
    }
    if (is_name_keyboard(screen)){
        return NewGameScreen::NAME_KEYBOARD;
    }
    return NewGameScreen::NONE;
}


std::optional<size_t> read_language_list_cursor(const ImageViewRGB32& screen){
    if (!usable(screen)){
        return std::nullopt;
    }
    return highlighted_row(screen, NEW_GAME_LANGUAGES, LANGUAGE_LIST_ROW, MENU_ROW_STEP);
}

std::optional<LanguageListRows> language_list_rows(Language language){
    for (size_t c = 0; c < LANGUAGE_NAMES.size(); c++){
        if (LANGUAGE_NAMES[c].language != language){
            continue;
        }
        //  In its place on a console in English or in a language further up, one
        //  lower when the language of the console comes from further down, or first.
        LanguageListRows rows;
        rows.first = c;
        rows.second = std::min(c + 1, NEW_GAME_LANGUAGES - 1);
        rows.third = 0;
        return rows;
    }
    return std::nullopt;
}

bool is_name_of_language(Language language, const std::string& text){
    std::string lower;
    for (char ch : text){
        lower += ascii_lower(ch);
    }
    for (const LanguageName& name : LANGUAGE_NAMES){
        if (name.language == language){
            return lower.find(name.part) != std::string::npos;
        }
    }
    return false;
}

bool language_list_row_is(const ImageViewRGB32& screen, size_t row, Language language, std::string& text){
    text.clear();
    const std::optional<size_t> cursor = read_language_list_cursor(screen);
    if (!cursor || row >= NEW_GAME_LANGUAGES){
        return false;
    }
    const ImageViewRGB32 line = extract_box_reference(
        screen, ImageFloatBox(0.397, LANGUAGE_LIST_TEXT_Y + MENU_ROW_STEP * (double)row, 0.206, 0.056)
    );
    //  Dark letters on the yellow of the highlighted row, white ones on the others.
    const ImageRGB32 filtered = *cursor == row
        ? to_blackwhite_rgb32_range(line, true, 0xff000000, 0xff96a0ff)
        : to_blackwhite_rgb32_range(line, true, 0xffa0a0a0, 0xffffffff);
    text = OCR::ocr_read(language, filtered);
    while (!text.empty() && (text.back() == '\n' || text.back() == '\r' || text.back() == ' ')){
        text.pop_back();
    }
    return is_name_of_language(language, text);
}


std::optional<size_t> read_look_picker_cursor(const ImageViewRGB32& screen){
    return read_look_picker(screen).highlighted;
}


std::optional<size_t> read_ready_menu_cursor(const ImageViewRGB32& screen){
    if (!usable(screen) || !ready_menu_banner_shows(screen)){
        return std::nullopt;
    }
    return highlighted_row(screen, READY_MENU_ROWS, READY_MENU_ROW, MENU_ROW_STEP);
}

std::string read_ready_menu_name(const ImageViewRGB32& screen){
    if (!usable(screen)){
        return "";
    }
    const ImageRGB32 filtered = to_blackwhite_rgb32_range(
        extract_box_reference(screen, ImageFloatBox(0.780, 0.232, 0.212, 0.056)),
        true, 0xffaaaaaa, 0xffffffff
    );
    std::string name;
    for (char ch : OCR::ocr_read(Language::English, filtered)){
        if (ch != ' ' && ch != '\n' && ch != '\r'){
            name += ch;
        }
    }
    return name;
}

bool may_be_same_name(const std::string& name, const std::string& read){
    const std::string wanted = plain_name(name);
    const std::string found = plain_name(read);
    //  A text reader often makes nothing of one or two letters.
    if (found.empty()){
        return true;
    }
    return letters_apart(wanted, found) <= std::max<size_t>(wanted.size() / 3, 1);
}

namespace{

//  What shows on "keys" for the keys that are at the places of "name" on a QWERTY keyboard.
std::string name_on_other_keys(const std::string& name, NameKeys keys){
    std::string_view from;
    std::string_view to;
    switch (keys){
    case NameKeys::QWERTY:
        break;
    case NameKeys::QWERTZ:
        from = "yz";
        to   = "zy";
        break;
    case NameKeys::AZERTY:
        from = "aqzwm";
        to   = "qawz,";
        break;
    }
    std::string ret;
    for (char ch : name){
        const size_t index = from.find(ascii_lower(ch));
        ret += index == std::string_view::npos ? ch : to[index];
    }
    return ret;
}

}   //  namespace

std::optional<NameKeys> find_other_keys(const std::string& name, const std::string& read){
    const std::string found = plain_name(read);
    if (found == plain_name(name)){
        return std::nullopt;
    }
    for (NameKeys keys : {NameKeys::QWERTZ, NameKeys::AZERTY}){
        if (found == plain_name(name_on_other_keys(name, keys))){
            return keys;
        }
    }
    return std::nullopt;
}

bool keyboard_suggests_words(const ImageViewRGB32& screen){
    //  The keys start lower without the bar, and there is the dimmed game instead.
    const ImageStats bar = box_stats(screen, ImageFloatBox(0.10, 0.395, 0.80, 0.03));
    const ImageStats side = box_stats(screen, ImageFloatBox(0.004, 0.50, 0.024, 0.30));
    return fabs(brightness(bar.average) - brightness(side.average)) <= 15;
}

bool is_name_field_empty(const ImageViewRGB32& screen){
    //  Without the line under it.
    const ImageViewRGB32 field = extract_box_reference(screen, ImageFloatBox(0.03, 0.17, 0.87, 0.09));
    size_t white = 0;
    for (size_t y = 0; y < field.height(); y++){
        for (size_t x = 0; x < field.width(); x++){
            white += darkest_channel(FloatPixel(field.pixel(x, y))) > 190;
        }
    }
    return white < 20;
}



//
//  Tests. The screens are drawn here, from the places and colors that were
//  measured: there are no pictures of these screens among the test images.
//

namespace{

struct ScreenColors{
    const char* name;
    FloatPixel yellow;
    FloatPixel blue_top;
    FloatPixel blue_bottom;
    FloatPixel banner;
};
const std::array<ScreenColors, 4>& screen_colors(){
    static const std::array<ScreenColors, 4> colors{
        ScreenColors{"video, Violet",       {232, 187, 6},  {15, 27, 43},   {36, 59, 100},  {68, 56, 118}},
        ScreenColors{"video, Scarlet",      {232, 187, 6},  {15, 27, 43},   {36, 59, 100},  {241, 92, 50}},
        ScreenColors{"washed out",          {247, 211, 1},  {34, 62, 88},   {57, 95, 140},  {90, 78, 140}},
        ScreenColors{"high contrast",       {255, 211, 0},  {0, 8, 34},     {0, 40, 98},    {59, 52, 153}},
    };
    return colors;
}

class DrawnScreen{
public:
    DrawnScreen(const ScreenColors& colors, size_t width, size_t height)
        : m_colors(colors)
        , m_image(width, height)
    {
        for (size_t y = 0; y < height; y++){
            const double part = (double)y / (double)height;
            const FloatPixel blue = colors.blue_top * FloatPixel(1 - part, 1 - part, 1 - part)
                + colors.blue_bottom * FloatPixel(part, part, part);
            for (size_t x = 0; x < width; x++){
                m_image.pixel(x, y) = (uint32_t)blue.round();
            }
        }
    }

    const ImageRGB32& image() const{
        return m_image;
    }

    void box(double x, double y, double width, double height, const FloatPixel& color){
        for (size_t r = (size_t)(y * h()); r < (size_t)((y + height) * h()); r++){
            for (size_t c = (size_t)(x * w()); c < (size_t)((x + width) * w()); c++){
                m_image.pixel(c, r) = (uint32_t)color.round();
            }
        }
    }
    void circle(double x, double y, double radius, const FloatPixel& color){
        for (size_t r = 0; r < m_image.height(); r++){
            for (size_t c = 0; c < m_image.width(); c++){
                const double dx = (double)c - x * w();
                const double dy = (double)r - y * h();
                if (dx * dx + dy * dy <= radius * radius * w() * w()){
                    m_image.pixel(c, r) = (uint32_t)color.round();
                }
            }
        }
    }

    void language_list(size_t row){
        box(0.342, 0.2196 + MENU_ROW_STEP * (double)row, 0.316, 0.072, m_colors.yellow);
        for (size_t c = 0; c < NEW_GAME_LANGUAGES; c++){
            const double y = 0.2456 + MENU_ROW_STEP * (double)c;
            box(0.46, y, 0.08, 0.02, c == row ? FloatPixel(20, 35, 55) : FloatPixel(255, 255, 255));
        }
    }
    void look_picker(std::optional<size_t> highlighted){
        for (size_t look = 0; look < NEW_GAME_LOOKS; look++){
            const double x = LOOK_X[look % LOOK_COLUMNS];
            const double y = LOOK_Y[look / LOOK_COLUMNS];
            if (look == highlighted){
                circle(x, y, 79.5 / 1280, m_colors.yellow);
            }
            circle(x, y, 73.5 / 1280, FloatPixel(223, 227, 233));
            circle(x, y, 50.0 / 1280, FloatPixel(120, 80, 60));
        }
    }
    void ready_menu(size_t row){
        box(0.038, 0.214 + MENU_ROW_STEP * (double)row, 0.248, 0.072, m_colors.yellow);
        box(0.90, 0, 0.10, 0.45, m_colors.banner);
    }

private:
    double w() const{ return (double)m_image.width(); }
    double h() const{ return (double)m_image.height(); }

    const ScreenColors& m_colors;
    ImageRGB32 m_image;
};

}   //  namespace


class Test_NewGameScreens : public UnitTest{
public:
    Test_NewGameScreens()
        : UnitTest("PokemonSV::NewGameScreens")
    {}

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        for (const ScreenColors& colors : screen_colors()){
            for (const auto& [width, height] : {std::pair<size_t, size_t>{1280, 720}, {1920, 1080}}){
                const std::string error = check_screens(colors, width, height);
                if (!error.empty()){
                    return std::string(colors.name) + ", " + std::to_string(height) + "p: " + error;
                }
            }
        }
        const std::string error = check_languages() + check_names();
        if (!error.empty()){
            return error;
        }
        return true;
    }

private:
    static std::string check(const DrawnScreen& drawn, NewGameScreen expected, const std::string& what){
        const NewGameScreen screen = detect_new_game_screen(drawn.image());
        if (screen == expected){
            return "";
        }
        return what + " reads as: " + new_game_screen_name(screen);
    }

    static std::string check_screens(const ScreenColors& colors, size_t width, size_t height){
        std::string error = check(DrawnScreen(colors, width, height), NewGameScreen::NONE, "an empty background");
        for (size_t row = 0; row < NEW_GAME_LANGUAGES && error.empty(); row++){
            DrawnScreen drawn(colors, width, height);
            drawn.language_list(row);
            error = check(drawn, NewGameScreen::LANGUAGE_LIST, "the list of languages");
            if (error.empty() && read_language_list_cursor(drawn.image()) != row){
                error = "wrong language highlighted, not row " + std::to_string(row);
            }
        }
        for (size_t look = 0; look <= NEW_GAME_LOOKS && error.empty(); look++){
            std::optional<size_t> highlighted;
            if (look < NEW_GAME_LOOKS){
                highlighted = look;
            }
            DrawnScreen drawn(colors, width, height);
            drawn.look_picker(highlighted);
            error = check(drawn, NewGameScreen::LOOK_PICKER, "the choice of the look");
            if (error.empty() && read_look_picker_cursor(drawn.image()) != highlighted){
                error = "wrong look highlighted, not " + std::to_string(look);
            }
        }
        for (size_t row = 0; row < READY_MENU_ROWS && error.empty(); row++){
            DrawnScreen drawn(colors, width, height);
            drawn.ready_menu(row);
            error = check(drawn, NewGameScreen::READY_MENU, "the last menu");
            if (error.empty() && read_ready_menu_cursor(drawn.image()) != row){
                error = "wrong row of the last menu highlighted, not " + std::to_string(row);
            }
        }
        return error;
    }

    //  The lists that were seen: on a console in English, Spanish and Simplified Chinese.
    static std::string check_languages(){
        for (size_t console = 0; console < NEW_GAME_LANGUAGES; console++){
            std::vector<Language> list{LANGUAGE_NAMES[console].language};
            for (const LanguageName& name : LANGUAGE_NAMES){
                if (name.language != list[0]){
                    list.emplace_back(name.language);
                }
            }
            for (size_t row = 0; row < list.size(); row++){
                const std::optional<LanguageListRows> rows = language_list_rows(list[row]);
                if (!rows || (rows->first != row && rows->second != row && rows->third != row)){
                    return "a language is not looked for in row " + std::to_string(row);
                }
            }
        }
        if (language_list_rows(Language::None)){
            return "no language has a row";
        }
        const std::pair<Language, std::string> names[] = {
            {Language::English,             "English"},
            {Language::Spanish,             "Espa\xc3\xb1ol (Espa\xc3\xb1" "a)"},
            {Language::French,              "Fran\xc3\xa7" "ais"},
            {Language::German,              "Deutsch"},
            {Language::Italian,             "Italiano"},
            {Language::Japanese,            "\xe6\x97\xa5\xe6\x9c\xac\xe8\xaa\x9e"},
            {Language::Korean,              "\xed\x95\x9c\xea\xb5\xad\xec\x96\xb4"},
            {Language::ChineseSimplified,   "\xe7\xae\x80\xe4\xbd\x93\xe4\xb8\xad\xe6\x96\x87"},
            {Language::ChineseTraditional,  "\xe7\xb9\x81\xe9\xab\x94\xe4\xb8\xad\xe6\x96\x87"},
        };
        for (const auto& [language, name] : names){
            for (const auto& [other, other_name] : names){
                if (is_name_of_language(language, other_name) != (language == other)){
                    return name + " and " + other_name;
                }
            }
        }
        return "";
    }

    static std::string check_names(){
        const std::pair<std::string, std::string> same[] = {
            {"Player", "Player"}, {"Player", "P1ayer"}, {"Player", "Playen"}, {"d", ""}, {"d", "a"},
            {"Oli0", "O1iO"}, {"AIPlaysAll", "AlPlaysAII"}, {"Bo", "80"},
        };
        for (const auto& [name, read] : same){
            if (!may_be_same_name(name, read)){
                return name + " is not taken for " + read;
            }
        }
        const std::pair<std::string, std::string> different[] = {
            {"Player", "Juliana"}, {"Player", "Pla"}, {"d", "Desmond"}, {"AIPlaysAll", "Kosmos"},
        };
        for (const auto& [name, read] : different){
            if (may_be_same_name(name, read)){
                return name + " is taken for " + read;
            }
        }
        if (find_other_keys("Player", "Player") || find_other_keys("Player", "Playen") ||
            find_other_keys("Player", "Plazer") != NameKeys::QWERTZ ||
            find_other_keys("Player", "Plqyer") != NameKeys::AZERTY ||
            find_other_keys("Oliver", "Plqyer")
        ){
            return "the keys of another keyboard";
        }
        return "";
    }
};


void add_tests_NewGameScreens(UnitTestDatabase& database){
    database.add<Test_NewGameScreens>();
}


}
}
}
