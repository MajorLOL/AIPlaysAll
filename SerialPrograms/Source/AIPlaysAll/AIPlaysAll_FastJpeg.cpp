/*  AIPlaysAll - Fast JPEG
 */

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <initializer_list>
#include <memory>
#include <string>
#include <QBuffer>
#include <QImage>
#include <opencv2/core.hpp>
#include <opencv2/imgcodecs.hpp>
#include <opencv2/imgproc.hpp>
#include "Common/Cpp/CpuId/CpuId.h"
#include "CommonFramework/Logging/Logger.h"
#include "AIPlaysAll_FastJpeg.h"
#include "AIPlaysAll_FastJpeg_x64_AVX2.h"

namespace PokemonAutomation{
namespace AIPlaysAll{

#ifdef PA_AutoDispatch_x64_13_Haswell

namespace{


//  The order of the numbers of a block in the file: the row times 8, plus the
//  column.
const uint8_t ZIGZAG[64] = {
     0,  1,  8, 16,  9,  2,  3, 10,
    17, 24, 32, 25, 18, 11,  4,  5,
    12, 19, 26, 33, 40, 48, 41, 34,
    27, 20, 13,  6,  7, 14, 21, 28,
    35, 42, 49, 56, 57, 50, 43, 36,
    29, 22, 15, 23, 30, 37, 44, 51,
    58, 59, 52, 45, 38, 31, 39, 46,
    53, 60, 61, 54, 47, 55, 62, 63,
};

//  The tables of the standard (ITU-T T.81, Annex K), that libjpeg uses as well:
//  how coarse each number is kept at quality 50, for the brightness and for the
//  colors (row by row).
const uint8_t COARSENESS[2][64] = {
    {
        16, 11, 10, 16,  24,  40,  51,  61,
        12, 12, 14, 19,  26,  58,  60,  55,
        14, 13, 16, 24,  40,  57,  69,  56,
        14, 17, 22, 29,  51,  87,  80,  62,
        18, 22, 37, 56,  68, 109, 103,  77,
        24, 35, 55, 64,  81, 104, 113,  92,
        49, 64, 78, 87, 103, 121, 120, 101,
        72, 92, 95, 98, 112, 100, 103,  99,
    },
    {
        17, 18, 24, 47, 99, 99, 99, 99,
        18, 21, 26, 66, 99, 99, 99, 99,
        24, 26, 56, 99, 99, 99, 99, 99,
        47, 66, 99, 99, 99, 99, 99, 99,
        99, 99, 99, 99, 99, 99, 99, 99,
        99, 99, 99, 99, 99, 99, 99, 99,
        99, 99, 99, 99, 99, 99, 99, 99,
        99, 99, 99, 99, 99, 99, 99, 99,
    },
};

//  And its codes: how many there are of 1 to 16 bits, and what they stand for.
const uint8_t DC_LENGTHS[2][16] = {
    {0, 1, 5, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0},
    {0, 3, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0},
};
const uint8_t DC_VALUES[12] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11};
const uint8_t AC_LENGTHS[2][16] = {
    {0, 2, 1, 3, 3, 2, 4, 3, 5, 5, 4, 4, 0, 0, 1, 0x7D},
    {0, 2, 1, 2, 4, 4, 3, 4, 7, 5, 4, 4, 0, 1, 2, 0x77},
};
const uint8_t AC_VALUES[2][162] = {
    {
        0x01, 0x02, 0x03, 0x00, 0x04, 0x11, 0x05, 0x12, 0x21, 0x31, 0x41, 0x06, 0x13, 0x51, 0x61, 0x07,
        0x22, 0x71, 0x14, 0x32, 0x81, 0x91, 0xA1, 0x08, 0x23, 0x42, 0xB1, 0xC1, 0x15, 0x52, 0xD1, 0xF0,
        0x24, 0x33, 0x62, 0x72, 0x82, 0x09, 0x0A, 0x16, 0x17, 0x18, 0x19, 0x1A, 0x25, 0x26, 0x27, 0x28,
        0x29, 0x2A, 0x34, 0x35, 0x36, 0x37, 0x38, 0x39, 0x3A, 0x43, 0x44, 0x45, 0x46, 0x47, 0x48, 0x49,
        0x4A, 0x53, 0x54, 0x55, 0x56, 0x57, 0x58, 0x59, 0x5A, 0x63, 0x64, 0x65, 0x66, 0x67, 0x68, 0x69,
        0x6A, 0x73, 0x74, 0x75, 0x76, 0x77, 0x78, 0x79, 0x7A, 0x83, 0x84, 0x85, 0x86, 0x87, 0x88, 0x89,
        0x8A, 0x92, 0x93, 0x94, 0x95, 0x96, 0x97, 0x98, 0x99, 0x9A, 0xA2, 0xA3, 0xA4, 0xA5, 0xA6, 0xA7,
        0xA8, 0xA9, 0xAA, 0xB2, 0xB3, 0xB4, 0xB5, 0xB6, 0xB7, 0xB8, 0xB9, 0xBA, 0xC2, 0xC3, 0xC4, 0xC5,
        0xC6, 0xC7, 0xC8, 0xC9, 0xCA, 0xD2, 0xD3, 0xD4, 0xD5, 0xD6, 0xD7, 0xD8, 0xD9, 0xDA, 0xE1, 0xE2,
        0xE3, 0xE4, 0xE5, 0xE6, 0xE7, 0xE8, 0xE9, 0xEA, 0xF1, 0xF2, 0xF3, 0xF4, 0xF5, 0xF6, 0xF7, 0xF8,
        0xF9, 0xFA,
    },
    {
        0x00, 0x01, 0x02, 0x03, 0x11, 0x04, 0x05, 0x21, 0x31, 0x06, 0x12, 0x41, 0x51, 0x07, 0x61, 0x71,
        0x13, 0x22, 0x32, 0x81, 0x08, 0x14, 0x42, 0x91, 0xA1, 0xB1, 0xC1, 0x09, 0x23, 0x33, 0x52, 0xF0,
        0x15, 0x62, 0x72, 0xD1, 0x0A, 0x16, 0x24, 0x34, 0xE1, 0x25, 0xF1, 0x17, 0x18, 0x19, 0x1A, 0x26,
        0x27, 0x28, 0x29, 0x2A, 0x35, 0x36, 0x37, 0x38, 0x39, 0x3A, 0x43, 0x44, 0x45, 0x46, 0x47, 0x48,
        0x49, 0x4A, 0x53, 0x54, 0x55, 0x56, 0x57, 0x58, 0x59, 0x5A, 0x63, 0x64, 0x65, 0x66, 0x67, 0x68,
        0x69, 0x6A, 0x73, 0x74, 0x75, 0x76, 0x77, 0x78, 0x79, 0x7A, 0x82, 0x83, 0x84, 0x85, 0x86, 0x87,
        0x88, 0x89, 0x8A, 0x92, 0x93, 0x94, 0x95, 0x96, 0x97, 0x98, 0x99, 0x9A, 0xA2, 0xA3, 0xA4, 0xA5,
        0xA6, 0xA7, 0xA8, 0xA9, 0xAA, 0xB2, 0xB3, 0xB4, 0xB5, 0xB6, 0xB7, 0xB8, 0xB9, 0xBA, 0xC2, 0xC3,
        0xC4, 0xC5, 0xC6, 0xC7, 0xC8, 0xC9, 0xCA, 0xD2, 0xD3, 0xD4, 0xD5, 0xD6, 0xD7, 0xD8, 0xD9, 0xDA,
        0xE2, 0xE3, 0xE4, 0xE5, 0xE6, 0xE7, 0xE8, 0xE9, 0xEA, 0xF2, 0xF3, 0xF4, 0xF5, 0xF6, 0xF7, 0xF8,
        0xF9, 0xFA,
    },
};


//  The coarseness at this quality, as libjpeg works it out.
void coarseness_at(int quality, uint8_t (&table)[2][64]){
    quality = std::clamp(quality, 1, 100);
    const int scale = quality < 50 ? 5000 / quality : 200 - 2 * quality;
    for (int kind = 0; kind < 2; kind++){
        for (int c = 0; c < 64; c++){
            table[kind][c] = (uint8_t)std::clamp((COARSENESS[kind][c] * scale + 50) / 100, 1, 255);
        }
    }
}

//  The codes: each one follows from the one before.
void make_codes(const uint8_t (&lengths)[16], const uint8_t* values, uint32_t* codes){
    uint32_t code = 0;
    for (int length = 1; length <= 16; length++){
        for (int c = 0; c < lengths[length - 1]; c++){
            codes[*values++] = code << 8 | (uint32_t)length;
            code++;
        }
        code <<= 1;
    }
}

void make_tables(const uint8_t (&coarseness)[2][64], FastJpegTables& tables){
    std::memset(&tables, 0, sizeof(tables));
    for (int c = 0; c < 64; c++){
        const int row = ZIGZAG[c] / 8;
        const int column = ZIGZAG[c] % 8;
        const int place = column * 8 + row;
        tables.place[c] = (uint8_t)place;
        tables.order[place] = (uint8_t)c;
    }
    //  What the transform leaves to be done, and the 32768 (brightness) and the
    //  4 x 32768 (colors, of four pixels) that the pixels were multiplied by.
    double left[8];
    for (int c = 0; c < 8; c++){
        left[c] = c == 0 ? 1.0 : std::cos(c * 3.14159265358979323846 / 16) * std::sqrt(2.0);
    }
    for (int kind = 0; kind < 2; kind++){
        const double pixels = kind == 0 ? 32768.0 : 4 * 32768.0;
        for (int row = 0; row < 8; row++){
            for (int column = 0; column < 8; column++){
                tables.scale[kind][column * 8 + row] = (float)(
                    1.0 / (coarseness[kind][row * 8 + column] * left[row] * left[column] * 8 * pixels)
                );
            }
        }
        make_codes(DC_LENGTHS[kind], DC_VALUES, tables.dc[kind]);
        make_codes(AC_LENGTHS[kind], AC_VALUES[kind], tables.ac[kind]);
    }
}


//  Everything in the file before the picture itself.
std::vector<uint8_t> make_header(int width, int height, const uint8_t (&coarseness)[2][64]){
    std::vector<uint8_t> out = {
        0xFF, 0xD8,
        0xFF, 0xE0, 0, 16, 'J', 'F', 'I', 'F', 0, 1, 1, 0, 0, 1, 0, 1, 0, 0,
    };
    auto add = [&](std::initializer_list<int> bytes){
        for (int byte : bytes){
            out.push_back((uint8_t)byte);
        }
    };
    for (int kind = 0; kind < 2; kind++){
        add({0xFF, 0xDB, 0, 67, kind});
        for (int c = 0; c < 64; c++){
            out.push_back(coarseness[kind][ZIGZAG[c]]);
        }
    }
    //  8 bits, the size, and three parts: brightness, blue and red. The colors
    //  once for each 2 x 2 pixels.
    add({0xFF, 0xC0, 0, 17, 8, height >> 8, height & 255, width >> 8, width & 255, 3});
    add({1, 0x22, 0, 2, 0x11, 1, 3, 0x11, 1});
    for (int kind = 0; kind < 2; kind++){
        add({0xFF, 0xC4, 0, 19 + 12, kind});
        out.insert(out.end(), DC_LENGTHS[kind], DC_LENGTHS[kind] + 16);
        out.insert(out.end(), DC_VALUES, DC_VALUES + 12);
        add({0xFF, 0xC4, 0, 19 + 162, 0x10 | kind});
        out.insert(out.end(), AC_LENGTHS[kind], AC_LENGTHS[kind] + 16);
        out.insert(out.end(), AC_VALUES[kind], AC_VALUES[kind] + 162);
    }
    add({0xFF, 0xDA, 0, 12, 3, 1, 0x00, 2, 0x11, 3, 0x11, 0, 63, 0});
    return out;
}


std::vector<uint8_t> encode(const uint32_t* pixels, size_t bytes_per_row, int width, int height, int quality){
    uint8_t coarseness[2][64];
    coarseness_at(quality, coarseness);
    FastJpegTables tables;
    make_tables(coarseness, tables);
    const std::vector<uint8_t> header = make_header(width, height, coarseness);

    //  Not a vector: that would write zeros in all of it first.
    const size_t row_bytes = (size_t)(width + 15) / 16 * FAST_JPEG_BYTES_PER_16 + 64;
    size_t room = std::max(row_bytes * 2, (size_t)width * height / 2);
    std::unique_ptr<uint8_t[]> buffer(new uint8_t[room]);
    size_t used = 0;
    FastJpegState state;
    for (int y = 0; y < height; y += 16){
        if (room - used < row_bytes){
            const size_t more = room * 2;
            std::unique_ptr<uint8_t[]> larger(new uint8_t[more]);
            std::memcpy(larger.get(), buffer.get(), used);
            buffer = std::move(larger);
            room = more;
        }
        used = (size_t)(fast_jpeg_rows_x64_AVX2(
            (const uint8_t*)pixels + (size_t)y * bytes_per_row, bytes_per_row, width, height - y,
            tables, state, buffer.get() + used
        ) - buffer.get());
    }
    std::vector<uint8_t> jpeg;
    jpeg.reserve(header.size() + used + 16);
    jpeg.insert(jpeg.end(), header.begin(), header.end());
    jpeg.insert(jpeg.end(), buffer.get(), buffer.get() + used);
    //  The bits that are left, filled up with ones, and the end of the file.
    state.bits = state.bits << 7 | 0x7F;
    for (state.count += 7; state.count >= 8;){
        state.count -= 8;
        const uint8_t byte = (uint8_t)(state.bits >> state.count);
        jpeg.push_back(byte);
        if (byte == 0xFF){
            jpeg.push_back(0);
        }
    }
    jpeg.push_back(0xFF);
    jpeg.push_back(0xD9);
    return jpeg;
}


//  A small picture, read back by OpenCV: is this computer's first JPEG right?
//  The video for error reports depends on it.
bool first_one_is_right(){
    const int WIDTH = 70;
    const int HEIGHT = 45;
    std::vector<uint32_t> pixels((size_t)WIDTH * HEIGHT);
    for (int y = 0; y < HEIGHT; y++){
        for (int x = 0; x < WIDTH; x++){
            const uint32_t red = (uint32_t)(x * 255 / WIDTH);
            const uint32_t green = (uint32_t)(y * 255 / HEIGHT);
            const uint32_t blue = (uint32_t)((x / 16 + y / 16) % 2 * 160 + 40);
            pixels[(size_t)y * WIDTH + x] = 0xFF000000u | red << 16 | green << 8 | blue;
        }
    }
    bool right = false;
    std::string why = "OpenCV cannot read it";
    try{
        const std::vector<uint8_t> jpeg = encode(pixels.data(), (size_t)WIDTH * 4, WIDTH, HEIGHT, 90);
        const cv::Mat back = cv::imdecode(jpeg, cv::IMREAD_COLOR);
        if (back.rows == HEIGHT && back.cols == WIDTH && back.type() == CV_8UC3){
            double sum = 0;
            for (int y = 0; y < HEIGHT; y++){
                const uint8_t* row = back.ptr<uint8_t>(y);
                for (int x = 0; x < WIDTH; x++){
                    const uint32_t pixel = pixels[(size_t)y * WIDTH + x];
                    sum += std::abs((int)row[3 * x + 0] - (int)(pixel & 255));
                    sum += std::abs((int)row[3 * x + 1] - (int)(pixel >> 8 & 255));
                    sum += std::abs((int)row[3 * x + 2] - (int)(pixel >> 16 & 255));
                }
            }
            const double mean = sum / (3.0 * WIDTH * HEIGHT);
            right = mean < 6;
            why = "its colors are " + std::to_string(mean) + " off";
        }
    }catch (const std::exception& e){
        why = e.what();
    }
    if (!right){
        global_logger_tagged().log("Fast JPEG: not used, the first picture is not right (" + why + ").", COLOR_RED);
    }
    return right;
}


}

bool fast_jpeg(
    const uint32_t* pixels, size_t bytes_per_row, int width, int height,
    int quality, std::vector<uint8_t>& jpeg
){
    if (pixels == nullptr || width <= 0 || height <= 0 || width > 65500 || height > 65500){
        return false;
    }
    if (!CPU_CAPABILITY_CURRENT.OK_13_Haswell){
        return false;
    }
    static const bool RIGHT = first_one_is_right();
    if (!RIGHT){
        return false;
    }
    jpeg = encode(pixels, bytes_per_row, width, height, quality);
    return true;
}

#else

bool fast_jpeg(const uint32_t*, size_t, int, int, int, std::vector<uint8_t>&){
    return false;
}

#endif


QByteArray jpeg_of(const QImage& image, int quality){
    if (image.isNull()){
        return QByteArray();
    }
    if (image.format() == QImage::Format_RGB32 || image.format() == QImage::Format_ARGB32){
        std::vector<uint8_t> jpeg;
        if (fast_jpeg(
            (const uint32_t*)image.constBits(), (size_t)image.bytesPerLine(),
            image.width(), image.height(), quality, jpeg
        )){
            return QByteArray((const char*)jpeg.data(), (qsizetype)jpeg.size());
        }
    }
    QByteArray jpeg;
    QBuffer buffer(&jpeg);
    if (!buffer.open(QIODevice::WriteOnly) || !image.save(&buffer, "JPG", quality)){
        return QByteArray();
    }
    return jpeg;
}


int fast_jpeg_tests(Logger& logger){
    int checks = 0;
    int wrong = 0;
    auto check = [&](bool fine, const std::string& what){
        checks++;
        if (!fine){
            wrong++;
            logger.log("Fast JPEG test: FAILED: " + what, COLOR_RED);
        }
    };
    //  A picture from a function that gives the color of each place.
    auto draw = [](int width, int height, const std::function<QRgb(int x, int y)>& color){
        QImage image(width, height, QImage::Format_RGB32);
        for (int y = 0; y < height; y++){
            QRgb* row = (QRgb*)image.scanLine(y);
            for (int x = 0; x < width; x++){
                row[x] = color(x, y) | 0xFF000000u;
            }
        }
        return image;
    };
    //  The same picture for OpenCV: without the byte that does not count.
    auto to_bgr = [](const QImage& image){
        cv::Mat bgra(image.height(), image.width(), CV_8UC4, (void*)image.constBits(), (size_t)image.bytesPerLine());
        cv::Mat bgr;
        cv::cvtColor(bgra, bgr, cv::COLOR_BGRA2BGR);
        return bgr;
    };
    //  How much two pictures are alike, in dB: 0 when they have not the same size.
    auto alike = [](const cv::Mat& a, const cv::Mat& b){
        return a.empty() || a.size() != b.size() || a.type() != b.type() ? 0. : cv::PSNR(a, b);
    };
    uint32_t seed = 12345;
    auto next_random = [&]{
        seed = seed * 1664525u + 1013904223u;
        return seed >> 8;
    };
    auto fade = [](int width, int height){
        return [=](int x, int y){
            return qRgb(x * 255 / width, y * 255 / height, (x + y) * 3 % 256);
        };
    };
    //  Like a game: flat colors with sharp edges.
    auto tiles = [](int x, int y){
        const int kind = (x / 48 * 7 + y / 48 * 13) % 5;
        const bool line = x % 48 < 3 || y % 48 < 3 || (kind == 3 && (x / 6 + y / 6) % 2 == 0);
        const QRgb colors[5] = {qRgb(120, 200, 80), qRgb(72, 144, 232), qRgb(248, 224, 168), qRgb(200, 64, 56), qRgb(248, 248, 248)};
        return line ? qRgb(40, 48, 64) : colors[kind];
    };

    {
        const QImage image = draw(64, 64, tiles);
        std::vector<uint8_t> jpeg;
        if (!fast_jpeg((const uint32_t*)image.constBits(), (size_t)image.bytesPerLine(), 64, 64, 80, jpeg)){
#ifdef PA_AutoDispatch_x64_13_Haswell
            check(!CPU_CAPABILITY_CURRENT.OK_13_Haswell, "this processor has AVX2, and it is not used");
#endif
            const QByteArray other = jpeg_of(image, 80);
            check(QImage::fromData(other, "JPG").size() == image.size(), "without AVX2 the library makes the picture");
            logger.log("Fast JPEG test: this processor has no AVX2, the library makes the pictures.");
            return wrong;
        }
    }

    struct Picture{
        std::string name;
        QImage image;
    };
    std::vector<Picture> pictures;
    for (const QSize& size : {QSize(1, 1), QSize(1, 40), QSize(40, 1), QSize(15, 17), QSize(16, 16), QSize(17, 15), QSize(33, 48)}){
        pictures.push_back({
            std::to_string(size.width()) + " x " + std::to_string(size.height()),
            draw(size.width(), size.height(), fade(size.width(), size.height()))
        });
    }
    pictures.push_back({"noise", draw(211, 123, [&](int, int){ return (QRgb)next_random(); })});
    pictures.push_back({"black and white dots", draw(64, 97, [](int x, int y){ return (x ^ y) & 1 ? qRgb(255, 255, 255) : qRgb(0, 0, 0); })});
    pictures.push_back({"white", draw(50, 50, [](int, int){ return qRgb(255, 255, 255); })});
    pictures.push_back({"black", draw(50, 50, [](int, int){ return qRgb(0, 0, 0); })});
    pictures.push_back({"a game", draw(640, 361, tiles)});

    double least = 1000;
    for (const Picture& picture : pictures){
        const QImage& image = picture.image;
        const cv::Mat bgr = to_bgr(image);
        for (int quality : {1, 10, 50, 80, 95, 100}){
            const std::string what = picture.name + " at quality " + std::to_string(quality);
            std::vector<uint8_t> jpeg;
            check(
                fast_jpeg((const uint32_t*)image.constBits(), (size_t)image.bytesPerLine(), image.width(), image.height(), quality, jpeg),
                what + ": it is made"
            );
            std::vector<uint8_t> library;
            cv::imencode(".jpg", bgr, library, {cv::IMWRITE_JPEG_QUALITY, quality});
            const cv::Mat back = cv::imdecode(jpeg, cv::IMREAD_COLOR);
            const cv::Mat library_back = cv::imdecode(library, cv::IMREAD_COLOR);
            const double mine = alike(back, bgr);
            const double theirs = alike(library_back, bgr);
            check(mine > 0, what + ": OpenCV reads it");
            //  A picture of a few pixels differs more, by chance.
            const double less = image.width() * image.height() < 2000 ? 2.5 : 0.6;
            check(mine > theirs - less, what + ": as good as the library's (" + std::to_string(mine) + " and " + std::to_string(theirs) + " dB)");
            least = std::min(least, mine - theirs);
            check(
                jpeg.size() < library.size() * 11 / 10 + 40,
                what + ": not larger than the library's (" + std::to_string(jpeg.size()) + " and " + std::to_string(library.size()) + " bytes)"
            );
            const QImage qt = QImage::fromData(jpeg.data(), (int)jpeg.size(), "JPG").convertToFormat(QImage::Format_RGB32);
            check(qt.size() == image.size() && alike(to_bgr(qt), back) > 35, what + ": Qt reads the same picture");
        }
    }

    //  A part of a picture: its rows are further apart, and it begins anywhere.
    {
        const QImage whole = pictures.back().image;
        const QRect part(13, 7, 321, 203);
        const QImage copy = whole.copy(part);
        std::vector<uint8_t> a;
        std::vector<uint8_t> b;
        fast_jpeg((const uint32_t*)whole.constScanLine(part.y()) + part.x(), (size_t)whole.bytesPerLine(), part.width(), part.height(), 80, a);
        fast_jpeg((const uint32_t*)copy.constBits(), (size_t)copy.bytesPerLine(), copy.width(), copy.height(), 80, b);
        check(!a.empty() && a == b, "a part of a picture is the same as a copy of that part");
    }
    //  The byte that does not count.
    {
        QImage image = pictures.back().image;
        const QByteArray before = jpeg_of(image, 80);
        for (int y = 0; y < image.height(); y++){
            QRgb* row = (QRgb*)image.scanLine(y);
            for (int x = 0; x < image.width(); x++){
                row[x] = (row[x] & 0x00FFFFFFu) | next_random() << 24;
            }
        }
        check(!before.isEmpty() && jpeg_of(image, 80) == before, "the fourth byte of a pixel does not count");
        //  Other kinds of QImage go to Qt.
        const QByteArray other = jpeg_of(image.convertToFormat(QImage::Format_RGB888), 80);
        check(QImage::fromData(other, "JPG").size() == image.size(), "a QImage of another kind is made JPEG too");
        check(jpeg_of(QImage(), 80).isEmpty(), "no picture, no JPEG");
    }
    {
        std::vector<uint8_t> jpeg;
        const uint32_t pixel = 0;
        check(!fast_jpeg(&pixel, 4, 0, 1, 80, jpeg) && !fast_jpeg(&pixel, 4, 1, -1, 80, jpeg) && !fast_jpeg(nullptr, 4, 1, 1, 80, jpeg), "a picture without a size is refused");
    }

    //  How long the picture of an error video takes, for the log.
    {
        const QImage image = draw(1280, 720, tiles);
        const cv::Mat bgr = to_bgr(image);
        auto quickest = [](const std::function<void()>& work){
            double best = 1e9;
            for (int c = 0; c < 6; c++){
                const auto start = std::chrono::steady_clock::now();
                work();
                best = std::min(best, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count());
            }
            return best;
        };
        std::vector<uint8_t> out;
        const double mine = quickest([&]{
            fast_jpeg((const uint32_t*)image.constBits(), (size_t)image.bytesPerLine(), image.width(), image.height(), 80, out);
        });
        const double theirs = quickest([&]{
            cv::imencode(".jpg", bgr, out, {cv::IMWRITE_JPEG_QUALITY, 80});
        });
        logger.log(
            "Fast JPEG test: 1280 x 720 takes " + std::to_string(mine) + " ms, OpenCV's library " + std::to_string(theirs) +
            " ms. The least good picture differs " + std::to_string(least) + " dB from the library's."
        );
    }
    logger.log(
        "Fast JPEG test: " + std::to_string(checks - wrong) + " of " + std::to_string(checks) + " checks passed.",
        wrong == 0 ? COLOR_BLUE : COLOR_RED
    );
    return wrong;
}


}
}
