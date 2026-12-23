/*  AIPlaysAll Image Shrink
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cmath>
#include <opencv2/imgproc.hpp>
#include <QStringList>
#include "AIPlaysAll_ImageShrink.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


QImage shrink_to_width(const QImage& image, int width){
    if (image.isNull() || width <= 0 || image.width() <= width){
        return image;
    }
    const int height = std::max(1, (int)std::lround((double)image.height() * width / image.width()));
    return shrink_to(image, QSize(width, height));
}

QImage shrink_to(const QImage& image, const QSize& size){
    if (image.isNull() || size.isEmpty() || size == image.size()){
        return image;
    }
    QImage source = image;
    switch (source.format()){
    case QImage::Format_ARGB32:
    case QImage::Format_RGB32:
    case QImage::Format_ARGB32_Premultiplied:
        break;
    default:
        source = source.convertToFormat(QImage::Format_ARGB32);
    }
    QImage out(size, source.format());
    if (out.isNull()){
        return image;
    }
    try{
        cv::Mat work(source.height(), source.width(), CV_8UC4, (void*)source.constBits(), (size_t)source.bytesPerLine());
        cv::Mat half;
        //  Halved while it is twice as wide or more: an average of 2x2, the
        //  fast case of the area average.
        while (work.cols >= 2 * size.width() && work.rows >= 4){
            cv::Mat next;
            cv::resize(work, next, cv::Size(work.cols / 2, work.rows / 2), 0, 0, cv::INTER_AREA);
            half = next;
            work = half;
        }
        cv::Mat target(out.height(), out.width(), CV_8UC4, (void*)out.bits(), (size_t)out.bytesPerLine());
        cv::resize(work, target, target.size(), 0, 0, cv::INTER_LINEAR);
        if (target.data != out.bits()){
            //  (OpenCV made a buffer of its own: not expected for the same size and type.)
            return image.scaled(size, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
        }
    }catch (...){
        return image.scaled(size, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    }
    return out;
}


int image_shrink_tests(QStringList& report){
    int failures = 0;
    auto check = [&](bool ok, const QString& what){
        if (!ok){
            failures++;
            report += "FAILED: image shrink: " + what;
        }
    };
    //  Left half red, right half blue, 1920x1080.
    QImage image(1920, 1080, QImage::Format_ARGB32);
    for (int y = 0; y < image.height(); y++){
        QRgb* line = (QRgb*)image.scanLine(y);
        for (int x = 0; x < image.width(); x++){
            line[x] = x < 960 ? qRgb(220, 30, 30) : qRgb(30, 30, 220);
        }
    }
    for (int width : {1000, 790, 400}){
        const QImage small = shrink_to_width(image, width);
        check(small.width() == width, QString::number(width) + " wide (it is " + QString::number(small.width()) + ")");
        check(std::abs(small.height() - width * 9 / 16) <= 1, QString::number(width) + ": the height follows");
        if (small.width() == width){
            const QRgb left = small.pixel(width / 4, small.height() / 2);
            const QRgb right = small.pixel(width * 3 / 4, small.height() / 2);
            check(qRed(left) > 200 && qBlue(left) < 50, QString::number(width) + ": red stays red");
            check(qBlue(right) > 200 && qRed(right) < 50, QString::number(width) + ": blue stays blue");
            check(qAlpha(left) == 255, QString::number(width) + ": not see-through");
        }
    }
    check(shrink_to_width(image, 1920).cacheKey() == image.cacheKey(), "as wide as it is: the same picture");
    const QImage exact = shrink_to(image, QSize(540, 300));
    check(exact.size() == QSize(540, 300) && qRed(exact.pixel(10, 290)) == 220 && qBlue(exact.pixel(530, 10)) == 220, "or in both sizes that are asked");
    return failures;
}


}
}
