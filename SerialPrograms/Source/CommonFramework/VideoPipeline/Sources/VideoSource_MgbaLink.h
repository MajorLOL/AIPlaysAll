/*  Video Source (mGBA over MgbaLink)
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  Shows the picture of an mGBA instance running "bridge.lua" (MgbaLink v1).
 *  Each new emulated frame is composed into a 1920x1080 frame at FRLG's
 *  GAME_BOX with nearest-neighbour scaling, so detectors see console
 *  geometry. While mGBA runs no faster than 59.7275 fps, a frame is stamped
 *  with the time its frame number maps to; when it runs ahead (e.g. synced
 *  to a 60 Hz display), with the time it was read. Never later than the
 *  read time. The source reconnects itself, so it opts out of the session
 *  no-video watchdog. Developer mode only (fork lab tooling).
 *
 */

#ifndef PokemonAutomation_VideoPipeline_VideoSource_MgbaLink_H
#define PokemonAutomation_VideoPipeline_VideoSource_MgbaLink_H

#include <stdint.h>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>
#include "Common/Cpp/Concurrency/AsyncTask.h"
#include "Common/Cpp/Concurrency/ConditionVariable.h"
#include "Common/Cpp/Concurrency/Mutex.h"
#include "Common/Cpp/Concurrency/SpinLock.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "Controllers/MgbaLink/MgbaLink_Connection.h"
#include "CommonFramework/VideoPipeline/VideoSourceDescriptor.h"
#include "CommonFramework/VideoPipeline/VideoSource.h"

namespace PokemonAutomation{

namespace AIPlaysAll{
    class MgbaBuiltIn;
}


//  Where the GBA picture goes: GAME_BOX {0.09375, 0.00462963, 0.8125,
//  0.962963} of a 1920x1080 frame, i.e. x = 180..1740, y = 5..1045 (6.5x).
struct MgbaComposeGeometry{
    size_t canvas_width = 1920;
    size_t canvas_height = 1080;
    size_t box_x = 180;
    size_t box_y = 5;
    size_t box_width = 1560;
    size_t box_height = 1040;
};

//  AIPlaysAll: where a picture of this size goes in the 1920x1080 frame. The
//  shape of the GBA's (3:2) goes where the Switch shows it, as above; another
//  one (the Game Boy's 160x144) in the middle, as large as it fits.
MgbaComposeGeometry mgba_compose_geometry(size_t width, size_t height);

//  Draws "gba_frame" into a black canvas at the box, nearest-neighbour with
//  pixel-centre sampling (as Pillow's NEAREST, which the geometry gate used):
//  canvas pixel x takes source column floor((2 (x - box_x) + 1) w / (2 box_width)).
//  Throws InternalProgramError if the box does not fit inside the canvas.
ImageRGB32 compose_mgba_frame(
    const ImageViewRGB32& gba_frame,
    const MgbaComposeGeometry& geometry = MgbaComposeGeometry()
);


//  "host:port" -> (host, port). nullopt if the port is missing or invalid,
//  or the host is not this machine ("127.0.0.1" or "localhost"): FRAME
//  names a PNG on the bridge's disk, which this app opens as a local path.
std::optional<std::pair<std::string, uint16_t>> parse_mgba_address(std::string_view address);



//  Selects an mGBA bridge by "host:port" (saved in the profile).
class VideoSourceDescriptor_MgbaLink : public VideoSourceDescriptor{
public:
    static constexpr std::string_view DEFAULT_ADDRESS = "127.0.0.1:47801";

    VideoSourceDescriptor_MgbaLink()
        : VideoSourceDescriptor(VideoSourceType::MgbaLink)
        , m_address(DEFAULT_ADDRESS)
    {}
    explicit VideoSourceDescriptor_MgbaLink(std::string address)
        : VideoSourceDescriptor(VideoSourceType::MgbaLink)
        , m_address(std::move(address))
    {}

    //  A new descriptor from the saved address (the default one when it is not
    //  a valid address). Descriptors are not changed once made (#2128).
    static std::shared_ptr<const VideoSourceDescriptor_MgbaLink> from_json(const JsonValue& json);

    const std::string& address() const{ return m_address; }

    virtual bool operator==(const VideoSourceDescriptor& x) const override;
    virtual std::string display_name() const override;

    virtual JsonValue to_json() const override;

