/*  Camera Widget (Qt6.5)
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <QCamera>
#include <QVideoSink>
#include "Common/Qt/Redispatch.h"
#include "Common/Qt/GlobalThreadPoolsQt.h"
#include "CommonFramework/Logging/Logger.h"
#include "CommonFramework/GlobalSettingsPanel.h"
#include "CommonFramework/VideoPipeline/VideoPipelineOptions.h"
#include "VideoFrameQt.h"
#include "QFormatAggregator.h"
#include "MediaServicesQt6.h"
#include "CameraWidgetQt6.5.h"
#include "AIPlaysAll/AIPlaysAll_CaptureCards.h"

//#include <iostream>
//using std::cout;
//using std::endl;

namespace PokemonAutomation{
namespace CameraQt65QMediaCaptureSession{






std::vector<CameraInfo> CameraBackend::get_all_cameras() const{
    const auto cameras = GlobalMediaServices::instance().get_all_cameras();
    std::vector<CameraInfo> ret;
    for (const auto& info : cameras){
        ret.emplace_back(info.id().toStdString());
    }
    return ret;
}
std::string CameraBackend::get_camera_name(const CameraInfo& info) const{
    const auto cameras = GlobalMediaServices::instance().get_all_cameras();
    for (const auto& camera : cameras){
        if (camera.id().toStdString() == info.device_name()){
            return camera.description().toStdString();
        }
    }
    global_logger_tagged().log(
        "Error: No such camera for CameraInfo: " + info.device_name(),
        COLOR_RED
    );
    return "";
}
std::unique_ptr<VideoSource> CameraBackend::make_video_source(
    Logger& logger,
    const CameraInfo& info,
    Resolution resolution,
    VideoFormat format,
    FramesPerSecond fps
) const{
    return std::make_unique<CameraVideoSource>(logger, info, resolution, format, fps);
}







CameraVideoSource::~CameraVideoSource(){
    if (!m_worker){
        return;
    }
    try{
        m_logger.log("Stopping Camera...");
    }catch (...){}

    run_on_main_thread_and_wait([&]{
        //  Skip incoming frames from here on, then destroy the camera, capture
        //  session and video sink on the worker's event thread.
        m_worker->request_stop();
        GlobalThreadPools::qt_event_threadpool().remove_object(m_worker);
        m_worker = nullptr;
    });
}
CameraVideoSource::CameraVideoSource(
    Logger& logger,
    const CameraInfo& info,
    Resolution desired_resolution,
    VideoFormat desired_format,
    FramesPerSecond desired_fps
)
    : VideoSource(logger, true)
    , m_logger(logger)
    , m_last_frame(logger)
    , m_snapshot_manager(logger, m_last_frame, []() -> bool{
        return GlobalSettings::instance().VIDEO_PIPELINE->FORCE_FULL_COLOR_RANGE;
    })
{
//    cout << "desired_resolution = " << desired_resolution.width << " x " << desired_resolution.height << endl;
//    cout << "desired_fps = " << desired_fps << endl;

    if (!info){
        return;
    }
    m_logger.log("Starting Camera: Backend = CameraQt65QMediaCaptureSession");

    run_on_main_thread_and_wait([&]{
        init(info, desired_resolution, desired_format, desired_fps);
    });
}
void CameraVideoSource::init(
    const CameraInfo& info,
    Resolution desired_resolution,
    VideoFormat desired_format,
    FramesPerSecond desired_fps
){
    auto cameras = QMediaDevices::videoInputs();
    const QCameraDevice* device = nullptr;
    for (const auto& camera : cameras){
        if (camera.id().toStdString() == info.device_name()){
            device = &camera;
            break;
        }
    }
    if (device == nullptr){
        m_logger.log("Camera not found: " + info.device_name(), COLOR_RED);
        return;
    }
    m_logger.log("Camera: " + device->description().toStdString());
    //  What AIPlaysAll knows of the card: does it need a driver, what is best, what it gives.
    m_logger.log(AIPlaysAll::capture_log_line(device->description(), AIPlaysAll::capture_modes(*device)));

    QCameraFormat format = build_format_set(
        m_logger,
        m_formats,
        *device,
        desired_resolution,
        desired_format,
        desired_fps
    );
    if (format.isNull()){
        return;
    }

    get_format(format, m_resolution, m_format, m_fps);
    m_logger.log(
        "Resolution: " + m_resolution.to_string() +
        ", Format: " + VideoFormat_database().find(m_format)->display +
        ", FPS: " + std::to_string(m_fps)
    );

    //  The camera, capture session and video sink are constructed, started and
    //  destroyed on an event thread of the Qt thread pool. On Linux and macOS
    //  Qt hands over each frame on the thread that created the sink: on the GUI
    //  thread, everything that the window draws would delay the frames, and a
    //  card with no free buffer left would drop them.
    QCameraDevice device_copy = *device;
    QObject* object = GlobalThreadPools::qt_event_threadpool().add_object(
        [device_copy, format, this](){
            return std::make_unique<QCameraWorker>(
                device_copy,
                format,
                [this](const QVideoFrame& frame){
                    if (!m_duplicate_filter.accept(frame)){
                        return;
                    }
                    std::shared_ptr<const VideoFrame> video_frame = std::make_shared<QtVideoFrame>(current_time(), frame);
                    m_last_frame.push_frame(video_frame);
                    report_source_frame(std::move(video_frame));
                },
                [this](QCamera::Error error, const QString& error_string){
                    if (error == QCamera::NoError){
                        return;
                    }
                    m_logger.log("QCamera error: " + error_string.toStdString(), COLOR_RED);
                }
            );
        }
    );
    m_worker = static_cast<QCameraWorker*>(object);
}






QWidget* CameraVideoSource::make_display_QtWidget(QWidget* parent){
    return new CameraVideoDisplay(parent, *this);
}








CameraVideoDisplay::~CameraVideoDisplay(){
    m_source.remove_source_frame_listener(*this);
}
CameraVideoDisplay::CameraVideoDisplay(QWidget* parent, CameraVideoSource& source)
    : QWidget(parent)
    , m_source(source)
    , m_view(new StaticQGraphicsView(this))
    , m_sanitizer("CameraVideoDisplay")
{
    this->setMinimumSize(80, 45);
    m_view->setFixedSize(this->size());
    m_view->setScene(&m_scene);
    m_video.setSize(this->size());
    m_scene.setSceneRect(QRectF(QPointF(0, 0), this->size()));
    m_scene.addItem(&m_video);

    connect(
        &m_scene, &QGraphicsScene::changed,
        this, [&](const QList<QRectF>&){
            auto scope_check = m_sanitizer.check_scope();
            m_source.report_rendered_frame(current_time());
        }
    );

    source.add_source_frame_listener(*this);
}
//  Runs on the thread that delivers the frames, so it must not touch the
//  widget. It only asks the GUI thread to come and get the newest frame.
void CameraVideoDisplay::on_frame(std::shared_ptr<const VideoFrame>){
    if (m_update_queued.exchange(true, std::memory_order_acq_rel)){
        return;
    }
    //  Queued calls to this object are dropped when it's destroyed, so this
    //  can't outlive the widget.
    if (!QMetaObject::invokeMethod(this, [this]{ show_latest_frame(); }, Qt::QueuedConnection)){
        m_update_queued.store(false, std::memory_order_release);
    }
}
void CameraVideoDisplay::show_latest_frame(){
    auto scope_check = m_sanitizer.check_scope();
    //  Before the frame is taken: one that arrives after this queues a new call.
    m_update_queued.exchange(false, std::memory_order_acq_rel);

    std::shared_ptr<const VideoFrame> latest;
    WallClock timestamp;
    m_source.m_last_frame.get_latest(latest, timestamp);
    const QVideoFrame* frame = latest ? to_QVideoFrame(*latest) : nullptr;
    if (frame != nullptr && frame->isValid()){
        m_video.videoSink()->setVideoFrame(*frame);
    }
}
void CameraVideoDisplay::resizeEvent(QResizeEvent* event){
    auto scope_check = m_sanitizer.check_scope();
    m_view->setFixedSize(this->size());
    m_scene.setSceneRect(QRectF(QPointF(0, 0), this->size()));
    m_video.setSize(this->size());
}















}
}
