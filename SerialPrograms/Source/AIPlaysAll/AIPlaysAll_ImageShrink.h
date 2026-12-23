/*  AIPlaysAll Image Shrink
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  A picture made narrower for the screen, cheaply: the picture of the
 *  capture card on the programs page, 15 times a second. Qt's smooth scaling
 *  took about 6 ms of processor for a 1080p frame (spread over Qt's pool of
 *  threads: "Thread (pooled)" 9% of the whole PC in "where the processor
 *  goes", 9 December 2026); this takes about 1.5 ms: halved with OpenCV's
 *  area average while it is more than twice as wide, then bilinear. For a
 *  picture that is shown, not looked at by a program.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_ImageShrink_H
#define PokemonAutomation_AIPlaysAll_ImageShrink_H

#include <QImage>
#include <QSize>
#include <QStringList>

namespace PokemonAutomation{
namespace AIPlaysAll{


//  "image" made "width" wide (the height follows), in a picture of its own.
//  No narrower than it is: then "image" itself is given back (which may
//  share its pixels with something else: copy() it when that matters).
QImage shrink_to_width(const QImage& image, int width);
//  The same with both sizes, neither larger than the image's.
QImage shrink_to(const QImage& image, const QSize& size);

int image_shrink_tests(QStringList& report);


}
}
#endif
