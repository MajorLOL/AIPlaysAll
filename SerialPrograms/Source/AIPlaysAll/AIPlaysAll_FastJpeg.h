/*  AIPlaysAll - Fast JPEG
 *
 *  Pictures made JPEG in a small part of the time.
 *
 *  OpenCV and Qt both carry libjpeg-turbo, but their libraries for Windows are
 *  made without its fast code (OpenCV says so itself: "JPEG: build-libjpeg-turbo,
 *  SIMD Support: NO"). A picture of 1280 x 720 took it 13 ms, the largest part
 *  of the video that is kept for error reports, and of the picture for OBS.
 *
 *  This makes the same kind of file (baseline, the colors at half the size, the
 *  standard tables, the same quality numbers) with AVX2, 8 numbers at a time.
 *  Any program reads it. On a processor without AVX2 the library does it.
 *
 *  AIPlaysAll_FastJpeg_x64_AVX2.h: the part with AVX2.
 */

#ifndef PokemonAutomation_AIPlaysAll_FastJpeg_H
#define PokemonAutomation_AIPlaysAll_FastJpeg_H

#include <stddef.h>
#include <stdint.h>
#include <vector>
#include <QByteArray>

class QImage;

namespace PokemonAutomation{
    class Logger;
namespace AIPlaysAll{


//  The picture as a JPEG file. "pixels": blue, green, red and a byte that does
//  not count for each pixel (QImage::Format_RGB32, ImageRGB32). "quality": 1 to
//  100, as libjpeg counts it.
//
//  False, and nothing in "jpeg", when this computer cannot do it (no AVX2, or
//  its first picture did not come out right): then the library has to.
bool fast_jpeg(
    const uint32_t* pixels, size_t bytes_per_row, int width, int height,
    int quality, std::vector<uint8_t>& jpeg
);

//  The same for a QImage, with Qt's own when this cannot do it. Empty when that
//  fails too.
QByteArray jpeg_of(const QImage& image, int quality);


//  Pictures of many sizes and kinds: does OpenCV read them, and Qt, and are they
//  as good as the library's? The number of things that went wrong.
int fast_jpeg_tests(Logger& logger);


}
}
#endif
