/*  Video Session
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <set>
#include "Common/Cpp/EarlyShutdown.h"
#include "Common/Cpp/Concurrency/Mutex.h"
#include "CommonFramework/GlobalSettingsPanel.h"
#include "CommonFramework/GlobalServices.h"
#include "CommonFramework/VideoPipeline/VideoPipelineOptions.h"
#include "VideoFrame.h"
#include "Sources/VideoSource_Null.h"
#include "Sources/VideoSource_Camera.h"
#include "AIPlaysAll/AIPlaysAll_CaptureCards.h"
#include "VideoSession.h"

//#include <iostream>
//using std::cout;
//using std::endl;

namespace PokemonAutomation{


namespace{

//  The sessions that exist (AIPlaysAll: for latest_video_snapshot()). A session
//  leaves the list before anything of it is taken down.
Mutex& session_list_lock(){
    static Mutex lock;
    return lock;
}
std::set<VideoSession*>& session_list(){
    static std::set<VideoSession*> list;
    return list;
}

}

//  AIPlaysAll: what to open for "chosen" (what the user chose, and what is saved)
//  while "shown" is open. That is "chosen" itself, or for a capture card that has
//  another id now (another USB port, a driver update) that card, or nothing when
//  it can be the card of another console.
static std::shared_ptr<const VideoSourceDescriptor> source_to_open(
    Logger& logger,
    const std::shared_ptr<const VideoSourceDescriptor>& chosen,
    const VideoSourceDescriptor& shown
){
    if (chosen->type != VideoSourceType::Camera){
        return chosen;
    }
    auto id = [](const VideoSourceDescriptor& camera) -> const std::string&{
        return static_cast<const VideoSourceDescriptor_Camera&>(camera).info().device_name();
    };
    const std::string shown_id = shown.type == VideoSourceType::Camera ? id(shown) : std::string();
    const AIPlaysAll::MovedCard card = AIPlaysAll::moved_capture_card(id(*chosen), shown_id);
    if (card.doubt){
        logger.log(
            "Video input: there are two capture cards of the same kind, and the one of this program was moved to "
            "another USB port before. Choose the card of this console under Video Input.",
            COLOR_RED
        );
        return std::make_shared<const VideoSourceDescriptor_Null>();
    }
    if (card.id.empty() || card.id == id(*chosen)){
        return chosen;
    }
    if (card.id != shown_id){
        logger.log("Video input: the saved capture card has another id now (another USB port?), so it takes: " + card.name, COLOR_BLUE);
    }
    return std::make_shared<const VideoSourceDescriptor_Camera>(CameraInfo(card.id));
}

//  AIPlaysAll: does this program have the capture card that was chosen on the
//  setup page? Yes when its own video input was never chosen. Its settings then
//  name no card: it takes another one as soon as that is picked on the page.
//  Until 24 December 2026 a program saved that card as its own at its first
//  start, and kept to it: is_setup_card(). Not in a program for more consoles
//  than one: there each console keeps its own.
static bool follows_setup_page(const VideoSourceOption& option){
    if (!option.m_find_moved_card || option.m_none_chosen || option.m_camera_chosen){
        return false;
    }
    const std::shared_ptr<const VideoSourceDescriptor> saved = option.descriptor();
    if (saved->type == VideoSourceType::Camera){
        return AIPlaysAll::is_setup_card(static_cast<const VideoSourceDescriptor_Camera&>(*saved).info().device_name());
    }
    return saved->type == VideoSourceType::None && !AIPlaysAll::setup_card_name().isEmpty();
}

//  AIPlaysAll: a program whose video input was never chosen (none, and no
//  camera in its saved settings, as on a new computer) takes the capture card
//  of the setup page. Before, it started with no video input at all: no
//  picture, and "Unable to find entry for this resolution" in the log.
//  While that card is not connected it takes no other one, which can be that of
//  another console.
static std::shared_ptr<const VideoSourceDescriptor> source_or_setup_card(
    Logger& logger, const VideoSourceOption& option, bool setup_page
){
    std::shared_ptr<const VideoSourceDescriptor> descriptor = option.descriptor();
    if (!setup_page){
        if (descriptor && descriptor->type != VideoSourceType::None){
            return descriptor;
        }
        if (option.m_none_chosen){
            //  "None" was picked by hand: keep that.
            return descriptor;
        }
    }
    const AIPlaysAll::SetupCard card = AIPlaysAll::setup_capture_card();
    if (!card.id.empty()){
        logger.log("Video input: this program takes the card of the setup page: " + card.name, COLOR_BLUE);
        return std::make_shared<const VideoSourceDescriptor_Camera>(CameraInfo(card.id));
    }
    //  A page made only for its options (SetupChoicesOff) takes no card on
    //  purpose: that is no warning (12 December 2026). Without a card of the
    //  setup page the program has no picture: that stays one.
    if (AIPlaysAll::setup_choices_off()){
        logger.log("Video input: none is chosen (options only, no capture card taken).");
        return descriptor;
    }
    const AIPlaysAll::SetupCard missing = AIPlaysAll::missing_setup_card();
    if (missing.name.empty()){
        logger.log("Video input: none is chosen and there is no capture card.", COLOR_ORANGE);
        return descriptor;
    }
    logger.log(
        "Video input: " + missing.name + ", the capture card of this installation, is not found. The program takes no other one.",
        COLOR_ORANGE
    );
    if (!setup_page || missing.id.empty()){
        return std::make_shared<const VideoSourceDescriptor_Null>();
    }
    //  Its picture comes as soon as it is connected (on_watchdog_timeout()).
    return std::make_shared<const VideoSourceDescriptor_Camera>(CameraInfo(missing.id));
}

VideoSnapshot latest_video_snapshot(WallClock::duration max_age){
    LockGuard<Mutex> lg(session_list_lock());
    const WallClock min_time = current_time() - max_age;
    for (VideoSession* session : session_list()){
        VideoSnapshot snapshot = session->snapshot_recent_nonblocking(min_time);
        if (snapshot && snapshot.timestamp >= min_time){
            return snapshot;
        }
    }
    return VideoSnapshot();
}


void VideoSession::add_state_listener(StateListener& listener){
    m_state_listeners.add(listener);
}
void VideoSession::remove_state_listener(StateListener& listener){
    m_state_listeners.remove(listener);
}

bool VideoSession::try_remove_state_listener(StateListener& listener){
    return m_state_listeners.try_remove(listener);
}

void VideoSession::add_frame_listener(VideoFrameListener& listener){
    m_frame_listeners.add(listener);
}
void VideoSession::remove_frame_listener(VideoFrameListener& listener){
    m_frame_listeners.remove(listener);
}




bool VideoSession::try_shutdown() noexcept{
    if (m_video_source){
        m_video_source->remove_source_frame_listener(*this);
        m_video_source->remove_rendered_frame_listener(*this);
    }
    return global_watchdog().try_remove(*this);
}
VideoSession::~VideoSession(){
    {
        LockGuard<Mutex> lg(session_list_lock());
        session_list().erase(this);
    }
    blocking_shutdown(
        m_logger,
        "VideoSession",
        [this]{ return try_shutdown(); }
    );
}
VideoSession::VideoSession(Logger& logger, VideoSourceOption& option)
    : m_logger(logger)
    , m_option(option)
    , m_descriptor(std::make_unique<VideoSourceDescriptor_Null>())
    , m_chosen(m_descriptor)
{
    uint8_t watchdog_timeout = GlobalSettings::instance().VIDEO_PIPELINE->AUTO_RESET_SECONDS;
    if (watchdog_timeout != 0){
        global_watchdog().add(*this, std::chrono::seconds(watchdog_timeout));
    }
    load(option);

    //  Only now it is whole enough to be asked for a picture.
    LockGuard<Mutex> lg(session_list_lock());
    session_list().insert(this);
}




std::shared_ptr<const VideoSourceDescriptor> VideoSession::descriptor() const{
    auto scope = m_sanitizer.check_scope();
    ReadSpinLock lg(m_state_lock, PA_CURRENT_FUNCTION);
    return m_descriptor;
}
void VideoSession::current_stream_format(
    Resolution& resolution,
    VideoFormat& format,
    FramesPerSecond& fps
){
    auto scope = m_sanitizer.check_scope();
    ReadSpinLock lg(m_state_lock, PA_CURRENT_FUNCTION);
    if (m_video_source){
        resolution = m_video_source->current_resolution();
        format = m_video_source->current_format();
        fps = m_video_source->current_fps();
    }else{
        resolution = Resolution();
        format = VideoFormat::OTHER;
        fps =0;
    }
}
Resolution VideoSession::current_resolution(){
    auto scope = m_sanitizer.check_scope();
    ReadSpinLock lg(m_state_lock, PA_CURRENT_FUNCTION);
    if (m_video_source){
        return m_video_source->current_resolution();
    }else{
        return Resolution();
    }
}
#if 0
VideoFormat VideoSession::current_format(){
    ReadSpinLock lg(m_state_lock, PA_CURRENT_FUNCTION);
    if (m_video_source){
        return m_video_source->current_format();
    }else{
        return VideoFormat::OTHER;
    }
}
FramesPerSecond VideoSession::current_fps(){
    ReadSpinLock lg(m_state_lock, PA_CURRENT_FUNCTION);
    if (m_video_source){
        return m_video_source->current_fps();
    }else{
        return 0;
    }
}
#endif
VideoFormatSet VideoSession::supported_formats() const{
    auto scope = m_sanitizer.check_scope();
    ReadSpinLock lg(m_state_lock, PA_CURRENT_FUNCTION);
    if (m_video_source){
        return m_video_source->supported_formats();
    }else{
        return {};
    }
}



void VideoSession::save(VideoSourceOption& option) const{
    auto scope = m_sanitizer.check_scope();
    ReadSpinLock lg(m_state_lock, PA_CURRENT_FUNCTION);
    option = m_option;
}
void VideoSession::load(const VideoSourceOption& option){
    auto scope = m_sanitizer.check_scope();
    const bool setup_page = follows_setup_page(option);
    queue_source(
        source_or_setup_card(m_logger, option, setup_page),
        option.m_resolution,
        option.m_format,
        option.m_fps,
        setup_page
    );
}

void VideoSession::reset(){
    auto scope = m_sanitizer.check_scope();
    {
        WriteSpinLock lg(m_queue_lock, PA_CURRENT_FUNCTION);
//        cout << "VideoSession::reset(): " << m_queued_commands.size() << endl;
        m_queued_commands.emplace_back(
            Command{
                CommandType::RESET,
                nullptr,
                Resolution{},
                VideoFormat::OTHER,
                0
            }
        );
    }
    run_commands();
}
void VideoSession::set_source(
    const std::shared_ptr<const VideoSourceDescriptor>& device,
    Resolution resolution,
    VideoFormat format,
    size_t fps
){
    queue_source(device, resolution, format, fps, false);
}
void VideoSession::queue_source(
    const std::shared_ptr<const VideoSourceDescriptor>& device,
    Resolution resolution,
    VideoFormat format,
    size_t fps,
    bool setup_page
){
    auto scope = m_sanitizer.check_scope();
    {
        WriteSpinLock lg(m_queue_lock, PA_CURRENT_FUNCTION);
//        cout << "VideoSession::set_source(): " << resolution.to_string() << endl;
        m_queued_commands.emplace_back(
            Command{
                CommandType::SET_SOURCE,
                device,
                resolution,
                format,
                fps,
                setup_page
            }
        );
    }
    run_commands();
}
void VideoSession::choose_source(const std::shared_ptr<const VideoSourceDescriptor>& device){
    auto scope = m_sanitizer.check_scope();
    {
        WriteSpinLock lg(m_state_lock, PA_CURRENT_FUNCTION);
        m_option.m_none_chosen = device->type == VideoSourceType::None;
        m_option.m_camera_chosen = device->type == VideoSourceType::Camera;
    }
    if (device->type == VideoSourceType::Camera){
        AIPlaysAll::capture_card_chosen(static_cast<const VideoSourceDescriptor_Camera&>(*device).info().device_name());
    }
    set_source(device);
}
void VideoSession::set_resolution(Resolution resolution){
    auto scope = m_sanitizer.check_scope();
    {
        WriteSpinLock lg(m_queue_lock, PA_CURRENT_FUNCTION);
//        cout << "VideoSession::set_resolution(): " << m_queued_commands.size() << endl;
        m_queued_commands.emplace_back(
            Command{
                CommandType::SET_RESOLUTION,
                nullptr,
                resolution,
                VideoFormat::OTHER,
                0
            }
        );
    }
    run_commands();
}
void VideoSession::set_format(VideoFormat format, size_t fps){
    auto scope = m_sanitizer.check_scope();
    {
        WriteSpinLock lg(m_queue_lock, PA_CURRENT_FUNCTION);
//        cout << "VideoSession::set_resolution(): " << m_queued_commands.size() << endl;
        m_queued_commands.emplace_back(
            Command{
                CommandType::SET_FORMAT,
                nullptr,
                {},
                format,
                fps
            }
        );
    }
    run_commands();
}

void VideoSession::internal_reset(){
    auto scope = m_sanitizer.check_scope();
    m_logger.log("Resetting the video...", COLOR_GREEN);
    m_state_listeners.run_method(&StateListener::pre_shutdown);

    //  The display is released on the GUI thread and the camera is stopped
    //  there too. If a reset never finishes, this line and "Stopping Camera..."
    //  tell from the log which of the two did not come back.
    m_logger.log("Video display released.");

    Resolution resolution = m_option.m_resolution;
    VideoFormat format = m_option.m_format;
    FramesPerSecond fps = m_option.m_fps;
    std::unique_ptr<VideoSource> source;
    {
        WriteSpinLock lg(m_state_lock, PA_CURRENT_FUNCTION);
        source = std::move(m_video_source);
    }
    if (source){
        source->remove_source_frame_listener(*this);
        source->remove_rendered_frame_listener(*this);
        source.reset();
    }

    //  AIPlaysAll: the card can have another id now, or be back under its own.
    if (m_option.m_find_moved_card){
        std::shared_ptr<const VideoSourceDescriptor> now = source_to_open(m_logger, m_chosen, *m_descriptor);
        WriteSpinLock lg(m_state_lock, PA_CURRENT_FUNCTION);
        m_descriptor = std::move(now);
    }

    source = m_descriptor->make_VideoSource(m_logger, resolution, format, fps);
    if (source){
        resolution = source->current_resolution();
        format = source->current_format();
        fps = source->current_fps();
        source->add_source_frame_listener(*this);
        source->add_rendered_frame_listener(*this);
    }

    {
        WriteSpinLock lg(m_state_lock, PA_CURRENT_FUNCTION);
        m_option.m_resolution = resolution;
        m_option.m_format = format;
        m_option.m_fps = fps;
        m_video_source = std::move(source);
    }

    m_state_listeners.run_method(
        &StateListener::post_startup,
        m_video_source.get()
    );
}
void VideoSession::internal_set_source(
    const std::shared_ptr<const VideoSourceDescriptor>& device,
    Resolution resolution,
    VideoFormat format,
    FramesPerSecond fps,
    bool setup_page
){
    auto scope = m_sanitizer.check_scope();
    m_logger.log("Changing video...", COLOR_GREEN);
    m_watchdog_misses.store(0, std::memory_order_relaxed);
    //  AIPlaysAll: "device" is what was chosen, "now" is what is opened for it.
    //  "save": the card of the setup page is not saved as the program's own.
    const std::shared_ptr<const VideoSourceDescriptor> now = m_option.m_find_moved_card
        ? source_to_open(m_logger, device, VideoSourceDescriptor_Null())
        : device;
    const std::shared_ptr<const VideoSourceDescriptor> save = setup_page
        ? std::make_shared<const VideoSourceDescriptor_Null>()
        : device;
    m_chosen = device;
    if (*m_descriptor == *now && !m_descriptor->should_reload() &&
        m_option.m_resolution == resolution &&
        m_option.m_format == format &&
        m_option.m_fps == fps
    ){
        //  AIPlaysAll: the card that is shown is now chosen by hand, under the id
        //  that it has now: save that one.
        WriteSpinLock lg(m_state_lock, PA_CURRENT_FUNCTION);
        if (!(*m_option.descriptor() == *save)){
            m_option.set_descriptor(save);
        }
        return;
    }

    m_state_listeners.run_method(&StateListener::pre_shutdown);

    std::unique_ptr<VideoSource> source;
    {
        WriteSpinLock lg(m_state_lock, PA_CURRENT_FUNCTION);
        source = std::move(m_video_source);
    }
    if (source){
        source->remove_source_frame_listener(*this);
        source->remove_rendered_frame_listener(*this);
        source.reset();
    }
    {
        WriteSpinLock lg(m_state_lock, PA_CURRENT_FUNCTION);
        m_option.set_descriptor(save);
        m_descriptor = now;
    }

    Resolution desired_resolution = resolution ? resolution : m_option.m_resolution;
//    cout << "desired_resolution = " << desired_resolution.to_string() << endl;
    source = now->make_VideoSource(m_logger, desired_resolution, format, fps);
    if (source){
        resolution = source->current_resolution();
        format = source->current_format();
        fps = source->current_fps();
        source->add_source_frame_listener(*this);
        source->add_rendered_frame_listener(*this);
    }

    {
        WriteSpinLock lg(m_state_lock, PA_CURRENT_FUNCTION);
        m_option.m_resolution = resolution;
        m_option.m_format = format;
        m_option.m_fps = fps;
        m_video_source = std::move(source);
    }

    m_state_listeners.run_method(
        &StateListener::post_startup,
        m_video_source.get()
    );
}
void VideoSession::internal_set_resolution(Resolution resolution){
    auto scope = m_sanitizer.check_scope();
    m_logger.log("Changing resolution...", COLOR_GREEN);
    if (m_option.m_resolution == resolution){
        return;
    }

    m_state_listeners.run_method(&StateListener::pre_shutdown);

    std::unique_ptr<VideoSource> source;
    {
        WriteSpinLock lg(m_state_lock, PA_CURRENT_FUNCTION);
        source = std::move(m_video_source);
    }
    if (source){
        source->remove_source_frame_listener(*this);
        source->remove_rendered_frame_listener(*this);
        source.reset();
    }

    source = m_descriptor->make_VideoSource(
        m_logger,
        resolution,
        m_option.m_format,
        0   //  Intentionally force the default FPS.
    );
    VideoFormat format = VideoFormat::OTHER;
    FramesPerSecond fps = 0;
    if (source){
        resolution = source->current_resolution();
        format = source->current_format();
        fps = source->current_fps();
        source->add_source_frame_listener(*this);
        source->add_rendered_frame_listener(*this);
    }

    {
        WriteSpinLock lg(m_state_lock, PA_CURRENT_FUNCTION);
        m_option.m_resolution = resolution;
        m_option.m_format = format;
        m_option.m_fps = fps;
        m_video_source = std::move(source);
    }

    m_state_listeners.run_method(
        &StateListener::post_startup,
        m_video_source.get()
    );
}
void VideoSession::internal_set_format(VideoFormat format, FramesPerSecond fps){
    auto scope = m_sanitizer.check_scope();
    m_logger.log("Changing format...", COLOR_GREEN);
    if (m_option.m_format == format && m_option.m_fps == fps){
        return;
    }

    m_state_listeners.run_method(&StateListener::pre_shutdown);

    std::unique_ptr<VideoSource> source;
    {
        WriteSpinLock lg(m_state_lock, PA_CURRENT_FUNCTION);
        source = std::move(m_video_source);
    }
    if (source){
        source->remove_source_frame_listener(*this);
        source->remove_rendered_frame_listener(*this);
        source.reset();
    }

    source = m_descriptor->make_VideoSource(m_logger, m_option.m_resolution, format, fps);
    if (source){
        format = source->current_format();
        fps = source->current_fps();
        source->add_source_frame_listener(*this);
        source->add_rendered_frame_listener(*this);
    }

    {
        WriteSpinLock lg(m_state_lock, PA_CURRENT_FUNCTION);
        m_option.m_format = format;
        m_option.m_fps = fps;
        m_video_source = std::move(source);
    }

    m_state_listeners.run_method(
        &StateListener::post_startup,
        m_video_source.get()
    );
}

void VideoSession::run_commands(){
    auto scope = m_sanitizer.check_scope();
    if (!m_reset_lock.try_acquire_write()){
        m_logger.log("Suppressing re-entrant command...", COLOR_RED);
        return;
    }

    try{
        while (true){
            Command command;
            {
                WriteSpinLock lg1(m_queue_lock, PA_CURRENT_FUNCTION);
//                cout << "VideoSession::run_commands(): " << m_queued_commands.size() << endl;
                if (m_queued_commands.empty()){
                    break;
                }
                command = std::move(m_queued_commands.front());
                m_queued_commands.pop_front();
            }

            switch (command.command_type){
            case CommandType::RESET:
                internal_reset();
                break;

            case CommandType::SET_SOURCE:
                internal_set_source(command.device, command.resolution, command.format, command.fps, command.setup_page);
                break;

            case CommandType::SET_RESOLUTION:
                internal_set_resolution(command.resolution);
                break;

            case CommandType::SET_FORMAT:
                internal_set_format(command.format, command.fps);
                break;
            }
        }
        m_reset_lock.unlock_write();
    }catch (...){
        m_reset_lock.unlock_write();
        throw;
    }
}


VideoSnapshot VideoSession::snapshot_latest_blocking(){
    ReadSpinLock lg(m_state_lock, PA_CURRENT_FUNCTION);
    if (m_video_source){
        return m_video_source->snapshot_latest_blocking();
    }else{
        return VideoSnapshot();
    }
}
VideoSnapshot VideoSession::snapshot_recent_nonblocking(WallClock min_time){
    ReadSpinLock lg(m_state_lock, PA_CURRENT_FUNCTION);
    if (m_video_source){
        return m_video_source->snapshot_recent_nonblocking(min_time);
    }else{
        return VideoSnapshot();
    }
}

double VideoSession::fps_source() const{
    ReadSpinLock lg(m_fps_lock, PA_CURRENT_FUNCTION);
    return m_fps_tracker_source.events_per_second();
}
double VideoSession::fps_display() const{
    ReadSpinLock lg(m_fps_lock, PA_CURRENT_FUNCTION);
    return m_fps_tracker_rendered.events_per_second();
}


//  Which timeout in a row without video resets the source: the 1st, 2nd,
//  4th and 8th, then every 12th. With the default of 5 seconds: after 5, 10,
//  20 and 40 seconds, then once a minute.
//
//  A console that went to sleep, or a capture card that lost its signal or
//  its USB device, gives no frames for hours. Every reset tears the camera
//  down and builds it again on the GUI thread, and with a device that is
//  going away the camera driver can take seconds to answer or not answer at
//  all. Resetting every 5 seconds for hours (seen: 1,809 resets in 3 hours)
//  gives such a hang many chances and fills the log.
static bool watchdog_should_reset(uint32_t misses){
    if (misses <= 2){
        return true;
    }
    if (misses < 12){
        return (misses & (misses - 1)) == 0;
    }
    return misses % 12 == 0;
}
void VideoSession::on_watchdog_timeout(){
    auto scope = m_sanitizer.check_scope();
    {
        ReadSpinLock lg(m_state_lock, PA_CURRENT_FUNCTION);
        if (!m_video_source || !m_video_source->allow_watchdog_reset()){
            return;
        }
    }

    uint8_t watchdog_timeout = GlobalSettings::instance().VIDEO_PIPELINE->AUTO_RESET_SECONDS;
    if (watchdog_timeout == 0){
        m_logger.log("No video detected for " + std::to_string(watchdog_timeout) + " seconds...", COLOR_RED);
        return;
    }

    uint32_t misses = m_watchdog_misses.fetch_add(1, std::memory_order_relaxed) + 1;
    if (!watchdog_should_reset(misses)){
        return;
    }

    m_logger.log(
        "No video detected for " + std::to_string((uint64_t)misses * watchdog_timeout) + " seconds...",
        COLOR_RED
    );
    reset();
}


void VideoSession::on_frame(std::shared_ptr<const VideoFrame> frame){
    if (m_watchdog_misses.load(std::memory_order_relaxed) != 0){
        m_watchdog_misses.store(0, std::memory_order_relaxed);
    }
    m_frame_listeners.run_method(&VideoFrameListener::on_frame, frame);
    {
        WriteSpinLock lg(m_fps_lock, PA_CURRENT_FUNCTION);
        m_fps_tracker_source.push_event(frame->timestamp);
    }
    global_watchdog().delay(*this);
}
void VideoSession::on_rendered_frame(WallClock timestamp){
    WriteSpinLock lg(m_fps_lock, PA_CURRENT_FUNCTION);
    m_fps_tracker_rendered.push_event(timestamp);
}

















}
