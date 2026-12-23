/*  Video Frame Conversion
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <stdint.h>
#include <cstdio>
#include <cstdlib>
#include <algorithm>
#include <string>
#include <map>
#include <set>
#include <tuple>
#include <vector>
#include <QImage>
#if defined(_M_X64) || defined(_M_AMD64) || defined(__SSE2__)
#include <emmintrin.h>
#define PA_YUV_SSE2
#endif
#include <QVideoFrameFormat>
#include "Common/Cpp/Filesystem/Filesystem.h"
#include "Common/Cpp/Json/JsonArray.h"
#include "Common/Cpp/Json/JsonObject.h"
#include "Common/Cpp/Json/JsonValue.h"
#include "Common/Cpp/Logging/AbstractLogger.h"
#include "Common/Cpp/CpuId/CpuId.h"
#include "CommonFramework/ImageTypes/ImageRGB32_Qt.h"
#include "CommonFramework/GlobalAutoPaths.h"
#include "CommonFramework/GlobalSettingsPanel.h"
#include "CommonFramework/VideoPipeline/VideoPipelineOptions.h"
#include "VideoFrameBufferCache.h"
#include "VideoFrameQt.h"
#include "VideoFrameConversion.h"
#include "VideoFrameConversion_x64_AVX2.h"

namespace PokemonAutomation{



const YuvConversion YUV_CONVERSIONS[YUV_CONVERSION_COUNT]{
    {"BT.601 limited, nearest",  1192, 1634, 401, 833, 2065, 16, false},
    {"BT.709 limited, nearest",  1192, 1836, 218, 546, 2163, 16, false},
    {"BT.601 full, nearest",     1024, 1436, 352, 731, 1815, 0,  false},
    {"BT.709 full, nearest",     1024, 1613, 192, 479, 1900, 0,  false},
    {"BT.601 limited, bilinear", 1192, 1634, 401, 833, 2065, 16, true},
    {"BT.709 limited, bilinear", 1192, 1836, 218, 546, 2163, 16, true},
    {"BT.601 full, bilinear",    1024, 1436, 352, 731, 1815, 0,  true},
    {"BT.709 full, bilinear",    1024, 1613, 192, 479, 1900, 0,  true},
};


namespace{

inline uint32_t to_byte(int scaled){
    return (uint32_t)(std::clamp(scaled + 512, 0, 255 * 1024 + 1023) >> 10);
}
inline uint32_t yuv_pixel(const YuvConversion& m, int y, int u, int v){
    const int yy = (y - m.y_offset) * m.y;
    u -= 128;
    v -= 128;
    const uint32_t r = to_byte(yy + m.rv * v);
    const uint32_t g = to_byte(yy - m.gu * u - m.gv * v);
    const uint32_t b = to_byte(yy + m.bu * u);
    return 0xff000000u | (r << 16) | (g << 8) | b;
}

//  The two color samples for a pixel, and their weights in quarters. A
//  color sample covers 2 pixels; the GPU samples it at the pixel's center
//  (index / 2 - 0.25): between the sample before and this one, or this one
//  and the one after.
struct ChromaTap{
    int i0;
    int i1;
    int w0;
    int w1;
};
inline ChromaTap chroma_tap(int pixel, int samples, bool subsampled, bool bilinear){
    if (!subsampled){
        return {pixel, pixel, 4, 0};
    }
    const int k = pixel / 2;
    if (!bilinear){
        return {k, k, 4, 0};
    }
    if ((pixel & 1) == 0){
        return {std::max(k - 1, 0), k, 1, 3};
    }
    return {k, std::min(k + 1, samples - 1), 3, 1};
}

bool yuv_layout(const QVideoFrame& frame, YuvLayout& layout){
    const int width = frame.width();
    const int height = frame.height();
    const uchar* plane0 = frame.bits(0);
    const int stride0 = frame.bytesPerLine(0);
    if (width <= 0 || height <= 0 || plane0 == nullptr || stride0 <= 0){
        return false;
    }
    layout.uv_width = (width + 1) / 2;
    layout.uv_height = (height + 1) / 2;
    switch (frame.pixelFormat()){
    case QVideoFrameFormat::Format_NV12:
    case QVideoFrameFormat::Format_NV21:{
        const uchar* plane1 = frame.planeCount() >= 2 ? frame.bits(1) : nullptr;
        int stride1 = frame.planeCount() >= 2 ? frame.bytesPerLine(1) : stride0;
        if (plane1 == nullptr){
            plane1 = plane0 + (size_t)stride0 * (size_t)height;
            stride1 = stride0;
        }
        const bool nv12 = frame.pixelFormat() == QVideoFrameFormat::Format_NV12;
        layout.y = plane0;
        layout.y_stride = stride0;
        layout.u = plane1 + (nv12 ? 0 : 1);
        layout.v = plane1 + (nv12 ? 1 : 0);
        layout.uv_stride = stride1;
        layout.uv_step = 2;
        return true;
    }
    case QVideoFrameFormat::Format_YUV420P:
    case QVideoFrameFormat::Format_YV12:{
        if (frame.planeCount() < 3 || frame.bits(1) == nullptr || frame.bits(2) == nullptr ||
            frame.bytesPerLine(1) != frame.bytesPerLine(2)
        ){
            return false;
        }
        const bool yv12 = frame.pixelFormat() == QVideoFrameFormat::Format_YV12;
        layout.y = plane0;
        layout.y_stride = stride0;
        layout.u = frame.bits(yv12 ? 2 : 1);
        layout.v = frame.bits(yv12 ? 1 : 2);
        layout.uv_stride = frame.bytesPerLine(1);
        layout.uv_step = 1;
        return true;
    }
    case QVideoFrameFormat::Format_YUYV:
    case QVideoFrameFormat::Format_UYVY:{
        //  YUYV: Y0 U Y1 V. UYVY: U Y0 V Y1.
        const bool yuyv = frame.pixelFormat() == QVideoFrameFormat::Format_YUYV;
        layout.y = plane0 + (yuyv ? 0 : 1);
        layout.y_stride = stride0;
        layout.y_step = 2;
        layout.u = plane0 + (yuyv ? 1 : 0);
        layout.v = plane0 + (yuyv ? 3 : 2);
        layout.uv_stride = stride0;
        layout.uv_step = 4;
        layout.uv_height = height;
        layout.vertical_subsampled = false;
        return true;
    }
    default:
        return false;
    }
}


//  One row of pixels from their Y and their (mixed) U and V, all 0-255, to
//  ARGB32: the same numbers as yuv_pixel(), 8 pixels at a time where SSE2
//  is there (every x64 processor). The clamping to 0-255 is the saturation
//  of the packing: (x + 512) >> 10 first, which is to_byte() for every x.
void yuv_row(
    const YuvConversion& m,
    const int16_t* y, const int16_t* u, const int16_t* v,
    uint32_t* out, int width
){
    int c = 0;
#ifdef PA_YUV_SSE2
    const __m128i offset = _mm_set1_epi16((short)m.y_offset);
    const __m128i c128 = _mm_set1_epi16(128);
    const __m128i one = _mm_set1_epi16(1);
    const __m128i round = _mm_set1_epi32(512);
    const __m128i alpha = _mm_set1_epi32(-1);
    //  Pairs of 16-bit factors: the first for the first value of a pair.
    auto pair = [](int first, int second){
        return _mm_set1_epi32((int)(((uint32_t)(uint16_t)second << 16) | (uint32_t)(uint16_t)first));
    };
    const __m128i k_y_rv = pair(m.y, m.rv);
    const __m128i k_y_bu = pair(m.y, m.bu);
    const __m128i k_y_gu = pair(m.y, -m.gu);
    const __m128i k_gv_round = pair(-m.gv, 512);
    for (; c + 8 <= width; c += 8){
        const __m128i Y = _mm_sub_epi16(_mm_loadu_si128((const __m128i*)(y + c)), offset);
        const __m128i U = _mm_sub_epi16(_mm_loadu_si128((const __m128i*)(u + c)), c128);
        const __m128i V = _mm_sub_epi16(_mm_loadu_si128((const __m128i*)(v + c)), c128);
        const __m128i yv0 = _mm_unpacklo_epi16(Y, V);
        const __m128i yv1 = _mm_unpackhi_epi16(Y, V);
        const __m128i yu0 = _mm_unpacklo_epi16(Y, U);
        const __m128i yu1 = _mm_unpackhi_epi16(Y, U);
        const __m128i v10 = _mm_unpacklo_epi16(V, one);
        const __m128i v11 = _mm_unpackhi_epi16(V, one);
        const __m128i r = _mm_packs_epi32(
            _mm_srai_epi32(_mm_add_epi32(_mm_madd_epi16(yv0, k_y_rv), round), 10),
            _mm_srai_epi32(_mm_add_epi32(_mm_madd_epi16(yv1, k_y_rv), round), 10)
        );
        const __m128i g = _mm_packs_epi32(
            _mm_srai_epi32(_mm_add_epi32(_mm_madd_epi16(yu0, k_y_gu), _mm_madd_epi16(v10, k_gv_round)), 10),
            _mm_srai_epi32(_mm_add_epi32(_mm_madd_epi16(yu1, k_y_gu), _mm_madd_epi16(v11, k_gv_round)), 10)
        );
        const __m128i b = _mm_packs_epi32(
            _mm_srai_epi32(_mm_add_epi32(_mm_madd_epi16(yu0, k_y_bu), round), 10),
            _mm_srai_epi32(_mm_add_epi32(_mm_madd_epi16(yu1, k_y_bu), round), 10)
        );
        const __m128i r8 = _mm_packus_epi16(r, r);
        const __m128i g8 = _mm_packus_epi16(g, g);
        const __m128i b8 = _mm_packus_epi16(b, b);
        const __m128i bg = _mm_unpacklo_epi8(b8, g8);
        const __m128i ra = _mm_unpacklo_epi8(r8, alpha);
        _mm_storeu_si128((__m128i*)(out + c), _mm_unpacklo_epi16(bg, ra));
        _mm_storeu_si128((__m128i*)(out + c + 4), _mm_unpackhi_epi16(bg, ra));
    }
#endif
    for (; c < width; c++){
        out[c] = yuv_pixel(m, y[c], u[c], v[c]);
    }
}

//  The color of each pixel of a row from the color samples of the row (times
//  4): the sample of the pixel, or between the two samples around its center
//  (chroma_tap()). The first and the last samples apart: the loop between
//  them needs no bounds.
void chroma_row(const int* line, int samples, int16_t* out, int width, bool bilinear){
    const int pairs = width / 2;
    if (!bilinear){
        for (int k = 0; k < pairs; k++){
            const int16_t value = (int16_t)((4 * line[k] + 8) >> 4);
            out[2 * k] = value;
            out[2 * k + 1] = value;
        }
        if (width & 1){
            out[width - 1] = (int16_t)((4 * line[pairs] + 8) >> 4);
        }
        return;
    }
    auto pixel_pair = [&](int k){
        const int before = line[std::max(k - 1, 0)];
        const int here = line[k];
        const int after = line[std::min(k + 1, samples - 1)];
        out[2 * k] = (int16_t)((before + 3 * here + 8) >> 4);
        if (2 * k + 1 < width){
            out[2 * k + 1] = (int16_t)((3 * here + after + 8) >> 4);
        }
    };
    const int inner_end = std::min(pairs, samples - 1);
    int k = 0;
    if (k < inner_end){
        pixel_pair(k++);
    }
    for (; k < inner_end; k++){
        const int here = 3 * line[k] + 8;
        out[2 * k] = (int16_t)((line[k - 1] + here) >> 4);
        out[2 * k + 1] = (int16_t)((here + line[k + 1]) >> 4);
    }
    for (; 2 * k < width; k++){
        pixel_pair(k);
    }
}

}



ImageRGB32 yuv_frame_to_image(const QVideoFrame& mapped, const YuvConversion& conversion, bool allow_avx2){
    YuvLayout layout;
    if (!yuv_layout(mapped, layout)){
        return ImageRGB32();
    }
    const int width = mapped.width();
    const int height = mapped.height();

    //  The memory of a picture that is gone, used again (as Pokemon
    //  Automation's own conversion does, YUVFrameConversion.cpp): 8 MB of new
    //  memory for every picture is 2,000 pages that Windows has to clear and
    //  hand out, each time.
    ImageRGB32 image = VideoFrameBufferCache::instance().make(Resolution((size_t)width, (size_t)height));

#ifdef PA_AutoDispatch_x64_13_Haswell
    if (conversion.bilinear && allow_avx2 && (size_t)width >= YUV_AVX2_MIN_WIDTH && CPU_CAPABILITY_CURRENT.OK_13_Haswell){
        yuv_to_rgb32_bilinear_x64_AVX2(
            layout, conversion, (size_t)width, (size_t)height,
            image.data(), image.bytes_per_row()
        );
        return image;
    }
#else
    (void)allow_avx2;
#endif

    //  The color samples of the row, mixed from the two sample rows (times
    //  4), and the Y, U and V of each pixel of the row. (8 more: the SSE2
    //  loads stay inside.)
    std::vector<int> u_line((size_t)layout.uv_width);
    std::vector<int> v_line((size_t)layout.uv_width);
    std::vector<int16_t> y_px((size_t)width + 8);
    std::vector<int16_t> u_px((size_t)width + 8);
    std::vector<int16_t> v_px((size_t)width + 8);

    ChromaTap last{-1, -1, 0, 0};
    for (int row = 0; row < height; row++){
        const ChromaTap rows = chroma_tap(row, layout.uv_height, layout.vertical_subsampled, conversion.bilinear);
        //  (With nearest colors, two rows of pixels have the same colors.)
        if (rows.i0 != last.i0 || rows.i1 != last.i1 || rows.w0 != last.w0 || rows.w1 != last.w1){
            last = rows;
            const uchar* u0 = layout.u + (size_t)rows.i0 * layout.uv_stride;
            const uchar* v0 = layout.v + (size_t)rows.i0 * layout.uv_stride;
            const uchar* u1 = layout.u + (size_t)rows.i1 * layout.uv_stride;
            const uchar* v1 = layout.v + (size_t)rows.i1 * layout.uv_stride;
            for (int s = 0; s < layout.uv_width; s++){
                const size_t at = (size_t)s * layout.uv_step;
                u_line[(size_t)s] = rows.w0 * u0[at] + rows.w1 * u1[at];
                v_line[(size_t)s] = rows.w0 * v0[at] + rows.w1 * v1[at];
            }
            chroma_row(u_line.data(), layout.uv_width, u_px.data(), width, conversion.bilinear);
            chroma_row(v_line.data(), layout.uv_width, v_px.data(), width, conversion.bilinear);
        }

        const uchar* y = layout.y + (size_t)row * layout.y_stride;
        for (int c = 0; c < width; c++){
            y_px[(size_t)c] = y[(size_t)c * layout.y_step];
        }
        uint32_t* out = (uint32_t*)((char*)image.data() + (size_t)row * image.bytes_per_row());
        yuv_row(conversion, y_px.data(), u_px.data(), v_px.data(), out, width);
    }
    return image;
}
ImageRGB32 yuv_frame_to_image_mapping(QVideoFrame frame, const YuvConversion& conversion){
    if (!frame.map(QVideoFrame::ReadOnly)){
        return ImageRGB32();
    }
    ImageRGB32 image = yuv_frame_to_image(frame, conversion);
    frame.unmap();
    return image;
}

ImageRGB32 qt_frame_to_image(const QVideoFrame& frame){
    QImage image = frame.toImage();
    QImage::Format format = image.format();
    if (format != QImage::Format_ARGB32 && format != QImage::Format_RGB32){
        image = image.convertToFormat(QImage::Format_ARGB32);
    }
    return QImage_to_ImageRGB32(std::move(image));
}

const YuvConversion* declared_conversion(const QVideoFrame& frame){
    const QVideoFrameFormat format = frame.surfaceFormat();
    bool bt709 = false;
    switch (format.colorSpace()){
    case QVideoFrameFormat::ColorSpace_BT601:
        break;
    case QVideoFrameFormat::ColorSpace_BT709:
        bt709 = true;
        break;
    case QVideoFrameFormat::ColorSpace_Undefined:
        //  (Qt's own rule: more lines than a television had before HD.)
        bt709 = format.frameHeight() > 576;
        break;
    default:
        return nullptr;
    }
    const bool full = format.colorRange() == QVideoFrameFormat::ColorRange_Full;
    return YUV_CONVERSIONS + 4 + (full ? 2 : 0) + (bt709 ? 1 : 0);
}


bool compare_images(const ImageViewRGB32& a, const ImageViewRGB32& b, double& mean, int& largest){
    if (!a || !b || a.width() != b.width() || a.height() != b.height()){
        return false;
    }
    uint64_t sum = 0;
    largest = 0;
    for (size_t row = 0; row < a.height(); row++){
        for (size_t c = 0; c < a.width(); c++){
            const uint32_t pa = a.pixel(c, row);
            const uint32_t pb = b.pixel(c, row);
            for (int shift = 0; shift < 24; shift += 8){
                const int d = std::abs((int)((pa >> shift) & 0xff) - (int)((pb >> shift) & 0xff));
                sum += (uint64_t)d;
                largest = std::max(largest, d);
            }
        }
    }
    mean = (double)sum / (3.0 * (double)a.width() * (double)a.height());
    return true;
}

bool image_has_colors(const ImageViewRGB32& image){
    if (!image || image.width() < 8 || image.height() < 8){
        return false;
    }
    //  Every 4th pixel: the mean distance of the colors from gray, and how
    //  much the brightness changes.
    uint64_t chroma = 0;
    uint64_t sum = 0;
    uint64_t sum_sq = 0;
    uint64_t count = 0;
    for (size_t row = 0; row < image.height(); row += 4){
        for (size_t c = 0; c < image.width(); c += 4){
            const uint32_t p = image.pixel(c, row);
            const int r = (p >> 16) & 0xff;
            const int g = (p >> 8) & 0xff;
            const int b = p & 0xff;
            chroma += (uint64_t)(std::abs(r - g) + std::abs(b - g));
            const uint64_t luma = (uint64_t)(r + g + b);
            sum += luma;
            sum_sq += luma * luma;
            count++;
        }
    }
    const double mean = (double)sum / count;
    const double variance = (double)sum_sq / count - mean * mean;
    return (double)chroma / count >= 20 && variance >= 30.0 * 30.0;
}



namespace{

//  The video a choice is for: its size, its pixels, and what it says of its
//  colors (toImage() goes by that).
using VideoKey = std::tuple<int, int, int, int, int>;
VideoKey video_key(const QVideoFrame& frame){
    const QVideoFrameFormat format = frame.surfaceFormat();
    return {
        frame.width(), frame.height(), (int)frame.pixelFormat(),
        (int)format.colorSpace(), (int)format.colorRange()
    };
}
std::string video_text(const VideoKey& key){
    return
        QVideoFrameFormat::pixelFormatToString((QVideoFrameFormat::PixelFormat)std::get<2>(key)).toStdString() + " " +
        std::to_string(std::get<0>(key)) + " x " + std::to_string(std::get<1>(key));
}

//  One comparison for all converters of the program: the program's
//  snapshots, the stream history and AIPlaysAll's own pictures (OBS, the
//  setup page) each had their own, each with 8 conversions a second for 8
//  seconds, all at the start of a program (build 0.2.0.143: 50 ms for a
//  picture, 14 frames of the history dropped). The choice for a video
//  (size and format) is kept for every converter.
struct SharedDecision{
    std::mutex lock;
    WallClock last_compare = WallClock::min();
    int compared = 0;
    int tries = 0;
    double mean[YUV_CONVERSION_COUNT] = {};
    int largest[YUV_CONVERSION_COUNT] = {};
    //  The video being compared.
    int width = 0;
    int height = 0;
    int format = 0;
    //  The choices made: the video -> conversion, or USE_QT.
    std::map<VideoKey, int> decided;
    //  Of those, the ones of an earlier start that no frame has used yet.
    std::set<VideoKey> known;
    bool known_read = false;
};
SharedDecision& shared_decision(){
    static SharedDecision decision;
    return decision;
}

//  The choices that matched, kept for the next start. Not the ones where Qt
//  converts: those are tried again at every start.
std::string known_file(){
    return SETTINGS_PATH() + "AIPlaysAll-VideoColors.json";
}
size_t read_known_file(SharedDecision& shared, const std::string& path){
    size_t added = 0;
    try{
        if (!Filesystem::exists(Filesystem::Path(path))){
            return 0;
        }
        const JsonValue json = load_json_file(path);
        const JsonObject& root = json.to_object_throw(path);
        if (root.get_string_throw("Qt", path) != qVersion()){
            return 0;
        }
        for (const JsonValue& item : root.get_array_throw("Videos", path)){
            const JsonObject& video = item.to_object_throw(path);
            const VideoKey key{
                (int)video.get_integer_throw("Width", path), (int)video.get_integer_throw("Height", path),
                (int)video.get_integer_throw("Pixels", path),
                (int)video.get_integer_throw("Space", path), (int)video.get_integer_throw("Range", path)
            };
            const std::string& name = video.get_string_throw("Conversion", path);
            for (size_t i = 0; i < YUV_CONVERSION_COUNT; i++){
                if (name == YUV_CONVERSIONS[i].name && shared.decided.emplace(key, (int)i).second){
                    shared.known.insert(key);
                    added++;
                }
            }
        }
    }catch (...){
        //  Not a file of this program: the frames are compared, as at a first start.
    }
    return added;
}
bool write_known_file(const SharedDecision& shared, const std::string& path){
    try{
        JsonArray videos;
        for (const auto& item : shared.decided){
            if (item.second < 0){
                continue;
            }
            JsonObject video;
            video["Video"] = video_text(item.first);
            video["Width"] = std::get<0>(item.first);
            video["Height"] = std::get<1>(item.first);
            video["Pixels"] = std::get<2>(item.first);
            video["Space"] = std::get<3>(item.first);
            video["Range"] = std::get<4>(item.first);
            video["Conversion"] = YUV_CONVERSIONS[item.second].name;
            videos.push_back(std::move(video));
        }
        JsonObject root;
        root["Qt"] = qVersion();
        root["Videos"] = std::move(videos);
        root.dump(path);
        return true;
    }catch (...){
        return false;
    }
}

}

size_t VideoFrameConverter::read_known(const std::string& path){
    SharedDecision& shared = shared_decision();
    std::lock_guard<std::mutex> lg(shared.lock);
    return read_known_file(shared, path);
}
bool VideoFrameConverter::write_known(const std::string& path){
    SharedDecision& shared = shared_decision();
    std::lock_guard<std::mutex> lg(shared.lock);
    return write_known_file(shared, path);
}


VideoFrameConverter::VideoFrameConverter(Logger& logger)
    : m_logger(logger)
    , m_choice(DECIDING)
{
    const char* env = std::getenv("PA_QT_FRAME_CONVERSION");
    if (env != nullptr && env[0] == '1'){
        m_choice.store(USE_QT);
        m_forced_qt = true;
        m_logger.log("Video frames: PA_QT_FRAME_CONVERSION=1, converted by Qt (QVideoFrame::toImage()).");
    }
}

bool VideoFrameConverter::matches(const QVideoFrame& frame) const{
    return video_key(frame) == VideoKey{
        m_width.load(std::memory_order_relaxed),
        m_height.load(std::memory_order_relaxed),
        m_format.load(std::memory_order_relaxed),
        m_space.load(std::memory_order_relaxed),
        m_range.load(std::memory_order_relaxed)
    };
}
void VideoFrameConverter::take_choice(const QVideoFrame& frame, int choice){
    const VideoKey key = video_key(frame);
    m_width.store(std::get<0>(key), std::memory_order_relaxed);
    m_height.store(std::get<1>(key), std::memory_order_relaxed);
    m_format.store(std::get<2>(key), std::memory_order_relaxed);
    m_space.store(std::get<3>(key), std::memory_order_relaxed);
    m_range.store(std::get<4>(key), std::memory_order_relaxed);
    m_choice.store(choice, std::memory_order_release);
}

ImageRGB32 VideoFrameConverter::convert(const VideoFrame& frame, const std::function<bool()>& force_full_range){
    const QVideoFrame* qt_frame = to_QVideoFrame(frame);
    if (qt_frame != nullptr){
        return convert(*qt_frame);
    }
    return frame.to_ImageRGB32(force_full_range && force_full_range());
}

ImageRGB32 VideoFrameConverter::convert(const QVideoFrame& frame){
    //  Pokemon Automation's two options (Settings > Video Pipeline, #1622):
    //  Qt's conversion always, or full range always (a card that sends full
    //  range but says limited). Otherwise the conversion that matched
    //  QVideoFrame::toImage() on this computer, as before.
    const VideoPipelineOptions& options = *GlobalSettings::instance().VIDEO_PIPELINE;
    if (options.USE_QT_YUV_CONVERSION){
        return qt_frame_to_image(frame);
    }
    if (options.FORCE_FULL_COLOR_RANGE){
        ImageRGB32 image = frame_to_ImageRGB32(frame, true);
        if (image){
            return image;
        }
    }

    int choice = m_choice.load(std::memory_order_acquire);
    //  (Qt's for this video; or always, by PA_QT_FRAME_CONVERSION.)
    if (choice == USE_QT && (m_forced_qt || matches(frame))){
        return qt_frame_to_image(frame);
    }
    if (choice < 0 || !matches(frame)){
        //  Not decided for this video here: the choice of another converter
        //  for it, if there is one.
        choice = DECIDING;
        SharedDecision& shared = shared_decision();
        const VideoKey key = video_key(frame);
        //  (Not waiting while another converter compares: Qt's picture.)
        std::unique_lock<std::mutex> lg(shared.lock, std::try_to_lock);
        if (lg.owns_lock()){
            if (!shared.known_read){
                shared.known_read = true;
                read_known_file(shared, known_file());
            }
            auto iter = shared.decided.find(key);
            if (iter != shared.decided.end()){
                choice = iter->second;
                if (shared.known.erase(key) != 0){
                    m_logger.log(
                        "Video frames (" + video_text(key) + "): converted without Qt (" +
                        YUV_CONVERSIONS[choice].name + "), as was found at an earlier start."
                    );
                }
            }
            lg.unlock();
        }
        if (choice == DECIDING){
            ImageRGB32 qt = qt_frame_to_image(frame);
            compare(frame, qt);
            return qt;
        }
        take_choice(frame, choice);
        if (choice < 0){
            return qt_frame_to_image(frame);
        }
    }
    const YuvConversion& conversion = YUV_CONVERSIONS[choice];
    ImageRGB32 image;
    if (!conversion.bilinear){
        //  The nearest color sample is what Pokemon Automation's SIMD kernels
        //  do (#1622): the same colors (at most 3 apart, from rounding) about
        //  3 times as fast (1080p: 0.9 ms instead of 2.4 ms, 4 cores of x64).
        //  Empty for a size they cannot convert (an odd width or height).
        const std::string name = conversion.name;
        image = frame_to_ImageRGB32(
            frame,
            name.find("709") != std::string::npos ? Kernels::YUVColorSpace::BT709 : Kernels::YUVColorSpace::BT601,
            name.find("full") != std::string::npos ? Kernels::YUVColorRange::Full : Kernels::YUVColorRange::Limited
        );
    }
    if (!image){
        image = yuv_frame_to_image_mapping(frame, conversion);
    }
    if (image){
        return image;
    }
    return qt_frame_to_image(frame);
}

void VideoFrameConverter::compare(const QVideoFrame& frame, const ImageRGB32& qt){
    SharedDecision& shared = shared_decision();
    std::unique_lock<std::mutex> lg(shared.lock, std::try_to_lock);
    if (!lg.owns_lock()){
        return;
    }
    const VideoKey key = video_key(frame);
    if (shared.decided.find(key) != shared.decided.end()){
        return;     //  (decided a moment ago: taken at the next frame)
    }
    //  At most one frame a second: a comparison takes 8 conversions.
    const WallClock now = current_time();
    if (now < shared.last_compare + std::chrono::seconds(1)){
        return;
    }
    shared.last_compare = now;
    if (!image_has_colors(qt)){
        return;
    }

    if (shared.compared == 0 || frame.width() != shared.width || frame.height() != shared.height ||
        (int)frame.pixelFormat() != shared.format
    ){
        //  The first frame, or another video: start (again).
        shared.compared = 0;
        shared.tries = 0;
        shared.width = frame.width();
        shared.height = frame.height();
        shared.format = (int)frame.pixelFormat();
        for (size_t i = 0; i < YUV_CONVERSION_COUNT; i++){
            shared.mean[i] = 0;
            shared.largest[i] = 0;
        }
    }

    QVideoFrame copy = frame;
    if (!copy.map(QVideoFrame::ReadOnly)){
        if (++shared.tries >= 10){
            shared.decided[key] = USE_QT;
            take_choice(frame, USE_QT);
            m_logger.log("Video frames: they cannot be mapped. Converted by Qt (QVideoFrame::toImage()).");
        }
        return;
    }
    bool known = true;
    for (size_t i = 0; i < YUV_CONVERSION_COUNT && known; i++){
        ImageRGB32 own = yuv_frame_to_image(copy, YUV_CONVERSIONS[i]);
        double mean = 0;
        int largest = 0;
        known = compare_images(own, qt, mean, largest);
        shared.mean[i] += mean;
        shared.largest[i] = std::max(shared.largest[i], largest);
    }
    copy.unmap();
    if (!known){
        shared.decided[key] = USE_QT;
        take_choice(frame, USE_QT);
        m_logger.log(
            "Video frames: " + video_text(key) +
            ", a format the own conversion does not know. Converted by Qt (QVideoFrame::toImage())."
        );
        return;
    }
    if (++shared.compared < FRAMES_TO_COMPARE){
        return;
    }

    size_t best = 0;
    std::string table;
    for (size_t i = 0; i < YUV_CONVERSION_COUNT; i++){
        char item[96];
        snprintf(item, sizeof(item), "%s%s %.2f / %d", i == 0 ? "" : "; ", YUV_CONVERSIONS[i].name, shared.mean[i] / shared.compared, shared.largest[i]);
        table += item;
        if (shared.mean[i] < shared.mean[best]){
            best = i;
        }
    }
    const double best_mean = shared.mean[best] / shared.compared;
    const std::string what = video_text(key);
    const int choice = best_mean <= 1.5 ? (int)best : USE_QT;
    shared.decided[key] = choice;
    shared.compared = 0;
    take_choice(frame, choice);
    if (choice >= 0){
        m_logger.log(
            "Video frames (" + what + "): converted without Qt from now on, in every part of the program (" +
            YUV_CONVERSIONS[best].name + "). Color difference with QVideoFrame::toImage() over " +
            std::to_string(FRAMES_TO_COMPARE) + " frames, mean / largest: " + table + "."
        );
        write_known_file(shared, known_file());
    }else{
        m_logger.log(
            "Video frames (" + what + "): the own conversion's colors differ from QVideoFrame::toImage(), "
            "which converts them. Mean / largest difference over " + std::to_string(FRAMES_TO_COMPARE) +
            " frames: " + table + ".",
            COLOR_ORANGE
        );
    }
}



}
