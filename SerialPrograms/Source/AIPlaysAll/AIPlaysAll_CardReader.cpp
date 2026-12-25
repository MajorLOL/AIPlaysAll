/*  AIPlaysAll Card Reader
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <string.h>
#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <thread>
#include <vector>
#include <QAbstractVideoBuffer>
#include <QDir>
#include <QFile>
#include <QImage>
#include <QTemporaryDir>
#include "CommonFramework/Logging/Logger.h"
#include "AIPlaysAll_CardReader.h"
#include "AIPlaysAll_Usage.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


CardPixels card_pixels(QVideoFrameFormat::PixelFormat format){
    switch (format){
    case QVideoFrameFormat::Format_NV12:
        return CardPixels::NV12;
    case QVideoFrameFormat::Format_YUYV:
        return CardPixels::YUYV;
    case QVideoFrameFormat::Format_UYVY:
        return CardPixels::UYVY;
    case QVideoFrameFormat::Format_P010:
        return CardPixels::P010;
    default:
        return CardPixels::OTHER;
    }
}

namespace{

QVideoFrameFormat::PixelFormat qt_pixels(CardPixels pixels){
    switch (pixels){
    case CardPixels::OTHER: return QVideoFrameFormat::Format_Invalid;
    case CardPixels::NV12:  return QVideoFrameFormat::Format_NV12;
    case CardPixels::YUYV:  return QVideoFrameFormat::Format_YUYV;
    case CardPixels::UYVY:  return QVideoFrameFormat::Format_UYVY;
    case CardPixels::P010:  return QVideoFrameFormat::Format_P010;
    }
    return QVideoFrameFormat::Format_Invalid;
}

}


//  The blocks that frames are written in. A frame gives its block back on
//  whatever thread lets go of it last.
class CardFrames::Memory{
public:
    using Block = std::unique_ptr<uchar[]>;

    explicit Memory(size_t bytes)
        : m_bytes(bytes)
    {}

    Block take(){
        {
            std::lock_guard<std::mutex> lg(m_lock);
            if (!m_free.empty()){
                Block block = std::move(m_free.back());
                m_free.pop_back();
                return block;
            }
            m_made++;
        }
        return std::make_unique_for_overwrite<uchar[]>(m_bytes);
    }
    void give_back(Block block) noexcept{
        std::lock_guard<std::mutex> lg(m_lock);
        //  (Room for them was made below: this does not ask for memory.)
        if (m_free.size() < KEEP){
            m_free.emplace_back(std::move(block));
        }
    }
    uint64_t made() const{
        std::lock_guard<std::mutex> lg(m_lock);
        return m_made;
    }

private:
    //  More than these waiting are not needed: one frame comes at a time.
    static constexpr size_t KEEP = 3;

    const size_t m_bytes;
    mutable std::mutex m_lock;
    std::vector<Block> m_free = []{
        std::vector<Block> room;
        room.reserve(KEEP);
        return room;
    }();
    uint64_t m_made = 0;
};


class CardFrames::Buffer final : public QAbstractVideoBuffer{
public:
    Buffer(const QVideoFrameFormat& format, const CardLayout& layout, std::shared_ptr<Memory> memory, Memory::Block block)
        : m_format(format)
        , m_layout(layout)
        , m_memory(std::move(memory))
        , m_block(std::move(block))
    {}
    ~Buffer() override{
        m_memory->give_back(std::move(m_block));
    }

    MapData map(QVideoFrame::MapMode) override{
        MapData planes;
        planes.planeCount = m_layout.planes;
        for (int c = 0; c < m_layout.planes; c++){
            planes.bytesPerLine[c] = m_layout.line[c];
            planes.data[c] = m_block.get() + m_layout.start[c];
            planes.dataSize[c] = (int)m_layout.size[c];
        }
        return planes;
    }
    QVideoFrameFormat format() const override{
        return m_format;
    }

private:
    QVideoFrameFormat m_format;
    CardLayout m_layout;
    std::shared_ptr<Memory> m_memory;
    Memory::Block m_block;
};


CardFrames::CardFrames(CardPixels pixels, int width, int height)
    : m_format(QSize(width, height), qt_pixels(pixels))
    , m_layout(card_layout(pixels, width, height))
    , m_memory(std::make_shared<Memory>(m_layout.bytes))
{}

QVideoFrame CardFrames::make(const uint8_t* data, size_t bytes, qint64 start, qint64 end) const{
    if (m_layout.planes == 0 || data == nullptr || bytes < m_layout.bytes){
        return QVideoFrame();
    }
    Memory::Block block = m_memory->take();
    memcpy(block.get(), data, m_layout.bytes);
    QVideoFrame frame(std::make_unique<Buffer>(m_format, m_layout, m_memory, std::move(block)));
    frame.setStartTime(start);
    frame.setEndTime(end);
    return frame;
}

uint64_t CardFrames::made() const{
    return m_memory->made();
}


CardReader::CardReader(CardPixels pixels, QSize size, FrameFn on_frame, ErrorFn on_error)
    : m_frames(pixels, size.width(), size.height())
    , m_on_frame(std::move(on_frame))
    , m_on_error(std::move(on_error))
{}

std::unique_ptr<CardReader> CardReader::open(
    const QCameraDevice& device, const QCameraFormat& format,
    FrameFn on_frame, ErrorFn on_error
){
    const CardPixels pixels = card_pixels(format.pixelFormat());
    const QSize size = format.resolution();
    if (device.isNull() || card_layout(pixels, size.width(), size.height()).planes == 0 ||
        qEnvironmentVariableIsSet("AIPLAYSALL_QT_CAMERA")
    ){
        return nullptr;
    }
    std::unique_ptr<CardReader> reader(new CardReader(pixels, size, std::move(on_frame), std::move(on_error)));
    CardReader* self = reader.get();
    std::string said;
    reader->m_stream = CardStream::open(
        device.id().toStdString(), pixels, size.width(), size.height(), format.maxFrameRate(),
        [self](const CardStream::Picture& picture){
            self->on_picture(picture);
        },
        [self](const std::string& text){
            self->m_on_error(QString::fromStdString(text));
        },
        said
    );
    if (!said.empty()){
        const std::string name = device.description().toStdString();
        global_logger_tagged().log(reader->m_stream
            ? "Capture card: " + name + ", read directly from Windows: " + said + "."
            : "Capture card: " + name + ", not read directly from Windows, but with Qt's camera: " + said + ".",
            reader->m_stream ? COLOR_BLUE : COLOR_ORANGE
        );
    }
    return reader->m_stream ? std::move(reader) : nullptr;
}

void CardReader::on_picture(const CardStream::Picture& picture){
    //  (Threads of Windows, not always the same one: for "Where the processor goes".)
    thread_local bool named = false;
    if (!named){
        named = true;
        usage_name_thread("Capture card");
    }
    const QVideoFrame frame = m_frames.make(picture.data, picture.bytes, picture.start, picture.end);
    if (!frame.isValid()){
        m_too_small++;
        if (m_too_small == 1){
            global_logger_tagged().log(
                "Capture card: a picture of " + std::to_string(picture.bytes) + " bytes is too small for this format: left out.",
                COLOR_RED
            );
        }
        return;
    }
    m_sent.fetch_add(1, std::memory_order_acq_rel);
    m_on_frame(frame);
}


int run_card_reader_checks(Logger& logger){
    int checks = 0;
    int wrong = 0;
    auto check = [&](bool fine, const char* what){
        checks++;
        if (!fine){
            wrong++;
            logger.log(std::string("Card reader test: FAILED: ") + what, COLOR_RED);
        }
    };

    //  The type that is opened. An HD60 X lists the fastest first.
    {
        const auto type = [](CardPixels pixels, int height, double fps, double slowest, double fastest){
            CardType out;
            out.pixels = pixels;
            out.width = height * 16 / 9;
            out.height = height;
            out.fps = fps;
            out.slowest = slowest;
            out.fastest = fastest;
            return out;
        };
        const auto fixed = [&](CardPixels pixels, int height, double fps){
            return type(pixels, height, fps, fps, fps);
        };
        const std::vector<CardType> hd60x{
            fixed(CardPixels::NV12, 2160, 30),
            fixed(CardPixels::NV12, 1080, 120),
            fixed(CardPixels::P010, 1080, 60),
            fixed(CardPixels::NV12, 1080, 60),
            fixed(CardPixels::NV12, 1080, 60000 / 1001.0),
            fixed(CardPixels::NV12, 1080, 60),
            fixed(CardPixels::NV12, 1080, 30),
        };
        check(pick_card_type(hd60x, CardPixels::NV12, 1920, 1080, 60) == 3, "60 chosen: the type of 60, not the 120 before it");
        check(pick_card_type(hd60x, CardPixels::NV12, 1920, 1080, (float)(60000 / 1001.0)) == 4, "59.94 chosen: the type of 59.94");
        check(pick_card_type(hd60x, CardPixels::NV12, 1920, 1080, 120) == 1, "120 chosen: the type of 120");
        check(pick_card_type(hd60x, CardPixels::NV12, 1920, 1080, 50) == 4, "a rate that is not there: the nearest");
        check(pick_card_type(hd60x, CardPixels::P010, 1920, 1080, 60) == 2, "the pixels that were chosen");
        check(pick_card_type(hd60x, CardPixels::NV12, 1280, 720, 60) == -1, "a size that is not there");
        check(pick_card_type(hd60x, CardPixels::NV12, 1920, 1080, 0) == 1, "no rate known: the first");
        check(pick_card_type({}, CardPixels::NV12, 1920, 1080, 60) == -1, "an empty list");
        //  Types that go from slow to fast: Qt names them after the fastest.
        const std::vector<CardType> ranges{
            type(CardPixels::YUYV, 720, 30, 5, 30),
            type(CardPixels::YUYV, 720, 30, 5, 60),
            type(CardPixels::YUYV, 720, 60, 5, 60),
        };
        check(pick_card_type(ranges, CardPixels::YUYV, 1280, 720, 60) == 2, "two that go to 60: the one that stands at 60");
        check(pick_card_type(ranges, CardPixels::YUYV, 1280, 720, 30) == 0, "the one that goes to 30");
    }

    check(card_layout(CardPixels::NV12, 1920, 1080).bytes == 3110400 && card_layout(CardPixels::NV12, 1920, 1080).start[1] == 2073600, "the size of a picture in NV12");
    check(card_layout(CardPixels::P010, 1920, 1080).bytes == 6220800, "and in P010");
    check(card_layout(CardPixels::YUYV, 1280, 720).bytes == 1843200 && card_layout(CardPixels::UYVY, 1280, 720).line[0] == 2560, "and in YUYV and UYVY");
    check(card_layout(CardPixels::OTHER, 1280, 720).planes == 0 && card_layout(CardPixels::NV12, 1366, 768).planes == 0 && card_layout(CardPixels::NV12, 0, 0).planes == 0,
        "what is not read here");

    //  The same picture as a frame of Qt's: the same planes and colors.
    for (const CardPixels pixels : {CardPixels::NV12, CardPixels::YUYV, CardPixels::UYVY, CardPixels::P010}){
        constexpr int WIDTH = 320;
        constexpr int HEIGHT = 180;
        const CardLayout layout = card_layout(pixels, WIDTH, HEIGHT);
        std::vector<uint8_t> picture(layout.bytes);
        uint32_t state = 1;
        for (uint8_t& byte : picture){
            state = state * 1664525u + 1013904223u;
            byte = (uint8_t)(state >> 24);
        }
        const CardFrames frames(pixels, WIDTH, HEIGHT);
        QVideoFrame own = frames.make(picture.data(), picture.size(), 1000, 17667);
        QVideoFrame qt(QVideoFrameFormat(QSize(WIDTH, HEIGHT), qt_pixels(pixels)));
        bool planes = own.isValid() && own.size() == QSize(WIDTH, HEIGHT) && own.pixelFormat() == qt_pixels(pixels) &&
            qt.map(QVideoFrame::WriteOnly) && qt.planeCount() == layout.planes;
        if (planes){
            for (int plane = 0; plane < layout.planes; plane++){
                const int rows = (int)(layout.size[plane] / (size_t)layout.line[plane]);
                for (int row = 0; row < rows; row++){
                    memcpy(
                        qt.bits(plane) + (ptrdiff_t)row * qt.bytesPerLine(plane),
                        picture.data() + layout.start[plane] + (size_t)row * (size_t)layout.line[plane],
                        (size_t)layout.line[plane]
                    );
                }
            }
            qt.unmap();
        }
        if (planes && own.map(QVideoFrame::ReadOnly)){
            planes = own.planeCount() == layout.planes;
            for (int plane = 0; plane < layout.planes && planes; plane++){
                planes = own.bytesPerLine(plane) == layout.line[plane] && (size_t)own.mappedBytes(plane) == layout.size[plane] &&
                    memcmp(own.bits(plane), picture.data() + layout.start[plane], layout.size[plane]) == 0;
            }
            own.unmap();
        }else{
            planes = false;
        }
        check(planes, "a frame has the picture's bytes in its planes");
        check(planes && own.toImage() == qt.toImage(), "and the colors of a frame of Qt's");
        check(own.startTime() == 1000 && own.endTime() == 17667, "and its times");
        check(own.surfaceFormat().colorSpace() == qt.surfaceFormat().colorSpace() && own.surfaceFormat().colorRange() == qt.surfaceFormat().colorRange(),
            "and says as much about its colors");
        check(!frames.make(picture.data(), picture.size() - 1, 0, 0).isValid(), "a picture that is too small is no frame");
    }

    //  The memory goes around, and a frame keeps its picture while it is held.
    {
        std::vector<uint8_t> picture(card_layout(CardPixels::NV12, 1920, 1080).bytes);
        std::unique_ptr<CardFrames> frames = std::make_unique<CardFrames>(CardPixels::NV12, 1920, 1080);
        const auto start = std::chrono::steady_clock::now();
        for (int c = 0; c < 60; c++){
            memset(picture.data(), c, 64);
            (void)frames->make(picture.data(), picture.size(), c, c + 1);
        }
        const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count() / 60;
        check(frames->made() == 1, "one frame after another: always the same block of memory");
        std::vector<QVideoFrame> held;
        for (int c = 0; c < 6; c++){
            memset(picture.data(), 100 + c, picture.size());
            held.emplace_back(frames->make(picture.data(), picture.size(), c, c + 1));
        }
        check(frames->made() == 6, "a frame that is held keeps its block");
        frames.reset();
        bool kept = true;
        for (int c = 0; c < 6; c++){
            kept = kept && held[(size_t)c].map(QVideoFrame::ReadOnly) && held[(size_t)c].bits(0)[0] == 100 + c && held[(size_t)c].bits(1)[5] == 100 + c;
            held[(size_t)c].unmap();
        }
        check(kept, "and its picture, also when the card is closed");
        held.clear();
        logger.log("Card reader test: a frame of 1920 x 1080 is taken over in " + std::to_string(ms) + " ms.");
    }

    //  Windows: a film read the way a card is, to its end and stopped half
    //  way. (A Windows without Media Foundation cannot: said, not wrong.)
#ifdef _WIN32
    {
        QTemporaryDir folder;
        const QString film = folder.filePath("film.mp4");
        check(folder.isValid() && QFile::copy(":/aiplaysall/intro.mp4", film), "the film is there");
        for (const int stop_at : {0, 1, 7}){
            std::mutex lock;
            std::condition_variable changed;
            int pictures = 0;
            bool in_order = true;
            size_t smallest = SIZE_MAX;
            std::string stopped;
            int64_t last = -1;
            CardType size;
            std::string said;
            std::unique_ptr<CardStream> stream = CardStream::open_film(
                QDir::toNativeSeparators(film).toStdString(),
                [&](const CardStream::Picture& picture){
                    std::lock_guard<std::mutex> lg(lock);
                    pictures++;
                    in_order = in_order && picture.start > last && picture.data[picture.bytes / 2] != 0;
                    last = picture.start;
                    smallest = std::min(smallest, picture.bytes);
                    changed.notify_all();
                },
                [&](const std::string& text){
                    std::lock_guard<std::mutex> lg(lock);
                    stopped = text;
                    changed.notify_all();
                },
                size, said
            );
            if (!stream){
                logger.log("Card reader test: no film can be read here (" + said + "): that part is left out.", COLOR_ORANGE);
                break;
            }
            {
                std::unique_lock<std::mutex> lg(lock);
                changed.wait_for(lg, std::chrono::seconds(60), [&]{
                    return !stopped.empty() || (stop_at > 0 && pictures >= stop_at);
                });
            }
            const auto start = std::chrono::steady_clock::now();
            stream.reset();
            const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
            const int then = pictures;
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
            check(pictures == then, "no picture comes after a card is closed");
            check(ms < 2500, "a card closes at once");
            check(in_order && smallest >= card_layout(size.pixels, size.width, size.height).bytes && size.width > 0, "the pictures come whole and in order");
            check(stop_at > 0 ? pictures >= stop_at : pictures > 100 && !stopped.empty(), "as many as there are");
            logger.log(
                "Card reader test: a film of " + std::to_string(size.width) + " x " + std::to_string(size.height) + ": " +
                std::to_string(then) + " pictures, closed in " + std::to_string(ms) + " ms" + (stopped.empty() ? "." : " (" + stopped + ").")
            );
        }
    }
#endif

    logger.log(
        "Card reader test: " + std::to_string(checks - wrong) + " of " + std::to_string(checks) + " checks passed.",
        wrong == 0 ? COLOR_BLUE : COLOR_RED
    );
    return wrong;
}

}
}
