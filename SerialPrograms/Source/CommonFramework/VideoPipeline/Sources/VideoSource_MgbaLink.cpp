/*  Video Source (mGBA over MgbaLink)
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <string.h>
#include <algorithm>
#include <charconv>
#include <deque>
#include <format>
#include <vector>
#include <QFileDialog>
#include <QImage>
#include <QPainter>
#include <QTimer>
#include <QVideoFrame>
#include <QWidget>
#include "Common/Cpp/Color.h"
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Filesystem/FilePath.h"
#include "Controllers/MgbaLink/MgbaLink_SharedLink.h"
#include "AIPlaysAll/AIPlaysAll_MgbaBuiltIn.h"
#include "AIPlaysAll/AIPlaysAll_Language.h"
#include "CommonFramework/ImageTypes/ImageRGB32_Qt.h"
#include "CommonFramework/Tools/GlobalThreadPools.h"
#include "CommonFramework/VideoPipeline/Backends/VideoFrameBufferCache.h"
#include "CommonFramework/VideoPipeline/Backends/VideoFrameQt.h"
#include "VideoSource_MgbaLink.h"

namespace PokemonAutomation{

using namespace MgbaLink;


namespace{

//  Re-anchor the frame clock when a frame maps further than this before
//  the time it was read (mGBA paused, or slower than real time).
constexpr std::chrono::milliseconds MAX_CLOCK_LAG(500);

constexpr std::chrono::milliseconds RECONNECT_DELAY(2000);

//  One GBA frame (or Game Boy frame, which is as long), rounded down: polling
//  faster only repeats a frame number.
constexpr std::chrono::milliseconds POLL_PERIOD(16);


//  Forwards to "logger" every line but the ones it forwarded shortly before:
//  a bridge that stays away, or whose pictures cannot be read, goes through
//  the same few lines on every retry.
class RepeatSuppressingLogger final : public Logger{
public:
    explicit RepeatSuppressingLogger(Logger& logger)
        : m_logger(logger)
    {}

    using Logger::log;
    virtual void log(const std::string& msg, Color color, LogLevel level) override{
        {
            std::lock_guard<Mutex> lg(m_lock);
            if (std::find(m_said.begin(), m_said.end(), msg) != m_said.end()){
                return;
            }
            m_said.emplace_back(msg);
            if (m_said.size() > MAX_SAID){
                m_said.pop_front();
            }
        }
        m_logger.log(msg, color, level);
    }

    //  There were pictures since: the same lines are news again.
    void forget(){
        std::lock_guard<Mutex> lg(m_lock);
        m_said.clear();
    }

private:
    static constexpr size_t MAX_SAID = 10;

    Logger& m_logger;
    Mutex m_lock;
    std::deque<std::string> m_said;
};

bool is_local_host(std::string_view host){
    return host == "127.0.0.1" || host == "localhost";
}

//  AIPlaysAll: the file for the bridge's pictures, in the temporary folder of
//  this program: a script in mGBA on Windows cannot find that folder when the
//  name of the user has an accent. Empty (the bridge picks a file by itself)
//  when there is no such folder.
std::string bridge_picture_path(const std::string& address){
    std::optional<std::pair<std::string, uint16_t>> parsed = parse_mgba_address(address);
    std::error_code ec;
    const Filesystem::Path folder(std::filesystem::temp_directory_path(ec));
    if (ec || !parsed){
        return std::string();
    }
    return (folder / Filesystem::Path(std::format("mgba-bridge-{}.png", parsed->second))).string();
}

//  The picture the bridge wrote; "asked" is the file it was asked to write.
//  Whatever is wrong with it goes to "logger", without the number of the frame,
//  so that the same fault is the same line.
ImageRGB32 read_bridge_picture(Logger& logger, const FrameReply& reply, const std::string& asked){
    ImageRGB32 picture;
    std::string error;
    try{
        picture = ImageRGB32(reply.path);
    }catch (Exception& e){
        error = e.message();
    }catch (std::exception& e){
        error = e.what();
    }
    if (!error.empty()){
        //  Only the first line: the rest is the file again and a place in the code.
        std::string message = std::format(
            "MgbaLink: the picture that mGBA should have written cannot be read: {} ({})",
            reply.path, error.substr(0, error.find('\n'))
        );
        if (reply.path != asked){
            //  An older script, or one with a frame_path of its own.
            message += " Load the bridge.lua of this version in mGBA, with frame_path = nil: "
                "then the picture goes where this program can read it.";
        }
        throw ConnectionException(&logger, message);
    }
    if (picture.width() != reply.width || picture.height() != reply.height){
        throw ConnectionException(&logger, std::format(
            "MgbaLink: FRAME said {}x{}, but {} is {}x{}.",
            reply.width, reply.height, reply.path, picture.width(), picture.height()
        ));
    }
    return picture;
}

}  // namespace



MgbaComposeGeometry mgba_compose_geometry(size_t width, size_t height){
    MgbaComposeGeometry geometry;
    if (width == 0 || height == 0 || 2 * width == 3 * height){
        return geometry;
    }
    if (width * geometry.canvas_height > height * geometry.canvas_width){
        geometry.box_width = geometry.canvas_width;
        geometry.box_height = geometry.canvas_width * height / width;
    }else{
        geometry.box_width = geometry.canvas_height * width / height;
        geometry.box_height = geometry.canvas_height;
    }
    geometry.box_x = (geometry.canvas_width - geometry.box_width) / 2;
    geometry.box_y = (geometry.canvas_height - geometry.box_height) / 2;
    return geometry;
}

ImageRGB32 compose_mgba_frame(const ImageViewRGB32& gba_frame, const MgbaComposeGeometry& geometry){
    if (geometry.box_x + geometry.box_width > geometry.canvas_width ||
        geometry.box_y + geometry.box_height > geometry.canvas_height
    ){
        throw InternalProgramError(
            nullptr, PA_CURRENT_FUNCTION,
            std::format(
                "mGBA box {}x{} at ({}, {}) does not fit in a {}x{} canvas.",
                geometry.box_width, geometry.box_height, geometry.box_x, geometry.box_y,
                geometry.canvas_width, geometry.canvas_height
            )
        );
    }
    //  In the memory of an earlier picture: 8 MB of new memory for each of the
    //  60 pictures a second takes longer than the picture itself.
    ImageRGB32 canvas = VideoFrameBufferCache::instance().make(Resolution(geometry.canvas_width, geometry.canvas_height));
    const size_t src_width = gba_frame.width();
    const size_t src_height = gba_frame.height();
    if (src_width == 0 || src_height == 0){
        canvas.fill(0xff000000);
        return canvas;
    }
    std::vector<size_t> src_x(geometry.box_width);
    for (size_t x = 0; x < geometry.box_width; x++){
        src_x[x] = (2 * x + 1) * src_width / (2 * geometry.box_width);
    }
    //  One line of the game is several lines of the picture: it is drawn once,
    //  with the black beside it, and copied.
    const std::vector<uint32_t> black(geometry.canvas_width, 0xff000000);
    std::vector<uint32_t> line = black;
    size_t drawn = src_height;              //  The line of the game in "line": none yet.
    for (size_t y = 0; y < geometry.canvas_height; y++){
        const uint32_t* row = black.data();
        if (geometry.box_y <= y && y < geometry.box_y + geometry.box_height){
            const size_t sy = (2 * (y - geometry.box_y) + 1) * src_height / (2 * geometry.box_height);
            if (sy != drawn){
                for (size_t x = 0; x < geometry.box_width; x++){
                    line[geometry.box_x + x] = gba_frame.pixel(src_x[x], sy);
                }
                drawn = sy;
            }
            row = line.data();
        }
        memcpy(&canvas.pixel(0, y), row, geometry.canvas_width * sizeof(uint32_t));
    }
    return canvas;
}


std::optional<std::pair<std::string, uint16_t>> parse_mgba_address(std::string_view address){
    const size_t colon = address.rfind(':');
    if (colon == std::string_view::npos || colon == 0){
        return std::nullopt;
    }
    std::string_view port_text = address.substr(colon + 1);
    uint16_t port = 0;
    std::from_chars_result result = std::from_chars(port_text.data(), port_text.data() + port_text.size(), port);
    if (port_text.empty() || result.ec != std::errc() || result.ptr != port_text.data() + port_text.size() || port == 0){
        return std::nullopt;
    }
    std::string_view host = address.substr(0, colon);
    if (!is_local_host(host)){
        return std::nullopt;
    }
    return std::make_pair(std::string(host), port);
}



std::shared_ptr<const VideoSourceDescriptor_MgbaLink> VideoSourceDescriptor_MgbaLink::from_json(const JsonValue& json){
    const std::string* address = json.to_string();
    if (address != nullptr && parse_mgba_address(*address)){
        return std::make_shared<const VideoSourceDescriptor_MgbaLink>(*address);
    }
    return std::make_shared<const VideoSourceDescriptor_MgbaLink>();
}
bool VideoSourceDescriptor_MgbaLink::operator==(const VideoSourceDescriptor& x) const{
    if (typeid(*this) != typeid(x)){
        return false;
    }
    return address() == static_cast<const VideoSourceDescriptor_MgbaLink&>(x).address();
}
std::string VideoSourceDescriptor_MgbaLink::display_name() const{
    return "mGBA (" + address() + ")";
}
JsonValue VideoSourceDescriptor_MgbaLink::to_json() const{
    return address();
}
std::unique_ptr<VideoSource> VideoSourceDescriptor_MgbaLink::make_VideoSource(
    Logger& logger,
    Resolution resolution,
    VideoFormat format,
    FramesPerSecond fps
) const{
    return std::make_unique<VideoSource_MgbaLink>(logger, address());
}



std::shared_ptr<const VideoSourceDescriptor_MgbaBuiltIn> VideoSourceDescriptor_MgbaBuiltIn::from_json(const JsonValue& json){
    const std::string* path = json.to_string();
    if (path != nullptr){
        return std::make_shared<const VideoSourceDescriptor_MgbaBuiltIn>(*path);
    }
    return std::make_shared<const VideoSourceDescriptor_MgbaBuiltIn>();
}
bool VideoSourceDescriptor_MgbaBuiltIn::operator==(const VideoSourceDescriptor& x) const{
    if (typeid(*this) != typeid(x)){
        return false;
    }
    return rom_path() == static_cast<const VideoSourceDescriptor_MgbaBuiltIn&>(x).rom_path();
}
std::string VideoSourceDescriptor_MgbaBuiltIn::display_name() const{
    const std::string path = rom_path();
    if (path.empty()){
        return "Built-in mGBA (experimental)";
    }
    const size_t slash = path.find_last_of("/\\");
    return "Built-in mGBA: " + (slash == std::string::npos ? path : path.substr(slash + 1));
}
std::shared_ptr<const VideoSourceDescriptor> VideoSourceDescriptor_MgbaBuiltIn::run_post_select() const{
    QString start = ".";
    if (!m_rom_path.empty()){
        start = QString::fromStdString(m_rom_path);
    }
    const QString path = QFileDialog::getOpenFileName(
        nullptr,
        AIPlaysAll::tr_ui("Open a Game Boy game"),
        start,
        AIPlaysAll::tr_ui("Game Boy, Game Boy Color and Game Boy Advance games") + " (*.gba *.gbc *.gb);;" +
            AIPlaysAll::tr_ui("All files") + " (*)"
    );
    if (path.isEmpty()){
        //  Cancelled: keep the game chosen before.
        return nullptr;
    }
    return std::make_shared<const VideoSourceDescriptor_MgbaBuiltIn>(path.toStdString());
}
JsonValue VideoSourceDescriptor_MgbaBuiltIn::to_json() const{
    return rom_path();
}
std::unique_ptr<VideoSource> VideoSourceDescriptor_MgbaBuiltIn::make_VideoSource(
    Logger& logger,
    Resolution resolution,
    VideoFormat format,
    FramesPerSecond fps
) const{
    //  The emulator keeps running when the video source is made again (Reset
    //  Video), so the game does not start over.
    std::shared_ptr<AIPlaysAll::MgbaBuiltIn> builtin = AIPlaysAll::builtin_mgba(rom_path());
    return std::make_unique<VideoSource_MgbaLink>(
        logger, std::string(VideoSourceDescriptor_MgbaLink::DEFAULT_ADDRESS), std::move(builtin)
    );
}



VideoSource_MgbaLink::VideoSource_MgbaLink(
    Logger& logger,
    std::string address,
    std::shared_ptr<AIPlaysAll::MgbaBuiltIn> builtin
)
    : VideoSource(logger, false)
    , m_logger(logger)
    , m_address(std::move(address))
    , m_builtin(std::move(builtin))
{
    m_formats[{1920, 1080}][VideoFormat::OTHER] = {60};
    m_poller = GlobalThreadPools::unlimited_realtime().dispatch_now_blocking(
        [this]{ poll_loop(); }
    );
}
VideoSource_MgbaLink::~VideoSource_MgbaLink(){
    {
        std::lock_guard<Mutex> lg(m_lock);
        m_stopping = true;
        if (m_connection != nullptr){
            m_connection->abort();
        }
    }
    m_cv.notify_all();
    m_poller.wait_and_ignore_exceptions();
}


VideoSnapshot VideoSource_MgbaLink::snapshot_latest_blocking(){
    std::lock_guard<Mutex> lg(m_lock);
    compose_raw_picture_locked();
    return m_last;
}
VideoSnapshot VideoSource_MgbaLink::snapshot_recent_nonblocking(WallClock min_time){
    std::lock_guard<Mutex> lg(m_lock);
    compose_raw_picture_locked();
    if (m_last.timestamp < min_time){
        return VideoSnapshot();
    }
    return m_last;
}


bool VideoSource_MgbaLink::wait_or_stop(std::chrono::milliseconds duration){
    std::unique_lock<Mutex> lg(m_lock);
    return m_cv.wait_for(lg, duration, [this]{ return m_stopping; });
}

void VideoSource_MgbaLink::poll_loop(){
    std::optional<std::pair<std::string, uint16_t>> address;
    if (m_builtin){
        if (!m_builtin->ok()){
            //  Logged (red) when it failed to start; say it once more here.
            m_logger.log("Built-in mGBA does not run: " + m_builtin->error(), COLOR_RED);
            return;
        }
        address = std::make_pair(std::string("127.0.0.1"), m_builtin->port());
        m_logger.log(std::format(
            "Built-in mGBA: {} on {}, for the mGBA controller at {}.",
            m_builtin->game_code(), m_builtin->address(), m_address
        ));
        retry_connection(address->first, address->second);
        return;
    }
    address = parse_mgba_address(m_address);
    if (!address){
        m_logger.log(
            "MgbaLink: invalid address \"" + m_address + "\"; expected 127.0.0.1:<port> or localhost:<port>.",
            COLOR_RED
        );
        return;
    }
    m_logger.log(std::format(
        "MgbaLink: polling {}; retrying every {} s while it is away.",
        m_address, std::chrono::duration_cast<std::chrono::seconds>(RECONNECT_DELAY).count()
    ));
    retry_connection(address->first, address->second);
}

void VideoSource_MgbaLink::retry_connection(const std::string& host, uint16_t port){
    const auto logger = std::make_shared<RepeatSuppressingLogger>(m_logger);
    uint64_t pictures = m_pictures;
    do{
        try{
            run_connection(logger, host, port);
        }catch (Exception&){
            //  Already logged (once) by the exception; retry.
        }
        if (pictures != m_pictures){
            pictures = m_pictures;
            logger->forget();
        }
    }while (!wait_or_stop(RECONNECT_DELAY));
}

void VideoSource_MgbaLink::run_connection(
    const std::shared_ptr<Logger>& logger, const std::string& host, uint16_t port
){
    //  Shared: a controller for the same address sends its commands on it. One
    //  that waits for a reply holds it a little longer than this source, and
    //  what then fails is logged: the logger lives as long as the connection.
    std::shared_ptr<Connection> connection;
    const auto with_logger = [logger](Connection* done){
        delete done;
    };
    if (virtual_clock() != nullptr && m_builtin && m_builtin->attach_local_client()){
        //  A thread that waits for a socket looks busy to the virtual clock.
        connection = std::shared_ptr<Connection>(new Connection(
            *logger, GlobalThreadPools::unlimited_realtime(), "the built-in mGBA",
            [emulator = m_builtin](std::string_view line){ return emulator->command(line); }
        ), with_logger);
    }else{
        connection = std::shared_ptr<Connection>(new Connection(
            *logger, GlobalThreadPools::unlimited_realtime(), host, port
        ), with_logger);
    }
    {
        std::lock_guard<Mutex> lg(m_lock);
        if (m_stopping){
            return;
        }
        m_connection = connection.get();
    }
    try{
        connection->open();
        LinkRegistry::Publication publication = link_registry().publish(m_address, connection);
        if (m_builtin){
            poll_builtin(*connection);
        }else{
            poll_connected(*logger, *connection);
        }
    }catch (...){
        std::lock_guard<Mutex> lg(m_lock);
        m_connection = nullptr;
        m_last = VideoSnapshot();
        m_raw = RawPicture();
        throw;
    }
    std::lock_guard<Mutex> lg(m_lock);
    m_connection = nullptr;
    m_last = VideoSnapshot();
    m_raw = RawPicture();
}

void VideoSource_MgbaLink::poll_connected(Logger& logger, Connection& connection){
    const std::string path = bridge_picture_path(m_address);
    std::optional<FrameClock> clock;
    uint64_t last_frame = 0;
    do{
        FrameReply reply = connection.frame(path);
        WallClock now = current_time();
        if (clock && reply.frame == last_frame){
            continue;
        }
        if (!clock){
            clock.emplace(now, reply.frame);
        }
        FrameClock::Stamp stamp = clock->stamp(now, reply.frame, MAX_CLOCK_LAG);
        if (stamp.reanchored_after_lag){
            m_logger.log(std::format("MgbaLink: frame clock re-anchored at frame {} (mGBA paused or slow).", reply.frame));
        }
        last_frame = reply.frame;

        //  Read the PNG before the next FRAME overwrites it.
        ImageRGB32 gba_frame = read_bridge_picture(logger, reply, path);
        publish_frame(
            compose_mgba_frame(gba_frame, mgba_compose_geometry(gba_frame.width(), gba_frame.height())),
            stamp.time
        );
    }while (!wait_or_stop(POLL_PERIOD));
}

void VideoSource_MgbaLink::poll_builtin(Connection& connection){
    //  The pictures come straight from the emulator; the connection is for
    //  the controller (keys, grants) and the memory reader.
    std::optional<FrameClock> clock;
    uint64_t last_frame = 0;
    uint64_t polls = 0;
    do{
        AIPlaysAll::MgbaBuiltIn::Frame frame = m_builtin->latest_frame();
        if (!frame.pixels || (clock && frame.number == last_frame)){
            continue;
        }
        const WallClock now = current_time();
        if (!clock){
            clock.emplace(now, frame.number);
        }
        FrameClock::Stamp stamp = clock->stamp(now, frame.number, MAX_CLOCK_LAG);
        last_frame = frame.number;
        RawPicture picture{std::move(frame.pixels), frame.width, frame.height, stamp.time};
        if (virtual_clock() != nullptr){
            //  Hundreds of pictures a second, of which a program looks at a few.
            publish_raw_picture(std::move(picture));
        }else{
            publish_frame(picture.compose(), stamp.time);
        }

        //  About once a second: is the emulator still there? (A lost
        //  connection throws, and the poller connects again.)
        if (++polls % 60 == 0){
            connection.command("STATUS");
        }
    }while (!wait_or_stop(POLL_PERIOD));
}

ImageRGB32 VideoSource_MgbaLink::RawPicture::compose() const{
    ImageViewRGB32 view(
        const_cast<uint32_t*>(pixels->data()),
        width * sizeof(uint32_t),
        width,
        height
    );
    return compose_mgba_frame(view, mgba_compose_geometry(width, height));
}

void VideoSource_MgbaLink::compose_raw_picture_locked(){
    if (!m_raw.pixels){
        return;
    }
    m_last = VideoSnapshot(m_raw.compose(), m_raw.timestamp);
    m_raw = RawPicture();
}

void VideoSource_MgbaLink::publish_raw_picture(RawPicture picture){
    m_pictures++;
    using Pixels = std::shared_ptr<const std::vector<uint32_t>>;
    //  The FPS readout and the stream history get the small picture.
    const WallClock timestamp = picture.timestamp;
    QImage image(
        (const uchar*)picture.pixels->data(),
        (int)picture.width,
        (int)picture.height,
        (qsizetype)(picture.width * sizeof(uint32_t)),
        QImage::Format_ARGB32,
        [](void* owner){ delete static_cast<Pixels*>(owner); },
        new Pixels(picture.pixels)
    );
    {
        std::lock_guard<Mutex> lg(m_lock);
        m_raw = std::move(picture);
    }
    report_source_frame(std::make_shared<QtVideoFrame>(timestamp, QVideoFrame(image)));
}

void VideoSource_MgbaLink::publish_frame(ImageRGB32 frame, WallClock timestamp){
    m_pictures++;
    VideoSnapshot snapshot(std::move(frame), timestamp);
    {
        std::lock_guard<Mutex> lg(m_lock);
        m_last = snapshot;
    }

    //  For the FPS readout and stream history. The QImage shares the
    //  snapshot's pixels and keeps them alive.
    const ImageRGB32& pixels = *snapshot.frame;
    QImage image(
        (const uchar*)pixels.data(),
        (int)pixels.width(),
        (int)pixels.height(),
        (qsizetype)pixels.bytes_per_row(),
        QImage::Format_ARGB32,
        [](void* owner){ delete static_cast<std::shared_ptr<const ImageRGB32>*>(owner); },
        new std::shared_ptr<const ImageRGB32>(snapshot.frame)
    );
    report_source_frame(std::make_shared<QtVideoFrame>(timestamp, QVideoFrame(image)));
}



class VideoWidget_MgbaLink : public QWidget{
public:
    VideoWidget_MgbaLink(QWidget* parent, VideoSource_MgbaLink& source)
        : QWidget(parent)
        , m_source(source)
    {
        QTimer* timer = new QTimer(this);
        connect(timer, &QTimer::timeout, this, [this]{ update(); });
        timer->start(33);
    }

private:
    virtual void paintEvent(QPaintEvent* event) override{
        QWidget::paintEvent(event);
        VideoSnapshot snapshot = m_source.snapshot_latest_blocking();
        if (!snapshot.frame || snapshot.frame->width() == 0){
            return;
        }
        QPainter painter(this);
        painter.drawImage(QRect(0, 0, width(), height()), to_QImage_ref(*snapshot.frame));
        m_source.report_rendered_frame(current_time());
    }

private:
    VideoSource_MgbaLink& m_source;
};


QWidget* VideoSource_MgbaLink::make_display_QtWidget(QWidget* parent){
    return new VideoWidget_MgbaLink(parent, *this);
}



}  // namespace PokemonAutomation
