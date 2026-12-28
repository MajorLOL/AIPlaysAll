/*  PokemonSwSh AutoStory: measuring parts of a frame
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  What the readers of the story share. All places and sizes are in pixels of
 *  1920 x 1080, whatever the size of the frame is.
 *
 */

#ifndef PokemonAutomation_PokemonSwSh_AutoStoryImage_H
#define PokemonAutomation_PokemonSwSh_AutoStoryImage_H

#include <stdint.h>
#include <functional>
#include <vector>
#include "Common/Cpp/Color.h"
#include "CommonFramework/ImageTools/ImageStats.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{
namespace StoryImage{


constexpr int FRAME_WIDTH = 1920;
constexpr int FRAME_HEIGHT = 1080;

struct Box{
    int x;
    int y;
    int w;
    int h;
};

ImageViewRGB32 part(const ImageViewRGB32& frame, const Box& box);
ImageStats stats(const ImageViewRGB32& frame, const Box& box);

inline bool all_at_least(const FloatPixel& color, double limit){
    return color.r >= limit && color.g >= limit && color.b >= limit;
}
inline bool all_at_most(const FloatPixel& color, double limit){
    return color.r <= limit && color.g <= limit && color.b <= limit;
}
inline bool between(double value, double low, double high){
    return low <= value && value <= high;
}

//  How much of the box passes the test, 0 to 1.
double share(const ImageViewRGB32& frame, const Box& box, const std::function<bool(Color pixel)>& test);

//  How light something has to be to be white in this frame: "usual", or less when nothing in the
//  frame is that light: then a "fraction" of the lightest grey there is. The game's white is 253
//  of 255, 225 to 227 on a dark capture card (MYPIN), and 193 to 195 there when the picture was
//  cut off at 215 before. It is never less than 185.
double white_limit(const ImageViewRGB32& frame, double usual, double fraction = 0.95);


//  Pixels of one color that touch each other (left, right, up and down).
struct Blob{
    //  Its box in the frame.
    double x = 0;
    double y = 0;
    double w = 0;
    double h = 0;
    //  Its number of pixels.
    double area = 0;

    double fill() const{
        return w * h > 0 ? area / (w * h) : 0;
    }
    double center_x() const{
        return x + w / 2;
    }
    double center_y() const{
        return y + h / 2;
    }
};

//  The blobs of at least "min_area" pixels, whose pixels have each of their
//  channels in the range from "min" to "max" (0xffRRGGBB).
std::vector<Blob> find_blobs(
    const ImageViewRGB32& frame, const Box& box,
    uint32_t min, uint32_t max, double min_area
);



}
}
}
}
#endif
