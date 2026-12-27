/*  Number Pad Reader
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 */

#include <cmath>
#include <algorithm>
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/ImageTools/ImageStats.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "CommonFramework/Language.h"
#include "CommonTools/OCR/OCR_PaddleOCR.h"
#include "ML/Inference/ML_PaddleOCRPipeline.h"
#include "NintendoSwitch_NumberPadReader.h"

namespace PokemonAutomation{
namespace NintendoSwitch{

namespace{

//  The middle of the keys, measured on a picture of 1920 x 1080.
constexpr double WIDTH = 1920;
constexpr double HEIGHT = 1080;
constexpr double KEY_X[] = {678, 960, 1241};
constexpr double KEY_Y[] = {627, 723, 819, 915};

//  From the middle of a key to the border of the cursor around it.
constexpr double BORDER_X = 140;
constexpr double BORDER_Y = 48;

struct Key{
    char digit;
    size_t row;
    size_t col;
};
constexpr Key KEYS[] = {
    {'1', 0, 0}, {'2', 0, 1}, {'3', 0, 2},
    {'4', 1, 0}, {'5', 1, 1}, {'6', 1, 2},
    {'7', 2, 0}, {'8', 2, 1}, {'9', 2, 2},
                 {'0', 3, 1},
};

ImageFloatBox box_around(double x, double y, double half_width, double half_height){
    return ImageFloatBox(
        (x - half_width) / WIDTH, (y - half_height) / HEIGHT,
        2 * half_width / WIDTH, 2 * half_height / HEIGHT
    );
}

//  The keys and what is between them have one grey each, dark or light.
bool is_flat_grey(const ImageStats& stats){
    const FloatPixel& color = stats.average;
    return stats.stddev.sum() <= 15
        && std::abs(color.r - color.g) <= 14
        && std::abs(color.g - color.b) <= 14;
}
double brightness(const FloatPixel& color){
    return color.sum() / 3;
}

//  The cursor goes from blue, about (30, 160, 220), to cyan, about (115, 245, 250).
//  Everything else on the pad is grey.
bool is_cursor_color(uint32_t pixel){
    const int red = (pixel >> 16) & 0xff;
    const int green = (pixel >> 8) & 0xff;
    const int blue = pixel & 0xff;
    return green > 100 && blue > 150 && green - red > 50 && blue - red > 80;
}

//  How much of the length of an edge has the cursor's color.
double cursor_share(const ImageViewRGB32& screen, const ImageFloatBox& edge, bool horizontal){
    const ImageViewRGB32 image = extract_box_reference(screen, edge);
    const size_t length = horizontal ? image.width() : image.height();
    const size_t depth = horizontal ? image.height() : image.width();
    size_t found = 0;
    for (size_t along = 0; along < length; along++){
        for (size_t across = 0; across < depth; across++){
            if (is_cursor_color(horizontal ? image.pixel(along, across) : image.pixel(across, along))){
                found++;
                break;
            }
        }
    }
    return length == 0 ? 0 : (double)found / (double)length;
}

//  Keys next to each other share an edge, so all four edges count.
bool cursor_is_around(const ImageViewRGB32& screen, double x, double y){
    constexpr double DEPTH = 8;
    constexpr double SHARE = 0.7;
    return cursor_share(screen, box_around(x, y - BORDER_Y, BORDER_X - 20, DEPTH), true) >= SHARE
        && cursor_share(screen, box_around(x, y + BORDER_Y, BORDER_X - 20, DEPTH), true) >= SHARE
        && cursor_share(screen, box_around(x - BORDER_X, y, DEPTH, BORDER_Y - 15), false) >= SHARE
        && cursor_share(screen, box_around(x + BORDER_X, y, DEPTH, BORDER_Y - 15), false) >= SHARE;
}

}


std::optional<NumberPad> read_number_pad(const ImageViewRGB32& screen){
    if (screen.width() < 640 || screen.height() < 360){
        return std::nullopt;
    }

    //  Left and right of the 0 there is no key.
    double background = 0;
    for (size_t col : {0, 2}){
        const ImageStats stats = image_stats(extract_box_reference(screen, box_around(KEY_X[col], KEY_Y[3], 90, 25)));
        if (!is_flat_grey(stats)){
            return std::nullopt;
        }
        background += brightness(stats.average) / 2;
    }
    const bool dark = background >= 40 && background <= 125;
    const bool light = background >= 205;
    if (!dark && !light){
        return std::nullopt;
    }

    NumberPad ret;
    size_t cursors = 0;
    for (const Key& key : KEYS){
        const double x = KEY_X[key.col];
        const double y = KEY_Y[key.row];
        //  Next to the digit the key is empty. The key under the cursor has
        //  another grey, with some blue.
        const bool cursor = cursor_is_around(screen, x, y);
        for (double side : {-80., 80.}){
            const ImageStats stats = image_stats(extract_box_reference(screen, box_around(x + side, y, 30, 25)));
            if (cursor ? stats.stddev.sum() > 15 : !is_flat_grey(stats)){
                return std::nullopt;
            }
            if (std::abs(brightness(stats.average) - background) > 45){
                return std::nullopt;
            }
        }
        const ImageStats digit = image_stats(extract_box_reference(screen, box_around(x, y, 24, 30)));
        const double difference = brightness(digit.average) - background;
        if (digit.stddev.sum() < 60 || (dark ? difference < 5 : difference > -5)){
            return std::nullopt;
        }
        if (cursor){
            ret.cursor = key.digit;
            cursors++;
        }
    }
    if (cursors > 1){
        ret.cursor = 0;
    }
    return ret;
}


std::string number_pad_digits(const std::string& line){
    std::string ret;
    for (char ch : line){
        if (ch >= '0' && ch <= '9'){
            ret += ch;
        }else if (ch == 'O' || ch == 'o'){
            ret += '0';
        }else if (ch == 'I' || ch == 'l'){
            ret += '1';
        }else if (ch != ' ' && ch != '|'){      //  (the text cursor behind the last digit)
            return "";
        }
    }
    return ret;
}

std::string read_number_pad_text(const ImageViewRGB32& screen){
    //  From below the question to the count of the digits.
    const ImageViewRGB32 field = extract_box_reference(screen, ImageFloatBox(0.05, 0.16, 0.90, 0.20));
    std::string ret;
    for (const ML::PaddleOCRTextResult& line : OCR::ensure_paddle_ocr_instance(Language::English).detect_and_recognize(Language::English, field)){
        const std::string digits = number_pad_digits(line.text);
        if (digits.size() > ret.size()){
            ret = digits;
        }
    }
    return ret;
}



}
}
