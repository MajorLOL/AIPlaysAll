/*  Video Frame Conversion
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  YUV video frames (NV12, NV21, YUV420P, YV12, YUYV, UYVY) to pictures on
 *  the CPU, without QVideoFrame::toImage().
 *
 *  toImage() converts on the GPU where it can (a QRhi for each thread that
 *  calls it). On some computers the process memory then grows with each
 *  conversion and is only given back by restarting PA: 10-13 KB a
 *  conversion, 0.3-1.6 GB an hour while a program with screen watchers
 *  runs (Windows, Intel UHD 630, a 1280 x 720 NV12 capture card, Qt
 *  6.10.2). The same frames converted here do not grow it.
 *
 *  VideoFrameConverter compares its own conversion with toImage() on the
 *  first frames with colors and takes over only when the colors match.
 *  The environment variable PA_QT_FRAME_CONVERSION=1 keeps toImage().
 *
 *  What matched is kept for the next start (AIPlaysAll-VideoColors.json in the
 *  settings folder), which then does not call toImage() at all: the QRhi that
 *  it makes stays as long as the thread, with the memory of the frames it
 *  converted (109 MB after 8 frames of 1920 x 1080 on that Intel UHD 630).
 *
 */

#ifndef PokemonAutomation_VideoPipeline_VideoFrameConversion_H
#define PokemonAutomation_VideoPipeline_VideoFrameConversion_H

#include <atomic>
#include <functional>
#include <mutex>
#include <string>
#include <QVideoFrame>
#include "Common/Cpp/Time.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"

namespace PokemonAutomation{

class Logger;
class VideoFrame;


//  YUV to RGB: the factors times 1024.
struct YuvConversion{
    const char* name;
    int y;
    int rv;
    int gu;
    int gv;
    int bu;
    int y_offset;
    //  The colors between their samples (as the GPU samples them), else the
    //  nearest sample (as Qt's CPU conversion does).
    bool bilinear;
};

//  BT.601 / BT.709, limited / full range, nearest / bilinear colors.
constexpr size_t YUV_CONVERSION_COUNT = 8;
extern const YuvConversion YUV_CONVERSIONS[YUV_CONVERSION_COUNT];

//  A mapped YUV frame as an ARGB32 picture. Empty for other formats.
//  ("allow_avx2" off: the test, which compares both ways.)
ImageRGB32 yuv_frame_to_image(const QVideoFrame& mapped, const YuvConversion& conversion, bool allow_avx2 = true);
//  The same, mapping the frame for it (empty if it cannot be mapped).
ImageRGB32 yuv_frame_to_image_mapping(QVideoFrame frame, const YuvConversion& conversion);

//  QVideoFrame::toImage() as an ARGB32 picture.
ImageRGB32 qt_frame_to_image(const QVideoFrame& frame);

//  The conversion that the shaders of Qt use for what a frame says of its colors
//  (BT.601 or BT.709, and the range). nullptr when it says something else.
const YuvConversion* declared_conversion(const QVideoFrame& frame);

//  The mean and the largest difference of the color channels. False if the
//  sizes differ.
bool compare_images(const ImageViewRGB32& a, const ImageViewRGB32& b, double& mean, int& largest);

//  Enough colors to tell the conversions apart (not a black, white or gray
//  screen).
bool image_has_colors(const ImageViewRGB32& image);


class VideoFrameConverter{
public:
    VideoFrameConverter(Logger& logger);

    //  The frame as an ARGB32 picture: the own conversion once it matched
    //  toImage(), else toImage(). The comparison is made once for the whole
    //  program (one frame a second, by whichever converter has one), and its
    //  choice for a video (size and format) is taken by every converter.
    ImageRGB32 convert(const QVideoFrame& frame);

    //  A frame of any source: a Qt frame as above; one of another kind converts
    //  itself (VideoFrame::to_ImageRGB32()), in full range when
    //  "force_full_range" says so.
    ImageRGB32 convert(const VideoFrame& frame, const std::function<bool()>& force_full_range);

    static constexpr int DECIDING = -1;
    static constexpr int USE_QT = -2;

    //  The conversions that matched, in a file and back (read: how many it
    //  added). A file of another version of Qt is not used. The program reads
    //  and writes its own file by itself.
    static size_t read_known(const std::string& path);
    static bool write_known(const std::string& path);

private:
    void compare(const QVideoFrame& frame, const ImageRGB32& qt);
    bool matches(const QVideoFrame& frame) const;
    void take_choice(const QVideoFrame& frame, int choice);

private:
    static constexpr int FRAMES_TO_COMPARE = 8;

    Logger& m_logger;
    std::atomic<int> m_choice;
    bool m_forced_qt = false;
    //  The video the choice is for.
    std::atomic<int> m_width{0};
    std::atomic<int> m_height{0};
    std::atomic<int> m_format{0};
    std::atomic<int> m_space{0};
    std::atomic<int> m_range{0};
};



}
#endif
