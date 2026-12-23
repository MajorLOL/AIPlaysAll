/*  AIPlaysAll Card Reader
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The pictures of a capture card as Qt's frames, without Qt's camera.
 *
 *  What was wrong with QCamera on Windows (Qt 6.10, qwindowscamera.cpp):
 *
 *  -   It opens the first type of the card with the chosen size and pixels,
 *      whatever its rate. An Elgato HD60 X lists 120 a second first, so with
 *      1080p at 60 chosen it sent 120, and half of them was thrown away
 *      (surplus_frame()). Qt looks at the rate from 6.12 on.
 *  -   It copies each picture to new memory. Windows gives those 3 MB in 760
 *      pages that it clears one by one, and takes them back afterwards: with
 *      120 pictures a second 90,000 pages every second.
 *
 *  Measured on an i5-9500T (23 December 2026, FRLG on an HD60 X): 7.3% of the
 *  whole PC, more than anything the program does with the pictures.
 *
 *  Here the card is opened at the rate that was chosen (AIPlaysAll_CardStream.h)
 *  and its pictures go around in a few blocks of memory (CardFrames). The
 *  frames are what Qt made of them: the same bytes, size and times.
 *
 *  QCamera stays for what is not read here: Linux and macOS, a format that has
 *  to be unpacked (MJPEG), and a card that gives no picture this way
 *  (QCameraWorker.h changes over by itself). With the environment variable
 *  AIPLAYSALL_QT_CAMERA set it does everything, as before.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_CardReader_H
#define PokemonAutomation_AIPlaysAll_CardReader_H

#include <stddef.h>
#include <stdint.h>
#include <atomic>
#include <functional>
#include <memory>
#include <QCameraDevice>
#include <QCameraFormat>
#include <QString>
#include <QVideoFrame>
#include "AIPlaysAll_CardStream.h"

namespace PokemonAutomation{

class Logger;

namespace AIPlaysAll{


//  OTHER for what the card reader does not read.
CardPixels card_pixels(QVideoFrameFormat::PixelFormat format);


//  Makes Qt's frames of the pictures of a card, all of one size. The memory of
//  a frame that nobody looks at any more is used for a next one. Frames can
//  outlive this; make() is for one thread at a time.
class CardFrames{
public:
    CardFrames(CardPixels pixels, int width, int height);

    //  Not valid when these pixels or this size is not read here, or "bytes"
    //  is less than a picture. The times are in microseconds (-1: not known).
    QVideoFrame make(const uint8_t* data, size_t bytes, qint64 start, qint64 end) const;

    //  The blocks of memory made so far.
    uint64_t made() const;

private:
    class Memory;
    class Buffer;

    QVideoFrameFormat m_format;
    CardLayout m_layout;
    std::shared_ptr<Memory> m_memory;
};


//  A card that is open and sends its frames. Destroying it closes the card; no
//  frame comes any more when that is done. Create and destroy it on the same
//  thread.
class CardReader{
public:
    //  Both are called on threads of Windows.
    using FrameFn = std::function<void(const QVideoFrame&)>;
    //  Nothing comes after it.
    using ErrorFn = std::function<void(const QString& text)>;

    //  Nothing: the card is for QCamera (the log says why, when it could have
    //  been read here).
    static std::unique_ptr<CardReader> open(
        const QCameraDevice& device, const QCameraFormat& format,
        FrameFn on_frame, ErrorFn on_error
    );

    //  The frames it has sent so far.
    uint64_t frames() const{
        return m_sent.load(std::memory_order_acquire);
    }

private:
    CardReader(CardPixels pixels, QSize size, FrameFn on_frame, ErrorFn on_error);
    void on_picture(const CardStream::Picture& picture);

private:
    CardFrames m_frames;
    FrameFn m_on_frame;
    ErrorFn m_on_error;
    std::atomic<uint64_t> m_sent{0};
    uint64_t m_too_small = 0;
    //  The last here: it goes first, and nothing calls the rest after that.
    std::unique_ptr<CardStream> m_stream;
};



//  The checks of the test of the interface (AIPlaysAll_SelfTest.cpp): how many failed.
int run_card_reader_checks(Logger& logger);

}
}
#endif
