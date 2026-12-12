/*  Camera Widget (Qt6 QQuickWidget)
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  Use QML QQuickWidget.
 *  This is hardware accelerated.
 *
 */

#ifndef PokemonAutomation_VideoPipeline_Qt6_QQuickWidget_H
#define PokemonAutomation_VideoPipeline_Qt6_QQuickWidget_H

#include <memory>
#include <mutex>
#include <vector>
#include <QByteArray>
#include <QWidget>
#include <QVideoWidget>
#include <QCameraDevice>
#include <QMediaCaptureSession>
#include <QVideoFrame>
#include <QQuickWidget>
#include "CommonFramework/Tools/StatAccumulator.h"
#include "CommonFramework/VideoPipeline/VideoSource.h"
#include "CommonFramework/VideoPipeline/CameraInfo.h"
#include "CommonFramework/VideoPipeline/VideoFrameCache.h"
#include "CommonFramework/VideoPipeline/SnapshotManager.h"
#include "VideoFrameQt.h"
#include "CameraImplementations.h"
#include "QCameraWorker.h"

//#include <iostream>
//using std::cout;
//using std::endl;

namespace PokemonAutomation{
namespace CameraQt6_QQuickWidget{


class CameraVideoSource;


//  AIPlaysAll: the way a frame goes from the camera to one display.
//
//  The camera's thread puts the newest frame here and asks the GUI thread to
//  show it, but only when no such call is waiting yet. A frame that comes
//  while one waits replaces the waiting frame. So at most one frame is held
//  for the display, however long the GUI thread is busy. Before, every frame
//  was put in the queue of the GUI thread (twice), and every waiting
//  QVideoFrame held on to its (GPU) buffer: see the "99% Memory Usage"
//  report in Pokemon Automation's Discord (Vi54 of dxgmms2 grew to 6.4 GB in
//  two days with this backend).
//
//  "lock" guards everything. The GUI thread clears "sink" when the display
//  or the source goes; after that the camera's thread posts nothing more.
struct DisplayMailbox{
    std::mutex lock;
    QVideoFrame frame;
    bool posted = false;
    QVideoSink* sink = nullptr;
    QWidget* display = nullptr;
    CameraVideoSource* source = nullptr;
    QMetaObject::Connection connection;
    //  AIPlaysAll: the time in the stream of the last frame shown, and the
    //  rate the source was opened with (surplus_frame()).
    qint64 kept_time = -1;
    size_t fps = 0;

    //  On the GUI thread: no frame goes to this display any more.
    void close();
};


//  AIPlaysAll: true for a frame that comes sooner than "fps" allows after the
//  last one kept ("kept_time", the time in the stream in us, updated when it
//  is kept). A card can send more frames than the format it was opened with
//  (the Elgato HD60 X sends 120 a second when opened at 60): those are left
//  out, for the programs and the display alike, so a choice of 60 (or "At
//  most 60 fps") halves the work as it says. Above 60 nothing is left out.
bool surplus_frame(qint64& kept_time, qint64 time, size_t fps);


class CameraBackend : public PokemonAutomation::CameraBackend{
public:
    //  Get all cameras' info.
    //  Note: to avoid freezing the UI while launching the application, the
    //  camera backend when constructed, use a separate thread to query and load
    //  camera info. If you call `get_all_cameras()` immidiately after the
    //  backend is constructed, it may not give you all cameras' info.
    virtual std::vector<CameraInfo> get_all_cameras() const override;
    virtual std::string get_camera_name(const CameraInfo& info) const override;

    virtual std::unique_ptr<VideoSource> make_video_source(
        Logger& logger,
        const CameraInfo& info,
        Resolution resolution,
        VideoFormat format,
        FramesPerSecond fps
    ) const override;
};



class CameraVideoSource : public VideoSource{
public:
    virtual ~CameraVideoSource();
    CameraVideoSource(
        Logger& logger,
        const CameraInfo& info,
        Resolution desired_resolution,
        VideoFormat desired_format,
        FramesPerSecond desired_fps
    );

    virtual Resolution current_resolution() const override{
        return m_resolution;
    }
    virtual VideoFormat current_format() const override{
        return m_format;
    }
    virtual FramesPerSecond current_fps() const override{
        return m_fps;
    }
    virtual const VideoFormatSet& supported_formats() const override{
        return m_formats;
    }

    virtual VideoSnapshot snapshot_latest_blocking() override{
        return m_snapshot_manager.snapshot_latest_blocking();
    }
    virtual VideoSnapshot snapshot_recent_nonblocking(WallClock min_time) override{
        return m_snapshot_manager.snapshot_recent_nonblocking(min_time);
    }

    virtual QWidget* make_display_QtWidget(QWidget* parent) override;


private:
    void init(
        const CameraInfo& info,
        Resolution desired_resolution,
        VideoFormat desired_format,
        FramesPerSecond desired_fps
    );
//    void set_video_output(QGraphicsVideoItem& item);


private:
    friend class CameraVideoDisplay;

    std::unique_ptr<QObject> m_metaobject;

    Logger& m_logger;
    Resolution m_resolution;
    VideoFormat m_format;
    FramesPerSecond m_fps;

    //  The camera, capture session and video sink live on a Qt event thread
    //  (see QCameraWorker), so frame delivery never has to pass through the
    //  GUI thread. The thread pool owns the object; this pointer is valid
    //  until the source's destructor removes it.
    QCameraWorker* m_worker = nullptr;

    VideoFormatSet m_formats;

    //  AIPlaysAll: the displays made by make_display_QtWidget(). Only touched
    //  on the GUI thread.
    std::vector<std::weak_ptr<DisplayMailbox>> m_display_mailboxes;

    //  AIPlaysAll: surplus_frame(), on the camera's thread.
    qint64 m_kept_time = -1;
    bool m_surplus_logged = false;

    //  AIPlaysAll: the card this program has claimed (AIPlaysAll_CardClaim.h);
    //  empty when none.
    QByteArray m_claimed_card;


private:
    VideoFrameCache m_last_frame;
    QVideoFrameDuplicateFilter m_duplicate_filter;
    SnapshotManager m_snapshot_manager;
};



class CameraVideoDisplay : public QQuickWidget{
public:
    virtual ~CameraVideoDisplay();
    CameraVideoDisplay(QWidget* parent);

    void set_mailbox(std::shared_ptr<DisplayMailbox> mailbox){
        m_mailbox = std::move(mailbox);
    }

    //  QQuickWidget drops mouseReleaseEvent.
    virtual void mousePressEvent(QMouseEvent* event) override{
        QWidget::mousePressEvent(event);
    }
    virtual void mouseReleaseEvent(QMouseEvent* event) override{
        QWidget::mouseReleaseEvent(event);
    }

private:
    std::shared_ptr<DisplayMailbox> m_mailbox;
    LifetimeSanitizer m_sanitizer;
};
















}
}
#endif
