/*  PokemonSwSh AutoStory: measuring parts of a frame
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <stddef.h>
#include <algorithm>
#include <array>
#include <opencv2/core.hpp>
#include <opencv2/imgproc.hpp>
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "PokemonSwSh_AutoStoryImage.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{
namespace StoryImage{


ImageViewRGB32 part(const ImageViewRGB32& frame, const Box& box){
    return extract_box_reference(
        frame,
        ImageFloatBox(
            box.x / (double)FRAME_WIDTH, box.y / (double)FRAME_HEIGHT,
            box.w / (double)FRAME_WIDTH, box.h / (double)FRAME_HEIGHT
        )
    );
}
ImageStats stats(const ImageViewRGB32& frame, const Box& box){
    return image_stats(part(frame, box));
}

double share(const ImageViewRGB32& frame, const Box& box, const std::function<bool(Color pixel)>& test){
    const ImageViewRGB32 image = part(frame, box);
    size_t passed = 0;
    for (size_t y = 0; y < image.height(); y++){
        for (size_t x = 0; x < image.width(); x++){
            passed += test(Color(image.pixel(x, y)));
        }
    }
    const size_t total = image.width() * image.height();
    return total == 0 ? 0 : (double)passed / (double)total;
}

double white_limit(const ImageViewRGB32& frame, double usual, double fraction){
    //  A few light pixels alone do not count: 10 of the 130,000 looked at.
    constexpr size_t ENOUGH = 10;
    std::array<size_t, 256> counts{};
    const size_t step = std::max<size_t>(frame.height() / 270, 1);
    for (size_t y = 0; y < frame.height(); y += step){
        for (size_t x = 0; x < frame.width(); x += step){
            const Color pixel(frame.pixel(x, y));
            counts[std::min({pixel.red(), pixel.green(), pixel.blue()})]++;
        }
    }
    size_t lightest = counts.size() - 1;
    for (size_t seen = counts[lightest]; lightest > 0 && seen < ENOUGH; seen += counts[lightest]){
        lightest--;
    }
    return std::min(usual, std::max(185., fraction * (double)lightest));
}


std::vector<Blob> find_blobs(
    const ImageViewRGB32& frame, const Box& box,
    uint32_t min, uint32_t max, double min_area
){
    std::vector<Blob> ret;
    const ImageViewRGB32 image = part(frame, box);
    if (!image || image.width() == 0 || image.height() == 0){
        return ret;
    }
    const double scale_x = (double)FRAME_WIDTH / (double)frame.width();
    const double scale_y = (double)FRAME_HEIGHT / (double)frame.height();

    //  OpenCV only reads from it.
    const cv::Mat pixels(
        (int)image.height(), (int)image.width(), CV_8UC4,
        const_cast<uint32_t*>(image.data()), image.bytes_per_row()
    );
    const Color low(min);
    const Color high(max);
    cv::Mat mask;
    cv::inRange(
        pixels,
        cv::Scalar(low.blue(), low.green(), low.red(), 0),
        cv::Scalar(high.blue(), high.green(), high.red(), 255),
        mask
    );
    cv::Mat labels;
    cv::Mat found;
    cv::Mat centers;
    const int count = cv::connectedComponentsWithStats(mask, labels, found, centers, 4, CV_32S);
    //  The first is everything else.
    for (int c = 1; c < count; c++){
        Blob blob;
        blob.area = found.at<int>(c, cv::CC_STAT_AREA) * scale_x * scale_y;
        if (blob.area < min_area){
            continue;
        }
        blob.x = box.x + found.at<int>(c, cv::CC_STAT_LEFT) * scale_x;
        blob.y = box.y + found.at<int>(c, cv::CC_STAT_TOP) * scale_y;
        blob.w = found.at<int>(c, cv::CC_STAT_WIDTH) * scale_x;
        blob.h = found.at<int>(c, cv::CC_STAT_HEIGHT) * scale_y;
        ret.emplace_back(blob);
    }
    return ret;
}



}
}
}
}
