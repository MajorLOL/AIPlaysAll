/*  AIPlaysAll Window Video: a window on this computer as the video input
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cmath>
#include <optional>
#include <typeinfo>
#include <QAction>
#include <QApplication>
#include <QCapturableWindow>
#include <QCursor>
#include <QGuiApplication>
#include <QImage>
#include <QMediaCaptureSession>
#include <QMenu>
#include <QPainter>
#include <QTimer>
#include <QVideoFrame>
#include <QVideoFrameFormat>
#include <QVideoSink>
#include <QWidget>
#include <QWindowCapture>
#include "Common/Cpp/Color.h"
#include "Common/Cpp/Json/JsonValue.h"
#include "Common/Qt/GlobalThreadPoolsQt.h"
#include "Common/Qt/Redispatch.h"
#include "CommonFramework/VideoPipeline/Backends/VideoFrameQt.h"
#include "AIPlaysAll_ImageShrink.h"
#include "AIPlaysAll_Language.h"
#include "AIPlaysAll_WindowPicture.h"
#include "AIPlaysAll_WindowPlace.h"
#include "AIPlaysAll_WindowVideo.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


namespace{

//  A window that stands still gives no pictures: the last one counts again
//  after this long.
constexpr std::chrono::milliseconds STILL_AFTER(100);
//  How often the title bar and the borders are measured again.
constexpr std::chrono::milliseconds MEASURE_EVERY(1000);
//  How often the window is looked for while it is not there.
constexpr std::chrono::milliseconds LOOK_EVERY(1000);
//  The window is there, but gives no picture and no error: start again after
//  this long.
constexpr std::chrono::milliseconds START_AGAIN_AFTER(15000);
//  A window of more than 2560x1440 is shown at 30 pictures a second: each of
//  them comes out of the memory of the video card (4K: 33 MB).
constexpr int MANY_PIXELS = 2560 * 1440;
constexpr std::chrono::milliseconds LARGE_WINDOW_EVERY(25);
//  The program's own window draws the picture at most 30 times a second.
constexpr std::chrono::milliseconds DRAW_EVERY(30);


bool windows_can_be_shown(){
    //  Under Wayland a program may not see the windows of another one.
    return !QGuiApplication::platformName().startsWith("wayland", Qt::CaseInsensitive);
}

std::optional<PixelBytes> pixel_bytes(QVideoFrameFormat::PixelFormat format){
    switch (format){
    case QVideoFrameFormat::Format_BGRA8888:
    case QVideoFrameFormat::Format_BGRA8888_Premultiplied:
    case QVideoFrameFormat::Format_BGRX8888:
        return PixelBytes::BGRA;
    case QVideoFrameFormat::Format_RGBA8888:
    case QVideoFrameFormat::Format_RGBX8888:
        return PixelBytes::RGBA;
    case QVideoFrameFormat::Format_ARGB8888:
    case QVideoFrameFormat::Format_ARGB8888_Premultiplied:
    case QVideoFrameFormat::Format_XRGB8888:
        return PixelBytes::ARGB;
    case QVideoFrameFormat::Format_ABGR8888:
    case QVideoFrameFormat::Format_XBGR8888:
        return PixelBytes::ABGR;
    default:
        return std::nullopt;
    }
}

}



//  The titles to choose from: windows of other programs, each title once.
QStringList titles_of_other_windows(){
    QStringList titles;
#ifdef _WIN32
    for (const std::wstring& title : other_window_titles()){
        titles << QString::fromStdWString(title);
    }
#else
    QStringList own;
    for (const QWidget* widget : QApplication::topLevelWidgets()){
        own << widget->windowTitle();
    }
    for (const QCapturableWindow& window : QWindowCapture::capturableWindows()){
        if (!own.contains(window.description())){
            titles << window.description();
        }
    }
#endif
    titles.removeAll(QString());
    titles.removeDuplicates();
    return titles;
}


std::shared_ptr<const VideoSourceDescriptor_Window> VideoSourceDescriptor_Window::from_json(const JsonValue& json){
    const std::string* title = json.to_string();
    if (title != nullptr){
        return std::make_shared<const VideoSourceDescriptor_Window>(*title);
    }
    return std::make_shared<const VideoSourceDescriptor_Window>();
}
bool VideoSourceDescriptor_Window::operator==(const VideoSourceDescriptor& x) const{
    if (typeid(*this) != typeid(x)){
        return false;
    }
    return title() == static_cast<const VideoSourceDescriptor_Window&>(x).title();
}
std::string VideoSourceDescriptor_Window::display_name() const{
    if (m_title.empty()){
        return tr_ui("A window on this computer (experimental)").toStdString();
    }
    return tr_ui("Window: %1").arg(QString::fromStdString(m_title)).toStdString();
}
std::shared_ptr<const VideoSourceDescriptor> VideoSourceDescriptor_Window::run_post_select() const{
    const QStringList titles = titles_of_other_windows();
    QMenu menu;
    if (titles.isEmpty()){
        menu.addAction(tr_ui("No window of another program is open"))->setEnabled(false);
    }
    for (const QString& title : titles){
        QString text = title.size() > 90 ? title.left(89) + QChar(0x2026) : title;
        //  (A single & would be a shortcut.)
        QAction* action = menu.addAction(text.replace('&', "&&"));
        action->setData(title);
        action->setCheckable(true);
        action->setChecked(title.toStdString() == m_title);
    }
    const QAction* chosen = menu.exec(QCursor::pos());
    if (chosen == nullptr || chosen->data().toString().isEmpty()){
        return nullptr;
    }
    return std::make_shared<const VideoSourceDescriptor_Window>(chosen->data().toString().toStdString());
}
JsonValue VideoSourceDescriptor_Window::to_json() const{
    return m_title;
}
std::unique_ptr<VideoSource> VideoSourceDescriptor_Window::make_VideoSource(
    Logger& logger,
    Resolution resolution,
    VideoFormat format,
    FramesPerSecond fps
) const{
    return std::make_unique<VideoSource_Window>(logger, m_title, resolution);
}



namespace{
std::atomic<int> whole_windows{0};
}
WholeWindow::WholeWindow(){
    whole_windows++;
}
WholeWindow::~WholeWindow(){
    whole_windows--;
}



//  Takes the pictures of the window. It lives in a thread of its own with an
//  event loop (GlobalThreadPools::qt_event_threadpool()), where Qt hands them
//  over and where they are worked on: the program's window does not wait.
class VideoSource_Window::Worker : public QObject{
public:
    explicit Worker(VideoSource_Window& source)
        : m_source(source)
    {
        QTimer* timer = new QTimer(this);
        connect(timer, &QTimer::timeout, this, [this]{ on_still(); });
        timer->start(STILL_AFTER);
    }
    virtual ~Worker(){
        release();
    }

    void capture(const QCapturableWindow& window, WindowHandle handle){
        if (m_capture || m_source.m_stopping.load(std::memory_order_acquire)){
            return;
        }
        m_handle = handle;
        m_place.reset();
        m_next_measure = WallClock::min();
        m_next_picture = WallClock::min();
        m_skipped = false;
        m_size = QSize();
        m_bars = BlackBars();
        m_started = current_time();
        m_still.want_picture();

        m_sink = std::make_unique<QVideoSink>();
        connect(
            m_sink.get(), &QVideoSink::videoFrameChanged,
            this, [this](const QVideoFrame& frame){ on_frame(frame); }
        );
        m_capture = std::make_unique<QWindowCapture>();
        connect(
            m_capture.get(), &QWindowCapture::errorOccurred,
            this, [this](QWindowCapture::Error error, const QString& text){ on_error(error, text); }
        );
        m_session = std::make_unique<QMediaCaptureSession>();
        m_session->setWindowCapture(m_capture.get());
        m_session->setVideoSink(m_sink.get());
        m_capture->setWindow(window);
        m_capture->start();
    }

private:
    void release(){
        m_capture.reset();
        m_session.reset();
        m_sink.reset();
        m_last = VideoSnapshot();
    }

    void on_error(QWindowCapture::Error error, const QString& text){
        if (error == QWindowCapture::NoError || !m_capture || m_lost){
            return;
        }
        m_lost = true;
        const bool supported = error != QWindowCapture::CapturingNotSupported;
        m_source.no_picture(supported ? State::WAITING : State::NOT_SUPPORTED);
        //  Once for each window that was lost; a window that is there but gives
        //  no picture (minimized, on Linux) is tried again each second.
        const std::string line = "Window video: no picture any more: " + text.toStdString();
        if (line != m_last_error){
            m_last_error = line;
            m_source.m_logger.log(line, COLOR_ORANGE);
        }
        //  Not inside a signal of what is taken down.
        QMetaObject::invokeMethod(this, [this, supported]{
            release();
            m_lost = false;
            m_source.m_needs_window.store(supported, std::memory_order_release);
        }, Qt::QueuedConnection);
    }
    //  Qt says nothing when it finds no screen for the window (that one is off,
    //  or the window is outside of all of them), and then never gives a picture.
    void start_again(){
        const std::string line = "Window video: no picture of the window came: starting again.";
        if (line != m_last_error){
            m_last_error = line;
            m_source.m_logger.log(line, COLOR_ORANGE);
        }
        release();
        m_source.no_picture(State::WAITING);
        m_source.m_needs_window.store(true, std::memory_order_release);
    }

    void on_frame(const QVideoFrame& frame){
        if (!m_capture || m_lost || !frame.isValid() || m_source.m_stopping.load(std::memory_order_acquire)){
            return;
        }
        m_still.picture_came(frame.width(), frame.height());
        const WallClock now = current_time();
        if (now < m_next_picture){
            //  It may be the last one for a while: on_still() looks at it.
            m_skipped = true;
            return;
        }
        m_skipped = false;
        const bool large = (int64_t)frame.width() * frame.height() > MANY_PIXELS;
        const std::chrono::milliseconds every = std::max(m_source.m_every, large ? LARGE_WINDOW_EVERY : std::chrono::milliseconds(0));
        m_next_picture = every.count() > 0 ? now + every : WallClock::min();

        if (frame.size() != m_size || now >= m_next_measure){
            m_next_measure = now + MEASURE_EVERY;
            m_place = window_place(m_handle);
        }

        //  The pixels: as they are, or by way of a QImage in a format that is
        //  not known here.
        ImageRGB32 picture;
        PictureBox part;
        QVideoFrame mapped = frame;
        const std::optional<PixelBytes> bytes = pixel_bytes(frame.pixelFormat());
        if (bytes && frame.surfaceFormat().scanLineDirection() == QVideoFrameFormat::TopToBottom &&
            mapped.map(QVideoFrame::ReadOnly)
        ){
            RawPicture raw;
            raw.data = mapped.bits(0);
            raw.bytes_per_row = (size_t)mapped.bytesPerLine(0);
            raw.width = mapped.width();
            raw.height = mapped.height();
            raw.bytes = *bytes;
            picture = make_picture(raw, frame.pixelFormat(), now, part);
            mapped.unmap();
        }else{
            const QImage image = frame.toImage().convertToFormat(QImage::Format_RGB32);
            if (!image.isNull()){
                RawPicture raw;
                raw.data = image.constBits();
                raw.bytes_per_row = (size_t)image.bytesPerLine();
                raw.width = image.width();
                raw.height = image.height();
                raw.bytes = PixelBytes::BGRA;
                picture = make_picture(raw, frame.pixelFormat(), now, part);
            }
        }
        if (!picture){
            if (!m_unreadable){
                m_unreadable = true;
                m_source.m_logger.log("Window video: a picture of the window cannot be read.", COLOR_RED);
            }
            return;
        }

        if (frame.size() != m_size || part != m_part){
            m_size = frame.size();
            m_part = part;
            m_source.m_logger.log(QString("Window video: \"%1\" is %2x%3; the game is %4x%5 of it, at (%6, %7).")
                .arg(QString::fromStdString(m_source.m_title))
                .arg(m_size.width()).arg(m_size.height())
                .arg(part.width).arg(part.height).arg(part.x).arg(part.y)
                .toStdString(), COLOR_BLUE);
            m_last_error.clear();
            m_unreadable = false;
            m_told_asked = false;
        }
        m_last = VideoSnapshot(std::move(picture), now);
        m_source.publish(m_last, m_view);
    }

    ImageRGB32 make_picture(
        const RawPicture& raw, QVideoFrameFormat::PixelFormat format, WallClock now, PictureBox& part
    ){
        if (raw.data == nullptr || raw.width <= 0 || raw.height <= 0){
            return ImageRGB32();
        }
        PictureBox window{0, 0, raw.width, raw.height};
        //  Windows.Graphics.Capture gives the whole window, in this format; the
        //  older way of Windows (BGRX) only what the program draws in it.
        const bool whole = format == QVideoFrameFormat::Format_RGBX8888;
        bool known = !whole;
        if (m_place && !m_place->minimized && whole){
            const WindowBorders& borders = m_place->borders;
            const PictureBox inside{
                borders.left, borders.top,
                raw.width - borders.left - borders.right,
                raw.height - borders.top - borders.bottom
            };
            if (!inside.empty()){
                window = inside;
                known = m_place->width > 0;
            }
        }
        part = m_source.m_black_bars && whole_windows.load(std::memory_order_relaxed) == 0
            ? m_bars.look(raw, window, now)
            : window;
        m_view = View{
            known ? m_handle : nullptr, window.width, window.height,
            {part.x - window.x, part.y - window.y, part.width, part.height}
        };
        return put_on_canvas(raw, part, m_source.m_resolution.width, m_source.m_resolution.height);
    }

    //  Each 0.1 s: a window that stands still shows its last picture. Unless it
    //  is minimized: then Windows draws nothing of it, and the game may be long
    //  past that picture.
    void on_still(){
        if (!m_capture || m_lost){
            return;
        }
        const WallClock now = current_time();
        const std::optional<WindowPlace> place = window_place(m_handle);
        if (place && place->minimized){
            if (m_source.state() != State::MINIMIZED){
                m_source.no_picture(State::MINIMIZED);
                m_source.m_logger.log("Window video: the window is minimized: open it again.", COLOR_ORANGE);
            }
            //  And what comes after it is looked at as if it was just found.
            m_last = VideoSnapshot();
            m_skipped = false;
            m_next_measure = WallClock::min();
            m_started = now;
            m_still.want_picture();
            return;
        }
        if (place && m_still.look(place->width, place->height, now)){
            if (!m_last && !m_told_asked){
                m_told_asked = true;
                m_source.m_logger.log("Window video: no picture of the window yet: it is asked to draw itself.", COLOR_BLUE);
            }
            ask_to_draw(m_handle);
        }
        if (m_skipped){
            on_frame(m_sink->videoFrame());
            return;
        }
        if (!m_last){
            if (now - m_started >= START_AGAIN_AFTER){
                start_again();
            }
            return;
        }
        if (now - m_last.timestamp < STILL_AFTER){
            return;
        }
        m_last.timestamp = now;
        m_source.publish(m_last, m_view);
    }

private:
    VideoSource_Window& m_source;

    std::unique_ptr<QVideoSink> m_sink;
    std::unique_ptr<QWindowCapture> m_capture;
    std::unique_ptr<QMediaCaptureSession> m_session;
    //  An error came: "m_capture" goes at the next turn of the event loop.
    bool m_lost = false;
    std::string m_last_error;
    bool m_unreadable = false;
    WallClock m_started = WallClock::min();
    //  A window that stands still does not give its picture by itself.
    StillWindow m_still;
    bool m_told_asked = false;

    WindowHandle m_handle = nullptr;
    std::optional<WindowPlace> m_place;
    WallClock m_next_measure = WallClock::min();
    WallClock m_next_picture = WallClock::min();
    //  A picture came too soon after the one before it (a large window).
    bool m_skipped = false;
    QSize m_size;
    PictureBox m_part;
    BlackBars m_bars;
    VideoSnapshot m_last;
    View m_view;
};



//  Looks for the window while the worker has none. In the thread of the
//  program's window: Qt also asks for the titles of our own windows, and that
//  waits for the thread that they are in.
class VideoSource_Window::Finder : public QObject{
public:
    explicit Finder(VideoSource_Window& source)
        : m_source(source)
        , m_wanted(QString::fromStdString(source.m_title))
    {
        QTimer* timer = new QTimer(this);
        connect(timer, &QTimer::timeout, this, [this]{ look(); });
        timer->start(LOOK_EVERY);
        look();
    }

private:
    void look(){
        if (!m_source.m_needs_window.load(std::memory_order_acquire)){
            return;
        }
        const QList<QCapturableWindow> windows = QWindowCapture::capturableWindows();
        QStringList titles;
        for (const QCapturableWindow& window : windows){
            titles << window.description();
        }
        const int index = find_window_title(titles, m_wanted);
        if (index < 0){
            if (!m_told){
                m_told = true;
                m_source.m_logger.log(
                    "Window video: waiting for the window \"" + m_source.m_title + "\".",
                    COLOR_BLUE
                );
            }
            return;
        }
        m_told = false;
        m_source.m_needs_window.store(false, std::memory_order_release);

        Worker* worker = static_cast<Worker*>(m_source.m_worker);
        const QCapturableWindow window = windows[index];
        const WindowHandle handle = find_other_window(titles[index].toStdWString());
        QMetaObject::invokeMethod(
            worker, [worker, window, handle]{ worker->capture(window, handle); },
            Qt::QueuedConnection
        );
    }

private:
    VideoSource_Window& m_source;
    const QString m_wanted;
    bool m_told = false;
};



//  The picture in the program's window. Without one: what to do about it.
class VideoSource_Window::Display : public QWidget, public VideoFrameListener{
public:
    Display(QWidget* parent, VideoSource_Window& source)
        : QWidget(parent)
        , m_source(source)
    {
        setMinimumSize(1, 1);
        source.add_source_frame_listener(*this);
        //  The text comes and goes without a picture.
        QTimer* timer = new QTimer(this);
        connect(timer, &QTimer::timeout, this, [this]{
            const State state = m_source.state();
            if (state != m_drawn_state){
                update();
            }
        });
        timer->start(250);
    }
    virtual ~Display(){
        m_source.remove_source_frame_listener(*this);
    }

    //  In the worker's thread. One repaint at a time is asked for: a window
    //  that is busy does not get a row of them.
    virtual void on_frame(std::shared_ptr<const VideoFrame>) override{
        const WallClock now = current_time();
        if (now < m_next_draw || m_asked.exchange(true, std::memory_order_acq_rel)){
            return;
        }
        m_next_draw = now + DRAW_EVERY;
        QMetaObject::invokeMethod(this, [this]{
            m_asked.store(false, std::memory_order_release);
            update();
        }, Qt::QueuedConnection);
    }

private:
    static QString text_for(State state, const QString& title){
        switch (state){
        case State::NOT_CHOSEN:
            return tr_ui("Pick \"A window on this computer\" again under Video Input and choose the window of the game.");
        case State::WAITING:
            return tr_ui("Waiting for the window \"%1\".\nOpen it on this computer.").arg(title);
        case State::MINIMIZED:
            return tr_ui("The window \"%1\" is minimized.\nOpen it again: it may be behind other windows.").arg(title);
        case State::NOT_SUPPORTED:
            return tr_ui("This computer does not let a program see the window of another one.");
        case State::SHOWN:
            break;
        }
        return QString();
    }

    virtual void paintEvent(QPaintEvent* event) override{
        QWidget::paintEvent(event);
        const State state = m_source.state();
        m_drawn_state = state;
        const VideoSnapshot snapshot = m_source.snapshot_latest_blocking();
        QPainter painter(this);
        if (!snapshot){
            painter.fillRect(rect(), QColor(16, 18, 24));
            painter.setPen(QColor(214, 220, 230));
            painter.drawText(
                rect().adjusted(16, 16, -16, -16), Qt::AlignCenter | Qt::TextWordWrap,
                text_for(state, QString::fromStdString(m_source.m_title))
            );
            return;
        }
        const ImageRGB32& pixels = *snapshot.frame;
        const QImage image(
            (const uchar*)pixels.data(), (int)pixels.width(), (int)pixels.height(),
            (qsizetype)pixels.bytes_per_row(), QImage::Format_RGB32
        );
        const int width = std::max(1, (int)std::lround(this->width() * devicePixelRatioF()));
        painter.setRenderHint(QPainter::SmoothPixmapTransform, image.width() < width);
        painter.drawImage(rect(), shrink_to_width(image, width));
        m_source.report_rendered_frame(current_time());
    }

private:
    VideoSource_Window& m_source;
    WallClock m_next_draw = WallClock::min();
    std::atomic<bool> m_asked{false};
    State m_drawn_state = State::SHOWN;
};



VideoSource_Window::VideoSource_Window(
    Logger& logger, std::string title, Resolution resolution, bool black_bars, std::chrono::milliseconds every
)
    : VideoSource(logger, false)
    , m_logger(logger)
    , m_title(std::move(title))
    , m_resolution(resolution == Resolution(1280, 720) ? resolution : Resolution(1920, 1080))
    , m_black_bars(black_bars)
    , m_every(every)
    , m_state(m_title.empty() ? State::NOT_CHOSEN : State::WAITING)
{
    m_formats[{1920, 1080}][VideoFormat::OTHER] = {60};
    m_formats[{1280, 720}][VideoFormat::OTHER] = {60};
    if (m_title.empty()){
        m_logger.log("Window video: no window is chosen yet.", COLOR_ORANGE);
        return;
    }
    if (!windows_can_be_shown()){
        m_state.store(State::NOT_SUPPORTED, std::memory_order_release);
        m_logger.log("Window video: under Wayland a program cannot see the window of another one.", COLOR_RED);
        return;
    }
    run_on_main_thread_and_wait([this]{
        m_worker = GlobalThreadPools::qt_event_threadpool().add_object([this]{
            return std::make_unique<Worker>(*this);
        });
        m_needs_window.store(true, std::memory_order_release);
        m_finder = std::make_unique<Finder>(*this);
    });
}
VideoSource_Window::~VideoSource_Window(){
    m_stopping.store(true, std::memory_order_release);
    if (m_worker == nullptr){
        return;
    }
    run_on_main_thread_and_wait([this]{
        m_finder.reset();
        GlobalThreadPools::qt_event_threadpool().remove_object(m_worker);
        m_worker = nullptr;
    });
}

VideoSnapshot VideoSource_Window::snapshot_latest_blocking(){
    std::lock_guard<Mutex> lg(m_lock);
    return m_last;
}
VideoSnapshot VideoSource_Window::snapshot_recent_nonblocking(WallClock min_time){
    std::lock_guard<Mutex> lg(m_lock);
    if (m_last.timestamp < min_time){
        return VideoSnapshot();
    }
    return m_last;
}

VideoSnapshot VideoSource_Window::snapshot_with_view(View& view){
    std::lock_guard<Mutex> lg(m_lock);
    view = m_view;
    return m_last;
}

void VideoSource_Window::publish(const VideoSnapshot& snapshot, const View& view){
    {
        std::lock_guard<Mutex> lg(m_lock);
        m_last = snapshot;
        m_view = view;
    }
    m_state.store(State::SHOWN, std::memory_order_release);

    //  For the fps, the stream and the history of it. The QImage shares the
    //  pixels of the snapshot and keeps them alive.
    const ImageRGB32& pixels = *snapshot.frame;
    const QImage image(
        (const uchar*)pixels.data(),
        (int)pixels.width(),
        (int)pixels.height(),
        (qsizetype)pixels.bytes_per_row(),
        QImage::Format_ARGB32,
        [](void* owner){ delete static_cast<std::shared_ptr<const ImageRGB32>*>(owner); },
        new std::shared_ptr<const ImageRGB32>(snapshot.frame)
    );
    report_source_frame(std::make_shared<QtVideoFrame>(snapshot.timestamp, QVideoFrame(image)));
}
void VideoSource_Window::no_picture(State state){
    {
        std::lock_guard<Mutex> lg(m_lock);
        m_last = VideoSnapshot();
        m_view = View();
    }
    m_state.store(state, std::memory_order_release);
}

QWidget* VideoSource_Window::make_display_QtWidget(QWidget* parent){
    return new Display(parent, *this);
}


}
}
