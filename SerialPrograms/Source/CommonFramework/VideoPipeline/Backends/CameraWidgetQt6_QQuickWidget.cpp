/*  Camera Widget (Qt6 QQuickWidget)
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <QByteArray>
#include <QUrl>
#include <QCamera>
#include <QVideoSink>
#include <QQuickItem>
#include "Common/Cpp/ScopeExit.h"
#include "Common/Qt/Redispatch.h"
#include "CommonFramework/GlobalSettingsPanel.h"
#include "CommonFramework/VideoPipeline/VideoPipelineOptions.h"
#include "VideoFrameQt.h"
#include "QFormatAggregator.h"
#include "MediaServicesQt6.h"
#include "AIPlaysAll/AIPlaysAll_CardClaim.h"
#include "CameraWidgetQt6_QQuickWidget.h"

//#include <iostream>
//using std::cout;
//using std::endl;

namespace PokemonAutomation{
namespace CameraQt6_QQuickWidget{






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
    std::cout << "Error: no such camera for CameraInfo: " << info.device_name() << std::endl;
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
    //  AIPlaysAll: the card is free for the other installations once it is
    //  closed (below), or when it was never opened.
    ScopeExit release_card([this]{
        if (!m_claimed_card.isEmpty()){
            AIPlaysAll::CardClaim::release(m_claimed_card, true);
        }
    });
    if (!m_capture){
        return;
    }
    try{
        m_logger.log("Stopping Camera...");
    }catch (...){}

//    cout << "Stopping Camera..." << endl;

    run_on_main_thread_and_wait([&]{
        //  AIPlaysAll: the displays get no frame (and no call into this
        //  source) any more.
        for (const std::weak_ptr<DisplayMailbox>& item : m_display_mailboxes){
            if (std::shared_ptr<DisplayMailbox> mailbox = item.lock()){
                mailbox->close();
            }
        }
        m_display_mailboxes.clear();
        m_metaobject.reset();
//        m_camera->stop();
        m_capture.reset();
        m_video_sink.reset();
        m_camera.reset();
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
    if (!info){
        return;
    }
    m_logger.log("Starting Camera: Backend = CameraQt6QVideoSink");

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
    m_metaobject.reset(new QObject());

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

    //  AIPlaysAll: Windows gives a capture card to one program at a time.
    //  Another installation that only shows it is asked to let go of it; one
    //  where a program uses it keeps it, and this one says so instead of
    //  showing a black picture (AIPlaysAll_CardClaim.h).
    {
        const QByteArray card = device->id();
        AIPlaysAll::CardClaim::Holder holder = AIPlaysAll::CardClaim::other_holder(card);
        if (holder.held){
            m_logger.log(
                "Camera: the card is open in " + AIPlaysAll::CardClaim::installation_text(holder).toStdString() +
                (holder.program ? " (a program uses it)." : ": it is asked to let go of it."),
                COLOR_ORANGE
            );
        }
        bool ok = !holder.held || AIPlaysAll::CardClaim::ask_to_let_go(card, holder, 4000);
        if (ok && !AIPlaysAll::CardClaim::claim(card, true)){
            holder = AIPlaysAll::CardClaim::other_holder(card);
            ok = false;
        }
        if (!ok){
            const QString text = AIPlaysAll::CardClaim::in_use_text(holder, true);
            m_logger.log("Camera: " + text.toStdString(), COLOR_RED);
            AIPlaysAll::CardClaim::note_refused(text);
            return;
        }
        m_claimed_card = card;
        AIPlaysAll::CardClaim::note_refused(QString());
    }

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

    m_camera.reset(new QCamera(*device));
    m_camera->setCameraFormat(format);
    m_camera->connect(
        m_camera.get(), &QCamera::errorOccurred,
        m_camera.get(), [this](){
            if (m_camera->error() == QCamera::NoError){
                return;
            }
            m_logger.log("QCamera error: " + m_camera->errorString().toStdString(), COLOR_RED);
        }
    );
    m_camera->start();
    m_video_sink.reset(new QVideoSink());
    m_capture.reset(new QMediaCaptureSession());
    m_capture->setCamera(m_camera.get());
    m_capture->setVideoSink(m_video_sink.get());

#if 0
    connect(m_camera.get(), &QCamera::errorOccurred, this, [&](){
        if (m_camera->error() != QCamera::NoError){
            m_logger.log("QCamera error: " + m_camera->errorString().toStdString());
        }
    });
#endif
    //  Direct connection: the handler runs on whichever thread the sink emits
    //  from, which depends on Qt's platform backend (checked in Qt 6.12):
    //    - Windows (Media Foundation): the capture callback thread. The next
    //      frame is only requested after the emit returns, so a slow handler
    //      backpressures the camera.
    //    - Linux (GStreamer): the thread that created the sink, which is the
    //      GUI thread here. Qt queues every frame until that thread gets to
    //      it, so a busy GUI thread delays each frame's timestamp and its
    //      arrival in the snapshot cache, and the queue grows meanwhile.
    //  Either way, keep it fast.
    m_metaobject->connect(
        m_video_sink.get(), &QVideoSink::videoFrameChanged,
        m_camera.get(), [&](const QVideoFrame& frame){
            //  On the sink's emit thread (see above, #2014, #2052):
            //  keep it fast, a slow handler holds up the frames behind it.

            if (surplus_frame(m_kept_time, frame.startTime(), m_fps)){
                if (!m_surplus_logged){
                    m_surplus_logged = true;
                    m_logger.log(
                        "Video: the card sends more than the " + std::to_string(m_fps) +
                        " frames a second it was opened with: the extra frames are left out."
                    );
                }
                return;
            }
            if (!m_duplicate_filter.accept(frame)){
                return;
            }
            std::shared_ptr<const VideoFrame> video_frame = std::make_shared<QtVideoFrame>(current_time(), frame);
            m_last_frame.push_frame(video_frame);
            report_source_frame(std::move(video_frame));
        },
        Qt::DirectConnection
    );
}


bool surplus_frame(qint64& kept_time, qint64 time, size_t fps){
    if (fps == 0 || fps > 60 || time < 0){
        return false;
    }
    //  At 60 a frame every 16.7 ms: one within three quarters of that after
    //  the last kept is one too many. (A step back in time is a new stream.)
    const qint64 shortest = (qint64)(750000 / fps);
    if (kept_time >= 0 && time > kept_time && time - kept_time < shortest){
        return true;
    }
    kept_time = time;
    return false;
}


QWidget* CameraVideoSource::make_display_QtWidget(QWidget* parent){
    CameraVideoDisplay* display = new CameraVideoDisplay(parent);

    QObject* root = display->rootObject();
    if (root == nullptr){
        m_logger.log("make_display_QtWidget(): display->rootObject() == nullptr", COLOR_RED);
        return display;
    }

    QObject* vo = root->findChild<QObject*>("videoOutput");
    if (vo == nullptr){
        m_logger.log("make_display_QtWidget(): videoOutput == nullptr", COLOR_RED);
        return display;
    }

    QVideoSink* qml_sink = vo->property("videoSink").value<QVideoSink*>();
    if (qml_sink == nullptr){
        m_logger.log("make_display_QtWidget(): videoSink == nullptr", COLOR_RED);
        return display;
    }

    m_metaobject->disconnect();

    //  AIPlaysAll: one frame at most on its way to this display (see
    //  DisplayMailbox in the header). The camera's side runs on the thread
    //  that delivers the frame (DirectConnection): it only stores the frame
    //  and, when no call waits yet, posts one call to the GUI thread.
    std::shared_ptr<DisplayMailbox> mailbox = std::make_shared<DisplayMailbox>();
    mailbox->sink = qml_sink;
    mailbox->display = display;
    mailbox->source = this;
    mailbox->fps = m_fps;
    display->set_mailbox(mailbox);

    //  Forget displays that are gone.
    std::erase_if(m_display_mailboxes, [](const std::weak_ptr<DisplayMailbox>& item){
        return item.expired();
    });
    m_display_mailboxes.emplace_back(mailbox);

    std::lock_guard<std::mutex> lg(mailbox->lock);
    mailbox->connection = QObject::connect(
        m_video_sink.get(), &QVideoSink::videoFrameChanged,
        m_video_sink.get(), [mailbox](const QVideoFrame& frame){
            std::lock_guard<std::mutex> lg0(mailbox->lock);
            if (mailbox->sink == nullptr){
                return;
            }
            //  Not more frames than the source was opened with.
            if (surplus_frame(mailbox->kept_time, frame.startTime(), mailbox->fps)){
                return;
            }
            mailbox->frame = frame;
            if (mailbox->posted){
                //  A call waits already: it shows this (newer) frame.
                return;
            }
            mailbox->posted = true;
            //  Posted to the sink: when the sink is deleted, Qt removes the
            //  call from the queue. It is deleted only after close() (the
            //  display's destructor), which stops new posts under the lock.
            QMetaObject::invokeMethod(mailbox->sink, [mailbox](){
                QVideoFrame next;
                QVideoSink* sink;
                QWidget* widget;
                CameraVideoSource* source;
                {
                    std::lock_guard<std::mutex> lg1(mailbox->lock);
                    mailbox->posted = false;
                    next = std::move(mailbox->frame);
                    mailbox->frame = QVideoFrame();
                    sink = mailbox->sink;
                    widget = mailbox->display;
                    source = mailbox->source;
                }
                if (sink == nullptr || source == nullptr){
                    return;
                }
                //  Nothing is drawn while the display is hidden or its window
                //  is minimized: give the frame back instead of handing it to
                //  the scene graph. The next frame shows when it is back.
                if (!widget->isVisible() || widget->window()->isMinimized()){
                    return;
                }
                sink->setVideoFrame(next);
                source->report_rendered_frame(current_time());
            }, Qt::QueuedConnection);
        },
        Qt::DirectConnection
    );

    return display;
}





void DisplayMailbox::close(){
    QMetaObject::Connection to_close;
    {
        std::lock_guard<std::mutex> lg(lock);
        sink = nullptr;
        display = nullptr;
        source = nullptr;
        frame = QVideoFrame();
        to_close = connection;
        connection = QMetaObject::Connection();
    }
    //  Not under the lock: the camera's thread may be waiting for it inside
    //  the connection that is closed here.
    (void)QObject::disconnect(to_close);
}



CameraVideoDisplay::~CameraVideoDisplay(){
    //  AIPlaysAll: before the QML scene (and its sink) goes.
    if (m_mailbox){
        m_mailbox->close();
    }
}
CameraVideoDisplay::CameraVideoDisplay(QWidget* parent)
    : QQuickWidget(parent)
    , m_sanitizer("CameraVideoDisplay")
{
    this->setMinimumSize(80, 45);
    this->setResizeMode(QQuickWidget::SizeRootObjectToView);
    this->setFocusPolicy(Qt::NoFocus);

    QString qml = QStringLiteral(
        "import QtQuick\n"
        "import QtMultimedia\n"
        "Rectangle {\n"
        "    color: \"black\"\n"
        "    VideoOutput {\n"
        "        id: videoOutput\n"
        "        anchors.fill: parent\n"
        "        objectName: \"videoOutput\"\n"
        "        fillMode: VideoOutput.PreserveAspectFit\n"
        "    }\n"
        "}\n"
    );

    //  Load the QML from memory via a data URL, instead of writing a temporary file.
    //  The QML engine reads the base64 payload directly; nothing touches the disk.
    const QByteArray base64 = qml.toUtf8().toBase64();
    this->setSource(QUrl(QStringLiteral("data:text/qml;base64,") + QString::fromLatin1(base64)));
}














}
}