    virtual std::unique_ptr<VideoSource> make_VideoSource(
        Logger& logger,
        Resolution resolution,
        VideoFormat format,
        FramesPerSecond fps
    ) const override;

private:
    const std::string m_address;
};



//  AIPlaysAll: mGBA built into the program (AIPlaysAll_MgbaBuiltIn), by the
//  game file it plays (saved in the profile). No separate mGBA, no script.
class VideoSourceDescriptor_MgbaBuiltIn : public VideoSourceDescriptor{
public:
    VideoSourceDescriptor_MgbaBuiltIn()
        : VideoSourceDescriptor(VideoSourceType::MgbaBuiltIn)
    {}
    explicit VideoSourceDescriptor_MgbaBuiltIn(std::string rom_path)
        : VideoSourceDescriptor(VideoSourceType::MgbaBuiltIn)
        , m_rom_path(std::move(rom_path))
    {}

    //  A new descriptor from the saved game file. Descriptors are not changed
    //  once made (#2128).
    static std::shared_ptr<const VideoSourceDescriptor_MgbaBuiltIn> from_json(const JsonValue& json);

    const std::string& rom_path() const{ return m_rom_path; }

    virtual bool operator==(const VideoSourceDescriptor& x) const override;
    virtual std::string display_name() const override;

    //  Asks for the game file (.gba, .gbc or .gb) and returns a descriptor with
    //  it; nullptr (keep this one) when the dialog is cancelled.
    virtual std::shared_ptr<const VideoSourceDescriptor> run_post_select() const override;
    virtual JsonValue to_json() const override;

    virtual std::unique_ptr<VideoSource> make_VideoSource(
        Logger& logger,
        Resolution resolution,
        VideoFormat format,
        FramesPerSecond fps
    ) const override;

private:
    const std::string m_rom_path;
};



//  Polls FRAME on its own connection and keeps the latest composed frame;
//  drops it when the connection is lost, so a dead bridge shows no video.
//
//  The bridge holds one client at a time, so this source takes its only
//  slot. While open, the connection is published in MgbaLink::link_registry()
//  under the source's address; the mGBA controller for the same address
//  sends KEYS and GRANT on it (Connection serializes commands from several
//  threads).
//
//  AIPlaysAll: with "builtin", the source plays mGBA built into the program:
//  it connects to that emulator's port, publishes the connection under
//  "address" (the mGBA controller's default, so the controller finds it),
//  and takes the pictures straight from the emulator (no PNG file).
class VideoSource_MgbaLink : public VideoSource{
public:
    VideoSource_MgbaLink(
        Logger& logger,
        std::string address,
        std::shared_ptr<AIPlaysAll::MgbaBuiltIn> builtin = nullptr
    );
    ~VideoSource_MgbaLink();

    virtual Resolution current_resolution() const override{
        return Resolution(1920, 1080);
    }
    virtual VideoFormat current_format() const override{
        return VideoFormat::OTHER;
    }
    virtual FramesPerSecond current_fps() const override{
        return 60;
    }
    virtual const VideoFormatSet& supported_formats() const override{
        return m_formats;
    }

    virtual VideoSnapshot snapshot_latest_blocking() override;
    virtual VideoSnapshot snapshot_recent_nonblocking(WallClock min_time) override;

    virtual QWidget* make_display_QtWidget(QWidget* parent) override;

private:
    friend class VideoWidget_MgbaLink;

    //  AIPlaysAll: a picture of the built-in mGBA as the game drew it.
    struct RawPicture{
        std::shared_ptr<const std::vector<uint32_t>> pixels;
        size_t width = 0;
        size_t height = 0;
        WallClock timestamp;

        ImageRGB32 compose() const;
    };

    void poll_loop();
    void retry_connection(const std::string& host, uint16_t port);
    void run_connection(const std::shared_ptr<Logger>& logger, const std::string& host, uint16_t port);
    void poll_connected(Logger& logger, MgbaLink::Connection& connection);
    void poll_builtin(MgbaLink::Connection& connection);
    void publish_frame(ImageRGB32 frame, WallClock timestamp);
    void publish_raw_picture(RawPicture picture);
    void compose_raw_picture_locked();
    bool wait_or_stop(std::chrono::milliseconds duration);

private:
    Logger& m_logger;
    const std::string m_address;
    const std::shared_ptr<AIPlaysAll::MgbaBuiltIn> m_builtin;
    VideoFormatSet m_formats;

    //  Pictures shown so far. Only the poller uses it.
    uint64_t m_pictures = 0;

    Mutex m_lock;
    ConditionVariable m_cv;
    bool m_stopping = false;
    VideoSnapshot m_last;
    //  With the virtual clock on: a newer picture than "m_last", made into a
    //  snapshot when somebody asks for one.
    RawPicture m_raw;
    //  The poller's open connection, if any; the destructor aborts it so it
    //  never waits out a reply timeout.
    MgbaLink::Connection* m_connection = nullptr;

    AsyncTask m_poller;
};



}  // namespace PokemonAutomation
#endif
